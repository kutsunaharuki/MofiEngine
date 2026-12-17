/**
 * @file DebugScene.cpp
 * @brief 素材(モデル・絵)の見た目を確かめるためのシーン
 *
 * 【決まり】確かめるだけの場所なので、確かめ終わったら何も残さない(くわしくは DebugScene.h)
 */
#include "stdafx.h"
#include "DebugScene.h"

#ifdef APP_ENABLE_PARAMETER_HOTRELOAD
#include "TitleScene.h"
#include "imgui.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>


namespace app
{
	namespace
	{
		/** モデルを探すフォルダ */
		constexpr const char* MODEL_DIRECTORY = "Assets/modelData";
		/** 絵を探すフォルダ */
		constexpr const char* SPRITE_DIRECTORY = "Assets/spriteData";
		/** 床のモデル(400 x 400。原点は角) */
		constexpr const char* FLOOR_MODEL_PATH = "Assets/modelData/Stage/SM_Floor_Flat03.tkm";
		/** 床のモデルの 1 辺 */
		constexpr float FLOOR_MODEL_SIZE = 400.0f;
		/** 床を広げる倍率 */
		constexpr float FLOOR_SCALE = 10.0f;

		/** タイトルに戻る時のフェードの時間(秒) */
		constexpr float FADE_TIME = 0.3f;
		/** 消した素材を、捨てるまで持っておくフレーム数 */
		constexpr int REMOVE_WAIT_FRAME = 3;

		/** 最初のカメラの横の向き(モデルの正面 +Z を、少しななめから見る) */
		constexpr float CAMERA_DEFAULT_YAW_DEG = 205.0f;
		/** 最初のカメラの縦の向き */
		constexpr float CAMERA_DEFAULT_PITCH_DEG = 20.0f;
		/** 最初のカメラの距離 */
		constexpr float CAMERA_DEFAULT_DISTANCE = 400.0f;
		/** 最初のカメラが見る高さ */
		constexpr float CAMERA_DEFAULT_HEIGHT = 60.0f;
		/** カメラの距離の一番近い所・遠い所 */
		constexpr float CAMERA_MIN_DISTANCE = 15.0f;
		constexpr float CAMERA_MAX_DISTANCE = 8000.0f;
		/** 真上・真下を向くと横の向きが決まらなくなるので、その手前で止める */
		constexpr float CAMERA_MAX_PITCH_DEG = 88.0f;
		/** カメラに映る一番近い所・遠い所 */
		constexpr float CAMERA_NEAR = 1.0f;
		constexpr float CAMERA_FAR = 20000.0f;
		/** マウスを 1 ピクセル動かした時に回る角度(度) */
		constexpr float CAMERA_ROTATE_SPEED = 0.3f;
		/** マウスを 1 ピクセル動かした時にずれる量(距離に掛ける) */
		constexpr float CAMERA_PAN_RATE = 0.001f;
		/** ホイール 1 つで距離に掛ける倍率 */
		constexpr float CAMERA_ZOOM_RATE = 0.88f;
		/** モデルの大きさの何倍の所から見るか */
		constexpr float CAMERA_FOCUS_RATE = 1.8f;


		/** 小さい文字にそろえる(大文字と小文字を区別しないで比べるため) */
		std::string ToLower(std::string text)
		{
			for (char& c : text)
			{
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			}
			return text;
		}


		/**
		 * @brief フォルダの中(中のフォルダも全部)から、決まった拡張子のファイルを集める
		 * @param directory フォルダ
		 * @param extension 拡張子(小文字。点も付ける)
		 * @return パスの一覧(名前の順)
		 */
		std::vector<std::string> CollectFile(const char* directory, const char* extension)
		{
			std::vector<std::string> pathList;
			// フォルダが無くても止まらないように、エラーは error_code で受ける
			std::error_code errorCode;
			std::filesystem::recursive_directory_iterator it(directory, errorCode);
			const std::filesystem::recursive_directory_iterator end;
			while (!errorCode && it != end)
			{
				if (it->is_regular_file(errorCode) && ToLower(it->path().extension().string()) == extension)
				{
					pathList.push_back(it->path().generic_string());
				}
				it.increment(errorCode);
			}
			std::sort(pathList.begin(), pathList.end());
			return pathList;
		}


		/**
		 * @brief dds の横と縦のピクセル数を読む
		 * @param path dds のパス
		 * @param width 横(読めた時だけ入る)
		 * @param height 縦(読めた時だけ入る)
		 * @return 読めたら true
		 */
		bool ReadDdsSize(const std::string& path, float& width, float& height)
		{
			// 先頭から 4 バイトごとに「"DDS "・ヘッダーの大きさ・フラグ・縦・横」の順に並んでいる
			constexpr uint32_t DDS_MAGIC = 0x20534444;
			uint32_t header[5] = {};
			std::ifstream file(path, std::ios::binary);
			if (!file.read(reinterpret_cast<char*>(header), sizeof(header))) return false;
			if (header[0] != DDS_MAGIC || header[3] == 0 || header[4] == 0) return false;

			height = static_cast<float>(header[3]);
			width = static_cast<float>(header[4]);
			return true;
		}


		/** 横と縦の向き(度)から、カメラの前の向きを作る */
		Vector3 MakeForward(const float yawDeg, const float pitchDeg)
		{
			const float yaw = Math::DegToRad(yawDeg);
			const float pitch = Math::DegToRad(pitchDeg);
			return Vector3(std::cos(pitch) * std::sin(yaw), -std::sin(pitch), std::cos(pitch) * std::cos(yaw));
		}
	}


	DebugScene::DebugScene()
		: m_isFloorVisible(true)
		, m_isSpriteList(false)
		, m_filter()
		, m_cameraTarget(0.0f, CAMERA_DEFAULT_HEIGHT, 0.0f)
		, m_cameraDistance(CAMERA_DEFAULT_DISTANCE)
		, m_cameraYawDeg(CAMERA_DEFAULT_YAW_DEG)
		, m_cameraPitchDeg(CAMERA_DEFAULT_PITCH_DEG)
		, m_isRequestTitle(false)
	{}


	DebugScene::~DebugScene()
	{
		// 出していた素材は、ここで全部消える(どこにも保存しない)
	}


	bool DebugScene::Start()
	{
		// ゲームと同じ明かりで見る(階ごとの影の範囲は、ステージが無いので作らない)
		m_lightController.Initialize(nullptr);
		m_lightController.Update();

		// 床(真ん中が原点に来るように、半分ずらす)
		const float halfSize = FLOOR_MODEL_SIZE * FLOOR_SCALE * 0.5f;
		m_floor = std::make_unique<ModelRender>();
		m_floor->Init(FLOOR_MODEL_PATH, nullptr, enModelUpAxisZ, 0, false, true);
		m_floor->SetTRS(Vector3(-halfSize, 0.0f, halfSize), Quaternion::Identity, Vector3(FLOOR_SCALE, 1.0f, FLOOR_SCALE));
		m_floor->Update();

		// ※ 素材はここで出さない(いつも空から始めて、画面の一覧から選ぶ)
		RefreshFileList();

		g_camera3D->SetNear(CAMERA_NEAR);
		g_camera3D->SetFar(CAMERA_FAR);
		UpdateCamera();
		return true;
	}


	void DebugScene::Update()
	{
		// GPU が使い終わった素材を捨てる
		for (RemovedItem& removed : m_removedList)
		{
			--removed.frameCount;
		}
		m_removedList.erase(
			std::remove_if(m_removedList.begin(), m_removedList.end(),
				[](const RemovedItem& removed) { return removed.frameCount <= 0; }),
			m_removedList.end());

		DrawWindow();
		UpdateCamera();
		m_lightController.Update();

		for (const std::unique_ptr<Item>& item : m_itemList)
		{
			const Vector3 scale(item->scale, item->scale, item->scale);
			if (item->model)
			{
				Quaternion rotation;
				rotation.SetRotationDegY(item->rotationYDeg);
				item->model->SetTRS(item->position, rotation, scale);
				item->model->Update();
			}
			if (item->sprite)
			{
				item->sprite->SetTRS(item->position, Quaternion::Identity, scale);
				item->sprite->SetMulColor(Vector4(1.0f, 1.0f, 1.0f, item->alpha));
				item->sprite->Update();
			}
		}

		// F2 でタイトルに戻る(文字を入力している時は戻らない)
		if (!ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F2, false))
		{
			m_isRequestTitle = true;
		}
	}


	void DebugScene::Render(RenderContext& rc)
	{
		if (m_isFloorVisible) m_floor->Draw(rc);

		for (const std::unique_ptr<Item>& item : m_itemList)
		{
			if (!item->isVisible) continue;
			if (item->model) item->model->Draw(rc);
			if (item->sprite) item->sprite->Draw(rc);
		}
	}


	bool DebugScene::RequestScene(uint32_t& id, float& waitTime)
	{
		if (!m_isRequestTitle) return false;

		id = TitleScene::ID();
		waitTime = FADE_TIME;
		return true;
	}


	void DebugScene::RefreshFileList()
	{
		m_modelPathList = CollectFile(MODEL_DIRECTORY, ".tkm");
		m_spritePathList = CollectFile(SPRITE_DIRECTORY, ".dds");
	}


	void DebugScene::AddModel(const std::string& path)
	{
		auto item = std::make_unique<Item>();
		item->path = path;
		item->model = std::make_unique<ModelRender>();
		item->model->Init(item->path.c_str());

		// 全部の頂点を囲む箱から、大きさと真ん中を出す
		// ※ tkm は Z が上なので、ゲームの向き(x, z, -y)に直す
		bool isFirst = true;
		Vector3 boxMin = Vector3::Zero;
		Vector3 boxMax = Vector3::Zero;
		for (const TkmFile::SMesh& mesh : item->model->GetModel().GetTkmFile().GetMeshParts())
		{
			for (const TkmFile::SVertex& vertex : mesh.vertexBuffer)
			{
				const Vector3 position(vertex.pos.x, vertex.pos.z, -vertex.pos.y);
				if (isFirst)
				{
					boxMin = position;
					boxMax = position;
					isFirst = false;
					continue;
				}
				for (int i = 0; i < 3; ++i)
				{
					boxMin.v[i] = (std::min)(boxMin.v[i], position.v[i]);
					boxMax.v[i] = (std::max)(boxMax.v[i], position.v[i]);
				}
			}
		}
		item->size = boxMax - boxMin;
		item->center = (boxMin + boxMax) * 0.5f;

		FocusCamera(*item);
		m_message = "Added : " + path;
		m_itemList.push_back(std::move(item));
	}


	void DebugScene::AddSprite(const std::string& path)
	{
		float width = 0.0f;
		float height = 0.0f;
		if (!ReadDdsSize(path, width, height))
		{
			m_message = "Cannot read : " + path;
			return;
		}

		auto item = std::make_unique<Item>();
		item->path = path;
		item->size = Vector3(width, height, 0.0f);
		item->sprite = std::make_unique<SpriteRender>();
		item->sprite->Init(item->path.c_str(), width, height);

		m_message = "Added : " + path;
		m_itemList.push_back(std::move(item));
	}


	void DebugScene::RemoveItem(const int index)
	{
		// 前のフレームの絵を GPU がまだ描いているかもしれないので、すぐには捨てない
		RemovedItem removed;
		removed.item = std::move(m_itemList[index]);
		removed.frameCount = REMOVE_WAIT_FRAME;
		m_removedList.push_back(std::move(removed));
		m_itemList.erase(m_itemList.begin() + index);
	}


	void DebugScene::FocusCamera(const Item& item)
	{
		Quaternion rotation;
		rotation.SetRotationDegY(item.rotationYDeg);
		Vector3 center = item.center * item.scale;
		rotation.Apply(center);

		m_cameraTarget = item.position + center;
		m_cameraDistance = item.size.Length() * item.scale * CAMERA_FOCUS_RATE;
	}


	void DebugScene::DrawWindow()
	{
		ImGui::SetNextWindowPos(ImVec2(20.0f, 60.0f), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(460.0f, 640.0f), ImGuiCond_FirstUseEver);
		if (ImGui::Begin("Debug Scene (F2 : Back to Title)"))
		{
			ImGui::TextWrapped("Check only. Nothing is saved. Everything is removed when you leave.");
			ImGui::TextDisabled("R-Drag : rotate / Wheel : zoom / M-Drag : pan");

			ImGui::Checkbox("Floor", &m_isFloorVisible);
			ImGui::SameLine();
			if (ImGui::Button("Remove All"))
			{
				while (!m_itemList.empty())
				{
					RemoveItem(static_cast<int>(m_itemList.size()) - 1);
				}
				m_message.clear();
			}
			ImGui::SameLine();
			if (ImGui::Button("Back to Title")) m_isRequestTitle = true;

			ImGui::Separator();
			DrawFileList();
			ImGui::Separator();
			DrawItemList();
		}
		ImGui::End();
	}


	void DebugScene::DrawFileList()
	{
		if (ImGui::RadioButton("Model (.tkm)", !m_isSpriteList)) m_isSpriteList = false;
		ImGui::SameLine();
		if (ImGui::RadioButton("Sprite (.dds)", m_isSpriteList)) m_isSpriteList = true;
		ImGui::SameLine();
		if (ImGui::Button("Refresh")) RefreshFileList();
		ImGui::InputText("Filter", m_filter, sizeof(m_filter));

		// 名前を押すと、すぐに出る
		const std::string filter = ToLower(m_filter);
		const std::vector<std::string>& pathList = m_isSpriteList ? m_spritePathList : m_modelPathList;
		const size_t directoryLength = std::string(m_isSpriteList ? SPRITE_DIRECTORY : MODEL_DIRECTORY).length() + 1;
		if (ImGui::BeginChild("FileList", ImVec2(0.0f, 220.0f), true))
		{
			for (const std::string& path : pathList)
			{
				if (!filter.empty() && ToLower(path).find(filter) == std::string::npos) continue;

				// 「Assets/modelData/」は全部同じなので、出さない
				if (ImGui::Selectable(path.c_str() + directoryLength))
				{
					if (m_isSpriteList) AddSprite(path);
					else                AddModel(path);
				}
			}
		}
		ImGui::EndChild();
		ImGui::TextWrapped("%s", m_message.c_str());
	}


	void DebugScene::DrawItemList()
	{
		ImGui::Text("Showing : %d", static_cast<int>(m_itemList.size()));

		int removeIndex = -1;
		for (int i = 0; i < static_cast<int>(m_itemList.size()); ++i)
		{
			Item& item = *m_itemList[i];
			ImGui::PushID(&item);
			ImGui::Checkbox("##Visible", &item.isVisible);
			ImGui::SameLine();
			const std::string fileName = item.path.substr(item.path.find_last_of('/') + 1);
			if (ImGui::CollapsingHeader(fileName.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
			{
				if (item.model)
				{
					ImGui::Text("Size : %.1f x %.1f x %.1f", item.size.x, item.size.y, item.size.z);
					ImGui::DragFloat3("Position", item.position.v, 0.5f);
					ImGui::DragFloat("Rotation Y", &item.rotationYDeg, 1.0f);
					ImGui::DragFloat("Scale", &item.scale, 0.01f, 0.01f, 100.0f);
					if (ImGui::Button("Look")) FocusCamera(item);
					ImGui::SameLine();
				}
				else
				{
					ImGui::Text("Size : %.0f x %.0f px", item.size.x, item.size.y);
					ImGui::DragFloat2("Position", item.position.v, 1.0f);
					ImGui::DragFloat("Scale", &item.scale, 0.01f, 0.01f, 100.0f);
					ImGui::SliderFloat("Alpha", &item.alpha, 0.0f, 1.0f);
				}
				if (ImGui::Button("Remove")) removeIndex = i;
			}
			ImGui::PopID();
		}

		// 一覧を回している間に消すと番号がずれるので、終わってから消す
		if (removeIndex >= 0) RemoveItem(removeIndex);
	}


	void DebugScene::UpdateCamera()
	{
		// ウィンドウの上でマウスを動かしている時は、カメラは動かさない
		const ImGuiIO& io = ImGui::GetIO();
		if (!io.WantCaptureMouse)
		{
			if (ImGui::IsMouseDown(ImGuiMouseButton_Right))
			{
				m_cameraYawDeg += io.MouseDelta.x * CAMERA_ROTATE_SPEED;
				m_cameraPitchDeg += io.MouseDelta.y * CAMERA_ROTATE_SPEED;
			}
			if (ImGui::IsMouseDown(ImGuiMouseButton_Middle))
			{
				// つかんだ所がマウスに付いてくるように、逆へ動かす
				const Vector3 right = MakeForward(m_cameraYawDeg + 90.0f, 0.0f);
				const Vector3 up = MakeForward(m_cameraYawDeg, m_cameraPitchDeg - 90.0f);
				const float panSpeed = m_cameraDistance * CAMERA_PAN_RATE;
				m_cameraTarget -= right * (io.MouseDelta.x * panSpeed);
				m_cameraTarget += up * (io.MouseDelta.y * panSpeed);
			}
			if (io.MouseWheel != 0.0f)
			{
				m_cameraDistance *= std::pow(CAMERA_ZOOM_RATE, io.MouseWheel);
			}
		}
		m_cameraPitchDeg = (std::max)(-CAMERA_MAX_PITCH_DEG, (std::min)(m_cameraPitchDeg, CAMERA_MAX_PITCH_DEG));
		m_cameraDistance = (std::max)(CAMERA_MIN_DISTANCE, (std::min)(m_cameraDistance, CAMERA_MAX_DISTANCE));

		g_camera3D->SetTarget(m_cameraTarget);
		g_camera3D->SetPosition(m_cameraTarget - MakeForward(m_cameraYawDeg, m_cameraPitchDeg) * m_cameraDistance);
		g_camera3D->Update();
	}
}
#endif // APP_ENABLE_PARAMETER_HOTRELOAD
