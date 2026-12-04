#ifndef __INPUT_H__
#define __INPUT_H__

#include <Windows.h>
#include <string>
#include "InputConfig.h"

#undef max
#undef min

// --- 基本初期化・更新 ---
HRESULT InitInput(HWND hWnd);
/// @brief 入力を終了処理で解放する。
void UninitInput();
/// @brief 入力の状態を進める。
void UpdateInput();

/// @brief 入力 Keyboard Mouse Msを取得する。
float GetInputKeyboardMouseMs();
/// @brief 入力 X 入力 Msを取得する。
float GetInputXInputMs();
/// @brief 入力 Direct 入力 Msを取得する。
float GetInputDirectInputMs();

// --- 接続・デバイス状態 ---
bool IsPadConnected();
/// @brief X 入力 Connectedに該当するか判定する。
bool IsXInputConnected();
/// @brief Direct 入力 Connectedに該当するか判定する。
bool IsDirectInputConnected();
/// @brief Last 有効 デバイスを取得する。
ActiveInputDevice GetLastActiveDevice();
/// @brief Using Direct 入力に該当するか判定する。
bool IsUsingDirectInput();

// --- 入力ガード（UIを閉じた直後の誤爆防止） ---
void SetInputGuardActive(bool active);
/// @brief 入力 Guardedに該当するか判定する。
bool IsInputGuarded();
/// @brief 入力 Capture 有効を設定する。
void SetInputCaptureActive(bool active);
/// @brief 入力 Capture 有効に該当するか判定する。
bool IsInputCaptureActive();
/// @brief Feed Im Gui Gamepad 入力を処理する。
void FeedImGuiGamepadInput();
/// @brief Direct 入力 軸を取得する。
float GetDirectInputAxis(int axis);
/// @brief 操作 Move Triggersを取得する。
void GetActionMoveTriggers(bool& left, bool& right);

// --- ゲームアクション単位の入力取得 ---
void GetActionMoveVector(float& outX, float& outY);
/// @brief 操作 攻撃 Triggerに該当するか判定する。
bool IsActionAttackTrigger();
/// @brief 操作 攻撃 Pressに該当するか判定する。
bool IsActionAttackPress();
/// @brief 操作 Interact Triggerに該当するか判定する。
bool IsActionInteractTrigger();
/// @brief 操作 Jump Triggerに該当するか判定する。
bool IsActionJumpTrigger();

/// @brief 操作 Dash ステップ Pressに該当するか判定する。
bool IsActionDashStepPress();
/// @brief 操作 Dash ステップ Triggerに該当するか判定する。
bool IsActionDashStepTrigger();
/// @brief 操作 Dash ステップ Releaseに該当するか判定する。
bool IsActionDashStepRelease();

/// @brief 操作 能力 Pressに該当するか判定する。
bool IsActionSkillPress();
/// @brief 操作 能力 Triggerに該当するか判定する。
bool IsActionSkillTrigger();
/// @brief 操作 能力 Releaseに該当するか判定する。
bool IsActionSkillRelease();

/// @brief 操作 メニュー マップ Triggerに該当するか判定する。
bool IsActionMenuMapTrigger();
/// @brief 操作 メニュー 所持品 Triggerに該当するか判定する。
bool IsActionMenuInventoryTrigger();
/// @brief 操作 メニュー 設定 Triggerに該当するか判定する。
bool IsActionMenuSettingsTrigger();
/// @brief 操作 Toggle 照明 Triggerに該当するか判定する。
bool IsActionToggleLightTrigger();
/// @brief 操作 フック Trial Triggerに該当するか判定する。
bool IsActionHookTrialTrigger();

/// @brief 操作 カメラ Zoom Hold Pressに該当するか判定する。
bool IsActionCameraZoomHoldPress();
/// @brief 操作 カメラ Rotationを取得する。
void GetActionCameraRotation(float& outYaw, float& outPitch);
/// @brief 操作 カメラ Zoom Deltaを取得する。
float GetActionCameraZoomDelta();

// --- UI操作用入力 ---
bool IsActionUIConfirmTrigger();
/// @brief 操作 UI Back Triggerに該当するか判定する。
bool IsActionUIBackTrigger();
/// @brief 操作 UI タブ Prev Triggerに該当するか判定する。
bool IsActionUITabPrevTrigger();
/// @brief 操作 UI タブ Next Triggerに該当するか判定する。
bool IsActionUITabNextTrigger();
/// @brief 操作 UI Nav Up Triggerに該当するか判定する。
bool IsActionUINavUpTrigger();
/// @brief 操作 UI Nav Down Triggerに該当するか判定する。
bool IsActionUINavDownTrigger();
/// @brief 操作 UI Nav Left Triggerに該当するか判定する。
bool IsActionUINavLeftTrigger();
/// @brief 操作 UI Nav Right Triggerに該当するか判定する。
bool IsActionUINavRightTrigger();

// --- 地図操作用入力 ---
void GetActionMapScroll(float& outX, float& outY);
/// @brief 操作 マップ Zoomを取得する。
float GetActionMapZoom();
/// @brief 操作 マップ Pin Triggerに該当するか判定する。
bool IsActionMapPinTrigger();
/// @brief 操作 マップ Focus プレイヤー Triggerに該当するか判定する。
bool IsActionMapFocusPlayerTrigger();

// --- リバインド（キーコンフィグ用入力検知） ---
bool GetAnyKbmTrigger(int& outCode);
/// @brief Any X 入力 Triggerを取得する。
bool GetAnyXInputTrigger(int& outCode);
/// @brief Any D 入力 Triggerを取得する。
bool GetAnyDInputTrigger(int& outCode);

// --- 従来の個別API（互換性維持） ---
bool IsKeyPress(BYTE key);
/// @brief キー Triggerに該当するか判定する。
bool IsKeyTrigger(BYTE key);
/// @brief キー Releaseに該当するか判定する。
bool IsKeyRelease(BYTE key);
/// @brief キー Repeatに該当するか判定する。
bool IsKeyRepeat(BYTE key);
/// @brief Raw キー Pressに該当するか判定する。
bool IsRawKeyPress(BYTE key);
/// @brief Raw キー Triggerに該当するか判定する。
bool IsRawKeyTrigger(BYTE key);
/// @brief メニュー Confirm Triggerに該当するか判定する。
bool IsMenuConfirmTrigger();
/// @brief メニュー Back Triggerに該当するか判定する。
bool IsMenuBackTrigger();

/// @brief Direct 入力 ボタン Pressedに該当するか判定する。
bool IsDirectInputButtonPressed(int buttonIndex);
/// @brief Direct 入力 軸 Xを取得する。
LONG GetDirectInputAxisX();
/// @brief Direct 入力 軸 Yを取得する。
LONG GetDirectInputAxisY();
/// @brief Direct 入力 Povを取得する。
DWORD GetDirectInputPov();

/// @brief Pad_Left_Stick_Xを取得する。
float GetPadLeftStickX();
/// @brief Pad_Left_Stick_Yを取得する。
float GetPadLeftStickY();
/// @brief Pad_Right_Stick_Xを取得する。
float GetPadRightStickX();
/// @brief Pad_Right_Stick_Yを取得する。
float GetPadRightStickY();
/// @brief Pad_Left_Shoulder_Triggerに該当するか判定する。
bool IsPadLeftShoulderTrigger();
/// @brief Pad_Right_Shoulder_Triggerに該当するか判定する。
bool IsPadRightShoulderTrigger();

/// @brief Mouse_Left_Pressに該当するか判定する。
bool IsMouseLeftPress();
/// @brief Mouse_Left_Triggerに該当するか判定する。
bool IsMouseLeftTrigger();
/// @brief Mouse_Left_Releaseに該当するか判定する。
bool IsMouseLeftRelease();
/// @brief Mouse_Right_Pressに該当するか判定する。
bool IsMouseRightPress();
/// @brief Mouse_Right_Triggerに該当するか判定する。
bool IsMouseRightTrigger();
/// @brief Mouse_Right_Releaseに該当するか判定する。
bool IsMouseRightRelease();
/// @brief Mouse_Middle_Pressに該当するか判定する。
bool IsMouseMiddlePress();
/// @brief Mouse_Middle_Triggerに該当するか判定する。
bool IsMouseMiddleTrigger();
/// @brief Mouse_Middle_Releaseに該当するか判定する。
bool IsMouseMiddleRelease();
/// @brief Mouse 位置を取得する。
POINT GetMousePosition();
/// @brief Mouse_Deltaを取得する。
POINT GetMouseDelta();
/// @brief Mouse_Wheel_Deltaを取得する。
float GetMouseWheelDelta();
/// @brief Mouse_Wheel_Deltaを積む。
void PushMouseWheelDelta(float delta);

#endif // __INPUT_H__
