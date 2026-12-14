/**
 * @file ArrowMenu.cpp
 * @brief ミッションをくれる警備員の方を指す矢印の UI
 */
#include "stdafx.h"
#include "ArrowMenu.h"
#include <cmath>


namespace app
{
	namespace ui
	{
		namespace
		{
			/** UI の名前(JSON の "name") */
			constexpr const char* ARROW_NAME = "Arrow";

			/** 指している向きに、行ったり来たりする距離 */
			constexpr float ARROW_BOB_DISTANCE = 12.0f;
			/** 行ったり来たりの速さ(1 秒に何回) */
			constexpr float ARROW_BOB_SPEED = 1.5f;
		}


		ArrowMenu::ArrowMenu()
			: m_arrowIcon(nullptr)
			, m_arrowPosition(Vector2::Zero)
			, m_arrowAngleDeg(0.0f)
			, m_isArrowVisible(false)
			, m_arrowTimer(0.0f)
		{}


		ArrowMenu::~ArrowMenu()
		{}


		void ArrowMenu::InitializeLogic()
		{
			// ホットリロードで UI が作り直されたので、探し直す
			// ※ JSON の "type" と型が違うと nullptr になる(その UI は出なくなるので、JSON を確認する)
			m_arrowIcon = FindUI<UIIcon>(ARROW_NAME);

			ApplyLook();
		}


		void ArrowMenu::Update()
		{
			m_arrowTimer += g_gameTime->GetFrameDeltaTime();
			ApplyLook();

			UIMenuBase::Update();
		}


		void ArrowMenu::SetArrow(const Vector2& screenPosition, const float angleDeg, const bool isVisible)
		{
			m_arrowPosition = screenPosition;
			m_arrowAngleDeg = angleDeg;
			m_isArrowVisible = isVisible;
			ApplyLook();
		}


		void ArrowMenu::ApplyLook()
		{
			if (m_arrowIcon == nullptr) return;

			m_arrowIcon->SetIsDraw(m_isArrowVisible);

			// 上向きの絵を m_arrowAngleDeg 回した時の、矢印の先の向き
			const float rad = Math::DegToRad(m_arrowAngleDeg);
			const float directionX = -std::sin(rad);
			const float directionY = std::cos(rad);
			// 指している向きに、少し行ったり来たりする
			const float bob = std::sin(m_arrowTimer * ARROW_BOB_SPEED * 2.0f * Math::PI) * ARROW_BOB_DISTANCE;
			m_arrowIcon->SetPosition(Vector3(
				m_arrowPosition.x + directionX * bob,
				m_arrowPosition.y + directionY * bob,
				0.0f));

			Quaternion rotation = Quaternion::Identity;
			rotation.SetRotationDegZ(m_arrowAngleDeg);
			m_arrowIcon->SetRotation(rotation);
		}
	}
}
