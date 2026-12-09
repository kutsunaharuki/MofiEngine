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


	namespace actor
	{
		/** 前方宣言 */
		class Guard;


		/**
		 * @brief 警備員をまとめて持つクラス
		 * @details JSON の数だけ警備員を作って持ち、まとめて更新・描画する。
		 *          ミッションを出す警備員と、同じ階で一番近い警備員(逃げ込む先)を渡す。
		 *          JSON : Assets/parameter/Actor/Character/Guard/GuardSpawn.json
		 */
		class GuardController final : public Noncopyable
		{
		public:
			GuardController();
			~GuardController();

			/**
			 * @brief JSON を読んで、警備員を作る
			 * @param spawnFilePath 置く場所の JSON のパス
			 * @param layout ステージの構造(階を決めるのに使う。シーンが持っている物を借りる)
			 */
			void Initialize(const char* spawnFilePath, const stage::StageLayout* layout);
			/** 更新処理(全員) */
			void Update();
			/**
			 * @brief 描画処理(全員)
			 * @param rc レンダリングコンテキスト
			 */
			void Render(RenderContext& rc);


		public:
			/**
			 * @brief ミッションを出す警備員を取得
			 * @return 警備員(JSON に briefing が無ければ nullptr)
			 */
			Guard* GetBriefingGuard() const { return m_briefingGuard; }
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
			 * @brief 警備員の数を取得
			 * @return 警備員の数(全部の階)
			 */
			int GetGuardCount() const { return static_cast<int>(m_guardList.size()); }


		private:
			/**
			 * @brief 高さから階の番号を求める
			 * @param height 高さ(y)
			 * @return 階の番号(1F が 0、2F が 1)
			 */
			int ToFloorIndex(const float height) const;


		private:
			/** 警備員 1 人分 */
			struct GuardEntry
			{
				/** 警備員 */
				std::unique_ptr<Guard> guard;
				/** いる階の番号 */
				int floor;
			};


		private:
			/** ステージの構造(シーンの物を借りる) */
			const stage::StageLayout* m_layout;
			/** 警備員の一覧 */
			std::vector<GuardEntry> m_guardList;
			/** ミッションを出す警備員(一覧の中の 1 人を借りる) */
			Guard* m_briefingGuard;
		};
	}
}
