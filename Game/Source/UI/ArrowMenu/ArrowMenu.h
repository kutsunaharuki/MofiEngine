/**
 * @file ArrowMenu.h
 * @brief ミッションをくれる警備員の方を指す矢印の UI
 * @details MVP の View。矢印を出すだけで、警備員がどこにいるか・いつ出すかは知らない。
 *          画面の位置と向きを決めるのは Presenter(InGameScene)の役目。
 *          ・警備員が画面に写っている : 頭の上で下を指す
 *          ・写っていない : 画面の端で、警備員の方を指す
 *          矢印は、指している向きに少し行ったり来たりする。
 *          JSON : Assets/parameter/UI/Arrow/Arrow.json
 */
#pragma once
#include "Source/UI/UIMenu.h"


namespace app
{
	namespace ui
	{
		/**
		 * @brief 警備員の方を指す矢印の UI
		 */
		class ArrowMenu : public UIMenuBase
		{
		public:
			ArrowMenu();
			~ArrowMenu() override;

			/** 初期化処理(ホットリロードのたびにも呼ばれる) */
			void InitializeLogic() override;
			/** 更新処理(行ったり来たりの動きを進める) */
			void Update() override;


		public:
			/**
			 * @brief 矢印を設定する(毎フレーム呼ぶ)
			 * @param screenPosition 矢印を出す画面の位置(真ん中が原点、上が +Y)
			 * @param angleDeg 矢印の向き(度。0 で上、+ で左回り)
			 * @param isVisible 出すか
			 */
			void SetArrow(const Vector2& screenPosition, const float angleDeg, const bool isVisible);


		private:
			/**
			 * @brief 場所・向き・出すかを、今の時間で決める
			 */
			void ApplyLook();


		private:
			/** 矢印 */
			UIIcon* m_arrowIcon;
			/** 矢印の画面の位置(行ったり来たりの真ん中) */
			Vector2 m_arrowPosition;
			/** 矢印の向き(度) */
			float m_arrowAngleDeg;
			/** 矢印を出すか */
			bool m_isArrowVisible;
			/** 行ったり来たりの時間(秒) */
			float m_arrowTimer;
		};
	}
}
