/**
 * @file WorldToImGui.h
 * @brief ワールドの位置を、ImGui の画面の座標にする(デバッグで 3D の線を描くのに使う)
 */
#pragma once
#include "imgui.h"
#include "Source/Util/ScreenPosition.h"


namespace app
{
	namespace debug
	{
		/**
		 * @brief ワールドの位置を、ImGui の画面の座標にする(ゲームのカメラで写す)
		 * @param worldPosition ワールドの位置
		 * @param out ImGui の画面の座標(左上が原点・下が +Y)
		 * @return カメラの後ろなら false(描かない)
		 */
		inline bool WorldToImGui(const Vector3& worldPosition, ImVec2& out)
		{
			/** 画面の半分(UI の座標は真ん中が原点なので、左上を原点にするときに足す) */
			constexpr float HALF = 0.5f;

			Vector2 uiPosition;
			if (!util::CalcScreenPosition(*g_camera3D, worldPosition, uiPosition)) return false;

			// ※ UI_SPACE_WIDTH は UINT(符号なし)なので、float にしてから割る
			const ImGuiIO& io = ImGui::GetIO();
			const float rateX = uiPosition.x / static_cast<float>(UI_SPACE_WIDTH) + HALF;
			const float rateY = HALF - uiPosition.y / static_cast<float>(UI_SPACE_HEIGHT);
			out = ImVec2(rateX * io.DisplaySize.x, rateY * io.DisplaySize.y);
			return true;
		}
	}
}
