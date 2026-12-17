/**
 * @file DebugScene.h
 * @brief 素材(モデル・絵)の見た目を確かめるためのシーン
 *
 * 【決まり】確かめるだけの場所なので、確かめ終わったら何も残さない
 *   - 素材は、動かしている時に画面の一覧から選んで出す(このコードに、素材の名前や置き場所を書かない)
 *   - 出した物はどこにも保存しない。シーンを出ると全部消える
 *   - 確かめるために一時的なコードを書いた時は、終わったら必ず消す
 */
#pragma once
#include "IScene.h"
#include "Source/Stage/LightController.h"
#include "Source/Util/ParameterManager.h"
#include <memory>
#include <string>
#include <vector>


#ifdef APP_ENABLE_PARAMETER_HOTRELOAD
namespace app
{
	/**
	 * @brief 素材の見た目を確かめるためのシーン(Debug / Preview だけ)
	 * @details 起動するとすぐに入る(SceneManager.cpp の IS_START_DEBUG_SCENE が true の時)。
	 *          F2 でタイトルへ移る。タイトルで F2 を押しても入れる。
	 *          右ドラッグで回る・ホイールで近づく・中ドラッグでずらす
	 */
	class DebugScene : public IScene
	{
		appScene(DebugScene);


	public:
		DebugScene();
		~DebugScene() override;

		bool Start() override;
		void Update() override;
		void Render(RenderContext& rc) override;
		bool RequestScene(uint32_t& id, float& waitTime) override;


	private:
		/**
		 * @brief 出している素材 1 つ(モデルか絵の、どちらか片方だけを持つ)
		 */
		struct Item
		{
			/** ファイルのパス(描画のクラスがこの文字を指し続けるので、途中で変えない) */
			std::string path;
			/** モデル(絵の時は nullptr) */
			std::unique_ptr<ModelRender> model;
			/** 絵(モデルの時は nullptr) */
			std::unique_ptr<SpriteRender> sprite;
			/** 元の大きさ(モデルは幅・高さ・奥行き、絵は横・縦のピクセル) */
			Vector3 size = Vector3::Zero;
			/** モデルの、原点から見た真ん中 */
			Vector3 center = Vector3::Zero;
			/** 位置(絵は画面の真ん中が 0) */
			Vector3 position = Vector3::Zero;
			/** 縦の軸で回す角度(度。モデルだけ) */
			float rotationYDeg = 0.0f;
			/** 大きさの倍率 */
			float scale = 1.0f;
			/** 濃さ(絵だけ) */
			float alpha = 1.0f;
			/** 出すかどうか */
			bool isVisible = true;
		};

		/**
		 * @brief 消した素材(GPU が使い終わるまで、少しの間だけ持っておく)
		 */
		struct RemovedItem
		{
			std::unique_ptr<Item> item;
			/** 捨てるまでの残りのフレーム数 */
			int frameCount = 0;
		};


	private:
		/**
		 * @brief Assets の中から、モデルと絵のファイルを集める
		 */
		void RefreshFileList();
		/**
		 * @brief モデルを出す
		 * @param path tkm のパス
		 */
		void AddModel(const std::string& path);
		/**
		 * @brief 絵を出す
		 * @param path dds のパス
		 */
		void AddSprite(const std::string& path);
		/**
		 * @brief 出している素材を消す
		 * @param index 番号
		 */
		void RemoveItem(const int index);
		/**
		 * @brief モデルが画面にちょうど入る所へカメラを動かす
		 * @param item 見たいモデル
		 */
		void FocusCamera(const Item& item);

		/** 素材を選ぶ・動かすウィンドウ */
		void DrawWindow();
		/** 素材を選ぶ一覧 */
		void DrawFileList();
		/** 出している素材の一覧 */
		void DrawItemList();
		/** マウスでカメラを動かす */
		void UpdateCamera();


	private:
		/** ゲームと同じ明かり(Light.json) */
		stage::LightController m_lightController;
		/** 床(モデルの影や、床に置く物を見るため) */
		std::unique_ptr<ModelRender> m_floor;
		/** 床を出すかどうか */
		bool m_isFloorVisible;

		/** 選べるモデルのパス */
		std::vector<std::string> m_modelPathList;
		/** 選べる絵のパス */
		std::vector<std::string> m_spritePathList;
		/** 一覧に絵を出しているか(false ならモデル) */
		bool m_isSpriteList;
		/** 一覧をしぼり込む文字 */
		char m_filter[64];
		/** 結果や失敗を知らせる文字 */
		std::string m_message;

		/** 出している素材(後ろの物ほど手前に描く) */
		std::vector<std::unique_ptr<Item>> m_itemList;
		/** 消した素材 */
		std::vector<RemovedItem> m_removedList;

		/** カメラが見ている所 */
		Vector3 m_cameraTarget;
		/** 見ている所からカメラまでの距離 */
		float m_cameraDistance;
		/** カメラの横の向き(度) */
		float m_cameraYawDeg;
		/** カメラの縦の向き(度。プラスで見下ろす) */
		float m_cameraPitchDeg;

		/** タイトルに戻るか */
		bool m_isRequestTitle;
	};
}
#endif // APP_ENABLE_PARAMETER_HOTRELOAD
