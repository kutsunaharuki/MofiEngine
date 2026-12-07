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
			, m_stolenCount(0)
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

			// 盗んだ悪党がいたらその絵を壁から消す
			// ※ 悪党の Update より先に呼ぶので、知らせを受け取るのは盗んだ次のフレーム
			for (EnemyEntry& entry : m_enemyList)
			{
				Vector3 stolenPosition;
				if (!entry.enemy->StolenTarget(stolenPosition)) continue;
				OnStolen(stolenPosition, entry.enemy);
			}
		}


		void EnemyController::RegisterEnemy(EnemyBase* enemy)
		{
			if (enemy == nullptr) return;

			m_enemyList.push_back({ enemy, 0 });
			ApplyTargetList(m_enemyList.back());
		}


		int EnemyController::CollectArtTargets(stage::Stage& stage)
		{
			m_targetList.clear();

			for (int i = 0; i < stage.GetObjectCount(); ++i)
			{
				// 置物に印をつけるために const は外す
				StageObject* object = stage.GetStageObject(i);
				if (object == nullptr || !IsArt(object->GetName())) continue;
				
				// もう盗まれた絵は行き先にしない(エディタで作り直した時の為に)
				if (object->IsStolen()) continue;

				// 行き先は囲む球の中心(モデルの原点が端にある物もあるため)
				// ※ 壁に掛かった絵は通れないマスにあるが、Pathfinder が一番近い通れるマスに置き換える
				// 階は箱の下の端で決める(中心だと、背の高い絵が上の階に入ってしまう)
				const int floor = ToFloorIndex(object->GetWorldAABBMin().y);
				m_targetList.push_back({ object->GetBoundingCenter(), floor, object, false });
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
			// デバッグで足した物は置物が無いので nullptr
			m_targetList.push_back({ position, ToFloorIndex(position.y), nullptr, false  });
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
				// 盗まれた絵は渡さない
				if (target.isStolen) continue;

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


		void EnemyController::OnStolen(const Vector3& position, const EnemyBase* thief)
		{
			// 一番近いまだ盗まれていない美術品を探す
			// ※ 悪党に渡した位置はコピーなので、ほぼ同じ値になる。距離の 2 乗が 1 以内なら同じ絵
			ArtTarget* stolenTarget = nullptr;
			float nearestDistanceSq = 1.0f;
			
			for (ArtTarget& target : m_targetList)
			{
				if (target.isStolen) continue;

				const float distanceSq = (target.position - position).LengthSq();
				if (distanceSq <= nearestDistanceSq)
				{
					nearestDistanceSq = distanceSq;
					stolenTarget = &target;
				}
			}
			// 見つからない(もう盗まれた・一覧を作り直した)なら何もしない
			if (stolenTarget == nullptr) return;

			// 置物を消す(描かなくなる)
			stolenTarget->isStolen = true;

			// デバッグで足した物は置物が無いので、印だけ付ける
			if (stolenTarget->object != nullptr) stolenTarget->object->SetIsStolen(true);
			// 盗まれた数を数える(あとで「盗まれた数で失敗」に使う)
			++m_stolenCount;

			// 他の悪党の一覧から外す(盗んだ本人は、見せ終わった時に自分で外す)
			for (EnemyEntry& entry : m_enemyList)
			{
				if (entry.enemy == thief) continue;
				entry.enemy->RemoveTarget(stolenTarget->position);
			}
		}
	}
}
