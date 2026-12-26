/**
 * @file GuardController.cpp
 * @brief 警備員をまとめて持つクラス
 */
#include "stdafx.h"
#include "GuardController.h"
#include "Guard.h"
#include "Source/Stage/StageLayout.h"
#include "Source/Util/JsonConverter.h"
#include "Source/Util/WorldTime.h"
#include "Source/AI/Navigation/Pathfinder.h"
#include "Source/AI/Navigation/PathFollower.h"
#include "Source/AI/Navigation/NavGrid.h"
#include <algorithm>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <vector>


namespace app
{
	namespace actor
	{
		namespace
		{
			/** ステージの構造が無い時の階(全部 1F 扱い) */
			constexpr int DEFAULT_FLOOR = 0;
			/** 走る方向の長さがこれより小さければ、止まっているとみなす */
			constexpr float MOVE_AMOUNT_THRESHOLD = 0.01f;
			/** 続けて詰まりすぎた時に、立ち止まる時間(秒) */
			constexpr float GIVE_UP_WAIT_TIME = 1.0f;
			
			/** 増援を隠しておく深さ */
			constexpr float HIDE_DEPTH = 1000.0f;
			/** 増援が出てくるまでの時間の初期値(秒) */
			constexpr float DEFAULT_REINFORCEMENT_DELAY = 3.0f;
			/** JSON に protectCount が無い警備員が、主人公を守れる回数(フロアを見ている人・ミッションを出す人は 1 回ずつ) */
			constexpr int DEFAULT_PROTECT_COUNT = 1;
			/** JSON に patrolRadius が無い時の、像のまわりを歩く円の半径 */
			constexpr float DEFAULT_PATROL_RADIUS = 230.0f;
			/** 1 周の角度(度) */
			constexpr float FULL_TURN_DEG = 360.0f;
			/** 半周の角度(度。前のフレームとの角度の差を -180 ~ 180 にする) */
			constexpr float HALF_TURN_DEG = 180.0f;
			/** 通れるマスを探す時に、何マス先まで探すか */
			constexpr int OPEN_CELL_SEARCH_RADIUS = 5;

			/** JSON に escortExit が無い時の、悪党を連れていく非常口(主人公の最初の場所に一番近い、東の部屋の南) */
			const Vector3 DEFAULT_ESCORT_EXIT(2205.0f, 0.0f, 130.0f);
			/** 捕まえる時に立つ所を探す角度(度)。今いる側に近い順 */
			constexpr float CUFF_ANGLE_LIST[] = { 0.0f, 45.0f, -45.0f, 90.0f, -90.0f, 135.0f, -135.0f, 180.0f };
			/** 立つ所に着いたとみなす距離 */
			constexpr float CUFF_POSITION_TOLERANCE = 8.0f;
			/** 立つ所へ動く速さ = 距離 × これ + 下限の速さ */
			constexpr float CUFF_POSITION_SPEED_GAIN = 6.0f;
			constexpr float CUFF_POSITION_MIN_SPEED = 60.0f;
			/** 悪党が背中を向け終わるまで待つ時間(秒) */
			constexpr float CUFF_TURN_TIME = 0.4f;
			/** 立つ所に着けなくても、捕まえるアニメーションを始める時間(秒) */
			constexpr float CUFF_POSITION_TIME_LIMIT = 1.5f;
			/** 連れていく時の速さ = (悪党との距離 - escortDistance) × これ */
			constexpr float ESCORT_SPEED_GAIN = 4.0f;
			/** これより遅くなるなら、止まる */
			constexpr float ESCORT_MIN_SPEED = 20.0f;
			/** これより離れたら、道順を求めて追いつく */
			constexpr float ESCORT_PATH_DISTANCE = 300.0f;
			/** 悪党がこちらへ歩いてくる時に、横へよける距離と速さ */
			constexpr float ESCORT_AVOID_DISTANCE = 110.0f;
			constexpr float ESCORT_AVOID_SPEED = 180.0f;
			/** 悪党がこちらへ歩いてきているとみなす、向きの近さ(1 = まっすぐこちら) */
			constexpr float ESCORT_AVOID_DOT = 0.4f;
			/** 1 フレームでこれより動いていなければ、悪党は止まっているとみなす */
			constexpr float ESCORT_MOVE_THRESHOLD = 0.1f;


			/**
			 * @brief 通れないマスにある場所を、一番近い通れるマスの真ん中へずらす
			 * @param navGrid 地図(nullptr なら、ずらさない)
			 * @param position 場所
			 * @return 通れる場所(元が通れる時や、近くに通れるマスが無い時は、元の場所のまま)
			 * @details 増援の出てくる場所が壁やドアに重なっていると、出てきた瞬間に挟まって動けなくなるため
			 */
			Vector3 MoveToOpenCell(const ai::NavGrid* navGrid, const Vector3& position)
			{
				if (navGrid == nullptr) return position;

				int cellX = 0;
				int cellZ = 0;
				if (!navGrid->WorldToCell(position, cellX, cellZ)) return position;
				if (!navGrid->IsBlocked(cellX, cellZ)) return position;

				// 元のマスを囲む輪を、1 マスずつ広げながら探す(同じ輪の中では、近い方を選ぶ)
				for (int radius = 1; radius <= OPEN_CELL_SEARCH_RADIUS; ++radius)
				{
					int bestX = 0;
					int bestZ = 0;
					int bestDistSq = INT_MAX;
					for (int offsetZ = -radius; offsetZ <= radius; ++offsetZ)
					{
						for (int offsetX = -radius; offsetX <= radius; ++offsetX)
						{
							// 輪の上のマスだけ調べる(内側は前の輪で調べ終わっている)
							if (std::abs(offsetX) != radius && std::abs(offsetZ) != radius) continue;
							if (navGrid->IsBlocked(cellX + offsetX, cellZ + offsetZ)) continue;

							const int distSq = offsetX * offsetX + offsetZ * offsetZ;
							if (distSq < bestDistSq)
							{
								bestDistSq = distSq;
								bestX = cellX + offsetX;
								bestZ = cellZ + offsetZ;
							}
						}
					}
					if (bestDistSq != INT_MAX)
					{
						Vector3 openPosition = navGrid->CellToWorld(bestX, bestZ);
						openPosition.y = position.y;
						return openPosition;
					}
				}
				return position;
			}
		}


		GuardController::GuardController()
			: m_layout(nullptr)
			, m_pathfinder(nullptr)
			, m_navGrid(nullptr)
			, m_chaseTargetList()
			, m_escortExit(DEFAULT_ESCORT_EXIT)
			, m_isAlarm(false)
			, m_reinforcementDelay(DEFAULT_REINFORCEMENT_DELAY)
			, m_reinforcementTimer(0.0f)
		{}


		GuardController::~GuardController()
		{}


		void GuardController::Initialize(const char* spawnFilePath, const stage::StageLayout* layout)
		{
			m_layout = layout;
			m_guardList.clear();

			nlohmann::json json;
			if (!util::JsonConverter::LoadFile(spawnFilePath, json)) return;
			if (!json.contains("guards") || !json["guards"].is_array()) return;

			for (const nlohmann::json& item : json["guards"])
			{
				AddGuard(
					util::JsonConverter::ToVector3(item, "position"),
					util::JsonConverter::ToFloat(item, "rotationDegY", 0.0f),
					util::JsonConverter::ToInt(item, "missionIndex", NO_MISSION),
					false,
					util::JsonConverter::ToInt(item, "protectCount", DEFAULT_PROTECT_COUNT));

				// 像のまわりを歩く(書いた警備員だけ)。最初は右回りで、1 周したら逆回りになる
				if (item.contains("patrolCenter"))
				{
					GuardEntry& entry = m_guardList.back();
					entry.hasPatrol = true;
					entry.patrolCenter = util::JsonConverter::ToVector3(item, "patrolCenter");
					entry.patrolRadius = util::JsonConverter::ToFloat(item, "patrolRadius", DEFAULT_PATROL_RADIUS);
				}
			}

			// 捕まえた悪党を連れていく非常口
			if (json.contains("escortExit")) m_escortExit = util::JsonConverter::ToVector3(json, "escortExit");

			// 増援(警報が鳴ってから出てくる。読み込みの時に作っておいて、出てくるまで隠しておく)
			// ※ 鳴った瞬間に作ると、モデルを作る時間(Debug で 1 体約 1 秒)だけ画面が止まるため
			m_reinforcementDelay = util::JsonConverter::ToFloat(json, "reinforcementDelay", DEFAULT_REINFORCEMENT_DELAY);
			if (json.contains("reinforcements") && json["reinforcements"].is_array())
			{
				for (const nlohmann::json& item : json["reinforcements"])
				{
					AddGuard(
						util::JsonConverter::ToVector3(item, "position"),
						util::JsonConverter::ToFloat(item, "rotationDegY", 0.0f),
						NO_MISSION,
						true,
						util::JsonConverter::ToInt(item, "protectCount", 0));
				}
			}
		}


		void GuardController::SetNavigation(const ai::Pathfinder* pathfinder, const ai::NavGrid* navGrid)
		{
			m_pathfinder = pathfinder;
			m_navGrid = navGrid;
			for (GuardEntry& entry : m_guardList)
			{
				entry.pathFollower->SetNavGrid(navGrid);
			}
		}


		void GuardController::SetAlarm(const bool isAlarm)
		{
			// 鳴り始めた時だけ、増援が出てくるまでの時間を数え始める
			if (isAlarm && !m_isAlarm) m_reinforcementTimer = m_reinforcementDelay;
			m_isAlarm = isAlarm;
		}


		void GuardController::Update()
		{
			// 警備員はスローモーションにしない(ステートマシンと同じ)
			const float deltaTime = g_gameTime->GetFrameDeltaTime();

			// 時間が来たら、増援を出す
			UpdateReinforcement(deltaTime);

			for (GuardEntry& entry : m_guardList)
			{
				// 隠れている増援は、更新しない(床の下で落ちていかないように)
				if (!entry.isActive) continue;

				// 捕まえに行っている時間を数える(長すぎたら、追いついたことにする。IsArrestReached)
				if (entry.arrestStep == ArrestStep::Chase) entry.arrestTimer += deltaTime;

				// 走る方向を決めてから更新する(ステートマシンが、走る・待機を選ぶ)
				UpdateMove(entry, deltaTime);
				entry.guard->Update();
			}
		}


		void GuardController::UpdateMove(GuardEntry& entry, const float deltaTime)
		{
			Guard& guard = *entry.guard;
			const Vector3& position = guard.GetTransform().GetWorldPosition();

			// 悪党に追いついた後は、捕まえて非常口へ連れていく(警報が鳴っても続ける)
			if (entry.arrestStep > ArrestStep::Chase)
			{
				UpdateArrest(entry);
				return;
			}

			// 歩く・見ている範囲は、持ち場で立っている時だけ(UpdatePatrol で戻す)
			guard.SetWalking(false);
			guard.SetSightActive(false);

			// 道順を求めるものが無ければ、追いかけない(持ち場の動きだけ)
			if (m_pathfinder == nullptr)
			{
				UpdatePatrol(entry, deltaTime);
				return;
			}

			// 1. 証拠写真をもらった悪党か、絵を持った悪党がいれば、その悪党へ走る
			Vector3 target;
			if (FindChaseTarget(entry, target))
			{
				if (entry.mode != MoveMode::Chase)
				{
					// 追いかけ始め: すぐに道順を求める。話している相手の方を向くのもやめる
					entry.mode = MoveMode::Chase;
					// 持ち場に戻ったら、像から見た角度を測り直す(離れている間に動いた分を、回った角度に入れない)
					entry.hasPatrolPrevAngle = false;
					entry.repathTimer = 0.0f;
					entry.waitTimer = 0.0f;
					guard.ClearFaceDirection();
				}

				MoveToTarget(entry, target, deltaTime);
				return;
			}

			// 2. 追いかける悪党がいなくなったら、元の場所へ戻る
			if (entry.mode == MoveMode::Chase)
			{
				entry.mode = StartPath(entry, entry.homePosition) ? MoveMode::Return : MoveMode::Stay;
			}

			if (entry.mode == MoveMode::Return)
			{
				entry.pathFollower->Update(position, deltaTime);
				if (!entry.pathFollower->IsArrived() && entry.pathFollower->HasPath())
				{
					guard.SetMoveDirection(entry.pathFollower->GetDirection() * entry.pathFollower->GetMoveAmount());
					return;
				}
				// 着いたら止まって、元の向きへ戻る(像のまわりを歩く警備員は、そのまま歩き出す)
				entry.pathFollower->Clear();
				entry.mode = MoveMode::Stay;
				if (!entry.hasPatrol) guard.SetFaceDirection(entry.homeForward);
			}

			// 3. 元の場所で立っている(増援は、出てきた所に戻ったら消える)
			if (entry.isReinforcement)
			{
				Hide(entry);
				return;
			}
			UpdatePatrol(entry, deltaTime);
		}


		void GuardController::UpdatePatrol(GuardEntry& entry, const float deltaTime)
		{
			Guard& guard = *entry.guard;

			// 持ち場では、見ている範囲を調べる
			guard.SetSightActive(true);
			guard.SetMoveDirection(Vector3::Zero);
			if (!entry.hasPatrol) return;

			// 話している間(主人公の方を向いている間)と、差し出している間は止まる
			if (guard.GetFaceDirection().LengthSq() > 0.0f || guard.IsOffering()) return;

			const GuardParameter& parameter = guard.GetParameter();
			// 像から見た今の角度(Z+ が 0、X+ が +90 度)
			const Vector3& position = guard.GetTransform().GetWorldPosition();
			const float angleRad = std::atan2(position.x - entry.patrolCenter.x, position.z - entry.patrolCenter.z);
			const float angleDeg = Math::RadToDeg(angleRad);

			// 前のフレームから、今の向きにどれだけ回ったかを足す(逆に戻った分は引く)
			// 1 周したら、回る向きを逆にする
			if (entry.hasPatrolPrevAngle)
			{
				float deltaDeg = angleDeg - entry.patrolPrevAngleDeg;
				// -180 ~ 180 をまたいだ時に、1 周分の差にならないようにする
				if (deltaDeg > HALF_TURN_DEG) deltaDeg -= FULL_TURN_DEG;
				if (deltaDeg < -HALF_TURN_DEG) deltaDeg += FULL_TURN_DEG;
				entry.patrolTurnedDeg += deltaDeg * entry.patrolSign;
				if (entry.patrolTurnedDeg >= FULL_TURN_DEG)
				{
					entry.patrolSign = -entry.patrolSign;
					entry.patrolTurnedDeg = 0.0f;
				}
			}
			entry.patrolPrevAngleDeg = angleDeg;
			entry.hasPatrolPrevAngle = true;

			// 回る向きへ少し先の円の上を目指す
			// ※ 円から外れていても(戻ってきた時など)、目指す所が円の上なので、少しずつ円に乗る
			const float targetRad = angleRad + entry.patrolSign * Math::DegToRad(parameter.patrolLeadDeg);
			const Vector3 target(
				entry.patrolCenter.x + std::sin(targetRad) * entry.patrolRadius,
				position.y,
				entry.patrolCenter.z + std::cos(targetRad) * entry.patrolRadius);

			Vector3 direction = target - position;
			direction.y = 0.0f;
			if (direction.LengthSq() < MOVE_AMOUNT_THRESHOLD * MOVE_AMOUNT_THRESHOLD) return;
			direction.Normalize();

			guard.SetWalking(true);
			guard.SetMoveDirection(direction);
		}


		const Guard* GuardController::GetGuard(const int index) const
		{
			if (index < 0 || index >= static_cast<int>(m_guardList.size())) return nullptr;
			return m_guardList[index].guard.get();
		}


		void GuardController::MoveToTarget(GuardEntry& entry, const Vector3& target, const float deltaTime)
		{
			Guard& guard = *entry.guard;
			const Vector3& position = guard.GetTransform().GetWorldPosition();

			// あきらめた後は、少し立ち止まる
			if (entry.waitTimer > 0.0f)
			{
				entry.waitTimer -= deltaTime;
				guard.SetMoveDirection(Vector3::Zero);
				return;
			}

			entry.repathTimer -= deltaTime;
			if (entry.pathFollower->IsStuck())
			{
				// 続けて詰まりすぎたら、道順を捨てて立ち止まる(その後、最初から追い直す)
				if (entry.pathFollower->IsGiveUp())
				{
					entry.pathFollower->Clear();
					entry.waitTimer = GIVE_UP_WAIT_TIME;
					guard.SetMoveDirection(Vector3::Zero);
					return;
				}
				// 詰まった所を避けて求め直す
				StartPath(entry, target);
				entry.repathTimer = guard.GetParameter().chaseRepathInterval;
			}
			else if (entry.repathTimer <= 0.0f || !entry.pathFollower->HasPath())
			{
				// 悪党は動くので、ときどき道順を求め直す(詰まりの計測は続ける)
				StartPath(entry, target, true);
				entry.repathTimer = guard.GetParameter().chaseRepathInterval;
			}

			entry.pathFollower->Update(position, deltaTime);

			// 道順の終わりまで来たら、悪党へまっすぐ向かう(最後の数歩で止まらないように)
			Vector3 direction = entry.pathFollower->GetDirection();
			if (entry.pathFollower->IsArrived() || entry.pathFollower->GetMoveAmount() < MOVE_AMOUNT_THRESHOLD)
			{
				direction = target - position;
			}
			direction.y = 0.0f;
			guard.SetMoveDirection(direction);
		}


		bool GuardController::FindChaseTarget(const GuardEntry& entry, Vector3& outTarget) const
		{
			// 証拠写真をもらった悪党がいれば、その悪党だけを追いかける
			if (entry.arrestStep == ArrestStep::Chase)
			{
				outTarget = entry.arrestTarget;
				return true;
			}

			// ほかの階の悪党は追いかけない(床をはさんでいるため)
			const Vector3& position = entry.guard->GetTransform().GetWorldPosition();
			float nearestDistanceSq = FLT_MAX;
			bool isFound = false;
			for (const Vector3& target : m_chaseTargetList)
			{
				if (ToFloorIndex(target.y) != entry.floor) continue;
				const float distanceSq = (target - position).LengthSq();
				if (distanceSq < nearestDistanceSq)
				{
					nearestDistanceSq = distanceSq;
					outTarget = target;
					isFound = true;
				}
			}
			return isFound;
		}


		bool GuardController::StartPath(GuardEntry& entry, const Vector3& goal, const bool isRefresh)
		{
			std::vector<Vector3> path;
			const Vector3& position = entry.guard->GetTransform().GetWorldPosition();
			ai::PathFollower& follower = *entry.pathFollower;

			// 詰まっている時は、詰まった所を避けて求め直す(続けて詰まった回数は残す)
			if (follower.IsStuck())
			{
				const std::vector<ai::AvoidArea> avoidList = { follower.GetAvoidArea() };
				if (!m_pathfinder->FindPath(position, goal, path, avoidList)) return false;
				follower.RetryPath(path);
				return true;
			}

			if (!m_pathfinder->FindPath(position, goal, path)) return false;

			// 追いかけ中の求め直しは、詰まりの計測を続ける(SetPath だとリセットされて、詰まりを測れない)
			if (isRefresh && follower.HasPath()) follower.RefreshPath(path, position);
			else follower.SetPath(path);
			return true;
		}

		
		void GuardController::AddGuard(const Vector3& jsonPosition, const float rotationDegY, const int missionIndex, const bool isReinforcement, const int protectCount)
		{
			// 増援は出てきた後に歩くので、壁やドアに重なっていたら、近くの通れる所へずらす
			// ※ ふつうの警備員は、置いた所に立っているだけなので、JSON のまま
			const Vector3 position = isReinforcement ? MoveToOpenCell(m_navGrid, jsonPosition) : jsonPosition;

			Quaternion rotation;
			rotation.SetRotationDegY(rotationDegY);

			// 位置と向きを決めてから Start(キャラクターコントローラーを今の位置に作るため)
			auto guard = std::make_unique<Guard>();
			guard->SetPosition(position);
			guard->SetRotation(rotation);
			guard->Start();

			GuardEntry entry;
			entry.guard = std::move(guard);
			entry.floor = ToFloorIndex(position.y);
			// 元の場所と向き(警報が止まったら、ここへ戻って同じ方を向く。増援は、ここへ戻って消える)
			entry.homePosition = position;
			entry.homeForward = Vector3::AxisZ;
			rotation.Apply(entry.homeForward);
			entry.pathFollower = std::make_unique<ai::PathFollower>();
			entry.pathFollower->SetNavGrid(m_navGrid);
			// 警備員は悪党より遅いので、詰まりは「自分が動けたか」で測る(距離が縮まらなくても、動けていれば詰まりではない)
			entry.pathFollower->SetStuckByMovement(true);
			entry.isReinforcement = isReinforcement;
			entry.protectCount = protectCount;
			entry.missionIndex = missionIndex;

			// 増援は、警報が鳴るまで隠しておく
			if (isReinforcement) Hide(entry);

			m_guardList.push_back(std::move(entry));
		}


		void GuardController::UpdateReinforcement(const float deltaTime)
		{
			// 鳴っていない・もう出した時は何もしない(出る前に止まったら、出さない)
			if (!m_isAlarm || m_reinforcementTimer <= 0.0f) return;

			m_reinforcementTimer -= deltaTime;
			if (m_reinforcementTimer > 0.0f) return;

			// 隠れている増援を出す(戻る途中の増援は、そのまま追いかけ直す)
			for (GuardEntry& entry : m_guardList)
			{
				if (entry.isReinforcement && !entry.isActive) Appear(entry);
			}
		}


		void GuardController::Appear(GuardEntry& entry)
		{
			// 出てくる場所へワープして、追いかけ始める(悪党がいれば、次の UpdateMove で Chase になる)
			entry.guard->Warp(entry.homePosition);
			entry.isActive = true;
			entry.mode = MoveMode::Stay;
			entry.repathTimer = 0.0f;
			entry.waitTimer = 0.0f;
		}


		void GuardController::Hide(GuardEntry& entry)
		{
			// 床の下へ(当たり判定の体を、館の中に残さないため)。更新しないので、落ちていくこともない
			entry.guard->Warp(entry.homePosition - Vector3(0.0f, HIDE_DEPTH, 0.0f));
			entry.guard->SetMoveDirection(Vector3::Zero);
			entry.pathFollower->Clear();
			entry.mode = MoveMode::Stay;
			entry.isActive = false;
		}


		void GuardController::Render(RenderContext& rc)
		{
			for (GuardEntry& entry : m_guardList)
			{
				// 隠れている増援は描かない
				if (!entry.isActive) continue;
				entry.guard->Render(rc);
			}
		}


		void GuardController::AppendPositions(std::vector<Vector3>& positionList) const
		{
			for (const GuardEntry& entry : m_guardList)
			{
				// 隠れている増援は、床の下にいるので入れない
				if (!entry.isActive) continue;
				positionList.push_back(entry.guard->GetTransform().GetWorldPosition());
			}
		}


		const GuardController::GuardEntry* GuardController::FindMissionEntry(const int missionIndex) const
		{
			if (missionIndex == NO_MISSION) return nullptr;

			for (const GuardEntry& entry : m_guardList)
			{
				if (entry.missionIndex == missionIndex) return &entry;
			}
			return nullptr;
		}


		GuardController::GuardEntry* GuardController::FindMissionEntry(const int missionIndex)
		{
			// const の方と同じ探し方をする(中身を変えたい時に使う)
			return const_cast<GuardEntry*>(static_cast<const GuardController*>(this)->FindMissionEntry(missionIndex));
		}


		Guard* GuardController::GetMissionGuard(const int missionIndex) const
		{
			const GuardEntry* entry = FindMissionEntry(missionIndex);
			return entry != nullptr ? entry->guard.get() : nullptr;
		}


		void GuardController::SetArrestTarget(const int missionIndex, const Vector3& position)
		{
			GuardEntry* entry = FindMissionEntry(missionIndex);
			if (entry == nullptr) return;

			// 追いかけ始めた時だけ、時間を数え直す
			if (entry->arrestStep == ArrestStep::None)
			{
				entry->arrestStep = ArrestStep::Chase;
				entry->arrestTimer = 0.0f;
				entry->arrestTarget = position;
				entry->guard->SetArresting(true);
			}
			entry->prevArrestTarget = entry->arrestTarget;
			entry->arrestTarget = position;
		}


		GuardController::ArrestStep GuardController::GetArrestStep(const int missionIndex) const
		{
			const GuardEntry* entry = FindMissionEntry(missionIndex);
			return entry != nullptr ? entry->arrestStep : ArrestStep::None;
		}


		bool GuardController::IsArrestReached(const int missionIndex) const
		{
			const GuardEntry* entry = FindMissionEntry(missionIndex);
			if (entry == nullptr || entry->arrestStep != ArrestStep::Chase) return false;

			const GuardParameter& parameter = entry->guard->GetParameter();
			if (entry->arrestTimer >= parameter.arrestTimeLimit) return true;

			// 横の距離だけ見る(背の高さの違いで届かなくならないように)
			Vector3 toTarget = entry->arrestTarget - entry->guard->GetTransform().GetWorldPosition();
			toTarget.y = 0.0f;
			return toTarget.LengthSq() <= parameter.catchDistance * parameter.catchDistance;
		}


		Vector3 GuardController::StartPosition(const int missionIndex, const bool isBigMan)
		{
			GuardEntry* entry = FindMissionEntry(missionIndex);
			if (entry == nullptr) return Vector3::AxisZ;

			Guard& guard = *entry->guard;
			entry->arrestStep = ArrestStep::Position;
			entry->arrestTimer = 0.0f;
			entry->isArrestBigMan = isBigMan;
			entry->pathFollower->Clear();
			guard.SetWithVillain(true);
			guard.DisableCharacterCollision();

			// 警備員から悪党への向き(悪党は背中を向けるので、2 人とも同じ方を向く)
			Vector3 toVillain = entry->arrestTarget - guard.GetTransform().GetWorldPosition();
			toVillain.y = 0.0f;
			if (toVillain.LengthSq() < 1.0f) toVillain = Vector3::AxisZ;
			toVillain.Normalize();

			// 立つ所が壁や置物の中なら、悪党のまわりを 45 度ずつ回して、空いている所を探す
			const GuardParameter& parameter = guard.GetParameter();
			const float distance = isBigMan ? parameter.cuffDistanceBigMan : parameter.cuffDistanceRatMan;
			entry->cuffDirection = toVillain;
			entry->cuffPosition = entry->arrestTarget - toVillain * distance;
			for (const float angle : CUFF_ANGLE_LIST)
			{
				Quaternion rotation;
				rotation.SetRotationDegY(angle);
				Vector3 direction = toVillain;
				rotation.Apply(direction);
				const Vector3 position = entry->arrestTarget - direction * distance;
				if (m_navGrid != nullptr && m_navGrid->IsBlockedAt(position)) continue;

				entry->cuffDirection = direction;
				entry->cuffPosition = position;
				break;
			}
			guard.SetFaceDirection(entry->cuffDirection);
			return entry->cuffDirection;
		}


		bool GuardController::TryStartCuff(const int missionIndex)
		{
			GuardEntry* entry = FindMissionEntry(missionIndex);
			if (entry == nullptr || entry->arrestStep != ArrestStep::Position) return false;

			Guard& guard = *entry->guard;
			Vector3 toPosition = entry->cuffPosition - guard.GetTransform().GetWorldPosition();
			toPosition.y = 0.0f;
			// 悪党が背中を向け終わるまで待つ。着けない時も、しばらくしたら始める
			const bool isReached = toPosition.LengthSq() <= CUFF_POSITION_TOLERANCE * CUFF_POSITION_TOLERANCE;
			const bool isReady = isReached && entry->arrestTimer >= CUFF_TURN_TIME;
			if (!isReady && entry->arrestTimer < CUFF_POSITION_TIME_LIMIT) return false;

			// 手の位置が合うように、残りのずれを無くしてから始める
			guard.Warp(entry->cuffPosition);
			guard.SetMoveDirection(Vector3::Zero);
			guard.PlayCuff(entry->isArrestBigMan ? Guard::GuardAnimation::ArrestBigMan : Guard::GuardAnimation::ArrestRatMan);
			entry->arrestStep = ArrestStep::Cuff;
			entry->arrestTimer = 0.0f;
			return true;
		}


		bool GuardController::IsCuffFinished(const int missionIndex) const
		{
			const GuardEntry* entry = FindMissionEntry(missionIndex);
			return entry != nullptr && entry->arrestStep == ArrestStep::Cuff && !entry->guard->IsCuffing();
		}


		void GuardController::StartEscort(const int missionIndex)
		{
			GuardEntry* entry = FindMissionEntry(missionIndex);
			if (entry == nullptr) return;

			entry->arrestStep = ArrestStep::Escort;
			entry->arrestTimer = 0.0f;
			entry->repathTimer = 0.0f;
			entry->waitTimer = 0.0f;
			entry->guard->ClearFaceDirection();
		}


		bool GuardController::IsEscortTimeOver(const int missionIndex) const
		{
			const GuardEntry* entry = FindMissionEntry(missionIndex);
			return entry != nullptr && entry->arrestStep == ArrestStep::Escort
				&& entry->arrestTimer >= entry->guard->GetParameter().escortTimeLimit;
		}


		void GuardController::StartLeave(const int missionIndex)
		{
			GuardEntry* entry = FindMissionEntry(missionIndex);
			if (entry == nullptr) return;

			entry->arrestStep = ArrestStep::Leave;
			entry->arrestTimer = 0.0f;
		}


		float GuardController::GetLeaveAlpha(const int missionIndex) const
		{
			const GuardEntry* entry = FindMissionEntry(missionIndex);
			if (entry == nullptr || entry->arrestStep != ArrestStep::Leave) return 1.0f;

			const float fadeTime = entry->guard->GetParameter().escortFadeTime;
			if (fadeTime <= 0.0f) return 0.0f;
			return (std::max)(1.0f - entry->arrestTimer / fadeTime, 0.0f);
		}


		void GuardController::FinishArrest(const int missionIndex)
		{
			GuardEntry* entry = FindMissionEntry(missionIndex);
			if (entry == nullptr) return;

			entry->arrestStep = ArrestStep::None;
			entry->guard->SetArresting(false);
			entry->guard->SetWithVillain(false);
			// 増援が戻った時と同じで、床の下へ隠す(更新も描画もしない)
			Hide(*entry);
		}


		void GuardController::UpdateArrest(GuardEntry& entry)
		{
			Guard& guard = *entry.guard;
			// 悪党と同じ時間で進める(スローモーションで、2 人の動きがずれないように)
			const float deltaTime = util::WorldTime::GetDeltaTime();
			entry.arrestTimer += deltaTime;

			switch (entry.arrestStep)
			{
			case ArrestStep::Position:
			{
				// 立つ所へ動く(近づくほどゆっくり。着いたら止まって、悪党の背中の方を向く)
				Vector3 toPosition = entry.cuffPosition - guard.GetTransform().GetWorldPosition();
				toPosition.y = 0.0f;
				const float distance = toPosition.Length();
				const float maxSpeed = guard.GetParameter().arrestRunSpeed;
				guard.SetFollowSpeed((std::min)(distance * CUFF_POSITION_SPEED_GAIN + CUFF_POSITION_MIN_SPEED, maxSpeed));
				guard.SetMoveDirection(distance > CUFF_POSITION_TOLERANCE ? toPosition : Vector3::Zero);
				break;
			}
			case ArrestStep::Escort:
				FollowVillain(entry, deltaTime);
				break;
			case ArrestStep::Leave:
				FollowVillain(entry, deltaTime);
				guard.SetFadeAlpha(GetLeaveAlpha(entry.missionIndex));
				break;
			default:
				guard.SetMoveDirection(Vector3::Zero);
				break;
			}
		}


		void GuardController::FollowVillain(GuardEntry& entry, const float deltaTime)
		{
			Guard& guard = *entry.guard;
			const GuardParameter& parameter = guard.GetParameter();
			Vector3 toVillain = entry.arrestTarget - guard.GetTransform().GetWorldPosition();
			toVillain.y = 0.0f;
			const float distance = toVillain.Length();

			// 悪党がこちらへ歩いてくる時(捕まえた所から引き返す時)は、横へよけて先に行かせる
			Vector3 villainMove = entry.arrestTarget - entry.prevArrestTarget;
			villainMove.y = 0.0f;
			if (distance > 0.0f && distance < ESCORT_AVOID_DISTANCE && villainMove.LengthSq() > ESCORT_MOVE_THRESHOLD * ESCORT_MOVE_THRESHOLD)
			{
				villainMove.Normalize();
				if (villainMove.Dot(toVillain) < -distance * ESCORT_AVOID_DOT)
				{
					// 悪党の進む向きに対して、今いる側の横へ
					Vector3 side(villainMove.z, 0.0f, -villainMove.x);
					if (side.Dot(toVillain) > 0.0f) side = side * -1.0f;
					guard.SetFollowSpeed(ESCORT_AVOID_SPEED);
					guard.SetMoveDirection(side);
					return;
				}
			}

			// 離れているほど速く動く(悪党の歩く速さと同じになる距離で落ち着くので、走る・止まるをくり返さない)
			const float speed = (std::min)((distance - parameter.escortDistance) * ESCORT_SPEED_GAIN, parameter.arrestRunSpeed);
			if (speed < ESCORT_MIN_SPEED)
			{
				// 十分近い: 止まって、悪党の方を向く
				guard.SetMoveDirection(Vector3::Zero);
				guard.SetFaceDirection(toVillain);
				return;
			}
			guard.SetFollowSpeed(speed);

			// 遠く離れた時だけ道順を使う。近い時は、悪党が歩いた所をまっすぐついていく
			if (distance > ESCORT_PATH_DISTANCE && m_pathfinder != nullptr)
			{
				MoveToTarget(entry, entry.arrestTarget, deltaTime);
				return;
			}
			entry.pathFollower->Clear();
			guard.SetMoveDirection(toVillain);
		}


		Guard* GuardController::FindNearestGuard(const Vector3& position) const
		{
			// ほかの階の警備員は、近くても選ばない(床をはさんでいるため)
			const int floor = ToFloorIndex(position.y);

			Guard* nearestGuard = nullptr;
			float nearestDistanceSq = FLT_MAX;
			for (const GuardEntry& entry : m_guardList)
			{
				// ほかの階の人と、隠れている増援は選ばない
				if (entry.floor != floor || !entry.isActive) continue;

				const Vector3 toGuard = entry.guard->GetTransform().GetWorldPosition() - position;
				const float distanceSq = toGuard.LengthSq();
				if (distanceSq < nearestDistanceSq)
				{
					nearestDistanceSq = distanceSq;
					nearestGuard = entry.guard.get();
				}
			}
			return nearestGuard;
		}


		bool GuardController::TryProtect(const Vector3& position)
		{
			const int floor = ToFloorIndex(position.y);

			// 守れる警備員のうち、一番近い 1 人を探す
			GuardEntry* nearestEntry = nullptr;
			float nearestDistanceSq = FLT_MAX;
			for (GuardEntry& entry : m_guardList)
			{
				if (!entry.isActive || entry.protectCount <= 0) continue;
				if (entry.floor != floor) continue;

				// 横の距離だけ見る(背の高さの違いで届かなくならないように)
				Vector3 toGuard = entry.guard->GetTransform().GetWorldPosition() - position;
				toGuard.y = 0.0f;
				const float distanceSq = toGuard.LengthSq();
				const float protectDistance = entry.guard->GetParameter().protectDistance;
				if (distanceSq > protectDistance * protectDistance) continue;
				if (distanceSq >= nearestDistanceSq) continue;

				nearestEntry = &entry;
				nearestDistanceSq = distanceSq;
			}
			if (nearestEntry == nullptr) return false;

			// 守った(この警備員は、もう守れる回数が 1 減る)
			--nearestEntry->protectCount;
			return true;
		}


		bool GuardController::CanCatch(const Vector3& position) const
		{
			Guard* guard = FindNearestGuard(position);
			if (guard == nullptr) return false;

			// 横の距離だけ見る(背の高さの違いで届かなくならないように)
			Vector3 toGuard = guard->GetTransform().GetWorldPosition() - position;
			toGuard.y = 0.0f;
			const float catchDistance = guard->GetParameter().catchDistance;
			return toGuard.LengthSq() <= catchDistance * catchDistance;
		}


		int GuardController::ToFloorIndex(const float height) const
		{
			// 階の決め方は EnemyController と同じ(変える時は両方直す)
			if (m_layout == nullptr || m_layout->GetFloorCount() == 0) return DEFAULT_FLOOR;
			return m_layout->FindFloorIndex(height);
		}
	}
}
