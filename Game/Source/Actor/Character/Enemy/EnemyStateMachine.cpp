/**
 * @file EnemyStateMachine.cpp
 * @brief 敵のステートマシン
 */
#include "stdafx.h"
#include "EnemyStateMachine.h"
#include "EnemyState.h"
#include "Source/AI/Navigation/NavGrid.h"
#include "Source/AI/Navigation/Pathfinder.h"
#include "Source/AI/Navigation/PathFollower.h"


namespace app
{
	namespace actor
	{
		namespace
		{
			/** 移動量の閾値 */
			constexpr float MOVE_AMOUNT_THRESHOLD = 0.1f;
			/** 向きを変える速さ */
			constexpr float ROTATE_SPEED = 10.0f;
			/** 回転の下限値 */
			constexpr float ROTATION_VALUE_LOW = 0.0f;
			/** 回転の上限値 */
			constexpr float ROTATION_VALUE_HIGH = 1.0f;
		}


		EnemyStateMachine::EnemyStateMachine(EnemyBase* enemyOwner)
			: CharacterStateMachine(enemyOwner)
			, m_enemyOwner(enemyOwner)
			, m_moveAmount(0.0f)
			, m_moveDirection(Vector3::Zero)
			, m_isAlert(false)
			, m_isInvestigating(false)
			, m_isFleeing(false)
			, m_isLeaving(false)
			, m_isStealing(false)
			, m_stealCount(0)
			, m_isFound(false)
			, m_isCaught(false)
			, m_foundTarget(Vector3::Zero)
			, m_arrestAction(ArrestAction::None)
			, m_arrestDirection(Vector3::Zero)
			, m_rotation(Quaternion::Identity)
			, m_pathfinder(nullptr)
			, m_navGrid(nullptr)
			, m_pathFollower(std::make_unique<ai::PathFollower>())
			, m_goal(Vector3::Zero)
		{
			// 敵のステートを追加
			AddState<EnemyIdleState>(*this);
			AddState<EnemyWalkState>(*this);
			AddState<EnemyAlertState>(*this);
			AddState<EnemyStealState>(*this);
			AddState<EnemyFoundState>(*this);
			AddState<EnemyArrestedState>(*this);
			AddState<EnemyEscortState>(*this);
		}
		
		
		EnemyStateMachine::~EnemyStateMachine()
		{}


		void EnemyStateMachine::Move(const float speed)
		{
			Vector3 direction = m_moveDirection;
			direction.y = 0.0f;

			// 移動量が小さいまたは向きがない時は止まる
			if (m_moveAmount < MOVE_AMOUNT_THRESHOLD || direction.LengthSq() <= 0.0f)
			{
				// 移動を止める
				StopMove();
				return;
			}

			direction.Normalize();

			Vector3 moveSpeed = m_enemyOwner->GetMoveSpeed();
			moveSpeed.x = direction.x * speed * m_moveAmount;
			moveSpeed.z = direction.z * speed * m_moveAmount;
			m_enemyOwner->SetMoveSpeed(moveSpeed);

			// 向きを変える
			RotateToward(m_moveDirection);
		}


		void EnemyStateMachine::StopMove()
		{
			// 移動速度を取得
			Vector3 moveSpeed = m_enemyOwner->GetMoveSpeed();
			moveSpeed.x = 0.0f;
			moveSpeed.z = 0.0f;
			m_enemyOwner->SetMoveSpeed(moveSpeed);
		}


		void EnemyStateMachine::RotateToward(const Vector3& direction)
		{
			// Y軸周りの回転を設定
			Quaternion target;
			target.SetRotationYFromDirectionXZ(direction);
			
			// 1フレームの経過時間を取得
			const float deltaTime = util::WorldTime::GetDeltaTime();

			// フレームレートが変わっても同じ速さで向く
			const float t = TClamp<float>::Clamp(ROTATE_SPEED * deltaTime, ROTATION_VALUE_LOW, ROTATION_VALUE_HIGH);
			m_rotation.Slerp(t, m_rotation, target);
			SetRotation(m_rotation);
		}

		void EnemyStateMachine::SetNavigation(const ai::Pathfinder* pathfinder, const ai::NavGrid* navGrid)
		{
			m_pathfinder = pathfinder;
			// 寄り道する場所を探すのに使う
			m_navGrid = navGrid;
			// 地図はうろつきの壁チェックに使う
			m_pathFollower->SetNavGrid(navGrid);
		}

		bool EnemyStateMachine::MoveTo(const Vector3 & goal)
		{
			// Pathfinder を借りていなければ探せない
			if (m_pathfinder == nullptr) return false;

			m_goal = goal;
			
			std::vector<Vector3> path;
			if (!m_pathfinder->FindPath(GetTransform().GetWorldPosition(), goal, path))
			{
				// 道が見つからなければ止まる
				StopPathFollow();
				return false;
			}

			// 道順を設定
			m_pathFollower->SetPath(path);
			return true;
		}


		void EnemyStateMachine::StopPathFollow()
		{
			// 止まらせる
			m_pathFollower->Clear();
			m_moveDirection = Vector3::Zero;
			m_moveAmount = 0.0f;
		}


		void EnemyStateMachine::UpdatePathFollow()
		{
			// 道順が無ければ、外から設定された移動方向・移動量をそのまま使用する
			if (!m_pathFollower->HasPath()) return;

			const Vector3& position = GetTransform().GetWorldPosition();
			const float deltaTime = util::WorldTime::GetDeltaTime();

			m_pathFollower->Update(position, deltaTime);

			// 詰まったら、今の位置から道順を求め直す
			if (m_pathFollower->IsStuck())
			{
				// 続けて詰まり過ぎたら諦めて止まる
				if (m_pathFollower->IsGiveUp() || !RetryMoveTo())
				{
					// 止まる　目的地モードが retryInterval 後に探し直す
					StopPathFollow();
					return;
				}
				// 更新
				m_pathFollower->Update(position, deltaTime);
			}

			// 既存の入り口に流すだけ
			m_moveDirection = m_pathFollower->GetDirection();
			m_moveAmount = m_pathFollower->GetMoveAmount();
		}

		
		void EnemyStateMachine::SetWanderSetting(const ai::WanderSetting & setting)
		{
			m_pathFollower->SetWanderSetting(setting);
		}

		
		bool EnemyStateMachine::IsFollowingPath() const
		{
			return m_pathFollower->HasPath();
		}

		
		bool EnemyStateMachine::IsArrived() const
		{
			return m_pathFollower->IsArrived();
		}


		bool EnemyStateMachine::IsMoving() const
		{
			return m_moveAmount > MOVE_AMOUNT_THRESHOLD;
		}


		core::IState* EnemyStateMachine::GetChangeState()
		{
			// 上になるほど優先度が高い
			// 警備員に捕まったら、ほかのことは何もしない(連れていかれる間だけ歩く)
			if (m_arrestAction == ArrestAction::Wait || m_arrestAction == ArrestAction::Cuff) return FindState(EnemyArrestedState::ID());
			if (m_arrestAction == ArrestAction::Escort) return FindState(EnemyEscortState::ID());
			// 主人公を見つけたら、ほかのことはやめて、見失うまで見つけたステートのまま
			if (m_isFound) return FindState(EnemyFoundState::ID());

			if (m_isAlert)
			{
				// 警戒中でも隠れ場所へ向かっている間は歩く
				if (m_moveAmount > MOVE_AMOUNT_THRESHOLD) return FindState(EnemyWalkState::ID());
				// 着いたら立ち止まって辺りを見回す
				return FindState(EnemyAlertState::ID());
			}

			// 警戒の次に優先する(盗んでいる間は歩かない)
			if (m_isStealing) return FindState(EnemyStealState::ID());
			if (m_moveAmount > MOVE_AMOUNT_THRESHOLD) return FindState(EnemyWalkState::ID());

			return FindState(EnemyIdleState::ID());
		}


		bool EnemyStateMachine::RetryMoveTo()
		{
			if (m_pathfinder == nullptr) return false;

			std::vector<Vector3> path;
			const std::vector<ai::AvoidArea> avoidList = { m_pathFollower->GetAvoidArea() };
			if (!m_pathfinder->FindPath(GetTransform().GetWorldPosition(), m_goal, path, avoidList)) return false;
			
			m_pathFollower->RetryPath(path);
			return true;
		}
	}
}