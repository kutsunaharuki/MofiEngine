/**
 * @file GuardController.h
 * @brief 警備員をまとめて持つクラス
 */
#pragma once
#include <memory>
#include <vector>


namespace app
{
	namespace stage
	{
		/** 前方宣言 */
		class StageLayout;
	}


	namespace ai
	{
		/** 前方宣言 */
		class Pathfinder;
		class NavGrid;
		class PathFollower;
	}


	namespace actor
	{
		/** 前方宣言 */
		class Guard;
		/** 警備員の調整パラメーター */
		struct GuardParameter;


		/**
		 * @brief 警備員をまとめて持つクラス
		 * @details JSON の数だけ警備員を作って持ち、まとめて更新・描画する。
		 *          ミッションを受け持つ警備員(1 人 1 つ)と、同じ階で一番近い警備員(逃げ込む先)を渡す。
		 *          JSON : Assets/parameter/Actor/Character/Guard/GuardSpawn.json
		 */
		class GuardController final : public Noncopyable
		{
		public:
			/**
			 * @brief 証拠写真をもらってから、悪党を連れて出ていくまでの段階
			 */
			enum class ArrestStep : uint8_t
			{
				None,		// 捕まえに行っていない
				Chase,		// 悪党へ走っている
				Position,	// 追いついて、悪党の後ろの立つ所へ動いている
				Cuff,		// 捕まえるアニメーションの途中
				Escort,		// 悪党を非常口へ連れていく途中
				Leave,		// 非常口に着いて、うっすら消えている途中
			};


		public:
			GuardController();
			~GuardController();

			/**
			 * @brief JSON を読んで、警備員を作る
			 * @param spawnFilePath 置く場所の JSON のパス
			 * @param layout ステージの構造(階を決めるのに使う。シーンが持っている物を借りる)
			 */
			void Initialize(const char* spawnFilePath, const stage::StageLayout* layout);
			/**
			 * @brief 経路探索に使うものを設定(悪党を追いかける・元の場所へ戻るのに使う)
			 * @param pathfinder 道順を求めるもの(nullptr なら動かない)
			 * @param navGrid 地図
			 * @details Initialize より前に呼ぶ
			 */
			void SetNavigation(const ai::Pathfinder* pathfinder, const ai::NavGrid* navGrid);
			/**
			 * @brief 追いかける悪党の位置の一覧を設定(シーンが毎フレーム渡す)
			 * @param targetList 絵を持っている悪党の位置(空なら、追いかけずに元の場所へ戻る)
			 * @details 警報が鳴っている間は、絵を持っている悪党のうち、自分に一番近い 1 人へ走る
			 */
			void SetChaseTargetList(const std::vector<Vector3>& targetList) { m_chaseTargetList = targetList; }
			/**
			 * @brief 警報が鳴っているかを設定
			 * @param isAlarm 警報が鳴っているか
			 */
			void SetAlarm(const bool isAlarm);

			/** 更新処理(全員) */
			void Update();
			/**
			 * @brief 描画処理(全員)
			 * @param rc レンダリングコンテキスト
			 */
			void Render(RenderContext& rc);
			/**
			 * @brief 出ている警備員の位置を、一覧の後ろに足す
			 * @param positionList 位置の一覧(中身は消さずに足す)
			 * @details 隠れている増援は入れない(悪党が、警備員から遠い所へ逃げるのに使う)
			 */
			void AppendPositions(std::vector<Vector3>& positionList) const;


		public:
			/**
			 * @brief ミッションを受け持つ警備員を取得(1 人が受け持つミッションは 1 つ)
			 * @param missionIndex ミッションの番号(MissionList.json の順番)
			 * @return 警備員(JSON に同じ missionIndex の人がいなければ nullptr)
			 */
			Guard* GetMissionGuard(const int missionIndex) const;
			/**
			 * @brief 証拠写真をもらった悪党を、捕まえに行かせる(シーンが毎フレーム、悪党の位置を渡す)
			 * @param missionIndex ミッションの番号
			 * @param position 悪党の位置
			 * @details 警報が鳴っていなくても追いかける。最初に呼んだ時に、段階が Chase になる
			 */
			void SetArrestTarget(const int missionIndex, const Vector3& position);
			/**
			 * @brief 今の段階を取得
			 * @param missionIndex ミッションの番号
			 * @return 段階(受け持つ警備員がいなければ None)
			 */
			ArrestStep GetArrestStep(const int missionIndex) const;
			/**
			 * @brief 捕まえに行った警備員が、悪党に追いついたか(Chase の間に聞く)
			 * @param missionIndex ミッションの番号
			 * @return 悪党まで catchDistance 以内(横の距離)に来ていれば true。
			 *         arrestTimeLimit を過ぎた時も true(ゲームが終わらなくなるのを防ぐ)
			 */
			bool IsArrestReached(const int missionIndex) const;
			/**
			 * @brief 悪党の後ろの、捕まえるアニメーションを始める所へ動き始める(Chase → Position)
			 * @param missionIndex ミッションの番号
			 * @param isBigMan 大男なら true、ねずみ男なら false(アニメーションと、立つ距離が違う)
			 * @return 2 人が向く方向(悪党は警備員に背中を向ける)
			 */
			Vector3 StartPosition(const int missionIndex, const bool isBigMan);
			/**
			 * @brief 立つ所に着いていたら、捕まえるアニメーションを始める(Position → Cuff)
			 * @param missionIndex ミッションの番号
			 * @return 始めたら true(悪党の方も、同時に捕まるアニメーションを始める)
			 */
			bool TryStartCuff(const int missionIndex);
			/**
			 * @brief 捕まえるアニメーションが終わったか
			 * @param missionIndex ミッションの番号
			 * @return 終わっていれば true
			 */
			bool IsCuffFinished(const int missionIndex) const;
			/**
			 * @brief 悪党の後ろについて、非常口へ歩き始める(Cuff → Escort)
			 * @param missionIndex ミッションの番号
			 */
			void StartEscort(const int missionIndex);
			/**
			 * @brief 連れていく時間の上限(escortTimeLimit)を過ぎたか
			 * @param missionIndex ミッションの番号
			 * @return 過ぎていれば true
			 */
			bool IsEscortTimeOver(const int missionIndex) const;
			/**
			 * @brief うっすら消え始める(Escort → Leave)
			 * @param missionIndex ミッションの番号
			 */
			void StartLeave(const int missionIndex);
			/**
			 * @brief うっすら消えている途中の濃さを取得(悪党も同じ濃さにする)
			 * @param missionIndex ミッションの番号
			 * @return 1(ふつう) ~ 0(全部消えた)
			 */
			float GetLeaveAlpha(const int missionIndex) const;
			/**
			 * @brief 悪党を連れて出ていったので、館の中からいなくなる
			 * @param missionIndex ミッションの番号
			 */
			void FinishArrest(const int missionIndex);
			/**
			 * @brief 捕まえた悪党を連れていく非常口の位置を取得
			 * @return 非常口の前(GuardSpawn.json の escortExit)
			 */
			const Vector3& GetEscortExit() const { return m_escortExit; }
			/**
			 * @brief 同じ階で一番近い警備員を探す
			 * @param position 探す場所(主人公の位置など)
			 * @return 警備員(同じ階にいなければ nullptr)
			 */
			Guard* FindNearestGuard(const Vector3& position) const;
			/**
			 * @brief その場所の悪党を捕まえられる警備員がいるか
			 * @param position 悪党の位置
			 * @return 同じ階で一番近い警備員が、捕まえる距離(catchDistance。横の距離)の中にいれば true
			 */
			bool CanCatch(const Vector3& position) const;
			/**
			 * @brief 悪党に追いかけられている主人公を守る(守れる回数が残っている警備員の近くにいれば)
			 * @param position 主人公の位置
			 * @return 守ったら true(その警備員の守れる回数を 1 減らす)
			 * @details 同じ階で、守る距離(protectDistance。横の距離)の中にいて、守れる回数が残っている警備員のうち、
			 *          一番近い 1 人が守る。警報が鳴っている間は呼ばない(シーンが決める)
			 */
			bool TryProtect(const Vector3& position);
			/**
			 * @brief 警備員の数を取得
			 * @return 警備員の数(全部の階)
			 */
			int GetGuardCount() const { return static_cast<int>(m_guardList.size()); }
			/**
			 * @brief 警備員を取得(デバッグで見ている範囲を描くのに使う)
			 * @param index 番号(0 ~ GetGuardCount() - 1)
			 * @return 警備員(番号が外れていれば nullptr)
			 */
			const Guard* GetGuard(const int index) const;


		private:
			/**
			 * @brief 高さから階の番号を求める
			 * @param height 高さ(y)
			 * @return 階の番号(1F が 0、2F が 1)
			 */
			int ToFloorIndex(const float height) const;


		private:
			/** 警備員 1 人分 */
			struct GuardEntry;

			/**
			 * @brief 警備員の動き方
			 */
			enum class MoveMode : uint8_t
			{
				Stay,	// 元の場所で立っている
				Chase,	// 絵を持った悪党を追いかけている
				Return,	// 元の場所へ戻っている
			};

			/**
			 * @brief 1 人の動きを決める(走る方向を警備員に入力する)
			 * @param entry 警備員 1 人分
			 * @param deltaTime 1フレームの経過時間(秒)
			 */
			void UpdateMove(GuardEntry& entry, const float deltaTime);
			/**
			 * @brief 持ち場で立っている時の動き(像のまわりを歩く。見ている範囲を調べる)
			 * @param entry 警備員 1 人分
			 * @param deltaTime 1フレームの経過時間(秒)
			 * @details patrolCenter が無い警備員は、その場に立っているだけ。話している間は止まる。
			 *          最初は右回りで、1 周したら逆回りにする(くり返す)
			 */
			void UpdatePatrol(GuardEntry& entry, const float deltaTime);
			/**
			 * @brief 動く相手へ、道順を求め直しながら走る
			 * @param entry 警備員 1 人分
			 * @param target 相手の位置
			 * @param deltaTime 1フレームの経過時間(秒)
			 */
			void MoveToTarget(GuardEntry& entry, const Vector3& target, const float deltaTime);
			/**
			 * @brief 悪党に追いついた後の動きを決める(立つ所へ動く・捕まえる・連れていく・消える)
			 * @param entry 警備員 1 人分
			 */
			void UpdateArrest(GuardEntry& entry);
			/**
			 * @brief 悪党の後ろをついていく(離れるほど速く動く)
			 * @param entry 警備員 1 人分
			 * @param deltaTime 1フレームの経過時間(秒)
			 */
			void FollowVillain(GuardEntry& entry, const float deltaTime);
			/**
			 * @brief 同じ階で一番近い、追いかける悪党を探す
			 * @param entry 警備員 1 人分
			 * @param outTarget 見つかった悪党の位置
			 * @return 見つかれば true
			 */
			bool FindChaseTarget(const GuardEntry& entry, Vector3& outTarget) const;
			/**
			 * @brief 道順を求めて、辿り始める
			 * @param entry 警備員 1 人分
			 * @param goal 行き先
			 * @param isRefresh 動く相手を追って求め直す時は true(詰まりの計測を続ける)
			 * @return 道順が見つかれば true
			 * @details 詰まっている時は、詰まった所を避けて求め直す
			 */
			bool StartPath(GuardEntry& entry, const Vector3& goal, const bool isRefresh = false);
			/**
			 * @brief 警備員を作る
			 * @param position 置く場所(増援なら出てくる場所)
			 * @param rotationDegY 置くときの向き(度)
			 * @param missionIndex 受け持つミッションの番号(NO_MISSION なら受け持たない)
			 * @param isReinforcement 増援か(増援なら作った後に隠しておく)
			 * @param protectCount 主人公を守れる回数
			 */
			void AddGuard(const Vector3& position, const float rotationDegY, const int missionIndex, const bool isReinforcement, const int protectCount);
			/**
			 * @brief 時間が来たら増援を出す
			 * @param deltaTime 1フレームの経過時間(秒)
			 */
			void UpdateReinforcement(const float deltaTime);
			/**
			 * @brief 増援を出す(出てくる場所へワープ)
			 * @param entry 警備員1人分
			 */
			void Appear(GuardEntry& entry);
			/**
			 * @brief 増援を隠す(床の下に隠す。描画も更新もしない)
			 * @param entry 警備員1人分
			 */
			void Hide(GuardEntry& entry);
			/**
			 * @brief ミッションを受け持つ警備員を、一覧から探す
			 * @param missionIndex ミッションの番号
			 * @return 警備員 1 人分(いなければ nullptr)
			 */
			const GuardEntry* FindMissionEntry(const int missionIndex) const;
			GuardEntry* FindMissionEntry(const int missionIndex);


		private:
			/** 受け持つミッションが無い時の番号 */
			static constexpr int NO_MISSION = -1;

			/** 警備員 1 人分 */
			struct GuardEntry
			{
				/** 警備員 */
				std::unique_ptr<Guard> guard;
				/** いる階の番号 */
				int floor;
				/** 元の場所(JSON で置いた所。警報が止まったら戻る) */
				Vector3 homePosition;
				/** 元の場所で向く方向 */
				Vector3 homeForward;
				/** 道順を辿る */
				std::unique_ptr<ai::PathFollower> pathFollower;
				/** 今の動き方 */
				MoveMode mode = MoveMode::Stay;
				/** 持ち場で像のまわりを歩くか(GuardSpawn.json に patrolCenter がある時) */
				bool hasPatrol = false;
				/** 歩いて回る円の真ん中(像の位置) */
				Vector3 patrolCenter;
				/** 歩いて回る円の半径 */
				float patrolRadius = 0.0f;
				/** 回る向き(1 = 右回り、-1 = 左回り) */
				float patrolSign = 1.0f;
				/** 今の向きで回った角度(度。360 を超えたら 1 周なので、逆回りにする) */
				float patrolTurnedDeg = 0.0f;
				/** 前のフレームの、像から見た角度(度) */
				float patrolPrevAngleDeg = 0.0f;
				/** patrolPrevAngleDeg が入っているか(持ち場を離れたら入れ直す) */
				bool hasPatrolPrevAngle = false;
				/** 道順を求め直すまでの残りの時間(秒) */
				float repathTimer = 0.0f;
				/** あきらめて立ち止まる残りの時間(秒) */
				float waitTimer = 0.0f;
				/** 増援か(警報で出てきて、止まったら戻って消える) */
				bool isReinforcement = false;
				/** 出ているか(false の間は、更新も描画もせず、捕まえる・逃げ込む先にもならない) */
				bool isActive = true;
				/** 主人公を守れる残りの回数(悪党に追いかけられている時に、近くに来たら守る) */
				int protectCount = 0;
				/** 受け持つミッションの番号 */
				int missionIndex = NO_MISSION;
				/** 証拠写真をもらってから、悪党を連れて出ていくまでの段階 */
				ArrestStep arrestStep = ArrestStep::None;
				/** 捕まえに行く悪党の位置 */
				Vector3 arrestTarget;
				/** 前のフレームの悪党の位置(悪党が歩いている向きを調べる) */
				Vector3 prevArrestTarget;
				/** 今の段階になってからの時間(秒) */
				float arrestTimer = 0.0f;
				/** 捕まえる悪党は大男か(違えばねずみ男) */
				bool isArrestBigMan = false;
				/** 捕まえるアニメーションを始める所(悪党の後ろ) */
				Vector3 cuffPosition;
				/** 捕まえる時に、2 人が向く方向 */
				Vector3 cuffDirection;
			};


		private:
			/** ステージの構造(シーンの物を借りる) */
			const stage::StageLayout* m_layout;
			/** 警備員の一覧 */
			std::vector<GuardEntry> m_guardList;
			/** 道順を求める(シーンの物を借りる) */
			const ai::Pathfinder* m_pathfinder;
			/** 地図(シーンの物を借りる) */
			const ai::NavGrid* m_navGrid;
			/** 追いかける悪党の位置(絵を持っている悪党。空なら追いかけない) */
			std::vector<Vector3> m_chaseTargetList;

			/** 捕まえた悪党を連れていく非常口の前 */
			Vector3 m_escortExit;
			/** 警報が鳴っているか */
			bool m_isAlarm;
			/** 警報が鳴ってから増援が出てくるまでの時間(秒) */
			float m_reinforcementDelay;
			/** 増援が出てくるまでの残り時間(0以下なら出さない) */
			float m_reinforcementTimer;

		};
	}
}
