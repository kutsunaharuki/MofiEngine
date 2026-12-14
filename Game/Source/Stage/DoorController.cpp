/**
 * @file DoorController.cpp
 * @brief 美術館のドア(人が近づくと開いて、離れると閉まる)
 */
#include "stdafx.h"
#include "DoorController.h"
#include <cmath>


namespace app
{
	namespace stage
	{
		namespace
		{
			/** ドアのモデル(同じフォルダに Door.tks を置く) */
			constexpr const char* DOOR_MODEL_PATH = "Assets/modelData/Stage/Door.tkm";

			/** アニメーションのファイル(AnimationType の順番) */
			constexpr const char* ANIMATION_PATH_LIST[] =
			{
				"Assets/animData/Door/Closed.tka",
				"Assets/animData/Door/Open.tka",
				"Assets/animData/Door/Close.tka",
			};

			/**
			 * ドアの位置(床の高さで、壁の穴の真ん中)
			 * ※ 穴を開けた壁(SM_WallDoorway01)は x = -1058.6 に置いてあり、厚さが 10。穴は z = 330〜570
			 *    ドアの厚みの真ん中を、壁の厚みの真ん中(-1063.6)に合わせる
			 */
			const Vector3 DOOR_POSITION = Vector3(-1063.6f, 0.0f, 450.0f);
			/** ドアの向き(Y 軸の回転。度) ※ モデルは横幅が X 向きなので、90 度回して壁(Z 向き)に沿わせる */
			constexpr float DOOR_ROTATION_Y_DEG = 90.0f;

			/** この距離(横方向)まで人が近づいたら開く */
			constexpr float OPEN_DISTANCE = 300.0f;
			/**
			 * この距離(横方向)より人が離れたら閉まる
			 * ※ 開く距離と同じにすると、ちょうど境目に立った時に開いたり閉まったりをくり返すので、少し遠くする
			 */
			constexpr float CLOSE_DISTANCE = 350.0f;
			/** アニメーションを切り替える時に、なめらかにつなぐ時間(秒) */
			constexpr float ANIMATION_INTERPOLATE_SEC = 0.2f;
		}


		DoorController::DoorController()
			: m_isOpen(false)
			, m_isInitialized(false)
		{
			static_assert(sizeof(ANIMATION_PATH_LIST) / sizeof(ANIMATION_PATH_LIST[0]) == static_cast<size_t>(AnimationType::Max),
				"ANIMATION_PATH_LIST と AnimationType の数が合っていません。");
		}


		DoorController::~DoorController()
		{}


		void DoorController::Initialize()
		{
			// アニメーションを読み込む(開く・閉まるは 1 回だけ流して、最後の形で止める)
			constexpr int clipNum = static_cast<int>(AnimationType::Max);
			m_animationClipList = std::make_unique<AnimationClip[]>(clipNum);
			for (int i = 0; i < clipNum; ++i)
			{
				m_animationClipList[i].Load(ANIMATION_PATH_LIST[i]);
				m_animationClipList[i].SetLoopFlag(false);
			}

			// モデル(骨とアニメーション付き。Blender で作ったので Z が上)
			m_modelRender.Init(DOOR_MODEL_PATH, m_animationClipList.get(), EnModelUpAxis::enModelUpAxisZ, clipNum);

			Quaternion rotation;
			rotation.SetRotationDegY(DOOR_ROTATION_Y_DEG);
			m_modelRender.SetTRS(DOOR_POSITION, rotation, Vector3::One);
			m_modelRender.PlayAnimation(static_cast<int>(AnimationType::Closed));
			m_modelRender.Update();

			// 当たり判定は、閉まった形で作る(開いても消さない。ドアの先はまだ何も無いので、通り抜けられないようにする)
			m_physicsObject = std::make_unique<PhysicsStaticObject>();
			m_physicsObject->CreateFromModel(m_modelRender.GetModel(), m_modelRender.GetModel().GetWorldMatrix());

			m_isOpen = false;
			m_isInitialized = true;
		}


		void DoorController::Update()
		{
			if (!m_isInitialized) return;

			// 開いている時は少し遠くまで「近い」とみなす(境目で開け閉めをくり返さないように)
			const bool isNear = IsPersonNear(m_isOpen ? CLOSE_DISTANCE : OPEN_DISTANCE);
			if (isNear && !m_isOpen)
			{
				m_modelRender.PlayAnimation(static_cast<int>(AnimationType::Open), ANIMATION_INTERPOLATE_SEC);
				m_isOpen = true;
			}
			else if (!isNear && m_isOpen)
			{
				m_modelRender.PlayAnimation(static_cast<int>(AnimationType::Close), ANIMATION_INTERPOLATE_SEC);
				m_isOpen = false;
			}

			m_modelRender.Update();
		}


		void DoorController::Render(RenderContext& rc)
		{
			if (!m_isInitialized) return;
			m_modelRender.Draw(rc);
		}


		bool DoorController::IsPersonNear(const float distance) const
		{
			// 高さは見ない(上の階の人には反応しないよう、高さの差が大きい人は外す)
			constexpr float floorHeightLimit = 200.0f;
			const float distanceSq = distance * distance;
			for (const Vector3& position : m_personPositionList)
			{
				if (std::fabs(position.y - DOOR_POSITION.y) > floorHeightLimit) continue;

				const float dx = position.x - DOOR_POSITION.x;
				const float dz = position.z - DOOR_POSITION.z;
				if (dx * dx + dz * dz <= distanceSq) return true;
			}
			return false;
		}
	}
}
