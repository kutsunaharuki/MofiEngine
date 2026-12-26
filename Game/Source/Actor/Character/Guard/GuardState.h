/**
 * @file GuardState.h
 * @brief 警備員のステート
 */
#pragma once
#include "Source/Core/StateMachineBase.h"


namespace app
{
	namespace actor
	{
		/** 前方宣言 */
		class GuardStateMachine;


		/**
		 * @brief 警備員のステート
		 */
		class GuardState : public core::IState
		{
		public:
			explicit GuardState(GuardStateMachine& stateMachine) : m_stateMachine(stateMachine) {}
			~GuardState() override = default;


		protected:
			/** 警備員のステートマシン */
			GuardStateMachine& m_stateMachine;
		};




		/******************************************************/


		/**
		 * @brief 警備員の待機ステート
		 */
		class GuardIdleState final : public GuardState
		{
			appState(GuardIdleState);

		public:
			explicit GuardIdleState(GuardStateMachine& stateMachine) : GuardState(stateMachine) {}
			~GuardIdleState() override = default;

			void Enter() override;
			void Update() override;
			void Exit() override;
		};




		/******************************************************/


		/**
		 * @brief 警備員の右手を差し出すステート(ミッションを渡す)
		 * @details アニメーションを 1 回だけ再生して、終わったら待機に戻る
		 */
		class GuardOfferState final : public GuardState
		{
			appState(GuardOfferState);

		public:
			explicit GuardOfferState(GuardStateMachine& stateMachine) : GuardState(stateMachine) {}
			~GuardOfferState() override = default;

			void Enter() override;
			void Update() override;
			void Exit() override;
		};




		/******************************************************/


		/**
		 * @brief 警備員の走るステート(泥棒を追いかける・駆けつける)
		 */
		class GuardRunState final : public GuardState
		{
			appState(GuardRunState);

		public:
			explicit GuardRunState(GuardStateMachine& stateMachine) : GuardState(stateMachine) {}
			~GuardRunState() override = default;

			void Enter() override;
			void Update() override;
			void Exit() override;
		};




		/******************************************************/


		/**
		 * @brief 警備員の歩くステート(持ち場で像のまわりを回る)
		 */
		class GuardWalkState final : public GuardState
		{
			appState(GuardWalkState);

		public:
			explicit GuardWalkState(GuardStateMachine& stateMachine) : GuardState(stateMachine) {}
			~GuardWalkState() override = default;

			void Enter() override;
			void Update() override;
			void Exit() override;
		};




		/******************************************************/


		/**
		 * @brief 警備員の悪党を捕まえるステート(後ろからつかんで、手錠をかける)
		 * @details アニメーションを 1 回だけ再生して、終わったら終わったことを知らせる。
		 *          悪党の方は EnemyArrestedState が、同時に捕まるアニメーションを再生する
		 */
		class GuardArrestState final : public GuardState
		{
			appState(GuardArrestState);

		public:
			explicit GuardArrestState(GuardStateMachine& stateMachine) : GuardState(stateMachine) {}
			~GuardArrestState() override = default;

			void Enter() override;
			void Update() override;
			void Exit() override;
		};
	}
}
