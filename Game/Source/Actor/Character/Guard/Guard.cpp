/**
 * @file Guard.cpp
 * @brief 警備員(ミッションを出す人)
 */
#include "stdafx.h"
#include "Guard.h"
#include "GuardStateMachine.h"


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
		}
	}
}
