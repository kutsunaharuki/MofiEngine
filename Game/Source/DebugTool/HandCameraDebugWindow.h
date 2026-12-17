/**
 * @file HandCameraDebugWindow.h
 * @brief 主人公が手に持つカメラの位置・向き・大きさの Debug 調整ウィンドウ
 */
#pragma once


namespace app
{
	namespace debug
	{
		/**
		 * @brief 手に持つカメラの Debug 調整ウィンドウ
		 * @details カメラが手に埋まらないように、位置・向き・大きさを動かして、その場で見られる。
		 *          「Save」で Boy.json に書く。「Reload」で最後に保存した値に戻す。
		 *          Debug の時だけ表示する
		 */
		class HandCameraDebugWindow : public Noncopyable
		{
		public:
			HandCameraDebugWindow() = default;
			~HandCameraDebugWindow() = default;

			/**
			 * @brief 調整ウィンドウを表示する(ImGui)
			 */
			void Draw();


		private:
			/** 最後に保存した結果(0: まだ、1: 保存できた、-1: 失敗) */
			int m_saveResult = 0;
		};
	}
}
