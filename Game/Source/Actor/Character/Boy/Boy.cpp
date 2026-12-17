/**
 * @file Boy.cpp
 * @brief 主人公(男の子)
 */
#include "stdafx.h"
#include "Boy.h"
#include "BoyStateMachine.h"
#include "BoyState.h"
#include <cmath>


namespace app
{
	namespace actor
	{
		namespace
		{
			/** 主人公の 1 歩の長さ(足音を鳴らす間かく) */
			constexpr float BOY_FOOTSTEP_STRIDE = 80.0f;

			// 主人公のアニメーションデータ
			// ※ _Hold は、元の動きの両腕だけを HoldCamera.tka の形にした物(作り方: tools/Animation/make_hold_camera_anim.py)
			const AnimationData BOY_ANIMATION_DATA[] =
			{
					{"Assets/animData/Boy/Idle_Hold.tka",			  true} // ファインダーを覗いていない時の待機(両手でカメラを持つ)
				,	{"Assets/animData/Boy/Walk_Hold.tka",			  true} // ファインダーを覗いていない時の歩行(両手でカメラを持つ)
				,	{"Assets/animData/Boy/Run_Hold.tka",			  true} // ファインダーを覗いていない時の走行(両手でカメラを持つ)
				,	{"Assets/animData/Boy/PhotoIdle.tka",			  true} // ファインダーを覗いている時の待機
				,	{"Assets/animData/Boy/PhotoWalkForward.tka",	  true} // ファインダーを覗いている時の前歩き
				,	{"Assets/animData/Boy/PhotoWalkBack.tka",		  true} // ファインダーを覗いている時の後ろ歩き
				,	{"Assets/animData/Boy/PhotoWalkLeft.tka",		  true} // ファインダーを覗いている時の左歩き
				,	{"Assets/animData/Boy/PhotoWalkRight.tka",		  true} // ファインダーを覗いている時の右歩き
				,	{"Assets/animData/Boy/CrouchHide_Hold.tka",       true} // しゃがんで止まっている(両手でカメラを持つ)
				,	{"Assets/animData/Boy/CrouchWalk_Hold.tka",       true} // しゃがんだまま歩く(両手でカメラを持つ)
				,	{"Assets/animData/Boy/CrouchCamera.tka",          true} // しゃがんでカメラを構える
				,	{"Assets/animData/Boy/CrouchShoot.tka",           true} // しゃがんで撮る
			};

			// 少年のアニメーションデータの数と、EnBoyAnimation の数があっているかをコンパイル時にチェックする
			static_assert(sizeof(BOY_ANIMATION_DATA) / sizeof(BOY_ANIMATION_DATA[0]) == static_cast<size_t>(EnBoyAnimation::Max),
				"BOY_ANIMATION_DATA と EnBoyAnimation の数が合っていません。");


			/** モデルデータ(主人公のモデルができるまでは、ユニティちゃんを仮で使う) */
			const ModelData BOY_MODEL_DATA =
			{
				"Assets/modelData/Boy/Boy.tkm",
				BOY_ANIMATION_DATA,
				enModelUpAxisZ,
				static_cast<uint8_t>(EnBoyAnimation::Max)
			};

			/** 手に持つカメラ(ポラロイドカメラ) */
			constexpr const char* HAND_POLAROID_CAMERA_MODEL_PATH = "Assets/modelData/Camera/PolaroidCamera.tkm";

			/**
			 * 手に持つカメラのモデルの、底から真ん中までの高さ(モデルのままの大きさ)
			 * ※ モデルの底が基準の点になっているので、この分だけ下げて、カメラの真ん中を両手の真ん中に合わせる
			 */
			constexpr float HAND_CAMERA_MODEL_HALF_HEIGHT = 90.0f;
			/** 両手の向きを作る時に、これより短いと向きが決まらないとみなす長さ(2乗) */
			constexpr float HAND_DIRECTION_MIN_LENGTH_SQ = 0.0001f;

			/**
			 * @brief ボーンの名前からボーンの番号を探す
			 * @param modelRender モデル
			 * @param boneName ボーンの名前
			 * @return ボーンの番号(名前が空・見つからなければ -1)
			 */
			int FindBoneNo(const ModelRender& modelRender, const std::string& boneName)
			{
				if (boneName.empty()) return -1;
				const std::wstring name(boneName.begin(), boneName.end());
				return modelRender.FindBoneID(name.c_str());
			}

			/**
			 * @brief ボーンのワールドの位置を取る
			 */
			Vector3 GetBonePosition(const ModelRender& modelRender, const int boneNo)
			{
				const Matrix& matrix = modelRender.GetBone(boneNo)->GetWorldMatrix();
				return Vector3(matrix.m[3][0], matrix.m[3][1], matrix.m[3][2]);
			}

			/**
			 * @brief ボーンの名前が変わった時(最初も)だけ、番号を探し直す
			 * @param modelRender モデル
			 * @param newName JSON に書いてある名前
			 * @param currentName 今探している名前(変わったら書きかえる)
			 * @param boneNo ボーンの番号(変わったら書きかえる)
			 */
			void RefreshBoneNo(const ModelRender& modelRender, const std::string& newName, std::string& currentName, int& boneNo)
			{
				if (currentName == newName) return;
				currentName = newName;
				boneNo = FindBoneNo(modelRender, currentName);
			}

			/**
			 * @brief 手のひらの真ん中(手首と中指の付け根の間)のワールドの位置を取る
			 * @param modelRender モデル
			 * @param handBoneNo 手首のボーンの番号
			 * @param palmBoneNo 手のひらの先の方のボーンの番号(-1 なら手首の位置を返す)
			 */
			Vector3 CalcPalmPosition(const ModelRender& modelRender, const int handBoneNo, const int palmBoneNo)
			{
				const Vector3 handPosition = GetBonePosition(modelRender, handBoneNo);
				if (palmBoneNo < 0) return handPosition;
				return (handPosition + GetBonePosition(modelRender, palmBoneNo)) * 0.5f;
			}

			/**
			 * @brief x → y → z の順に回す回転を作る
			 * @param degree 角度(度)
			 */
			Quaternion MakeRotationXYZ(const Vector3& degree)
			{
				Quaternion rotation = Quaternion::Identity;
				Quaternion addRotation;
				addRotation.SetRotationDegX(degree.x);
				rotation.Multiply(addRotation);
				addRotation.SetRotationDegY(degree.y);
				rotation.Multiply(addRotation);
				addRotation.SetRotationDegZ(degree.z);
				rotation.Multiply(addRotation);
				return rotation;
			}

			/**
			 * @brief 両手の向きを作る(右 = 両手を結ぶ線、前 = 左右の指先の向きの平均)
			 * @param handLine 片方の手のひらから、もう片方の手のひらへの向き(ワールド。どちら向きでもよい)
			 * @param fingerDirection 左右の指先の向きを足した物(ワールド)
			 * @param bodyRight 主人公の右の向き(ワールド)
			 * @param outRotation 両手の向き(ワールド)
			 * @return 作れたら true(手が重なっている時などは false)
			 * @details ボーンの軸の向きはモデルごとにちがうので使わず、ボーンの位置だけから作る
			 */
			bool CalcHandsRotation(Vector3 handLine, Vector3 fingerDirection, const Vector3& bodyRight, Quaternion& outRotation)
			{
				if (handLine.LengthSq() < HAND_DIRECTION_MIN_LENGTH_SQ) return false;
				handLine.Normalize();
				// 骨の名前の左右と、体の左右が反対のことがあるので、体の右へ向ける
				if (handLine.Dot(bodyRight) < 0.0f) handLine.Scale(-1.0f);

				// 指先の向きから、両手を結ぶ線の分を抜いて、直角にする
				Vector3 front = fingerDirection - handLine * fingerDirection.Dot(handLine);
				if (front.LengthSq() < HAND_DIRECTION_MIN_LENGTH_SQ) return false;
				front.Normalize();
				const Vector3 top = Cross(front, handLine);

				Matrix matrix = Matrix::Identity;
				matrix.m[0][0] = handLine.x; matrix.m[0][1] = handLine.y; matrix.m[0][2] = handLine.z;
				matrix.m[1][0] = top.x;      matrix.m[1][1] = top.y;      matrix.m[1][2] = top.z;
				matrix.m[2][0] = front.x;    matrix.m[2][1] = front.y;    matrix.m[2][2] = front.z;
				outRotation.SetRotation(matrix);
				return true;
			}

			/** 調整用パラメーターの JSON */
			constexpr const char* BOY_PARAMETER_PATH = "Assets/parameter/Actor/Character/Boy/Boy.json";


			/**
			 * @brief 左右の角度から、その方向を向く回転を作る
			 * @param yawDeg 左右の角度(度。0 で +Z、-90 で -X。GameCamera の角度と同じ決め方)
			 * @return その方向を向く回転(歩く時に向きを変えるのと同じ作り方)
			 */
			Quaternion MakeYawRotation(const float yawDeg)
			{
				const float yawRad = Math::DegToRad(yawDeg);
				const Vector3 direction(std::sin(yawRad), 0.0f, std::cos(yawRad));
				Quaternion rotation;
				rotation.SetRotationYFromDirectionXZ(direction);
				return rotation;
			}
		}


		Boy::Boy()
			: m_gameCamera(nullptr)
			, m_isFinderActive(false)
			, m_isInputLocked(false)
			, m_noticeScale(1.0f)
			, m_eyeOffset(Vector3::Zero)
			, m_crouchVisionHeight(0.0f)
			, m_gravity(DEFAULT_GRAVITY)
			, m_handBoneNo(-1)
			, m_palmBoneNo(-1)
			, m_leftHandBoneNo(-1)
			, m_leftPalmBoneNo(-1)
		{}


		Boy::~Boy()
		{}


		bool Boy::Start()
		{
			// 調整用パラメーターの読み込み
			m_parameter.Initialize(BOY_PARAMETER_PATH);

			// 調整パラメーターを取得
			const BoyParameter& parameter = m_parameter.Get();
			// 初期位置と、最初に向く方向を設定
			SetPosition(parameter.initialPosition);
			SetRotation(MakeYawRotation(parameter.initialYawDeg));
			m_gravity = parameter.gravity;

			// モデルとアニメーションの読み込み
			Init(BOY_MODEL_DATA, stage::OutlineType::Boy);

			// 手に持つカメラ(ボーンは Update で探す)
			m_handCamera.Init(HAND_POLAROID_CAMERA_MODEL_PATH);

			// 行動を決めるステートマシンを作る
			m_characterStateMachine = std::make_unique<BoyStateMachine>(this);

			// キャラクターコントローラーの初期化(今の位置で作るので、位置を決めてから Start を呼ぶ)
			return CharacterBase::Start();
		}


		void Boy::Update()
		{
			// 調整パラメーターを取得
			// ※ Get() を呼ぶと、JSONが変わっていれば読み直す
			const BoyParameter& parameter = m_parameter.Get();

			SetScale(parameter.updateScale);

			// 重力の強さ(かけるのは CharacterBase::Update。GetGravity で渡す)
			m_gravity = parameter.gravity;

			// ステートマシン → キャラクターコントローラー(床に当たったら止まる)→ モデルの順に更新する
			CharacterBase::Update();
			
			// 走っていると目立つ(悪党が遠くから・早く気付く)
			m_noticeScale = IsState(BoyRunState::ID()) ? parameter.runNoticeScale : 1.0f;
			// しゃがんだ時に、悪党が見る高さ
			m_crouchVisionHeight = parameter.crouchVisionHeight;

			// 手に持つカメラを、手に合わせる(モデルを動かした後に呼ぶ)
			UpdateHandCamera(parameter);

			// 目(カメラ)の位置を、しゃがみ・のぞきに合わせる
			UpdateEyeOffset(parameter);
		}


		bool Boy::IsCrouching() const
		{
			if (m_characterStateMachine == nullptr) return false;
			return static_cast<const BoyStateMachine*>(m_characterStateMachine.get())->IsCrouching();
		}


		float Boy::GetVisionTargetHeight(const float defaultHeight) const
		{
			if (!IsCrouching()) return defaultHeight;

			// しゃがむと体が低くなるので、悪党は低い所を見る
			// ※ GetParameter は JSON を読み直すので const ではない。Update で覚えた値を使う
			return m_crouchVisionHeight < defaultHeight ? m_crouchVisionHeight : defaultHeight;
		}


		void Boy::UpdateEyeOffset(const BoyParameter& parameter)
		{
			Vector3 targetOffset = Vector3::Zero;

			// しゃがんでいれば、目を下げる
			if (IsCrouching()) targetOffset.y -= parameter.crouchEyeDrop;

			// 一気に動くと酔うので、少しずつ近づける
			const float rate = TClamp<float>::Clamp(parameter.eyeMoveSpeed * g_gameTime->GetFrameDeltaTime(), 0.0f, 1.0f);
			m_eyeOffset += (targetOffset - m_eyeOffset) * rate;
		}


		void Boy::Render(RenderContext& rc)
		{
			CharacterBase::Render(rc);

			// 覗いている時は、目の前にカメラが来て画面をふさぐので描かない
			if (!m_isFinderActive && m_handBoneNo >= 0)
			{
				m_handCamera.Draw(rc);
			}
		}


		void Boy::UpdateHandCamera(const BoyParameter& parameter)
		{
			// ボーンの名前が変わった時(最初も)だけ、探し直す
			RefreshBoneNo(m_modelRender, parameter.cameraHandBone, m_handBoneName, m_handBoneNo);
			RefreshBoneNo(m_modelRender, parameter.cameraPalmBone, m_palmBoneName, m_palmBoneNo);
			RefreshBoneNo(m_modelRender, parameter.cameraLeftHandBone, m_leftHandBoneName, m_leftHandBoneNo);
			RefreshBoneNo(m_modelRender, parameter.cameraLeftPalmBone, m_leftPalmBoneName, m_leftPalmBoneNo);
			if (m_handBoneNo < 0) return;

			// 場所は、右と左の手のひらの真ん中(両手で持つので)。左手のボーンが無ければ、右の手のひら
			// ※ 右手だけに合わせると、しゃがんで体がななめを向いた時に、カメラが左手から離れる
			Vector3 handPosition = CalcPalmPosition(m_modelRender, m_handBoneNo, m_palmBoneNo);
			if (m_leftHandBoneNo >= 0)
			{
				handPosition = (handPosition + CalcPalmPosition(m_modelRender, m_leftHandBoneNo, m_leftPalmBoneNo)) * 0.5f;
			}

			// 向きの基準は主人公の向き(レンズが主人公の前を向いて、カメラがまっすぐ立つ)
			const Quaternion& bodyRotation = m_transform.GetWorldRotation();
			Quaternion holdRotation = bodyRotation;

			// 立っている時から手が回った分だけ、基準も一緒に回す
			// ※ 主人公の向きのままだと、しゃがんで上半身がななめ・前かがみになった時に、カメラが手に埋まる
			if (m_leftHandBoneNo >= 0 && m_leftPalmBoneNo >= 0 && m_palmBoneNo >= 0)
			{
				const Vector3 rightWrist = GetBonePosition(m_modelRender, m_handBoneNo);
				const Vector3 leftWrist = GetBonePosition(m_modelRender, m_leftHandBoneNo);
				Vector3 rightFinger = GetBonePosition(m_modelRender, m_palmBoneNo) - rightWrist;
				Vector3 leftFinger = GetBonePosition(m_modelRender, m_leftPalmBoneNo) - leftWrist;
				const Vector3 handLine = (leftWrist + leftFinger * 0.5f) - (rightWrist + rightFinger * 0.5f);
				rightFinger.Normalize();
				leftFinger.Normalize();
				Vector3 bodyRight = Vector3::AxisX;
				bodyRotation.Apply(bodyRight);

				Quaternion handsRotation;
				if (CalcHandsRotation(handLine, rightFinger + leftFinger, bodyRight, handsRotation))
				{
					// 立っている時の手の向きを打ち消してから、今の手の向きにする(立っている時は、主人公の向きと同じになる)
					holdRotation = MakeRotationXYZ(parameter.cameraStandHandRotation);
					holdRotation.x *= -1.0f;
					holdRotation.y *= -1.0f;
					holdRotation.z *= -1.0f;
					holdRotation.Multiply(handsRotation);
				}
			}

			Vector3 right = Vector3::AxisX;
			Vector3 up = Vector3::AxisY;
			Vector3 forward = Vector3::AxisZ;
			holdRotation.Apply(right);
			holdRotation.Apply(up);
			holdRotation.Apply(forward);

			// 位置: 両手の真ん中から、基準の向きで見たずれの分だけ動かす
			const Vector3 position = handPosition
				+ right * parameter.cameraOffset.x
				+ up * parameter.cameraOffset.y
				+ forward * parameter.cameraOffset.z;

			// 向き: 基準の向きに、JSON の回転(x → y → z)を足す
			Quaternion rotation = MakeRotationXYZ(parameter.cameraRotation);
			rotation.Multiply(holdRotation);

			// カメラのモデルは底が基準なので、真ん中が両手の真ん中に来るように、カメラの下の方へ下げる
			const float scale = parameter.cameraScale;
			Vector3 cameraUp = Vector3::AxisY;
			rotation.Apply(cameraUp);
			const Vector3 cameraPosition = position - cameraUp * (HAND_CAMERA_MODEL_HALF_HEIGHT * scale);

			m_handCamera.SetTRS(cameraPosition, rotation, Vector3(scale, scale, scale));
			m_handCamera.Update();
		}


		bool Boy::IsState(const uint32_t stateId) const
		{
			if (m_characterStateMachine == nullptr) return false;
			return m_characterStateMachine->IsEqualState(stateId);
		}


		float Boy::GetFootstepStride() const
		{
			return BOY_FOOTSTEP_STRIDE;
		}
	}
}
