/**
 * @file GuardController.cpp
 * @brief 警備員をまとめて持つクラス
 */
#include "stdafx.h"
#include "GuardController.h"
#include "Guard.h"
#include "Source/Stage/StageLayout.h"
#include "Source/Util/JsonConverter.h"
#include <cfloat>


namespace app
{
	namespace actor
	{
		namespace
		{
			/** ステージの構造が無い時の階(全部 1F 扱い) */
			constexpr int DEFAULT_FLOOR = 0;
		}


		GuardController::GuardController()
			: m_layout(nullptr)
			, m_briefingGuard(nullptr)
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

				m_guardList.push_back({ std::move(guard), ToFloorIndex(position.y) });
			}
		}


		void GuardController::Update()
		{
			for (GuardEntry& entry : m_guardList)
			{
				entry.guard->Update();
			}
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
