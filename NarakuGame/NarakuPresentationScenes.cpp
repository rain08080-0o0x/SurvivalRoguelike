#include "NarakuPresentationScenes.h"

#include "NarakuGameSession.h"
#include "Input.h"
#include "SceneNaraku.h"
#include "SceneManager.h"
#include "imgui.h"
#include "WebTerrainLoadingIndicator.h"
#include <algorithm>
#include <cmath>

namespace
{
    // 実行時の状態を進める。
    void UpdateRuntime()
    {
        NarakuGameSession::Instance().GetRuntime().Update();
    }

    // 実行時を描画する。
    void DrawRuntime()
    {
        NarakuGameSession::Instance().GetRuntime().Draw();
    }
}

// SceneNarakuTitle のインスタンスを初期化する。
SceneNarakuTitle::SceneNarakuTitle()
    : m_saveExists(NarakuGameSession::Instance().HasSave())
{
}

// Change シーンを処理する。m_loadingReadyを更新する。
void SceneNarakuTitle::Update()
{
    if (!m_loading) return;
    if (m_loadingReady)
    {
        SceneManager::ChangeScene(SceneManager::SCENE_GAME);
        return;
    }

    // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
    const auto result = NarakuGameSession::Instance().AdvanceLoading();

    if (result == NarakuGameSession::LoadingResult::Ready) m_loadingReady = true;
    else if (result == NarakuGameSession::LoadingResult::Failed)
    {
        m_loading = false;
        m_error = m_loadingWebTerrain ? u8"Web地形の試験データを読み込めませんでした。" :
            m_loadingContinue ? u8"セーブデータを読み込めませんでした。"
                                    : u8"新しいセーブデータを作成できませんでした。";
    }
}

// Updateを処理する。Next ウィンドウ Posを設定する。
void SceneNarakuTitle::Draw()
{
    const bool skippedIntro = ImGui::IsKeyPressed(ImGuiKey_Enter, false) && m_presentation.SkipIntro();
    m_presentation.Update(ImGui::GetIO().DeltaTime);
    // viewport は GetMainViewport から取得した viewport。SetNextWindowPos に渡すときに使う。
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##NarakuTitle", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBringToFrontOnFocus);

    // * drawを用意する。
    // draw は GetWindowDrawList から取得した draw。Draw に渡すときに使う。
    ImDrawList* draw = ImGui::GetWindowDrawList();
    // size は サイズを保持し、Draw に渡すときに使う。
    const ImVec2 size = viewport->Size;
    // origin は 原点を保持し、Draw に渡すときに使う。
    const ImVec2 origin = viewport->Pos;
    // end は 終了を保持し、AddRectFilled に渡すときに使う。
    const ImVec2 end(origin.x + size.x, origin.y + size.y);
    // bounds は Draw から取得した 境界。後続の計算や参照に使う。
    const ImVec4 bounds = m_presentation.Draw(draw, origin, size, !skippedIntro && !m_loading && !m_configOpen && !m_confirmReset);
    const float reveal = m_presentation.OverlayProgress();
    const ImVec2 art(bounds.x, bounds.y);
    // width は 幅を保持し、関連する処理で状態や値を参照するために使う。
    const float width = bounds.z;
    // height は 高さを保持し、ImVec2 に渡すときに使う。
    const float height = bounds.w;
    if (reveal <= 0.0f)
    {
        ImGui::End();
        ImGui::PopStyleVar(2);
        return;
    }

    // 条件 (m_loading) を確認する。
    if (m_loading)
    {
        if (m_loadingWebTerrain)
        {
            DrawWebTerrainLoadingIndicator();
            ImGui::End();
            ImGui::PopStyleVar(2);
            return;
        }

        draw->AddRectFilled(origin, end, IM_COL32(9, 8, 12, 185));
        // left は leftを保持し、ImVec2 に渡すときに使う。
        const float left = origin.x + size.x * 0.045f;
        // bottom は bottomを保持し、ImVec2 に渡すときに使う。
        const float bottom = end.y - size.y * 0.055f;
        // barWidth は bar 幅を保持し、ImVec2 に渡すときに使う。
        const float barWidth = std::min(320.0f, size.x * 0.40f);
        // progress は GetLoadingProgress から取得した 進捗。ImVec2 に渡すときに使う。
        const float progress = NarakuGameSession::Instance().GetLoadingProgress();
        // bar は barを保持し、AddRectFilled に渡すときに使う。
        const ImVec2 bar(left, bottom - 6.0f);
        draw->AddRectFilled(bar, ImVec2(left + barWidth, bottom), IM_COL32(78, 61, 57, 255), 3.0f);
        draw->AddRectFilled(bar, ImVec2(left + barWidth * progress, bottom), IM_COL32(230, 151, 91, 255), 3.0f);
        // center は 中心を保持し、ImVec2 に渡すときに使う。
        const ImVec2 center(left + 9.0f, bottom - 27.0f);
        // angle は 角度を保持し、cos に渡すときに使う。
        const float angle = static_cast<float>(ImGui::GetTime()) * 3.5f;
        // corners は cornersを保持し、AddQuad に渡すときに使う。
        const ImVec2 corners[] = {
            {center.x + 8.0f * std::cos(angle), center.y + 8.0f * std::sin(angle)},
            {center.x - 5.0f * std::sin(angle), center.y + 5.0f * std::cos(angle)},
            {center.x - 8.0f * std::cos(angle), center.y - 8.0f * std::sin(angle)},
            {center.x + 5.0f * std::sin(angle), center.y - 5.0f * std::cos(angle)}
        };
        draw->AddQuad(corners[0], corners[1], corners[2], corners[3], IM_COL32(230, 151, 91, 255), 2.0f);
        draw->AddText(ImVec2(left + 25.0f, center.y - ImGui::GetFontSize() * 0.5f),
            IM_COL32(245, 227, 203, 255), u8"読み込み中");
        ImGui::End();
        ImGui::PopStyleVar(2);
        return;
    }

    // 条件 (m_configOpen) を確認する。
    if(m_configOpen){
        draw->AddRectFilled(origin,end,IM_COL32(7,6,9,180));
        ImGui::End();ImGui::PopStyleVar(2);

        if(m_presentation.DrawConfig())m_configOpen=false;
        return;
    }

    // upを用意する。
    // up は upのフラグ。条件分岐の切り替えに使う。
    const bool menuInput = reveal >= 1.0f && !skippedIntro;
    const bool up = menuInput && (ImGui::IsKeyPressed(ImGuiKey_W) || ImGui::IsKeyPressed(ImGuiKey_UpArrow) ||
        ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickUp));
    // down は downのフラグ。条件分岐の切り替えに使う。
    const bool down = menuInput && (ImGui::IsKeyPressed(ImGuiKey_S) || ImGui::IsKeyPressed(ImGuiKey_DownArrow) ||
        ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickDown));
    // confirm は confirmのフラグ。条件分岐の切り替えに使う。
    const bool confirm = menuInput && (IsActionUIConfirmTrigger() || ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
        ImGui::IsKeyPressed(ImGuiKey_Space, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown, false));
    // back は backのフラグ。条件分岐の切り替えに使う。
    const bool back = IsActionUIBackTrigger() || ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
        ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
    // count は 件数を保持し、ImVec2 に渡すときに使う。
    const int count = m_confirmReset ? 2 : 5;

    if (up != down)
    {
        // 条件 (!m_confirmReset && !m_saveExists && m_selection == 1) を満たす間繰り返す。各回で m_selectionを更新する。
        do
        {
            m_selection = (m_selection + (up ? count - 1 : 1)) % count;
        } while (!m_confirmReset && !m_saveExists && m_selection == 1);
    }

    // chosenを用意する。
    // chosen は chosenを保持し、条件を満たすか判定するために使う。
    int chosen = -1;
    // mouseDelta は mouse 差分を保持し、条件を満たすか判定するために使う。
    const ImVec2 mouseDelta = ImGui::GetIO().MouseDelta;
    // buttonWidth は ボタン 幅を保持し、条件を満たすか判定するために使う。
    const float buttonWidth = width * (m_confirmReset ? 0.34f : 0.19f);
    // buttonHeight は ボタン 高さを保持し、条件を満たすか判定するために使う。
    const float buttonHeight = height * 0.052f;
    // step は ステップを保持し、ImVec2 に渡すときに使う。
    const float step = height * 0.065f;
    // menuX は menu X座標を保持し、ImVec2 に渡すときに使う。
    const float menuX = art.x + width * 0.5f - buttonWidth * 0.5f;
    // menuY は menu Y座標を保持し、ImVec2 に渡すときに使う。
    const float menuY = art.y + height * (m_confirmReset ? 0.49f : 0.56f);

    if (m_confirmReset)
    {
        draw->AddRectFilled(origin, end, IM_COL32(7, 6, 9, 185));
        // panelMin は panel 最小を保持し、AddRectFilled に渡すときに使う。
        const ImVec2 panelMin(menuX - width * 0.025f, menuY - height * 0.145f);
        // panelMax は panel 最大を保持し、AddRectFilled に渡すときに使う。
        const ImVec2 panelMax(menuX + buttonWidth + width * 0.025f, menuY + 2 * step + height * 0.025f);
        draw->AddRectFilled(panelMin, panelMax, IM_COL32(20, 17, 22, 248), 5.0f);
        draw->AddRect(panelMin, panelMax, IM_COL32(174, 104, 68, 255), 5.0f);
        draw->AddText(ImVec2(menuX, panelMin.y + height * 0.03f), IM_COL32(240, 223, 198, 255),
            u8"セーブデータを削除しますか？");
        draw->AddText(ImVec2(menuX, panelMin.y + height * 0.072f), IM_COL32(199, 177, 164, 255),
            u8"新しく始めると、現在の進行状況は失われます。");
    }

    const char* menuLabels[] = { "Start", "Continue", u8"Web地形試作", "Config", "Exit" };
    const char* confirmLabels[] = { u8"キャンセル", u8"削除して始める" };

    // iがcount未満の範囲を順に処理する。各回で Cursor_Screen_Posを設定する。chosenを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int i = 0; i < count; ++i)
    {
        const int appearanceOrder = count - 1 - i;
        const float itemReveal = m_confirmReset || reveal >= 1.0f ? 1.0f :
            (std::max)(0.0f, (std::min)(1.0f, (reveal - 0.10f - 0.11f * appearanceOrder) / 0.46f));
        if (itemReveal <= 0.0f) continue;
        const float remaining = 1.0f - itemReveal;
        const float drop = height * 0.10f * remaining * remaining * remaining;
        const auto fade = [itemReveal](ImU32 color) {
            const auto alpha = static_cast<ImU32>((color >> IM_COL32_A_SHIFT) * itemReveal);
            return (color & ~IM_COL32_A_MASK) | (alpha << IM_COL32_A_SHIFT);
        };
        // label は labelを保持し、条件を満たすか判定するために使う。
        const char* label = m_confirmReset ? confirmLabels[i] : menuLabels[i];
        // enabled は 有効のフラグ。条件分岐の切り替えに使う。
        const bool enabled = m_confirmReset || i != 1 || m_saveExists;
        // min は 最小を保持し、SetCursorScreenPos に渡すときに使う。
        const ImVec2 min(menuX, menuY + step * i - drop);
        // max は 最大を保持し、AddRectFilled に渡すときに使う。
        const ImVec2 max(min.x + buttonWidth, min.y + buttonHeight);
        if (enabled && menuInput)
        {
            ImGui::SetCursorScreenPos(min);
            if (ImGui::InvisibleButton(label, ImVec2(buttonWidth, buttonHeight))) chosen = i;
            if (ImGui::IsItemHovered() && (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f)) m_selection = i;
        }

        // selected は 選択のフラグ。条件分岐の切り替えに使う。
        const bool selected = enabled && i == m_selection;
        draw->AddRectFilled(min, max, fade(selected ? IM_COL32(70, 35, 28, 240) : IM_COL32(17, 16, 22, 213)), 4.0f);
        draw->AddRect(min, max, fade(selected ? IM_COL32(228, 142, 82, 255) : IM_COL32(103, 79, 67, 190)), 4.0f);

        if(selected){
            // angle は 角度を保持し、cos に渡すときに使う。 r は rを保持し、ImVec2 に渡すときに使う。
            const float angle=float(ImGui::GetTime())*1.2f,r=buttonHeight*0.13f;
            // c は cを保持し、ImVec2 に渡すときに使う。
            const ImVec2 c(min.x+buttonHeight*0.3f,min.y+buttonHeight*0.5f);
            // points は 地点一覧を保持し、AddQuadFilled に渡すときに使う。
            // j は jを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            ImVec2 points[4];for(int j=0;j<4;j++)points[j]=ImVec2(c.x+cosf(angle+j*1.5707963f)*r,c.y+sinf(angle+j*1.5707963f)*r);
            draw->AddQuadFilled(points[0],points[1],points[2],points[3],fade(IM_COL32(235,165,98,255)));
        }

        // fontSize は font サイズを保持し、CalcTextSizeA に渡すときに使う。
        const float fontSize = std::max(13.0f, std::min(32.0f, buttonHeight * 0.46f));
        // font は GetFont から取得した font。AddText に渡すときに使う。
        ImFont* font = ImGui::GetFont();
        // labelSize は CalcTextSizeA から取得した label サイズ。後続の計算や参照に使う。
        const ImVec2 labelSize = font->CalcTextSizeA(fontSize, buttonWidth, 0.0f, label);
        draw->AddText(font, fontSize, ImVec2(min.x + (buttonWidth - labelSize.x) * 0.5f,
            min.y + (buttonHeight - labelSize.y) * 0.5f),
            fade(enabled ? IM_COL32(245, 227, 203, 255) : IM_COL32(127, 124, 130, 255)), label);
    }

    if (!m_confirmReset && m_error != nullptr)
        draw->AddText(ImVec2(menuX, menuY + step * count), IM_COL32(255, 173, 134, 255), m_error);
    ImGui::End();
    ImGui::PopStyleVar(2);

    // 条件 (m_confirmReset && back) を確認する。
    if (m_confirmReset && back) chosen = 0;
    else if (chosen < 0 && confirm) chosen = m_selection;

    if (chosen < 0) return;
    m_presentation.PlayConfirm();

    if(!m_confirmReset && chosen==3){m_configOpen=true;return;}

    // & sessionを用意する。
    auto& session = NarakuGameSession::Instance();
    // loadExisting は loadExistingのフラグ。対象の状態を表すために使う。
    const bool loadExisting = !m_confirmReset && chosen == 1;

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
    }
    else if (chosen == 4)
    {
        PostQuitMessage(0);
        return;
    }

    // m_loadingContinueを更新する。
    m_loadingContinue = loadExisting;
    m_loadingWebTerrain = !loadExisting && chosen == 2;
    m_loading = true;
    session.BeginLoading(m_loadingContinue, m_loadingWebTerrain);
}

// 実行時の状態を進める。
void SceneNarakuTown::Update() { UpdateRuntime(); }
// 実行時を描画する。
void SceneNarakuTown::Draw() { DrawRuntime(); }
// 実行時の状態を進める。
void SceneNarakuDive::Update() { UpdateRuntime(); }
// 実行時を描画する。
void SceneNarakuDive::Draw() { DrawRuntime(); }
// 実行時の状態を進める。
void SceneNarakuResult::Update() { UpdateRuntime(); }
// 実行時を描画する。
void SceneNarakuResult::Draw() { DrawRuntime(); }
