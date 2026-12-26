/**
 * @file GuardSightDebugWindow.cpp
 * @brief 警備員の見ている範囲(扇形)のデバッグ表示
 */
#include "stdafx.h"
#include "GuardSightDebugWindow.h"
#include "imgui.h"
#include "Source/DebugTool/WorldToImGui.h"
#include "Source/Actor/Character/Guard/Guard.h"
#include "Source/Actor/Character/Guard/GuardController.h"
#include "Source/Actor/Character/Boy/Boy.h"
#include <vector>


namespace app
{
	namespace debug
	{
		namespace
		{
			/** 扇形を床から浮かせる高さ(床と重なってちらつかないように) */
			constexpr float SIGHT_LIFT = 2.0f;
			/** ふちの線の太さ */
			constexpr float SIGHT_EDGE_THICKNESS = 2.0f;
			/** 主人公が見えていない時の色(緑) */
			const ImU32 SIGHT_FILL_COLOR = IM_COL32(80, 255, 120, 60);
			const ImU32 SIGHT_EDGE_COLOR = IM_COL32(80, 255, 120, 220);
			/** 主人公が見えている時の色(赤) */
			const ImU32 SIGHT_FILL_SEEN_COLOR = IM_COL32(255, 60, 60, 80);
			const ImU32 SIGHT_EDGE_SEEN_COLOR = IM_COL32(255, 60, 60, 255);


			/**
			 * @brief 扇形を、ゲームの画面に塗る
			 * @param guard 警備員
			 * @param isSeen 主人公が見えているか(色を変える)
			 */
			void DrawSight(const actor::Guard& guard, const bool isSeen)
			{
				const std::vector<Vector3>& pointList = guard.GetSightPointList();
				if (pointList.size() < 2) return;

				ImDrawList* drawList = ImGui::GetBackgroundDrawList();
				const ImU32 fillColor = isSeen ? SIGHT_FILL_SEEN_COLOR : SIGHT_FILL_COLOR;
				const ImU32 edgeColor = isSeen ? SIGHT_EDGE_SEEN_COLOR : SIGHT_EDGE_COLOR;
				const Vector3 lift(0.0f, SIGHT_LIFT, 0.0f);

				// 足元(扇形のかなめ)
				ImVec2 origin;
				if (!WorldToImGui(guard.GetTransform().GetWorldPosition() + lift, origin)) return;

				// かなめと、となり合う 2 つの点で三角形を塗る(カメラの後ろの点があれば、その三角形は描かない)
				ImVec2 prev;
				bool isPrevVisible = WorldToImGui(pointList[0] + lift, prev);
				if (isPrevVisible) drawList->AddLine(origin, prev, edgeColor, SIGHT_EDGE_THICKNESS);
				for (size_t i = 1; i < pointList.size(); ++i)
				{
					ImVec2 current;
					const bool isVisible = WorldToImGui(pointList[i] + lift, current);
					if (isVisible && isPrevVisible)
					{
						drawList->AddTriangleFilled(origin, prev, current, fillColor);
						drawList->AddLine(prev, current, edgeColor, SIGHT_EDGE_THICKNESS);
					}
					prev = current;
					isPrevVisible = isVisible;
				}
				if (isPrevVisible) drawList->AddLine(origin, prev, edgeColor, SIGHT_EDGE_THICKNESS);
			}
		}


		void GuardSightDebugWindow::Draw(const actor::GuardController& guardController, const actor::Boy& boy)
		{
#ifdef APP_ENABLE_PARAMETER_HOTRELOAD
			ImGui::Begin("Guard Sight");
			ImGui::Checkbox("Draw sight", &m_isDrawSight);

			for (int i = 0; i < guardController.GetGuardCount(); ++i)
			{
				const actor::Guard* guard = guardController.GetGuard(i);
				if (guard == nullptr) continue;

				// 持ち場にいない(追いかけている・隠れている)警備員は、扇形を作っていない
				if (!guard->IsSightActive())
				{
					ImGui::TextDisabled("Guard %d : not watching", i);
					continue;
				}

				const bool isSeen = guard->IsInSight(boy);
				ImGui::Text("Guard %d : %s", i, isSeen ? "BOY IN SIGHT" : "-");
				if (m_isDrawSight) DrawSight(*guard, isSeen);
			}
			ImGui::End();
#else
			// Release では何もしない(引数を使っていない警告を出さない)
			(void)guardController;
			(void)boy;
#endif
		}
	}
}
