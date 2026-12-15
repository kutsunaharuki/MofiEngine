/**
 * @file GuardStateMachine.h
 * @brief 警備員のステートマシン
 */
#pragma once
#include "Source/Actor/Character/CharacterStateMachine.h"
#include "Guard.h"


namespace app
{
	namespace actor
	{
		/**
		 * @brief 警備員のステートマシン
		 * @details 何をするかは外(GuardController など)が決めて、Guard に入力として渡す。
		 *          ステートマシンはその入力を見て、ステートを選んで動かす
		 */
		class GuardStateMachine final : public CharacterStateMachine
		{
		public:
			explicit GuardStateMachine(Guard* guardOwner);
			~GuardStateMachine() override;


			/**
			 * @brief アニメーションを再生する(混ぜる時間は JSON の animationBlendTime)
			 * @param animation 警備員のアニメーション
			 */
			void PlayAnimation(const Guard::GuardAnimation animation)
			{
				CharacterStateMachine::PlayAnimation(static_cast<int>(animation), GetParameter().animationBlendTime);
			}


		public:
			/**
			 * @brief 入力された方向へ走る
			 */
			void Move();
			/**
			 * @brief 横の移動を止める
			 */
			void StopMove();
			/**
			 * @brief 指定した方向に、少しずつ向きを変える
			 * @param direction 向く方向
			 */
			void RotateToward(const Vector3& direction);
			/**
			 * @brief 右手を差し出し終わったことにする(次のフレームで待機に戻る)
			 */
			void FinishOffer() { m_guardOwner->FinishOffer(); }
			/**
			 * @brief 悪党を捕まえるアニメーションを再生する(悪党の種類で違う)
			 */
			void PlayCuffAnimation() { PlayAnimation(m_guardOwner->GetCuffAnimation()); }
			/**
			 * @brief 悪党を捕まえ終わったことにする(次のフレームで待機・走るに戻る)
			 */
			void FinishCuff() { m_guardOwner->FinishCuff(); }
			/**
			 * @brief 走るアニメーションの速さを、動く速さに合わせる(悪党を連れている間だけ。ふだんは 1 倍)
			 */
			void UpdateRunAnimationSpeed();
			/**
			 * @brief 向く方向が設定されていれば、その方向へ少しずつ向く(主人公と話している間など)
			 */
			void FaceToward();
			/**
			 * @brief 警備員の調整パラメーターを取得
			 * @return 調整パラメーター(JSON の値)
			 */
			const GuardParameter& GetParameter() { return m_guardOwner->GetParameter(); }


		protected:
			/**
			 * @brief ステートの変更先を取得
			 * @return 変更先のステート
			 */
			core::IState* GetChangeState() override;


		private:
			/**
			 * @brief 走る方向が入力されているか
			 * @return 入力されていれば true
			 */
			bool IsMoveInput() const;


		private:
			/** 警備員のオーナー */
			Guard* m_guardOwner;
		};
	}
}
