/**
 * @file LoadingMenu.h
 * @brief ロード画面の UI(暗くなった画面に「読み込み中...」・カメラの絞り・ヒントを出す)
 * @details MVP の View。出すだけで、シーンの読み込みのことは知らない。
 *          いつ出すか・いつ読み込むかは SceneManager の役目。
 *          ※ シーンは 1 フレームに 1 段階ずつ作るので、点と絞りは段階の合間に進む。
 *             別スレッドで作る段階(来館者)の間は動き続けるが、メインスレッドで作る重い段階の間は止まって見える
 *          JSON : Assets/parameter/UI/Loading/Loading.json
 */
#pragma once
#include "Source/UI/UIMenu.h"
#include "Source/Util/Curve.h"
#include <string>
#include <array>


namespace app
{
	namespace ui
	{
		/**
		 * @brief ロード画面の UI
		 */
		class LoadingMenu : public UIMenuBase
		{
		public:
			LoadingMenu();
			~LoadingMenu() override;

			/**
			 * @brief 初期化処理(ホットリロードのたびにも呼ばれる)
			 * @details UI を探し直して、すぐ正しい形(点・絞りの位置と回転)にする
			 */
			void InitializeLogic() override;
			/**
			 * @brief 更新処理
			 * @details 「読み込み中」の後ろの点を増やし、絞りの縁を回して、羽を 1 段ずつ開け閉めする
			 */
			void Update() override;


		public:
			/**
			 * @brief 出てくる動きを最初からやり直す(ロード画面を出すたびに呼ぶ)
			 */
			void Restart();


		private:
			/**
			 * @brief 今の時間で、点の数を決めて文字に入れる
			 */
			void ApplyText();
			/**
			 * @brief 今の時間とカーブの値で、絞りの形を決める
			 * @details 縁を回し、羽 6 枚を軸(蝶番)を中心に傾ける。境目の線は羽と同じ位置・同じ向きにする
			 */
			void ApplyAperture();
			/**
			 * @brief 絞りの段を最初(開放の F2.8 で止まっている所)に戻す
			 */
			void ResetStep();
			/**
			 * @brief 絞りの段を進める(1 段ずつ「カチッ」と動いて、少し止まる)
			 * @param deltaTime 前のフレームからの時間(秒)
			 */
			void UpdateStep(const float deltaTime);


		private:
			/** 羽の数 */
			static constexpr int BLADE_NUM = 6;
			/** 絞りの縁 */
			UIIcon* m_loadingRimIcon;
			/** 絞りの羽 */
			std::array<UIIcon*, BLADE_NUM> m_bladeIcons;
			/** 絞りの羽の境目の線 */
			std::array<UIIcon*, BLADE_NUM> m_bladeLineIcons;
			/** 羽の傾きのカーブ(今の段から次の段へ動く、1 段ぶん) */
			util::FloatCurve m_openCurve;
			/** 今の絞りの段(F_NUMBER_LIST の番号。0 が開放) */
			int m_stepIndex;
			/** 段を進める向き(+1 で絞る、-1 で開く) */
			int m_stepDirection;
			/** 今の段に来てからの時間(秒) */
			float m_stepTimer;

			/** 「読み込み中」の文字 */
			UIText* m_loadingText;
			/** 「読み込み中」の、JSON に書いた文字(この後ろに点を付ける) */
			std::wstring m_baseText;
			/** 出てからの時間(秒) */
			float m_timer;
		};
	}
}
