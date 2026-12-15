/**
 * @file AlarmDebugWindow.cpp
 * @brief 警報の見た目(部屋の赤さ・回る光)の Debug 調整ウィンドウ
 */
#include "stdafx.h"
#include "AlarmDebugWindow.h"
#include "imgui.h"
#include "Source/Util/ParameterManager.h"
#include "Source/Stage/AlarmController.h"


namespace app
{
	namespace debug
	{
		void AlarmDebugWindow::Draw(stage::AlarmController& alarmController)
		{
#ifdef APP_ENABLE_PARAMETER_HOTRELOAD
			stage::AlarmController::Setting& setting = alarmController.GetSetting();

			ImGui::Begin("Alarm");

			// 悪党がいなくても鳴らす(見た目を調整する時に使う。一般客もパニックになる)
			bool isForced = alarmController.IsForced();
			if (ImGui::Checkbox("Force On (test)", &isForced)) alarmController.SetForced(isForced);
			ImGui::Text("Active : %s   Tint now : %.2f", alarmController.IsActive() ? "ON" : "OFF", alarmController.GetCurrentTint());

			// 部屋の赤さ(赤すぎると目が痛いので、ここで弱める)
			ImGui::SeparatorText("Room Tint");
			ImGui::ColorEdit3("Tint Color", &setting.tintColor.x);
			ImGui::SliderFloat("Tint Strength", &setting.tintStrength, 0.0f, 1.0f);
			ImGui::SliderFloat("Pulse Amount", &setting.pulseAmount, 0.0f, 1.0f);
			ImGui::SliderFloat("Pulse Speed (/s)", &setting.pulseSpeed, 0.0f, 4.0f);
			ImGui::SliderFloat("Fade Time (s)", &setting.fadeTime, 0.0f, 3.0f);
			ImGui::SliderFloat("Ring Time (s)", &setting.ringTime, 1.0f, 60.0f);

			// 回る赤い光
			ImGui::SeparatorText("Rotating Light");
			ImGui::DragFloat3("Light Color", &setting.lightColor.x, 0.05f, 0.0f, 10.0f);
			ImGui::SliderFloat("Light Range", &setting.lightRange, 100.0f, 5000.0f);
			ImGui::SliderFloat("Light Angle (deg)", &setting.lightAngle, 5.0f, 90.0f);
			ImGui::SliderFloat("Light Pitch (deg)", &setting.lightPitch, 0.0f, 90.0f);
			ImGui::SliderFloat("Rotate Speed (deg/s)", &setting.rotateSpeed, 0.0f, 1080.0f);
			ImGui::SliderFloat("Light Drop", &setting.lightDrop, 0.0f, 100.0f);

			// Alarm.json に書く(ランプの場所とコメントは残す)
			ImGui::Separator();
			if (ImGui::Button("Save")) m_saveResult = alarmController.SaveSetting() ? 1 : -1;
			if (m_saveResult != 0)
			{
				ImGui::SameLine();
				ImGui::Text(m_saveResult > 0 ? "Saved" : "Save failed");
			}

			ImGui::End();
#endif // APP_ENABLE_PARAMETER_HOTRELOAD
		}
	}
}