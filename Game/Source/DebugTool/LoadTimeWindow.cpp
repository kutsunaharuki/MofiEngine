/**
 * @file LoadTimeWindow.cpp
 * @brief 読み込みにかかった時間を区間ごとに計って、ImGui のウィンドウに表示する
 */
#include "stdafx.h"
#include "LoadTimeWindow.h"
#include "imgui.h"
#include <cstdio>
#include <mutex>


namespace app
{
	namespace debug
	{
		namespace
		{
			/** 1 行の文字の長さ(区間の名前 + 時間) */
			constexpr int LOAD_TIME_LINE_LENGTH = 128;


			/**
			 * @brief 内訳 1 つ分(名前ごとの合計)
			 */
			struct BreakdownItem
			{
				/** 内訳の名前 */
				std::string name;
				/** 合計の時間(秒) */
				double seconds;
				/** 通った回数 */
				int count;
			};

			/**
			 * @brief 内訳を貯めておく場所
			 * @details 読み込みのスレッドからも足すので、ロックと一緒に持つ
			 */
			struct BreakdownStore
			{
				/** 足す・取り出す時のロック */
				std::mutex mutex;
				/** 内訳の一覧(初めて出た順) */
				std::vector<BreakdownItem> itemList;
			};

			/** 内訳を貯めておく場所を取得(初めて呼んだ時に作る) */
			BreakdownStore& GetBreakdownStore()
			{
				static BreakdownStore store;
				return store;
			}
		}


		ScopedLoadTime::ScopedLoadTime(const char* name)
			: m_name(name)
			, m_beginTime(std::chrono::steady_clock::now())
		{}


		ScopedLoadTime::~ScopedLoadTime()
		{
			const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - m_beginTime).count();

			BreakdownStore& store = GetBreakdownStore();
			std::lock_guard<std::mutex> lock(store.mutex);
			// 同じ名前があれば足す
			for (BreakdownItem& item : store.itemList)
			{
				if (item.name == m_name)
				{
					item.seconds += seconds;
					++item.count;
					return;
				}
			}
			store.itemList.push_back(BreakdownItem{ m_name, seconds, 1 });
		}


		LoadTimeWindow::LoadTimeWindow()
			: m_title()
			, m_sectionList()
			, m_beginTime()
			, m_lastTime()
			, m_totalSeconds(0.0)
			, m_isMeasuring(false)
		{}


		LoadTimeWindow::~LoadTimeWindow()
		{}


		void LoadTimeWindow::Begin(const char* title)
		{
			m_title = title;
			m_sectionList.clear();
			m_breakdownList.clear();
			// 前の読み込みの内訳が残っていたら捨てる
			{
				BreakdownStore& store = GetBreakdownStore();
				std::lock_guard<std::mutex> lock(store.mutex);
				store.itemList.clear();
			}
			m_totalSeconds = 0.0;
			m_isMeasuring = true;
			m_beginTime = Clock::now();
			m_lastTime = m_beginTime;
		}


		void LoadTimeWindow::Mark(const char* name)
		{
			if (!m_isMeasuring) return;

			const Clock::time_point now = Clock::now();
			const double seconds = std::chrono::duration<double>(now - m_lastTime).count();
			m_sectionList.push_back(Section{ name, seconds });
			// 次の区間は、ここから数える
			m_lastTime = now;
		}


		void LoadTimeWindow::End()
		{
			if (!m_isMeasuring) return;

			// 最後の Mark から End までに何かあれば、それも区間として残す(計り漏れに気づけるように)
			const double restSeconds = std::chrono::duration<double>(Clock::now() - m_lastTime).count();
			if (!m_sectionList.empty() && restSeconds >= 0.001)
			{
				Mark("(rest)");
			}

			m_totalSeconds = std::chrono::duration<double>(m_lastTime - m_beginTime).count();
			m_isMeasuring = false;

			// 内訳を取り出す(名前の後ろに回数を付ける)
			{
				BreakdownStore& store = GetBreakdownStore();
				std::lock_guard<std::mutex> lock(store.mutex);
				for (const BreakdownItem& item : store.itemList)
				{
					m_breakdownList.push_back(Section{ item.name + " x" + std::to_string(item.count), item.seconds });
				}
				store.itemList.clear();
			}

			// Release ではウィンドウが出ないので、出力ウィンドウにも書く
			OutputDebugStringA(MakeReport().c_str());
		}


		void LoadTimeWindow::Draw()
		{
#ifdef K2_DEBUG
			if (m_sectionList.empty()) return;

			ImGui::Begin("Load Time");

			ImGui::Text("%s  total %.3f s", m_title.c_str(), m_totalSeconds);
			// Obsidian などに貼れるように、表を文字でコピーする
			ImGui::SameLine();
			if (ImGui::Button("Copy"))
			{
				ImGui::SetClipboardText(MakeReport().c_str());
			}
#ifdef _DEBUG
			ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "Debug build: slower than Release. Use Preview to compare.");
#endif

			if (ImGui::BeginTable("LoadTimeSections", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
			{
				ImGui::TableSetupColumn("Section");
				ImGui::TableSetupColumn("Seconds");
				ImGui::TableSetupColumn("Share");
				ImGui::TableHeadersRow();

				for (const Section& section : m_sectionList)
				{
					// 合計に対する割合(どこが重いかを一目で見る)
					const float share = m_totalSeconds > 0.0 ? static_cast<float>(section.seconds / m_totalSeconds) : 0.0f;

					ImGui::TableNextRow();
					ImGui::TableNextColumn();
					ImGui::TextUnformatted(section.name.c_str());
					ImGui::TableNextColumn();
					ImGui::Text("%.3f", section.seconds);
					ImGui::TableNextColumn();
					char label[16];
					std::snprintf(label, sizeof(label), "%.1f%%", share * 100.0f);
					ImGui::ProgressBar(share, ImVec2(-1.0f, 0.0f), label);
				}
				ImGui::EndTable();
			}

			// 内訳(上の区間の中の一部。何度も通る所の合計)
			if (!m_breakdownList.empty())
			{
				ImGui::Separator();
				ImGui::TextUnformatted("Breakdown (sum, inside the sections above)");
				if (ImGui::BeginTable("LoadTimeBreakdown", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
				{
					ImGui::TableSetupColumn("Item");
					ImGui::TableSetupColumn("Seconds");
					ImGui::TableHeadersRow();
					for (const Section& section : m_breakdownList)
					{
						ImGui::TableNextRow();
						ImGui::TableNextColumn();
						ImGui::TextUnformatted(section.name.c_str());
						ImGui::TableNextColumn();
						ImGui::Text("%.3f", section.seconds);
					}
					ImGui::EndTable();
				}
			}

			ImGui::End();
#endif
		}


		std::string LoadTimeWindow::MakeReport() const
		{
			std::string report = "[LoadTime] " + m_title + "\n";
			char line[LOAD_TIME_LINE_LENGTH];
			for (const Section& section : m_sectionList)
			{
				std::snprintf(line, sizeof(line), "  %-24s %8.3f s\n", section.name.c_str(), section.seconds);
				report += line;
			}
			std::snprintf(line, sizeof(line), "  %-24s %8.3f s\n", "total", m_totalSeconds);
			report += line;

			// 内訳(上の区間の中の一部なので、合計には入れない)
			if (!m_breakdownList.empty())
			{
				report += "  -- breakdown (sum) --\n";
				for (const Section& section : m_breakdownList)
				{
					std::snprintf(line, sizeof(line), "  %-32s %8.3f s\n", section.name.c_str(), section.seconds);
					report += line;
				}
			}
			return report;
		}
	}
}
