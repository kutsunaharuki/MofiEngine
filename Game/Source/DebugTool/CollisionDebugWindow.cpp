/**
 * @file CollisionDebugWindow.cpp
 * @brief 選んだ置物だけ、当たり判定を線で描くデバッグ表示
 */
#include "stdafx.h"
#include "CollisionDebugWindow.h"
#include "imgui.h"
#include "Source/DebugTool/WorldToImGui.h"
#include "Source/Stage/Stage.h"
#include "Source/Actor/StageObject/StageObject.h"
#include <algorithm>
#include <string>


namespace app
{
	namespace debug
	{
		namespace
		{
			/** 1 フレームに描く線の最大(大きいメッシュを選んでも、固まらないように) */
			constexpr int MAX_LINE_COUNT = 200000;
			/** 線の太さ */
			constexpr float LINE_THICKNESS = 1.0f;
			/** 線の色(黄色) */
			const ImU32 LINE_COLOR = IM_COL32(255, 220, 60, 200);
			/** 一覧の高さ(ピクセル) */
			constexpr float LIST_HEIGHT = 300.0f;
			/** 線が多すぎる時の文字の色(赤) */
			const ImVec4 WARNING_COLOR = ImVec4(1.0f, 0.4f, 0.4f, 1.0f);


			/**
			 * @brief Bullet の当たり判定の線を、ImGui でゲームの画面に描く
			 * @details btCollisionWorld::debugDrawObject が、形に合わせて drawLine を呼ぶ
			 */
			class ImGuiLineDrawer final : public btIDebugDraw
			{
			public:
				explicit ImGuiLineDrawer(ImDrawList* drawList)
					: m_drawList(drawList)
					, m_lineCount(0)
				{}

				void drawLine(const btVector3& from, const btVector3& to, const btVector3& /*color*/) override
				{
					if (m_lineCount >= MAX_LINE_COUNT) return;
					++m_lineCount;

					// どちらかがカメラの後ろなら描かない(画面の外に変な線が出る)
					ImVec2 screenFrom;
					ImVec2 screenTo;
					if (!WorldToImGui(Vector3(from.x(), from.y(), from.z()), screenFrom)) return;
					if (!WorldToImGui(Vector3(to.x(), to.y(), to.z()), screenTo)) return;
					m_drawList->AddLine(screenFrom, screenTo, LINE_COLOR, LINE_THICKNESS);
				}
				void drawContactPoint(const btVector3&, const btVector3&, btScalar, int, const btVector3&) override {}
				void reportErrorWarning(const char*) override {}
				void draw3dText(const btVector3&, const char*) override {}
				void setDebugMode(int) override {}
				int getDebugMode() const override { return DBG_DrawWireframe; }

				/**
				 * @brief 描こうとした線の数
				 * @return 線の数(MAX_LINE_COUNT で止まる)
				 */
				int GetLineCount() const { return m_lineCount; }

			private:
				/** 描く先(ゲームの画面) */
				ImDrawList* m_drawList;
				/** 描こうとした線の数 */
				int m_lineCount;
			};
		}


		void CollisionDebugWindow::Draw(const stage::Stage& stage)
		{
#ifdef APP_ENABLE_PARAMETER_HOTRELOAD
			const int objectCount = stage.GetObjectCount();
			if (static_cast<int>(m_selectList.size()) < objectCount) m_selectList.resize(objectCount, false);

			ImGui::Begin("Collision");
			ImGui::InputText("Filter", m_filter, FILTER_SIZE);
			const std::string filter = m_filter;

			// 一覧に出ている物を、まとめて選ぶ・全部外す
			const bool isSelectShown = ImGui::Button("Select shown");
			ImGui::SameLine();
			if (ImGui::Button("Clear")) std::fill(m_selectList.begin(), m_selectList.end(), false);

			// 当たり判定がある置物の一覧(名前で絞りこむ)
			ImGui::BeginChild("CollisionList", ImVec2(0.0f, LIST_HEIGHT), true);
			for (int i = 0; i < objectCount; ++i)
			{
				const actor::StageObject* object = stage.GetStageObject(i);
				if (object == nullptr || object->GetCollisionObject() == nullptr) continue;
				if (!filter.empty() && object->GetName().find(filter) == std::string::npos) continue;

				if (isSelectShown) m_selectList[i] = true;
				bool isSelected = m_selectList[i];
				const Vector3& position = object->GetTransform().GetWorldPosition();
				ImGui::PushID(i);
				if (ImGui::Checkbox("##select", &isSelected)) m_selectList[i] = isSelected;
				ImGui::SameLine();
				ImGui::Text("%d: %s  (%.0f, %.0f, %.0f)", i, object->GetName().c_str(), position.x, position.y, position.z);
				ImGui::PopID();
			}
			ImGui::EndChild();

			// チェックを付けた物の当たり判定を、ゲームの画面に描く
			// ※ エンジンが持っている描き手を、この間だけ ImGui の描き手に入れかえる(終わったら戻す)
			btCollisionWorld* world = PhysicsWorld::GetInstance()->GetDynamicWorld();
			btIDebugDraw* prevDrawer = world->getDebugDrawer();
			ImGuiLineDrawer drawer(ImGui::GetBackgroundDrawList());
			world->setDebugDrawer(&drawer);
			int selectCount = 0;
			for (int i = 0; i < objectCount; ++i)
			{
				if (!m_selectList[i]) continue;
				const actor::StageObject* object = stage.GetStageObject(i);
				if (object == nullptr) continue;
				const btCollisionObject* collisionObject = object->GetCollisionObject();
				if (collisionObject == nullptr) continue;

				++selectCount;
				world->debugDrawObject(collisionObject->getWorldTransform(), collisionObject->getCollisionShape(), btVector3(1.0f, 1.0f, 0.0f));
			}
			world->setDebugDrawer(prevDrawer);

			ImGui::Text("Selected: %d  Lines: %d", selectCount, drawer.GetLineCount());
			if (drawer.GetLineCount() >= MAX_LINE_COUNT) ImGui::TextColored(WARNING_COLOR, "Too many lines. Some are not drawn.");
			ImGui::End();
#else
			// Release では何もしない(引数を使っていない警告を出さない)
			(void)stage;
#endif
		}
	}
}
