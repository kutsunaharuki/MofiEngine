/**
 * @file EnemyDestinationMode.cpp
 * @brief 敵の目的地モード(美術品を盗みに行く頭)
 */
#include "stdafx.h"
#include "EnemyDestinationMode.h"
#include "EnemyStateMachine.h"
#include "Source/AI/Navigation/NavGrid.h"
#include "Source/AI/Navigation/PathFollower.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>


namespace app
{
	namespace actor
	{
		namespace
		{
			/** 寄り道する場所を探す時に、何回まで試すか */
			constexpr int DETOUR_SEARCH_TRY_MAX = 10;
			/** 寄り道する場所は、今の位置からこのマス数以上離れた所にする(近すぎると寄り道に見えない) */
			constexpr int DETOUR_MIN_DISTANCE_CELL = 2;
			/** 美術品が決まっていない */
			constexpr int NO_TARGET = -1;
			/**
			 * 盗んだ絵を非常口へ運び出しに行くか
			 * false の間は運び出しに行かず、持てる枚数も気にせずに盗み続ける(運び出しのコードは残してある)
			 */
			constexpr bool IS_CARRY_OUT_ENABLED = false;
			/** 向き終わったとみなす角度(度) */
			constexpr float FACE_DONE_DEG = 10.0f;
			/** 向きが決まらないくらい短い長さ(の 2 乗) */
			constexpr float MIN_LENGTH_SQ = 0.0001f;
			/** 同じ美術品とみなす距離(の 2 乗)。位置はコピーなので、ほぼ同じ値になる */
			constexpr float SAME_TARGET_DISTANCE_SQ = 1.0f;
			/** 立つ所に着いたとみなす距離 */
			constexpr float STAND_ARRIVE_DISTANCE = 15.0f;
			/** 立つ所を探す時、立つ距離よりこれだけのマス数先まで調べる(壁が厚い時のため) */
			constexpr int STAND_SEARCH_EXTRA_CELL = 4;
			/** 向きの近さが同じとみなす差 */
			constexpr float SAME_DISTANCE_EPSILON = 0.01f;
			/** うろうろする場所を探す時に、何回まで試すか */
			constexpr int ROAM_SEARCH_TRY_MAX = 20;
			/** うろうろする場所は、今の位置からこのマス数以上離れた所にする(近すぎると、うろうろに見えない) */
			constexpr int ROAM_MIN_DISTANCE_CELL = 10;
			/** 盗んだ後に逃げる所を探す時に、何回まで試すか(試した中で警備員から一番遠い所にする) */
			constexpr int FLEE_SEARCH_TRY_MAX = 30;
		}


		EnemyDestinationMode::EnemyDestinationMode(EnemyStateMachine* stateMachine)
			: m_stateMachine(stateMachine)
			, m_targetIndex(NO_TARGET)
			, m_phase(Phase::NoTarget)
			, m_phaseTimer(0.0f)
			, m_detourTimer(0.0f)
			, m_detourCount(0)
			, m_wasAlert(false)
			, m_isHolding(false)
			, m_hasStolenNotice(false)
			, m_stolenPosition(Vector3::Zero)
			, m_standPosition(Vector3::Zero)
			, m_frontDirection(Vector3::Zero)
			, m_heldTarget{ Vector3::Zero, Vector3::Zero }
			, m_heldFront(Vector3::Zero)
			, m_escapedNoticeCount(0)
			, m_isStealAllowed(true)
			, m_leavePosition(Vector3::Zero)
			, m_hasLeavePosition(false)
			, m_isExited(false)
			, m_isHeld(false)
			, m_random(std::random_device{}())
		{}


		EnemyDestinationMode::~EnemyDestinationMode()
		{}


		void EnemyDestinationMode::Update(const float deltaTime)
		{
			// 警戒中は何もしない(警戒モードに任せる)
			if (m_stateMachine->IsAlert())
			{
				m_wasAlert = true;
				return;
			}

			// 盗んではいけない間(ミッション前)は、うろうろするだけ
			if (!m_isStealAllowed)
			{
				// 警戒が解けた後も、うろうろに戻るだけ(美術品へは向かい直さない)
				m_wasAlert = false;
				UpdateRoam(deltaTime);
				return;
			}

			// 警戒が解けた最初のフレームだけ、警戒の前の美術品へ向かい直す
			// ※ 警戒モードが道順を上書きしているので、そのままだと「道が無い」と思って別の美術品を選んでしまう
			if (m_wasAlert)
			{
				m_wasAlert = false;
				ResumeAfterAlert();
			}

			m_phaseTimer += deltaTime;

			switch (m_phase)
			{
			// 美術品が無い
			case Phase::NoTarget:
			{
				// もう 1 枚盗んでしまっていれば、出口へ向かう(盗むのは 1 人 1 枚まで)
				// ※ 階が変わって一覧を入れ直した時・警戒が解けた時も、ここで出口へ戻る
				if (IsStowed())
				{
					StartLeave();
					break;
				}

				// しまった絵が持てる枚数になった(または、もう盗める絵が無い)時は、非常口へ運び出しに行く
				// ※ 階が変わって一覧を入れ直した時・警戒が解けた時も、ここで運び出しに戻る
				const bool isFull = static_cast<int>(m_stowedTargetList.size()) >= (std::max)(m_setting.maxCarryCount, 1);
				if (IS_CARRY_OUT_ENABLED && IsStowed() && (isFull || m_targetList.empty()))
				{
					StartEscape();
					break;
				}

				// 美術品が設定されたら、選んで向かい始める
				if (m_targetList.empty()) break;
				ChooseNextTarget();
				StartMoveToTarget();
				break;
			}

			// 美術品へ向かっている
			case Phase::MoveToTarget:
			{
				// 着いたら、立つ所へまっすぐ歩いて合わせる(道順はマスの真ん中で終わるので、少しずれる)
				if (m_stateMachine->IsArrived())
				{
					m_stateMachine->StopPathFollow();
					ChangePhase(Phase::StealApproach);
					break;
				}

				// 道が見つからなかった時は、少し待ってから次の美術品を試す(毎フレーム A* しないように)
				if (!m_stateMachine->IsFollowingPath())
				{
					if (m_phaseTimer >= m_setting.retryInterval)
					{
						ChooseNextTarget();
						StartMoveToTarget();
					}
					break;
				}

				// 時々、寄り道するかを決める
				m_detourTimer += deltaTime;
				if (m_detourTimer >= m_setting.detourCheckInterval)
				{
					m_detourTimer = 0.0f;

					std::uniform_real_distribution<float> chanceRange(0.0f, 1.0f);
					if (m_detourCount < m_setting.maxDetourPerTarget && chanceRange(m_random) < m_setting.detourChance)
					{
						StartDetour();
					}
				}
				break;
			}

			// 寄り道している
			case Phase::Detour:
			{
				// 着いたら(または道を見失ったら)、その場で見回す
				if (m_stateMachine->IsArrived() || !m_stateMachine->IsFollowingPath())
				{
					m_stateMachine->StopPathFollow();
					ChangePhase(Phase::LookAround);
				}
				break;
			}

			// 寄り道した先で見回している(移動量 0 なので、待機ステートになる)
			case Phase::LookAround:
			{
				// 見回し終わったら、美術品へ向かうのに戻る(今の位置から道順を求め直す)
				if (m_phaseTimer >= m_setting.lookAroundTime)
				{
					StartMoveToTarget();
				}
				break;
			}

			// 盗む前に、美術品の正面の立つ所へまっすぐ歩いている(歩くステートになる)
			case Phase::StealApproach:
			{
				// 美術品が無くなっていたら(念のため)、選ぶところから
				if (m_targetIndex == NO_TARGET)
				{
					m_stateMachine->StopPathFollow();
					ChangePhase(Phase::NoTarget);
					break;
				}

				// 体 → 立つ所(横だけ見る)
				const Vector3& position = m_stateMachine->GetTransform().GetWorldPosition();
				Vector3 toStand = m_standPosition - position;
				toStand.y = 0.0f;

				// 立つ所に着いたら(または上限の時間が来たら)、止まって盗み始める
				// ※ 壁などでそれ以上動けない時は、上限の時間で盗み始める
				if (toStand.LengthSq() <= STAND_ARRIVE_DISTANCE * STAND_ARRIVE_DISTANCE || m_phaseTimer >= m_setting.stealApproachTime)
				{
					m_stateMachine->StopPathFollow();
					m_stateMachine->SetStealing(true);
					ChangePhase(Phase::Steal);
					break;
				}

				// 道順は使わずに、立つ所へまっすぐ歩く
				// ※ 道順が無い時は、UpdatePathFollow が向きと量を上書きしないので、ここで入れた値で歩く
				m_stateMachine->SetMoveDirection(toStand);
				m_stateMachine->SetMoveAmount(1.0f);
				break;
			}

			// 美術品を盗んでいる(盗むステートになる): 美術品の方を向いて、手を伸ばしてつかむ
			case Phase::Steal:
			{
				FaceTarget(false);

				// つかみ終わったら(両手をそろえた所)、そのポーズで止めて、振り向き始める
				if (m_phaseTimer >= m_setting.stealGrabTime)
				{
					m_stateMachine->SetAnimationSpeed(0.0f);

					// ここで壁から絵がなくなる(EnemyController が知らせを受け取って、置物を消す)
					// ※ 段階 2 では、ここから絵を両手へ動かす
					if (m_targetIndex != NO_TARGET)
					{
						m_isHolding = true;
						m_hasStolenNotice = true;
						m_stolenPosition = m_targetList[m_targetIndex].position;
						// 見せ終わると一覧から消えるので、逃げている間も手を合わせられるように覚えておく
						m_heldTarget = m_targetList[m_targetIndex];
						m_heldFront = m_frontDirection;
					}

					ChangePhase(Phase::StealTurn);
				}
				break;
			}

			// つかんだまま、部屋の方へ振り向いている
			case Phase::StealTurn:
			{
				// 向き終わったら(または上限の時間が来たら)、絵を持ったまま周りをキョロキョロする
				// ※ つかんだ時に止めたアニメーションを、ここで動かし直す(両手は IK で絵を持ったまま)
				if (FaceTarget(true) || m_phaseTimer >= m_setting.stealTurnTime)
				{
					m_stateMachine->SetAnimationSpeed(m_setting.stealLookAroundSpeed);
					m_stateMachine->PlayAnimation(EnemyBase::EnemyAnimation::LookAround);
					ChangePhase(Phase::StealShow);
				}
				break;
			}

			// 振り向いて、つかんだ物を持ったまま周りをキョロキョロしている(決定的瞬間。ここを撮る)
			case Phase::StealShow:
			{
				FaceTarget(true);

				// 見せ終わったら、絵をポケットにしまう(速さを元に戻して、Pocket を 1 回流す)
				if (m_phaseTimer >= m_setting.stealShowTime)
				{
					m_stateMachine->SetAnimationSpeed(1.0f);
					m_stateMachine->PlayAnimation(EnemyBase::EnemyAnimation::Pocket);
					ChangePhase(Phase::StealStow);
				}
				break;
			}

			// 見せ終わって、絵をポケットにしまっている(Pocket のアニメーション)
			// ※ 絵を右手へ寄せる・小さくするのは EnemyBase(IsStowing と GetStowTimer を見る)
			case Phase::StealStow:
			{
				FaceTarget(true);

				// 右手がポケットに入ったら、絵を手から消す(アニメーションは最後まで流す)
				if (m_isHolding && m_phaseTimer >= m_setting.stowPocketInTime)
				{
					m_stowedTargetList.push_back(m_heldTarget);
					m_isHolding = false;
				}

				// アニメーションが終わったら、次の美術品へ(持てる枚数になったら非常口へ)
				if (m_phaseTimer >= m_setting.stealStowTime)
				{
					StowHeldArt();
				}
				break;
			}

			// しまった後に、警備員から遠い所へ逃げている(歩くステートを、逃げる速さで)
			case Phase::Flee:
			{
				// 着いたら(または道を見失ったら)、次の美術品を選ぶところから
				if (m_stateMachine->IsArrived() || !m_stateMachine->IsFollowingPath())
				{
					m_stateMachine->StopPathFollow();
					m_stateMachine->SetFleeing(false);
					ChangePhase(Phase::NoTarget);
				}
				break;
			}

			// 盗み終わって、客のふりで出口へ歩いている
			case Phase::Leave:
			{
				// 外に出た後は何もしない(隠すのは EnemyController)
				if (m_isExited) break;

				// 警備員に止められている間は立ち止まる(離されたら SetHeld が歩き出させる)
				if (m_isHeld) break;

				// 着いたら外に出た
				if (m_stateMachine->IsArrived())
				{
					m_stateMachine->StopPathFollow();
					m_stateMachine->SetLeaving(false);
					m_isExited = true;
					break;
				}

				// 道が見つからなかった時は、少し待ってから求め直す(毎フレーム A* しないように)
				if (!m_stateMachine->IsFollowingPath() && m_phaseTimer >= m_setting.retryInterval)
				{
					StartLeave();
				}
				break;
			}

			// しまった絵を持って、非常口へ運び出しに行っている(歩くステートになる。手には何も持っていない)
			case Phase::Escape:
			{
				// 着いたら、しまった絵を全部持ち出した。次の美術品を盗みに戻る
				if (m_stateMachine->IsArrived())
				{
					m_stateMachine->StopPathFollow();
					m_escapedNoticeCount += static_cast<int>(m_stowedTargetList.size());
					m_stowedTargetList.clear();
					ChangePhase(Phase::NoTarget);
					break;
				}

				// 道が見つからなかった時は、少し待ってから求め直す(毎フレーム A* しないように)
				if (!m_stateMachine->IsFollowingPath() && m_phaseTimer >= m_setting.retryInterval)
				{
					StartEscape();
				}
				break;
			}
			}
		}


		void EnemyDestinationMode::SetTargetList(const std::vector<StealTarget>& targetList)
		{
			m_targetList = targetList;
			m_targetIndex = NO_TARGET;
			// 逃げている途中でも、やめて最初から
			m_stateMachine->SetFleeing(false);
			// 手に持っている絵は、しまったことにする(しまった絵は、一覧を入れ直しても持ったまま)
			if (m_isHolding)
			{
				m_stowedTargetList.push_back(m_heldTarget);
				m_isHolding = false;
			}

			// 今の動きをやめて、最初からやり直す(次の Update で美術品を選び直す)
			m_stateMachine->StopPathFollow();
			m_stateMachine->SetStealing(false);
			ChangePhase(Phase::NoTarget);
		}


		const char* EnemyDestinationMode::GetPhaseName() const
		{
			switch (m_phase)
			{
			case Phase::NoTarget:     return "NoTarget";
			case Phase::MoveToTarget: return "MoveToTarget";
			case Phase::Detour:       return "Detour";
			case Phase::LookAround:   return "LookAround";
			case Phase::StealApproach: return "StealApproach";
			case Phase::Steal:        return "Steal";
			case Phase::StealTurn:    return "StealTurn";
			case Phase::StealShow:    return "StealShow";
			case Phase::StealStow:    return "StealStow";
			case Phase::Flee:         return "Flee";
			case Phase::Escape:       return "Escape";
			case Phase::Roam:         return "Roam";
			case Phase::Leave:        return "Leave";
			}
			return "Unknown";
		}


		bool EnemyDestinationMode::StolenTarget(Vector3& outPosition)
		{
			if (!m_hasStolenNotice) return false;

			// 1 回渡したら消す(同じ絵を 2 回消さないように)
			outPosition = m_stolenPosition;
			m_hasStolenNotice = false;
			return true;
		}


		int EnemyDestinationMode::EscapedWithArt()
		{
			// 1 回渡したら 0 に戻す(同じ絵を 2 回数えないように)
			const int count = m_escapedNoticeCount;
			m_escapedNoticeCount = 0;
			return count;
		}


		void EnemyDestinationMode::RemoveTarget(const Vector3& position)
		{
			// 同じ位置の美術品を探す
			int removeIndex = NO_TARGET;

			for (int i = 0; i < static_cast<int>(m_targetList.size()); ++i)
			{
				if ((m_targetList[i].position - position).LengthSq() <= SAME_TARGET_DISTANCE_SQ)
				{
					removeIndex = i;
					break;
				}
			}

			if (removeIndex == NO_TARGET) return;

			const bool isCurrent = (removeIndex == m_targetIndex);
			m_targetList.erase(m_targetList.begin() + removeIndex);

			// 今のより前の番号が消えたら今の番号を1つ詰める
			if (!isCurrent)
			{
				if (m_targetIndex != NO_TARGET && removeIndex <= m_targetIndex) --m_targetIndex;
				return;
			}

			// 向かっていた絵を先に盗まれた → 選び直す
			// ※ 盗んでいる途中だった時のために、盗むのもやめる(アニメーションの速さも戻る)
			m_targetIndex = NO_TARGET;
			m_stateMachine->SetStealing(false);

			// 警戒中は警戒モードに任せる(解けた時に ResumeAfterAlert が NoTarget から選び直す)
			if (m_stateMachine->IsAlert()) return;

			// 今の道をやめて、次の Update で選び直す
			m_stateMachine->StopPathFollow();
			ChangePhase(Phase::NoTarget);
		}


		void EnemyDestinationMode::ChangePhase(const Phase phase)
		{
			m_phase = phase;
			m_phaseTimer = 0.0f;
		}


		void EnemyDestinationMode::ChooseNextTarget()
		{
			const int targetCount = static_cast<int>(m_targetList.size());
			if (targetCount == 0)
			{
				m_targetIndex = NO_TARGET;
				return;
			}

			if (targetCount == 1)
			{
				m_targetIndex = 0;
			}
			else
			{
				// 今と違う美術品を選ぶ(1 ~ 数-1 だけずらすと、必ず今と違う番号になる)
				std::uniform_int_distribution<int> shiftRange(1, targetCount - 1);
				const int current = (m_targetIndex == NO_TARGET) ? 0 : m_targetIndex;
				m_targetIndex = (current + shiftRange(m_random)) % targetCount;
			}

			// 新しい美術品へ向かうので、寄り道の回数を0に戻す
			m_detourCount = 0;
			m_detourTimer = 0.0f;
		}


		void EnemyDestinationMode::StartMoveToTarget()
		{
			if (m_targetIndex == NO_TARGET)
			{
				ChangePhase(Phase::NoTarget);
				return;
			}

			// 目的地モードは、ふらつきながら歩く
			ai::WanderSetting wander;
			wander.amplitudeDeg = m_setting.wanderAmplitudeDeg;
			wander.frequency = m_setting.wanderFrequency;
			m_stateMachine->SetWanderSetting(wander);

			// 美術品そのものではなく、正面の少し離れた所へ向かう(近すぎると、体で絵が隠れて撮れない)
			// 道が見つからなくても MoveToTarget にする(Update で少し待ってから次を試す)
			m_standPosition = FindStandPosition(m_frontDirection);
			m_stateMachine->MoveTo(m_standPosition);
			ChangePhase(Phase::MoveToTarget);
		}


		void EnemyDestinationMode::SetStealAllowed(const bool isAllowed)
		{
			if (m_isStealAllowed == isAllowed) return;
			m_isStealAllowed = isAllowed;

			// 盗んでよくなったら、うろうろをやめて、美術品を選ぶところから始める
			if (isAllowed)
			{
				// 警戒中の道順は消さない(警戒が解けたら、ResumeAfterAlert が選ぶところから始める)
				if (!m_stateMachine->IsAlert()) m_stateMachine->StopPathFollow();
				ChangePhase(Phase::NoTarget);
			}
		}


		void EnemyDestinationMode::UpdateRoam(const float deltaTime)
		{
			// うろうろし始め: 今の道順をやめて、まず見回す
			if (m_phase != Phase::Roam)
			{
				m_stateMachine->StopPathFollow();
				ChangePhase(Phase::Roam);
			}

			// 歩いている間は、着くまで待つ(見回す時間は着いてから数える)
			if (m_stateMachine->IsFollowingPath() && !m_stateMachine->IsArrived())
			{
				m_phaseTimer = 0.0f;
				return;
			}

			// 着いた(または道を見失った)ので、止まって見回す(移動量 0 なので、待機ステートになる)
			if (m_stateMachine->IsFollowingPath()) m_stateMachine->StopPathFollow();
			m_phaseTimer += deltaTime;
			if (m_phaseTimer < m_setting.lookAroundTime) return;

			// 次の場所へ歩き出す(見つからない・道が無い時は、もう一度見回してから選び直す)
			Vector3 roamPosition;
			if (FindRoamPoint(roamPosition)) m_stateMachine->MoveTo(roamPosition);
			m_phaseTimer = 0.0f;
		}


		bool EnemyDestinationMode::FindRoamPoint(Vector3& outPosition)
		{
			const ai::NavGrid* navGrid = m_stateMachine->GetNavGrid();
			if (navGrid == nullptr) return false;

			int cellX = 0;
			int cellZ = 0;
			if (!navGrid->WorldToCell(m_stateMachine->GetTransform().GetWorldPosition(), cellX, cellZ)) return false;

			// 地図全体の通れるマスを、ランダムに何回か試す
			std::uniform_int_distribution<int> xRange(0, navGrid->GetWidth() - 1);
			std::uniform_int_distribution<int> zRange(0, navGrid->GetHeight() - 1);
			for (int i = 0; i < ROAM_SEARCH_TRY_MAX; ++i)
			{
				const int x = xRange(m_random);
				const int z = zRange(m_random);

				// 近すぎる場所は飛ばす
				if (std::abs(x - cellX) + std::abs(z - cellZ) < ROAM_MIN_DISTANCE_CELL) continue;
				if (navGrid->IsBlocked(x, z)) continue;

				outPosition = navGrid->CellToWorld(x, z);
				return true;
			}
			return false;
		}


		void EnemyDestinationMode::ResumeAfterAlert()
		{
			// 警戒で盗むのをやめているので、念のため戻しておく(逃げるのもやめる)
			m_stateMachine->SetStealing(false);
			m_stateMachine->SetFleeing(false);

			// 絵を持ったまま・しまっている途中で警戒した時は、すぐしまう(壁にはもう無いので、盗み直さない)
			if (m_isHolding || m_phase == Phase::StealStow)
			{
				StowHeldArt();
				return;
			}

			// 出口へ向かっている途中で警戒した時は、また出口へ(もう盗みには戻らない)
			if (m_phase == Phase::Leave)
			{
				StartLeave();
				return;
			}

			// 逃げている途中で警戒した時は、逃げるのはやめて、次の美術品を選ぶところから
			if (m_phase == Phase::Flee)
			{
				ChangePhase(Phase::NoTarget);
				return;
			}

			// 美術品が決まっていなければ、選ぶところから
			if (m_targetIndex == NO_TARGET)
			{
				ChangePhase(Phase::NoTarget);
				return;
			}

			// 向かっている途中・寄り道中・盗んでいる途中のどれでも、同じ美術品へ向かい直す
			// ※ 盗んでいる途中だった時は、着いたら最初から盗み直す(盗む時間も 0 から)
			m_detourTimer = 0.0f;
			StartMoveToTarget();
		}


		void EnemyDestinationMode::StowHeldArt()
		{
			// 盗むのをやめる(アニメーションの速さも戻る)
			m_stateMachine->SetStealing(false);

			// 手から消して、しまった絵の一覧に足す(EnemyBase は IsHolding が false になったら手から消す)
			if (m_isHolding)
			{
				m_stowedTargetList.push_back(m_heldTarget);
				m_isHolding = false;
			}

			// 盗んだ絵はもう壁にないので一覧から消す
			EraseCurrentTarget();

			// 盗むのは 1 人 1 枚まで。しまったら、客のふりで出口へ歩く(警備員から逃げたり、次の絵へは行かない)
			StartLeave();
		}


		bool EnemyDestinationMode::StartFlee()
		{
			Vector3 fleePosition;
			if (!FindFleePoint(fleePosition)) return false;

			// 逃げる時は、ふらつかずにまっすぐ道順をたどる
			m_stateMachine->SetWanderSetting(ai::WanderSetting());
			if (!m_stateMachine->MoveTo(fleePosition)) return false;

			// 歩くステートを、逃げる速さにする
			m_stateMachine->SetFleeing(true);
			ChangePhase(Phase::Flee);
			return true;
		}


		bool EnemyDestinationMode::FindFleePoint(Vector3& outPosition)
		{
			// 警備員がいなければ、逃げなくてよい
			if (m_guardPositionList.empty()) return false;
			const ai::NavGrid* navGrid = m_stateMachine->GetNavGrid();
			if (navGrid == nullptr || !navGrid->IsBuilt()) return false;

			// 一番近い警備員までの距離(の 2 乗。横だけ見る)
			auto calcGuardDistanceSq = [&](const Vector3& point)
			{
				float minDistanceSq = FLT_MAX;
				for (const Vector3& guard : m_guardPositionList)
				{
					Vector3 toGuard = guard - point;
					toGuard.y = 0.0f;
					minDistanceSq = (std::min)(minDistanceSq, toGuard.LengthSq());
				}
				return minDistanceSq;
			};

			// 今の位置より、警備員から遠い所だけを選ぶ(近づく方へは逃げない)
			const Vector3& position = m_stateMachine->GetTransform().GetWorldPosition();
			float bestDistanceSq = calcGuardDistanceSq(position);
			bool isFound = false;

			// 今の位置のまわり(fleeDistanceMin ~ fleeDistanceMax の輪)を、ランダムな向きと距離で何回か試す
			const float minDistance = (std::min)(m_setting.fleeDistanceMin, m_setting.fleeDistanceMax);
			const float maxDistance = (std::max)(m_setting.fleeDistanceMin, m_setting.fleeDistanceMax);
			std::uniform_real_distribution<float> angleRange(0.0f, Math::PI2);
			std::uniform_real_distribution<float> distanceRange(minDistance, maxDistance);
			for (int i = 0; i < FLEE_SEARCH_TRY_MAX; ++i)
			{
				const float angle = angleRange(m_random);
				const float distance = distanceRange(m_random);
				const Vector3 point = position + Vector3(std::cos(angle) * distance, 0.0f, std::sin(angle) * distance);

				// 地図の外・通れない所は飛ばす
				int cellX = 0;
				int cellZ = 0;
				if (!navGrid->WorldToCell(point, cellX, cellZ)) continue;
				if (navGrid->IsBlocked(cellX, cellZ)) continue;

				// 警備員から一番遠い所を覚えておく(マスの真ん中にそろえる)
				const Vector3 cellCenter = navGrid->CellToWorld(cellX, cellZ);
				const float distanceSq = calcGuardDistanceSq(cellCenter);
				if (distanceSq <= bestDistanceSq) continue;

				outPosition = cellCenter;
				bestDistanceSq = distanceSq;
				isFound = true;
			}
			return isFound;
		}


		void EnemyDestinationMode::StartEscape()
		{
			// 逃げる時は、ふらつかずにまっすぐ道順をたどる
			m_stateMachine->SetWanderSetting(ai::WanderSetting());
			// 道が見つからなくても Escape にする(Update で少し待ってから求め直す)
			m_stateMachine->MoveTo(m_setting.escapePosition);
			ChangePhase(Phase::Escape);
		}


		void EnemyDestinationMode::StartLeave()
		{
			// 客のふりなので、ふらつかずにまっすぐ道順をたどる
			m_stateMachine->SetWanderSetting(ai::WanderSetting());
			// 逃げる速さはやめて、客と同じ速さで歩く(EnemyWalkState が見る)
			m_stateMachine->SetFleeing(false);
			m_stateMachine->SetLeaving(true);
			// 道が見つからなくても Leave にする(Update で少し待ってから求め直す)
			m_stateMachine->MoveTo(m_hasLeavePosition ? m_leavePosition : m_setting.escapePosition);
			ChangePhase(Phase::Leave);
		}


		void EnemyDestinationMode::SetLeavePosition(const Vector3& position)
		{
			m_leavePosition = position;
			m_hasLeavePosition = true;
		}


		void EnemyDestinationMode::SetHeld(const bool isHeld)
		{
			// 出口へ向かっている時だけ効く(外に出た後は止めない)
			if (m_phase != Phase::Leave || m_isExited) return;
			if (isHeld == m_isHeld) return;

			m_isHeld = isHeld;
			if (m_isHeld)
			{
				// 止められた: その場で立ち止まる
				m_stateMachine->StopPathFollow();
			}
			else
			{
				// 離された: また出口へ歩き出す
				StartLeave();
			}
		}


		bool EnemyDestinationMode::StartDetour()
		{
			Vector3 detourPosition;
			if (!FindDetourPoint(detourPosition)) return false;

			// ※ MoveTo は失敗すると止まってしまうので、失敗したら美術品へ向かい直す
			if (!m_stateMachine->MoveTo(detourPosition))
			{
				StartMoveToTarget();
				return false;
			}

			++m_detourCount;
			ChangePhase(Phase::Detour);
			return true;
		}


		bool EnemyDestinationMode::FindDetourPoint(Vector3& outPosition)
		{
			const ai::NavGrid* navGrid = m_stateMachine->GetNavGrid();
			if (navGrid == nullptr) return false;

			int cellX = 0;
			int cellZ = 0;
			if (!navGrid->WorldToCell(m_stateMachine->GetTransform().GetWorldPosition(), cellX, cellZ)) return false;

			// 今の位置のまわりの通れるマスを、ランダムに何回か試す
			const int radius = m_setting.detourRadiusCell;
			std::uniform_int_distribution<int> offsetRange(-radius, radius);
			for (int i = 0; i < DETOUR_SEARCH_TRY_MAX; ++i)
			{
				const int offsetX = offsetRange(m_random);
				const int offsetZ = offsetRange(m_random);

				// 近すぎる場所は寄り道に見えないので飛ばす
				if (std::abs(offsetX) + std::abs(offsetZ) < DETOUR_MIN_DISTANCE_CELL) continue;
				if (navGrid->IsBlocked(cellX + offsetX, cellZ + offsetZ)) continue;

				outPosition = navGrid->CellToWorld(cellX + offsetX, cellZ + offsetZ);
				return true;
			}
			return false;
		}


		bool EnemyDestinationMode::FaceTarget(const bool isAway)
		{
			if (m_targetIndex == NO_TARGET) return true;

			// 自分 → 美術品(水平)。振り向く時は、その反対(部屋の方)
			const Vector3& position = m_stateMachine->GetTransform().GetWorldPosition();
			Vector3 direction = m_targetList[m_targetIndex].position - position;
			direction.y = 0.0f;
			if (direction.LengthSq() < MIN_LENGTH_SQ) return true;
			direction.Normalize();
			if (isAway) direction *= -1.0f;

			m_stateMachine->RotateToward(direction);

			// 今の正面(回転で +Z を回した向き)と比べて、向き終わったか
			Vector3 forward = Vector3::Front;
			m_stateMachine->GetTransform().GetWorldRotation().Apply(forward);
			forward.y = 0.0f;
			if (forward.LengthSq() < MIN_LENGTH_SQ) return false;
			forward.Normalize();
			return forward.Dot(direction) >= std::cos(Math::DegToRad(FACE_DONE_DEG));
		}


		void EnemyDestinationMode::EraseCurrentTarget()
		{
			// ※ 持っている絵はそのまま(しまい終わるまで持つ)
			if (m_targetIndex == NO_TARGET) return;

			// 一覧から消して、番号を「決まっていない」に戻す(次は ChooseNextTarget で選ぶ)
			m_targetList.erase(m_targetList.begin() + m_targetIndex);
			m_targetIndex = NO_TARGET;
		}


		Vector3 EnemyDestinationMode::FindStandPosition(Vector3& outFront) const
		{
			// 分からない時は 0(手の向きは、体から見た向きで決める)
			outFront = Vector3::Zero;
			const Vector3& position = m_stateMachine->GetTransform().GetWorldPosition();
			if (m_targetIndex == NO_TARGET) return position;

			const Vector3& art = m_targetList[m_targetIndex].position;
			const ai::NavGrid* navGrid = m_stateMachine->GetNavGrid();
			if (navGrid == nullptr || !navGrid->IsBuilt()) return art;

			// 東西南北(美術館の壁はどれもこの向き)
			const Vector3 directionList[] = { Vector3::AxisX, Vector3::AxisX * -1.0f, Vector3::AxisZ, Vector3::AxisZ * -1.0f };
			// 半マスずつ調べる
			const float step = navGrid->GetCellSize() * 0.5f;
			const float maxDistance = m_setting.stealStandDistance + navGrid->GetCellSize() * STAND_SEARCH_EXTRA_CELL;

			bool isFound = false;
			Vector3 bestStand = art;
			float bestFreeDistance = 0.0f;
			float bestToSelfSq = 0.0f;
			for (const Vector3& direction : directionList)
			{
				// この向きで、一番近い通れる所までの距離
				float freeDistance = -1.0f;
				for (float distance = step; distance <= maxDistance; distance += step)
				{
					if (!navGrid->IsBlockedAt(art + direction * distance))
					{
						freeDistance = distance;
						break;
					}
				}
				// この向きは壁の中・地図の外
				if (freeDistance < 0.0f) continue;

				// 立つ所: 決めた距離だけ離れた所。そこが通れなければ、一番近い通れる所
				const float standDistance = (std::max)(freeDistance, m_setting.stealStandDistance);
				Vector3 stand = art + direction * standDistance;
				if (navGrid->IsBlockedAt(stand)) stand = art + direction * freeDistance;
				stand.y = position.y;

				// 一番近くで通れる向きが正面。同じ近さなら(真ん中に置かれた彫刻など)、自分に近い方
				const float toSelfSq = (stand - position).LengthSq();
				const bool isNearer = freeDistance < bestFreeDistance - SAME_DISTANCE_EPSILON;
				const bool isSame = std::fabs(freeDistance - bestFreeDistance) <= SAME_DISTANCE_EPSILON;
				if (!isFound || isNearer || (isSame && toSelfSq < bestToSelfSq))
				{
					isFound = true;
					bestStand = stand;
					outFront = direction;
					bestFreeDistance = freeDistance;
					bestToSelfSq = toSelfSq;
				}
			}
			return bestStand;
		}
	}
}