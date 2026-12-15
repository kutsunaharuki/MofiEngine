/**
 * @file Guard.h
 * @brief 警備員(ミッションを出す人)
 */
#pragma once
#include "Source/Actor/Character/CharacterBase.h"
#include "Source/Util/ParameterManager.h"
#include "Source/Util/WorldTime.h"
#include "Object/GuardParameter.h"


namespace app
{
	namespace actor
	{
		/**
		 * @brief 警備員
		 * @details 何をするか(差し出す・走る)は外から入力として渡す。
		 *          ステートマシンはその入力を見て、ステートを選んでアニメーションさせる
		 */
		class Guard final : public CharacterBase
		{
		public:
			/**
			 * @brief 警備員のアニメーション
			 */
			enum class GuardAnimation : uint8_t
			{
				Idle,			// 待機
				OfferRightHand, // 右手を差し出す
				Run,			// 走る
				ArrestBigMan,	// 大男を捕まえる(後ろからつかんで、手錠をかける)
				ArrestRatMan,	// ねずみ男を捕まえる
				Max				// 最大
			};


		public:
			Guard();
			~Guard() override;

			/** 初期化処理(SetPosition・SetRotation の後に呼ぶ) */
			bool Start() override;
			/** 更新処理 */
			void Update() override;
			/**
			 * @brief 時間の倍率
			 * @return 悪党を捕まえてから連れていく間は、悪党と同じ倍率(スローモーションで 2 人の動きがずれないように)。ふだんは 1.0
			 */
			float GetTimeScale() const override { return m_isWithVillain ? util::WorldTime::GetScale() : 1.0f; }


		public:
			/**
			 * @brief 右手を差し出す(終わったら待機に戻る)
			 */
			void PlayOffer() { m_isOffering = true; }
			/**
			 * @brief 向く方向を設定(待機・差し出している間、この方向へ少しずつ向く)
			 * @param direction 向く方向(主人公の方など)
			 * @details ClearFaceDirection を呼ぶまで向き続ける
			 */
			void SetFaceDirection(const Vector3& direction) { m_faceDirection = direction; }
			/**
			 * @brief 向く方向を消す(今の向きのまま止まる)
			 */
			void ClearFaceDirection() { m_faceDirection = Vector3::Zero; }
			/**
			 * @brief 向く方向を取得
			 * @return 向く方向(長さ 0 なら今の向きのまま)
			 */
			const Vector3& GetFaceDirection() const { return m_faceDirection; }
			/**
			 * @brief 右手を差し出し終わったことにする
			 * @details 差し出すステートが、アニメーションが終わった時に呼ぶ
			 */
			void FinishOffer() { m_isOffering = false; }
			/**
			 * @brief 右手を差し出している途中か
			 * @return 差し出している途中なら true
			 */
			bool IsOffering() const { return m_isOffering; }
			/**
			 * @brief 右手を差し出し終わったかを取得
			 * @return 差し出していなければ true
			 */
			bool IsOfferFinished() const { return !m_isOffering; }

			/**
			 * @brief 走る方向を設定
			 * @param direction 走る方向(長さ 0 なら止まる)
			 */
			void SetMoveDirection(const Vector3& direction) { m_moveDirection = direction; }
			/**
			 * @brief 走る方向を取得
			 * @return 走る方向(長さ 0 なら止まっている)
			 */
			const Vector3& GetMoveDirection() const { return m_moveDirection; }

			/**
			 * @brief 証拠写真をもらった悪党を、捕まえに行っているかを設定
			 * @param isArresting 捕まえに行っているなら true(arrestRunSpeed で走る)
			 */
			void SetArresting(const bool isArresting) { m_isArresting = isArresting; }
			/**
			 * @brief 証拠写真をもらった悪党を、捕まえに行っているか
			 * @return 捕まえに行っているなら true
			 */
			bool IsArresting() const { return m_isArresting; }

			/**
			 * @brief 悪党を捕まえるアニメーションを始める(1 回だけ。終わるまで、ほかの動きはしない)
			 * @param animation ArrestBigMan か ArrestRatMan
			 */
			void PlayCuff(const GuardAnimation animation)
			{
				m_cuffAnimation = animation;
				m_isCuffing = true;
			}
			/**
			 * @brief 捕まえるアニメーションが終わったことにする(捕まえるステートが呼ぶ)
			 */
			void FinishCuff() { m_isCuffing = false; }
			/**
			 * @brief 捕まえるアニメーションの途中か
			 * @return 途中なら true
			 */
			bool IsCuffing() const { return m_isCuffing; }
			/**
			 * @brief 再生する、捕まえるアニメーションを取得
			 * @return ArrestBigMan か ArrestRatMan
			 */
			GuardAnimation GetCuffAnimation() const { return m_cuffAnimation; }

			/**
			 * @brief 捕まえた悪党と一緒にいるか(捕まえてから、非常口で消えるまで)を設定
			 * @param isWithVillain 一緒にいるなら true(followSpeed の速さで動く)
			 */
			void SetWithVillain(const bool isWithVillain) { m_isWithVillain = isWithVillain; }
			/**
			 * @brief 捕まえた悪党と一緒にいるか
			 * @return 一緒にいるなら true
			 */
			bool IsWithVillain() const { return m_isWithVillain; }
			/**
			 * @brief 悪党と一緒にいる間の、動く速さを設定
			 * @param speed 動く速さ(悪党との距離に合わせて、GuardController が毎フレーム決める)
			 */
			void SetFollowSpeed(const float speed) { m_followSpeed = speed; }
			/**
			 * @brief 悪党と一緒にいる間の、動く速さを取得
			 * @return 動く速さ
			 */
			float GetFollowSpeed() const { return m_followSpeed; }

			/**
			 * @brief 警備員の調整パラメーターを取得
			 * @return 調整パラメーター(JSON の値)
			 */
			const GuardParameter& GetParameter() { return m_parameter.Get(); }


		private:
			/** 警備員の調整パラメーター */
			util::Parameter<GuardParameter> m_parameter;
			/** 走る方向(長さ 0 なら止まる) */
			Vector3 m_moveDirection;
			/** 向く方向(長さ 0 なら今の向きのまま) */
			Vector3 m_faceDirection;
			/** 右手を差し出している途中か */
			bool m_isOffering;
			/** 証拠写真をもらった悪党を、捕まえに行っているか */
			bool m_isArresting;
			/** 捕まえるアニメーションの途中か */
			bool m_isCuffing;
			/** 再生する、捕まえるアニメーション */
			GuardAnimation m_cuffAnimation;
			/** 捕まえた悪党と一緒にいるか */
			bool m_isWithVillain;
			/** 悪党と一緒にいる間の、動く速さ */
			float m_followSpeed;
		};
	}
}
