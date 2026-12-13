/***
 * @file SoundOptionMenu.cpp
 * @brief サウンドオプションに関するクラス
 */
#include "stdafx.h"
#include "SoundOptionMenu.h"
#include "Source/Sound/SoundManager.h"
#include <cmath>
#include <string>


namespace app
{
	namespace ui
	{
		namespace
		{
			/**
			 * @brief 1つの項目の UI の名前
			 */
			struct SoundOptionItemName
			{
				/** 文字のUIの名前(JSON の "name") */
				const char* textName;
				/** 音量ゲージのUIの名前(JSON の "name") */
				const char* gaugeName;
				/** 音量ゲージの背景のUIの名前(JSON の "name") */
				const char* gaugeBackName;
				/** 音量の数値のUIの名前(JSON の "name") */
				const char* valueName;
				/** スライダーのつまみのUIの名前(JSON の "name") */
				const char* knobName;
			};


			/** 項目の表(ItemType の順番) */
			constexpr SoundOptionItemName ITEM_TABLE[] =
			{
				{ "MasterText",	"MasterGauge",	"MasterGaugeBack",	"MasterValue",	"MasterKnob" },
				{ "BGMText",	"BGMGauge",		"BGMGaugeBack",		"BGMValue",		"BGMKnob" },
				{ "SEText",		"SEGauge",		"SEGaugeBack",		"SEValue",		"SEKnob" },
			};

			/** 選んでいる文字の下線のUIの名前(JSON の "name") */
			constexpr const char* UNDERLINE_NAME = "SelectUnderline";

			/** 下線と文字のすき間 */
			constexpr float UNDERLINE_GAP = 4.0f;

			/** 開いたときのアニメーションのキー */
			constexpr uint32_t ANIM_OPEN = 0;
		}


		SoundOptionMenu::SoundOptionMenu()
			: m_underline(nullptr)
			, m_selectIndex(0)
			, m_isOpen(false)
		{
			static_assert(sizeof(ITEM_TABLE) / sizeof(ITEM_TABLE[0]) == ITEM_COUNT, "ITEM_TABLE と ITEM_COUNT の数が合っていません。");
			m_textList.fill(nullptr);
			m_gaugeList.fill(nullptr);
			m_gaugeBackList.fill(nullptr);
			m_knobList.fill(nullptr);
			m_valueTextList.fill(nullptr);
			m_volumeStepList.fill(0);
		}


		SoundOptionMenu::~SoundOptionMenu()
		{}


		void SoundOptionMenu::Update()
		{
			// 閉じているときは、何もしない(描画もされない)
			if (!m_isOpen) return;

			ApplyToUI();

			// アニメーション → UI の順に更新して、このフレームの値を描画に反映する
			if (m_openAnimator) m_openAnimator->Update();
			UIMenuBase::Update();
		}


		void SoundOptionMenu::InitializeLogic()
		{
			// ホットリロードでUIが作り直されたので、全て探し直す
			for (int i = 0; i < ITEM_COUNT; ++i)
			{
				m_textList[i] = FindUI<UIText>(ITEM_TABLE[i].textName);
				m_gaugeList[i] = FindUI<UIGauge>(ITEM_TABLE[i].gaugeName);
				m_gaugeBackList[i] = FindUI<UIImage>(ITEM_TABLE[i].gaugeBackName);
				m_valueTextList[i] = FindUI<UIText>(ITEM_TABLE[i].valueName);
				m_knobList[i] = FindUI<UIImage>(ITEM_TABLE[i].knobName);
			}
			m_underline = FindUI<UIImage>(UNDERLINE_NAME);

			// 開いたとき：キャンバスごと少し小さい所から広がる(中のUIは全てキャンバスの子)
			m_openAnimator = std::make_unique<UIAnimator>();
			m_openAnimator->SetUI(GetCanvas());
			m_openAnimator->CreateAnimation<UIScaleAnimation>(ANIM_OPEN)
				->SetParameter(Vector3(0.9f, 0.9f, 1.0f), Vector3::One, 0.15f, util::EasingType::EaseOut);

			// 作り直したキャンバスにも、出しているかと、覚えている音量を反映する
			GetCanvas()->SetIsDraw(m_isOpen);
			ApplyToUI();
		}


		void SoundOptionMenu::SetIsOpen(const bool isOpen)
		{
			m_isOpen = isOpen;
			GetCanvas()->SetIsDraw(isOpen);

			// 出した時だけ、開くアニメーション
			if (isOpen && m_openAnimator) m_openAnimator->Play(ANIM_OPEN);
		}


		void SoundOptionMenu::SetSelect(const ItemType type)
		{
			m_selectIndex = static_cast<int>(type);
		}


		void SoundOptionMenu::SetVolumeStep(const ItemType type, const int volumeStep)
		{
			m_volumeStepList[static_cast<size_t>(type)] = volumeStep;
		}


		void SoundOptionMenu::ApplyToUI()
		{
			// 選んでいる項目は、下線で分かるようにする(文字は JSON の色のまま)
			for (int i = 0; i < ITEM_COUNT; ++i)
			{
				const int volumeStep = m_volumeStepList[i];
				const float rate = static_cast<float>(volumeStep) / VOLUME_STEP_COUNT;

				if (m_gaugeList[i])
				{
					// ゲージはつまみの所まで伸びる
					m_gaugeList[i]->SetRate(rate);
				}
				UpdateKnob(i, rate);
				if (m_valueTextList[i])
				{
					m_valueTextList[i]->SetText(std::to_wstring(volumeStep).c_str());
				}
			}

			UpdateUnderline();
		}


		void SoundOptionMenu::UpdateKnob(const int index, const float rate)
		{
			UIImage* knob = m_knobList[index];
			UIImage* gaugeBack = m_gaugeBackList[index];
			if (knob == nullptr || gaugeBack == nullptr) return;

			// ゲージの背景は基底軸が左端(0, 0.5)なので、位置がゲージの左端になる
			const Vector3& left = gaugeBack->GetPosition();
			const float width = gaugeBack->GetSize().x * gaugeBack->GetScale().x;

			// つまみは基底軸が中央の前提。高さはゲージに合わせる
			Vector3 position = knob->GetPosition();
			position.x = left.x + width * rate;
			position.y = left.y;
			knob->SetPosition(position);
		}


		void SoundOptionMenu::UpdateUnderline()
		{
			UIText* text = m_textList[m_selectIndex];
			if (m_underline == nullptr || text == nullptr) return;

			// 実際に文字が描かれる範囲(文字列の枠の左上が (0, 0)、下が +Y。拡大前)
			// ※ GetSize は行の高さ(上下のすき間込み)なので、フォントによっては下線が文字から離れてしまう
			const Vector4 bounds = text->GetDrawBounds();
			if (bounds.z <= bounds.x) return;

			// 文字の大きさは、スケールの x で決まる(UIText と同じ)
			const float textScale = text->GetScale().x;
			const Vector2 textSize = text->GetSize();
			const Vector2& textPivot = text->GetPivot();
			const Vector3& textPosition = text->GetPosition();

			// 文字列の枠の左上(UI の座標。上が +Y)
			const float boxLeft = textPosition.x - textSize.x * textPivot.x * textScale;
			const float boxTop = textPosition.y + textSize.y * (1.0f - textPivot.y) * textScale;

			// 文字の形の、左端・下端・幅
			const float glyphLeft = boxLeft + bounds.x * textScale;
			const float glyphBottom = boxTop - bounds.w * textScale;
			const float glyphWidth = (bounds.z - bounds.x) * textScale;

			// 下線の画像の横幅を、文字の幅に合わせて伸ばす
			const Vector2 underlineSize = m_underline->GetSize();
			Vector3 underlineScale = m_underline->GetScale();
			if (underlineSize.x > 0.0f)
			{
				underlineScale.x = glyphWidth / underlineSize.x;
				m_underline->SetScale(underlineScale);
			}

			// 文字のすぐ下に置く(下線の基底軸は中央(0.5, 0.5)の前提)
			const float underlineHeight = underlineSize.y * underlineScale.y;
			Vector3 position = textPosition;
			position.x = glyphLeft + glyphWidth * 0.5f;
			position.y = glyphBottom - UNDERLINE_GAP - underlineHeight * 0.5f;
			m_underline->SetPosition(position);
		}




		/****************************************************/
		// SoundOptionController
		/****************************************************/


		namespace
		{
			using ItemType = SoundOptionMenu::ItemType;


			/**
			 * @brief 項目の音の種類(Master は使わない)
			 * @param type 項目
			 * @return 音の種類
			 */
			sound::EnSoundType ToSoundType(const ItemType type)
			{
				switch (type)
				{
				case ItemType::SE:    return sound::EnSoundType::SE;
				default:              return sound::EnSoundType::BGM;
				}
			}


			/**
			 * @brief 項目の音量を取得
			 * @param type 項目
			 * @return 音量(0.0〜1.0)
			 */
			float GetItemVolume(const ItemType type)
			{
				const sound::SoundManager* soundManager = sound::SoundManager::GetInstance();
				return type == ItemType::Master ? soundManager->GetMasterVolume() : soundManager->GetVolume(ToSoundType(type));
			}


			/**
			 * @brief 項目の音量を設定
			 * @param type 項目
			 * @param volume 音量(0.0〜1.0)
			 */
			void SetItemVolume(const ItemType type, const float volume)
			{
				sound::SoundManager* soundManager = sound::SoundManager::GetInstance();
				if (type == ItemType::Master)
				{
					soundManager->SetMasterVolume(volume);
				}
				else
				{
					soundManager->SetVolume(ToSoundType(type), volume);
				}
			}


			/**
			 * @brief 音量を段階(0〜10)にする
			 * @param volume 音量(0.0〜1.0)
			 * @return 段階
			 * @details float のまま 0.1 を足し引きすると誤差がたまるので、段階(整数)で扱う
			 */
			int ToVolumeStep(const float volume)
			{
				return static_cast<int>(std::lround(volume * SoundOptionMenu::VOLUME_STEP_COUNT));
			}


			/** 十字キーを押し続けてから、続けて動き出すまでの秒数 */
			constexpr float HOLD_START_SEC = 0.4f;
			/** 押し続け・スティックを倒し切った時に、1秒で動く段階の数(0→100 が 2 秒) */
			constexpr float VOLUME_SPEED_PER_SEC = 50.0f;
			/** 左スティックの、これより小さい倒し方は無視する(指を置いただけで動かないように) */
			constexpr float STICK_DEAD_ZONE = 0.3f;
			/** 音量を変えた時の SE を、続けて鳴らす間かくの秒数 */
			constexpr float SE_INTERVAL_SEC = 0.1f;


			/**
			 * @brief 決定の音を鳴らす
			 */
			void PlayDecideSE()
			{
				sound::SoundManager::GetInstance()->Play(sound::EnSoundType::SE, sound::se::DECIDE);
			}
		}


		SoundOptionController::SoundOptionController()
			: m_view(nullptr)
			, m_holdTimer(0.0f)
			, m_volumeRemainder(0.0f)
			, m_seCoolTimer(0.0f)
			, m_selectIndex(0)
			, m_isOpen(false)
		{}


		SoundOptionController::~SoundOptionController()
		{}


		void SoundOptionController::Initialize(const char* layoutPath)
		{
			m_layout.Initialize<SoundOptionMenu>(layoutPath);
			m_view = m_layout.GetMenu<SoundOptionMenu>();

			// 最初は閉じている。音量は今の値を出しておく
			if (m_view)
			{
				m_view->SetIsOpen(false);
				m_view->SetSelect(static_cast<ItemType>(m_selectIndex));
			}
			ApplyVolumesToView();
		}


		void SoundOptionController::Update()
		{
			// 入力 → View の順にして、このフレームの値を描画に反映する
			if (m_isOpen) UpdateInput();
			m_layout.Update();
		}


		void SoundOptionController::Render(RenderContext& rc)
		{
			m_layout.Render(rc);
		}


		void SoundOptionController::Open()
		{
			m_isOpen = true;
			Select(0);
			// ほかの所で音量が変わっていても、開いた時の値を出す
			ApplyVolumesToView();
			if (m_view) m_view->SetIsOpen(true);

			PlayDecideSE();
		}


		void SoundOptionController::Close()
		{
			m_isOpen = false;
			if (m_view) m_view->SetIsOpen(false);
		}


		void SoundOptionController::UpdateInput()
		{
			constexpr int itemCount = SoundOptionMenu::ITEM_COUNT;

			// 閉じる
			if (g_pad[0]->IsTrigger(enButtonB))
			{
				PlayDecideSE();
				Close();
				return;
			}

			// 項目を選ぶ(端まで行ったら反対側に戻る)
			if (g_pad[0]->IsTrigger(enButtonUp))
			{
				Select((m_selectIndex + itemCount - 1) % itemCount);
			}
			if (g_pad[0]->IsTrigger(enButtonDown))
			{
				Select((m_selectIndex + 1) % itemCount);
			}

			// 音量を変える
			UpdateVolumeInput();
		}


		void SoundOptionController::UpdateVolumeInput()
		{
			const float deltaTime = g_gameTime->GetFrameDeltaTime();
			m_seCoolTimer -= deltaTime;

			// 十字キーは、押した瞬間に 1 段階だけ動かす(細かく合わせる用)
			if (g_pad[0]->IsTrigger(enButtonRight)) ChangeVolume(+1);
			if (g_pad[0]->IsTrigger(enButtonLeft))  ChangeVolume(-1);

			// 続けて動かす速さ(-1.0〜1.0)を決める
			float speedRate = 0.0f;
			const bool isPressRight = g_pad[0]->IsPress(enButtonRight);
			const bool isPressLeft = g_pad[0]->IsPress(enButtonLeft);
			if (isPressRight != isPressLeft)
			{
				// 十字キーは、少し押し続けてから一番速く動く
				m_holdTimer += deltaTime;
				if (m_holdTimer >= HOLD_START_SEC) speedRate = isPressRight ? 1.0f : -1.0f;
			}
			else
			{
				m_holdTimer = 0.0f;

				// 左スティックは、倒した量に合わせた速さ(遊びの分を引いて 0.0〜1.0 にする)
				const float stickX = g_pad[0]->GetLStickXF();
				if (std::fabs(stickX) > STICK_DEAD_ZONE)
				{
					const float sign = stickX > 0.0f ? 1.0f : -1.0f;
					speedRate = sign * (std::fabs(stickX) - STICK_DEAD_ZONE) / (1.0f - STICK_DEAD_ZONE);
				}
			}

			// 離したら端数は捨てる(次に倒した時に、いきなり動かないように)
			if (speedRate == 0.0f)
			{
				m_volumeRemainder = 0.0f;
				return;
			}

			// 1 段階に満たない分は端数として残して、次のフレームに足す
			m_volumeRemainder += speedRate * VOLUME_SPEED_PER_SEC * deltaTime;
			const int step = static_cast<int>(m_volumeRemainder);
			if (step == 0) return;
			m_volumeRemainder -= static_cast<float>(step);
			ChangeVolume(step);
		}


		void SoundOptionController::Select(const int index)
		{
			m_selectIndex = index;
			if (m_view) m_view->SetSelect(static_cast<ItemType>(m_selectIndex));
		}


		void SoundOptionController::ChangeVolume(const int step)
		{
			const ItemType type = static_cast<ItemType>(m_selectIndex);

			const int beforeStep = ToVolumeStep(GetItemVolume(type));
			int volumeStep = beforeStep + step;
			volumeStep = TClamp<int>::Clamp(volumeStep, 0, SoundOptionMenu::VOLUME_STEP_COUNT);
			// 端で止まっている時は、何もしない(SE も鳴らさない)
			if (volumeStep == beforeStep) return;
			SetItemVolume(type, static_cast<float>(volumeStep) / SoundOptionMenu::VOLUME_STEP_COUNT);

			if (m_view) m_view->SetVolumeStep(type, volumeStep);

			// 変えた音量で、どのくらいの大きさかを聞かせる(BGMは鳴っているので、BGM の時は SE を鳴らさない)
			// ※ 続けて動かすと毎フレーム変わるので、間を空けて鳴らす
			if ((type == ItemType::Master || type == ItemType::SE) && m_seCoolTimer <= 0.0f)
			{
				PlayDecideSE();
				m_seCoolTimer = SE_INTERVAL_SEC;
			}
		}


		void SoundOptionController::ApplyVolumesToView()
		{
			if (m_view == nullptr) return;

			for (int i = 0; i < SoundOptionMenu::ITEM_COUNT; ++i)
			{
				const ItemType type = static_cast<ItemType>(i);
				m_view->SetVolumeStep(type, ToVolumeStep(GetItemVolume(type)));
			}
		}
	}
}
