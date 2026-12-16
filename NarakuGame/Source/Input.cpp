#include "Input.h"
#include "InputConfig.h"
#include "imgui.h"
#include "imgui_internal.h"
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
#include <Xinput.h>
#include <cmath>
#include <algorithm>

#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "Xinput.lib")

// --- グローバル状態 ---
static BYTE g_keyTable[256]{};
// g_oldTable は g_oldTableを保持し、処理結果として呼び出し元へ返す。
static BYTE g_oldTable[256]{};
// g_padState は g_padStateを保持し、処理結果として呼び出し元へ返す。
static XINPUT_STATE g_padState{};
// g_oldPadState は g_oldPadStateを保持し、条件を満たすか判定するために使う。
static XINPUT_STATE g_oldPadState{};
// g_padConnected は g_padConnectedのフラグ。条件分岐の切り替えに使う。
static bool g_padConnected = false;
// g_xinputUserIndex は xinput User インデックスを保持し、一覧から対象を特定するために使う。
static DWORD g_xinputUserIndex = XUSER_MAX_COUNT;

// g_pDirectInput は p Direct 入力を保持し、処理結果として呼び出し元へ返す。
static LPDIRECTINPUT8 g_pDirectInput = nullptr;
// g_pDirectInputPad は p Direct 入力 Padを保持し、処理結果として呼び出し元へ返す。
static LPDIRECTINPUTDEVICE8 g_pDirectInputPad = nullptr;
// g_diPadState は g_diPadStateを保持し、処理結果として呼び出し元へ返す。
static DIJOYSTATE2 g_diPadState{};
// g_oldDiPadState は g_oldDiPadStateを保持し、条件を満たすか判定するために使う。
static DIJOYSTATE2 g_oldDiPadState{};
// g_diPadConnected は g_diPadConnectedのフラグ。条件分岐の切り替えに使う。
static bool g_diPadConnected = false;

// g_inputWindow は 入力 ウィンドウを保持し、処理結果として呼び出し元へ返す。
static HWND g_inputWindow = nullptr;
// g_mousePos は mouse 位置を保持し、処理結果として呼び出し元へ返す。
static POINT g_mousePos{};
// g_oldMousePos は old Mouse 位置を作業値として保持し、処理中に更新する。
static POINT g_oldMousePos{};
// g_mouseLeftDown は g_mouseLeftDownのフラグ。判定結果として呼び出し元に返す。
static bool g_mouseLeftDown = false;
// g_oldMouseLeftDown は g_oldMouseLeftDownのフラグ。判定結果として呼び出し元に返す。
static bool g_oldMouseLeftDown = false;
// g_mouseRightDown は g_mouseRightDownのフラグ。判定結果として呼び出し元に返す。
static bool g_mouseRightDown = false;
// g_oldMouseRightDown は g_oldMouseRightDownのフラグ。判定結果として呼び出し元に返す。
static bool g_oldMouseRightDown = false;
// g_mouseMiddleDown は g_mouseMiddleDownのフラグ。判定結果として呼び出し元に返す。
static bool g_mouseMiddleDown = false;
// g_oldMouseMiddleDown は g_oldMouseMiddleDownのフラグ。判定結果として呼び出し元に返す。
static bool g_oldMouseMiddleDown = false;
// g_mouseWheelDelta は mouse Wheel 差分を保持し、処理結果として呼び出し元へ返す。
static float g_mouseWheelDelta = 0.0f;
// g_mouseWheelAccumulated は g_mouseWheelAccumulatedを作業値として保持し、処理中に更新する。
static float g_mouseWheelAccumulated = 0.0f;

// g_inputKeyboardMouseMs は 入力 Keyboard Mouse Msを保持し、処理結果として呼び出し元へ返す。
static float g_inputKeyboardMouseMs = 0.0f;
// g_inputXInputMs は 入力 X座標 入力 Msを保持し、処理結果として呼び出し元へ返す。
static float g_inputXInputMs = 0.0f;
// g_inputDirectInputMs は 入力 Direct 入力 Msを保持し、処理結果として呼び出し元へ返す。
static float g_inputDirectInputMs = 0.0f;

// g_lastActiveDevice は 末尾 有効 デバイスを保持し、処理結果として呼び出し元へ返す。
static ActiveInputDevice g_lastActiveDevice = ActiveInputDevice::KeyboardMouse;
// g_inputGuardActive は 入力 Guard 有効のフラグ。条件分岐の切り替えに使う。
static bool g_inputGuardActive = false;
// g_inputCaptureActive は 入力 Capture 有効のフラグ。条件分岐の切り替えに使う。
static bool g_inputCaptureActive = false;
// g_lastPadWasDirectInput は 末尾 Pad Was Direct 入力のフラグ。判定結果として呼び出し元に返す。
static bool g_lastPadWasDirectInput = false;

namespace
{
	// Valを許容範囲へ収める。
	template<typename T>
	constexpr T ClampVal(T v, T lo, T hi)
	{
		return (v < lo) ? lo : (v > hi) ? hi : v;
	}

	// kStickDeadZone は kStickDeadZoneを保持し、処理結果として呼び出し元へ返す。
	const SHORT kStickDeadZone = XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
	// kRightStickDeadZone は kRightStickDeadZoneを保持し、処理結果として呼び出し元へ返す。
	const SHORT kRightStickDeadZone = XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE;
	// kTriggerThreshold は k Trigger 閾値を保持し、処理結果として呼び出し元へ返す。
	const BYTE kTriggerThreshold = XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
	// kStickPressThreshold は k Stick Press 閾値を保持し、関連する処理で状態や値を参照するために使う。
	const float kStickPressThreshold = 0.35f;
	// kDirectInputAxisRange は k Direct 入力 軸 範囲を保持し、処理結果として呼び出し元へ返す。
	const LONG kDirectInputAxisRange = 1000;
	// kDirectInputDeadZone は k Direct 入力 Dead Zoneを保持し、処理結果として呼び出し元へ返す。
	const LONG kDirectInputDeadZone = 250;
	// kDirectInputRetryIntervalMs は k Direct 入力 Retry Interval Msを保持し、関連する処理で状態や値を参照するために使う。
	const ULONGLONG kDirectInputRetryIntervalMs = 1000;
	// g_nextDirectInputEnumTick は 次 Direct 入力 Enum Tickを保持し、条件を満たすか判定するために使う。
	ULONGLONG g_nextDirectInputEnumTick = 0;

	// QueryPerformanceCounterを処理する。
	double QueryPerfMs()
	{
		// freq は freqを保持し、処理結果として呼び出し元へ返す。
		static LARGE_INTEGER freq = [] {
			// f は fを保持し、処理結果として呼び出し元へ返す。
			LARGE_INTEGER f{};
			QueryPerformanceFrequency(&f);
			return f;
		}();
		// now は nowを保持し、処理結果として呼び出し元へ返す。
		LARGE_INTEGER now{};
		QueryPerformanceCounter(&now);
		return static_cast<double>(now.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart);
	}

	// Thumb 軸を正規化する。
	float NormalizeThumbAxis(SHORT value, SHORT deadZone)
	{
		if (value > deadZone)
		{
			return static_cast<float>(value - deadZone) / static_cast<float>(32767 - deadZone);
		}

		if (value < -deadZone)
		{
			return static_cast<float>(value + deadZone) / static_cast<float>(32768 - deadZone);
		}

		return 0.0f;
	}

	// Direct 入力 軸を正規化する。
	float NormalizeDirectInputAxis(LONG value)
	{
		if (value > kDirectInputDeadZone)
		{
			return static_cast<float>(value - kDirectInputDeadZone) /
				static_cast<float>(kDirectInputAxisRange - kDirectInputDeadZone);
		}

		if (value < -kDirectInputDeadZone)
		{
			return static_cast<float>(value + kDirectInputDeadZone) /
				static_cast<float>(kDirectInputAxisRange - kDirectInputDeadZone);
		}

		return 0.0f;
	}

	// Raw_Keyboard_Pressに該当するか判定する。
	bool IsRawKeyboardPress(BYTE key)
	{
		return (g_keyTable[key] & 0x80) != 0;
	}

	// Raw_Keyboard_Triggerに該当するか判定する。
	bool IsRawKeyboardTrigger(BYTE key)
	{
		return ((g_keyTable[key] ^ g_oldTable[key]) & g_keyTable[key] & 0x80) != 0;
	}

	// Raw_Keyboard_Releaseに該当するか判定する。
	bool IsRawKeyboardRelease(BYTE key)
	{
		return ((g_keyTable[key] ^ g_oldTable[key]) & g_oldTable[key] & 0x80) != 0;
	}

	// Pad ボタン Downに該当するか判定する。
	bool IsPadButtonDown(const XINPUT_STATE& state, WORD button)
	{
		return (state.Gamepad.wButtons & button) != 0;
	}

	// Direct 入力 ボタン Downに該当するか判定する。
	bool IsDirectInputButtonDown(const DIJOYSTATE2& state, int buttonIndex)
	{
		if (buttonIndex < 0 || buttonIndex >= 128) return false;
		return (state.rgbButtons[buttonIndex] & 0x80) != 0;
	}

	// Direct 入力 Pov Directionに該当するか判定する。
	bool IsDirectInputPovDirection(const DIJOYSTATE2& state, int direction)
	{
		// pov は povを保持し、処理結果として呼び出し元へ返す。
		const DWORD pov = state.rgdwPOV[0];

		if (LOWORD(pov) == 0xFFFF) return false;

		// (direction) に応じて 0 と 1 と 2 と 3 と 既定値 などの処理を振り分ける。
		switch (direction)
		{
		case 0: return (pov == 0 || pov == 4500 || pov == 31500);         // 上
		case 1: return (pov == 18000 || pov == 13500 || pov == 22500);   // 下
		case 2: return (pov == 27000 || pov == 22500 || pov == 31500);   // 左
		case 3: return (pov == 9000 || pov == 4500 || pov == 13500);     // 右
		default: return false;
		}
	}

	// Microsoft推奨: DirectInput列挙時にXInputデバイスを除外するためのチェック
	bool IsXInputDevice(const DIDEVICEINSTANCE* pDevInst)
	{
		// 1. デバイス名に Xbox や XInput が含まれているかをチェック
		if (pDevInst->tszProductName[0] != 0)
		{
			// prodName は prod 名前を保持し、条件を満たすか判定するために使う。
			std::string prodName = pDevInst->tszProductName;
			std::transform(prodName.begin(), prodName.end(), prodName.begin(), ::tolower);

			if (prodName.find("xbox") != std::string::npos || prodName.find("xinput") != std::string::npos)
			{
				return true;
			}
		}

		// 2. RawInput APIで "IG_" を含むかチェック
		UINT nDevices = 0;

		if (GetRawInputDeviceList(nullptr, &nDevices, sizeof(RAWINPUTDEVICELIST)) != 0 || nDevices == 0)
		{
			return false;
		}

		// dev 一覧を用意する。
		std::vector<RAWINPUTDEVICELIST> devList(nDevices);

		if (GetRawInputDeviceList(devList.data(), &nDevices, sizeof(RAWINPUTDEVICELIST)) == static_cast<UINT>(-1))
		{
			return false;
		}

		// dev 一覧の要素数分を順に処理する。各回で Raw 入力 デバイス 情報 Aを取得する。snprintfを処理する。
		for (const auto& dev : devList)
		{
			if (dev.dwType != RIM_TYPEHID) continue;

			// nameLengthを用意する。
			// nameLength は 名前 長さを保持し、条件を満たすか判定するために使う。
			UINT nameLength = 0;
			GetRawInputDeviceInfoA(dev.hDevice, RIDI_DEVICENAME, nullptr, &nameLength);

			if (nameLength == 0) continue;

			// devNameを用意する。
			// devName は dev 名前を保持し、条件を満たすか判定するために使う。
			std::string devName(nameLength, '\0');

			if (GetRawInputDeviceInfoA(dev.hDevice, RIDI_DEVICENAME, &devName[0], &nameLength) != static_cast<UINT>(-1))
			{
				if (devName.find("IG_") != std::string::npos)
				{
					// DirectInputデバイスのVID/PIDとRawInputのVID/PIDが一致するか判定
					DWORD vid = LOWORD(pDevInst->guidProduct.Data1);
					// pid は HIWORD から取得した pid。snprintf に渡すときに使う。
					DWORD pid = HIWORD(pDevInst->guidProduct.Data1);
					// vidPidStr は vidPidStrを保持し、条件を満たすか判定するために使う。
					char vidPidStr[64];
					snprintf(vidPidStr, sizeof(vidPidStr), "VID_%04X&PID_%04X", vid, pid);

					if (devName.find(vidPidStr) != std::string::npos)
					{
						return true;
					}
				}
			}
		}

		// falseを返す。
		return false;
	}

	// 入力 ウィンドウを取得する。
	HWND GetInputWindow()
	{
		if (g_inputWindow && IsWindow(g_inputWindow)) return g_inputWindow;
		// hWnd は GetActiveWindow から取得した hWnd。処理結果として呼び出し元に返す。
		HWND hWnd = GetActiveWindow();

		if (!hWnd) hWnd = GetForegroundWindow();
		if (!hWnd) hWnd = GetFocus();
		if (hWnd) g_inputWindow = hWnd;
		return hWnd;
	}

	// Cursor_Posを取得する。ScreenToClientを処理する。
	POINT QueryMousePosition()
	{
		// pt は ptを保持し、処理結果として呼び出し元へ返す。
		POINT pt{};
		::GetCursorPos(&pt);
		// hWnd は GetInputWindow から取得した hWnd。後続処理を続けられるか判定するために使う。
		HWND hWnd = GetInputWindow();

		if (hWnd) ::ScreenToClient(hWnd, &pt);
		return pt;
	}

	// Direct 入力 軸 範囲を設定する。
	bool SetDirectInputAxisRange(LPDIRECTINPUTDEVICE8 device, DWORD objectOffset)
	{
		if (!device) return false;
		// range は 範囲を保持し、SetProperty に渡すときに使う。
		DIPROPRANGE range{};
		range.diph.dwSize = sizeof(range);
		range.diph.dwHeaderSize = sizeof(range.diph);
		range.diph.dwHow = DIPH_BYOFFSET;
		range.diph.dwObj = objectOffset;
		range.lMin = -kDirectInputAxisRange;
		range.lMax = kDirectInputAxisRange;
		return SUCCEEDED(device->SetProperty(DIPROP_RANGE, &range.diph));
	}

	// Direct 入力 Padのリソースを解放する。
	void ReleaseDirectInputPad()
	{
		if (g_pDirectInputPad)
		{
			g_pDirectInputPad->Unacquire();
			g_pDirectInputPad->Release();
			g_pDirectInputPad = nullptr;
		}

		g_diPadConnected = false;
		ZeroMemory(&g_diPadState, sizeof(g_diPadState));
	}

	// EnsureDirectInputCreated の条件を判定して結果を返す。
	bool EnsureDirectInputCreated()
	{
		if (g_pDirectInput) return true;
		return SUCCEEDED(DirectInput8Create(
			GetModuleHandle(nullptr),
			DIRECTINPUT_VERSION,
			IID_IDirectInput8,
			reinterpret_cast<void**>(&g_pDirectInput),
			nullptr)) && g_pDirectInput;
	}

	// Releaseを処理する。Direct 入力 軸 範囲を設定する。
	BOOL CALLBACK EnumGameControllerCallback(const DIDEVICEINSTANCE* instance, VOID* context)
	{
		if (!g_pDirectInput || g_pDirectInputPad) return DIENUM_STOP;

		// XInputデバイスであれば除外（二重列挙・二重入力を防ぐ）
		if (IsXInputDevice(instance))
		{
			return DIENUM_CONTINUE;
		}

		// hWndを用意する。
		// hWnd は hWndを保持し、条件を満たすか判定するために使う。
		HWND hWnd = static_cast<HWND>(context);
		// device は デバイスを保持し、条件を満たすか判定するために使う。
		LPDIRECTINPUTDEVICE8 device = nullptr;

		if (FAILED(g_pDirectInput->CreateDevice(instance->guidInstance, &device, nullptr)) || !device)
		{
			return DIENUM_CONTINUE;
		}

		// 条件 (FAILED(device->SetDataFormat(&c_dfDIJoystick2))) を確認する。
		if (FAILED(device->SetDataFormat(&c_dfDIJoystick2)))
		{
			device->Release();
			return DIENUM_CONTINUE;
		}

		// 条件 (FAILED(device->SetCooperativeLevel(hWnd, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE))) を確認する。
		if (FAILED(device->SetCooperativeLevel(hWnd, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE)))
		{
			device->Release();
			return DIENUM_CONTINUE;
		}

		// Direct 入力 軸 範囲を設定する。
		SetDirectInputAxisRange(device, DIJOFS_X);
		SetDirectInputAxisRange(device, DIJOFS_Y);
		SetDirectInputAxisRange(device, DIJOFS_Z);
		SetDirectInputAxisRange(device, DIJOFS_RX);
		SetDirectInputAxisRange(device, DIJOFS_RY);
		SetDirectInputAxisRange(device, DIJOFS_RZ);
		device->Acquire();

		// p Direct 入力 Padを更新する。
		g_pDirectInputPad = device;
		return DIENUM_STOP;
	}

	// Enumerate Direct 入力 Padの条件を満たす場合に処理する。
	bool TryEnumerateDirectInputPad()
	{
		if (g_pDirectInputPad) return true;

		// nowTickを用意する。
		// nowTick は GetTickCount64 から取得した nowTick。後続処理を続けられるか判定するために使う。
		const ULONGLONG nowTick = GetTickCount64();

		if (nowTick < g_nextDirectInputEnumTick) return false;

		// hWndを用意する。
		// hWnd は GetInputWindow から取得した hWnd。後続処理を続けられるか判定するために使う。
		HWND hWnd = GetInputWindow();

		if (!hWnd || !EnsureDirectInputCreated())
		{
			g_nextDirectInputEnumTick = nowTick + kDirectInputRetryIntervalMs;
			return false;
		}

		// EnumDevicesを処理する。
		g_pDirectInput->EnumDevices(DI8DEVCLASS_GAMECTRL, EnumGameControllerCallback, hWnd, DIEDFL_ATTACHEDONLY);
		g_nextDirectInputEnumTick = g_pDirectInputPad ? 0 : (nowTick + kDirectInputRetryIntervalMs);
		return g_pDirectInputPad != nullptr;
	}

	// Direct 入力 Pad 状態を読み取る。
	HRESULT ReadDirectInputPadState(DIJOYSTATE2* outState)
	{
		if (!g_pDirectInputPad || !outState) return E_FAIL;

		// hrを用意する。
		// hr は Poll から取得した hr。処理結果として呼び出し元に返す。
		HRESULT hr = g_pDirectInputPad->Poll();

		if (FAILED(hr))
		{
			hr = g_pDirectInputPad->Acquire();

			// 条件 (hr == DIERR_INPUTLOST) を満たす間繰り返す。各回で hrを更新する。
			while (hr == DIERR_INPUTLOST)
			{
				hr = g_pDirectInputPad->Acquire();
			}

			if (FAILED(hr)) return hr;
			hr = g_pDirectInputPad->Poll();

			if (FAILED(hr)) return hr;
		}

		// g_pDirectInputPad->GetDeviceState(sizeof(*outState), outState)を返す。
		return g_pDirectInputPad->GetDeviceState(sizeof(*outState), outState);
	}

	// Direct 入力 状態の状態を進める。
	void UpdateDirectInputState()
	{
		// hadConnection は hadConnectionのフラグ。条件分岐の切り替えに使う。
		const bool hadConnection = g_diPadConnected;

		if (!TryEnumerateDirectInputPad())
		{
			g_diPadConnected = false;
			ZeroMemory(&g_diPadState, sizeof(g_diPadState));
			return;
		}

		// 状態を用意する。
		// state は stateを保持し、ReadDirectInputPadState に渡すときに使う。
		DIJOYSTATE2 state{};
		// hr は ReadDirectInputPadState から取得した hr。後続処理を続けられるか判定するために使う。
		HRESULT hr = ReadDirectInputPadState(&state);

		if (FAILED(hr))
		{
			ReleaseDirectInputPad();

			if (!TryEnumerateDirectInputPad()) return;
			hr = ReadDirectInputPadState(&state);
		}

		// 条件 (SUCCEEDED(hr)) を確認する。
		if (SUCCEEDED(hr))
		{
			g_diPadConnected = true;
			g_diPadState = state;

			if (!hadConnection) g_oldDiPadState = state;
		}
		else
		{
			ReleaseDirectInputPad();
		}
	}

	// X 入力 状態の状態を進める。
	void UpdateXInputState()
	{
		// hadConnection は hadConnectionのフラグ。条件分岐の切り替えに使う。
		const bool hadConnection = g_padConnected;
		// previousIndex は 直前 インデックスを保持し、一覧から対象を特定するために使う。
		const DWORD previousIndex = g_xinputUserIndex;
		// resolvedState は resolvedStateを作業値として保持し、処理中に更新する。
		XINPUT_STATE resolvedState{};
		// resolvedIndex は resolved インデックスを保持し、一覧から対象を特定するために使う。
		DWORD resolvedIndex = XUSER_MAX_COUNT;

		// try Get 状態を用意する。
		// tryGetState は tryGetStateを保持し、条件を満たすか判定するために使う。
		auto tryGetState = [&](DWORD userIndex) -> bool
		{
			// state は stateを保持し、条件を満たすか判定するために使う。
			XINPUT_STATE state{};

			if (XInputGetState(userIndex, &state) != ERROR_SUCCESS) return false;
			resolvedState = state;
			resolvedIndex = userIndex;
			return true;
		};

		// 条件 (previousIndex < XUSER_MAX_COUNT) を確認する。
		if (previousIndex < XUSER_MAX_COUNT)
		{
			tryGetState(previousIndex);
		}

		if (resolvedIndex == XUSER_MAX_COUNT)
		{
			// userIndexがXUSER_MAX_COUNT未満の範囲を順に処理する。
			for (DWORD userIndex = 0; userIndex < XUSER_MAX_COUNT; ++userIndex)
			{
				if (userIndex == previousIndex) continue;
				if (tryGetState(userIndex)) break;
			}
		}

		// 条件 (resolvedIndex < XUSER_MAX_COUNT) を確認する。
		if (resolvedIndex < XUSER_MAX_COUNT)
		{
			g_padConnected = true;
			g_xinputUserIndex = resolvedIndex;
			g_padState = resolvedState;

			if (!hadConnection || previousIndex != resolvedIndex) g_oldPadState = resolvedState;
		}
		else
		{
			g_padConnected = false;
			g_xinputUserIndex = XUSER_MAX_COUNT;
			ZeroMemory(&g_padState, sizeof(g_padState));

			if (!hadConnection) ZeroMemory(&g_oldPadState, sizeof(g_oldPadState));
		}
	}

	// --- 内部判定関数 ---
	bool CheckKbmCodeDown(int code)
	{
		if (code == 0) return false;
		if (code == MOUSE_BUTTON_LEFT) return g_mouseLeftDown;
		if (code == MOUSE_BUTTON_RIGHT) return g_mouseRightDown;
		if (code == MOUSE_BUTTON_MIDDLE) return g_mouseMiddleDown;
		if (code >= 1 && code < 256) return IsRawKeyboardPress(static_cast<BYTE>(code));
		return false;
	}

	// Kbm_Code_Oldを検査する。
	bool CheckKbmCodeOld(int code)
	{
		if (code == 0) return false;
		if (code == MOUSE_BUTTON_LEFT) return g_oldMouseLeftDown;
		if (code == MOUSE_BUTTON_RIGHT) return g_oldMouseRightDown;
		if (code == MOUSE_BUTTON_MIDDLE) return g_oldMouseMiddleDown;
		if (code >= 1 && code < 256) return (g_oldTable[code] & 0x80) != 0;
		return false;
	}

	// X 入力 Code Downを検査する。
	bool CheckXInputCodeDown(int code, const XINPUT_STATE& state)
	{
		if (code == 0) return false;
		if (code == XINPUT_VIRTUAL_LT) return state.Gamepad.bLeftTrigger > kTriggerThreshold;
		if (code == XINPUT_VIRTUAL_RT) return state.Gamepad.bRightTrigger > kTriggerThreshold;
		return (state.Gamepad.wButtons & static_cast<WORD>(code)) != 0;
	}

	// D 入力 Code Downを検査する。
	bool CheckDInputCodeDown(int code, const DIJOYSTATE2& state)
	{
		if (code < 0) return false;
		if (code >= DINPUT_BUTTON_BASE && code < DINPUT_BUTTON_BASE + 32)
		{
			return IsDirectInputButtonDown(state, code - DINPUT_BUTTON_BASE);
		}

		if (code == DINPUT_POV_UP) return IsDirectInputPovDirection(state, 0);
		if (code == DINPUT_POV_DOWN) return IsDirectInputPovDirection(state, 1);
		if (code == DINPUT_POV_LEFT) return IsDirectInputPovDirection(state, 2);
		if (code == DINPUT_POV_RIGHT) return IsDirectInputPovDirection(state, 3);
		if (code == DINPUT_AXIS_Z_POS) return state.lZ > kDirectInputDeadZone;
		if (code == DINPUT_AXIS_Z_NEG) return state.lZ < -kDirectInputDeadZone;
		if (code == DINPUT_AXIS_RZ_POS) return state.lRz > kDirectInputDeadZone;
		if (code == DINPUT_AXIS_RZ_NEG) return state.lRz < -kDirectInputDeadZone;
		return false;
	}

	// 操作 Press Internalを検査する。
	bool CheckActionPressInternal(GameAction action)
	{
		const InputConfig& cfg = InputConfig::GetInstance();
		// kbmCode は GetBinding から取得した kbmCode。後続処理を続けられるか判定するために使う。
		const int kbmCode = cfg.GetBinding(action, 0);

		if (CheckKbmCodeDown(kbmCode)) return true;

		// 条件 (g_padConnected) を確認する。
		if (g_padConnected)
		{
			// xinCode は GetBinding から取得した xinCode。後続処理を続けられるか判定するために使う。
			const int xinCode = cfg.GetBinding(action, 1);

			if (CheckXInputCodeDown(xinCode, g_padState)) return true;
		}

		// 条件 (g_diPadConnected) を確認する。
		if (g_diPadConnected)
		{
			// dinCode は GetBinding から取得した dinCode。後続処理を続けられるか判定するために使う。
			const int dinCode = cfg.GetBinding(action, 2);

			if (CheckDInputCodeDown(dinCode, g_diPadState)) return true;
		}

		// falseを返す。
		return false;
	}

	// 操作 Trigger Internalを検査する。
	bool CheckActionTriggerInternal(GameAction action)
	{
		const InputConfig& cfg = InputConfig::GetInstance();
		// kbmCode は GetBinding から取得した kbmCode。後続処理を続けられるか判定するために使う。
		const int kbmCode = cfg.GetBinding(action, 0);

		if (CheckKbmCodeDown(kbmCode) && !CheckKbmCodeOld(kbmCode)) return true;

		// 条件 (g_padConnected) を確認する。
		if (g_padConnected)
		{
			// xinCode は GetBinding から取得した xinCode。後続処理を続けられるか判定するために使う。
			const int xinCode = cfg.GetBinding(action, 1);

			if (CheckXInputCodeDown(xinCode, g_padState) && !CheckXInputCodeDown(xinCode, g_oldPadState)) return true;
		}

		// 条件 (g_diPadConnected) を確認する。
		if (g_diPadConnected)
		{
			// dinCode は GetBinding から取得した dinCode。後続処理を続けられるか判定するために使う。
			const int dinCode = cfg.GetBinding(action, 2);

			if (CheckDInputCodeDown(dinCode, g_diPadState) && !CheckDInputCodeDown(dinCode, g_oldDiPadState)) return true;
		}

		// falseを返す。
		return false;
	}

	// 操作 Release Internalを検査する。
	bool CheckActionReleaseInternal(GameAction action)
	{
		const InputConfig& cfg = InputConfig::GetInstance();
		// kbmCode は GetBinding から取得した kbmCode。後続処理を続けられるか判定するために使う。
		const int kbmCode = cfg.GetBinding(action, 0);

		if (!CheckKbmCodeDown(kbmCode) && CheckKbmCodeOld(kbmCode)) return true;

		// 条件 (g_padConnected) を確認する。
		if (g_padConnected)
		{
			// xinCode は GetBinding から取得した xinCode。後続処理を続けられるか判定するために使う。
			const int xinCode = cfg.GetBinding(action, 1);

			if (!CheckXInputCodeDown(xinCode, g_padState) && CheckXInputCodeDown(xinCode, g_oldPadState)) return true;
		}

		// 条件 (g_diPadConnected) を確認する。
		if (g_diPadConnected)
		{
			// dinCode は GetBinding から取得した dinCode。後続処理を続けられるか判定するために使う。
			const int dinCode = cfg.GetBinding(action, 2);

			if (!CheckDInputCodeDown(dinCode, g_diPadState) && CheckDInputCodeDown(dinCode, g_oldDiPadState)) return true;
		}

		// falseを返す。
		return false;
	}

	// 画面遷移に使うよう設定されたアクション入力がすべて離されているかをチェック
	bool AreAllMajorButtonsReleased()
	{
		const InputConfig& config = InputConfig::GetInstance();

		// actionIndexがstatic_cast<int>(GameAction::Count)未満の範囲を順に処理する。
		for (int actionIndex = 0; actionIndex < static_cast<int>(GameAction::Count); ++actionIndex)
		{
			// action は 操作を保持し、条件を満たすか判定するために使う。
			const GameAction action = static_cast<GameAction>(actionIndex);

			if (CheckKbmCodeDown(config.GetBinding(action, 0)))
			{
				return false;
			}

			if (g_padConnected && CheckXInputCodeDown(config.GetBinding(action, 1), g_padState))
			{
				return false;
			}

			if (g_diPadConnected && CheckDInputCodeDown(config.GetBinding(action, 2), g_diPadState))
			{
				return false;
			}
		}

		return true;
	}
}

// 入力を初期化する。
HRESULT InitInput(HWND hWnd)
{
	g_inputWindow = hWnd;
	GetKeyboardState(g_keyTable);
	memcpy_s(g_oldTable, sizeof(g_oldTable), g_keyTable, sizeof(g_keyTable));

	// X 入力 状態の状態を進める。
	UpdateXInputState();
	g_oldPadState = g_padState;

	// Enumerate Direct 入力 Padの条件を満たす場合に処理する。
	TryEnumerateDirectInputPad();
	UpdateDirectInputState();
	g_oldDiPadState = g_diPadState;

	// g_mousePosを更新する。
	g_mousePos = QueryMousePosition();
	g_oldMousePos = g_mousePos;
	g_mouseLeftDown = (::GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
	g_oldMouseLeftDown = g_mouseLeftDown;
	g_mouseRightDown = (::GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
	g_oldMouseRightDown = g_mouseRightDown;
	g_mouseMiddleDown = (::GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0;
	g_oldMouseMiddleDown = g_mouseMiddleDown;

	// S_OKを返す。
	return S_OK;
}

// 入力を終了処理で解放する。
void UninitInput()
{
	ReleaseDirectInputPad();

	if (g_pDirectInput)
	{
		g_pDirectInput->Release();
		g_pDirectInput = nullptr;
	}

	g_inputWindow = nullptr;
	g_xinputUserIndex = XUSER_MAX_COUNT;
	g_padConnected = false;
	ZeroMemory(&g_padState, sizeof(g_padState));
	ZeroMemory(&g_oldPadState, sizeof(g_oldPadState));
}

// 入力の状態を進める。
void UpdateInput()
{
	// sectionStart は QueryPerfMs から取得した section 開始。処理に合わせて更新する。
	double sectionStart = QueryPerfMs();
	memcpy_s(g_oldTable, sizeof(g_oldTable), g_keyTable, sizeof(g_keyTable));
	GetKeyboardState(g_keyTable);

	// g_oldMousePosを更新する。
	g_oldMousePos = g_mousePos;
	g_oldMouseLeftDown = g_mouseLeftDown;
	g_oldMouseRightDown = g_mouseRightDown;
	g_oldMouseMiddleDown = g_mouseMiddleDown;
	g_mousePos = QueryMousePosition();
	g_mouseLeftDown = (::GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
	g_mouseRightDown = (::GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
	g_mouseMiddleDown = (::GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0;
	g_mouseWheelDelta = g_mouseWheelAccumulated;
	g_mouseWheelAccumulated = 0.0f;
	g_inputKeyboardMouseMs = static_cast<float>(QueryPerfMs() - sectionStart);

	// section 開始を更新する。
	sectionStart = QueryPerfMs();
	g_oldPadState = g_padState;
	UpdateXInputState();
	g_inputXInputMs = static_cast<float>(QueryPerfMs() - sectionStart);

	// section 開始を更新する。
	sectionStart = QueryPerfMs();
	g_oldDiPadState = g_diPadState;
	UpdateDirectInputState();
	g_inputDirectInputMs = static_cast<float>(QueryPerfMs() - sectionStart);

	// 直近のアクティブデバイス判定
	bool anyKbm = (g_mousePos.x != g_oldMousePos.x || g_mousePos.y != g_oldMousePos.y ||
		g_mouseLeftDown || g_mouseRightDown || g_mouseMiddleDown || g_mouseWheelDelta != 0.0f);
	if (!anyKbm)
	{
		// iが256未満の範囲を順に処理する。各回で anyKbmを更新する。
		// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
		for (int i = 0; i < 256; ++i)
		{
			if (IsRawKeyboardTrigger(static_cast<BYTE>(i))) { anyKbm = true; break; }
		}
	}

	if (anyKbm) g_lastActiveDevice = ActiveInputDevice::KeyboardMouse;

	// any X 入力を用意する。
	// anyXInput は any X座標 入力のフラグ。条件分岐の切り替えに使う。
	bool anyXInput = false;

	if (g_padConnected)
	{
		if (g_padState.Gamepad.wButtons != 0 ||
			g_padState.Gamepad.bLeftTrigger > kTriggerThreshold ||
			g_padState.Gamepad.bRightTrigger > kTriggerThreshold ||
			std::abs(g_padState.Gamepad.sThumbLX) > kStickDeadZone ||
			std::abs(g_padState.Gamepad.sThumbLY) > kStickDeadZone ||
			std::abs(g_padState.Gamepad.sThumbRX) > kRightStickDeadZone ||
			std::abs(g_padState.Gamepad.sThumbRY) > kRightStickDeadZone)
		{
			anyXInput = true;
		}
	}

	// anyDirectInput は any Direct 入力のフラグ。条件分岐の切り替えに使う。
	bool anyDirectInput = false;

	if (g_diPadConnected)
	{
		// iが32未満の範囲を順に処理する。各回で any Direct 入力を更新する。
		// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
		for (int i = 0; i < 32; ++i)
		{
			if (IsDirectInputButtonDown(g_diPadState, i)) { anyDirectInput = true; break; }
		}

		if (LOWORD(g_diPadState.rgdwPOV[0]) != 0xFFFF ||
			std::abs(g_diPadState.lX) > kDirectInputDeadZone ||
			std::abs(g_diPadState.lY) > kDirectInputDeadZone)
		{
			anyDirectInput = true;
		}
	}

	if (anyXInput || anyDirectInput)
	{
		g_lastActiveDevice = ActiveInputDevice::Gamepad;

		if (anyDirectInput) g_lastPadWasDirectInput = true;
		else if (anyXInput) g_lastPadWasDirectInput = false;
	}

	// 画面遷移に使った入力が完全に離されるまで次の画面へ渡さない。
	if (g_inputGuardActive)
	{
		if (AreAllMajorButtonsReleased())
		{
			g_inputGuardActive = false;
		}
	}
}

// 入力 Keyboard Mouse Msを取得する。
float GetInputKeyboardMouseMs() { return g_inputKeyboardMouseMs; }
// 入力 X 入力 Msを取得する。
float GetInputXInputMs() { return g_inputXInputMs; }
// 入力 Direct 入力 Msを取得する。
float GetInputDirectInputMs() { return g_inputDirectInputMs; }

// Pad_Connectedに該当するか判定する。
bool IsPadConnected() { return g_padConnected || g_diPadConnected; }
// X 入力 Connectedに該当するか判定する。
bool IsXInputConnected() { return g_padConnected; }
// Direct 入力 Connectedに該当するか判定する。
bool IsDirectInputConnected() { return g_diPadConnected; }
// Last 有効 デバイスを取得する。
ActiveInputDevice GetLastActiveDevice() { return g_lastActiveDevice; }
// Using Direct 入力に該当するか判定する。
bool IsUsingDirectInput() { return g_diPadConnected && (!g_padConnected || g_lastPadWasDirectInput); }

// 入力 Guard 有効を設定する。
void SetInputGuardActive(bool active)
{
	g_inputGuardActive = active;
}

// 入力 Guardedに該当するか判定する。
bool IsInputGuarded()
{
	return g_inputGuardActive;
}

// --- ゲームアクション単位の入力取得 ---
void GetActionMoveVector(float& outX, float& outY)
{
	outX = 0.0f;
	outY = 0.0f;

	if (g_inputGuardActive || g_inputCaptureActive) return;

	// 1. キーボード
	if (CheckActionPressInternal(GameAction::MoveRight)) outX += 1.0f;
	if (CheckActionPressInternal(GameAction::MoveLeft))  outX -= 1.0f;
	if (CheckActionPressInternal(GameAction::MoveUp))    outY += 1.0f;
	if (CheckActionPressInternal(GameAction::MoveDown))  outY -= 1.0f;

	// 2. パッドの左スティック
	const float stickX = GetPadLeftStickX();
	// stickY は GetPadLeftStickY から取得した stick Y座標。後続処理を続けられるか判定するために使う。
	const float stickY = GetPadLeftStickY();

	if (std::abs(stickX) > 0.001f || std::abs(stickY) > 0.001f)
	{
		outX += stickX;
		outY += stickY;
	}

	// クランプ / 正規化前の合成
	outX = ClampVal(outX, -1.0f, 1.0f);
	outY = ClampVal(outY, -1.0f, 1.0f);
}

// 操作 攻撃 Triggerに該当するか判定する。
bool IsActionAttackTrigger()
{
	if (g_inputGuardActive || g_inputCaptureActive) return false;
	return CheckActionTriggerInternal(GameAction::Attack);
}

// 操作 攻撃 Pressに該当するか判定する。
bool IsActionAttackPress()
{
	if (g_inputGuardActive || g_inputCaptureActive) return false;
	return CheckActionPressInternal(GameAction::Attack);
}

// 操作 Interact Triggerに該当するか判定する。
bool IsActionInteractTrigger()
{
	if (g_inputGuardActive || g_inputCaptureActive) return false;
	return CheckActionTriggerInternal(GameAction::Interact);
}

// 操作 Jump Triggerに該当するか判定する。
bool IsActionJumpTrigger()
{
	if (g_inputGuardActive || g_inputCaptureActive) return false;
	return CheckActionTriggerInternal(GameAction::Jump);
}

// 操作 Dash ステップ Pressに該当するか判定する。
bool IsActionDashStepPress()
{
	if (g_inputGuardActive || g_inputCaptureActive) return false;
	return CheckActionPressInternal(GameAction::DashStep);
}

// 操作 Dash ステップ Triggerに該当するか判定する。
bool IsActionDashStepTrigger()
{
	if (g_inputGuardActive || g_inputCaptureActive) return false;
	return CheckActionTriggerInternal(GameAction::DashStep);
}

// 操作 Dash ステップ Releaseに該当するか判定する。
bool IsActionDashStepRelease()
{
	// リリースはガード中でも通す（状態リセットのため）
	return CheckActionReleaseInternal(GameAction::DashStep);
}

// 操作 能力 Pressに該当するか判定する。
bool IsActionSkillPress()
{
	if (g_inputGuardActive || g_inputCaptureActive) return false;
	return CheckActionPressInternal(GameAction::Skill);
}

// 操作 能力 Triggerに該当するか判定する。
bool IsActionSkillTrigger()
{
	if (g_inputGuardActive || g_inputCaptureActive) return false;
	return CheckActionTriggerInternal(GameAction::Skill);
}

// 操作 能力 Releaseに該当するか判定する。
bool IsActionSkillRelease()
{
	return CheckActionReleaseInternal(GameAction::Skill);
}

// 操作 メニュー マップ Triggerに該当するか判定する。
bool IsActionMenuMapTrigger()
{
	if (g_inputGuardActive || g_inputCaptureActive) return false;
	return CheckActionTriggerInternal(GameAction::MenuMap);
}

// 操作 メニュー 所持品 Triggerに該当するか判定する。
bool IsActionMenuInventoryTrigger()
{
	if (g_inputGuardActive || g_inputCaptureActive) return false;
	return CheckActionTriggerInternal(GameAction::MenuInventory);
}

// 操作 メニュー 設定 Triggerに該当するか判定する。
bool IsActionMenuSettingsTrigger()
{
	if (g_inputGuardActive || g_inputCaptureActive) return false;
	return CheckActionTriggerInternal(GameAction::MenuSettings);
}

// 操作 カメラ Zoom Hold Pressに該当するか判定する。
bool IsActionCameraZoomHoldPress()
{
	return CheckActionPressInternal(GameAction::CameraZoomHold);
}

// 操作 カメラ Rotationを取得する。
void GetActionCameraRotation(float& outYaw, float& outPitch)
{
	outYaw = 0.0f;
	outPitch = 0.0f;

	// マウス右ドラッグ
	if (IsMouseRightPress())
	{
		constexpr float mouseSensitivity = 0.006f;
		// delta は GetMouseDelta から取得した 差分。後続の計算や参照に使う。
		const POINT delta = GetMouseDelta();
		outYaw += static_cast<float>(delta.x) * mouseSensitivity;
		outPitch += static_cast<float>(delta.y) * mouseSensitivity;
	}

	// 右スティック（常時回転受付、LBズーム中であっても左右旋回は常に有効）
	constexpr float stickSensitivity = 0.06f;
	// rx は GetPadRightStickX から取得した rx。後続処理を続けられるか判定するために使う。
	const float rx = GetPadRightStickX();
	// ry は GetPadRightStickY から取得した ry。後続処理を続けられるか判定するために使う。
	const float ry = GetPadRightStickY();

	if (std::abs(rx) > 0.01f || std::abs(ry) > 0.01f)
	{
		outYaw += rx * stickSensitivity;

		// LBホールドズーム中でなければ上下仰角も調整
		if (!IsActionCameraZoomHoldPress())
		{
			outPitch -= ry * stickSensitivity;
		}
	}
}

// 操作 カメラ Zoom Deltaを取得する。
float GetActionCameraZoomDelta()
{
	// zoom は zoomを保持し、処理結果として呼び出し元へ返す。
	float zoom = 0.0f;

	// マウスホイール
	zoom += g_mouseWheelDelta;

	// LBを押しながら右スティック上下
	if (IsActionCameraZoomHoldPress())
	{
		// ry は GetPadRightStickY から取得した ry。後続処理を続けられるか判定するために使う。
		const float ry = GetPadRightStickY();

		if (std::abs(ry) > 0.1f)
		{
			zoom += ry * 0.2f; // 前後倒しでズーム
		}
	}

	// zoomを返す。
	return zoom;
}

// --- UI操作用入力 ---
bool IsActionUIConfirmTrigger()
{
	if (IsRawKeyboardTrigger(VK_RETURN) || IsRawKeyboardTrigger(VK_SPACE)) return true;
	if (g_padConnected && (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_A) && !(g_oldPadState.Gamepad.wButtons & XINPUT_GAMEPAD_A)) return true;
	if (g_diPadConnected && IsDirectInputButtonDown(g_diPadState, 0) && !IsDirectInputButtonDown(g_oldDiPadState, 0)) return true;
	return false;
}

// 操作 UI Back Triggerに該当するか判定する。
bool IsActionUIBackTrigger()
{
	if (IsRawKeyboardTrigger(VK_ESCAPE)) return true;
	if (g_padConnected && (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_B) && !(g_oldPadState.Gamepad.wButtons & XINPUT_GAMEPAD_B)) return true;
	if (g_diPadConnected && IsDirectInputButtonDown(g_diPadState, 1) && !IsDirectInputButtonDown(g_oldDiPadState, 1)) return true;
	return false;
}

// 操作 UI タブ Prev Triggerに該当するか判定する。
bool IsActionUITabPrevTrigger()
{
	if (IsRawKeyboardTrigger('Q')) return true;
	if (g_padConnected && (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER) && !(g_oldPadState.Gamepad.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER)) return true;
	if (g_diPadConnected && IsDirectInputButtonDown(g_diPadState, 4) && !IsDirectInputButtonDown(g_oldDiPadState, 4)) return true;
	return false;
}

// 操作 UI タブ Next Triggerに該当するか判定する。
bool IsActionUITabNextTrigger()
{
	if (IsRawKeyboardTrigger('E')) return true;
	if (g_padConnected && (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER) && !(g_oldPadState.Gamepad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER)) return true;
	if (g_diPadConnected && IsDirectInputButtonDown(g_diPadState, 5) && !IsDirectInputButtonDown(g_oldDiPadState, 5)) return true;
	return false;
}

// 操作 UI Nav Up Triggerに該当するか判定する。
bool IsActionUINavUpTrigger()
{
	if (IsRawKeyboardTrigger(VK_UP) || IsRawKeyboardTrigger('W')) return true;
	if (g_padConnected && (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_UP) && !(g_oldPadState.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_UP)) return true;
	if (g_diPadConnected && IsDirectInputPovDirection(g_diPadState, 0) && !IsDirectInputPovDirection(g_oldDiPadState, 0)) return true;
	return false;
}

// 操作 UI Nav Down Triggerに該当するか判定する。
bool IsActionUINavDownTrigger()
{
	if (IsRawKeyboardTrigger(VK_DOWN) || IsRawKeyboardTrigger('S')) return true;
	if (g_padConnected && (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) && !(g_oldPadState.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN)) return true;
	if (g_diPadConnected && IsDirectInputPovDirection(g_diPadState, 1) && !IsDirectInputPovDirection(g_oldDiPadState, 1)) return true;
	return false;
}

// 操作 UI Nav Left Triggerに該当するか判定する。
bool IsActionUINavLeftTrigger()
{
	if (IsRawKeyboardTrigger(VK_LEFT) || IsRawKeyboardTrigger('A')) return true;
	if (g_padConnected && (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) && !(g_oldPadState.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT)) return true;
	if (g_diPadConnected && IsDirectInputPovDirection(g_diPadState, 2) && !IsDirectInputPovDirection(g_oldDiPadState, 2)) return true;
	return false;
}

// 操作 UI Nav Right Triggerに該当するか判定する。
bool IsActionUINavRightTrigger()
{
	if (IsRawKeyboardTrigger(VK_RIGHT) || IsRawKeyboardTrigger('D')) return true;
	if (g_padConnected && (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) && !(g_oldPadState.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT)) return true;
	if (g_diPadConnected && IsDirectInputPovDirection(g_diPadState, 3) && !IsDirectInputPovDirection(g_oldDiPadState, 3)) return true;
	return false;
}

// --- 地図操作用入力 ---
void GetActionMapScroll(float& outX, float& outY)
{
	outX = GetPadLeftStickX();
	outY = GetPadLeftStickY();

	if (g_padConnected)
	{
		if (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) outX -= 1.0f;
		if (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) outX += 1.0f;
		if (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_UP) outY += 1.0f;
		if (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) outY -= 1.0f;
	}

	if (g_diPadConnected)
	{
		if (IsDirectInputPovDirection(g_diPadState, 2)) outX -= 1.0f;
		if (IsDirectInputPovDirection(g_diPadState, 3)) outX += 1.0f;
		if (IsDirectInputPovDirection(g_diPadState, 0)) outY += 1.0f;
		if (IsDirectInputPovDirection(g_diPadState, 1)) outY -= 1.0f;
	}

	outX = ClampVal(outX, -1.0f, 1.0f);
	outY = ClampVal(outY, -1.0f, 1.0f);
}

// 操作 マップ Zoomを取得する。
float GetActionMapZoom()
{
	// zoom は zoomを保持し、処理結果として呼び出し元へ返す。
	float zoom = 0.0f;
	// ry は GetPadRightStickY から取得した ry。後続処理を続けられるか判定するために使う。
	const float ry = GetPadRightStickY();

	if (std::abs(ry) > 0.1f) zoom += ry * 0.1f;
	return zoom;
}

// 操作 マップ Pin Triggerに該当するか判定する。
bool IsActionMapPinTrigger()
{
	if (g_padConnected && (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_X) && !(g_oldPadState.Gamepad.wButtons & XINPUT_GAMEPAD_X)) return true;
	if (g_diPadConnected && IsDirectInputButtonDown(g_diPadState, 2) && !IsDirectInputButtonDown(g_oldDiPadState, 2)) return true;
	return false;
}

// 操作 マップ Focus プレイヤー Triggerに該当するか判定する。
bool IsActionMapFocusPlayerTrigger()
{
	if (IsRawKeyboardTrigger('F')) return true;
	if (g_padConnected && (g_padState.Gamepad.wButtons & XINPUT_GAMEPAD_Y) && !(g_oldPadState.Gamepad.wButtons & XINPUT_GAMEPAD_Y)) return true;
	if (g_diPadConnected && IsDirectInputButtonDown(g_diPadState, 3) && !IsDirectInputButtonDown(g_oldDiPadState, 3)) return true;
	return false;
}

// --- リバインド（キーコンフィグ用入力検知） ---
bool GetAnyKbmTrigger(int& outCode)
{
	if (IsMouseLeftTrigger()) { outCode = MOUSE_BUTTON_LEFT; return true; }
	if (IsMouseRightTrigger()) { outCode = MOUSE_BUTTON_RIGHT; return true; }
	if (IsMouseMiddleTrigger()) { outCode = MOUSE_BUTTON_MIDDLE; return true; }

    // iが256未満の範囲を順に処理する。各回で outCodeを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int i = 1; i < 256; ++i)
    {
        if (i == VK_LBUTTON || i == VK_RBUTTON || i == VK_MBUTTON) continue;
        if (IsRawKeyboardTrigger(static_cast<BYTE>(i))) { outCode = i; return true; }
    }
	return false;
}

// Any X 入力 Triggerを取得する。
bool GetAnyXInputTrigger(int& outCode)
{
	if (!g_padConnected) return false;

	// btns[]を用意する。
	const WORD btns[] = {
		XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
		XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER,
		XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_BACK,
		XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB,
		XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN,
		XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT
	};

	// btnsの要素数分を順に処理する。各回で outCodeを更新する。
	for (WORD b : btns)
	{
		if ((g_padState.Gamepad.wButtons & b) && !(g_oldPadState.Gamepad.wButtons & b))
		{
			outCode = b;
			return true;
		}
	}

	// 条件 (g_padState.Gamepad.bLeftTrigger > kTriggerThreshold && g_oldPadState.Gamepad.bLef など を確認する。
	if (g_padState.Gamepad.bLeftTrigger > kTriggerThreshold && g_oldPadState.Gamepad.bLeftTrigger <= kTriggerThreshold)
	{
		outCode = XINPUT_VIRTUAL_LT;
		return true;
	}

	if (g_padState.Gamepad.bRightTrigger > kTriggerThreshold && g_oldPadState.Gamepad.bRightTrigger <= kTriggerThreshold)
	{
		outCode = XINPUT_VIRTUAL_RT;
		return true;
	}

	// falseを返す。
	return false;
}

// Any D 入力 Triggerを取得する。
bool GetAnyDInputTrigger(int& outCode)
{
	if (!g_diPadConnected) return false;

	// iが32未満の範囲を順に処理する。各回で outCodeを更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (int i = 0; i < 32; ++i)
	{
		if (IsDirectInputButtonDown(g_diPadState, i) && !IsDirectInputButtonDown(g_oldDiPadState, i))
		{
			outCode = i;
			return true;
		}
	}

	// 条件 (IsDirectInputPovDirection(g_diPadState, 0) && !IsDirectInputPovDirection(g_oldDiP など を確認する。
	if (IsDirectInputPovDirection(g_diPadState, 0) && !IsDirectInputPovDirection(g_oldDiPadState, 0)) { outCode = DINPUT_POV_UP; return true; }
	if (IsDirectInputPovDirection(g_diPadState, 1) && !IsDirectInputPovDirection(g_oldDiPadState, 1)) { outCode = DINPUT_POV_DOWN; return true; }
	if (IsDirectInputPovDirection(g_diPadState, 2) && !IsDirectInputPovDirection(g_oldDiPadState, 2)) { outCode = DINPUT_POV_LEFT; return true; }
	if (IsDirectInputPovDirection(g_diPadState, 3) && !IsDirectInputPovDirection(g_oldDiPadState, 3)) { outCode = DINPUT_POV_RIGHT; return true; }

	// falseを返す。
	return false;
}

// --- 従来の個別API（互換性維持） ---
bool IsKeyPress(BYTE key)
{
	return IsRawKeyboardPress(key);
}

// キー Triggerに該当するか判定する。
bool IsKeyTrigger(BYTE key)
{
	return IsRawKeyboardTrigger(key);
}

// キー Releaseに該当するか判定する。
bool IsKeyRelease(BYTE key)
{
	return IsRawKeyboardRelease(key);
}

// キー Repeatに該当するか判定する。
bool IsKeyRepeat(BYTE key)
{
	return false;
}

// Raw キー Pressに該当するか判定する。
bool IsRawKeyPress(BYTE key)
{
	return IsRawKeyboardPress(key);
}

// Raw キー Triggerに該当するか判定する。
bool IsRawKeyTrigger(BYTE key)
{
	return IsRawKeyboardTrigger(key);
}

// メニュー Confirm Triggerに該当するか判定する。
bool IsMenuConfirmTrigger()
{
	return IsActionUIConfirmTrigger();
}

// メニュー Back Triggerに該当するか判定する。
bool IsMenuBackTrigger()
{
	return IsActionUIBackTrigger();
}

// Direct 入力 ボタン Pressedに該当するか判定する。
bool IsDirectInputButtonPressed(int buttonIndex)
{
	return g_diPadConnected && IsDirectInputButtonDown(g_diPadState, buttonIndex);
}

// Direct 入力 軸 Xを取得する。
LONG GetDirectInputAxisX() { return g_diPadConnected ? g_diPadState.lX : 0; }
// Direct 入力 軸 Yを取得する。
LONG GetDirectInputAxisY() { return g_diPadConnected ? g_diPadState.lY : 0; }
// Direct 入力 Povを取得する。
DWORD GetDirectInputPov() { return g_diPadConnected ? g_diPadState.rgdwPOV[0] : 0xFFFFFFFFu; }

// Pad_Left_Stick_Xを取得する。
float GetPadLeftStickX()
{
	if (g_diPadConnected && IsUsingDirectInput()) return NormalizeDirectInputAxis(g_diPadState.lX);
	if (g_padConnected) return NormalizeThumbAxis(g_padState.Gamepad.sThumbLX, kStickDeadZone);
	return 0.0f;
}

// Pad_Left_Stick_Yを取得する。
float GetPadLeftStickY()
{
	if (g_diPadConnected && IsUsingDirectInput()) return -NormalizeDirectInputAxis(g_diPadState.lY);
	if (g_padConnected) return NormalizeThumbAxis(g_padState.Gamepad.sThumbLY, kStickDeadZone);
	return 0.0f;
}

// Pad_Right_Stick_Xを取得する。
float GetPadRightStickX()
{
	if (g_diPadConnected && IsUsingDirectInput())
	{
        return GetDirectInputAxis(InputConfig::GetInstance().GetBindings().rightStickXAxis);
	}

	if (g_padConnected) return NormalizeThumbAxis(g_padState.Gamepad.sThumbRX, kRightStickDeadZone);
	return 0.0f;
}

// Pad_Right_Stick_Yを取得する。
float GetPadRightStickY()
{
	if (g_diPadConnected && IsUsingDirectInput())
	{
        const auto& bindings = InputConfig::GetInstance().GetBindings();
        return GetDirectInputAxis(bindings.rightStickYAxis) * (bindings.rightStickInvertY ? -1.0f : 1.0f);
	}

	if (g_padConnected) return NormalizeThumbAxis(g_padState.Gamepad.sThumbRY, kRightStickDeadZone);
	return 0.0f;
}

// Pad_Left_Shoulder_Triggerに該当するか判定する。
bool IsPadLeftShoulderTrigger() { return IsActionUITabPrevTrigger(); }
// Pad_Right_Shoulder_Triggerに該当するか判定する。
bool IsPadRightShoulderTrigger() { return IsActionUITabNextTrigger(); }

// Mouse_Left_Pressに該当するか判定する。
bool IsMouseLeftPress() { return g_mouseLeftDown; }
// Mouse_Left_Triggerに該当するか判定する。
bool IsMouseLeftTrigger() { return g_mouseLeftDown && !g_oldMouseLeftDown; }
// Mouse_Left_Releaseに該当するか判定する。
bool IsMouseLeftRelease() { return !g_mouseLeftDown && g_oldMouseLeftDown; }
// Mouse_Right_Pressに該当するか判定する。
bool IsMouseRightPress() { return g_mouseRightDown; }
// Mouse_Right_Triggerに該当するか判定する。
bool IsMouseRightTrigger() { return g_mouseRightDown && !g_oldMouseRightDown; }
// Mouse_Right_Releaseに該当するか判定する。
bool IsMouseRightRelease() { return !g_mouseRightDown && g_oldMouseRightDown; }
// Mouse_Middle_Pressに該当するか判定する。
bool IsMouseMiddlePress() { return g_mouseMiddleDown; }
// Mouse_Middle_Triggerに該当するか判定する。
bool IsMouseMiddleTrigger() { return g_mouseMiddleDown && !g_oldMouseMiddleDown; }
// Mouse_Middle_Releaseに該当するか判定する。
bool IsMouseMiddleRelease() { return !g_mouseMiddleDown && g_oldMouseMiddleDown; }
// Mouse 位置を取得する。
POINT GetMousePosition() { return g_mousePos; }
// Mouse_Deltaを取得する。
POINT GetMouseDelta()
{
	// delta は 差分を保持し、処理結果として呼び出し元へ返す。
	POINT delta{};
	delta.x = g_mousePos.x - g_oldMousePos.x;
	delta.y = g_mousePos.y - g_oldMousePos.y;
	return delta;
}
// Mouse_Wheel_Deltaを取得する。
float GetMouseWheelDelta() { return g_mouseWheelDelta; }
// Mouse_Wheel_Deltaを積む。
void PushMouseWheelDelta(float delta) { g_mouseWheelAccumulated += delta; }

// 入力 Capture 有効を設定する。
void SetInputCaptureActive(bool active) { g_inputCaptureActive = active; }
// 入力 Capture 有効に該当するか判定する。
bool IsInputCaptureActive() { return g_inputCaptureActive; }

// Direct 入力 軸を取得する。
float GetDirectInputAxis(int axis)
{
    if (!g_diPadConnected) return 0.0f;
    // axes は axesを保持し、処理結果として呼び出し元へ返す。
    const LONG axes[] = { g_diPadState.lX, g_diPadState.lY, g_diPadState.lZ,
        g_diPadState.lRx, g_diPadState.lRy, g_diPadState.lRz };
    return axis >= 0 && axis < 6 ? NormalizeDirectInputAxis(axes[axis]) : 0.0f;
}

// 操作 Move Triggersを取得する。
void GetActionMoveTriggers(bool& left, bool& right)
{
    left = right = false;

    if (g_inputGuardActive || g_inputCaptureActive) return;
    left = CheckActionTriggerInternal(GameAction::MoveLeft);
    right = CheckActionTriggerInternal(GameAction::MoveRight);

    if (g_padConnected)
    {
        left |= NormalizeThumbAxis(g_padState.Gamepad.sThumbLX, kStickDeadZone) < -kStickPressThreshold &&
            NormalizeThumbAxis(g_oldPadState.Gamepad.sThumbLX, kStickDeadZone) >= -kStickPressThreshold;
        right |= NormalizeThumbAxis(g_padState.Gamepad.sThumbLX, kStickDeadZone) > kStickPressThreshold &&
            NormalizeThumbAxis(g_oldPadState.Gamepad.sThumbLX, kStickDeadZone) <= kStickPressThreshold;
    }
    else if (g_diPadConnected)
    {
        left |= NormalizeDirectInputAxis(g_diPadState.lX) < -kStickPressThreshold && NormalizeDirectInputAxis(g_oldDiPadState.lX) >= -kStickPressThreshold;
        right |= NormalizeDirectInputAxis(g_diPadState.lX) > kStickPressThreshold && NormalizeDirectInputAxis(g_oldDiPadState.lX) <= kStickPressThreshold;
    }
}

// GImGui->ConfigNavWindowingWithGamepadを更新する。io.BackendFlagsを更新する。
void FeedImGuiGamepadInput()
{
    ImGuiIO& io = ImGui::GetIO();

    if (GImGui) GImGui->ConfigNavWindowingWithGamepad = false;
    // connected は connectedのフラグ。条件分岐の切り替えに使う。
    const bool connected = IsPadConnected();

    if (connected) io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    else io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;

    // enabledを用意する。
    // enabled は 有効のフラグ。条件分岐の切り替えに使う。
    const bool enabled = connected && !g_inputCaptureActive && !g_inputGuardActive;
    // useDirectInput は use Direct 入力のフラグ。条件分岐の切り替えに使う。
    const bool useDirectInput = enabled && IsUsingDirectInput();

    // ボタンを用意する。
    // button は ボタンを保持し、関連する処理で状態や値を参照するために使う。
    const auto button = [&](ImGuiKey key, WORD xi, int di) {
        // down は downのフラグ。AddKeyEvent に渡す判定値として使う。
        bool down = false;

        if (useDirectInput && di >= 0) down = IsDirectInputButtonDown(g_diPadState, di);
        else if (enabled && g_padConnected && xi != 0) down = IsPadButtonDown(g_padState, xi);
        io.AddKeyEvent(key, down);
    };

    // ボタンを処理する。
    button(ImGuiKey_GamepadFaceDown,  XINPUT_GAMEPAD_A,              0); // 決定 (A / Button 1)
    button(ImGuiKey_GamepadFaceRight, XINPUT_GAMEPAD_B,              1); // キャンセル (B / Button 2)
    button(ImGuiKey_GamepadFaceLeft,  XINPUT_GAMEPAD_X,              2); // X / Button 3
    button(ImGuiKey_GamepadFaceUp,    XINPUT_GAMEPAD_Y,              3); // Y / Button 4
    button(ImGuiKey_GamepadL1,        XINPUT_GAMEPAD_LEFT_SHOULDER,  4); // LB / Button 5
    button(ImGuiKey_GamepadR1,        XINPUT_GAMEPAD_RIGHT_SHOULDER, 5); // RB / Button 6
    button(ImGuiKey_GamepadStart,     XINPUT_GAMEPAD_START,          9); // Start / Button 10
    button(ImGuiKey_GamepadBack,      XINPUT_GAMEPAD_BACK,           8); // Back / Button 9
    button(ImGuiKey_GamepadL3,        XINPUT_GAMEPAD_LEFT_THUMB,     10);
    button(ImGuiKey_GamepadR3,        XINPUT_GAMEPAD_RIGHT_THUMB,    11);

    // directions[]を用意する。
    // directions は directionsを保持し、AddKeyEvent に渡すときに使う。
    const ImGuiKey directions[] = { ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadDpadRight };
    // masks は masksを保持し、IsPadButtonDown に渡すときに使う。
    const WORD masks[] = { XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT };

    // iが4未満の範囲を順に処理する。各回で downを更新する。キー Eventを加える。
    for (int i = 0; i < 4; ++i)
    {
        // down は downのフラグ。AddKeyEvent に渡す判定値として使う。
        bool down = false;

        if (useDirectInput) down = IsDirectInputPovDirection(g_diPadState, i);
        else if (enabled && g_padConnected) down = IsPadButtonDown(g_padState, masks[i]);
        io.AddKeyEvent(directions[i], down);
    }

    // 軸を用意する。
    // axis は 軸を保持し、関連する処理で状態や値を参照するために使う。
    const auto axis = [&](ImGuiKey negative, ImGuiKey positive, float value) {
        if (!enabled) value = 0.0f;
        io.AddKeyAnalogEvent(negative, value < -0.3f, std::max(0.0f, -value));
        io.AddKeyAnalogEvent(positive, value > 0.3f, std::max(0.0f, value));
    };
    axis(ImGuiKey_GamepadLStickLeft, ImGuiKey_GamepadLStickRight, GetPadLeftStickX());
    axis(ImGuiKey_GamepadLStickDown, ImGuiKey_GamepadLStickUp, GetPadLeftStickY());
    axis(ImGuiKey_GamepadRStickLeft, ImGuiKey_GamepadRStickRight, GetPadRightStickX());
    axis(ImGuiKey_GamepadRStickDown, ImGuiKey_GamepadRStickUp, GetPadRightStickY());

    // 条件 (enabled && g_padConnected && !useDirectInput) を確認する。
    if (enabled && g_padConnected && !useDirectInput)
    {
        io.AddKeyAnalogEvent(ImGuiKey_GamepadL2, g_padState.Gamepad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD,
            static_cast<float>(g_padState.Gamepad.bLeftTrigger) / 255.0f);
        io.AddKeyAnalogEvent(ImGuiKey_GamepadR2, g_padState.Gamepad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD,
            static_cast<float>(g_padState.Gamepad.bRightTrigger) / 255.0f);
    }
    else
    {
        io.AddKeyAnalogEvent(ImGuiKey_GamepadL2, false, 0.0f);
        io.AddKeyAnalogEvent(ImGuiKey_GamepadR2, false, 0.0f);
    }
}

// 操作 フック Trial Triggerに該当するか判定する。
bool IsActionHookTrialTrigger()
{
    if (g_inputGuardActive || g_inputCaptureActive) return false;
    return CheckActionTriggerInternal(GameAction::HookTrial);
}

// 操作 Toggle 照明 Triggerに該当するか判定する。
bool IsActionToggleLightTrigger()
{
	if (g_inputGuardActive || g_inputCaptureActive) return false;
	return CheckActionTriggerInternal(GameAction::ToggleLight);
}
