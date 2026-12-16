/**
 * @file ModelRender.h
 * @brief モデルレンダークラス
 */
#pragma once


namespace nsK2EngineLow
{
	class ModelRender
	{
	public:
		ModelRender();
		~ModelRender();

		/**
		 * @brief モデルの初期化処理
		 * @param tkmFilePath tkmファイルパス
		 * @param animClips アニメーションクリップ配列
		 * @param upAxis モデルの上方向の軸
		 * @param numAnimClips アニメーションクリップ配列の番号
		 * @param isShadow 影を落とすかどうか
		 * @param reShadow 影を受けるかどうか
		 * @param cullMode カリングモード(どちらの面を描かないか)
		 * @details スケールがマイナス(反転)のモデルは、ポリゴンの表と裏が入れ替わるので、
		 *          D3D12_CULL_MODE_FRONT を渡す。渡さないと、表の面が消えて裏返しに見える
		 */
		void Init(
			const char* tkmFilePath,
			AnimationClip* animClips = nullptr,
			EnModelUpAxis upAxis = EnModelUpAxis::enModelUpAxisZ,
			int numAnimClips = 0,
			const bool isShadow = true,
			const bool reShadow = true,
			const D3D12_CULL_MODE cullMode = D3D12_CULL_MODE_BACK);

		/**
		 * @brief アニメーションの再生
		 * @param clipNo Initで渡した配列の番号
		 * @param interpolateTime 補間時間(単位: 秒)
		 */
		void PlayAnimation(int clipNo, float interpolateTime = 0.0f)
		{
			m_animation.Play(clipNo, interpolateTime);
		}
		/**
		 * @brief アニメーション再生中かどうか
		 * @retunr 再生中ならtrue
		 */
		bool IsPlayingAnimation() const
		{
			return m_animation.IsPlaying();
		}

		/**
		 * @brief アニメーション再生速度の設定
		 * @param speed 再生速度
		 */
		void SetAnimationSpeed(float speed) { m_animationSpeed = speed; }

		/**
		 * @brief モデルの更新処理
		 */
		void Update();

		/**
		 * @brief 影を落とすかどうかの設定
		 * @param isShadow 影を落とすかどうか
		 */
		void SetShadow(bool shadowCaster)
		{
			m_isShadowCaster = shadowCaster;
		}
		/**
		 * @brief 影を受けるかどうかの設定
		 * @param receiveShadow 影を受けるかどうか
		 */
		void SetReceiveShadow(bool receiveShadow)
		{
			m_isReceiveShadow = receiveShadow;
		}

		/**
		 * @brief 輪郭線(アウトライン)の種類を設定
		 * @param outlineType 種類の番号(0 〜 SceneLight::MAX_OUTLINE_TYPES - 1。-1 なら線を付けない)
		 * @details Init より前に呼ぶ(G-Buffer に「線を付ける」印を書くシェーダーを、Init の時に選ぶため)。
		 *          線の色と太さは、種類ごとに SceneLight::SetOutline で決める
		 */
		void SetOutlineType(const int outlineType)
		{
			m_outlineType = outlineType;
		}

		/**
		 * @brief うっすら消す時の濃さを設定
		 * @param alpha 濃さ(1 = ふつうに描く、0 = 全部消える)
		 * @details 網目(ディザ)で点を抜いて、透けて見せる(G-Buffer は半透明を重ねられないため)。
		 *          輪郭線を付けたモデル(SetOutlineType)だけに効く。1 より小さい間は輪郭線を出さず、半分より薄くなったら影も落とさない
		 */
		void SetDitherAlpha(const float alpha)
		{
			m_ditherAlpha = alpha;
			m_deferredModel.SetDitherAlpha(alpha);
			m_finderModel.SetDitherAlpha(alpha);
		}

		/**
		 * @brief 描画処理
		 */
		void Draw(RenderContext& rc);

		/**
		 * @brief 位置を設定
		 * @param pos 位置
		 */
		void SetPosition(const Vector3& pos)
		{
			m_position = pos;
		}

		/**
		 * @brief 回転を設定
		 * @param rot 回転
		 */
		void SetRotation(const Quaternion& rot)
		{
			m_rotation = rot;
		}

		/**
		 * @brief スケールを設定
		 * @param scl スケール
		 */
		void SetScale(const Vector3& scl)
		{
			m_scale = scl;
		}

		/**
		 * @brief 位置、回転、スケールをまとめて設定
		 * @param pos 位置
		 * @param rot 回転
		 * @param scl スケール
		 */
		void SetTRS(
			const Vector3& pos,
			const Quaternion& rot,
			const Vector3& scl)
		{
			SetPosition(pos);
			SetRotation(rot);
			SetScale(scl);
		}

		/**
		 * @brief 位置を取得
		 * @return 位置
		 */
		const Vector3& GetPosition() const { return m_position; }
		/**
		 * @brief 回転を取得
		 * @return 回転
		 */
		const Quaternion& GetRotation() const { return m_rotation; }
		/**
		 * @brief スケールを取得
		 * @return スケール
		 */
		const Vector3& GetScale() const { return m_scale; }
		/**
		 * @brief モデルを取得
		 * @return モデル(ディファード用)
		 * @details 地面などの当たり判定を、モデルの形から作るときに使う
		 *          (例) physicsStaticObject.CreateFromModel(modelRender.GetModel(), modelRender.GetModel().GetWorldMatrix());
		 */
		Model& GetModel() { return m_deferredModel; }
		/**
		 * @brief ボーン番号を名前で探す
		 * @param boneName ボーンの名前(L"mixamorig:Head")
		 * @return ボーン番号(見つからない場合は -1)
		 */
		int FindBoneID(const wchar_t* boneName) const { return m_skeleton.FindBoneID(boneName); }
		/**
		 * @brief ボーンを取得
		 * @param boneNo ボーン番号
		 * @return ボーン
		 */
		Bone* GetBone(const int boneNo) const { return m_skeleton.GetBone(boneNo); }
		/**
		 * @brief フォワード用のモデルを取得
		 * @return ファインダーモデル(オフスクリーンに描くときに使う)
		 */
		Model& GetFinderModel() { return m_finderModel; }


	private:
		/** ディファード用 */
		Model m_deferredModel;
		/** フォーワード用(model.fxでそのままライティング) */
		Model m_forwardModel;
		/** シャドウモデル */
		Model m_shadowModel;

		/** ファインダー用モデル(メインとファインダーが被ってしまうため) */
		Model m_finderModel;

		/** 骨 */
		Skeleton m_skeleton;
		/** アニメーション */
		Animation m_animation;
		/** モデル初期化データ */
		ModelInitData m_modelInitData;
		/** シャドウモデルの初期化データ */
		ModelInitData m_shadowModelInitData;
		/** 骨で動かないモデルの、モデル空間の箱(影を写す範囲に使う) */
		Vector3 m_shadowLocalMin;
		Vector3 m_shadowLocalMax;
		/** 位置 */
		Vector3 m_position;
		/** 回転 */
		Quaternion m_rotation;
		/** スケール */
		Vector3 m_scale;
		/** 影を落とすかどうか */
		bool m_isShadowCaster;
		/** 影を受けるかどうか */
		bool m_isReceiveShadow;
		/** クリップを渡されたかどうか */
		bool m_isAnimted;
		/** 輪郭線の種類の番号(-1 = 付けない。Init の前に決める) */
		int m_outlineType;
		/** アニメーション再生速度 */
		float m_animationSpeed;
		/** うっすら消す時の濃さ(1 = ふつう、0 = 全部消える) */
		float m_ditherAlpha;
	};
}