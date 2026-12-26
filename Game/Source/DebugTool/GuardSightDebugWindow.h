/**
 * @file GuardSightDebugWindow.h
 * @brief 警備員の見ている範囲(扇形)のデバッグ表示
 */
#pragma once


namespace app
{
	/** 前方宣言 */
	namespace actor
	{
		/** 警備員をまとめて持つクラス */
		class GuardController;
		/** 主人公 */
		class Boy;
	}


	namespace debug
	{
		/**
		 * @brief 警備員の見ている範囲(扇形)のデバッグ表示
		 * @details Debug の時だけ出す。警備員が計算した扇形のふちの点を、ゲームの画面に写して塗る。
		 *          主人公が扇形の中にいて、間に置物が無ければ赤、いなければ緑。
		 *          表示するものは InGameScene が持っていて、ここは借りて見せるだけ(作る・消すはしない)
		 */
		class GuardSightDebugWindow : public Noncopyable
		{
		public:
			GuardSightDebugWindow() = default;
			~GuardSightDebugWindow() = default;

			/**
			 * @brief 描画(ImGui のウィンドウと、ゲームの画面に扇形)
			 * @param guardController 警備員をまとめて持つクラス
			 * @param boy 主人公(扇形の中にいるかを出す)
			 * @details ImGui::NewFrame と ImGui::Render の間で呼ぶ(Update の中なら大丈夫)
			 */
			void Draw(const actor::GuardController& guardController, const actor::Boy& boy);


		private:
			/** 扇形を描くか */
			bool m_isDrawSight = true;
		};
	}
}
