/**
 * @file AlarmDebugWindow.h
 * @brief 警報の見た目(部屋の赤さ・回る光)の Debug 調整ウィンドウ
 */
#pragma once


namespace app
{
	namespace stage
	{
		/** 前方宣言 */
		class AlarmController;
	}


	namespace debug
	{
		/**
		 * @brief 警報の見た目の Debug 調整ウィンドウ
		 * @details 部屋の赤さ・明滅・回る光をスライダーで変えて、その場で見られる。
		 *          「Force On」で悪党がいなくても鳴らせる。「Save」で Alarm.json に書く。
		 *          Debug の時だけ表示する
		 */
		class AlarmDebugWindow : public Noncopyable
		{
		public:
			AlarmDebugWindow() = default;
			~AlarmDebugWindow() = default;

			/**
			 * @brief 調整ウィンドウを表示する(ImGui)
			 * @param alarmController 警報
			 */
			void Draw(stage::AlarmController& alarmController);


		private:
			/** 最後に保存した結果(0: まだ、1: 保存できた、-1: 失敗) */
			int m_saveResult = 0;
		};
	}
}
