/**
 * @file GuardController.cpp
 * @brief 警備員をまとめて持つクラス
 */
#include "stdafx.h"
#include "GuardController.h"
#include "Guard.h"
#include "Source/Stage/StageLayout.h"
#include "Source/Util/JsonConverter.h"
#include "Source/AI/Navigation/Pathfinder.h"
#include "Source/AI/Navigation/PathFollower.h"
#include "Source/AI/Navigation/NavGrid.h"
#include <cfloat>
#include <climits>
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
			/** 通れるマスを探す時に、何マス先まで探すか */
			constexpr int OPEN_CELL_SEARCH_RADIUS = 5;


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
			}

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

				// 捕まえに行っている時間を数える(長すぎたら、捕まえたことにする。IsArrestFinished)
				if (entry.hasArrestTarget) entry.arrestTimer += deltaTime;

				// 走る方向を決めてから更新する(ステートマシンが、走る・待機を選ぶ)
				UpdateMove(entry, deltaTime);
				entry.guard->Update();
			}
		}


		void GuardController::UpdateMove(GuardEntry& entry, const float deltaTime)
		{
			Guard& guard = *entry.guard;
			const Vector3& position = guard.GetTransform().GetWorldPosition();

			// 道順を求めるものが無ければ、動かない(今までどおり立っているだけ)
			if (m_pathfinder == nullptr) return;

			// 1. 証拠写真をもらった悪党か、絵を持った悪党がいれば、その悪党へ走る
			Vector3 target;
			if (FindChaseTarget(entry, target))
			{
				if (entry.mode != MoveMode::Chase)
				{
					// 追いかけ始め: すぐに道順を求める。話している相手の方を向くのもやめる
					entry.mode = MoveMode::Chase;
					entry.repathTimer = 0.0f;
					entry.waitTimer = 0.0f;
					guard.ClearFaceDirection();
				}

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
				// 着いたら止まって、元の向きへ戻る
				entry.pathFollower->Clear();
				entry.mode = MoveMode::Stay;
				guard.SetFaceDirection(entry.homeForward);
			}

			// 3. 元の場所で立っている(増援は、出てきた所に戻ったら消える)
			if (entry.isReinforcement)
			{
				Hide(entry);
				return;
			}
			guard.SetMoveDirection(Vector3::Zero);
		}


		bool GuardController::FindChaseTarget(const GuardEntry& entry, Vector3& outTarget) const
		{
			// 証拠写真をもらった悪党がいれば、その悪党だけを追いかける
			if (entry.hasArrestTarget)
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


		Guard* GuardController::GetMissionGuard(const int missionIndex) const
		{
			const GuardEntry* entry = FindMissionEntry(missionIndex);
			return entry != nullptr ? entry->guard.get() : nullptr;
		}


		void GuardController::SetArrestTarget(const int missionIndex, const Vector3& position)
		{
			for (GuardEntry& entry : m_guardList)
			{
				if (entry.missionIndex != missionIndex) continue;

				// 追いかけ始めた時だけ、時間を数え直す
				if (!entry.hasArrestTarget) entry.arrestTimer = 0.0f;
				entry.hasArrestTarget = true;
				entry.arrestTarget = position;
				entry.guard->SetArresting(true);
				return;
			}
		}


		void GuardController::ClearArrestTarget(const int missionIndex)
		{
			for (GuardEntry& entry : m_guardList)
			{
				if (entry.missionIndex != missionIndex) continue;

				// 次の UpdateMove で、追いかける相手がいないので元の場所へ戻る
				entry.hasArrestTarget = false;
				entry.guard->SetArresting(false);
				return;
			}
		}


		bool GuardController::IsArrestFinished(const int missionIndex) const
		{
			const GuardEntry* entry = FindMissionEntry(missionIndex);
			// 捕まえに行く人がいなければ、待っても捕まらないので、捕まえたことにする
			if (entry == nullptr) return true;
			if (!entry->hasArrestTarget) return false;

			const GuardParameter& parameter = entry->guard->GetParameter();
			if (entry->arrestTimer >= parameter.arrestTimeLimit) return true;

			// 横の距離だけ見る(背の高さの違いで届かなくならないように)
			Vector3 toTarget = entry->arrestTarget - entry->guard->GetTransform().GetWorldPosition();
			toTarget.y = 0.0f;
			return toTarget.LengthSq() <= parameter.catchDistance * parameter.catchDistance;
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
