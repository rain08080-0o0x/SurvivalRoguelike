#pragma once

#include <Windows.h>

/// @brief Initを処理する。
HRESULT Init(HWND hWnd, UINT width, UINT height);
/// @brief Uninitを処理する。
void Uninit();
/// @brief Updateを処理する。
void Update();
/// @brief 描画を処理する。
void Draw();
/// @brief App_Fullscreenを設定する。
void SetAppFullscreen(bool fullscreen);
/// @brief App_Fullscreenを切り替える。
void ToggleAppFullscreen();
/// @brief App_Fullscreenに該当するか判定する。
bool IsAppFullscreen();
