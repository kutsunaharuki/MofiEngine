/**
 * @file GuideArrowController.cpp
 * @brief 行き先の方を指す矢印(主人公のまわりに浮く 3D のモデル)
 */
#include "stdafx.h"
#include "GuideArrowController.h"
#include <cmath>


namespace app
{
	namespace stage
	{
		namespace
		{
			/** 矢印のパラメーターの JSON パス */
			constexpr const char* GUIDE_ARROW_PARAMETER_PATH = "Assets/parameter/UI/Arrow/GuideArrow.json";
			/** 矢印のモデル(先が +Z を向いている。原点は真ん中) */
			constexpr const char* GUIDE_ARROW_MODEL_PATH = "Assets/modelData/Arrow/GuideArrow.tkm";
			/** 行き先がこれより近ければ、向きが決まらないので出さない(距離の 2 乗) */
			constexpr float MIN_DIRECTION_LENGTH_SQ = 1.0f;
		}


		GuideArrowController::GuideArrowController()
			: m_visibleCount(0)
			, m_timer(0.0f)
		{}


		GuideArrowController::~GuideArrowController()
		{}


		void GuideArrowController::Initialize(const int arrowCount)
		{
			m_parameter.Initialize(GUIDE_ARROW_PARAMETER_PATH);

			m_arrowList.clear();
			m_visibleCount = 0;
			for (int i = 0; i < arrowCount; ++i)
			{
				auto arrow = std::make_unique<ModelRender>();
				// 案内のための物なので、影は落とさない・受けない
				arrow->Init(GUIDE_ARROW_MODEL_PATH, nullptr, enModelUpAxisZ, 0, false, false);
				m_arrowList.push_back(std::move(arrow));
			}
		}


		void GuideArrowController::Update(const Vector3& centerPosition, const std::vector<Vector3>& targetList)
		{
			const GuideArrowParameter& parameter = m_parameter.Get();

			m_timer += g_gameTime->GetFrameDeltaTime();
			const float bob = std::sin(m_timer * parameter.bobSpeed * 2.0f * Math::PI) * parameter.bobDistance;

			m_visibleCount = 0;
			for (const Vector3& target : targetList)
			{
				// 用意した数より多い分は出さない
				if (m_visibleCount >= static_cast<int>(m_arrowList.size())) break;

				// 横の向きだけで決める(背の高さの違いで、上や下を向かないように)
				Vector3 direction = target - centerPosition;
				direction.y = 0.0f;
				if (direction.LengthSq() < MIN_DIRECTION_LENGTH_SQ) continue;
				direction.Normalize();

				Vector3 position = centerPosition + direction * (parameter.radius + bob);
				position.y += parameter.height;
				Quaternion rotation;
				rotation.SetRotationYFromDirectionXZ(direction);

				ModelRender& arrow = *m_arrowList[m_visibleCount];
				arrow.SetTRS(position, rotation, Vector3(parameter.scale, parameter.scale, parameter.scale));
				arrow.Update();
				++m_visibleCount;
			}
		}


		void GuideArrowController::Render(RenderContext& rc)
		{
			for (int i = 0; i < m_visibleCount; ++i)
			{
				m_arrowList[i]->Draw(rc);
			}
		}
	}
}
