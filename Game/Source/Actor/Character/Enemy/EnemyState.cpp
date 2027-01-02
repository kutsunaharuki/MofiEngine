/**
 * @file EnemyState.cpp
 * @brief 敵のステート
 */
#include "stdafx.h"
#include "EnemyState.h"
#include "Object/EnemyParameter.h"


namespace app
{
	namespace actor
	{
		void app::actor::EnemyIdleState::Enter()
		{
			// 待機アニメーションを再生
			m_stateMachine.PlayAnimation(EnemyBase::EnemyAnimation::Idle);
		}
		
		
		void EnemyIdleState::Update()
		{
			m_stateMachine.StopMove();
		}
		
		
		void EnemyIdleState::Exit()
		{}




		/*************************************************/


		void EnemyWalkState::Enter()
		{
			// 歩行アニメーションを再生
			m_stateMachine.PlayAnimation(EnemyBase::EnemyAnimation::Walk);
		}
		
		
		void EnemyWalkState::Update()
		{
			// 敵のパラメーターを取得(大男とねずみ男で違う値)
			const EnemyParameter& parameter = m_stateMachine.GetParameter();
			// 警戒中は警戒の速さ、普段と、調べに行く時(音がした所・見失った所)は歩く速さ
			const bool isAlertSpeed = m_stateMachine.IsAlert() && !m_stateMachine.IsInvestigating();
			// 盗んだ後に警備員から逃げている時は、逃げる速さ(警戒している時は警戒の方を使う)
			const bool isFleeSpeed = !m_stateMachine.IsAlert() && m_stateMachine.IsFleeing();
			// 盗み終わって客のふりで出口へ歩いている時は、客と同じ速さ(警戒している時は警戒の方を使う)
			const bool isLeaveSpeed = !m_stateMachine.IsAlert() && m_stateMachine.IsLeaving();
			float speed = parameter.moveSpeed;
			if (isAlertSpeed) speed = parameter.alertSpeed;
			if (isFleeSpeed) speed = parameter.fleeSpeed;
			if (isLeaveSpeed) speed = parameter.leaveSpeed;
			m_stateMachine.Move(speed);
			// 逃げている間は、足の動きも速くする(速さだけ上げると、足がすべって見える)
			m_stateMachine.SetAnimationSpeed(isFleeSpeed ? parameter.fleeAnimationSpeed : 1.0f);
		}
		
		
		void EnemyWalkState::Exit()
		{
			// 逃げる時に速くした足の動きを戻す
			m_stateMachine.SetAnimationSpeed(1.0f);
		}




		/************************************************/


		void EnemyAlertState::Enter()
		{
			// 警戒アニメーションを再生
			m_stateMachine.PlayAnimation(EnemyBase::EnemyAnimation::Alert);
		}
		
		
		void EnemyAlertState::Update()
		{
			// 警戒中は足を止める
			m_stateMachine.StopMove();
		}
		
		
		void EnemyAlertState::Exit()
		{}




		/************************************************/


		void EnemyStealState::Enter()
		{
			// 盗む間は待機アニメーション(腕は EnemyBase がIKで絵の方へ伸ばす)
			m_stateMachine.PlayAnimation(EnemyBase::EnemyAnimation::Idle);
		}


		void EnemyStealState::Update()
		{
			// 盗んでいる間はその場で止まる
			m_stateMachine.StopMove();
		}


		void EnemyStealState::Exit()
		{}




		/************************************************/


		void EnemyFoundState::Enter()
		{
			m_timer = 0.0f;
			m_isRunning = false;
			m_stateMachine.StopMove();
			// 止まって、主人公を指さす
			m_stateMachine.SetAnimationSpeed(1.0f);
			m_stateMachine.PlayAnimation(EnemyBase::EnemyAnimation::Point, 0.1f);
		}


		void EnemyFoundState::Update()
		{
			const EnemyParameter& parameter = m_stateMachine.GetParameter();
			m_timer += util::WorldTime::GetDeltaTime();

			// 主人公への向き(高さは見ない)
			Vector3 toTarget = m_stateMachine.GetFoundTarget() - m_stateMachine.GetTransform().GetWorldPosition();
			toTarget.y = 0.0f;
			const float distance = toTarget.Length();

			// ① 指さしている間は、その場で主人公の方を向くだけ
			if (m_timer < parameter.foundReactTime)
			{
				m_stateMachine.StopMove();
				if (distance > 0.0f) m_stateMachine.RotateToward(toTarget);
				return;
			}

			// ③ 近づいたら、つかまえた。止まって主人公の方を向いたままにする
			// ※ 見失った時は、EnemyBase が見つけたステートをやめさせる(つかまえない)
			if (m_stateMachine.IsCaught() || distance <= parameter.foundCatchDistance)
			{
				m_stateMachine.StopMove();
				if (distance > 0.0f) m_stateMachine.RotateToward(toTarget);
				if (!m_stateMachine.IsCaught())
				{
					m_stateMachine.SetCaught(true);
					m_stateMachine.SetAnimationSpeed(1.0f);
					// 追いついたら、もう一度主人公を指さして、そのまま止まる
					m_stateMachine.PlayAnimation(EnemyBase::EnemyAnimation::Point, 0.15f);
				}
				return;
			}

			// ② 主人公の方へ走る(走るアニメーションが無いので、歩くアニメーションを速く回す)
			if (!m_isRunning)
			{
				m_isRunning = true;
				m_stateMachine.PlayAnimation(EnemyBase::EnemyAnimation::Walk, 0.15f);
				m_stateMachine.SetAnimationSpeed(parameter.foundRunAnimationSpeed);
			}
			// 道順があれば、道順に沿って走る(ベンチなどをよける。方向は EnemyBase が UpdatePathFollow で入れている)
			// 道順が無い・着いてしまった時は、まっすぐ主人公の方へ走る
			if (!m_stateMachine.IsFollowingPath() || m_stateMachine.IsArrived())
			{
				m_stateMachine.SetMoveDirection(toTarget);
			}
			m_stateMachine.SetMoveAmount(1.0f);
			m_stateMachine.Move(parameter.foundRunSpeed);
		}


		void EnemyFoundState::Exit()
		{
			// アニメーションの速さを元にもどす
			m_stateMachine.SetAnimationSpeed(1.0f);
		}




		/************************************************/


		void EnemyArrestedState::Enter()
		{
			m_isCuffing = false;
			m_stateMachine.SetAnimationSpeed(1.0f);
			m_stateMachine.PlayAnimation(EnemyBase::EnemyAnimation::Idle);
		}


		void EnemyArrestedState::Update()
		{
			// その場で止まって、警備員に背中を向ける
			m_stateMachine.StopMove();
			if (m_stateMachine.GetArrestDirection().LengthSq() > 0.0f)
			{
				m_stateMachine.RotateToward(m_stateMachine.GetArrestDirection());
			}

			// 警備員が捕まえるアニメーションを始めたら、同時に始める(1 回だけ。終わったら、ひざをついた形で止まる)
			if (!m_isCuffing && m_stateMachine.GetArrestAction() == EnemyStateMachine::ArrestAction::Cuff)
			{
				m_isCuffing = true;
				m_stateMachine.PlayAnimation(EnemyBase::EnemyAnimation::Arrested);
			}
		}


		void EnemyArrestedState::Exit()
		{}




		/************************************************/


		void EnemyEscortState::Enter()
		{
			m_isWalking = false;
			m_stateMachine.SetAnimationSpeed(1.0f);
			// ひざをついた形から、ゆっくり立ち上がる
			m_stateMachine.PlayAnimation(EnemyBase::EnemyAnimation::ArrestedIdle, 0.5f);
		}


		void EnemyEscortState::Update()
		{
			// 歩いているかどうかが変わった時だけ、アニメーションを切り替える
			const bool isWalking = m_stateMachine.IsMoving();
			if (isWalking != m_isWalking)
			{
				m_isWalking = isWalking;
				m_stateMachine.PlayAnimation(isWalking ? EnemyBase::EnemyAnimation::ArrestedWalk : EnemyBase::EnemyAnimation::ArrestedIdle);
			}

			if (isWalking) m_stateMachine.Move(m_stateMachine.GetParameter().moveSpeed);
			else m_stateMachine.StopMove();
		}


		void EnemyEscortState::Exit()
		{}
	}
}
