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
#include <cfloat>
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
		}


		GuardController::GuardController()
			: m_layout(nullptr)
			, m_briefingGuard(nullptr)
			, m_pathfinder(nullptr)
			, m_navGrid(nullptr)
			, m_chaseTargetList()
		{}


		GuardController::~GuardController()
		{}


		void GuardController::Initialize(const char* spawnFilePath, const stage::StageLayout* layout)
		{
			m_layout = layout;
			m_guardList.clear();
			m_briefingGuard = nullptr;

			nlohmann::json json;
			if (!util::JsonConverter::LoadFile(spawnFilePath, json)) return;
			if (!json.contains("guards") || !json["guards"].is_array()) return;

			for (const nlohmann::json& item : json["guards"])
			{
				const Vector3 position = util::JsonConverter::ToVector3(item, "position");
				Quaternion rotation;
				rotation.SetRotationDegY(util::JsonConverter::ToFloat(item, "rotationDegY", 0.0f));

				// 位置と向きを決めてから Start(キャラクターコントローラーを今の位置に作るため)
				auto guard = std::make_unique<Guard>();
				guard->SetPosition(position);
				guard->SetRotation(rotation);
				guard->Start();

				// ミッションを出す人(最初に briefing が付いていた 1 人だけ)
				if (m_briefingGuard == nullptr && util::JsonConverter::ToBool(item, "briefing", false))
				{
					m_briefingGuard = guard.get();
				}

				GuardEntry entry;
				entry.guard = std::move(guard);
				entry.floor = ToFloorIndex(position.y);
				// 元の場所と向き(警報が止まったら、ここへ戻って同じ方を向く)
				entry.homePosition = position;
				entry.homeForward = Vector3::AxisZ;
				rotation.Apply(entry.homeForward);
				entry.pathFollower = std::make_unique<ai::PathFollower>();
				entry.pathFollower->SetNavGrid(m_navGrid);
				// 警備員は悪党より遅いので、詰まりは「自分が動けたか」で測る(距離が縮まらなくても、動けていれば詰まりではない)
				entry.pathFollower->SetStuckByMovement(true);
				m_guardList.push_back(std::move(entry));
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


		void GuardController::Update()
		{
			// 警備員はスローモーションにしない(ステートマシンと同じ)
			const float deltaTime = g_gameTime->GetFrameDeltaTime();
			for (GuardEntry& entry : m_guardList)
			{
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

			// 1. 絵を持った悪党がいれば、一番近い悪党へ走る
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

			// 3. 元の場所で立っている
			guard.SetMoveDirection(Vector3::Zero);
		}


		bool GuardController::FindChaseTarget(const GuardEntry& entry, Vector3& outTarget) const
		{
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


		void GuardController::Render(RenderContext& rc)
		{
			for (GuardEntry& entry : m_guardList)
			{
				entry.guard->Render(rc);
			}
		}


		Guard* GuardController::FindNearestGuard(const Vector3& position) const
		{
			// ほかの階の警備員は、近くても選ばない(床をはさんでいるため)
			const int floor = ToFloorIndex(position.y);

			Guard* nearestGuard = nullptr;
			float nearestDistanceSq = FLT_MAX;
			for (const GuardEntry& entry : m_guardList)
			{
				if (entry.floor != floor) continue;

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
