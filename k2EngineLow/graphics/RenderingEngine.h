/**
 * @file RenderingEngine.h
 * @brief レンダリングエンジン
 */
#pragma once


namespace nsK2EngineLow
{
	class RenderingEngine
	{
	public:
		/**
		 * @brief インスタンスを取得
		 * @return レンダリングエンジンのインスタンス
		 */
		static RenderingEngine& GetInstance()
		{
			static RenderingEngine instance;
			return instance;
		}

		/**
		 * @brief モデルをリストに追加
		 * @param model モデル
		 * @details: ModelRenderクラスのDrawから呼ばれる事を想定している
		 */
		void AddModel(Model& model) { m_models.push_back(&model); }
		/**
		 * @brief ファインダーモデルをリストに追加
		 * @param model ファインダーモデル
		 * @details : ModelRenderクラスのDrawから呼ばれる事を想定している
		 */
		void AddFinderModel(Model& model) { m_finderModels.push_back(&model); }
		/**
		 * @brief スプライトレンダーをリストに追加する
		 * @param spriteRender スプライトレンダー
		 */
		void AddSpriteRender(SpriteRender& spriteRender) { m_render2DList.push_back(&spriteRender); }
		/**
		 * @brief フォントレンダーをリストに追加する
		 * @param fontRender フォントレンダー
		 * @details スプライトと同じリストに入るので、登録した順番に重なる
		 */
		void AddFontRender(FontRender& fontRender) { m_render2DList.push_back(&fontRender); }

		/**
		 * @brief レンダリングエンジンの実行
		 * @param rc レンダリングコンテキスト
		 * @details: フレームの最後に呼ばれる事を想定している
		 * (例) RenderingEngine::Excute(rc) ← 登録された全モデルをパスの順番通りに描画する
		 *      1.シャドウマップ(ライト視点)
		 *      2.フォワードレンダリングパス(カメラ視点)
		 *      3.2Dパス(スプライト・フォント)
		 */
		void Execute(RenderContext& rc);

		/**
		 * @brief シャドウキャスターをリストに追加
		 * @param model シャドウモデル
		 * @param skeleton 骨(アニメーションするモデルだけ。骨の位置から、写す範囲を決める。無ければ nullptr)
		 * @param localMin 骨が無いモデルの、モデル空間の箱の小さい方の角
		 * @param localMax 骨が無いモデルの、モデル空間の箱の大きい方の角
		 */
		void AddShadowCaster(Model& model, const Skeleton* skeleton, const Vector3& localMin, const Vector3& localMax)
		{
			m_shadowCasters.push_back({ &model, skeleton, localMin, localMax });
		}

		/**
		 * @brief シャドウマップのテクスチャを取得
		 * @return シャドウマップのテクスチャ(影を落とすモデルごとに、1 マスずつ使う)
		 * @details 「影を受けたい人(モデル)」向けの窓口(API)。RenderTarget をどう持っているかは隠蔽する。
		 */
		Texture& GetShadowMapTexture() { return m_shadowMap.GetRenderTargetTexture(); }

		/**
		 * @brief ライトの初期化
		 */
		void InitializeLight();
		/**
		 * @brief オフスクリーン1 回だけ描くようにする
		 * @param renderTarget 描き先
		 * @param camera カメラ
		 * @param model 描くモデル
		 * @details このフレームの Excute で 1 回だけ描く
		 */
		void RequestSnapshot(RenderTarget& renderTarget, Camera& camera, Model& model)
		{
			RequestSnapshot(renderTarget, camera, std::vector<Model*>{ &model });
		}
		/**
		 * @brief オフスクリーンに 1 回だけ描くようにする(モデルを何個でも)
		 * @param renderTarget 描き先
		 * @param camera カメラ
		 * @param modelList 描くモデルの一覧(フォワード用。本編のファインダーと同じフレームに描かない Model)
		 * @details このフレームの Execute で 1 回だけ描く
		 */
		void RequestSnapshot(RenderTarget& renderTarget, Camera& camera, const std::vector<Model*>& modelList)
		{
			m_snapshotList.push_back({ &renderTarget, &camera, modelList });
		}


		/**
		 * @brief 影が届く範囲(箱)を決める(建物の階など)
		 * @param index 範囲の番号(0 ~ GetShadowAreaCount() - 1)
		 * @param areaMin 箱の小さい方の角
		 * @param areaMax 箱の大きい方の角
		 * @details 箱の中にいるモデルの影は、箱の底より下には落ちない(上の階の影が、下の階に漏れないように)。
		 *          影の細かさには関係しない
		 */
		void SetShadowArea(const int index, const Vector3& areaMin, const Vector3& areaMax);
		/**
		 * @brief 影が届く範囲の数を取得
		 * @return 影が届く範囲の数
		 */
		int GetShadowAreaCount() const { return MAX_SHADOW_AREA; }


		/**
		 * @brief スクリーンブラーのぼかしの強さを取得
		 * @return スクリーンブラーのぼかしの強さ
		 */
		float& GetScreenBlurPower() { return m_screenBlurPower; }
		/**
		 * @brief ブルーム効果の有効化
		 * @return 有効か無効かどうか
		 */
		bool& IsEnableBloom() { return m_isEnableBloom; }
		/**
		 * @brief DoFの有効化
		 * @return 有効か無効かどうか
		 */
		bool& IsEnableDoF() { return m_isEnableDoF; }
		/**
		 * @brief ブルーム効果の閾値を取得
		 * @return ブルーム効果の閾値
		 */
		float& GetBloomThreshold() { return m_bloomCB.threshold; }
		/**
		 * @brief ブルーム効果の強さを取得
		 * @return ブルーム効果の強さ
		 */
		float& GetBloomIntensity() { return m_bloomIntensity; }

		/**
		 * @brief ブルーム効果の閾値を設定
		 * @param threshold ブルーム効果の閾値
		 */
		inline void SetBloomThreshold(float threshold)
		{
			m_bloomCB.threshold = threshold;
		}
		/**
		 * @brief ブルーム効果の強さを取得
		 * @param intensity ブルーム効果の強さ
		 */
		inline void SetBloomIntensity(float intensity)
		{
			m_bloomIntensity = intensity;
			m_additiveBlendSprite.SetMulColor(Vector4(m_bloomIntensity, m_bloomIntensity, m_bloomIntensity, 1.0f));
		}
		/**
		 * @brief PhotoCaptureを登録する関数
		 * @param capture PhotoCapture
		 * @details PhotoCaptureを設定することでレンダリングエンジンの機能を扱える
		 */
		inline void SetPhotoCapture(PhotoCapture* capture)
		{
			m_photoCapture = capture;
		}


		/** サブビュー(本編とは別のカメラで、別の描き先に描く画面)の最大数 */
		static const int MAX_SUB_VIEW = 4;

		/**
		 * @brief サブビューを使う(描き先が無ければ作る)
		 * @param index サブビューの番号(0 ~ MAX_SUB_VIEW - 1)
		 * @param width 描き先の横の解像度
		 * @param height 描き先の縦の解像度
		 * @details 描き先は最初の 1 回だけ作る(2 回目からは使う印を付けるだけで、解像度は変わらない)。
		 *          カメラ(GetSubViewCamera)は、使う側が毎フレーム決める
		 */
		void EnableSubView(const int index, const int width, const int height);
		/**
		 * @brief サブビューを使うのをやめる(描かなくなる。描き先は残す)
		 * @param index サブビューの番号
		 */
		void DisableSubView(const int index);
		/**
		 * @brief サブビューを使っているか
		 * @param index サブビューの番号
		 * @return 使っていれば true
		 */
		bool IsSubViewEnabled(const int index) const;
		/**
		 * @brief どれか 1 つでもサブビューを使っているか
		 * @return 使っていれば true(使っていなければ、サブビュー用のモデルを登録しなくてよい)
		 */
		bool IsAnySubViewEnabled() const;
		/**
		 * @brief サブビューのカメラを取得
		 * @param index サブビューの番号
		 * @return カメラ
		 */
		Camera& GetSubViewCamera(const int index) { return m_subViewCamera[index]; }
		/**
		 * @brief サブビューの描き先を取得
		 * @param index サブビューの番号
		 * @return 描き先(EnableSubView を呼ぶまでは作られていない)
		 */
		RenderTarget& GetSubViewRenderTarget(const int index) { return m_subViewRT[index]; }
		/**
		 * @brief サブビューに描くモデルを登録する(毎フレーム)
		 * @param index サブビューの番号
		 * @param model モデル(サブビューごとに別の Model を渡す。行列の定数バッファが 1 つしかないため)
		 */
		void AddSubViewModel(const int index, Model& model) { m_subViewModels[index].push_back(&model); }


		/**
		 * @brief ブルームのデータ
		 */
		struct BloomCB
		{
			float threshold;
			Vector3 pad9;
		};



		/**
		 * @brief ブルームのデータを取得
		 * @return ブルームのデータ
		 */
		BloomCB& GetBloomCB() { return m_bloomCB; }		


	private:
		/**
		 * @brief 1 回だけ描くリクエスト
		 */
		struct Snapshot
		{
			RenderTarget* renderTarget;
			Camera* camera;
			/** 描くモデルの一覧 */
			std::vector<Model*> modelList;
		};


		/**
		 * @brief 影を落とすモデル
		 */
		struct ShadowCaster
		{
			Model* model;
			/** 骨(無ければ nullptr) */
			const Skeleton* skeleton;
			/** 骨が無いモデルの、モデル空間の箱 */
			Vector3 localMin;
			Vector3 localMax;
		};


		/**
		 * @brief シャドウマップを描く(影を落とすモデルごとに、1 マスずつ使う)
		 * @param rc レンダリングコンテキスト
		 */
		void RenderShadowMap(RenderContext& rc);
		/**
		 * @brief 影を落とすモデルがちょうど写る範囲を計算する
		 * @param caster 影を落とすモデル
		 * @param tileResolution マス 1 つの解像度(ピクセル)
		 * @param outParam 写す範囲
		 */
		void CalcShadowCasterArea(const ShadowCaster& caster, const int tileResolution, SceneLight::ShadowCasterParam& outParam) const;
		/**
		 * @brief 頼まれた物をそれぞれの描き先に 1 回だけ描く
		 * @param rc レンダリングコンテキスト
		 */
		void RenderSnapshot(RenderContext& rc);


	private:
		/**
		 * @brief コンストラクタ
		 * @details: シングルトンパターンを採用しているため、外部からのインスタンス化を禁止するためにprivateにしている
		 */
		RenderingEngine();
		/**
		 * @brief その場所の影を、どの高さまで落とすかを探す
		 * @param position モデルの位置(足元)
		 * @return これより低い所には影を落とさない高さ(どの範囲にも入っていなければ、とても低い所)
		 */
		float FindShadowFloorY(const Vector3& position) const;

		/**
		 * @brief G-Buffer とディファードライティングの初期化
		 * @details シャドウマップを作った後に呼ぶ(ライティングのスプライトがシャドウマップを使うため)
		 */
		void InitDeferredRendering();
		/**
		 * @brief 使っているサブビューを、それぞれのカメラで描く
		 * @param rc レンダリングコンテキスト
		 */
		void RenderSubViews(RenderContext& rc);


	private:

		/** サブビューのカメラ */
		Camera m_subViewCamera[MAX_SUB_VIEW];
		/** サブビューの描き先 */
		RenderTarget m_subViewRT[MAX_SUB_VIEW];
		/** サブビューの描き先を作ったか */
		bool m_isSubViewCreated[MAX_SUB_VIEW];
		/** サブビューを使っているか */
		bool m_isSubViewEnabled[MAX_SUB_VIEW];
		/** サブビューに描くモデルのリスト(毎フレーム登録) */
		std::vector<Model*> m_subViewModels[MAX_SUB_VIEW];

		/** フォトキャプチャーのポインタ */
		PhotoCapture* m_photoCapture;
		/** ファインダー用モデルのリスト */
		std::vector<Model*> m_finderModels;
		
		/** 1 回だけ描く頼みの一覧 */
		std::vector<Snapshot> m_snapshotList;

		/** ブルーム用 */
		DualBlur m_bloomBlur;
		/** DoF用 */
		DualBlur m_dofBlur;

		/** ブルームのデータ */
		BloomCB m_bloomCB;

		/** ガウシアンブラー */
		GaussianBlur m_screenBlur;
		float m_screenBlurPower;

		/** 加算合成用スプライト */
		Sprite m_additiveBlendSprite;
		/** DoF用スプライト */
		Sprite m_dofSprite;

		/** G-Buffer : 素材の色(深度バッファもこれが持つ) */
		RenderTarget m_gAlbedoRT;
		/** G-Buffer : 法線(w = スペキュラの強さ) */
		RenderTarget m_gNormalRT;
		/** G-Buffer : ワールド座標(w = 1 ならモデルがある) */
		RenderTarget m_gDepthRT;
		/** ディファードライティング(G-Buffer とシャドウマップから、ライティングと影を計算する画面全体のスプライト) */
		Sprite m_deferredLightingSprite;

		/** 素材の色のスプライト */
		Sprite m_albedoSprite;
		/** 法線のスプライト */
		Sprite m_normalSprite;
		/** ワールド座標のスプライト */
		Sprite m_depthSprite;

		/** 輝度抽出の結果(画面サイズ) */
		RenderTarget m_luminanceRT;
		/** 輝度抽出のスプライト */
		Sprite m_luminanceSprite;
		/** ボケスプライト */
		Sprite m_bokeSprite;
		/** ボケスプライトの初期化データ */
		SpriteInitData m_bokeSpriteInitData;
		/** メインレンダリングターゲット */
		RenderTarget m_mainRenderTarget;
		/** 最後に画面へ運ぶだけのスプライト */
		Sprite m_copyToFrameBufferSprite;
		/** スプライトの初期化データ */
		SpriteInitData m_spriteInitData;
		
		
		/** 影が届く範囲の最大数 */
		static const int MAX_SHADOW_AREA = 4;


		/** 影が届く範囲の箱の小さい方の角 */
		Vector3 m_shadowAreaMin[MAX_SHADOW_AREA];
		/** 影が届く範囲の箱の大きい方の角 */
		Vector3 m_shadowAreaMax[MAX_SHADOW_AREA];
		/** シャドウマップ(影を落とすモデルごとに、1 マスずつ使う) */
		RenderTarget m_shadowMap;
		/** 影を落とすモデル(毎フレーム登録) */
		std::vector<ShadowCaster> m_shadowCasters;
		/** モデルのリスト */
		std::vector<Model*> m_models;
		/** 2Dパスで描画するもの(スプライト・文字)のリスト。登録した順番に描画する */
		std::vector<IRender2D*> m_render2DList;

		/** ブルーム効果の有効化 */
		bool m_isEnableBloom;
		/** DoFの有効化フラグ */
		bool m_isEnableDoF;
		/** ブルーム効果の閾値 */
		float m_bloomThreshold;
		/** ブルーム効果の強さ */
		float m_bloomIntensity;
	};
}