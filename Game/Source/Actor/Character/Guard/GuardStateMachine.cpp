/**
 * @file GuardStateMachine.cpp
 * @brief 警備員のステートマシン
 */
#include "stdafx.h"
#include "GuardStateMachine.h"
#include "GuardState.h"


namespace app
{
	namespace actor
	{
		namespace
		{
			/** 走る方向の長さがこれより小さければ、入力されていないとみなす */
			constexpr float MOVE_INPUT_THRESHOLD = 0.01f;
			/** 回転の下限値 */
			constexpr float ROTATION_VALUE_LOW = 0.0f;
			/** 回転の上限値 */
			constexpr float ROTATION_VALUE_HIGH = 1.0f;
			/** 走るアニメーションを 1 倍で流した時に、足がすべらない速さ(足が地面についている間に動く長さから計算した) */
			constexpr float RUN_ANIMATION_MOVE_SPEED = 145.0f;
			/** 悪党を連れている間の、走るアニメーションの速さの下限・上限(倍) */
			constexpr float FOLLOW_ANIMATION_SPEED_MIN = 0.4f;
			constexpr float FOLLOW_ANIMATION_SPEED_MAX = 1.5f;
		}


		GuardStateMachine::GuardStateMachine(Guard* guardOwner)
			: CharacterStateMachine(guardOwner)
			, m_guardOwner(guardOwner)
		{
			// 警備員のステートを追加
			AddState<GuardIdleState>(*this);
			AddState<GuardOfferState>(*this);
			AddState<GuardRunState>(*this);
			AddState<GuardWalkState>(*this);
			AddState<GuardArrestState>(*this);
		}


		GuardStateMachine::~GuardStateMachine()
		{}


		void GuardStateMachine::Move()
		{
			Vector3 direction = m_guardOwner->GetMoveDirection();
			direction.y = 0.0f;

			// 方向が入力されていなければ止まる
			if (direction.LengthSq() < MOVE_INPUT_THRESHOLD * MOVE_INPUT_THRESHOLD)
			{
				StopMove();
				return;
			}

			direction.Normalize();

			// 縦(y)はそのまま残して、横だけ変える
			// 証拠写真をもらった悪党を捕まえに行く時は、速く走る
			float speed = m_guardOwner->IsArresting() ? GetParameter().arrestRunSpeed : GetParameter().runSpeed;
			// 捕まえた悪党と一緒にいる間は、悪党との距離に合わせた速さ
			if (m_guardOwner->IsWithVillain()) speed = m_guardOwner->GetFollowSpeed();
			// 持ち場で歩いている時は、歩く速さ
			if (m_guardOwner->IsWalking()) speed = GetParameter().walkSpeed;
			Vector3 moveSpeed = m_guardOwner->GetMoveSpeed();
			moveSpeed.x = direction.x * speed;
			moveSpeed.z = direction.z * speed;
			m_guardOwner->SetMoveSpeed(moveSpeed);

			// 走る方向を向く
			RotateToward(direction);
		}


		void GuardStateMachine::UpdateRunAnimationSpeed()
		{
			if (!m_guardOwner->IsWithVillain())
			{
				SetAnimationSpeed(1.0f);
				return;
			}
			const float speed = m_guardOwner->GetFollowSpeed() / RUN_ANIMATION_MOVE_SPEED;
			SetAnimationSpeed(TClamp<float>::Clamp(speed, FOLLOW_ANIMATION_SPEED_MIN, FOLLOW_ANIMATION_SPEED_MAX));
		}


		void GuardStateMachine::StopMove()
		{
			Vector3 moveSpeed = m_guardOwner->GetMoveSpeed();
			moveSpeed.x = 0.0f;
			moveSpeed.z = 0.0f;
			m_guardOwner->SetMoveSpeed(moveSpeed);
		}


		void GuardStateMachine::RotateToward(const Vector3& direction)
		{
			// Y軸周りの回転を設定
			Quaternion target;
			target.SetRotationYFromDirectionXZ(direction);

			// フレームレートが変わっても同じ速さで向く(警備員はスローモーションにしない)
			const float deltaTime = g_gameTime->GetFrameDeltaTime();
			const float t = TClamp<float>::Clamp(GetParameter().rotateSpeed * deltaTime, ROTATION_VALUE_LOW, ROTATION_VALUE_HIGH);

			// 今の向き(JSON で置いた向き、または前のフレームで回した向き)から回す
			Quaternion rotation = GetTransform().GetWorldRotation();
			rotation.Slerp(t, rotation, target);
			SetRotation(rotation);
		}


		void GuardStateMachine::FaceToward()
		{
			Vector3 direction = m_guardOwner->GetFaceDirection();
			direction.y = 0.0f;
			if (direction.LengthSq() <= 0.0f) return;

			direction.Normalize();
			RotateToward(direction);
		}


		bool GuardStateMachine::IsMoveInput() const
		{
			Vector3 direction = m_guardOwner->GetMoveDirection();
			direction.y = 0.0f;
			return direction.LengthSq() >= MOVE_INPUT_THRESHOLD * MOVE_INPUT_THRESHOLD;
		}


		core::IState* GuardStateMachine::GetChangeState()
		{
			// 悪党を捕まえている間は、終わるまでほかのことはしない
			if (m_guardOwner->IsCuffing()) return FindState(GuardArrestState::ID());
			// 差し出している間は、ほかの入力があっても差し出すのを先にする
			if (m_guardOwner->IsOffering()) return FindState(GuardOfferState::ID());
			// 走る方向が入力されていれば走る(持ち場で歩いている時は歩く)
			if (IsMoveInput()) return FindState(m_guardOwner->IsWalking() ? GuardWalkState::ID() : GuardRunState::ID());
			return FindState(GuardIdleState::ID());
		}
	}
}
