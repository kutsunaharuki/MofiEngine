/**
 * @file HandCameraDebugWindow.cpp
 * @brief 主人公が手に持つカメラの位置・向き・大きさの Debug 調整ウィンドウ
 */
#include "stdafx.h"
#include "HandCameraDebugWindow.h"
#include "imgui.h"
#include "Source/Util/ParameterManager.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <regex>


namespace app
{
	namespace debug
	{
#ifdef APP_ENABLE_PARAMETER_HOTRELOAD
		namespace
		{
			/** 主人公のパラメーターの JSON(Boy.cpp の BOY_PARAMETER_PATH と同じ) */
			constexpr const char* BOY_PARAMETER_PATH = "Assets/parameter/Actor/Character/Boy/Boy.json";
			/** JSON の項目の名前 */
			constexpr const char* OFFSET_KEY = "cameraOffset";
			constexpr const char* ROTATION_KEY = "cameraRotation";
			constexpr const char* SCALE_KEY = "cameraScale";


			/**
			 * @brief Vector3 を JSON の文字にする
			 */
			std::string ToJsonText(const Vector3& value)
			{
				char text[96];
				std::snprintf(text, sizeof(text), "[%.2f, %.2f, %.2f]", value.x, value.y, value.z);
				return text;
			}


			/**
			 * @brief JSON の文字の中の、1 つの項目の値だけを書きかえる
			 * @param jsonText JSON の文字
			 * @param key 項目の名前
			 * @param valueText 新しい値の文字
			 * @return 書きかえられたら true(項目が無ければ false)
			 */
			bool ReplaceValue(std::string& jsonText, const char* key, const std::string& valueText)
			{
				// 「"名前" :」の後ろの、[ ] で囲んだ値か数字 1 つ
				const std::regex pattern("(\"" + std::string(key) + "\"\\s*:\\s*)(\\[[^\\]]*\\]|[-+0-9.eE]+)");
				std::smatch match;
				if (!std::regex_search(jsonText, match, pattern)) return false;

				jsonText.replace(match.position(2), match.length(2), valueText);
				return true;
			}


			/**
			 * @brief Boy.json に保存する
			 * @return 保存できたら true
			 * @details ParameterFile::Save は項目をアルファベット順に並べかえるので、説明のコメントが値から離れてしまう。
			 *          そのため、ファイルの文字のうち、カメラの 3 つの値だけを書きかえる
			 */
			bool SaveHandCamera(const Vector3& offset, const Vector3& rotation, const float scale)
			{
				// 改行の形を変えないように、バイナリで読み書きする
				std::ifstream input(BOY_PARAMETER_PATH, std::ios::binary);
				if (!input.is_open()) return false;
				std::string jsonText((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
				input.close();

				char scaleText[32];
				std::snprintf(scaleText, sizeof(scaleText), "%.4f", scale);

				if (!ReplaceValue(jsonText, OFFSET_KEY, ToJsonText(offset))) return false;
				if (!ReplaceValue(jsonText, ROTATION_KEY, ToJsonText(rotation))) return false;
				if (!ReplaceValue(jsonText, SCALE_KEY, scaleText)) return false;

				std::ofstream output(BOY_PARAMETER_PATH, std::ios::binary);
				if (!output.is_open()) return false;
				output << jsonText;
				output.close();
				return output.good();
			}
		}
#endif // APP_ENABLE_PARAMETER_HOTRELOAD


		void HandCameraDebugWindow::Draw()
		{
#ifdef APP_ENABLE_PARAMETER_HOTRELOAD
			// 同じパスなら、主人公が使っている物と同じファイルが返る
			util::ParameterFile* file = util::ParameterManager::GetInstance()->Load(BOY_PARAMETER_PATH);

			Vector3 offset = file->GetVector3(OFFSET_KEY, Vector3::Zero);
			Vector3 rotation = file->GetVector3(ROTATION_KEY, Vector3::Zero);
			float scale = file->GetFloat(SCALE_KEY, 1.0f);

			ImGui::Begin("Hand Camera");

			bool isChanged = false;
			// 主人公の向きで見たずれ(X: 右、Y: 上、Z: 前)
			ImGui::SeparatorText("Offset");
			isChanged |= ImGui::SliderFloat("Right (X)", &offset.x, -15.0f, 15.0f, "%.2f");
			isChanged |= ImGui::SliderFloat("Up (Y)", &offset.y, -15.0f, 15.0f, "%.2f");
			isChanged |= ImGui::SliderFloat("Front (Z)", &offset.z, -15.0f, 15.0f, "%.2f");

			// 主人公の向きに足す回転
			ImGui::SeparatorText("Rotation (deg)");
			isChanged |= ImGui::SliderFloat("Rotate X", &rotation.x, -180.0f, 180.0f, "%.1f");
			isChanged |= ImGui::SliderFloat("Rotate Y", &rotation.y, -180.0f, 180.0f, "%.1f");
			isChanged |= ImGui::SliderFloat("Rotate Z", &rotation.z, -180.0f, 180.0f, "%.1f");

			ImGui::SeparatorText("Scale");
			isChanged |= ImGui::SliderFloat("Scale", &scale, 0.005f, 0.1f, "%.4f");

			if (isChanged)
			{
				nlohmann::json& json = file->GetJson();
				json[OFFSET_KEY] = { offset.x, offset.y, offset.z };
				json[ROTATION_KEY] = { rotation.x, rotation.y, rotation.z };
				json[SCALE_KEY] = scale;
				// 主人公が、次に Get() を呼んだ時に読み直す
				file->MarkChanged();
				m_saveResult = 0;
			}

			ImGui::Separator();
			if (ImGui::Button("Save")) m_saveResult = SaveHandCamera(offset, rotation, scale) ? 1 : -1;
			ImGui::SameLine();
			if (ImGui::Button("Reload"))
			{
				file->Load();
				m_saveResult = 0;
			}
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
