/**
 * @file Guard.cpp
 * @brief 警備員(ミッションを出す人)
 */
#include "stdafx.h"
#include "Guard.h"
#include "GuardStateMachine.h"
#include "Source/Util/RayCast.h"
#include <cmath>


namespace app
{
	namespace actor
	{
		namespace
		{
			/** 警備員のアニメーションの最大数 */
			constexpr uint8_t GUARD_ANIMATION_NUM = static_cast<uint8_t>(Guard::GuardAnimation::Max);
			/** 警備員のアニメーションデータ */
			const AnimationData GUARD_ANIMATION_DATA[] =
			{
					{ "Assets/animData/MallCop/Idle.tka",            true  }	// 待機
				,	{ "Assets/animData/MallCop/OfferRightHand.tka",  false }	// 右手を差し出す(1 回だけ)
				,	{ "Assets/animData/MallCop/Run.tka",             true  }	// 走る
				,	{ "Assets/animData/MallCop/Arrest_BigMan.tka",   false }	// 大男を捕まえる(1 回だけ)
				,	{ "Assets/animData/MallCop/Arrest_RatMan.tka",   false }	// ねずみ男を捕まえる(1 回だけ)
				,	{ "Assets/animData/MallCop/Walk.tka",            true  }	// 歩く
			};
			// GUARD_ANIMATION_DATA の数と、GuardAnimation の数があっているかをコンパイル時にチェック
			static_assert(sizeof(GUARD_ANIMATION_DATA) / sizeof(GUARD_ANIMATION_DATA[0]) == GUARD_ANIMATION_NUM,
				"GUARD_ANIMATION_DATA と GuardAnimation の数が合っていません。");

			/** 警備員のモデルデータ */
			const ModelData GUARD_MODEL_DATA =
			{
				"Assets/modelData/MallCop/MallCop.tkm",
				GUARD_ANIMATION_DATA,
				enModelUpAxisZ,
				GUARD_ANIMATION_NUM
			};

			/** 扇形を作るレイの本数の下限(左はしと右はし) */
			constexpr int SIGHT_RAY_COUNT_MIN = 2;
		}


		Guard::Guard()
			: m_moveDirection(Vector3::Zero)
			, m_faceDirection(Vector3::Zero)
			, m_isOffering(false)
			, m_isArresting(false)
			, m_isCuffing(false)
			, m_cuffAnimation(GuardAnimation::ArrestBigMan)
			, m_isWithVillain(false)
			, m_followSpeed(0.0f)
			, m_isWalking(false)
			, m_isSightActive(false)
			, m_sightEyePosition(Vector3::Zero)
			, m_sightForward(Vector3::AxisZ)
			, m_sightDistance(0.0f)
			, m_sightHalfAngleCos(1.0f)
			, m_sightTargetHeight(0.0f)
		{}


		Guard::~Guard()
		{}


		bool Guard::Start()
		{
			// 警備員のパラメーターを読み込む
			m_parameter.Initialize(GUARD_PARAMETER_JSON_PATH);
			SetScale(m_parameter.Get().scale);

			// モデルとアニメーションを読み込む
			Init(GUARD_MODEL_DATA, stage::OutlineType::Guard);

			// 警備員のステートマシンを作成(最初のステートは、最初の Update で決まる)
			m_characterStateMachine = std::make_unique<GuardStateMachine>(this);

			// キャラクターコントローラーを、今の位置に作る(だから SetPosition の後に呼ぶ)
			return CharacterBase::Start();
		}


		void Guard::Update()
		{
			// JSON でスケールを変えるとすぐ反映(Get() で、JSON が変わっていれば読み直す)
			SetScale(m_parameter.Get().scale);

			// ステートマシン → キャラクターコントローラー → モデル の順に更新する
			CharacterBase::Update();

			// 見ている範囲は、動いた後の位置と向きで作る
			UpdateSight(m_parameter.Get());
		}


		void Guard::UpdateSight(const GuardParameter& parameter)
		{
			m_sightPointList.clear();
			if (!m_isSightActive) return;

			// 前の向き(体の向き。横だけ)
			const Vector3& footPosition = m_transform.GetWorldPosition();
			Vector3 forward = Vector3::AxisZ;
			m_transform.GetWorldRotation().Apply(forward);
			forward.y = 0.0f;
			if (forward.LengthSq() <= 0.0f) return;
			forward.Normalize();

			m_sightEyePosition = footPosition;
			m_sightEyePosition.y += parameter.sightEyeHeight;
			m_sightForward = forward;
			m_sightDistance = parameter.sightDistance;
			m_sightTargetHeight = parameter.sightTargetHeight;
			const float halfRad = Math::DegToRad(parameter.sightAngleDeg * 0.5f);
			m_sightHalfAngleCos = std::cos(halfRad);

			// 左はしから右はしまで、等しい角度でレイを飛ばす(キャラクターには当たらない。置物でさえぎられた所までにする)
			const int rayCount = parameter.sightRayCount < SIGHT_RAY_COUNT_MIN ? SIGHT_RAY_COUNT_MIN : parameter.sightRayCount;
			const float forwardRad = std::atan2(forward.x, forward.z);
			for (int i = 0; i < rayCount; ++i)
			{
				const float rate = static_cast<float>(i) / static_cast<float>(rayCount - 1);
				const float angleRad = forwardRad - halfRad + halfRad * 2.0f * rate;
				const Vector3 direction(std::sin(angleRad), 0.0f, std::cos(angleRad));

				float length = parameter.sightDistance;
				const util::RayHit hit = util::RayCastClosest(
					m_sightEyePosition, m_sightEyePosition + direction * parameter.sightDistance,
					GetCollisionObject(), util::RayFilter::IgnoreCharacter);
				if (hit.isHit)
				{
					Vector3 toHit = hit.position - m_sightEyePosition;
					toHit.y = 0.0f;
					length = toHit.Length();
				}

				// 扇形は床の高さに置く(デバッグで画面に写して見せる)
				m_sightPointList.push_back(footPosition + direction * length);
			}
		}


		bool Guard::IsInSight(const CharacterBase& target) const
		{
			if (!m_isSightActive || m_sightPointList.empty()) return false;

			// 見える距離の中か(横の距離)
			const Vector3& targetFoot = target.GetTransform().GetWorldPosition();
			Vector3 toTarget = targetFoot - m_transform.GetWorldPosition();
			toTarget.y = 0.0f;
			const float distanceSq = toTarget.LengthSq();
			if (distanceSq > m_sightDistance * m_sightDistance) return false;

			// 扇形の角度の中か(足元に重なっている時は、中とみなす)
			if (distanceSq > 0.0f)
			{
				toTarget.Normalize();
				if (toTarget.Dot(m_sightForward) < m_sightHalfAngleCos) return false;
			}

			// 目から相手の体(しゃがむと低い)までの間に、置物が無いか
			Vector3 targetPoint = targetFoot;
			targetPoint.y += target.GetVisionTargetHeight(m_sightTargetHeight);
			const util::RayHit hit = util::RayCastClosest(m_sightEyePosition, targetPoint, GetCollisionObject(), util::RayFilter::IgnoreCharacter);
			return !hit.isHit;
		}
	}
}
