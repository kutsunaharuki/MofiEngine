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
			 * ※ 西の端の壁は x = -1058.6 に置いてあり、厚さが 10。穴は z = 330〜570
			 *    ドアの厚みの真ん中を、壁の厚みの真ん中(-1063.6)に合わせる
			 */
			const Vector3 DOOR_POSITION = Vector3(-1063.6f, 0.0f, 450.0f);
			/** ドアの向き(Y 軸の回転。度) ※ モデルは横幅が X 向きなので、90 度回して壁(Z 向き)に沿わせる */
			constexpr float DOOR_ROTATION_Y_DEG = 90.0f;
			/** ドアから館内側への向き(西の端の壁なので、館内は +X 側) */
			const Vector3 INSIDE_DIRECTION = Vector3(1.0f, 0.0f, 0.0f);
			/** ドアから出口(悪党が外に出たことになる所)までの距離。壁の厚みより館内側の、通れる所 */
			constexpr float EXIT_DISTANCE = 120.0f;
			/** ドアから、警備員が足止めする所までの距離(出口よりさらに館内側) */
			constexpr float BLOCK_DISTANCE = 280.0f;

			/** この距離(横方向)まで人が近づいたら開く */
			constexpr float OPEN_DISTANCE = 300.0f;
			/**
			 * この距離(横方向)より人が離れたら閉まる
			 * ※ 開く距離と同じにすると、ちょうど境目に立った時に開いたり閉まったりをくり返すので、少し遠くする
			 */
			constexpr float CLOSE_DISTANCE = 350.0f;
			/** アニメーションを切り替える時に、なめらかにつなぐ時間(秒) */
			constexpr float ANIMATION_INTERPOLATE_SEC = 0.2f;

			/** 扉の板の骨の名前(左・右) */
			const wchar_t* LEAF_BONE_NAME_LIST[] = { L"Leaf_L", L"Leaf_R" };
			/**
			 * 扉の板 1 枚の大きさ(骨から見た向きで、幅・高さ・厚み)
			 * ※ Door.tkm の頂点から測った。幅 100、高さ 300、厚み 16
			 */
			const Vector3 LEAF_SIZE = Vector3(100.0f, 300.0f, 16.0f);
			/**
			 * 骨(ちょうつがい)から、扉の板の真ん中までのずれ(骨から見た向き。左・右)
			 * ※ 左の板は骨から +X 側へ、右の板は -X 側へのびている。高さは半分の所
			 */
			const Vector3 LEAF_CENTER_OFFSET_LIST[] =
			{
				Vector3(50.0f, 150.0f, 0.0f),
				Vector3(-50.0f, 150.0f, 0.0f),
			};
		}


		DoorController::DoorController()
			: m_isOpen(false)
			, m_isInitialized(false)
		{
			for (int i = 0; i < LEAF_NUM; ++i) m_leafBoneIdList[i] = -1;

			static_assert(sizeof(LEAF_BONE_NAME_LIST) / sizeof(LEAF_BONE_NAME_LIST[0]) == LEAF_NUM,
				"LEAF_BONE_NAME_LIST と LEAF_NUM の数が合っていません。");
			static_assert(sizeof(LEAF_CENTER_OFFSET_LIST) / sizeof(LEAF_CENTER_OFFSET_LIST[0]) == LEAF_NUM,
				"LEAF_CENTER_OFFSET_LIST と LEAF_NUM の数が合っていません。");
			static_assert(sizeof(ANIMATION_PATH_LIST) / sizeof(ANIMATION_PATH_LIST[0]) == static_cast<size_t>(AnimationType::Max),
				"ANIMATION_PATH_LIST と AnimationType の数が合っていません。");
		}


		DoorController::~DoorController()
		{}


		Vector3 DoorController::GetExitPosition() const
		{
			return DOOR_POSITION + INSIDE_DIRECTION * EXIT_DISTANCE;
		}


		Vector3 DoorController::GetBlockPosition() const
		{
			return DOOR_POSITION + INSIDE_DIRECTION * BLOCK_DISTANCE;
		}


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

			// 当たり判定は、扉の板 1 枚ごとの箱にする(メッシュの当たり判定は作り直さないと動かせないため)
			for (int i = 0; i < LEAF_NUM; ++i)
			{
				m_leafBoneIdList[i] = m_modelRender.FindBoneID(LEAF_BONE_NAME_LIST[i]);
				m_leafColliderList[i].Create(LEAF_SIZE);

				RigidBodyInitData initData;
				initData.collider = &m_leafColliderList[i];
				initData.mass = 0.0f;
				m_leafBodyList[i].Init(initData);

				// コードで動かす物にする(重さ 0 のままだと「動かない物」として扱われ、動かしてもうまく当たらない)
				// ※ 止まっていても眠らせない(眠ると、動かしても当たり判定が付いてこない)
				btRigidBody* body = m_leafBodyList[i].GetBody();
				body->setCollisionFlags(body->getCollisionFlags() | btCollisionObject::CF_KINEMATIC_OBJECT);
				body->setActivationState(DISABLE_DEACTIVATION);
			}
			UpdateLeafCollision();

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

			// 当たり判定を、今の扉の板の位置に合わせる(骨はモデルの更新で動く)
			UpdateLeafCollision();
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


		void DoorController::UpdateLeafCollision()
		{
			for (int i = 0; i < LEAF_NUM; ++i)
			{
				if (m_leafBoneIdList[i] < 0) continue;

				// 骨のワールド行列から、位置と回転を取り出す(大きさは使わない)
				Vector3 bonePosition;
				Quaternion boneRotation;
				Vector3 boneScale;
				m_modelRender.GetBone(m_leafBoneIdList[i])->CalcWorldTRS(bonePosition, boneRotation, boneScale);

				// 板の真ん中 = 骨の位置 + 骨の向きに回した「真ん中までのずれ」
				Vector3 center = LEAF_CENTER_OFFSET_LIST[i];
				boneRotation.Apply(center);
				center += bonePosition;
				m_leafBodyList[i].SetPositionAndRotation(center, boneRotation);

				// コードで動かす物は、物理の計算のたびに MotionState から位置を読み直すので、そちらにも入れる
				btRigidBody* body = m_leafBodyList[i].GetBody();
				body->getMotionState()->setWorldTransform(body->getWorldTransform());
			}
		}
	}
}
