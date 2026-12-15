/**
 * @file TwoBoneIK.h
 * @brief 2 本のボーンで IK を計算するクラス
 */
#pragma once


namespace app
{
	namespace actor
	{
		/**
		 * @brief 2 本のボーンで IK を計算するクラス
		 */
		class TwoBoneIK
		{
		public:
			TwoBoneIK();

			/**
			 * @brief 骨を探して覚える
			 * @param modelRender 曲げる対象のモデル(借りるだけ)
			 * @param upperBoneName 上の腕の骨(肩の部分)
			 * @param lowerBoneName 下の腕の骨(ひじの部分)
			 * @param handBoneName 手の骨(手首の部分)
			 * @param indexBoneName 人さし指の付け根の骨(手の向きを合わせる時に使う。空なら手の向きは変えない)
			 * @param pinkyBoneName 小指の付け根の骨(同上)
			 * @return 腕の 3 つが見つかれば true
			 */
			bool Init(
				ModelRender& modelRender,
				const std::string& upperBoneName,
				const std::string& lowerBoneName,
				const std::string& handBoneName,
				const std::string& indexBoneName = "",
				const std::string& pinkyBoneName = "");
			/**
			 * @brief 手を目標へ伸ばす
			 * @param inverseWorld モデルのワールド行列の逆行列(ワールドの位置・向きをモデルの空間へ直す。両腕で使い回す)
			 * @param worldTarget 手を届かせたい所(ワールド)
			 * @param worldPole ひじを向けたい向き(ワールド。長さは何でもよい)
			 * @param weight 効かせる強さ(0: アニメーションのまま ～ 1.0 : 目標に届く)
			 */
			void Apply(const Matrix& inverseWorld, const Vector3& worldTarget, const Vector3& worldPole, const float weight);
			/**
			 * @brief 手首を回して、手の向きを合わせる(Apply の後に呼ぶ)
			 * @param inverseWorld モデルのワールド行列の逆行列
			 * @param worldFingerDirection 指先を向けたい向き(ワールド)
			 * @param worldThumbSideDirection 親指側(人さし指の側)を向けたい向き(ワールド)
			 * @param weight 効かせる強さ(0: そのまま ～ 1: 向きがそろう)
			 * @details 指の骨が無い時は何もしない
			 */
			void ApplyHandRotation(const Matrix& inverseWorld, const Vector3& worldFingerDirection, const Vector3& worldThumbSideDirection, const float weight);
			/**
			 * @brief 骨が3つとも見つかっているか
			 * @return 見つかっていれば true
			 */
			bool IsValid() const { return m_upperBone != nullptr && m_lowerBone != nullptr && m_handBone != nullptr; }
			/**
			 * @brief 肩(上の腕の骨)のワールドの位置を取得
			 * @return 肩の位置
			 * @details IsValid が true の時だけ呼ぶ
			 */
			Vector3 GetShoulderWorldPosition() const
			{
				const Matrix& world = m_upperBone->GetWorldMatrix();
				return Vector3(world.m[3][0], world.m[3][1], world.m[3][2]);
			}
			/**
			 * @brief 手の骨のワールドの位置を取得
			 * @return 手の位置
			 * @details IsValid が true の時だけ呼ぶ
			 */
			Vector3 GetHandWorldPosition() const
			{
				const Matrix& world = m_handBone->GetWorldMatrix();
				return Vector3(world.m[3][0], world.m[3][1], world.m[3][2]);
			}


		private:
			/**
			 * @brief 骨の位置を取得(モデルの空間。行列の4行目)
			 * @param bone 骨
			 * @return 位置
			 */
			static Vector3 GetPosition(const Bone& bone);
			/**
			 * @brief 骨とその先の骨全部に同じ動きを適用
			 * @param bone 回す骨
			 * @param delta かける行列(モデルの行列)
			 * @details アニメーション中の骨の行列は親から見た行列ではなくモデルから見た行列なので先の骨も全部回す
			 */
			static void MoveTree(Bone& bone, const Matrix& delta);
			/**
			 * @brief ある点を中心に、骨とその先の骨全部を回す
			 * @param bone 回す骨
			 * @param pivot 中心(モデルの空間)
			 * @param rotation 回転
			 * @details 中心へ寄せる → 回す → 戻す の行列を MoveTree でかける
			 */
			static void RotateTreeAround(Bone& bone, const Vector3& pivot, const Quaternion& rotation);
			/**
			 * @brief 名前で骨を探す
			 * @param name 名前
			 * @return 骨(見つからなければ nullptr)
			 */
			Bone* FindBone(const std::string& name) const;


		private:
			/** 曲げる対象のモデル */
			ModelRender* m_modelRender;
			/** 上の腕の骨(肩の部分) */
			Bone* m_upperBone;
			/** 下の腕の骨(ひじの部分) */
			Bone* m_lowerBone;
			/** 手の骨 */
			Bone* m_handBone;
			/** 人さし指の付け根の骨(無ければ nullptr) */
			Bone* m_indexBone;
			/** 小指の付け根の骨(無ければ nullptr) */
			Bone* m_pinkyBone;
		};
	}
}