/**
 * @file LoadingMenu.cpp
 * @brief ロード画面の UI(暗くなった画面に「読み込み中...」とヒントを出す)
 */
#include "stdafx.h"
#include "LoadingMenu.h"


namespace app
{
	namespace ui
	{
		namespace
		{
			/** UI の名前(JSON の "name") */
			constexpr const char* LOADING_TEXT_NAME = "LoadingText";
			/** 絞りの縁の名前 */
			constexpr const char* LOADING_RIM_ICON_NAME = "LoadingRimIconFrame";
			/** 絞りの羽の名前 */
			constexpr const char* APERTURE_BLADE_ICON_NAME = "ApertureBlade";
			/** 絞りの羽の境目の線の名前 */
			constexpr const char* APERTURE_BLADE_LINE_ICON_NAME = "ApertureBladeLine";

			/** 縁が回る速さ(符号なしは反時計回りでマイナスは時計回り) */
			constexpr float RIM_SPIN_SPEED = -35.0f;
			/** 羽の軸の位置 */
			const Vector2 BLADE_HINGE_RATE = { 0.419f,0.167f };

			/**
			 * @brief 羽の傾き(閉じてる時と開いてる時の角度)
			 * @details 羽が縁の 1.4 倍の大きさの時に、すき間ができない範囲(-16 より閉じるとすき間ができる)。
			 *          穴の大きさは、縁の内側の半径の 約 13%(-18) 〜 約 78%(-44)。
			 *          縁の外にはみ出した所は、JSON の ApertureMask で隠す
			 */
			constexpr float BLADE_ANGLE_CLOSE = -18.0f;
			constexpr float BLADE_ANGLE_OPEN = -44.0f;

			/**
			 * @brief 絞りの段(F 値。開放 → 一番絞った所)
			 * @details 本物のレンズと同じく、1 段ごとに穴の直径が約 0.7 倍(1/√2)になる。
			 *          先頭が BLADE_ANGLE_OPEN、最後が BLADE_ANGLE_CLOSE の形になる
			 */
			constexpr float F_NUMBER_LIST[] = { 2.8f, 4.0f, 5.6f, 8.0f, 11.0f, 16.0f };
			/** 絞りの段の数 */
			constexpr int F_NUMBER_COUNT = static_cast<int>(sizeof(F_NUMBER_LIST) / sizeof(F_NUMBER_LIST[0]));
			/** 1 段動くのにかかる時間(秒。短いほど「カチッ」と動く) */
			constexpr float STEP_MOVE_TIME = 0.08f;
			/** 1 段動いた後に止まっている時間(秒) */
			constexpr float STEP_HOLD_TIME = 0.25f;

			/** 点が 1 つ増えるまでの時間(秒) */
			constexpr float DOT_INTERVAL = 0.25f;
			/** 点の一番多い数(これを超えたら 0 に戻る) */
			constexpr int DOT_MAX = 3;


			/**
			 * @brief ベクトルをZ軸で回す
			 * @param v 回すベクトル
			 * @param deg 角度(度)
			 */
			Vector3 RotateZ(const Vector3& v, const float deg)
			{
				const float rad = Math::DegToRad(deg);
				const float cos = cosf(rad);
				const float sin = sinf(rad);
				return Vector3(v.x * cos - v.y * sin, v.x * sin + v.y * cos, 0.0f);
			}


			/**
			 * @brief F 値から羽の傾きを求める
			 * @param fNumber F 値
			 * @return 羽の傾き(度)
			 * @details 穴の直径は F 値に反比例する(F 値が 2 倍なら直径は半分)。
			 *          羽の傾きと穴の大きさはほぼ比例するので、1/F で開放と一番絞った所の間を補間する
			 */
			float FNumberToBladeAngle(const float fNumber)
			{
				const float openInverse = 1.0f / F_NUMBER_LIST[0];
				const float closeInverse = 1.0f / F_NUMBER_LIST[F_NUMBER_COUNT - 1];
				const float rate = (1.0f / fNumber - closeInverse) / (openInverse - closeInverse);
				return Math::Lerp(rate, BLADE_ANGLE_CLOSE, BLADE_ANGLE_OPEN);
			}
		}


		LoadingMenu::LoadingMenu()
			: m_loadingText(nullptr)
			, m_loadingRimIcon(nullptr)
			, m_timer(0.0f)
			, m_stepIndex(0)
			, m_stepDirection(1)
			, m_stepTimer(0.0f)
		{
			// 羽のアイコン
			m_bladeIcons.fill(nullptr);
			// 羽の境目の線
			m_bladeLineIcons.fill(nullptr);
			ResetStep();
		}


		LoadingMenu::~LoadingMenu()
		{}


		void LoadingMenu::InitializeLogic()
		{
			// ホットリロードで UI が作り直されたので、探し直す
			m_loadingText = FindUI<UIText>(LOADING_TEXT_NAME);
			m_loadingRimIcon = FindUI<UIIcon>(LOADING_RIM_ICON_NAME);

			// 個数分作る
			for (int i = 0; i < BLADE_NUM; ++i)
			{
				// 羽
				const std::string name = APERTURE_BLADE_ICON_NAME + std::to_string(i);
				// 線
				const std::string lineName = APERTURE_BLADE_LINE_ICON_NAME + std::to_string(i);

				m_bladeIcons[i] = FindUI<UIIcon>(name.c_str());
				m_bladeLineIcons[i] = FindUI<UIIcon>(lineName.c_str());
			}

			// 点を付ける前の文字は、JSON に書いた文字にする(作り直した直後なので、まだ点は付いていない)
			if (m_loadingText) m_baseText = m_loadingText->GetText();

			// 作った直後の UI は JSON の位置・回転のまま(羽が全部真ん中で、回っていない)なので、すぐ正しい形にする
			ApplyText();
			ApplyAperture();
			// 位置と回転を、絵(スプライト)にも反映する(次の Update を待たずに、正しい形で描かれるように)
			UIMenuBase::Update();
		}


		void LoadingMenu::Update()
		{
			const float deltaTime = g_gameTime->GetFrameDeltaTime();
			m_timer += deltaTime;
			UpdateStep(deltaTime);

			ApplyText();
			ApplyAperture();

			UIMenuBase::Update();
		}


		void LoadingMenu::Restart()
		{
			m_timer = 0.0f;
			ResetStep();
			ApplyText();
			ApplyAperture();
			UIMenuBase::Update();
		}


		void LoadingMenu::ApplyText()
		{
			if (m_loadingText == nullptr) return;

			// 時間で点の数を決める(0 → 1 → 2 → 3 → 0 …)
			const int dotCount = static_cast<int>(m_timer / DOT_INTERVAL) % (DOT_MAX + 1);
			const std::wstring text = m_baseText + std::wstring(dotCount, L'.');
			m_loadingText->SetText(text.c_str());
		}


		void LoadingMenu::ApplyAperture()
		{
			if (m_loadingRimIcon == nullptr) return;

			// 縁を回す
			Quaternion rimRot;
			rimRot.SetRotationDegZ(m_timer * RIM_SPIN_SPEED);
			m_loadingRimIcon->SetRotation(rimRot);

			// 縁の座標を取得
			const Vector3 center = m_loadingRimIcon->GetPosition();
			// 羽の傾き
			const float bladeAngle = m_openCurve.GetCurrentValue();

			for (int i = 0; i < BLADE_NUM; ++i)
			{
				UIIcon* blade = m_bladeIcons[i];
				if (blade == nullptr) continue;

				// 羽ごとの傾き
				const float baseDeg = 360.0f / BLADE_NUM * i;

				// 軸の位置
				const float size = blade->GetSize().x * blade->GetScale().x;
				const Vector3 hinge(BLADE_HINGE_RATE.x * size, BLADE_HINGE_RATE.y * size, 0.0f);

				// 軸を中心に傾ける
				const Vector3 position = center + RotateZ(hinge, baseDeg) - RotateZ(hinge, baseDeg + bladeAngle);
				Quaternion rot;
				rot.SetRotationDegZ(baseDeg + bladeAngle);

				blade->SetPosition(position);
				blade->SetRotation(rot);

				// 線は羽と同じ位置・同じ向き
				UIIcon* line = m_bladeLineIcons[i];
				if (line == nullptr) continue;
				
				line->SetPosition(position);
				line->SetRotation(rot);
			}
		}


		void LoadingMenu::ResetStep()
		{
			// 開放(F2.8)で止まっているところから始める
			m_stepIndex = 0;
			m_stepDirection = 1;
			m_stepTimer = 0.0f;

			// 動かないカーブ(最初と最後が同じ)にしておく。再生しなくても、最初の値が取れる
			const float angle = FNumberToBladeAngle(F_NUMBER_LIST[m_stepIndex]);
			m_openCurve.Initialize(angle, angle, STEP_MOVE_TIME, util::EasingType::EaseOut, util::LoopMode::Once);
		}


		void LoadingMenu::UpdateStep(const float deltaTime)
		{
			// 1 段ぶんの動き(動き終わったら、カーブは最後の値で止まる)
			m_openCurve.Update(deltaTime);

			// 動いて、止まって、を待つ
			// ※ 重い読み込みの後で deltaTime が大きくても、1 フレームに進むのは 1 段だけ(段を飛ばさない)
			m_stepTimer += deltaTime;
			if (m_stepTimer < STEP_MOVE_TIME + STEP_HOLD_TIME) return;
			m_stepTimer = 0.0f;

			// 端(F2.8 / F16)まで来たら、向きを変える(絞る ↔ 開く を繰り返す)
			const int nextIndex = m_stepIndex + m_stepDirection;
			if (nextIndex < 0 || nextIndex >= F_NUMBER_COUNT)
			{
				m_stepDirection = -m_stepDirection;
			}

			// 次の段へ、素早く動いてピタッと止まる(EaseOut)
			const float fromAngle = FNumberToBladeAngle(F_NUMBER_LIST[m_stepIndex]);
			m_stepIndex += m_stepDirection;
			const float toAngle = FNumberToBladeAngle(F_NUMBER_LIST[m_stepIndex]);
			m_openCurve.Initialize(fromAngle, toAngle, STEP_MOVE_TIME, util::EasingType::EaseOut, util::LoopMode::Once);
			m_openCurve.Play();
		}
	}
}
