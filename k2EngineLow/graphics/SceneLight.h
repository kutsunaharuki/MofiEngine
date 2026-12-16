/**
 * @file SceneLight.h
 * @brief シーンライトクラス
 */
#pragma once


namespace nsK2EngineLow 
{
	class SceneLight
	{
	public:
		/**
		 * @brief 環境光の構造体
		 */
		struct AmbientLight
		{
			Vector3 ambient; // 環境光の色
			float pad0;		 // パディング(空けるだけ)


			AmbientLight()
				: ambient(Vector3(1.0f, 1.0f, 1.0f))
				, pad0()
			{}
		};


		/**
		 * @brief ディレクションライトの構造体
		 */
		struct DirectionLight
		{
			Vector3 direction;				// ライトの方向
			float pad0;						// パディング(空けるだけ)
			Vector3 color;					// ライトの色
			float pad1;						// パディング(空けるだけ)


			DirectionLight()
				: direction(Vector3(1.0f, -0.5f, 1.0f))
				, pad0()
				, color(Vector3(1.0f, 0.35f, 0.55f))
				, pad1()
			{}
		};


		/**
		 * @brief ライトの構造体
		 */
		struct Light
		{
			Vector3 eyePos;		// 視点の位置
			float specPower;	// スぺキュラの絞り
			float reflectPower;	// 反射の強さ
			Vector3 pad3;		// パディング(空けるだけ)


			Light()
				: eyePos(g_camera3D->GetPosition())
				, specPower(1.0f)
				, reflectPower(0.1f)
			{}
		};


		/** 影を落とすモデルの最大数(CharacterShadow.hlsli の MAX_SHADOW_CASTER と必ず合わせる) */
		static constexpr int MAX_SHADOW_CASTER = 64;


		/**
		 * @brief 影を落とすモデル 1 つ分の構造体(シャドウマップのどのマスに、どの範囲を写したか)
		 * @details RenderingEngine がシャドウマップを描く時に入れる
		 */
		struct ShadowCasterParam
		{
			float centerX = 0.0f;			// 写す範囲の真ん中(ライトから見た横)
			float centerY = 0.0f;			// 写す範囲の真ん中(ライトから見た縦)
			float halfSize = 1.0f;			// 写す範囲の半分の大きさ
			float nearDepth = 0.0f;			// 写す範囲の一番手前(ライトの向きの距離)
			float depthRange = 1.0f;		// 写す範囲の奥行き
			float floorY = 0.0f;			// これより低い所には影を落とさない(下の階に漏れないように)
			float tileOffsetU = 0.0f;		// シャドウマップの中のマスの左上(UV)
			float tileOffsetV = 0.0f;
		};


		/**
		 * @brief 影の構造体
		 */
		struct ShadowParam
		{
			Vector3 right;					// ライトから見た横の向き
			float tileSize;					// マス 1 つの大きさ(UV)
			Vector3 up;						// ライトから見た縦の向き
			float atlasSize;				// シャドウマップの解像度(ピクセル)
			Vector3 direction;				// 影を落とす光の向き
			int casterNum;					// 影を落とすモデルの数
			float softness;					// 影を落とす体から 1 離れるごとに、ふちをどれだけぼかすか
			float maxBlur;					// ぼかす幅の上限(ワールドの長さ)
			float strength;					// 影の濃さ(0 = 影なし、1 = 直接光が全部消える)
			float pad;						// パディング(空けるだけ)
			ShadowCasterParam casterList[MAX_SHADOW_CASTER];

			ShadowParam()
				: right(Vector3(1.0f, 0.0f, 0.0f))
				, tileSize(1.0f)
				, up(Vector3(0.0f, 0.0f, 1.0f))
				, atlasSize(1.0f)
				, direction(Vector3(0.0f, -1.0f, 0.0f))
				, casterNum(0)
				, softness(0.025f)
				, maxBlur(5.0f)
				, strength(1.0f)
				, pad(0.0f)
			{}
		};


		/**
		 * @brief ポイントライトの構造体
		 */
		struct PTLight
		{
			Vector3 ptPosition;            // ポイントライトの位置
			float ptRange;				   // 影響範囲(距離で明るさが0になる)
			Vector3 ptColor;			   // 色
			float pad6;
			Vector3 ptDirection;
			float ptAngle;				   // ライトの角度(照らす円錐の広さ)


			PTLight()
				: ptPosition(Vector3(0.0f, 0.0f, 0.0f))
				, ptRange(10.0f)
				, ptColor(Vector3(1.0f, 1.0f, 1.0f))
				, ptDirection(Vector3(0.0f, -1.0f, 0.0f))
				, ptAngle(30.0f)
			{}
		};


		/** 輪郭線の種類の数(シェーダーの MAX_OUTLINE_TYPES と PSMainOutline0〜7 の数と必ず合わせる) */
		static constexpr int MAX_OUTLINE_TYPES = 8;


		/**
		 * @brief 輪郭線(アウトライン)の 1 種類ぶんのパラメータの構造体
		 * @details ディファードライティングで、輪郭線を付ける印(G-Buffer のワールド座標の w = 2 + 種類の番号)の
		 *          まわりを塗る。ライティングと同じ定数バッファで送るので、ここに置く
		 *          どの種類を何に使うか(警備員・少年など)はゲーム側で決める
		 */
		struct OutlineParam
		{
			Vector3 color;                  // 線の色(solid = 1 の時。0〜1)
			float widthRate;                // 太さの倍率(基本の太さ × これ。0 なら付けない)
			float solid;                    // 1 = color の単色、0 = キャラのテクスチャの色 × darkRate
			float darkRate;                 // テクスチャの色を暗くする割合(0.3 なら 3 割の明るさ)
			float distanceFade;             // 遠くで細くする強さ(0 = 細くしない、1 = 一番遠いと 0 まで細くなる)
			float pad;                      // パディング(空けるだけ)

			OutlineParam()
				: color(Vector3(0.0f, 0.0f, 0.0f))
				, widthRate(0.0f)
				, solid(1.0f)
				, darkRate(0.3f)
				, distanceFade(0.0f)
				, pad(0.0f)
			{}
		};


		/**
		 * @brief ライトの定数バッファの構造体
		 * @details: これまで入れた物をまとめて定数バッファに入れるための構造体
		 */
		struct LightCB
		{
			DirectionLight directionLight;		   // ディレクションライト
			AmbientLight ambientLight;			   // 環境光
			Light light;						   // ライト
			ShadowParam shadowParam;			   // 影
			
			static const int MAX_POINT_LIGHTS = 4; // 最大ポイントライト数
			PTLight ptLights[MAX_POINT_LIGHTS];    // ポイントライト
			int numPointLights;                    // 今使っているポイントライトの数
			Vector3 pad7;                          // パディング(空けるだけ)
			// 輪郭線(シェーダーの並びと必ず合わせる。deferredLighting.fx)
			OutlineParam outlineList[MAX_OUTLINE_TYPES]; // 種類ごとの線の設定
			float outlineBaseWidth;                // 基本の太さ(ピクセル。倍率 1.0 の太さ)
			float outlineDepthThreshold;           // 手前と奥のキャラの間にも線を引く、距離の差
			float outlineMaxWidth;                 // 全部の種類の中で一番太い線(ピクセル。シェーダーがまわりを調べる範囲)
			float outlineFadeStart;                // この距離から細くなり始める
			float outlineFadeEnd;                  // この距離で一番細くなる
			float pad8[3];                         // パディング(空けるだけ)


			LightCB()
				: directionLight(DirectionLight())
				, ambientLight(AmbientLight())
				, light(Light())
				, shadowParam(ShadowParam())
				, numPointLights(0)
				, outlineBaseWidth(0.0f)
				, outlineDepthThreshold(50.0f)
				, outlineMaxWidth(0.0f)
				, outlineFadeStart(380.0f)
				, outlineFadeEnd(1100.0f)
				, pad8{ 0.0f, 0.0f, 0.0f }
			{}
		};
		
		/**
		 * @brief シーンライトのインスタンスを取得
		 * @return シーンライトのインスタンス
		 * @details: SceneLight::GetInstance()を呼ぶことで「唯一の1個」(←staticなので) にアクセスが可能になる
		 */
		static SceneLight& GetInstance()
		{
			static SceneLight instance; // 最初に呼ばれた時に「1回」だけ生成される
			return instance;
		}

		//===============================================//
		// ライトのAPI
		//===============================================//
		/**
		 * @brief ライトの方向を設定(Vector3用)
		 * @param dir ライトの方向
		 */
		void SetDirection(const Vector3& dir)
		{
			m_lightCB.directionLight.direction = dir;
			// 一旦正規化しておく
			m_lightCB.directionLight.direction.Normalize();
		}

		/**
		 * @brief ライトの色を設定(Vector3用)
		 * @param color ライトの色
		 */
		void SetColor(const Vector3& color)
		{
			m_lightCB.directionLight.color = color;
		}

		/**
		 * @brief 環境光を設定(Vector3用)
		 * @param ambient 環境光の色
		 */
		void SetAmbient(const Vector3& ambient)
		{
			m_lightCB.ambientLight.ambient = ambient;
		}

		/**
		 * @brief 影の付け方を設定
		 * @param direction 影を落とす光の向き(下向き。傾けるほど影が横に伸びる。明るさの計算に使う SetDirection とは別)
		 * @param softness 影を落とす体から 1 離れるごとに、ふちをどれだけぼかすか(0 = 全部くっきり)
		 * @param maxBlur ぼかす幅の上限(ワールドの長さ)
		 * @param strength 影の濃さ(0 = 影なし、1 = 直接光が全部消える)
		 */
		void SetShadow(const Vector3& direction, const float softness, const float maxBlur, const float strength)
		{
			ShadowParam& shadow = m_lightCB.shadowParam;
			shadow.softness = softness;
			shadow.maxBlur = maxBlur;
			shadow.strength = strength;

			// 向きが決まらない時は、前の向きのままにする
			if (direction.LengthSq() <= 0.0f) return;
			shadow.direction = direction;
			shadow.direction.Normalize();

			// ライトから見た横・縦の向き。縦はワールドの Z に合わせる
			// ※ 光が Z と平行な時は、横が決まらなくなるので Y に合わせる
			const bool isAlongZ = fabsf(shadow.direction.z) > 0.99f;
			const Vector3 upBase = isAlongZ ? Vector3(0.0f, 1.0f, 0.0f) : Vector3(0.0f, 0.0f, 1.0f);
			shadow.right.Cross(upBase, shadow.direction);
			shadow.right.Normalize();
			shadow.up.Cross(shadow.direction, shadow.right);
			shadow.up.Normalize();
		}

		/**
		 * @brief 輪郭線(アウトライン)の 1 種類ぶんを設定
		 * @param type 種類の番号(0 〜 MAX_OUTLINE_TYPES - 1)
		 * @param param 線の設定(色・太さの倍率・単色かテクスチャの色か・遠くで細くする強さ)
		 * @details 線が付くのは、ModelRender::SetOutlineType(type) にしたモデルだけ
		 */
		void SetOutline(const int type, const OutlineParam& param)
		{
			if (type < 0 || type >= MAX_OUTLINE_TYPES)
			{
				return;
			}
			m_lightCB.outlineList[type] = param;
			UpdateOutlineMaxWidth();
		}

		/**
		 * @brief 輪郭線の全種類共通の設定
		 * @param baseWidth 基本の太さ(ピクセル。倍率 1.0 の太さ。0 なら線を出さない)
		 * @param depthThreshold 手前と奥のキャラの間にも線を引く、距離の差(小さいほど、近いキャラ同士の間にも線が出る)
		 * @param fadeStart この距離から細くなり始める(distanceFade が 0 より大きい種類だけ)
		 * @param fadeEnd この距離で一番細くなる
		 */
		void SetOutlineCommon(const float baseWidth, const float depthThreshold, const float fadeStart, const float fadeEnd)
		{
			m_lightCB.outlineBaseWidth = baseWidth;
			m_lightCB.outlineDepthThreshold = depthThreshold;
			m_lightCB.outlineFadeStart = fadeStart;
			m_lightCB.outlineFadeEnd = fadeEnd;
			UpdateOutlineMaxWidth();
		}

		/**
		 * @brief ライトの定数バッファを取得
		 * @return ライトの定数バッファ
		 * @details: b1に渡す構造体
		 */
		LightCB& GetLightCB() { return m_lightCB; }


	private:
		/**
		 * @brief コンストラクタ
		 * @details; privateにすることで、外部からのインスタンス化を防ぐことができる
		 */
		SceneLight() {}

		/**
		 * @brief シェーダーがまわりを調べる範囲(一番太い線の太さ)を計算し直す
		 * @details 遠くで細くするのは調べた後なので、ここでは近くの一番太い太さで決める
		 */
		void UpdateOutlineMaxWidth()
		{
			float maxRate = 0.0f;
			for (const OutlineParam& outline : m_lightCB.outlineList)
			{
				if (outline.widthRate > maxRate)
				{
					maxRate = outline.widthRate;
				}
			}
			m_lightCB.outlineMaxWidth = m_lightCB.outlineBaseWidth * maxRate;
		}


		/** ライトの定数バッファ */
		LightCB m_lightCB;
	};
}