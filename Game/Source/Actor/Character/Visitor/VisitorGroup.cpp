/**
 * @file VisitorGroup.cpp
 * @brief 訪問者(一般客)の 1グループ
 */
#include "stdafx.h"
#include "VisitorGroup.h"
#include "Visitor.h"
#include "Source/AI/Navigation/Pathfinder.h"
#include "Source/AI/Navigation/PathFollower.h"
#include "Source/AI/Navigation/NavGrid.h"
#include "Source/Stage/StageLayout.h"
#include "Source/DebugTool/LoadTimeWindow.h"
#include <algorithm>
#include <cmath>


namespace app
{
	namespace actor
	{
		namespace
		{
			/** 扇形の数(円を 4 つに分ける) */
			constexpr int QUADRANT_NUM = 4;
			/** 扇形 1 つの角度 */
			constexpr float QUADRANT_ANGLE_DEG = 90.0f;
			/** 扇形の端に寄りすぎないための余白(角度) */
			constexpr float SECTOR_MARGIN_DEG = 10.0f;
			/** 親からの距離の平均(半径に対する割合) */
			constexpr float AVERAGE_DISTANCE_RATE = 0.6f;
			/** 親からの距離の最小(半径に対する割合。親と重ならないように) */
			constexpr float MIN_DISTANCE_RATE = 0.3f;
			/** 近すぎた時に引き直す最大の回数 */
			constexpr int MAX_RETRY = 20;
			/** グループの人数の下限と上限(1 なら 1 人の客) */
			constexpr int MEMBER_COUNT_MIN = 1;
			constexpr int MEMBER_COUNT_MAX = 8;
			/** 散らばり具合の下限(0 だと正規分布が作れない) */
			constexpr float SCATTER_MIN = 0.01f;

			/** 立ち位置に着いたとみなす距離(これより近ければ止まる) */
			constexpr float FOLLOW_ARRIVE_RADIUS = 15.0f;
			/** 立ち位置に近づいたら、ゆっくりにし始める距離 */
			constexpr float FOLLOW_SLOW_RADIUS = 80.0f;
			/** ついていく時の移動量の下限(小さすぎると止まっているとみなされる) */
			constexpr float FOLLOW_AMOUNT_MIN = 0.3f;
			/** ついていく時の移動量の上限(離れていたら少し早足で追いつく) */
			constexpr float FOLLOW_AMOUNT_MAX = 1.2f;
			/** ついていく人が、通れないマスかを調べる先の距離(この先が通れなければ止まる) */
			constexpr float FOLLOW_EDGE_LOOKAHEAD = 40.0f;
			/** 道順が見つからなかった時に、もう一度探すまでの時間(秒) */
			constexpr float RETRY_MOVE_TIME = 1.0f;
			/** パニックで走る場所を選び直す回数(道順が見つからない時) */
			constexpr int PANIC_RUN_RETRY = 8;
			/** 1 周(ラジアン) */
			constexpr float FULL_TURN_RAD = 6.2831853f;

			/** ベビーカーのモデルの場所 */
			constexpr const char* STROLLER_MODEL_PATH = "Assets/modelData/Visitor/Family/family_models/family_models/BabyStroller/BabyStroller.tkm";
			/** 赤ちゃんのモデルの場所 */
			constexpr const char* BABY_MODEL_PATH = "Assets/modelData/Visitor/Family/family_models/family_models/Baby/Baby.tkm";

			/** SetSpawn を呼ばなかった時(試し用)に選ぶ見た目(今までの 5 人) */
			const Visitor::VisitorType DEFAULT_TYPE_LIST[] =
			{
					Visitor::VisitorType::Karen
				,	Visitor::VisitorType::OfficeMan
				,	Visitor::VisitorType::WomanAfro
				,	Visitor::VisitorType::WomanAsian
				,	Visitor::VisitorType::WomanEuro
			};

			/** 映っているかを調べる球の中心の高さ(足から体の真ん中くらいまで) */
			constexpr float CULL_CENTER_HEIGHT = 90.0f;
			/** 映っているかを調べる球の半径(体がすっぽり入るくらい。影が画面に入る分も少し足す) */
			constexpr float CULL_RADIUS = 120.0f;
		}


		bool VisitorCulling::IsVisible(const Vector3& footPosition) const
		{
			// 1. ちがう階の人は描かない
			// ※ 見ている人か、その人が、階段か吹き抜けにいる時は、上と下が見えるので描く
			if (isFloorCulling && layout != nullptr && !isViewerSeeThrough)
			{
				if (layout->FindFloorIndex(footPosition.y) != viewerFloor
					&& !layout->IsSeeThrough(footPosition))
				{
					return false;
				}
			}

			// 2. カメラに映る範囲(視錐台)の外の人は描かない
			// ※ ファインダーのカメラは同じ位置で、ズームで狭くなるだけなので、こちらで外してもファインダーで消えない
			Vector3 center = footPosition;
			center.y += CULL_CENTER_HEIGHT;
			return frustum.IsInside(center, CULL_RADIUS);
		}


		VisitorGroup::VisitorGroup()
			: m_leaderIndex(0)
			, m_random(std::random_device{}())
			, m_pathfinder(nullptr)
			, m_navGrid(nullptr)
			, m_pathFollower(std::make_unique<ai::PathFollower>())
			, m_targetIndex(-1)
			, m_groupState(GroupState::Look)
			, m_lookTimer(0.0f)
			, m_talkTimer(0.0f)
			, m_spawnPosition(Vector3::Zero)
			, m_hasSpawn(false)
			, m_isHoldingHands(false)
			, m_isPanic(false)
		{}


		// ※ Visitor・PathFollower を前方宣言しているので、unique_ptr を消すデストラクタは .cpp に書く
		VisitorGroup::~VisitorGroup()
		{}


		void VisitorGroup::Initialize()
		{
			m_parameter.Initialize(VISITOR_GROUP_PARAMETER_JSON_PATH);
			const VisitorGroupParameter& parameter = m_parameter.Get();

			// メンバーを作る(人数は 1 〜 8 に収める)
			if (m_hasSpawn)
			{
				// VisitorManager が決めた顔ぶれの順に作る(先頭が親)
				const int memberCount = (std::min)(static_cast<int>(m_composition.memberTypeList.size()), MEMBER_COUNT_MAX);
				for (int i = 0; i < memberCount; ++i)
				{
					m_memberList.push_back(std::make_unique<Visitor>(m_composition.memberTypeList[i]));
				}
				m_leaderIndex = 0;
			}
			else
			{
				// 試し用: JSON の人数で、今までの 5 人から等しい確率で選ぶ
				const int memberCount = TClamp<int>::Clamp(parameter.memberCount, MEMBER_COUNT_MIN, MEMBER_COUNT_MAX);
				constexpr int typeCount = static_cast<int>(sizeof(DEFAULT_TYPE_LIST) / sizeof(DEFAULT_TYPE_LIST[0]));
				std::uniform_int_distribution<int> typeRange(0, typeCount - 1);
				for (int i = 0; i < memberCount; ++i)
				{
					m_memberList.push_back(std::make_unique<Visitor>(DEFAULT_TYPE_LIST[typeRange(m_random)]));
				}
				// 真ん中の人を親にする
				m_leaderIndex = memberCount / 2;
			}

			// 顔ぶれが空でも壊れないように(誰もいない組は何もしない)
			if (m_memberList.empty()) return;

			// 手をつなぐか決める(親が変わることがあるので、立ち位置を決める前)
			InitHoldHands();

			// 立ち位置を決めて置いてから作る(キャラクターコントローラーは、InitializePhysics で置いた位置に作られる)
			// ※ 物理の世界への登録はメインスレッドでしかできないので、ここではしない
			MakeSlotList();
			PlaceMembers(false);
			for (auto& member : m_memberList)
			{
				member->StartWithoutPhysics();
			}

			m_layoutParameter = parameter;

			// 最初は立ち止まっているところから(グループごとに歩き出す時間がずれるように、見る時間をランダムに決める)
			StartLook();

			// ベビーカーがある組は、ベビーカーを作って親の前に置く
			if (m_composition.hasStroller)
			{
				debug::ScopedLoadTime loadTime("Stroller Model Init");
				InitStroller();
				UpdateStroller();
			}
		}


		void VisitorGroup::InitializePhysics()
		{
			for (auto& member : m_memberList)
			{
				member->InitCharacterController();
			}
		}


		void VisitorGroup::Update()
		{
			// 誰もいない組は何もしない(親がいないため)
			if (m_memberList.empty()) return;

			const VisitorGroupParameter& parameter = m_parameter.Get();
			const float deltaTime = util::WorldTime::GetDeltaTime();

			// ImGui で並び方の値を変えたら、並び直す(調整用)
			if (IsLayoutChanged(parameter))
			{
				ApplyLayoutChange(parameter);
				m_layoutParameter = parameter;
			}

			// 頭脳(グループ)が、メンバーの入力を決める
			// ※ メンバーの Update(ステートマシン)より先に決める
			if (m_isPanic)
			{
				// パニックの間は、走り回る(話さない)
				UpdatePanicLeader(deltaTime);
				UpdateFollowers();
			}
			else
			{
				UpdateLeader(deltaTime);
				UpdateFollowers();
				UpdateTalk(deltaTime);
			}

			for (auto& member : m_memberList)
			{
				member->Update();
			}

			// ベビーカーは、親が動いた後に置く(先に置くと、1 フレーム遅れてずれて見える)
			UpdateStroller();
		}


		int VisitorGroup::Render(RenderContext& rc, const VisitorCulling& culling)
		{
			int drawCount = 0;
			for (auto& member : m_memberList)
			{
				// 映っていない人は、描画に登録しない(画面用・ファインダー用・影用のどれにも描かれない)
				if (!culling.IsVisible(member->GetTransform().GetWorldPosition())) continue;
				member->Render(rc);
				drawCount++;
			}

			// ベビーカーと赤ちゃんは、押している親(先頭の人)が映っている時だけ描く
			if (m_memberList.empty()) return drawCount;
			if (!culling.IsVisible(m_memberList.front()->GetTransform().GetWorldPosition())) return drawCount;
			if (m_strollerRender) m_strollerRender->Draw(rc);
			if (m_babyRender) m_babyRender->Draw(rc);
			return drawCount;
		}


		void VisitorGroup::SetSpawn(const Vector3& position, const GroupComposition& composition)
		{
			m_spawnPosition = position;
			m_composition = composition;
			m_hasSpawn = true;
		}


		void VisitorGroup::SetNavigation(const ai::Pathfinder* pathfinder, const ai::NavGrid* navGrid)
		{
			m_pathfinder = pathfinder;
			m_navGrid = navGrid;
			// 地図はふらつきの壁チェックに使う(今はふらつかせていない)
			m_pathFollower->SetNavGrid(navGrid);
		}


		void VisitorGroup::MakeSlotList()
		{
			const int memberCount = static_cast<int>(m_memberList.size());

			// 親の立ち位置は (0, 0, 0)
			m_slotList.assign(memberCount, Vector3::Zero);
			// 手をつなぐ時は、相手は親の横(出す時の親は回っていないので、そのままの位置)
			if (m_isHoldingHands)
			{
				const int partnerIndex = 1 - m_leaderIndex;
				m_slotList[partnerIndex] = m_parameter.Get().holdHandsOffset;
				return;
			}

			// 決まった立ち位置の一覧(親とも重ならないように、最初から親を入れておく)
			std::vector<Vector3> placedList = { Vector3::Zero };

			// 4 つの扇形を混ぜて、最初の 4 人に 1 つずつ配る(全部の扇形に、必ず 1 人以上入る)
			std::vector<int> quadrantList = { 0, 1, 2, 3 };
			std::shuffle(quadrantList.begin(), quadrantList.end(), m_random);
			// 5 人目からは、ランダムな扇形
			std::uniform_int_distribution<int> quadrantRange(0, QUADRANT_NUM - 1);

			// 親を除いて、何人目か
			int order = 0;
			for (int i = 0; i < memberCount; ++i)
			{
				if (i == m_leaderIndex) continue;

				const int quadrant = (order < QUADRANT_NUM) ? quadrantList[order] : quadrantRange(m_random);
				++order;

				m_slotList[i] = MakeSlot(quadrant, placedList);
				placedList.push_back(m_slotList[i]);
			}
		}


		Vector3 VisitorGroup::MakeSlot(const int quadrant, const std::vector<Vector3>& placedList)
		{
			const VisitorGroupParameter& parameter = m_parameter.Get();

			// 角度：扇形の中でランダム(端は少し空ける)
			const float startDeg = quadrant * QUADRANT_ANGLE_DEG + SECTOR_MARGIN_DEG;
			const float endDeg = (quadrant + 1) * QUADRANT_ANGLE_DEG - SECTOR_MARGIN_DEG;
			std::uniform_real_distribution<float> angleRange(startDeg, endDeg);

			// 距離：山の形(正規分布)。平均は半径の 6 割、ばらつきが scatter
			const float scatter = (std::max)(parameter.scatter, SCATTER_MIN);
			std::normal_distribution<float> distanceRange(parameter.groupRadius * AVERAGE_DISTANCE_RATE, scatter);
			const float minDistance = parameter.groupRadius * MIN_DISTANCE_RATE;

			Vector3 slot = Vector3::Zero;
			for (int retry = 0; retry < MAX_RETRY; ++retry)
			{
				const float angle = Math::DegToRad(angleRange(m_random));
				// 山のすそは長いので、半径の 3 割 〜 半径 に収める
				const float distance = TClamp<float>::Clamp(distanceRange(m_random), minDistance, parameter.groupRadius);
				slot = Vector3(std::cos(angle) * distance, 0.0f, std::sin(angle) * distance);

				if (IsFarFromOthers(slot, placedList, parameter.minSpacing)) break;
			}

			// 引き直しても見つからなければ、最後の場所で妥協する(当たり判定ができたら押し合いでずれる)
			return slot;
		}


		bool VisitorGroup::IsFarFromOthers(const Vector3& slot, const std::vector<Vector3>& placedList, const float minSpacing) const
		{
			const float minSpacingSq = minSpacing * minSpacing;
			for (const Vector3& placed : placedList)
			{
				Vector3 diff = slot - placed;
				if (diff.LengthSq() < minSpacingSq) return false;
			}
			return true;
		}


		void VisitorGroup::PlaceMembers(const bool isStarted)
		{
			const Vector3& center = GetSpawnPosition(m_parameter.Get());

			for (size_t i = 0; i < m_memberList.size(); ++i)
			{
				Vector3 position = center + m_slotList[i];
				// 立ち位置が通れないマス(吹き抜けの上・壁の中)なら、親と同じ所に出す(当たり判定で押し合ってずれる)
				if (m_navGrid != nullptr && m_navGrid->IsBuilt() && m_navGrid->IsBlockedAt(position))
				{
					position = center;
				}

				// Start の後は Warp(キャラクターコントローラーの位置も一緒に動かす)
				if (isStarted)
				{
					m_memberList[i]->Warp(position);
					continue;
				}
				m_memberList[i]->SetPosition(position);
			}
		}


		bool VisitorGroup::IsLayoutChanged(const VisitorGroupParameter& parameter) const
		{
			const Vector3 positionDiff = parameter.groupPosition - m_layoutParameter.groupPosition;

			const bool isRadiusChanged = parameter.groupRadius != m_layoutParameter.groupRadius;
			const bool isScatterChanged = parameter.scatter != m_layoutParameter.scatter;
			const bool isSpacingChanged = parameter.minSpacing != m_layoutParameter.minSpacing;
			// ※ SetSpawn で場所を決めた組は、JSON の groupPosition を変えても動かさない(全部の組が同じ場所に集まるため)
			const bool isPositionChanged = !m_hasSpawn && positionDiff.LengthSq() > 0.0f;

			return isRadiusChanged || isScatterChanged || isSpacingChanged || isPositionChanged;
		}


		void VisitorGroup::ApplyLayoutChange(const VisitorGroupParameter& parameter)
		{
			// 立ち位置を決め直す(ほかの人は、新しい立ち位置へ歩いていく)
			MakeSlotList();

			const Vector3 positionDiff = parameter.groupPosition - m_layoutParameter.groupPosition;
			if (m_hasSpawn || positionDiff.LengthSq() <= 0.0f) return;

			// 位置が変わった時だけ、全員をワープして、立ち止まるところからやり直す
			PlaceMembers(true);
			m_pathFollower->Clear();
			StartLook();
		}


		const Vector3& VisitorGroup::GetSpawnPosition(const VisitorGroupParameter& parameter) const
		{
			return m_hasSpawn ? m_spawnPosition : parameter.groupPosition;
		}


		void VisitorGroup::UpdateLeader(const float deltaTime)
		{
			Visitor& leader = GetLeader();

			// 立ち止まって見ている間は、時間が来たら次の美術品へ
			if (m_groupState == GroupState::Look)
			{
				leader.SetMoveInput(Vector3::Zero, 0.0f);

				m_lookTimer -= deltaTime;
				if (m_lookTimer > 0.0f) return;

				// 道順が見つからなければ、少し待ってから探し直す
				if (!StartMoveToNextTarget()) m_lookTimer = RETRY_MOVE_TIME;
				return;
			}

			// 歩いている間は、道順を辿る
			const Vector3& position = leader.GetTransform().GetWorldPosition();
			m_pathFollower->Update(position, deltaTime);

			// 詰まったら、詰まった所を避けて求め直す。続けて詰まりすぎたら、別の美術品へ
			if (m_pathFollower->IsStuck())
			{
				std::vector<Vector3> path;
				const std::vector<ai::AvoidArea> avoidList = { m_pathFollower->GetAvoidArea() };
				if (m_pathFollower->IsGiveUp()
					|| !m_pathfinder->FindPath(position, m_targetList[m_targetIndex], path, avoidList))
				{
					// 別の美術品が見つからなければ、少し立ち止まってから探し直す
					if (!StartMoveToNextTarget())
					{
						StartLook();
						m_lookTimer = RETRY_MOVE_TIME;
					}
					leader.SetMoveInput(Vector3::Zero, 0.0f);
					return;
				}
				m_pathFollower->RetryPath(path);
				m_pathFollower->Update(position, deltaTime);
			}

			// 着いたら、立ち止まって見る
			if (m_pathFollower->IsArrived())
			{
				StartLook();
				leader.SetMoveInput(Vector3::Zero, 0.0f);
				return;
			}

			leader.SetMoveInput(m_pathFollower->GetDirection(), m_pathFollower->GetMoveAmount());
		}


		void VisitorGroup::UpdateFollowers()
		{
			const Vector3& leaderPosition = GetLeader().GetTransform().GetWorldPosition();
			// 立ち止まっている間は、全員で今の美術品の方を向く(パニックの間は向かない)
			const bool isLooking = !m_isPanic && m_groupState == GroupState::Look && m_targetIndex >= 0;

			for (int i = 0; i < static_cast<int>(m_memberList.size()); ++i)
			{
				Visitor& member = *m_memberList[i];
				const Vector3& position = member.GetTransform().GetWorldPosition();

				// 向く方向(歩いている間は、進む方向を向くので 0 にしておく)
				Vector3 lookDirection = Vector3::Zero;
				if (isLooking)
				{
					lookDirection = m_targetList[m_targetIndex] - position;
					lookDirection.y = 0.0f;
				}
				member.SetLookDirection(lookDirection);

				// 親は道順を辿るので、ついていかない
				if (i == m_leaderIndex) continue;

				// 手をつないでいる時は、親の横についていく
				if (m_isHoldingHands)
				{
					UpdateHoldHandsFollower(member);
					continue;
				}

				// 親の位置 + 自分の立ち位置 へ向かう
				Vector3 toSlot = leaderPosition + m_slotList[i] - position;
				toSlot.y = 0.0f;
				const float distance = toSlot.Length();

				// 着いていたら止まる
				if (distance < FOLLOW_ARRIVE_RADIUS)
				{
					member.SetMoveInput(Vector3::Zero, 0.0f);
					continue;
				}

				// 近いほどゆっくり、離れていたら少し早足(ぴったり止まれるように、追いつけるように)
				const float amount = TClamp<float>::Clamp(distance / FOLLOW_SLOW_RADIUS, FOLLOW_AMOUNT_MIN, FOLLOW_AMOUNT_MAX);
				toSlot.Normalize();
				SetFollowerMove(member, toSlot, amount);
			}
		}


		void VisitorGroup::UpdateTalk(const float deltaTime)
		{
			m_talkTimer -= deltaTime;
			if (m_talkTimer > 0.0f) return;

			const VisitorGroupParameter& parameter = m_parameter.Get();
			m_talkTimer = parameter.talkSwitchTime;

			// 1人ひとり、話すかをくじで決める
			std::bernoulli_distribution talkRange(TClamp<float>::Clamp(parameter.talkRate, 0.0f, 1.0f));
			std::vector<bool> talkingList(m_memberList.size(), false);
			int talkingCount = 0;
			for (size_t i = 0; i < talkingList.size(); ++i)
			{
				talkingList[i] = talkRange(m_random);
				if (talkingList[i]) ++talkingCount;
			}

			// 1人だけで話していると独り言に見えるので、その時は誰も話さない
			if (talkingCount == 1) talkingList.assign(talkingList.size(), false);

			for (size_t i = 0; i < m_memberList.size(); ++i)
			{
				m_memberList[i]->SetTalking(talkingList[i]);
			}
		}


		bool VisitorGroup::StartMoveToNextTarget()
		{
			// 道順を求めるものか、美術品が無ければ歩けない(立っているだけ)
			if (m_pathfinder == nullptr || m_targetList.empty()) return false;

			// 次の美術品をランダムに選ぶ(今と同じ美術品は避ける)
			const int targetCount = static_cast<int>(m_targetList.size());
			std::uniform_int_distribution<int> targetRange(0, targetCount - 1);
			int nextIndex = targetRange(m_random);
			if (targetCount > 1 && nextIndex == m_targetIndex) nextIndex = (nextIndex + 1) % targetCount;

			// 親の位置から道順を求める
			// ※ 壁に掛かった絵は通れないマスにあるが、Pathfinder が一番近い通れるマスに置き換える
			const Vector3& position = GetLeader().GetTransform().GetWorldPosition();
			std::vector<Vector3> path;
			if (!m_pathfinder->FindPath(position, m_targetList[nextIndex], path)) return false;

			m_pathFollower->SetPath(path);
			m_targetIndex = nextIndex;
			m_groupState = GroupState::Move;
			return true;
		}


		void VisitorGroup::StartLook()
		{
			const VisitorGroupParameter& parameter = m_parameter.Get();

			// 見る時間をランダムに決める(最大が最小より小さくても壊れないように)
			const float lookTimeMax = (std::max)(parameter.lookTimeMin, parameter.lookTimeMax);
			std::uniform_real_distribution<float> lookTimeRange(parameter.lookTimeMin, lookTimeMax);

			m_lookTimer = lookTimeRange(m_random);
			m_groupState = GroupState::Look;
			m_pathFollower->Clear();
		}


		void VisitorGroup::SetPanic(const bool isPanic)
		{
			if (m_isPanic == isPanic) return;
			m_isPanic = isPanic;

			for (auto& member : m_memberList)
			{
				member->SetPanicking(isPanic);
				// パニックの間は話さない(戻った後は、次に選び直すまで黙っている)
				member->SetTalking(false);
			}

			if (m_memberList.empty()) return;

			if (isPanic)
			{
				// 今の道順は捨てて、すぐに走り出す
				m_pathFollower->Clear();
				StartPanicRun();
				return;
			}

			// 収まったら、その場で少し立ち止まってから、また美術品を見に行く
			StartLook();
			m_talkTimer = 0.0f;
		}


		void VisitorGroup::UpdatePanicLeader(const float deltaTime)
		{
			Visitor& leader = GetLeader();
			const Vector3& position = leader.GetTransform().GetWorldPosition();

			// 道順があれば辿る
			if (m_pathFollower->HasPath())
			{
				m_pathFollower->Update(position, deltaTime);
			}

			// 着いた・詰まった・道順が無い時は、別の場所へ走り出す(止まらずに走り回る)
			if (!m_pathFollower->HasPath() || m_pathFollower->IsArrived() || m_pathFollower->IsStuck())
			{
				if (!StartPanicRun())
				{
					// 走る場所が見つからなければ、次のフレームで選び直す
					leader.SetMoveInput(Vector3::Zero, 0.0f);
					return;
				}
				m_pathFollower->Update(position, deltaTime);
			}

			leader.SetMoveInput(m_pathFollower->GetDirection(), m_pathFollower->GetMoveAmount());
		}


		bool VisitorGroup::StartPanicRun()
		{
			// 道順を求めるものが無ければ、走れない(その場で慌てるだけ)
			if (m_pathfinder == nullptr) return false;

			const VisitorGroupParameter& parameter = m_parameter.Get();
			const float distanceMax = (std::max)(parameter.panicRunDistanceMin, parameter.panicRunDistanceMax);
			std::uniform_real_distribution<float> distanceRange(parameter.panicRunDistanceMin, distanceMax);
			std::uniform_real_distribution<float> angleRange(0.0f, FULL_TURN_RAD);

			// 親のまわりの、ランダムな向きと距離の場所へ走る
			// ※ 壁の中や外の場所は、Pathfinder が一番近い通れるマスに置き換える
			const Vector3& position = GetLeader().GetTransform().GetWorldPosition();
			for (int i = 0; i < PANIC_RUN_RETRY; ++i)
			{
				const float angle = angleRange(m_random);
				const float distance = distanceRange(m_random);
				Vector3 goal = position;
				goal.x += std::cos(angle) * distance;
				goal.z += std::sin(angle) * distance;

				std::vector<Vector3> path;
				if (!m_pathfinder->FindPath(position, goal, path)) continue;
				// 近すぎる場所(すぐ着いてしまう)は選び直す
				if (path.size() < 2) continue;

				m_pathFollower->SetPath(path);
				m_groupState = GroupState::Move;
				return true;
			}
			return false;
		}


		void VisitorGroup::InitStroller()
		{
			// ベビーカーと赤ちゃんは動かないので、アニメーションは無し
			m_strollerRender = std::make_unique<ModelRender>();
			m_strollerRender->Init(STROLLER_MODEL_PATH, nullptr, enModelUpAxisZ, 0);

			m_babyRender = std::make_unique<ModelRender>();
			m_babyRender->Init(BABY_MODEL_PATH, nullptr, enModelUpAxisZ, 0);
		}


		void VisitorGroup::UpdateStroller()
		{
			// ベビーカーが無い組・誰もいない組は何もしない
			if (!m_strollerRender || m_memberList.empty()) return;

			const VisitorGroupParameter& parameter = m_parameter.Get();
			const core::TransformNode& leaderTransform = GetLeader().GetTransform();

			// 親の前の向き
			Vector3 forward = Vector3::Front;
			leaderTransform.GetWorldRotation().Apply(forward);
			forward.y = 0.0f;
			forward.Normalize();

			// 親の前に、少し離して置く
			Vector3 position = leaderTransform.GetWorldPosition();
			position += forward * parameter.strollerDistance;

			// 親と同じ向き(モデルの向きがずれていたら、JSON の角度で直す)
			Quaternion yawFix;
			yawFix.SetRotationDegY(parameter.strollerYawDeg);
			Quaternion rotation;
			rotation.Multiply(leaderTransform.GetWorldRotation(), yawFix);

			m_strollerRender->SetTRS(position, rotation, parameter.strollerScale);
			m_strollerRender->Update();

			// 赤ちゃんは、ベビーカーの中に置く(ずらす量は親の向きで回す。親が曲がっても、中からずれない)
			if (!m_babyRender) return;

			Vector3 babyOffset = parameter.babyOffset;
			leaderTransform.GetWorldRotation().Apply(babyOffset);

			Quaternion babyYawFix;
			babyYawFix.SetRotationDegY(parameter.babyYawDeg);
			Quaternion babyRotation;
			babyRotation.Multiply(leaderTransform.GetWorldRotation(), babyYawFix);

			m_babyRender->SetTRS(position + babyOffset, babyRotation, parameter.babyScale);
			m_babyRender->Update();
		}


		void VisitorGroup::InitHoldHands()
		{
			m_isHoldingHands = false;

			// 2 人のカップルで、2 人とも手をつなぐアニメーションを持っている時だけ
			if (m_composition.type != GroupType::Couple || m_memberList.size() != 2) return;
			for (const auto& member : m_memberList)
			{
				if (!Visitor::CanHoldHands(member->GetType())) return;
			}

			// 見た目の番号が小さい方を親にする(相手が立つ側を、いつも同じにする)
			m_leaderIndex = (m_memberList[0]->GetType() <= m_memberList[1]->GetType()) ? 0 : 1;

			m_isHoldingHands = true;
			for (auto& member : m_memberList)
			{
				member->SetHoldingHands(true);
			}
		}


		void VisitorGroup::UpdateHoldHandsFollower(Visitor& member)
		{
			Visitor& leader = GetLeader();
			const core::TransformNode& leaderTransform = leader.GetTransform();

			// 立つ位置は、親の向きで回す(親が曲がっても、いつも同じ側にいる)
			Vector3 offset = m_parameter.Get().holdHandsOffset;
			leaderTransform.GetWorldRotation().Apply(offset);

			Vector3 toSlot = leaderTransform.GetWorldPosition() + offset - member.GetTransform().GetWorldPosition();
			toSlot.y = 0.0f;

			// 親と同じ向き・同じ速さで歩く(離れると手が届かないので、ずれた分だけ寄せる)
			Vector3 move = leader.GetMoveDirection() * leader.GetMoveAmount();
			if (toSlot.Length() >= FOLLOW_ARRIVE_RADIUS)
			{
				move += toSlot * (1.0f / FOLLOW_SLOW_RADIUS);
			}
			move.y = 0.0f;

			const float amount = (std::min)(move.Length(), FOLLOW_AMOUNT_MAX);
			if (amount <= 0.0f)
			{
				member.SetMoveInput(Vector3::Zero, 0.0f);
				return;
			}

			move.Normalize();
			SetFollowerMove(member, move, amount);
		}


		void VisitorGroup::SetFollowerMove(Visitor& member, const Vector3& direction, const float amount) const
		{
			if (m_navGrid != nullptr && m_navGrid->IsBuilt())
			{
				const Vector3& position = member.GetTransform().GetWorldPosition();
				const Vector3 ahead = position + direction * FOLLOW_EDGE_LOOKAHEAD;
				// 今は通れるマスにいて、少し先が通れないマスなら、そこで止まる
				if (!m_navGrid->IsBlockedAt(position) && m_navGrid->IsBlockedAt(ahead))
				{
					member.SetMoveInput(Vector3::Zero, 0.0f);
					return;
				}
			}
			member.SetMoveInput(direction, amount);
		}
	}
}
