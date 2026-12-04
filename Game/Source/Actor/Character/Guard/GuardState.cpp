/**
 * @file GuardState.cpp
 * @brief 警備員のステート
 */
#include "stdafx.h"
#include "GuardState.h"
#include "GuardStateMachine.h"


namespace app
{
	namespace actor
	{
		void GuardIdleState::Enter()
		{
			m_stateMachine.PlayAnimation(Guard::GuardAnimation::Idle);
		}


		void GuardIdleState::Update()
		{
			// 立ち止まる。向く方向があれば、その方へ向く(主人公と話している間など)
			m_stateMachine.StopMove();
			m_stateMachine.FaceToward();
		}


		void GuardIdleState::Exit()
		{}




		/***************************************************/


		void GuardOfferState::Enter()
		{
			m_stateMachine.PlayAnimation(Guard::GuardAnimation::OfferRightHand);
		}


		void GuardOfferState::Update()
		{
			// 差し出している間は動かない
			m_stateMachine.StopMove();

			// 渡す相手(主人公)の方へ、少しずつ向く
			m_stateMachine.FaceToward();

			// 1 回だけのアニメーションは、終わると再生中でなくなる → 待機に戻す
			if (!m_stateMachine.IsPlayingAnimation())
			{
				m_stateMachine.FinishOffer();
			}
		}


		void GuardOfferState::Exit()
		{}




		/***************************************************/


		void GuardRunState::Enter()
		{
			m_stateMachine.PlayAnimation(Guard::GuardAnimation::Run);
		}


		void GuardRunState::Update()
		{
			// 入力された方向へ、走る速さで進む
			m_stateMachine.Move();
		}


		void GuardRunState::Exit()
		{
			// 走り終わったら止める(次のステートで滑らないように)
			m_stateMachine.StopMove();
		}
	}
}
