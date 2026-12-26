/**
 * @file StageObject.h
 * @brief ステージのオブジェクトの基底クラス
 */
#pragma once
#include "Source/Actor/Actor.h"
#include <memory>
#include <string>


namespace app
{
	namespace actor
	{
		/**
		 * @brief ステージのオブジェクトの基底クラス
		 * @details 回転は度数(オイラー角)で持って、Quaternion はそこから作る。
		 *          エディタとギズモ(ImGuizmo)が度数で扱うため
		 */
		class StageObject : public Actor
		{
		public:
			StageObject();
			~StageObject() override;

			/** 初期化処理(コリジョンを作る) */
			bool Start() override;
			/** 更新処理 */
			void Update() override;
			/** 描画処理(何もしない。StageRenderer がグループごとにまとめて描く) */
			void Render(RenderContext& rc) override;

			/**
			 * @brief 初期化(Stage が JSON を読んだ後に呼ぶ)
			 * @param name 名前
			 * @param modelPath モデルのパス
			 * @param position 位置
			 * @param rotationDeg 回転(度数)
			 * @param scale スケール
			 * @param isCollision コリジョンを付けるか
			 * @param instancedRender 入るグループの描画(StageRenderer::Register で受け取る)
			 */
			void Initialize(
				const std::string& name,
				const std::string& modelPath,
				const Vector3& position,
				const Vector3& rotationDeg,
				const Vector3& scale,
				const bool isCollision,
				InstancedModelRender& instancedRender
			);


		public:
			/**
			 * @brief 入るグループを変える(エディターで反転の有無が変わった時に Stage が呼ぶ)
			 * @param instancedRender 新しいグループの描画
			 * @param isMirrored 新しいグループが反転のグループか
			 */
			void SetInstancedRender(InstancedModelRender& instancedRender, const bool isMirrored);
			/**
			 * @brief 入っているグループの描画を取得
			 * @return グループの描画
			 */
			InstancedModelRender* GetInstancedRender() const { return m_instancedRender; }
			/**
			 * @brief 入っているグループが反転のグループか
			 * @return 反転のグループなら true
			 * @details スケールを変えた直後は、今のスケールの反転の有無と違うことがある(違えばグループを移す)
			 */
			bool IsInMirroredGroup() const { return m_isInMirroredGroup; }


		public:
			/**
			 * @brief コリジョンを、今の位置・回転・スケールで作り直す
			 * @details エディタで動かし終わった時に呼ぶ(毎フレーム呼ぶと重い)
			 */
			void RebuildCollision();

			/**
			 * @brief 名前を設定
			 * @param name 名前
			 */
			void SetName(const std::string& name) { m_name = name; }
			/**
			 * @brief 名前を取得
			 * @return 名前
			 */
			const std::string& GetName() const { return m_name; }

			/**
			 * @brief モデルのパスを取得
			 * @return モデルのパス
			 */
			const std::string& GetModelPath() const { return m_modelPath; }

			/**
			 * @brief 位置を取得
			 * @return 位置
			 * @details 親がいないので、ワールドの位置 = ローカルの位置
			 */
			const Vector3& GetPosition() const { return m_transform.GetWorldPosition(); }
			/**
			 * @brief スケールを取得
			 * @return スケール
			 */
			const Vector3& GetScale() const { return m_transform.GetWorldScale(); }

			/**
			 * @brief 回転を度数で設定
			 * @param rotationDeg 回転(度数)
			 */
			void SetRotationDeg(const Vector3& rotationDeg);
			/**
			 * @brief 回転を度数で取得
			 * @return 回転(度数)
			 */
			const Vector3& GetRotationDeg() const { return m_rotationDeg; }

			/**
			 * @brief コリジョンを付けるかを設定
			 * @param isCollision 付けるか
			 * @details 反映するには RebuildCollision を呼ぶ
			 */
			void SetIsCollision(const bool isCollision) { m_isCollision = isCollision; }
			/**
			 * @brief コリジョンを付けるか
			 * @return 付けるなら true
			 */
			bool IsCollision() const { return m_isCollision; }
			/**
			 * @brief 当たり判定の物を取得(デバッグで線を描くのに使う)
			 * @return 当たり判定の物(付けていなければ nullptr)
			 */
			const btCollisionObject* GetCollisionObject() const { return m_physicsObject ? m_physicsObject->GetbtCollisionObject() : nullptr; }
			/**
			 * @brief 盗まれたかを設定
			 * @param isStolen 盗まれたら true(描かなくなる。当たり判定は残す)
			 */
			void SetIsStolen(const bool isStolen) { m_isStolen = isStolen; }
			/**
			 * @brief 盗まれたかを取得
			 * @return 盗まれたら true
			 */
			bool IsStolen() const { return m_isStolen; }
			/**
			 * @brief 持たれている時の行列を設定(悪党が両手で持っている時)
			 * @param heldMatrix 持たれている時の行列
			 */
			void SetHeldMatrix(const Matrix& heldMatrix) { m_heldMatrix = heldMatrix; m_isHeld = true; }
			/**
			 * @brief 持たれているのをやめる(盗まれた印は残るので描かれなくなる)
			 */
			void ClearHeld() { m_isHeld = false; }
			/**
			 * @brief 持たれているかの取得
			 * @return 持たれているなら true
			 */
			bool IsHeld() const { return m_isHeld; }
			/**
			 * @brief 描く行列を取得(持たれている時は手の所で祖霊画は置いたところ)
			 * @return 描く行列
			 */
			const Matrix& GetDrawMatrix() const { return m_isHeld ? m_heldMatrix : m_worldMatrix; }
			/**
			 * @brief モデルのポリゴン(三角形)の数を取得
			 * @return 三角形の数
			 * @details 読み込んだ時に1回だけ数えて覚えておく
			 */
			int GetTriangleCount() const { return m_triangleCount; }


		public:
			/**
			 * @brief スケールが反転しているか
			 * @param scale スケール
			 * @return 反転していれば true
			 * @details 3ds Max のミラーで置いた物は、スケールがマイナスになる
			 */
			static bool IsMirrored(const Vector3& scale);
			/**
			 * @brief 度数の回転から Quaternion を作る
			 * @param rotationDeg 回転(度数)
			 * @return 回転
			 * @details ギズモと同じ計算(ImGuizmo)を使うので、ギズモで回した結果と必ず一致する
			 */
			static Quaternion ToQuaternion(const Vector3& rotationDeg);
			/**
			 * @brief Quaternion を度数の回転にする
			 * @param rotation 回転
			 * @return 回転(度数)
			 * @details tkl から読み込んだ回転を、度数にするのに使う
			 */
			static Vector3 ToRotationDeg(const Quaternion& rotation);
			/**
			 * @brief 回転の行列を度数の回転にする
			 * @param rotationMatrix 回転だけの行列(スケールと位置は入れない)
			 * @return 回転(度数)
			 * @details ToQuaternion と同じ順番(X → Y → Z)で分ける。
			 *          Y がちょうど ±90 度の時(ジンバルロック)も、正しい向きになるように求める
			 */
			static Vector3 RotationMatrixToDeg(const Matrix& rotationMatrix);
			/**
			 * @brief モデルを囲む球の中心(ワールド)を取得
			 * @return 球の中心(ワールド)
			 */
			const Vector3& GetBoundingCenter() const { return m_boundingCenter; }
			/**
			 * @brief モデルを囲む球の半径を取得
			 * @return 球の半径
			 */
			float GetBoundingRadius() const { return m_boundingRadius; }

			/**
			 * @brief モデルを囲む箱の小さい方の角(ワールド)を取得
			 * @return 箱の小さい方の角(ワールド)
			 */
			const Vector3& GetWorldAABBMin() const { return m_worldAABBMin; }
			/**
			 * @brief モデルを囲む箱の大きい方の角(ワールド)を取得
			 * @return 箱の大きい方の角(ワールド)
			 */
			const Vector3& GetWorldAABBMax() const { return m_worldAABBMax; }
			/**
			 * @brief ワールド行列を取得
			 * @return ワールド行列
			 */
			const Matrix& GetWorldMatrix() const { return m_worldMatrix; }


		private:
			/**
			 * @brief トランスフォームを更新して、ワールド行列(m_worldMatrix)を作り直す
			 * @details コリジョンはワールド行列から作るので、作る前にも呼ぶ
			 */
			void ApplyTransform();
			/**
			 * @brief 囲む球を今のワールド行列で計算し直す
			 */
			void UpdateBoundingSphere();


		private:
			/** モデルを囲むボックス(モデルの座標系。読み込み時に1回だけ作る) */
			AABB m_localAABB;
			/** 囲む球の中心(ワールド) */
			Vector3 m_boundingCenter;
			/** 囲む球の半径 */
			float m_boundingRadius;

			/** 囲む箱の小さい方の角(ワールド) */
			Vector3 m_worldAABBMin;
			/** 囲む箱の大きい方の角(ワールド) */
			Vector3 m_worldAABBMax;
			/** ワールド行列(Z-upの補正込み。StageRenderer がインスタンスの行列として使う) */
			Matrix m_worldMatrix;
			/** 持たれている時に描く行列 */
			Matrix m_heldMatrix;
			/**
			 * 入っているグループの描画(持ち主は StageRenderer)
			 * ※ Model ではなくこちらを持つ。グループが大きく作り直されると Model は新しくなるが、これのアドレスは変わらないため
			 *    Model(tkm とワールド行列の計算・コリジョンに使う)は GetModel() でその都度もらう
			 */
			InstancedModelRender* m_instancedRender;
			/** 入っているグループが反転のグループか */
			bool m_isInMirroredGroup;


			/** 名前(一覧の表示と保存用) */
			std::string m_name;
			/** モデルのパス(保存用と、StageRenderer のグループのキー) */
			std::string m_modelPath;
			/** 回転(度数) */
			Vector3 m_rotationDeg;
			/** 静的当たり判定 */
			std::unique_ptr<PhysicsStaticObject> m_physicsObject;
			/** コリジョンを付けるか */
			bool m_isCollision;
			/** 盗まれたか(盗まれた絵は描かない。JSON には書かない) */
			bool m_isStolen;
			/** 持たれているか */
			bool m_isHeld;
			/** モデルのポリゴン(三角形)の数 */
			int m_triangleCount;

			/** 前にワールド行列を作った時の位置(変わっていなければ作り直さない) */
			Vector3 m_appliedPosition;
			/** 前にワールド行列を作った時の回転 */
			Quaternion m_appliedRotation;
			/** 前にワールド行列を作った時のスケール */
			Vector3 m_appliedScale;
			/** ワールド行列を作ってあるか(false なら、値が同じでも作り直す) */
			bool m_isTransformApplied;
		};
	}
}
