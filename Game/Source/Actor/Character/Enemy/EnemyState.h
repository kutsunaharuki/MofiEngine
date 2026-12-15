/**
 * @file EnemyState.h
 * @brief 敵のステート
 */
#pragma once
#include "Source/Core/StateMachineBase.h"
#include "Source/Actor/Character/Enemy/EnemyStateMachine.h"
#include "Object/EnemyParameter.h"


namespace app
{
	namespace actor
	{
		/** 前方宣言 */
		class EnemyStateMachine;

		/**
		 * @brief 敵のステート
		 */
		class EnemyState : public core::IState
		{
		public:
			explicit EnemyState(EnemyStateMachine& stateMachine) : m_stateMachine(stateMachine) {}
			~EnemyState() override = default;


		protected:
			EnemyStateMachine& m_stateMachine;
		};




		/********************************************/


		/**
		 * @brief 敵の待機ステート
		 */
		class EnemyIdleState : public EnemyState
		{
			appState(EnemyIdleState);

		public:
			explicit EnemyIdleState(EnemyStateMachine& stateMachine) : EnemyState(stateMachine) {}
			~EnemyIdleState() override = default;
		
			void Enter() override;
			void Update() override;
			void Exit() override;
		};




		/********************************************/


		/**
		 * @brief 敵の歩行ステート
		 */
		class EnemyWalkState : public EnemyState
		{
			appState(EnemyWalkState);

		public:
			explicit EnemyWalkState(EnemyStateMachine& stateMachine) : EnemyState(stateMachine) {}
			~EnemyWalkState() override = default;

			void Enter() override;
			void Update() override;
			void Exit() override;
		};




		/*******************************************/


		/**
		 * @brief 敵の警戒ステート
		 */
		class EnemyAlertState : public EnemyState
		{
			appState(EnemyAlertState);

		public:
			explicit EnemyAlertState(EnemyStateMachine& stateMachine) : EnemyState(stateMachine) {}
			~EnemyAlertState() override = default;

			void Enter() override;
			void Update() override;
			void Exit() override;
		};




		/*******************************************/


		/**
		 * @brief 敵の盗むステート
		 * @details 美術品の前で止まって、盗むアニメーションを再生する
		 */
		class EnemyStealState : public EnemyState
		{
			appState(EnemyStealState);

		public:
			explicit EnemyStealState(EnemyStateMachine& stateMachine) : EnemyState(stateMachine) {}
			~EnemyStealState() override = default;

			void Enter() override;
			void Update() override;
			void Exit() override;
		};




		/*******************************************/


		/**
		 * @brief 敵の見つけたステート
		 * @details 主人公を見つけたら、少しの間止まって主人公の方を向き(頭の上に「！」が出る)、
		 *          その後、主人公の方へ走っていく。近づいたら止まる(つかまえた)。見失ったら、EnemyBase がこのステートをやめさせる
		 */
		class EnemyFoundState : public EnemyState
		{
			appState(EnemyFoundState);

		public:
			explicit EnemyFoundState(EnemyStateMachine& stateMachine) : EnemyState(stateMachine), m_timer(0.0f), m_isRunning(false) {}
			~EnemyFoundState() override = default;

			void Enter() override;
			void Update() override;
			void Exit() override;


		private:
			/** 見つけてからの時間(秒) */
			float m_timer;
			/** 走り出したか */
			bool m_isRunning;
		};




		/*******************************************/


		/**
		 * @brief 敵の捕まったステート
		 * @details 止まって警備員に背中を向け、警備員が捕まえるアニメーションを始めたら、同時に捕まるアニメーションを再生する
		 *          (手を上げる → ひざをつく → 手錠をかけられる)。終わったら、EnemyBase::StartEscort で歩き出す
		 */
		class EnemyArrestedState : public EnemyState
		{
			appState(EnemyArrestedState);

		public:
			explicit EnemyArrestedState(EnemyStateMachine& stateMachine) : EnemyState(stateMachine), m_isCuffing(false) {}
			~EnemyArrestedState() override = default;

			void Enter() override;
			void Update() override;
			void Exit() override;


		private:
			/** 捕まるアニメーションを始めたか */
			bool m_isCuffing;
		};




		/*******************************************/


		/**
		 * @brief 敵の連れていかれるステート
		 * @details 捕まった形(手は背中、頭は下向き)のまま立ち上がって、非常口まで歩く。道順は EnemyBase::UpdateCaptured が決める
		 */
		class EnemyEscortState : public EnemyState
		{
			appState(EnemyEscortState);

		public:
			explicit EnemyEscortState(EnemyStateMachine& stateMachine) : EnemyState(stateMachine), m_isWalking(false) {}
			~EnemyEscortState() override = default;

			void Enter() override;
			void Update() override;
			void Exit() override;


		private:
			/** 歩くアニメーションを再生しているか */
			bool m_isWalking;
		};

	}
}