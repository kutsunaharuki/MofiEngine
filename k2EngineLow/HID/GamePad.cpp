/*!
*@brief	パッド。
*/
#include "k2EngineLowPreCompile.h"
#include "GamePad.h"
#include <limits.h>

namespace nsK2EngineLow {
#define INPUT_DEADZONE  ( 0.24f * FLOAT(0x7FFF) )  // Default to 24% of the +/- 32767 range.   This is a reasonable default value but can be altered if needed.
	std::array<GamePad*, GamePad::CONNECT_PAD_MAX> g_pad;

	namespace {
		/** トリガーを「離した」と判定する押し込み量 */
		const int TRIGGER_RELEASE_THRESHOLD = 10;

		/*!
		*@brief	仮想ボタンとXBoxコントローラのボタンとの関連付けを表す構造体。
		*/
		struct VirtualPadToXPad {
			EnButton vButton;		//!<仮想ボタン。
			DWORD	 xButton;		//!<XBoxコントローラのボタン。
		};

		const VirtualPadToXPad vPadToXPadTable[enButtonNum] = {
			{ enButtonUp		, XINPUT_GAMEPAD_DPAD_UP },
			{ enButtonDown		, XINPUT_GAMEPAD_DPAD_DOWN },
			{ enButtonLeft		, XINPUT_GAMEPAD_DPAD_LEFT },
			{ enButtonRight		, XINPUT_GAMEPAD_DPAD_RIGHT },
			{ enButtonA			, XINPUT_GAMEPAD_A },
			{ enButtonB			, XINPUT_GAMEPAD_B },
			{ enButtonY			, XINPUT_GAMEPAD_Y },
			{ enButtonX			, XINPUT_GAMEPAD_X },
			{ enButtonSelect	, XINPUT_GAMEPAD_BACK },
			{ enButtonStart		, XINPUT_GAMEPAD_START },
			{ enButtonRB1		, XINPUT_GAMEPAD_RIGHT_SHOULDER },
			{ enButtonRB2		, 0 },
			{ enButtonRB3		, XINPUT_GAMEPAD_RIGHT_THUMB },
			{ enButtonLB1		, XINPUT_GAMEPAD_LEFT_SHOULDER },
			{ enButtonLB2		, 0 },
			{ enButtonLB3		, XINPUT_GAMEPAD_LEFT_THUMB },
		};
		/*!
		*@brief	仮想ボタンとキーボードとの関連付けを表す構造体。
		*/
		struct VirtualPadToKeyboard {
			EnButton vButton;		//!<仮想ボタン
			DWORD keyCoord1;		//!<キーボードのキーコード。
			DWORD keyCoord2;		//!<キーボードのキーコード。
		};
		const VirtualPadToKeyboard vPadToKeyboardTable[enButtonNum] = {
			{ enButtonUp		, VK_NUMPAD8,	'8' 		},
			{ enButtonDown		, VK_NUMPAD2,	'2' 		},
			{ enButtonLeft		, VK_NUMPAD4,	'4' 		},
			{ enButtonRight		, VK_NUMPAD6,	'6' 		},
			{ enButtonA			, 'J',			0xFFFFFFFF	},
			{ enButtonB			, 'K',			0xFFFFFFFF	},
			{ enButtonY			, 'I',			0xFFFFFFFF	},
			{ enButtonX			, 'L',			0xFFFFFFFF	},
			{ enButtonSelect	, VK_SPACE,		0xFFFFFFFF	},
			{ enButtonStart		, VK_RETURN,	0xFFFFFFFF	},
			{ enButtonRB1		, '7',			0xFFFFFFFF	},
			{ enButtonRB2		, '8',			0xFFFFFFFF	},
			{ enButtonRB3		, '9',			0xFFFFFFFF	},
			{ enButtonLB1		, 'B',			0xFFFFFFFF	},
			{ enButtonLB2		, 'N',			0xFFFFFFFF	},
			{ enButtonLB3		, 'M',			0xFFFFFFFF	},
		};
	}
	GamePad::EnXInputPadState GamePad::m_padStates[4] = { GamePad::EnXInputPadState::Undef };
	GamePad::GamePad()
	{
		memset(&m_state, 0, sizeof(m_state));
		memset(m_trigger, 0, sizeof(m_trigger));
		memset(m_press, 0, sizeof(m_press));
	}
	GamePad::~GamePad()
	{
	}
	void GamePad::BeginFrame()
	{
		//全て未定義にする。
		for (auto& padState : m_padStates) {
			padState = EnXInputPadState::Undef;
		}
	}
	void GamePad::UpdateCore(XINPUT_STATE xInputState)
	{
		for (const VirtualPadToXPad& vPadToXPad : vPadToXPadTable) {
			
			if (vPadToXPad.xButton == 0) continue;

			if (xInputState.Gamepad.wButtons & vPadToXPad.xButton) {
				m_trigger[vPadToXPad.vButton] = 1 ^ m_press[vPadToXPad.vButton];
				m_press[vPadToXPad.vButton] = 1;
			}
			else {
				m_trigger[vPadToXPad.vButton] = 0;
				m_press[vPadToXPad.vButton] = 0;
			}
		}

		// LB2 / RB2 はアナログなので 0 付近で値がブレる
		// 押すときは 30 を超えたら、離すときは 10 を下回ったら、境目をずらして、
		// 1回押しただけで何回も押したことにならないようにする
		auto updateAnalogTrigger = [&](EnButton button, BYTE value)
			{
				const BYTE threshold = m_press[button] ? TRIGGER_RELEASE_THRESHOLD : XINPUT_GAMEPAD_TRIGGER_THRESHOLD;

				if (value > threshold)
				{
					m_trigger[button] = 1 ^ m_press[button];
					m_press[button] = 1;
				}
				else
				{
					m_trigger[button] = 0;
					m_press[button] = 0;
				}
			};

		// 左トリガー
		updateAnalogTrigger(enButtonLB2, xInputState.Gamepad.bLeftTrigger);
		// 右トリガー
		updateAnalogTrigger(enButtonRB2, xInputState.Gamepad.bRightTrigger);


		if ((xInputState.Gamepad.sThumbLX < INPUT_DEADZONE &&
			xInputState.Gamepad.sThumbLX > -INPUT_DEADZONE) &&
			(xInputState.Gamepad.sThumbLY < INPUT_DEADZONE &&
				xInputState.Gamepad.sThumbLY > -INPUT_DEADZONE))
		{
			xInputState.Gamepad.sThumbLX = 0;
			xInputState.Gamepad.sThumbLY = 0;
			m_lStickX = 0.0f;
			m_lStickY = 0.0f;
		}
		else {
			//左スティックの入力量。
			if (xInputState.Gamepad.sThumbLX > 0) {
				m_lStickX = static_cast<float>(xInputState.Gamepad.sThumbLX) / SHRT_MAX;
			}
			else {
				m_lStickX = static_cast<float>(xInputState.Gamepad.sThumbLX) / -SHRT_MIN;
			}
			if (xInputState.Gamepad.sThumbLY > 0) {
				m_lStickY = static_cast<float>(xInputState.Gamepad.sThumbLY) / SHRT_MAX;
			}
			else {
				m_lStickY = static_cast<float>(xInputState.Gamepad.sThumbLY) / -SHRT_MIN;
			}

			// 入力量を正規化する。
			float t = sqrtf(m_lStickX * m_lStickX + m_lStickY * m_lStickY);
			if (t > 0.001f) {
				m_lStickX /= t;
				m_lStickY /= t;
			}
		}

		if ((xInputState.Gamepad.sThumbRX < INPUT_DEADZONE &&
			xInputState.Gamepad.sThumbRX > -INPUT_DEADZONE) &&
			(xInputState.Gamepad.sThumbRY < INPUT_DEADZONE &&
				xInputState.Gamepad.sThumbRY > -INPUT_DEADZONE))
		{
			xInputState.Gamepad.sThumbRX = 0;
			xInputState.Gamepad.sThumbRY = 0;
			m_rStickX = 0.0f;
			m_rStickY = 0.0f;
		}
		else {
			//右スティックの入力量。
			if (xInputState.Gamepad.sThumbRX > 0) {
				m_rStickX = static_cast<float>(xInputState.Gamepad.sThumbRX) / SHRT_MAX;
			}
			else {
				m_rStickX = static_cast<float>(xInputState.Gamepad.sThumbRX) / -SHRT_MIN;
			}
			if (xInputState.Gamepad.sThumbRY > 0) {
				m_rStickY = static_cast<float>(xInputState.Gamepad.sThumbRY) / SHRT_MAX;
			}
			else {
				m_rStickY = static_cast<float>(xInputState.Gamepad.sThumbRY) / -SHRT_MIN;
			}
			// 入力量を正規化する。
			float t = sqrtf(m_rStickX * m_rStickX + m_rStickY * m_rStickY);
			if (t > 0.001f) {
				m_rStickX /= t;
				m_rStickY /= t;
			}
		}
	}
	void GamePad::Update(const XINPUT_STATE& xInputState)
	{
		m_state.bConnected = true;
		UpdateCore(xInputState);
	}
	void GamePad::Update()
	{
		//アクティブパッドを探す。
		DWORD result = ERROR_DEVICE_NOT_CONNECTED;
		for (int i = m_padNo; i < MAX_PAD; i++) {
			if (m_padStates[i] == EnXInputPadState::Undef) {
				//このパッドは未調査。
				result = XInputGetState(i, &m_state.state);
				if (result == ERROR_SUCCESS) {
					//接続できた。
					m_padStates[i] = EnXInputPadState::Connect;
					break;
				}
				else {
					//繋がっていない。
					//次のパッドを調べる。
					m_padStates[i] = EnXInputPadState::Disconnect;
				}
			}
		}

		// 前のフレームに押していたか(押した瞬間かどうかを出すのに使う)
		// ※ パッドの更新で m_press が書きかわるので、先に残しておく
		int previousPress[enButtonNum];
		memcpy(previousPress, m_press, sizeof(m_press));

		if (result == ERROR_SUCCESS) {
			//接続されている。
			m_state.bConnected = true;
			UpdateCore(m_state.state);
		}
		else {
			//接続されていない場合はキーボードの入力でエミュレートする。
			if (m_state.bConnected) {
				//未接続になった。
				memset(&m_state, 0, sizeof(m_state));
			}
			// パッドの入力は無いことにする(下でキーボードの入力だけが入る)
			memset(m_trigger, 0, sizeof(m_trigger));
			memset(m_press, 0, sizeof(m_press));
			m_lStickX = 0.0f;
			m_lStickY = 0.0f;
			m_rStickX = 0.0f;
			m_rStickY = 0.0f;
		}

		// キーボードの入力も足す
		// ※ パッドがつながっていても、キーボードで動かせるようにする
		//    (ステージエディタをマウスとキーボードで触りながら、主人公も動かすため)

		// 右スティック(矢印キー)
		float keyRStickX = 0.0f;
		float keyRStickY = 0.0f;
		if (GetAsyncKeyState(VK_LEFT)) {
			keyRStickX = -1.0f;
		}
		else if (GetAsyncKeyState(VK_RIGHT)) {
			keyRStickX = 1.0f;
		}
		if (GetAsyncKeyState(VK_UP)) {
			keyRStickY = 1.0f;
		}
		else if (GetAsyncKeyState(VK_DOWN)) {
			keyRStickY = -1.0f;
		}
		// キーを押している時だけ、スティックの代わりにする(押していない時は、パッドのスティックをそのまま使う)
		float t = fabsf(keyRStickX) + fabsf(keyRStickY);
		if (t > 0.0f) {
			m_rStickX = keyRStickX / t;
			m_rStickY = keyRStickY / t;
		}

		// 左スティック(WASD)
		float keyLStickX = 0.0f;
		float keyLStickY = 0.0f;
		if (GetAsyncKeyState('A')) {
			keyLStickX = -1.0f;
		}
		else if (GetAsyncKeyState('D')) {
			keyLStickX = 1.0f;
		}
		if (GetAsyncKeyState('W')) {
			keyLStickY = 1.0f;
		}
		else if (GetAsyncKeyState('S')) {
			keyLStickY = -1.0f;
		}
		t = fabsf(keyLStickX) + fabsf(keyLStickY);
		if (t > 0.0f) {
			m_lStickX = keyLStickX / t;
			m_lStickY = keyLStickY / t;
		}

		// ボタン(パッドとキーボードのどちらかで押していれば、押したことにする)
		for (const VirtualPadToKeyboard& vPadToKeyboard : vPadToKeyboardTable) {
			const bool isKeyDown = GetAsyncKeyState(vPadToKeyboard.keyCoord1)
				|| (vPadToKeyboard.keyCoord2 != 0xFFFFFFFF && GetAsyncKeyState(vPadToKeyboard.keyCoord2));
			const int press = (m_press[vPadToKeyboard.vButton] != 0 || isKeyDown) ? 1 : 0;
			// 前のフレームに押していなくて、今押していたら、押した瞬間
			m_trigger[vPadToKeyboard.vButton] = press & (1 ^ previousPress[vPadToKeyboard.vButton]);
			m_press[vPadToKeyboard.vButton] = press;
		}
	}
}
