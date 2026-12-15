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
#include "Source/Actor/Character/Guard/GuardController.h"
#include <cfloat>


namespace app
{
	namespace actor
	{
		namespace
		{
			/** 美術品の名前の始まり(絵画と彫刻と宝石) */
			constexpr const char* ART_NAME_PREFIX_LIST[] =
			{
				"SM_Picture",       // 絵画(額付き・絵だけ)
				"SM_OvalPainting",  // 絵画(楕円の額)
				"SM_Hebe",          // 彫刻(ヘーベー像)
				"SM_Philosopher",   // 彫刻(哲学者の像)
				"JewelGem",         // 宝石(ケースの JewelCase は盗まれず、その場に残る)
			};
			/** 美術品から外す名前の始まり(SM_Picture で始まるが、作品の説明プレート) */
			constexpr const char* EXCLUDE_NAME_PREFIX = "SM_PictureLabel";
			/**
			 * 絵を持った悪党が、警備員に近づいたら捕まるか
			 * ※ 盗んだ絵はすぐしまうので、今は捕まえない(あとで「証拠があれば捕まえられる」ようにする時に true にする)
			 */
			constexpr bool IS_GUARD_CATCH_ENABLED = false;
			/** ステージの構造が無い時の階(全部 1F 扱い) */
			constexpr int DEFAULT_FLOOR = 0;
			/** 額縁の名前の始まり */
			constexpr const char* FRAME_NAME_PREFIX = "SM_Frame";
			/** 額縁から外す名前の始まり(SM_Frame で始まるが、額縁を吊るすひも。壁に残す) */
			constexpr const char* EXCLUDE_FRAME_NAME_PREFIX = "SM_FramesCord";
			/**
			 * 盗める高さ(床から、美術品のまとまりの真ん中まで)。これより高い所の絵は狙わない
			 * ※ 下の段の絵は 200 〜 320 くらい、上の段の絵は 420 くらい
			 */
			constexpr float MAX_STEAL_HEIGHT = 360.0f;
			/** 同じまとまりとみなす距離: 片方の箱の真ん中が、もう片方の箱をこれだけ広げた中にあれば同じ美術品 */
			constexpr float SAME_ART_MARGIN = 40.0f;


			/**
			 * @brief 置物の箱の真ん中
			 */
			Vector3 CalcBoxCenter(const StageObject& object)
			{
				Vector3 center = object.GetWorldAABBMin() + object.GetWorldAABBMax();
				center.Scale(0.5f);
				return center;
			}


			/**
			 * @brief 点が、箱を広げた中にあるか
			 * @param point 点
			 * @param object 箱を持つ置物
			 * @param margin 広げる量
			 * @return 中にあれば true
			 */
			bool IsInsideBox(const Vector3& point, const StageObject& object, const float margin)
			{
				const Vector3& boxMin = object.GetWorldAABBMin();
				const Vector3& boxMax = object.GetWorldAABBMax();
				return point.x >= boxMin.x - margin && point.x <= boxMax.x + margin
					&& point.y >= boxMin.y - margin && point.y <= boxMax.y + margin
					&& point.z >= boxMin.z - margin && point.z <= boxMax.z + margin;
			}


			/**
			 * @brief 2 つの置物が同じ美術品か(絵と額縁など、重なっている)
			 * @return 同じ美術品なら true
			 */
			bool IsSameArt(const StageObject& a, const StageObject& b)
			{
				return IsInsideBox(CalcBoxCenter(a), b, SAME_ART_MARGIN)
					|| IsInsideBox(CalcBoxCenter(b), a, SAME_ART_MARGIN);
			}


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
			, m_guardController(nullptr)
			, m_stolenCount(0)
			, m_escapedCount(0)
			, m_caughtCount(0)
		{}


		EnemyController::~EnemyController()
		{}


		bool EnemyController::IsAnyHoldingArt() const
		{
			for (const EnemyEntry& entry : m_enemyList)
			{
				if (entry.enemy != nullptr && entry.enemy->IsHoldingArt()) return true;
			}
			return false;
		}


		void EnemyController::SetAlarm(const bool isAlarm)
		{
			for (EnemyEntry& entry : m_enemyList)
			{
				if (entry.enemy != nullptr) entry.enemy->SetAlarm(isAlarm);
			}
		}


		void EnemyController::GiveUpChase()
		{
			for (EnemyEntry& entry : m_enemyList)
			{
				if (entry.enemy != nullptr) entry.enemy->GiveUpChase();
			}
		}


		void EnemyController::SetStealAllowed(const bool isAllowed)
		{
			for (EnemyEntry& entry : m_enemyList)
			{
				if (entry.enemy != nullptr) entry.enemy->SetStealAllowed(isAllowed);
			}
		}


		void EnemyController::SetStealAllowed(const EnemyBase::EnemyType type, const bool isAllowed)
		{
			for (EnemyEntry& entry : m_enemyList)
			{
				if (entry.enemy == nullptr || entry.enemy->GetEnemyType() != type) continue;
				entry.enemy->SetStealAllowed(isAllowed);
			}
		}


		EnemyBase* EnemyController::FindEnemyByType(const EnemyBase::EnemyType type) const
		{
			for (const EnemyEntry& entry : m_enemyList)
			{
				if (entry.enemy != nullptr && entry.enemy->GetEnemyType() == type) return entry.enemy;
			}
			return nullptr;
		}


		void EnemyController::Capture(EnemyBase* enemy)
		{
			if (enemy == nullptr || enemy->IsCaptured()) return;

			for (EnemyEntry& entry : m_enemyList)
			{
				if (entry.enemy != enemy) continue;

				// 持っていた絵を覚えてから、その場で止まらせる(手から離れる)
				StealTarget heldTarget;
				const bool hasHeld = enemy->GetHeldTarget(heldTarget);
				enemy->SetCaptured();
				++m_caughtCount;
				if (hasHeld) ReturnArt(entry, heldTarget);
				return;
			}
		}


		void EnemyController::Arrest(EnemyBase* enemy)
		{
			if (enemy == nullptr || enemy->IsArrested()) return;

			Capture(enemy);
			enemy->SetArrested();
		}


		void EnemyController::CollectHoldingArtPositions(std::vector<Vector3>& outPositionList) const
		{
			outPositionList.clear();
			for (const EnemyEntry& entry : m_enemyList)
			{
				if (entry.enemy == nullptr || !entry.enemy->IsHoldingArt()) continue;
				outPositionList.push_back(entry.enemy->GetTransform().GetWorldPosition());
			}
		}


		void EnemyController::Update()
		{
			for (EnemyEntry& entry : m_enemyList)
			{
				// 捕まった悪党は床の下にいるので、階を見ない
				if (entry.enemy->IsArrested()) continue;

				// 階が変わった時だけ渡し直す(渡し直すと、目的地モードが最初からやり直すため)
				const int floor = ToFloorIndex(entry.enemy->GetTransform().GetWorldPosition().y);
				if (floor != entry.floor)
				{
					ApplyTargetList(entry);
				}
			}

			// 警備員の位置を渡す(盗んだ後に、警備員から遠い所へ逃げるのに使う)
			m_guardPositionList.clear();
			if (m_guardController != nullptr) m_guardController->AppendPositions(m_guardPositionList);
			for (EnemyEntry& entry : m_enemyList)
			{
				entry.enemy->SetGuardPositionList(m_guardPositionList);
			}

			// 盗んだ悪党がいたらその絵を壁から消す
			// ※ 悪党の Update より先に呼ぶので、知らせを受け取るのは盗んだ次のフレーム
			for (EnemyEntry& entry : m_enemyList)
			{
				Vector3 stolenPosition;
				if (!entry.enemy->StolenTarget(stolenPosition)) continue;
				OnStolen(stolenPosition, entry.enemy);
			}

			// 非常口まで運び出した悪党がいたら、持ち出された数を数える(悪党はそのまま次の絵を盗みに戻る)
			for (EnemyEntry& entry : m_enemyList)
			{
				m_escapedCount += entry.enemy->EscapedWithArt();
			}

			// 絵を持った悪党が警備員に近づいたら捕まる(絵は壁に戻り、同じ種類の新しい悪党が非常口から出てくる)
			// ※ 今は捕まえない(IS_GUARD_CATCH_ENABLED)
			if (IS_GUARD_CATCH_ENABLED && m_guardController != nullptr)
			{
				for (EnemyEntry& entry : m_enemyList)
				{
					if (!entry.enemy->IsHoldingArt()) continue;
					if (!m_guardController->CanCatch(entry.enemy->GetTransform().GetWorldPosition())) continue;
					OnCaught(entry);
				}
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

			// 1. 美術品と額縁を集める(置物に印をつけるために const は外す)
			std::vector<StageObject*> partList;
			std::vector<bool> isArtList;
			for (int i = 0; i < stage.GetObjectCount(); ++i)
			{
				StageObject* object = stage.GetStageObject(i);
				if (object == nullptr) continue;
				// もう盗まれた物は行き先にしない(エディタで作り直した時の為に)
				if (object->IsStolen()) continue;

				const bool isArt = IsArt(object->GetName());
				if (!isArt && !IsFrame(object->GetName())) continue;
				partList.push_back(object);
				isArtList.push_back(isArt);
			}

			// 2. 重なっている物を 1 つのまとまりにする(絵と額縁、額付きの絵の額と中身)
			//    groupNo[i] = i 番目の置物が入っているまとまりの番号
			//    ※ ステージを読んだ時に 1 回だけなので、全部の組み合わせを調べても軽い
			const int partCount = static_cast<int>(partList.size());
			std::vector<int> groupNo(partCount);
			for (int i = 0; i < partCount; ++i) groupNo[i] = i;
			for (int i = 0; i < partCount; ++i)
			{
				for (int j = i + 1; j < partCount; ++j)
				{
					if (groupNo[i] == groupNo[j]) continue;
					if (!IsSameArt(*partList[i], *partList[j])) continue;

					// j のまとまりを、i のまとまりにまとめる
					const int from = groupNo[j];
					const int to = groupNo[i];
					for (int& no : groupNo)
					{
						if (no == from) no = to;
					}
				}
			}

			// 3. まとまりごとに、行き先を作る
			for (int group = 0; group < partCount; ++group)
			{
				ArtTarget target;
				target.isStolen = false;
				bool hasArt = false;
				Vector3 boxMin(FLT_MAX, FLT_MAX, FLT_MAX);
				Vector3 boxMax(-FLT_MAX, -FLT_MAX, -FLT_MAX);
				for (int i = 0; i < partCount; ++i)
				{
					if (groupNo[i] != group) continue;
					target.partList.push_back(partList[i]);
					hasArt = hasArt || isArtList[i];
					boxMin.Min(partList[i]->GetWorldAABBMin());
					boxMax.Max(partList[i]->GetWorldAABBMax());
				}
				// 額縁だけ(中の絵が無い)は狙わない
				if (!hasArt) continue;

				// 行き先はまとまりの箱の真ん中(モデルの原点が端にある物もあるため)
				// ※ 壁に掛かった絵は通れないマスにあるが、悪党は絵の前の、少し離れた所に立つ(EnemyDestinationMode)
				target.position = boxMin + boxMax;
				target.position.Scale(0.5f);
				target.halfSize = boxMax - boxMin;
				target.halfSize.Scale(0.5f);
				// 階は箱の下の端で決める(中心だと、背の高い絵が上の階に入ってしまう)
				target.floor = ToFloorIndex(boxMin.y);

				// 手が届かない高い所の絵は狙わない(届いていないのに無くなると、おかしく見える)
				if (ToHeightFromFloor(target.position.y, target.floor) > MAX_STEAL_HEIGHT) continue;

				m_targetList.push_back(target);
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
			m_targetList.push_back({ position, Vector3::Zero, ToFloorIndex(position.y), {}, false });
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


		std::vector<StealTarget> EnemyController::MakeFloorStealTargetList(const int floor) const
		{
			std::vector<StealTarget> floorTargetList;
			for (const ArtTarget& target : m_targetList)
			{
				if (target.floor != floor) continue;
				// 盗まれた絵は渡さない
				if (target.isStolen) continue;

				floorTargetList.push_back({ target.position, target.halfSize });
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
				// 捕まった悪党は、もう館の中にいない
				if (entry.enemy->IsArrested()) continue;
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


		bool EnemyController::IsFrame(const std::string& name)
		{
			if (StartsWith(name, EXCLUDE_FRAME_NAME_PREFIX)) return false;
			return StartsWith(name, FRAME_NAME_PREFIX);
		}


		float EnemyController::ToHeightFromFloor(const float height, const int floor) const
		{
			if (m_layout == nullptr || floor < 0 || floor >= m_layout->GetFloorCount()) return height;
			return height - m_layout->GetFloor(floor).height;
		}


		void EnemyController::ApplyTargetList(EnemyEntry& entry)
		{
			// 一覧を渡し直すと、敵は次の美術品を選ぶところからやり直す
			entry.floor = ToFloorIndex(entry.enemy->GetTransform().GetWorldPosition().y);
			entry.enemy->SetTargetList(MakeFloorStealTargetList(entry.floor));
			entry.enemy->SetHidePointList(MakeFloorHidePointList(entry.floor));
		}


		void EnemyController::ApplyAllTargetList()
		{
			for (EnemyEntry& entry : m_enemyList)
			{
				ApplyTargetList(entry);
			}
		}


		void EnemyController::OnCaught(EnemyEntry& entry)
		{
			// 持っていた絵を覚えてから、悪党を出直させる(手から離れる)
			StealTarget heldTarget;
			const bool hasHeld = entry.enemy->GetHeldTarget(heldTarget);
			entry.enemy->Respawn();
			++m_caughtCount;
			if (hasHeld) ReturnArt(entry, heldTarget);

			// 出直した悪党には、今の一覧を渡し直す(戻した絵も入る)
			ApplyTargetList(entry);
		}


		void EnemyController::ReturnArt(const EnemyEntry& entry, const StealTarget& heldTarget)
		{
			// 取り戻した絵を壁に戻す(また盗まれるようになる)
			ArtTarget* returnTarget = nullptr;
			for (ArtTarget& target : m_targetList)
			{
				if (!target.isStolen) continue;
				if ((target.position - heldTarget.position).LengthSq() > 1.0f) continue;
				returnTarget = &target;
				break;
			}
			if (returnTarget == nullptr) return;

			returnTarget->isStolen = false;
			for (StageObject* part : returnTarget->partList)
			{
				part->ClearHeld();
				part->SetIsStolen(false);
			}
			// 壁から無くなっている数を戻す
			--m_stolenCount;

			// ほかの悪党の一覧に足す(今の動きはそのまま)
			for (EnemyEntry& other : m_enemyList)
			{
				if (other.enemy == entry.enemy) continue;
				if (other.floor != returnTarget->floor) continue;
				other.enemy->AddTarget({ returnTarget->position, returnTarget->halfSize });
			}
		}


		void EnemyController::OnStolen(const Vector3& position, EnemyBase* thief)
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

			// 絵も額縁もまとめて消す(デバッグで足した物は置物が無いので、印だけ)
			for (StageObject* part : stolenTarget->partList)
			{
				part->SetIsStolen(true);
			}
			// 盗んだ悪党に、額縁ごと両手で持たせる(壁から手へ動いて持ったまま振り向く)
			if (thief != nullptr) thief->HoldArt(stolenTarget->partList, stolenTarget->position);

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
