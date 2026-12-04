#pragma once

#include "imgui.h"

namespace NarakuUi
{
    /// @brief フレームを開始する。
    void BeginFrame(int screen);
    /// @brief Begin の条件を判定して結果を返す。
    bool Begin(const char* name, bool* open = nullptr, ImGuiWindowFlags flags = 0);
    /// @brief Popup_Modalを開始する。
    bool BeginPopupModal(const char* name, bool* open = nullptr, ImGuiWindowFlags flags = 0);
    /// @brief タブ Barを開始する。
    bool BeginTabBar(const char* name, ImGuiTabBarFlags flags = 0);
    /// @brief BackButton の条件を判定して結果を返す。
    bool BackButton(const char* label, const ImVec2& size = ImVec2(0, 0));
}
