/**
 * @file EnemyController.h
 * @brief 敵の入力クラス
 */
#pragma once
#include <string>
#include <vector>
#include "Source/Stage/HidePoint.h"
#include "Source/Actor/Character/Enemy/EnemyBase.h"
#include "Source/Actor/Character/Enemy/EnemyDestinationMode.h"


namespace app
{
	namespace stage
	{
		/** 前方宣言 */
		class Stage;
		class StageLayout;
	}

	namespace camera
	{
		/** 前方宣言 */
		class IPhotoSubject;
	}


	namespace actor
	{
		/** 前方宣言 */
		class StageObject;
		class GuardController;


		/**
		 * @brief 敵の入力クラス
		 * @details ステージから美術品を探して、敵がいる階の美術品だけを、盗みに行く一覧として敵に渡す。
		 *          一覧の中からどれに向かうかは、敵ごとの目的地モード(EnemyDestinationMode)が決める
		 */
		class EnemyController
		{
		public:
			EnemyController();
			~EnemyController();

			/**
			 * @brief 更新処理
			 * @details 敵がいる階が変わったら、その階の美術品の一覧を渡し直す。敵の Update より先に呼ぶ
			 */
			void Update();


		public:
			/**
			 * @brief ステージの構造を設定(階を決めるのに使う)
			 * @param layout ステージの構造(シーンが持っているものを借りる。nullptr なら全部 1F 扱い)
			 * @details CollectArtTargets と RegisterEnemy より先に呼ぶ
			 */
			void SetLayout(const stage::StageLayout* layout) { m_layout = layout; }
			/**
			 * @brief 警備員の管理を設定(悪党が警備員から逃げるのに使う。絵を持った悪党を捕まえるのにも使う)
			 * @param guardController 警備員の管理(シーンが持っているものを借りる。nullptr なら捕まらない)
			 */
			void SetGuardController(const GuardController* guardController) { m_guardController = guardController; }

			/**
			 * @brief 敵を登録する(今いる階の美術品の一覧をすぐ渡す)
			 * @param enemy 敵(シーンが持っているものを借りる)
			 * @details 敵の Start より前に呼んでも、後に呼んでもよい(Start で位置が変わっても、Update で渡し直す)
			 */
			void RegisterEnemy(EnemyBase* enemy);

			/**
			 * @brief ステージの置物から美術品を探して、一覧を作り直す
			 * @param stage ステージ
			 * @return 見つかった美術品の数(全部の階)
			 * @details エディタで置物を動かした後にも呼ぶ
			 */
			int CollectArtTargets(stage::Stage& stage);
			/**
			 * @brief 盗まれた絵の数を取得
			 * @return 壁から無くなっている絵の数(捕まえて取り戻した絵は数えない)
			 */
			int GetStolenCount() const { return m_stolenCount; }
			/**
			 * @brief 持ち出された絵の数を取得(悪党が非常口まで逃げ切った数)
			 * @return 持ち出された絵の数
			 * @details あとで GameManager の「持ち出された数で失敗」に使う
			 */
			int GetEscapedCount() const { return m_escapedCount; }
			/**
			 * @brief 警備員に捕まった悪党の数を取得
			 * @return 捕まった数
			 */
			int GetCaughtCount() const { return m_caughtCount; }
			/**
			 * @brief 盗んだ絵を持っている悪党がいるか(警報を鳴らすかに使う)
			 * @return 1 人でも持っていれば true(捕まるか、非常口に着くと false に戻る)
			 */
			bool IsAnyHoldingArt() const;
			/**
			 * @brief 全員に、警報が鳴っているかを設定(鳴っている間は、主人公に早く・遠くから気づく)
			 * @param isAlarm 鳴っていれば true
			 */
			void SetAlarm(const bool isAlarm);
			/**
			 * @brief 主人公を追いかけている悪党が、みんな追いかけるのをあきらめる(警備員に守られた時)
			 */
			void GiveUpChase();
			/**
			 * @brief 全員に、盗んでよいかを設定
			 * @param isAllowed 盗んでよいなら true(ミッションを受け取るまでは false)
			 */
			void SetStealAllowed(const bool isAllowed);
			/**
			 * @brief 指定した種類の悪党だけに、盗んでよいかを設定(受け取ったミッションの悪党だけ盗み始める)
			 * @param type 悪党の種類
			 * @param isAllowed 盗んでよいなら true
			 */
			void SetStealAllowed(const EnemyBase::EnemyType type, const bool isAllowed);
			/**
			 * @brief 指定した種類の悪党を探す
			 * @param type 悪党の種類
			 * @return 悪党(いなければ nullptr)
			 */
			EnemyBase* FindEnemyByType(const EnemyBase::EnemyType type) const;
			/**
			 * @brief 悪党を捕まえる(証拠写真をもらった警備員が追いついた時)
			 * @param enemy 捕まえる悪党
			 * @details 手に持っている絵は壁に戻る。悪党はその場で止まる(この後、警備員が非常口へ連れていく)
			 */
			void Capture(EnemyBase* enemy);
			/**
			 * @brief 捕まえた悪党を、館の中からいなくする(警備員と一緒に非常口で消えた時)
			 * @param enemy 捕まえた悪党
			 * @details 新しい悪党は出てこない。まだ Capture していなければ、先に Capture する
			 */
			void Arrest(EnemyBase* enemy);
			/**
			 * @brief 盗んだ絵を持っている悪党の位置を集める(警備員が追いかける相手)
			 * @param outPositionList 足の位置の一覧(前の中身は消す)
			 */
			void CollectHoldingArtPositions(std::vector<Vector3>& outPositionList) const;
			/**
			 * @brief 美術品の位置を1つ足す(デバッグ用)
			 * @param position 美術品の位置(高さで階を決める)
			 */
			void AddTarget(const Vector3& position);
			/**
			 * @brief 美術品の一覧を空にする(デバッグ用)
			 */
			void ClearTargets();

			/**
			 * @brief 美術品の数を取得
			 * @return 美術品の数(全部の階)
			 */
			int GetTargetCount() const { return static_cast<int>(m_targetList.size()); }
			/**
			 * @brief 指定した階の美術品の位置の一覧を作る
			 * @param floor 階の番号(1F が 0、2F が 1)
			 * @return その階の美術品の位置の一覧
			 */
			std::vector<Vector3> MakeFloorTargetList(const int floor) const;
			/**
			 * @brief 指定した階の美術品の一覧(位置と大きさ)を作る(悪党に渡す)
			 * @param floor 階の番号(1F が 0、2F が 1)
			 * @return その階の美術品の一覧
			 * @details 大きさは、両手を額縁の左右の端に合わせるのに使う
			 */
			std::vector<StealTarget> MakeFloorStealTargetList(const int floor) const;
			/**
			 * @brief ステージの隠れ場所を集めて一覧を作り直す
			 * @param stage ステージ
			 * @return 集めた隠れ場所の数(全部の階)
			 * @details エディタで隠れ場所を動かした後にも呼ぶ必要がある
			 */
			int CollectHidePoints(const stage::Stage& stage);
			/**
			 * @brief 指定した階の隠れ場所の一覧を作る
			 * @param floor 階の番号(1F が 0、2F が 1)
			 * @return その階の隠れ場所の一覧
			 */
			std::vector<stage::HidePoint> MakeFloorHidePointList(const int floor) const;
			/**
			 * @brief 隠れ場所の数を取得
			 * @return 隠れ場所の数(全部の階)
			 */
			int GetHidePointCount() const { return static_cast<int>(m_hidePointList.size()); }

			/**
			 * @brief 高さから階の番号を求める
			 * @param height 高さ(y)
			 * @return 階の番号(1F が 0、2F が 1)
			 * @details ステージの構造の、階ごとの床の高さで決める
			 */
			int ToFloorIndex(const float height) const;


		public:
			/**
			 * @brief 被写体と同じ悪党を、登録された敵から探す
			 * @param subject 被写体(いなければ nullptr)
			 * @return 悪党(被写体が悪党でなければ nullptr)
			 * @details 被写体は const なので、同じ物を探して、const でない悪党を返す
			 */
			EnemyBase* FindEnemy(const camera::IPhotoSubject* subject) const;
			/**
			 * @brief 主人公を見つけている悪党を探す
			 * @return 最初に見つかった悪党(だれも見つけていなければ nullptr)
			 */
			EnemyBase* FindFoundEnemy() const;
			/**
			 * @brief 登録された敵の位置を、一覧に入れる(前の中身は消す)
			 * @param positionList 入れる先(毎フレーム作り直さないように、呼ぶ側が持っておく)
			 */
			void CollectPositions(std::vector<Vector3>& positionList) const;
			/**
			 * @brief 登録された敵みんなに、シャッター音を聞かせる
			 * @param soundPosition 音がした所
			 * @param photographedEnemy 撮られた悪党(この悪党だけが主人公をマークする)
			 * @details 聞こえるかどうか(距離)は、悪党ごとに決める
			 */
			void NotifyShutterSound(const Vector3& soundPosition, const EnemyBase* photographedEnemy);
			/**
			 * @brief 登録された敵みんなに、柱からのぞいて撮られたことを伝える
			 * @param pillarPosition 柱の位置
			 * @details 気を付けるかどうか(距離)は、悪党ごとに決める
			 */
			void NotifyLeanShot(const Vector3& pillarPosition);


		private:
			/** 美術品 */
			struct ArtTarget
			{
				/** 位置(行き先にする) */
				Vector3 position;
				/** 箱の大きさの半分(デバッグで足した物は 0) */
				Vector3 halfSize;
				/** 階の番号 */
				int floor;
				/** 置物のまとまり(絵と額縁など。盗まれた時に全部消す。デバッグで足した物は空) */
				std::vector<StageObject*> partList;
				/** 盗まれたか(盗まれた絵は、悪党に渡さない) */
				bool isStolen;
			};

			/** 登録された敵 */
			struct EnemyEntry
			{
				/** 敵(シーンのものを借りる) */
				EnemyBase* enemy;
				/** 最後に一覧を渡した時の階の番号 */
				int floor;
			};


		private:
			/**
			 * @brief 置物の名前が美術品かどうか
			 * @param name 置物の名前
			 * @return 美術品なら true
			 */
			static bool IsArt(const std::string& name);
			/**
			 * @brief 敵に、今いる階の美術品の一覧を渡す
			 * @param entry 登録された敵
			 */
			void ApplyTargetList(EnemyEntry& entry);
			/**
			 * @brief 登録された敵全員に、今いる階の美術品の一覧を渡す
			 */
			void ApplyAllTargetList();
			/**
			 * @brief 絵が盗まれた時の処理(置物を消して他の悪党の一覧から外す)
			 * @param position 盗まれた絵の位置
			 * @param thief 盗んだ悪党(この悪党の一覧は自分で外すので触らない)
			 */
			void OnStolen(const Vector3& position, EnemyBase* thief);
			/**
			 * @brief 悪党が警備員に捕まった時の処理
			 * @param entry 捕まった悪党
			 * @details 悪党は同じ種類の新しい悪党として、最初に出てくる場所(非常口)から出直す。
			 *          持っていた絵は壁に戻して、ほかの悪党の一覧にも足す
			 */
			void OnCaught(EnemyEntry& entry);
			/**
			 * @brief 捕まった悪党が持っていた絵を、壁に戻す(ほかの悪党の一覧にも足す)
			 * @param entry 捕まった悪党
			 * @param heldTarget 持っていた絵
			 */
			void ReturnArt(const EnemyEntry& entry, const StealTarget& heldTarget);
			/**
			 * @brief 額縁か(美術品と重なっていれば、一緒に盗まれる)
			 * @param name 置物の名前
			 * @return 額縁なら true(額縁を吊るすひもは外す)
			 */
			static bool IsFrame(const std::string& name);
			/**
			 * @brief 床からの高さを求める
			 * @param height 高さ(y)
			 * @param floor 階の番号
			 * @return その階の床からの高さ(ステージの構造が無い時は、そのままの高さ)
			 */
			float ToHeightFromFloor(const float height, const int floor) const;


		private:
			/** ステージの構造(シーンのものを借りる) */
			const stage::StageLayout* m_layout;
			/** 警備員の管理(シーンのものを借りる。nullptr なら捕まらない) */
			const GuardController* m_guardController;
			/** 登録された敵 */
			std::vector<EnemyEntry> m_enemyList;
			/** 美術品の一覧(全部の階) */
			std::vector<ArtTarget> m_targetList;
			/** 隠れ場所の一覧(全部の階) */
			std::vector<stage::HidePoint> m_hidePointList;
			/** 出ている警備員の位置(毎フレーム作り直して、悪党に渡す。メモリを取り直さないように持っておく) */
			std::vector<Vector3> m_guardPositionList;
			/** 壁から無くなっている絵の数 */
			int m_stolenCount;
			/** 持ち出された絵の数 */
			int m_escapedCount;
			/** 警備員に捕まった悪党の数 */
			int m_caughtCount;
		};
	}
}
