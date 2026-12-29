/**
 * @file GameProgress.h
 * @brief ゲーム全体の進行を管理するクラス(盗み → 現像待ち → ベルへ走る → 警報 → 避難 → 結果)
 * @details 進行は「内容がどこまで進んだか」だけを持つ。キャラを動かす・UI を出すのは InGameScene が行う。
 *          InGameScene の PlayMode(ポーズ中・ジャッジ中など)は「画面が今どのモードか」な為別のクラスで持つ必要がある。
 */
#pragma once
#include <functional>
#include <vector>


namespace app
{
	namespace mission
	{
		/** ゲーム全体の段階 */
		enum class ProgressPhase : uint8_t
		{
			Steal,			// 悪党が絵を盗む
			Develop,		// 写真の現像待ち
			BellRun,		// 写真を受け取った警備員が非常ベルへ走る
			Alarm,			// 警報が鳴る(一般客はパニックになって出口へ向かうのと同時に悪党も出口へ)
			Evacuate,		// みんな出口に避難
			Finish			// 結果
		};

		/** 結果 */
		enum class ProgressResult : uint8_t
		{
			None,			// 何もなし
			Win,			// パトカーが着いた
			Lose			// 悪党が2人とも脱出
		};



		/**
		 * @brief ゲーム全体の進行を管理
		 * @details 進行自体はキャラを見に行かない。InGameScene が「次へ進む条件」をラムダで登録する。
		 *          進行は条件が true かどうかだけを見るので、悪党や警備員などのクラスを知らなくて済む。
		 */
		class GameProgress : public Noncopyable
		{
		public:
			/** 次へ進む条件(true を返したら進む) */
			using Condition = std::function<bool()>;


		public:
			GameProgress();
			~GameProgress();

			/**
			 * @brief 初期化
			 * @param filePath Jsonパスを読む
			 * @details 登録した条件も消す(Initialize の後に AddTransition / SetLoseCondition を呼ぶ)
			 */
			void Initialize(const char* filePath);
			/**
			 * @brief 更新
			 * @param deltaTime 経過時間
			 * @details ポーズ中は呼ばない(呼ばなければ進行も止まる)
			 */
			void Update(const float deltaTime);


		public:
			/**
			 * @brief 次の段階へ進む条件を登録する
			 * @param from 今の段階
			 * @param to 次の段階
			 * @param condition 進む条件
			 * @details 同じフレームで 2 つの条件が合った時は、先に登録した方で進む。
			 *          時間で進む所(警報 → 避難、パトカーが着いたら勝ち)は進行の中で決めるので登録しない
			 */
			void AddTransition(const ProgressPhase from, const ProgressPhase to, const Condition& condition);
			/**
			 * @brief 負けの条件を登録する
			 * @param condition 負けの条件(悪党が2人とも外に出た、など)
			 * @details 結果が出る前なら、どの段階でも見る
			 */
			void SetLoseCondition(const Condition& condition) { m_loseCondition = condition; }


		public:
			/**
			 * @brief ゲーム進行を取得
			 * @return 今の段階
			 */
			ProgressPhase GetPhase() const { return m_phase; }
			/**
			 * @brief 結果を取得
			 * @return 結果(結果が出る前は None)
			 */
			ProgressResult GetResult() const { return m_result; }
			/**
			 * @brief このフレームで段階が変わったか
			 * @return 変わったフレームだけ true
			 * @details 非常ベルへ走らせるなど、段階に入った時に 1 回だけ始めることに使う
			 */
			bool IsPhaseStarted() const { return m_isPhaseStarted; }
			/**
			 * @brief パトカーがどれくらい近づいたか(パトカーのバーに使う)
			 * @return 0(警報が鳴った時) ~ 1(着いた)
			 */
			float GetPoliceRate() const;
			/**
			 * @brief 悪党の人数を取得
			 * @return 悪党の人数(Json の "thiefCount")
			 * @details 「2人とも盗み終わった」のような条件を、登録する側で書く時に使う
			 */
			int GetThiefCount() const { return m_thiefCount; }


		private:
			/**
			 * @brief 段階を変更
			 * @param phase ゲームの進行
			 */
			void ChangePhase(const ProgressPhase phase);
			/**
			 * @brief 結果を決めて、最後の段階にする
			 * @param result 結果
			 */
			void Finish(const ProgressResult result);


		private:
			/** 次の段階へ進む条件 1 つ分 */
			struct Transition
			{
				/** 今の段階 */
				ProgressPhase from;
				/** 次の段階 */
				ProgressPhase to;
				/** 進む条件 */
				Condition condition;
			};


		private:
			/** ゲーム進行 */
			ProgressPhase m_phase;
			/** リザルトに持ち越す段階 */
			ProgressResult m_result;
			/** このフレームで段階が変わったか */
			bool m_isPhaseStarted;
			/** 今の段階に入ってからの時間 */
			float m_phaseTimer;
			/** 警報が鳴ってからの時間(パトカーが着くまでを計測する) */
			float m_policeTimer;
			/** 悪党の人数 */
			int m_thiefCount;
			/** 警報が鳴ってからみんながパニックになっている時間 */
			float m_panicTime;
			/** 警報がなってからパトカーが着くまでの時間 */
			float m_policeArriveTime;
			/** 次の段階へ進む条件の一覧(登録した順に見る) */
			std::vector<Transition> m_transitionList;
			/** 負けの条件(登録していなければ空) */
			Condition m_loseCondition;
		};
	}
}
