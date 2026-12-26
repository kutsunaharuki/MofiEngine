/**
 * @file CollisionDebugWindow.h
 * @brief 選んだ置物だけ、当たり判定を線で描くデバッグ表示
 */
#pragma once
#include <vector>


namespace app
{
	/** 前方宣言 */
	namespace stage
	{
		/** ステージ(置物) */
		class Stage;
	}


	namespace debug
	{
		/**
		 * @brief 選んだ置物だけ、当たり判定を線で描くデバッグ表示
		 * @details 全部の置物を描くと重くて動けないので、名前で絞りこんで、チェックを付けた物だけ描く。
		 *          線は ImGui で、ゲームの画面に写して描く(エンジンの当たり判定の描画は、全部の物を描くので使わない)。
		 *          Debug の時だけ出す
		 */
		class CollisionDebugWindow : public Noncopyable
		{
		public:
			CollisionDebugWindow() = default;
			~CollisionDebugWindow() = default;

			/**
			 * @brief 描画(ImGui のウィンドウと、ゲームの画面に当たり判定の線)
			 * @param stage ステージ(置物の一覧)
			 * @details ImGui::NewFrame と ImGui::Render の間で呼ぶ(Update の中なら大丈夫)
			 */
			void Draw(const stage::Stage& stage);


		private:
			/** 名前の絞りこみの最大の長さ */
			static constexpr int FILTER_SIZE = 64;

			/** 名前の絞りこみ(この文字が入っている置物だけ一覧に出す) */
			char m_filter[FILTER_SIZE] = {};
			/** 置物ごとに、描くか(置物の番号の順。ステージエディタで増えたら足す) */
			std::vector<bool> m_selectList;
		};
	}
}
