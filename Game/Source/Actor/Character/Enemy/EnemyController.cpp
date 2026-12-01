/**
 * @file EnemyController.cpp
 * @brief 敵の入力クラス
 */
#include "stdafx.h"
#include "EnemyController.h"
#include "EnemyBase.h"
#include "Source/Stage/Stage.h"
#include "Source/Stage/StageLayout.h"
#include "Source/Actor/StageObject/StageObject.h"


namespace app
{
	namespace actor
	{
		namespace
		{
			/** 美術品の名前の始まり(絵画と彫刻) */
			constexpr const char* ART_NAME_PREFIX_LIST[] =
			{
				"SM_Picture",       // 絵画(額付き・絵だけ)
				"SM_OvalPainting",  // 絵画(楕円の額)
				"SM_Hebe",          // 彫刻(ヘーベー像)
				"SM_Philosopher",   // 彫刻(哲学者の像)
			};
			/** 美術品から外す名前の始まり(SM_Picture で始まるが、作品の説明プレート) */
			constexpr const char* EXCLUDE_NAME_PREFIX = "SM_PictureLabel";
			/** ステージの構造が無い時の階(全部 1F 扱い) */
			constexpr int DEFAULT_FLOOR = 0;


			/**
			 * @brief 文字列が指定した文字で始まるか
			 * @param text 文字列
			 * @param prefix 始まりの文字
			 * @return 始まっていれば true
			 */
			bool StartsWith(const std::string& text, const char* prefix)
			{
				return text.rfind(prefix, 0) == 0;
			}
		}


		EnemyController::EnemyController()
			: m_layout(nullptr)
		{}


		EnemyController::~EnemyController()
		{}


		void EnemyController::Update()
		{
			for (EnemyEntry& entry : m_enemyList)
			{
				// 階が変わった時だけ渡し直す(渡し直すと、目的地モードが最初からやり直すため)
				const int floor = ToFloorIndex(entry.enemy->GetTransform().GetWorldPosition().y);
				if (floor != entry.floor)
				{
					ApplyTargetList(entry);
				}
			}
		}


		void EnemyController::RegisterEnemy(EnemyBase* enemy)
		{
			if (enemy == nullptr) return;

			m_enemyList.push_back({ enemy, 0 });
			ApplyTargetList(m_enemyList.back());
		}


		int EnemyController::CollectArtTargets(const stage::Stage& stage)
		{
			m_targetList.clear();

			for (int i = 0; i < stage.GetObjectCount(); ++i)
			{
				const StageObject* object = stage.GetStageObject(i);
				if (object == nullptr || !IsArt(object->GetName())) continue;

				// 行き先は囲む球の中心(モデルの原点が端にある物もあるため)
				// ※ 壁に掛かった絵は通れないマスにあるが、Pathfinder が一番近い通れるマスに置き換える
				// 階は箱の下の端で決める(中心だと、背の高い絵が上の階に入ってしまう)
				const int floor = ToFloorIndex(object->GetWorldAABBMin().y);
				m_targetList.push_back({ object->GetBoundingCenter(), floor });
			}

			ApplyAllTargetList();
			return static_cast<int>(m_targetList.size());
		}


		int EnemyController::CollectHidePoints(const stage::Stage& stage)
		{
			// 階は渡すときに位置の高さから求めるので、ここではそのまま保持
			m_hidePointList = stage.GetHidePointList();
			
			// 登録された敵に渡す
			ApplyAllTargetList();
			return static_cast<int>(m_hidePointList.size());
		}

		void EnemyController::AddTarget(const Vector3& position)
		{
			m_targetList.push_back({ position, ToFloorIndex(position.y) });
			ApplyAllTargetList();
		}


		void EnemyController::ClearTargets()
		{
			m_targetList.clear();
			ApplyAllTargetList();
		}


		std::vector<Vector3> EnemyController::MakeFloorTargetList(const int floor) const
		{
			std::vector<Vector3> floorTargetList;
			for (const ArtTarget& target : m_targetList)
			{
				if (target.floor != floor) continue;
				floorTargetList.push_back(target.position);
			}
			return floorTargetList;
		}


		std::vector<stage::HidePoint> EnemyController::MakeFloorHidePointList(const int floor) const
		{
			// 階ごとに分けるのではなく、渡すときに位置の高さから階を求める
			std::vector<stage::HidePoint> floorHidePointList;

			for (const stage::HidePoint& hidePoint : m_hidePointList)
			{
				if (ToFloorIndex(hidePoint.position.y) != floor) continue;
				floorHidePointList.push_back(hidePoint);
			}

			return floorHidePointList;
		}


		int EnemyController::ToFloorIndex(const float height) const
		{
			if (m_layout == nullptr || m_layout->GetFloorCount() == 0) return DEFAULT_FLOOR;
			return m_layout->FindFloorIndex(height);
		}


		EnemyBase* EnemyController::FindEnemy(const camera::IPhotoSubject* subject) const
		{
			if (subject == nullptr) return nullptr;

			for (const EnemyEntry& entry : m_enemyList)
			{
				if (entry.enemy == subject) return entry.enemy;
			}
			return nullptr;
		}


		EnemyBase* EnemyController::FindFoundEnemy() const
		{
			for (const EnemyEntry& entry : m_enemyList)
			{
				if (entry.enemy->IsFound()) return entry.enemy;
			}
			return nullptr;
		}


		void EnemyController::CollectPositions(std::vector<Vector3>& positionList) const
		{
			positionList.clear();
			for (const EnemyEntry& entry : m_enemyList)
			{
				positionList.push_back(entry.enemy->GetTransform().GetWorldPosition());
			}
		}


		void EnemyController::NotifyShutterSound(const Vector3& soundPosition, const EnemyBase* photographedEnemy)
		{
			for (EnemyEntry& entry : m_enemyList)
			{
				entry.enemy->HearShutterSound(soundPosition, entry.enemy == photographedEnemy);
			}
		}


		void EnemyController::NotifyLeanShot(const Vector3& pillarPosition)
		{
			for (EnemyEntry& entry : m_enemyList)
			{
				entry.enemy->NotifyLeanShot(pillarPosition);
			}
		}


		bool EnemyController::IsArt(const std::string& name)
		{
			if (StartsWith(name, EXCLUDE_NAME_PREFIX)) return false;

			for (const char* prefix : ART_NAME_PREFIX_LIST)
			{
				if (StartsWith(name, prefix)) return true;
			}
			return false;
		}


		void EnemyController::ApplyTargetList(EnemyEntry& entry)
		{
			// 一覧を渡し直すと、敵は次の美術品を選ぶところからやり直す
			entry.floor = ToFloorIndex(entry.enemy->GetTransform().GetWorldPosition().y);
			entry.enemy->SetTargetList(MakeFloorTargetList(entry.floor));
			entry.enemy->SetHidePointList(MakeFloorHidePointList(entry.floor));
		}


		void EnemyController::ApplyAllTargetList()
		{
			for (EnemyEntry& entry : m_enemyList)
			{
				ApplyTargetList(entry);
			}
		}
	}
}
