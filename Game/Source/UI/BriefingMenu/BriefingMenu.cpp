/**
 * @file BriefingMenu.cpp
 * @brief 警備員からミッションを受け取る時の UI(「A 話す」と、セリフの枠)
 */
#include "stdafx.h"
#include "BriefingMenu.h"
#include <algorithm>
#include <cmath>


namespace app
{
	namespace ui
	{
		namespace
		{
			/** UI の名前(JSON の "name") */
			constexpr const char* PROMPT_ICON_NAME = "BriefingPromptIcon";
			constexpr const char* PROMPT_TEXT_NAME = "BriefingPromptText";
			constexpr const char* TALK_BACK_NAME = "BriefingBack";
			constexpr const char* NAME_TEXT_NAME = "BriefingName";
			constexpr const char* LINE_TEXT_NAME = "BriefingLine";
			constexpr const char* NEXT_ICON_NAME = "BriefingNext";

			/** セリフが出きるまでの時間(秒) */
			constexpr float LINE_FADE_TIME = 0.2f;
			/** 「次へ」が出始めるまでの時間(秒。セリフが出きってから) */
			constexpr float NEXT_DELAY = 0.3f;
			/** 「次へ」の点滅の速さ(1 秒に何回) */
			constexpr float NEXT_BLINK_SPEED = 1.5f;
			/** 「次へ」の一番うすい時の濃さ */
			constexpr float NEXT_MIN_ALPHA = 0.3f;


			/**
			 * @brief 0〜1 におさめる
			 * @param value 値
			 * @return 0〜1 におさめた値
			 */
			float ClampRate(const float value)
			{
				return (std::min)((std::max)(value, 0.0f), 1.0f);
			}


			/**
			 * @brief 色の濃さだけ変える
			 * @param color 元の色
			 * @param alpha 濃さ
			 * @return 濃さを変えた色
			 */
			Vector4 WithAlpha(const Vector4& color, const float alpha)
			{
				return Vector4(color.x, color.y, color.z, alpha);
			}
		}


		BriefingMenu::BriefingMenu()
			: m_promptIcon(nullptr)
			, m_promptText(nullptr)
			, m_talkBack(nullptr)
			, m_nameText(nullptr)
			, m_lineText(nullptr)
			, m_nextIcon(nullptr)
			, m_isPromptVisible(false)
			, m_isTalkOpen(false)
			, m_lineTimer(0.0f)
		{}


		BriefingMenu::~BriefingMenu()
		{}


		void BriefingMenu::InitializeLogic()
		{
			// ホットリロードで UI が作り直されたので、探し直す
			// ※ JSON の "type" と型が違うと nullptr になる(その UI は出なくなるので、JSON を確認する)
			m_promptIcon = FindUI<UIIcon>(PROMPT_ICON_NAME);
			m_promptText = FindUI<UIText>(PROMPT_TEXT_NAME);
			m_talkBack = FindUI<UIFrame>(TALK_BACK_NAME);
			m_nameText = FindUI<UIText>(NAME_TEXT_NAME);
			m_lineText = FindUI<UIText>(LINE_TEXT_NAME);
			m_nextIcon = FindUI<UIIcon>(NEXT_ICON_NAME);

			// 作り直した文字は JSON の文になっているので、今のセリフに戻す
			if (m_lineText && m_isTalkOpen) m_lineText->SetText(m_line.c_str());

			ApplyLook();
		}


		void BriefingMenu::Update()
		{
			if (m_isTalkOpen) m_lineTimer += g_gameTime->GetFrameDeltaTime();
			ApplyLook();

			UIMenuBase::Update();
		}


		void BriefingMenu::SetPromptVisible(const bool isVisible)
		{
			m_isPromptVisible = isVisible;
			ApplyLook();
		}


		void BriefingMenu::OpenTalk()
		{
			m_isTalkOpen = true;
			m_lineTimer = 0.0f;
			ApplyLook();
		}


		void BriefingMenu::SetLine(const std::wstring& line)
		{
			m_line = line;
			m_lineTimer = 0.0f;
			if (m_lineText) m_lineText->SetText(m_line.c_str());
			ApplyLook();
		}


		void BriefingMenu::CloseTalk()
		{
			m_isTalkOpen = false;
			ApplyLook();
		}


		void BriefingMenu::ApplyLook()
		{
			// 「A 話す」: 近くにいて、話していない間だけ
			const bool isPromptDraw = m_isPromptVisible && !m_isTalkOpen;
			if (m_promptIcon) m_promptIcon->SetIsDraw(isPromptDraw);
			if (m_promptText) m_promptText->SetIsDraw(isPromptDraw);

			// セリフの枠と名前: 話している間だけ
			if (m_talkBack) m_talkBack->SetIsDraw(m_isTalkOpen);
			if (m_nameText) m_nameText->SetIsDraw(m_isTalkOpen);

			// セリフ: 出すたびに、うすい所から出てくる
			const float lineRate = ClampRate(m_lineTimer / LINE_FADE_TIME);
			if (m_lineText)
			{
				m_lineText->SetIsDraw(m_isTalkOpen);
				m_lineText->SetColor(WithAlpha(m_lineText->GetColor(), lineRate));
			}

			// 「次へ」: セリフが出きって少ししてから、ゆっくり点滅する
			if (m_nextIcon)
			{
				const float nextTime = m_lineTimer - LINE_FADE_TIME - NEXT_DELAY;
				m_nextIcon->SetIsDraw(m_isTalkOpen && nextTime >= 0.0f);

				const float wave = 0.5f + 0.5f * std::cos(nextTime * NEXT_BLINK_SPEED * 2.0f * Math::PI);
				const float alpha = NEXT_MIN_ALPHA + (1.0f - NEXT_MIN_ALPHA) * wave;
				m_nextIcon->SetColor(WithAlpha(m_nextIcon->GetColor(), alpha));
			}
		}
	}
}
