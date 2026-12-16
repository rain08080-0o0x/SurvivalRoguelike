#include "NarakuUiNavigation.h"
#include "Input.h"
#include "imgui_internal.h"

namespace
{
    // g_screen は g_screenを作業値として保持し、処理中に更新する。
    int g_screen = -1;
    // g_focusPending は g_focusPendingのフラグ。条件分岐の切り替えに使う。
    bool g_focusPending = false;
    // g_backConsumed は g_backConsumedのフラグ。条件分岐の切り替えに使う。
    bool g_backConsumed = false;
    // g_tabConsumed は g_tabConsumedのフラグ。条件分岐の切り替えに使う。
    bool g_tabConsumed = false;

    // BackRequested の条件を判定して結果を返す。
    bool BackRequested()
    {
        if (g_backConsumed || IsInputCaptureActive() || IsInputGuarded()) return false;
        ImGuiContext& context = *ImGui::GetCurrentContext();

        if (context.ActiveIdPreviousFrame != 0) return false;
        if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) return false;
        if (!IsActionUIBackTrigger()) return false;
        g_backConsumed = true;
        return true;
    }
}

// フレームを開始する。
void NarakuUi::BeginFrame(int screen)
{
    g_focusPending = screen != g_screen;
    g_screen = screen;
    g_backConsumed = false;
    g_tabConsumed = false;
}

// Begin の条件を判定して結果を返す。
bool NarakuUi::Begin(const char* name, bool* open, ImGuiWindowFlags flags)
{
    // visible は 表示のフラグ。条件分岐の切り替えに使う。
    const bool visible = ImGui::Begin(name, open, flags);

    if (visible && g_focusPending && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
    {
        // window は GetCurrentWindow から取得した ウィンドウ。FocusWindow に渡すときに使う。
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        ImGui::FocusWindow(window, ImGuiFocusRequestFlags_RestoreFocusedChild);

        if (ImGui::GetCurrentContext()->NavId == 0) ImGui::NavInitWindow(window, false);
        g_focusPending = false;
    }

    return visible;
}

// Popup_Modalを開始する。
bool NarakuUi::BeginPopupModal(const char* name, bool* open, ImGuiWindowFlags flags)
{
    if (!ImGui::BeginPopupModal(name, open, flags)) return false;
    if (BackRequested())
    {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return false;
    }

    return true;
}

// BackButton の条件を判定して結果を返す。
bool NarakuUi::BackButton(const char* label, const ImVec2& size)
{
    // clicked は clickedのフラグ。判定結果として呼び出し元に返す。
    const bool clicked = ImGui::Button(label, size);
    return clicked || BackRequested();
}

// タブ Barを開始する。
bool NarakuUi::BeginTabBar(const char* name, ImGuiTabBarFlags flags)
{
    if (!ImGui::BeginTabBar(name, flags)) return false;
    if (!g_tabConsumed && !IsInputCaptureActive() && !IsInputGuarded() &&
        ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
        !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
    {
        // step は ステップを保持し、配列や一覧の参照位置を指定する。
        const int step = IsActionUITabNextTrigger() ? 1 : IsActionUITabPrevTrigger() ? -1 : 0;
        // bar は barを保持し、配列や一覧の参照位置を指定する。
        ImGuiTabBar* bar = ImGui::GetCurrentContext()->CurrentTabBar;

        if (step && bar->Tabs.Size > 1)
        {
            // iがbar->Tabs.Size未満の範囲を順に処理する。各回で タブ Bar Queue Focusを処理する。タブ Consumedを更新する。
            // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int i = 0; i < bar->Tabs.Size; ++i)
                if (bar->Tabs[i].ID == bar->SelectedTabId)
                {
                    ImGui::TabBarQueueFocus(bar, &bar->Tabs[(i + step + bar->Tabs.Size) % bar->Tabs.Size]);
                    g_tabConsumed = true;
                    break;
                }
        }
    }

    return true;
}
