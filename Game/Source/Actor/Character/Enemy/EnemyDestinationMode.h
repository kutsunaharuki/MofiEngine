/**
 * @file EnemyDestinationMode.h
 * @brief 敵の目的地モード(美術品を盗みに行く頭)
 * @details 行き先を決めて、EnemyStateMachine::MoveTo に渡すだけ。
 *          道順を求める(Pathfinder)・たどる(PathFollower)・実際に動かす(Move)は、ここではやらない
 */
#pragma once
#include <cstdint>
#include <random>
#include <vector>


namespace app
{
	namespace actor
	{
		/** 前方宣言 */
		class EnemyStateMachine;


		/**
		 * @brief 盗みに行く美術品(位置と大きさ)
		 */
		struct StealTarget
		{
			/** 位置(箱の真ん中) */
			Vector3 position;
			/** 箱の大きさの半分(ワールドの x・y・z。デバッグで足した物は 0) */
			Vector3 halfSize;
		};


		/**
		 * @brief 目的地モードの設定
		 * @details あとで EnemyParameter(JSON)に移すと、大男とねずみ男で変えられて、ホットリロードで調整できる
		 */
		struct DestinationModeSetting
		{
			/** ふらつく角度の最大(度数) */
			float wanderAmplitudeDeg;
			/** ふらつく速さ(1秒に何回くらい揺れるか) */
			float wanderFrequency;
			/** 盗む時に立つ所: 美術品の正面に、これだけ離れて立つ(近すぎると、体で絵が隠れて撮れない) */
			float stealStandDistance;
			/** 盗む前に立つ所へ歩く時間の上限(秒。壁などでそれ以上動けなくても、ここで盗み始める) */
			float stealApproachTime;
			/** 盗む: 美術品の方を向いて、手を伸ばしてつかむまでの時間(秒。盗むアニメーションの、両手をそろえる所まで) */
			float stealGrabTime;
			/** 盗む: つかんだ後に、部屋の方へ振り向く時間の上限(秒。向き終われば、もっと早く次へ) */
			float stealTurnTime;
			/** 盗む: 振り向いて、つかんだ物を持ったままキョロキョロしている時間(秒。決定的瞬間。ここを撮る) */
			float stealShowTime;
			/** 盗む: キョロキョロするアニメーションの速さ(倍。1 倍で約 4 秒。stealShowTime の間に 1 回終わるようにする) */
			float stealLookAroundSpeed;
			/** 寄り道した先で見回している時間(秒) */
			float lookAroundTime;
			/** 寄り道するかを決める間隔(秒) */
			float detourCheckInterval;
			/** 1回の判定で寄り道する確率(0 ~ 1) */
			float detourChance;
			/** 寄り道する場所を、今の位置から何マス以内で探すか */
			int detourRadiusCell;
			/** 1つの美術品へ向かう間に、何回まで寄り道するか */
			int maxDetourPerTarget;
			/** 道が見つからなかった時に、次を試すまでの時間(秒) */
			float retryInterval;
			/** 盗んだ絵を持って逃げる所(非常口の前)。着いたら絵を持ち出したことにする */
			Vector3 escapePosition;
			/** 盗む: 見せ終わった後に、絵をポケットにしまう時間(秒。Pocket のアニメーションの長さ。End のイベント) */
			float stealStowTime;
			/** しまう: 両手で持っていた絵を右手へ寄せ終わる時間(秒。腕の IK は、しまい始めた時に外す。Show のイベント) */
			float stowShowTime;
			/** しまう: 右手が腰へ下り始める時間(秒。ここから絵が小さくなる。PocketStart のイベント) */
			float stowPocketStartTime;
			/** しまう: 右手がポケットに入る時間(秒。ここで絵が消える。PocketIn のイベント) */
			float stowPocketInTime;
			/** 盗んだ後に逃げる所: 今の位置からこの距離より遠い所(近すぎると逃げたように見えない) */
			float fleeDistanceMin;
			/** 盗んだ後に逃げる所: 今の位置からこの距離より近い所(遠すぎると盗みに戻るのが遅くなる) */
			float fleeDistanceMax;
			/**
			 * 一度に持てる絵の枚数(しまった絵がこの枚数になったら、非常口へ運び出しに行く)
			 * ※ 大男 4 枚・ねずみ男 2 枚くらい。遊んだ人の感想を見て変える
			 */
			int maxCarryCount;


			DestinationModeSetting()
				: wanderAmplitudeDeg(25.0f)
				, wanderFrequency(0.5f)
				, stealStandDistance(80.0f)
				, stealApproachTime(1.5f)
				, stealGrabTime(2.6f)
				, stealTurnTime(1.0f)
				, stealShowTime(3.0f)
				, stealLookAroundSpeed(1.35f)
				, lookAroundTime(2.0f)
				, detourCheckInterval(3.0f)
				, detourChance(0.3f)
				, detourRadiusCell(4)
				, maxDetourPerTarget(2)
				, retryInterval(1.0f)
				, escapePosition(Vector3::Zero)
				, stealStowTime(1.6f)
				, stowShowTime(0.3f)
				, stowPocketStartTime(0.72f)
				, stowPocketInTime(0.98f)
				, fleeDistanceMin(500.0f)
				, fleeDistanceMax(1200.0f)
				, maxCarryCount(2)
			{}
		};




		/****************************************************/


		/**
		 * @brief 敵の目的地モード
		 * @details 「美術品を選ぶ → 向かう(途中で寄り道) → 盗む → ポンとしまう → 次の美術品」をくり返す。
		 *          しまった絵が持てる枚数(maxCarryCount)になったら、非常口へ運び出してから、また盗みに戻る。
		 *          しまった後は、警備員から遠い所へ逃げてから、次の美術品へ向かう。
		 *          警戒中は何もしない(警戒モードに任せる)
		 */
		class EnemyDestinationMode
		{
		public:
			/**
			 * @brief コンストラクタ
			 * @param stateMachine 命令を出すステートマシン(持ち主の敵のもの。借りるだけ)
			 */
			explicit EnemyDestinationMode(EnemyStateMachine* stateMachine);
			~EnemyDestinationMode();

			/**
			 * @brief 更新処理(行き先を決めて、命令を出す)
			 * @param deltaTime 1フレームの経過時間(秒)
			 * @details EnemyStateMachine::UpdatePathFollow より先に呼ぶ
			 */
			void Update(const float deltaTime);


		public:
			/**
			 * @brief 盗みに行く美術品の位置の一覧を設定
			 * @param targetList 美術品の位置の一覧
			 * @details 設定し直すと、最初から(次の美術品を選ぶところから)やり直す
			 */
			void SetTargetList(const std::vector<StealTarget>& targetList);
			/**
			 * @brief 設定を変える
			 * @param setting 目的地モードの設定
			 */
			void SetSetting(const DestinationModeSetting& setting) { m_setting = setting; }

			/**
			 * @brief 今の段階の名前を取得(デバッグ表示用)
			 * @return 段階の名前
			 */
			const char* GetPhaseName() const;
			/**
			 * @brief 今向かっている美術品の番号を取得(デバッグ表示用)
			 * @return 美術品の番号(決まっていなければ -1)
			 */
			int GetTargetIndex() const { return m_targetIndex; }
			/**
			 * @brief 盗んだ絵の位置を受け取る(1回受け取ると消える)
			 * @param outPosition 盗んだ絵の位置
			 * @return 盗んだばかりなら true
			 * @details つかみ終わった時に 1 回だけ true になる。EnemyController が毎フレーム聞く
			 */
			bool StolenTarget(Vector3& outPosition);
			/**
			 * @brief 持ち出した絵の枚数を受け取る(1回受け取ると 0 に戻る)
			 * @return 非常口に着いたばかりなら、運び出した枚数(それ以外は 0)
			 * @details EnemyController が毎フレーム聞いて、持ち出された数を数える
			 */
			int EscapedWithArt();
			/**
			 * @brief 美術品を1つ一覧に足す(捕まった悪党から取り戻した絵が、壁に戻った時)
			 * @param target 足す美術品
			 * @details 今の動きはそのまま(一覧を入れ直さない)
			 */
			void AddTarget(const StealTarget& target) { m_targetList.push_back(target); }
			/**
			 * @brief 警備員の位置の一覧を設定(盗んだ後に、警備員から遠い所へ逃げるのに使う)
			 * @param guardPositionList 出ている警備員の足の位置(EnemyController が毎フレーム渡す)
			 */
			void SetGuardPositionList(const std::vector<Vector3>& guardPositionList) { m_guardPositionList = guardPositionList; }
			/**
			 * @brief 美術品を1つ一覧から外す(他の悪党が盗んだ時)
			 * @param position 外す美術品の位置
			 * @details 今向かっていた美術品なら選び直す。それ以外なら今の動きはそのまま。
			 */
			void RemoveTarget(const Vector3& position);
			/**
			 * @brief 盗んだ絵を持っているかを取得
			 * @return 盗んだ絵を持っているなら true
			 */
			bool IsHolding() const { return m_isHolding; }
			/**
			 * @brief しまった絵を持っているかを取得
			 * @return 1 枚でもしまっていれば true(非常口に着くと false に戻る)
			 */
			bool IsStowed() const { return !m_stowedTargetList.empty(); }
			/**
			 * @brief しまった絵の一覧を取得
			 * @return しまった絵(盗んだ時の位置と大きさ)の一覧
			 * @details あとで「証拠があれば捕まえられる」ようにする時に、取り戻す絵として使う
			 */
			const std::vector<StealTarget>& GetStowedTargetList() const { return m_stowedTargetList; }
			/**
			 * @brief 絵を持ったまま周りをキョロキョロしているか(LookAround のアニメーションの間)
			 * @return キョロキョロしている間は true
			 */
			bool IsLookingAround() const { return m_phase == Phase::StealShow; }
			/**
			 * @brief 絵をポケットにしまっているか(Pocket のアニメーションの間)
			 * @return しまっている間は true
			 */
			bool IsStowing() const { return m_phase == Phase::StealStow; }
			/**
			 * @brief しまい始めてからの時間を取得
			 * @return しまい始めてからの時間(秒。しまっていない時は 0)
			 */
			float GetStowTimer() const { return IsStowing() ? m_phaseTimer : 0.0f; }
			/**
			 * @brief 止めていた動きを続きから始める(警備員に守られて、追いかけるのをあきらめた時)
			 * @details 警戒が解けた時と同じ(盗んでいた美術品へ向かい直す。持っていた絵はしまう)
			 */
			void Resume() { ResumeAfterAlert(); }
			/**
			 * @brief 盗んでよいかを設定
			 * @param isAllowed 盗んでよいなら true
			 * @details false の間は、美術品へは向かわずに、ステージ内をうろうろするだけ。
			 *          true になったら、うろうろをやめて美術品へ向かい始める
			 */
			void SetStealAllowed(const bool isAllowed);
			/**
			 * @brief 美術品へ手を伸ばしているかを取得
			 * @return 美術品へ手を伸ばしているなら true
			 */
			bool IsReaching() const { return m_phase == Phase::Steal && m_targetIndex >= 0; }
			/**
			 * @brief 出ていく出口の位置を設定
			 * @param position 出口(ドア)の館内側の前
			 * @details 設定していない時は escapePosition へ向かう
			 */
			void SetLeavePosition(const Vector3& position);
			/**
			 * @brief 盗み終わって、客のふりで出口へ歩いているか
			 * @return 歩いている間(警備員に止められている間も)は true
			 */
			bool IsLeaving() const { return m_phase == Phase::Leave; }
			/**
			 * @brief 出口に着いて、外に出たか
			 * @return 外に出ていれば true
			 * @details EnemyController が見て、外に出た数を数える(悪党を隠すのも EnemyController)
			 */
			bool IsExited() const { return m_isExited; }
			/**
			 * @brief 警備員に止められているかを設定(出口へ向かっている間だけ効く)
			 * @param isHeld 止められているなら true
			 * @details 止められている間は立ち止まる。false に戻ったら、また出口へ歩き出す
			 */
			void SetHeld(const bool isHeld);
			/**
			 * @brief 今の美術品(位置と大きさ)を取得
			 * @param outTarget 美術品
			 * @return 美術品が決まっていれば true
			 */
			bool GetTarget(StealTarget& outTarget) const
			{
				if (m_targetIndex < 0) return false;
				outTarget = m_targetList[m_targetIndex];
				return true;
			}
			/**
			 * @brief 今の美術品の正面の向き(美術品から部屋の方へ。壁の外向き)を取得
			 * @return 正面の向き(長さ 1。地図が無くて分からない時は 0)
			 * @details 立つ所を決めた時(FindStandPosition)に覚えた向き
			 */
			const Vector3& GetFrontDirection() const { return m_frontDirection; }
			/**
			 * @brief 持っている絵(盗んだ時の位置と大きさ)を取得
			 * @param outTarget 持っている絵
			 * @return 持っていれば true
			 * @details 盗んだ絵は見せ終わった時に一覧から消えるので、逃げている間はこちらを使う
			 */
			bool GetHeldTarget(StealTarget& outTarget) const
			{
				if (!m_isHolding) return false;
				outTarget = m_heldTarget;
				return true;
			}
			/**
			 * @brief 持っている絵の正面の向き(盗んだ時の壁の外向き)を取得
			 * @return 正面の向き(分からない時は 0)
			 */
			const Vector3& GetHeldFrontDirection() const { return m_heldFront; }


		private:
			/** 目的地モードの段階 */
			enum class Phase : uint8_t
			{
				NoTarget,      // 美術品が無い(待つ)
				MoveToTarget,  // 美術品へ向かっている
				Detour,        // 寄り道している
				LookAround,    // 寄り道した先で見回している
				StealApproach, // 盗む前に、美術品の正面の立つ所へまっすぐ歩いている
				Steal,         // 美術品を盗んでいる(美術品の方を向いて、つかむ)
				StealTurn,     // つかんだまま、部屋の方へ振り向いている
				StealShow,     // 振り向いて、つかんだ物を持ったまま周りをキョロキョロしている(決定的瞬間)
				StealStow,     // 見せ終わって、絵をポケットにしまっている(Pocket のアニメーション。絵は右手と一緒に小さくなって消える)
				Flee,          // しまった後に、警備員から遠い所へ逃げている(着いたら次の美術品へ)
				Escape,        // 盗んだ絵を持って、非常口へ逃げている
				Roam,          // 盗んではいけない間(ミッション前)、ステージ内をうろうろしている
				Leave,         // 盗み終わって、客のふりで出口へ歩いている(着いたら外に出る)
			};


		private:
			/**
			 * @brief 段階を変える(段階の経過時間を 0 に戻す)
			 * @param phase 次の段階
			 */
			void ChangePhase(const Phase phase);
			/**
			 * @brief 次に盗みに行く美術品を選ぶ
			 * @details 美術品が2つ以上あれば、今と違うものをランダムに選ぶ。寄り道の回数も0に戻す
			 */
			void ChooseNextTarget();
			/**
			 * @brief 今の美術品へ向かい始める
			 * @details 道が見つからなくても MoveToTarget のまま。少し待ってから次の美術品を試す
			 */
			void StartMoveToTarget();
			/**
			 * @brief 持っている絵をしまう(手から消して、しまった絵の一覧に足す)
			 * @details しまった絵が持てる枚数になったら非常口へ、まだ持てるなら次の美術品へ
			 */
			void StowHeldArt();
			/**
			 * @brief 警備員から遠い所へ逃げ始める
			 * @return 逃げ始めたら true(警備員がいない・逃げる所が見つからない時は false)
			 */
			bool StartFlee();
			/**
			 * @brief 逃げる所を探す(fleeDistanceMin ~ fleeDistanceMax 離れた通れるマスのうち、警備員から一番遠い所)
			 * @param outPosition 逃げる所
			 * @return 今の位置より警備員から遠い所が見つかれば true
			 */
			bool FindFleePoint(Vector3& outPosition);
			/**
			 * @brief 盗んだ絵を持って、非常口(escapePosition)へ逃げ始める
			 * @details 道が見つからなくても Escape のまま。少し待ってから求め直す
			 */
			void StartEscape();
			/**
			 * @brief 客のふりで、出口へ歩き始める
			 * @details 盗むのは 1 人 1 枚まで。しまい終わったら次の絵には行かずに出口へ向かう。
			 *          ふらつかずにまっすぐ道順をたどる。道が見つからなくても Leave のまま(少し待ってから求め直す)
			 */
			void StartLeave();
			/**
			 * @brief 警戒が解けた時に、警戒の前の美術品へ向かい直す
			 * @details 盗んでいる途中で警戒した時は、向かい直して最初から盗み直す
			 */
			void ResumeAfterAlert();
			/**
			 * @brief 寄り道を始める
			 * @return 寄り道を始められたら true
			 * @details 始められなければ、美術品へ向かうのを続ける
			 */
			bool StartDetour();
			/**
			 * @brief 寄り道する場所を探す(今の位置の近くの、通れるマス)
			 * @param outPosition 寄り道する場所
			 * @return 見つかれば true
			 */
			bool FindDetourPoint(Vector3& outPosition);
			/**
			 * @brief うろうろする(盗んではいけない間)
			 * @param deltaTime 1フレームの経過時間(秒)
			 * @details 着いたら少し見回して、地図全体からランダムに選んだ次の場所へ歩く
			 */
			void UpdateRoam(const float deltaTime);
			/**
			 * @brief うろうろする次の場所を探す(地図全体の、通れるマス)
			 * @param outPosition 次の場所
			 * @return 見つかれば true
			 */
			bool FindRoamPoint(Vector3& outPosition);
			/**
			 * @brief 今の美術品の方、またはその反対(部屋の方)へ向く
			 * @param isAway true なら美術品と反対の方(振り向く)
			 * @return その方を向き終わっていれば true
			 */
			bool FaceTarget(const bool isAway);
			/**
			 * @brief 今の美術品を一覧から消す(自分が盗み終わった時)
			 * @details 持っている絵はそのまま(逃げ終わるまで持つ)
			 */
			void EraseCurrentTarget();
			/**
			 * @brief 今の美術品を盗む時に立つ所を求める(美術品の正面に、stealStandDistance だけ離れた所)
			 * @param outFront 正面の向き(美術品から部屋の方へ。分からない時は 0)
			 * @return 立つ所(地図が無い時は、美術品の位置)
			 * @details 美術品から東西南北へ地図のマスを調べ、一番近くで通れるマスがある向きを「正面」とする
			 *          (壁に掛かった絵は、壁から少し手前に出ているので、正面の方が近くで通れる)
			 */
			Vector3 FindStandPosition(Vector3& outFront) const;


		private:
			/** 命令を出すステートマシン(借りるだけ) */
			EnemyStateMachine* m_stateMachine;
			/** 設定 */
			DestinationModeSetting m_setting;
			/** 美術品の一覧(位置と大きさ) */
			std::vector<StealTarget> m_targetList;
			/** 今向かっている美術品の番号(決まっていなければ -1) */
			int m_targetIndex;

			/** 今の段階 */
			Phase m_phase;
			/** 今の段階になってからの経過時間(秒) */
			float m_phaseTimer;
			/** 寄り道するかを決めるまでの経過時間(秒) */
			float m_detourTimer;
			/** 今の美術品へ向かう間に寄り道した回数 */
			int m_detourCount;
			/** 前のフレームまで警戒中だったか(警戒が解けた瞬間を知るため) */
			bool m_wasAlert;
			/** 盗んだ絵を持っているか(つかんでから、しまい終わるまで) */
			bool m_isHolding;
			/** しまった絵の一覧(非常口に着くと空になる) */
			std::vector<StealTarget> m_stowedTargetList;
			/** 盗んだ知らせがまだ受け取られていないか */
			bool m_hasStolenNotice;
			/** 盗んだ絵の位置 */
			Vector3 m_stolenPosition;
			/** 今の美術品を盗む時に立つ所 */
			Vector3 m_standPosition;
			/** 今の美術品の正面の向き(美術品から部屋の方へ。分からない時は 0) */
			Vector3 m_frontDirection;
			/** 持っている絵(つかんだ時に、一覧からコピーしておく) */
			StealTarget m_heldTarget;
			/** 持っている絵の正面の向き(つかんだ時の m_frontDirection) */
			Vector3 m_heldFront;
			/** 持ち出した絵の枚数(まだ受け取られていない分。受け取られると 0) */
			int m_escapedNoticeCount;

			/** 出ている警備員の位置(EnemyController が毎フレーム渡す) */
			std::vector<Vector3> m_guardPositionList;

			/** 盗んでよいか(ミッションを受け取るまでは false にする) */
			bool m_isStealAllowed;
			/** 出ていく出口の位置(SetLeavePosition で設定) */
			Vector3 m_leavePosition;
			/** 出ていく出口の位置が設定されているか(されていなければ escapePosition へ向かう) */
			bool m_hasLeavePosition;
			/** 出口に着いて、外に出たか */
			bool m_isExited;
			/** 警備員に止められているか */
			bool m_isHeld;

			/** 乱数(美術品の選び方と、寄り道) */
			std::mt19937 m_random;
		};
	}
}