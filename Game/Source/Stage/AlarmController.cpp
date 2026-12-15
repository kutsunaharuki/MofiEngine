/**
 * @file AlarmController.cpp
 * @brief 警報(天井の赤いランプが光って回る・部屋を少し赤くする)
 */
#include "stdafx.h"
#include "AlarmController.h"
#include "Source/Util/JsonConverter.h"
#include "Source/Util/WorldTime.h"
#include "Source/Sound/SoundManager.h"
#include <algorithm>
#include <cmath>
#include <fstream>


namespace app
{
	namespace stage
	{
		namespace
		{
			/** 警報の設定のパス */
			constexpr const char* ALARM_PARAMETER_PATH = "Assets/parameter/Alarm/Alarm.json";
			/** 1 周(度) */
			constexpr float FULL_TURN_DEG = 360.0f;
			/** 1 周(ラジアン) */
			constexpr float FULL_TURN_RAD = 6.2831853f;
			/** JSON を保存する時の字下げ */
			constexpr int JSON_INDENT = 2;
			/** フェードの時間の最小(0 で割らないように) */
			constexpr float FADE_TIME_MIN = 0.01f;


			/** Vector3 を JSON の配列にする */
			nlohmann::json ToJsonArray(const Vector3& value)
			{
				return nlohmann::json::array({ value.x, value.y, value.z });
			}
		}


		AlarmController::AlarmController()
			: m_setting()
			, m_lampList()
			, m_isActive(false)
			, m_isForced(false)
			, m_yawDeg(0.0f)
			, m_fadeRate(0.0f)
			, m_pulseTime(0.0f)
			, m_currentTint(0.0f)
		{}


		AlarmController::~AlarmController()
		{
			// SceneLight は 1 つだけで、シーンが変わっても残るので、光を消しておく
			// ※ 環境光とディレクションライトの色は、次のシーンの LightController が入れ直す
			SceneLight::GetInstance().GetLightCB().numPointLights = 0;
			// 鳴ったままシーンが終わっても、警報の音が残らないように止める
			if (sound::SoundManager* soundManager = sound::SoundManager::GetInstance())
			{
				soundManager->StopLoop(sound::EnSoundType::SE, sound::se::ALARM);
			}
		}


		void AlarmController::Initialize()
		{
			m_lampList.clear();

			// 警報の音を先に読み込んでおく(鳴った瞬間に読み込んで止まらないように)
			if (sound::SoundManager* soundManager = sound::SoundManager::GetInstance())
			{
				soundManager->Load(sound::se::ALARM);
			}

			nlohmann::json json;
			if (!util::JsonConverter::LoadFile(ALARM_PARAMETER_PATH, json)) return;

			ReadSetting(json);

			if (!json.contains("lamps") || !json["lamps"].is_array()) return;

			for (const nlohmann::json& item : json["lamps"])
			{
				// 光はエンジンの都合で 4 つまでなので、ランプもそれ以上は置かない
				if (static_cast<int>(m_lampList.size()) >= SceneLight::LightCB::MAX_POINT_LIGHTS) break;

				Lamp lamp;
				lamp.position = util::JsonConverter::ToVector3(item, "position");
				lamp.modelRender = std::make_unique<ModelRender>();
				// 天井に付いた小さい物なので、影は落とさない
				lamp.modelRender->Init(m_setting.lampModel.c_str(), nullptr, enModelUpAxisZ, 0, false, true);
				lamp.modelRender->SetPosition(lamp.position);
				lamp.modelRender->SetScale(Vector3(m_setting.lampScale, m_setting.lampScale, m_setting.lampScale));
				lamp.modelRender->Update();
				m_lampList.push_back(std::move(lamp));
			}
		}


		void AlarmController::ReadSetting(const nlohmann::json& json)
		{
			m_setting.lampModel = util::JsonConverter::ToString(json, "lampModel", m_setting.lampModel);
			m_setting.lampScale = util::JsonConverter::ToFloat(json, "lampScale", m_setting.lampScale);
			m_setting.lightColor = util::JsonConverter::ToVector3(json, "lightColor", m_setting.lightColor);
			m_setting.lightRange = util::JsonConverter::ToFloat(json, "lightRange", m_setting.lightRange);
			m_setting.lightAngle = util::JsonConverter::ToFloat(json, "lightAngle", m_setting.lightAngle);
			m_setting.lightPitch = util::JsonConverter::ToFloat(json, "lightPitch", m_setting.lightPitch);
			m_setting.rotateSpeed = util::JsonConverter::ToFloat(json, "rotateSpeed", m_setting.rotateSpeed);
			m_setting.lightDrop = util::JsonConverter::ToFloat(json, "lightDrop", m_setting.lightDrop);
			m_setting.tintColor = util::JsonConverter::ToVector3(json, "tintColor", m_setting.tintColor);
			m_setting.tintStrength = util::JsonConverter::ToFloat(json, "tintStrength", m_setting.tintStrength);
			m_setting.pulseAmount = util::JsonConverter::ToFloat(json, "pulseAmount", m_setting.pulseAmount);
			m_setting.pulseSpeed = util::JsonConverter::ToFloat(json, "pulseSpeed", m_setting.pulseSpeed);
			m_setting.fadeTime = util::JsonConverter::ToFloat(json, "fadeTime", m_setting.fadeTime);
			m_setting.ringTime = util::JsonConverter::ToFloat(json, "ringTime", m_setting.ringTime);
		}


		bool AlarmController::SaveSetting()
		{
			// ランプの場所やコメントを残すため、今のファイルを読んで、値だけ書き換える
			nlohmann::json json;
			if (!util::JsonConverter::LoadFile(ALARM_PARAMETER_PATH, json)) json = nlohmann::json::object();

			json["lightColor"] = ToJsonArray(m_setting.lightColor);
			json["lightRange"] = m_setting.lightRange;
			json["lightAngle"] = m_setting.lightAngle;
			json["lightPitch"] = m_setting.lightPitch;
			json["rotateSpeed"] = m_setting.rotateSpeed;
			json["lightDrop"] = m_setting.lightDrop;
			json["tintColor"] = ToJsonArray(m_setting.tintColor);
			json["tintStrength"] = m_setting.tintStrength;
			json["pulseAmount"] = m_setting.pulseAmount;
			json["pulseSpeed"] = m_setting.pulseSpeed;
			json["fadeTime"] = m_setting.fadeTime;
			json["ringTime"] = m_setting.ringTime;

			std::ofstream file(ALARM_PARAMETER_PATH);
			if (!file.is_open()) return false;
			file << json.dump(JSON_INDENT) << std::endl;
			return true;
		}


		void AlarmController::SetActive(const bool isActive)
		{
			if (m_isActive == isActive) return;
			m_isActive = isActive;
			// 鳴り始めは、いつも同じ向き・同じ明るさから始める
			if (m_isActive)
			{
				m_yawDeg = 0.0f;
				m_pulseTime = 0.0f;
			}

			// 警報の音: 鳴っている間はループで鳴らし続け、止まったら止める
			sound::SoundManager* soundManager = sound::SoundManager::GetInstance();
			if (soundManager == nullptr) return;
			if (m_isActive) soundManager->PlayLoop(sound::EnSoundType::SE, sound::se::ALARM);
			else soundManager->StopLoop(sound::EnSoundType::SE, sound::se::ALARM);
		}


		void AlarmController::Update()
		{
			const float deltaTime = util::WorldTime::GetDeltaTime();
			if (m_isActive)
			{
				// Y 軸で回す(1 周したら戻して、角度が大きくなりすぎないようにする)
				m_yawDeg += m_setting.rotateSpeed * deltaTime;
				m_yawDeg = std::fmod(m_yawDeg, FULL_TURN_DEG);
			}
			ApplyLights();
			ApplyTint(deltaTime);
		}


		void AlarmController::Render(RenderContext& rc)
		{
			for (Lamp& lamp : m_lampList)
			{
				lamp.modelRender->Draw(rc);
			}
		}


		void AlarmController::ApplyLights()
		{
			SceneLight::LightCB& lightCB = SceneLight::GetInstance().GetLightCB();
			if (!m_isActive)
			{
				lightCB.numPointLights = 0;
				return;
			}

			const int count = static_cast<int>(m_lampList.size());
			const float pitch = Math::DegToRad(m_setting.lightPitch);
			for (int i = 0; i < count; i++)
			{
				// ランプごとに向きをずらす(全部が同じ方向を照らすと、回っているのが分かりにくい)
				const float yaw = Math::DegToRad(m_yawDeg + FULL_TURN_DEG * i / count);

				SceneLight::PTLight& light = lightCB.ptLights[i];
				light.ptPosition = m_lampList[i].position;
				light.ptPosition.y -= m_setting.lightDrop;
				light.ptRange = m_setting.lightRange;
				light.ptColor = m_setting.lightColor;
				light.ptDirection = Vector3(
					std::cos(pitch) * std::sin(yaw),
					-std::sin(pitch),
					std::cos(pitch) * std::cos(yaw));
				light.ptAngle = m_setting.lightAngle;
			}
			lightCB.numPointLights = count;
		}


		void AlarmController::ApplyTint(const float deltaTime)
		{
			// 鳴っている間は 1 へ、止まったら 0 へ、fadeTime かけて近づける(急に赤くならないように)
			const float fadeStep = deltaTime / (std::max)(m_setting.fadeTime, FADE_TIME_MIN);
			if (m_isActive) m_fadeRate = (std::min)(m_fadeRate + fadeStep, 1.0f);
			else m_fadeRate = (std::max)(m_fadeRate - fadeStep, 0.0f);

			if (m_fadeRate <= 0.0f)
			{
				m_currentTint = 0.0f;
				return;
			}

			// 明滅: 強さを 1 ~ (1 - pulseAmount) の間で、なめらかに行き来させる
			m_pulseTime += deltaTime;
			const float wave = 0.5f + 0.5f * std::cos(m_pulseTime * m_setting.pulseSpeed * FULL_TURN_RAD);
			const float pulseAmount = TClamp<float>::Clamp(m_setting.pulseAmount, 0.0f, 1.0f);
			const float pulse = 1.0f - pulseAmount * (1.0f - wave);

			m_currentTint = TClamp<float>::Clamp(m_setting.tintStrength, 0.0f, 1.0f) * m_fadeRate * pulse;

			// 1(元のまま) と tintColor の間を、今の赤さで混ぜた色を掛ける
			Vector3 factor;
			factor.Lerp(m_currentTint, Vector3::One, m_setting.tintColor);

			SceneLight::LightCB& lightCB = SceneLight::GetInstance().GetLightCB();
			lightCB.ambientLight.ambient.x *= factor.x;
			lightCB.ambientLight.ambient.y *= factor.y;
			lightCB.ambientLight.ambient.z *= factor.z;
			lightCB.directionLight.color.x *= factor.x;
			lightCB.directionLight.color.y *= factor.y;
			lightCB.directionLight.color.z *= factor.z;
		}
	}
}
