/**
 * @file EnemyStateMachine.h
 * @brief 敵のステートマシン
 */
#pragma once
#include "Source/Actor/Character/CharacterStateMachine.h"
#include "Source/Actor/Character/Enemy/EnemyBase.h"


namespace app
{
	namespace ai
	{
		/** 前方宣言 */
		class Pathfinder;
		class NavGrid;
		class PathFollower;
		
		// うろつきの設定
		struct WanderSetting;
	}


	namespace actor
	{
		/**
		 * @brief 敵のステートマシン
		 */
		class EnemyStateMachine : public CharacterStateMachine
		{
		public:
			/**
			 * @brief 警備員に捕まった後の動き
			 */
			enum class ArrestAction : uint8_t
			{
				None,	// 捕まっていない
				Wait,	// 捕まった。警備員に背中を向けて待つ
				Cuff,	// 捕まるアニメーション(手錠をかけられる)
				Escort,	// 警備員と一緒に、非常口へ歩く
			};


		public:
			explicit EnemyStateMachine(EnemyBase* enemyOwner);
			~EnemyStateMachine() override;


		public:
			/**
			 * @brief アニメーションを再生
			 * @param animation 再生するアニメーション
			 * @param interpolateTime 補間時間(/s(秒))
			 */
			void PlayAnimation(EnemyBase::EnemyAnimation animation, const float interpolateTime = 0.2f)
			{
				CharacterStateMachine::PlayAnimation(static_cast<int>(animation), interpolateTime);
			}

			/**
			 * @brief 移動方向を設定
			 * @param direction 移動方向
			 */
			inline void SetMoveDirection(const Vector3& direction) { m_moveDirection = direction; }
			/**
			 * @brief 警戒状態かどうかを設定
			 * @param isAlert 警戒状態かどうか
			 */
			inline void SetAlert(bool isAlert) { m_isAlert = isAlert; }
			/**
			 * @brief 警戒状態かどうか
			 * @return 警戒状態なら true
			 */
			inline bool IsAlert() const { return m_isAlert; }
			/**
			 * @brief 調べに行っているか(音がした所・見失った所)を設定
			 * @param isInvestigating 調べに行っているなら true(警戒中でも、歩く速さで向かう)
			 */
			inline void SetInvestigating(const bool isInvestigating) { m_isInvestigating = isInvestigating; }
			/**
			 * @brief 調べに行っているか
			 * @return 調べに行っているなら true
			 */
			inline bool IsInvestigating() const { return m_isInvestigating; }
			/**
			 * @brief 盗んだ後に、警備員から逃げているかを設定
			 * @param isFleeing 逃げているなら true(歩くステートが、逃げる速さで歩く)
			 */
			inline void SetFleeing(const bool isFleeing) { m_isFleeing = isFleeing; }
			/**
			 * @brief 盗んだ後に、警備員から逃げているか
			 * @return 逃げているなら true
			 */
			inline bool IsFleeing() const { return m_isFleeing; }
			/**
			 * @brief 盗み終わって、客のふりで出口へ歩いているかを設定
			 * @param isLeaving 歩いているなら true(歩くステートが leaveSpeed で歩く)
			 */
			inline void SetLeaving(const bool isLeaving) { m_isLeaving = isLeaving; }
			/**
			 * @brief 盗み終わって、客のふりで出口へ歩いているか
			 * @return 歩いているなら true
			 */
			inline bool IsLeaving() const { return m_isLeaving; }
			/**
			 * @brief 盗んでいるかを設定
			 * @param isStealing 盗んでいるなら true(盗むステートになる)
			 * @details 盗んでいない → 盗んでいる に変わった時だけ、盗んだ回数を増やす(ミッションで同じ盗みを二重に数えないため)
			 */
			inline void SetStealing(const bool isStealing)
			{
				if (isStealing && !m_isStealing) ++m_stealCount;
				// 盗むのをやめた時は、振り向く間に止めたアニメーションを動かし直す(警戒で途中でやめた時も)
				if (!isStealing && m_isStealing) SetAnimationSpeed(1.0f);
				m_isStealing = isStealing;
			}
			/**
			 * @brief 盗んでいるか
			 * @return 盗んでいるなら true
			 */
			inline bool IsStealing() const { return m_isStealing; }
			/**
			 * @brief 移動量を設定
			 * @param amount 移動量
			 */
			inline void SetMoveAmount(const float amount) { m_moveAmount = amount; }

			/**
			 * @brief 主人公を見つけた(見つけたステートになる)
			 */
			inline void StartFound() { m_isFound = true; }
			/**
			 * @brief 主人公を見失った(見つけたステートをやめる)
			 */
			inline void EndFound()
			{
				m_isFound = false;
				m_isCaught = false;
			}
			/**
			 * @brief 主人公を見つけたか
			 * @return 見つけたなら true
			 */
			inline bool IsFound() const { return m_isFound; }
			/**
			 * @brief 走っていく先(主人公の位置)を設定
			 * @param position 主人公の位置(毎フレーム入れる)
			 */
			inline void SetFoundTarget(const Vector3& position) { m_foundTarget = position; }
			/**
			 * @brief 走っていく先(主人公の位置)を取得
			 * @return 主人公の位置
			 */
			inline const Vector3& GetFoundTarget() const { return m_foundTarget; }
			/**
			 * @brief 主人公のところまで走り終わったかを設定
			 * @param isCaught 走り終わったなら true
			 */
			inline void SetCaught(const bool isCaught) { m_isCaught = isCaught; }
			/**
			 * @brief 主人公のところまで走り終わったか
			 * @return 走り終わったなら true
			 */
			inline bool IsCaught() const { return m_isCaught; }

			/**
			 * @brief 警備員に捕まった後の動きを設定
			 * @param action 動き(None 以外にすると、ほかのどのステートよりも先にする)
			 */
			inline void SetArrestAction(const ArrestAction action) { m_arrestAction = action; }
			/**
			 * @brief 警備員に捕まった後の動きを取得
			 * @return 動き
			 */
			inline ArrestAction GetArrestAction() const { return m_arrestAction; }
			/**
			 * @brief 捕まった時に向く方向を設定
			 * @param direction 向く方向(警備員に背中を向ける)
			 */
			inline void SetArrestDirection(const Vector3& direction) { m_arrestDirection = direction; }
			/**
			 * @brief 捕まった時に向く方向を取得
			 * @return 向く方向
			 */
			inline const Vector3& GetArrestDirection() const { return m_arrestDirection; }

			/**
			 * @brief 歩こうとしているか(道順に沿って進んでいる間)
			 * @return 歩こうとしていれば true
			 */
			bool IsMoving() const;

			/**
			 * @brief 移動制御
			 */
			void Move(const float speed);
			/**
			 * @brief 横の移動を止める
			 */
			void StopMove();
			/**
			 * @brief 指定した方向に回転する
			 * @param direction 回転する方向
			 */
			void RotateToward(const Vector3& direction);


		public:
			/**
			 * @brief 経路探索に使うものを設定
			 * @param pathfinder 道順を求めるもの
			 * @param navGrid 地図(ふらつきで壁を調べるのに使用。nullptrなら調べない)
			 */
			void SetNavigation(const ai::Pathfinder* pathfinder, const ai::NavGrid* navGrid);
			/**
			 * @brief 指定した位置まで向かう
			 * @param goal 行き先
			 * @return 道順が見つかれば true
			 * @details A* を使うので、行き先が変わる時だけ呼ぶ。(毎フレーム呼ばない)
			 */
			bool MoveTo(const Vector3& goal);
			/**
			 * @brief 道順を辿るのをやめる
			 * @details やめた後は、外から SetMoveDirection / SetMoveAmount で動かす必要がある
			 */
			void StopPathFollow();
			/**
			 * @brief 道順を辿って移動方向と移動量を決める
			 * @details 毎フレーム、ステートを呼ぶより先に呼ぶ必要がある
			 *          先に移動量を決めないと待機から歩行に移行しない
			 */
			void UpdatePathFollow();
			/**
			 * @brief うろつきの設定
			 * @param setting うろつきの設定(目的地モードでは大きめ、警戒モードは 0)
			 */
			void SetWanderSetting(const ai::WanderSetting& setting);


		public:
			/**
			 * @brief 敵の調整パラメーターを取得
			 * @return 調整パラメーター(種類ごとの JSON の値)
			 */
			const EnemyParameter& GetParameter() { return m_enemyOwner->GetParameter(); }

			/**
			 * @brief 道順を辿っているか
			 * @return 辿っているなら true
			 */
			bool IsFollowingPath() const;
			/**
			 * @brief 行き先に着いたか
			 * @return 着いたら true
			 */
			bool IsArrived() const;
			/**
			 * @brief 道順を辿る係を取得(デバッグ表示用)
			 * @return 道順を辿る係
			 */
			const ai::PathFollower& GetPathFollower() { return *m_pathFollower; }
			/**
			 * @brief 地図を取得(寄り道する場所を探すのに使う)
			 * @return 地図(設定されていなければ nullptr)
			 */
			const ai::NavGrid* GetNavGrid() const { return m_navGrid; }
			/**
			 * @brief 盗み始めた回数を取得
			 * @return 盗み始めた回数(盗むたびに 1 増える。今の盗みが何回目かの番号になる)
			 */
			int GetStealCount() const { return m_stealCount; }


		protected:
			/**
			 * @biref ステートの変更先を取得
			 * @return 変更先のステート
			 */
			core::IState* GetChangeState() override;


		private:
			/**
			 * @brief 詰まったところを避けて同じ目的地の道順を求め直す
			 * @return 道順が見つかれば true
			 */
			bool RetryMoveTo();


		private:
			/** 敵のオーナー */
			EnemyBase* m_enemyOwner;
			/** 移動量 */
			float m_moveAmount;
			/** 移動方向 */
			Vector3 m_moveDirection;
			/** 警戒状態かどうか */
			bool m_isAlert;
			/** 調べに行っているか(音がした所・見失った所。歩く速さで向かう) */
			bool m_isInvestigating;
			/** 盗んだ後に、警備員から逃げているか */
			bool m_isFleeing;
			/** 盗み終わって、客のふりで出口へ歩いているか */
			bool m_isLeaving;
			/** 盗んでいるか */
			bool m_isStealing;
			/** 回転 */
			Quaternion m_rotation;
			/** 盗み始めた回数 */
			int m_stealCount;
			/** 主人公を見つけたか */
			bool m_isFound;
			/** 主人公のところまで走り終わったか */
			bool m_isCaught;
			/** 走っていく先(主人公の位置) */
			Vector3 m_foundTarget;
			/** 警備員に捕まった後の動き */
			ArrestAction m_arrestAction;
			/** 捕まった時に向く方向 */
			Vector3 m_arrestDirection;


			/** 道順を求める */
			const ai::Pathfinder* m_pathfinder;
			/** 地図(寄り道する場所を探すのに使う) */
			const ai::NavGrid* m_navGrid;
			/** 道順を辿る */
			std::unique_ptr<ai::PathFollower> m_pathFollower;
			/** 今の行き先(詰まった時に求め直す為) */
			Vector3 m_goal;
		};
	}
}

