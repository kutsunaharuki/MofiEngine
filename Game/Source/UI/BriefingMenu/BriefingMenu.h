/**
 * @file BriefingMenu.h
 * @brief 警備員からミッションを受け取る時の UI(「A 話す」と、セリフの枠)
 * @details MVP の View。出すだけで、ミッションも警備員も知らない。
 *          近いかどうか・何のセリフを出すか・いつ閉じるかは Presenter(InGameScene)の役目。
 *          ① SetPromptVisible : 警備員の近くにいる間だけ「A 話す」を出す
 *          ② OpenTalk / SetLine : セリフの枠を出して、1 つずつ文を出す(A で次へ)
 *          ③ CloseTalk : 枠を閉じる
 *          JSON : Assets/parameter/UI/Briefing/Briefing.json
 */
#pragma once
#include "Source/UI/UIMenu.h"
#include <string>


namespace app
{
	namespace ui
	{
		/**
		 * @brief 警備員からミッションを受け取る時の UI
		 */
		class BriefingMenu : public UIMenuBase
		{
		public:
			BriefingMenu();
			~BriefingMenu() override;

			/** 初期化処理(ホットリロードのたびにも呼ばれる) */
			void InitializeLogic() override;
			/** 更新処理(文が出てくる動きと、「次へ」の点滅を進める) */
			void Update() override;


		public:
			/**
			 * @brief 「A 話す」を出すかを設定する
			 * @param isVisible 出すなら true(警備員の近くにいる間)
			 */
			void SetPromptVisible(const bool isVisible);
			/**
			 * @brief セリフの枠を出す(「A 話す」は消す)
			 */
			void OpenTalk();
			/**
			 * @brief 出すセリフを設定する(枠を出している時に呼ぶ)
			 * @param line セリフ(\n で改行)
			 */
			void SetLine(const std::wstring& line);
			/**
			 * @brief セリフの枠を閉じる
			 */
			void CloseTalk();
			/**
			 * @brief セリフの枠を出しているか
			 * @return 出していれば true
			 */
			bool IsTalkOpen() const { return m_isTalkOpen; }


		private:
			/**
			 * @brief 出すか・色を、今の時間で決める
			 */
			void ApplyLook();


		private:
			/** 「A 話す」の A ボタンの絵 */
			UIIcon* m_promptIcon;
			/** 「A 話す」の文字 */
			UIText* m_promptText;
			/** セリフの枠 */
			UIFrame* m_talkBack;
			/** 話している人の名前 */
			UIText* m_nameText;
			/** セリフの文字 */
			UIText* m_lineText;
			/** 「次へ」の A ボタンの絵 */
			UIIcon* m_nextIcon;

			/** 今のセリフ(ホットリロードで出し直すために持つ) */
			std::wstring m_line;
			/** 「A 話す」を出すか */
			bool m_isPromptVisible;
			/** セリフの枠を出しているか */
			bool m_isTalkOpen;
			/** 今のセリフを出してからの時間(秒) */
			float m_lineTimer;
		};
	}
}
