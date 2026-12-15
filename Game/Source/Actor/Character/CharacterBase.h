/*
 * @file CharacterBase.h
 * @brief キャラクターの基底クラス
 */
#pragma once
#include "Source/Actor/Actor.h"
#include "Source/Stage/Object/OutlineParameter.h"


namespace app
{
	namespace actor
	{
		/** アニメーションデータ */
		struct AnimationData
		{
			/** ファイルネーム */
			const char* fileName;
			/** ループするかのフラグ */
			const bool isLoop;
		};




		/****************************************************/


		/** モデルデータ */
		struct ModelData
		{
			/** ファイルネーム */
			const char* fileName;
			/** アニメーションデータ */
			const AnimationData* animationData;
			/** モデルの上方向 */
			const EnModelUpAxis upAxis;
			/** アニメーションクリップの数 */
			const uint8_t clipNum;
		};




		/***************************************************/
		
		
		/** 前方宣言 */
		class CharacterStateMachine;


		/**
		 * @brief キャラクターの基底クラス
		 */
		class CharacterBase : public Actor
		{
		public:
			CharacterBase();
			virtual ~CharacterBase() override;


		protected:
			/**
			 * @brief 初期化処理
			 * @param modelData モデルデータ
			 * @param outlineType 輪郭線の種類(線の色と太さは Outline.json の種類ごとの設定)
			 * @details モデルデータは共通して使うものなので用意している。
			 *          アニメーションクリップの読み込みと、モデルの初期化を行う
			 */
			void Init(const ModelData& modelData, const stage::OutlineType outlineType);


		public:
			/** 初期化処理(キャラクターコントローラーを作る) */
			virtual bool Start() override;
			/** 更新処理 */
			virtual void Update() override;
			/** 描画処理 */
			virtual void Render(RenderContext& rc) override;

			/**
			 * @brief キャラクターコントローラーを作る(物理の世界に登録する)
			 * @details Start の中で呼ばれる。
			 *          ※ 物理の世界はメインスレッドが毎フレーム進めているので、必ずメインスレッドで呼ぶ。
			 *             読み込みのスレッドで作ったキャラクターは、読み込みが終わった後にメインスレッドでこれを呼ぶ
			 */
			void InitCharacterController();


		public:
			/**
			 * @brief 移動速度を設定
			 * @param speed 移動速度
			 * @details キャラクターコントローラーで動かすために移動速度を設定させる関数を用意
			 */
			void SetMoveSpeed(const Vector3& speed) { m_moveSpeed = speed; }
			/**
			 * @brief 移動速度を取得
			 * @return 移動速度
			 * @details 縦(y)の速度は、ジャンプや重力で毎フレーム積み重ねるので、取得してから変える
			 */
			const Vector3& GetMoveSpeed() const { return m_moveSpeed; }
			/**
			 * @brief キャラクターが地面についているかどうかを判定
			 * @return 地面に付いていたらtrue
			 */
			bool IsOnGround() const { return m_characterController.IsOnGround(); }
			/**
			 * @brief 指定した位置に移動させる(ワープ)
			 * @param position 移動先
			 * @details キャラクターコントローラーの位置も合わせて変えて、移動速度は 0 に戻す。
			 *          SetPosition だけだと、次の更新でキャラクターコントローラーの位置に戻されるので、こちらを使う。
			 *          当たり判定の体もすぐ動かす(更新しないキャラクターの体が、前の場所に残らないように)
			 */
			void Warp(const Vector3& position)
			{
				// 当たり判定の体も一緒に動かす
				// ※ キャラクターコントローラーの SetPosition は位置の数字を変えるだけで、体は次の更新(Execute)で動く。
				//    隠している増援のように更新しないキャラクターは、体が前の場所に残って、ほかのキャラクターがぶつかってしまう
				// ※ 体の真ん中は足元より上にある(カプセルの半分 + 半径)ので、今の足元との差をそのまま使う
				btTransform& bodyTransform = m_characterController.GetRigidBody()->GetBody()->getWorldTransform();
				const float bodyOffsetY = bodyTransform.getOrigin().y() - m_characterController.GetPosition().y;
				bodyTransform.setOrigin(btVector3(position.x, position.y + bodyOffsetY, position.z));

				m_characterController.SetPosition(position);
				m_transform.SetLocalPosition(position);
				m_moveSpeed = Vector3(0.0f, 0.0f, 0.0f);
			}
			/**
			 * @brief うっすら消す時の濃さを設定
			 * @param alpha 濃さ(1 = ふつう、0 = 全部消える)
			 */
			void SetFadeAlpha(const float alpha) { m_modelRender.SetDitherAlpha(alpha); }
			/**
			 * @brief ほかのキャラクターとぶつからないようにする(すり抜ける)
			 * @details 捕まった悪党と、連れていく警備員に使う(2 人がぶつかって歩けなくなったり、主人公の通り道をふさいだりしないように)。
			 *          ※ 壁や置物には、今までどおりぶつかる
			 */
			void DisableCharacterCollision()
			{
				// 当たり判定の体を、どのグループにも入れない → ほかのキャラクターの移動の判定で無視される
				btBroadphaseProxy* proxy = m_characterController.GetRigidBody()->GetBody()->getBroadphaseHandle();
				if (proxy != nullptr) proxy->m_collisionFilterGroup = 0;
			}
			/**
			 * @brief 当たり判定の体(レイで「誰に当たったか」を比較する用)
			 * @return 
			 */
			const btCollisionObject* GetCollisionObject() const
			{
				// エンジンの GetRigidBody に const 版が無いので外す(読むだけ)
				return const_cast<CharacterController&>(m_characterController).GetRigidBody()->GetBody();
			}
			/**
			 * @brief 目立ちやすさの倍率
			 * @return 普段は 1.0
			 * @details 目立つ行動をしていたら、1,0 より値が大きくなるようにする
			 * 何をして目立つかは継承先で決める
			 */
			virtual float GetNoticeScale() const { return 1.0f; }
			/**
			 * @brief 悪党が見る高さ(足元から)
			 * @param defaultHeight ふつうの高さ(悪党の目の設定の targetHeight)
			 * @return 見る高さ。ふつうは defaultHeight のまま
			 * @details しゃがむと低くなる。悪党の目からこの高さに線を引いて、物にさえぎられたら見えない
			 *          (低い物の陰では見つかりにくく、何もない所ではふつうに見つかる)
			 */
			virtual float GetVisionTargetHeight(const float defaultHeight) const { return defaultHeight; }
			/**
			 * @brief 悪党に見つかる状態か
			 * @return 見つかるなら true(ふつうは true)
			 * @details 主人公は、カメラを構えている時だけ見つかる
			 */
			virtual bool CanBeFound() const { return true; }
			/**
			 * @brief 時間の倍率(スローモーション)
			 * @return 普段は 1.0(主人公はずっと 1.0)
			 * @details 悪党・客は util::WorldTime の倍率を返す。移動とアニメーションの速さにかける
			 */
			virtual float GetTimeScale() const { return 1.0f; }
			/**
			 * @brief 重力の強さ(1 秒に、落ちる速さがどれだけ増えるか)
			 * @return 普段は DEFAULT_GRAVITY(主人公は JSON の gravity)
			 */
			virtual float GetGravity() const { return DEFAULT_GRAVITY; }


		public:
			/** 重力の強さ(主人公の gravity の初期値と同じ) */
			static constexpr float DEFAULT_GRAVITY = 1500.0f;


		protected:
			/**
			 * @brief 足音を 1 回鳴らすまでに歩く長さ(1 歩の長さ)
			 * @return 0 なら足音を鳴らさない(客など)
			 */
			virtual float GetFootstepStride() const { return 0.0f; }
			/**
			 * @brief 今、足音を鳴らしてよいか
			 * @return 普段は true(悪党は、主人公の近くにいる時だけ true にする)
			 */
			virtual bool CanPlayFootstep() const { return true; }


		private:
			/**
			 * @brief 歩いた長さを足していき、1 歩分になったら足音を鳴らす
			 * @param prevPosition 動く前の位置
			 */
			void UpdateFootstep(const Vector3& prevPosition);


		protected:
			/** キャラクターステートマシン */
			std::unique_ptr<CharacterStateMachine> m_characterStateMachine;
			/** アニメーションクリップ */
			std::unique_ptr<AnimationClip[]> m_animationClips;
			/** キャラクターコントローラー */
			CharacterController m_characterController;
			/** アニメーションクリップ数 */
			int m_clipNum;
			/** モデルの上方向 */
			EnModelUpAxis m_upAxis;
			/** 移動速度 */
			Vector3 m_moveSpeed;
			/** メンバー */
			bool m_isModelUpdate;


		private:
			/** 前に足音を鳴らしてから歩いた長さ */
			float m_footstepDistance;
		};
	}
}