#include "NarakuPresentationScenes.h"

#include "NarakuGameSession.h"
#include "Input.h"
#include "SceneNaraku.h"
#include "SceneManager.h"
#include "imgui.h"
#include <algorithm>

namespace
{
    void UpdateRuntime()
    {
        NarakuGameSession::Instance().GetRuntime().Update();
    }

    void DrawRuntime()
    {
        NarakuGameSession::Instance().GetRuntime().Draw();
    }
}

SceneNarakuTitle::SceneNarakuTitle()
    : m_saveExists(NarakuGameSession::Instance().HasSave())
{
    m_background.Create("Assets/Texture/Title/naraku_title.png");
}

void SceneNarakuTitle::Draw()
{
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##NarakuTitle", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBringToFrontOnFocus);

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 size = viewport->Size;
    const ImVec2 origin = viewport->Pos;
    const ImVec2 end(origin.x + size.x, origin.y + size.y);
    draw->AddRectFilled(origin, end, IM_COL32(10, 10, 14, 255));
    const bool hasBackground = m_background.GetResource() != nullptr;
    const float ratio = hasBackground
        ? static_cast<float>(m_background.GetWidth()) / m_background.GetHeight() : 16.0f / 9.0f;
    const float width = std::min(size.x, size.y * ratio);
    const float height = width / ratio;
    const ImVec2 art(origin.x + (size.x - width) * 0.5f, origin.y + (size.y - height) * 0.5f);
    if (hasBackground)
        draw->AddImage(reinterpret_cast<ImTextureID>(m_background.GetResource()), art,
            ImVec2(art.x + width, art.y + height));

    const bool up = ImGui::IsKeyPressed(ImGuiKey_W) || ImGui::IsKeyPressed(ImGuiKey_UpArrow) ||
        ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickUp);
    const bool down = ImGui::IsKeyPressed(ImGuiKey_S) || ImGui::IsKeyPressed(ImGuiKey_DownArrow) ||
        ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickDown);
    const bool confirm = IsActionUIConfirmTrigger() || ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
        ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown, false);
    const bool back = IsActionUIBackTrigger() || ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
        ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
    const int count = m_confirmReset ? 2 : 3;
    if (up != down)
    {
        do
        {
            m_selection = (m_selection + (up ? count - 1 : 1)) % count;
        } while (!m_confirmReset && !m_saveExists && m_selection == 1);
    }

    int chosen = -1;
    const ImVec2 mouseDelta = ImGui::GetIO().MouseDelta;
    const float buttonWidth = width * (m_confirmReset ? 0.34f : 0.19f);
    const float buttonHeight = height * 0.062f;
    const float step = height * 0.078f;
    const float menuX = art.x + width * (m_confirmReset ? 0.5f : 0.29f) - buttonWidth * 0.5f;
    const float menuY = art.y + height * (m_confirmReset ? 0.49f : 0.59f);
    if (m_confirmReset)
    {
        draw->AddRectFilled(origin, end, IM_COL32(7, 6, 9, 185));
        const ImVec2 panelMin(menuX - width * 0.025f, menuY - height * 0.145f);
        const ImVec2 panelMax(menuX + buttonWidth + width * 0.025f, menuY + 2 * step + height * 0.025f);
        draw->AddRectFilled(panelMin, panelMax, IM_COL32(20, 17, 22, 248), 5.0f);
        draw->AddRect(panelMin, panelMax, IM_COL32(174, 104, 68, 255), 5.0f);
        draw->AddText(ImVec2(menuX, panelMin.y + height * 0.03f), IM_COL32(240, 223, 198, 255),
            u8"セーブデータを削除しますか？");
        draw->AddText(ImVec2(menuX, panelMin.y + height * 0.072f), IM_COL32(199, 177, 164, 255),
            u8"新しく始めると、現在の進行状況は失われます。");
    }
    const char* menuLabels[] = { "Start", "Continue", "Exit" };
    const char* confirmLabels[] = { u8"キャンセル", u8"削除して始める" };
    for (int i = 0; i < count; ++i)
    {
        const char* label = m_confirmReset ? confirmLabels[i] : menuLabels[i];
        const bool enabled = m_confirmReset || i != 1 || m_saveExists;
        const ImVec2 min(menuX, menuY + step * i);
        const ImVec2 max(min.x + buttonWidth, min.y + buttonHeight);
        ImGui::SetCursorScreenPos(min);
        if (enabled)
        {
            if (ImGui::InvisibleButton(label, ImVec2(buttonWidth, buttonHeight))) chosen = i;
            if (ImGui::IsItemHovered() && (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f)) m_selection = i;
        }
        const bool selected = enabled && i == m_selection;
        draw->AddRectFilled(min, max, selected ? IM_COL32(70, 35, 28, 240) : IM_COL32(17, 16, 22, 213), 4.0f);
        draw->AddRect(min, max, selected ? IM_COL32(228, 142, 82, 255) : IM_COL32(103, 79, 67, 190), 4.0f);
        const float fontSize = std::max(13.0f, std::min(32.0f, buttonHeight * 0.46f));
        ImFont* font = ImGui::GetFont();
        const ImVec2 labelSize = font->CalcTextSizeA(fontSize, buttonWidth, 0.0f, label);
        draw->AddText(font, fontSize, ImVec2(min.x + (buttonWidth - labelSize.x) * 0.5f,
            min.y + (buttonHeight - labelSize.y) * 0.5f),
            enabled ? IM_COL32(245, 227, 203, 255) : IM_COL32(127, 124, 130, 255), label);
    }
    if (!m_confirmReset && m_error != nullptr)
        draw->AddText(ImVec2(menuX, menuY + step * 3), IM_COL32(255, 173, 134, 255), m_error);
    ImGui::End();
    ImGui::PopStyleVar(2);

    if (m_confirmReset && back) chosen = 0;
    else if (chosen < 0 && confirm) chosen = m_selection;
    if (chosen < 0) return;

    auto& session = NarakuGameSession::Instance();
    if (m_confirmReset)
    {
        m_confirmReset = false;
        m_selection = 0;
        if (chosen == 0) return;
    }
    else if (chosen == 0 && session.HasSave())
    {
        m_confirmReset = true;
        m_selection = 0;
        m_error = nullptr;
        return;
    }
    else if (chosen == 1)
    {
        if (!m_saveExists) return;
        if (session.ContinueGame()) SceneManager::ChangeScene(SceneManager::SCENE_GAME);
        else m_error = u8"セーブデータを読み込めませんでした。";
        return;
    }
    else if (chosen == 2)
    {
        PostQuitMessage(0);
        return;
    }

    if (session.StartNewGame()) SceneManager::ChangeScene(SceneManager::SCENE_GAME);
    else m_error = u8"新しいセーブデータを作成できませんでした。";
}

void SceneNarakuTown::Update() { UpdateRuntime(); }
void SceneNarakuTown::Draw() { DrawRuntime(); }
void SceneNarakuDive::Update() { UpdateRuntime(); }
void SceneNarakuDive::Draw() { DrawRuntime(); }
void SceneNarakuResult::Update() { UpdateRuntime(); }
void SceneNarakuResult::Draw() { DrawRuntime(); }
