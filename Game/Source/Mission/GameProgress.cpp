/**
 * @file GameProgress.cpp
 * @brief ゲーム全体の進行を管理するクラス
 */
#include "stdafx.h"
#include "GameProgress.h"
#include "Source/Util/JsonConverter.h"
#include <algorithm>


namespace app
{
	namespace mission
	{
		namespace
		{
			/** 悪党の人数 */
			constexpr int DEFAULT_THIEF_COUNT = 2;
			/** パニックになる時間 */
			constexpr float DEFAULT_PANIC_TIME = 3.0f;
			/** パトカーが付くまでの時間 */
			constexpr float DEFAULT_POLICE_ARRIVE_TIME = 60.0f;
		}


		GameProgress::GameProgress()
			: m_phase(ProgressPhase::Steal)
			, m_result(ProgressResult::None)
			, m_isPhaseStarted(false)
			, m_phaseTimer(0.0f)
			, m_policeTimer(0.0f)
			, m_thiefCount(DEFAULT_THIEF_COUNT)
			, m_panicTime(DEFAULT_PANIC_TIME)
			, m_policeArriveTime(DEFAULT_POLICE_ARRIVE_TIME)
		{}


		GameProgress::~GameProgress()
		{}


		void GameProgress::Initialize(const char* filePath)
		{
			// Initialize が2回呼ばれても最初の段階から進められるように念のためもう一度設定
			m_phase = ProgressPhase::Steal;
			m_result = ProgressResult::None;
			m_phaseTimer = 0.0f;
			m_policeTimer = 0.0f;
			m_isPhaseStarted = false;
			// 条件は InGameScene が Initialize の後に登録し直す
			m_transitionList.clear();
			m_loseCondition = nullptr;

			nlohmann::json json;
			// 失敗したら読まない
			if (!util::JsonConverter::LoadFile(filePath, json)) return;

			m_thiefCount = util::JsonConverter::ToInt(json, "thiefCount", DEFAULT_THIEF_COUNT);
			m_panicTime = util::JsonConverter::ToFloat(json, "panicTime", DEFAULT_PANIC_TIME);
			m_policeArriveTime = util::JsonConverter::ToFloat(json, "policeArriveTime", DEFAULT_POLICE_ARRIVE_TIME);
		}


		void GameProgress::Update(const float deltaTime)
		{
			// 「段階が変わった」は 1 フレームだけ立てる(InGameScene が Update の後に見る)
			m_isPhaseStarted = false;
			// 結果が出た後は何もしない
			if (m_phase == ProgressPhase::Finish) return;

			m_phaseTimer += deltaTime;

			// 悪党が2人とも外に出たら負け(どの段階でも見る)
			if (m_loseCondition && m_loseCondition())
			{
				Finish(ProgressResult::Lose);
				return;
			}

			// 登録した条件を順に見て、合った物があれば次の段階へ(1 フレームに 1 回だけ進む)
			for (const Transition& transition : m_transitionList)
			{
				if (transition.from != m_phase) continue;
				if (!transition.condition || !transition.condition()) continue;

				ChangePhase(transition.to);
				return;
			}

			// 警報が鳴った後はパトカーが近づいてくる
			if (m_phase == ProgressPhase::Alarm || m_phase == ProgressPhase::Evacuate)
			{
				m_policeTimer += deltaTime;
			}

			// パニック時間が過ぎたら避難を始める
			if (m_phase == ProgressPhase::Alarm && m_phaseTimer >= m_panicTime)
			{
				ChangePhase(ProgressPhase::Evacuate);
			}

			// パトカーが着いたら勝利
			if (m_policeTimer >= m_policeArriveTime)
			{
				Finish(ProgressResult::Win);
			}
		}


		void GameProgress::AddTransition(const ProgressPhase from, const ProgressPhase to, const Condition& condition)
		{
			m_transitionList.push_back({ from, to, condition });
		}


		float GameProgress::GetPoliceRate() const
		{
			// 0 で割らないようにする
			if (m_policeArriveTime <= 0.0f) return 1.0f;
			return (std::min)(m_policeTimer / m_policeArriveTime, 1.0f);
		}


		void GameProgress::ChangePhase(const ProgressPhase phase)
		{
			// 段階の時間を数え直して、「段階が変わった」を立てる
			m_phase = phase;
			m_phaseTimer = 0.0f;
			m_isPhaseStarted = true;
		}


		void GameProgress::Finish(const ProgressResult result)
		{
			m_result = result;
			ChangePhase(ProgressPhase::Finish);
		}
	}
}
