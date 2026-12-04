#include "Main.h"

#include "DirectX.h"
#include "Geometory.h"
#include "Input.h"
#include "SceneManager.h"
#include "ShaderList.h"
#include "Sprite.h"

#if defined(NARAKU_EDITOR_BUILD)
#include "EditorPerformanceProfiler.h"
#include "imgui.h"
#elif defined(_DEBUG)
#include "imgui.h"
#endif

#ifdef _DEBUG
#include "DebugUtil.h"

namespace
{
    struct FramePerfStats
    {
        /// updateInputMs は update 入力 Msを保持し、BlendPerfValue に渡すときに使う。
        float updateInputMs = 0.0f;
        /// sceneUpdateMs は シーン Update Msを保持し、BlendPerfValue に渡すときに使う。
        float sceneUpdateMs = 0.0f;
        /// updateTotalMs は updateTotalMsを保持し、BlendPerfValue に渡すときに使う。
        float updateTotalMs = 0.0f;
        /// beginDrawMs は beginDrawMsを保持し、BlendPerfValue に渡すときに使う。
        float beginDrawMs = 0.0f;
        /// sceneDrawMs は シーン Draw Msを保持し、BlendPerfValue に渡すときに使う。
        float sceneDrawMs = 0.0f;
        /// overlayDrawMs は overlayDrawMsを保持し、BlendPerfValue に渡すときに使う。
        float overlayDrawMs = 0.0f;
        /// endDrawMs は 終了 Draw Msを保持し、BlendPerfValue に渡すときに使う。
        float endDrawMs = 0.0f;
        /// drawTotalMs は drawTotalMsを保持し、BlendPerfValue に渡すときに使う。
        float drawTotalMs = 0.0f;
        /// frameCpuMs は フレーム Cpu Msを保持し、BlendPerfValue に渡すときに使う。
        float frameCpuMs = 0.0f;
        /// scene は シーンを保持し、条件を満たすか判定するために使う。
        SceneManager::SceneType scene = SceneManager::SceneType::SCENE_TITLE;
    };

    // g_perfFrameWorking は perf フレーム Workingを保持し、CommitPerfFrame に渡すときに使う。
    FramePerfStats g_perfFrameWorking{};
    // g_perfFrameLast は perf フレーム 末尾を作業値として保持し、処理中に更新する。
    FramePerfStats g_perfFrameLast{};
    // g_perfFrameAvg は perf フレーム Avgを保持し、BlendPerfValue に渡すときに使う。
    FramePerfStats g_perfFrameAvg{};
    // g_showPerfOverlay は g_showPerfOverlayのフラグ。条件分岐の切り替えに使う。
    bool g_showPerfOverlay = false;

    // accumを更新する。
    void BlendPerfValue(float& accum, float sample)
    {
        if (accum <= 0.0f)
        {
            accum = sample;
            return;
        }
        accum = accum * 0.85f + sample * 0.15f;
    }

    // perf フレーム Lastを更新する。Blend Perf 値を処理する。
    void CommitPerfFrame(const FramePerfStats& sample)
    {
        g_perfFrameLast = sample;
        BlendPerfValue(g_perfFrameAvg.updateInputMs, sample.updateInputMs);
        BlendPerfValue(g_perfFrameAvg.sceneUpdateMs, sample.sceneUpdateMs);
        BlendPerfValue(g_perfFrameAvg.updateTotalMs, sample.updateTotalMs);
        BlendPerfValue(g_perfFrameAvg.beginDrawMs, sample.beginDrawMs);
        BlendPerfValue(g_perfFrameAvg.sceneDrawMs, sample.sceneDrawMs);
        BlendPerfValue(g_perfFrameAvg.overlayDrawMs, sample.overlayDrawMs);
        BlendPerfValue(g_perfFrameAvg.endDrawMs, sample.endDrawMs);
        BlendPerfValue(g_perfFrameAvg.drawTotalMs, sample.drawTotalMs);
        BlendPerfValue(g_perfFrameAvg.frameCpuMs, sample.frameCpuMs);
        g_perfFrameAvg.scene = sample.scene;
    }

    // シーン Profile Nameを取得する。
    const char* GetSceneProfileName(SceneManager::SceneType scene)
    {
        // (scene) に応じて SceneManager::SceneType::SCENE_TITLE と SceneManager::SceneType::SCENE_GAME と SceneManager::SceneType::SCENE_RESULT と SceneManager::SceneType::SCENE_ENGINE_EDITOR と SceneManager::SceneType::SCENE_EFFECT_DEBUG などの処理を振り分ける。
        switch (scene)
        {
        case SceneManager::SceneType::SCENE_TITLE:              return "Title";
        case SceneManager::SceneType::SCENE_GAME:               return "Game";
        case SceneManager::SceneType::SCENE_RESULT:             return "Result";
        case SceneManager::SceneType::SCENE_ENGINE_EDITOR:      return "CastleEditor";
        case SceneManager::SceneType::SCENE_EFFECT_DEBUG:       return "EffectDebug";
        case SceneManager::SceneType::SCENE_BOSS_EDITOR:         return "BossEditor";
        case SceneManager::SceneType::SCENE_FINAL_BOSS_EDITOR:   return "FinalBossEditor";
        case SceneManager::SceneType::SCENE_NEW_BOSS_EDITOR:     return "NewLastBoss";
        case SceneManager::SceneType::SCENE_NARAKU_EDITOR:       return "NarakuEditor";
        case SceneManager::SceneType::SCENE_NARAKU_PIECE_EDITOR: return "NarakuPieceEditor";
        case SceneManager::SceneType::SCENE_NARAKU:        return "Naraku";
        default:                                                 return "Unknown";
        }
    }

    // Hud_Fixed_Floatを表示用に整形する。
    void FormatHudFixedFloat(float value, char* out, size_t outSize)
    {
        // safeValue は safe 値を保持し、条件を満たすか判定するために使う。
        float safeValue = value;
        if (safeValue < 0.0f) safeValue = 0.0f;
        if (safeValue > 999.99f) safeValue = 999.99f;
        sprintf_s(out, outSize, "%06.2f", safeValue);
    }

    // Perf Border 色を取得する。
    ImU32 GetPerfBorderColor(float frameMs)
    {
        // frameBudget60 は フレーム Budget60を保持し、条件を満たすか判定するために使う。
        const float frameBudget60 = 1000.0f / 60.0f;
        if (frameMs <= frameBudget60 * 0.90f)
        {
            return IM_COL32(90, 210, 120, 180);
        }
        if (frameMs <= frameBudget60)
        {
            return IM_COL32(255, 210, 90, 180);
        }
        return IM_COL32(255, 110, 110, 180);
    }

    // Performance_Overlayを描画する。
    void DrawPerformanceOverlay()
    {
        // f2Pressed は f2Pressedのフラグ。条件分岐の切り替えに使う。
        const bool f2Pressed = IsKeyTrigger(VK_F2);
        if (f2Pressed)
        {
            g_showPerfOverlay = !g_showPerfOverlay;
        }

        // 条件 (!g_showPerfOverlay) を確認する。
        if (!g_showPerfOverlay)
        {
            return;
        }

        // & ioを用意する。
        ImGuiIO& io = ImGui::GetIO();
        // vp は GetMainViewport から取得した vp。GetForegroundDrawList に渡すときに使う。
        ImGuiViewport* vp = ImGui::GetMainViewport();
        // dl は GetForegroundDrawList から取得した dl。後続の計算や参照に使う。
        ImDrawList* dl = ImGui::GetForegroundDrawList(vp);
        // pad は padを保持し、ImVec2 に渡すときに使う。
        const ImVec2 pad(8.0f, 6.0f);
        // frameBudget60 は フレーム Budget60を保持し、FormatHudFixedFloat に渡すときに使う。
        const float frameBudget60 = 1000.0f / 60.0f;
        const FramePerfStats& perfLast = g_perfFrameLast;
        const FramePerfStats& perfAvg = g_perfFrameAvg;
        // borderColor は GetPerfBorderColor から取得した border 色。AddRect に渡すときに使う。
        const ImU32 borderColor = GetPerfBorderColor(perfAvg.frameCpuMs);

        // fpsText[16]を用意する。
        // fpsText は fps テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char fpsText[16]{};
        // cpuLastText は cpu 末尾 テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char cpuLastText[16]{};
        // cpuAvgText は cpu Avg テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char cpuAvgText[16]{};
        // budget60Text は budget60 テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char budget60Text[16]{};
        // updateText は update テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char updateText[16]{};
        // updateInputText は update 入力 テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char updateInputText[16]{};
        // updateSceneText は update シーン テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char updateSceneText[16]{};
        // inputKbmText は 入力 Kbm テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char inputKbmText[16]{};
        // inputXiText は 入力 Xi テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char inputXiText[16]{};
        // inputDiText は 入力 Di テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char inputDiText[16]{};
        // drawText は draw テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char drawText[16]{};
        // beginDrawText は begin Draw テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char beginDrawText[16]{};
        // sceneDrawText は シーン Draw テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char sceneDrawText[16]{};
        // overlayDrawText は overlay Draw テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char overlayDrawText[16]{};
        // endDrawText は 終了 Draw テキストを保持し、FormatHudFixedFloat に渡すときに使う。
        char endDrawText[16]{};

        // Hud_Fixed_Floatを表示用に整形する。
        FormatHudFixedFloat(io.Framerate, fpsText, sizeof(fpsText));
        FormatHudFixedFloat(perfLast.frameCpuMs, cpuLastText, sizeof(cpuLastText));
        FormatHudFixedFloat(perfAvg.frameCpuMs, cpuAvgText, sizeof(cpuAvgText));
        FormatHudFixedFloat(frameBudget60, budget60Text, sizeof(budget60Text));
        FormatHudFixedFloat(perfLast.updateTotalMs, updateText, sizeof(updateText));
        FormatHudFixedFloat(perfLast.updateInputMs, updateInputText, sizeof(updateInputText));
        FormatHudFixedFloat(perfLast.sceneUpdateMs, updateSceneText, sizeof(updateSceneText));
        FormatHudFixedFloat(GetInputKeyboardMouseMs(), inputKbmText, sizeof(inputKbmText));
        FormatHudFixedFloat(GetInputXInputMs(), inputXiText, sizeof(inputXiText));
        FormatHudFixedFloat(GetInputDirectInputMs(), inputDiText, sizeof(inputDiText));
        FormatHudFixedFloat(perfLast.drawTotalMs, drawText, sizeof(drawText));
        FormatHudFixedFloat(perfLast.beginDrawMs, beginDrawText, sizeof(beginDrawText));
        FormatHudFixedFloat(perfLast.sceneDrawMs, sceneDrawText, sizeof(sceneDrawText));
        FormatHudFixedFloat(perfLast.overlayDrawMs, overlayDrawText, sizeof(overlayDrawText));
        FormatHudFixedFloat(perfLast.endDrawMs, endDrawText, sizeof(endDrawText));

        // hudを用意する。
        // hud は hudを保持し、sprintf_s に渡すときに使う。
        char hud[768];
        sprintf_s(
            hud,
            u8"FPS %s\n"
            u8"Scene %s\n"
            u8"CPU Last %s ms / Avg %s ms / 60FPS %s ms\n"
            u8"Update %s ms (Input %s / Scene %s)\n"
            u8"Input %s ms (KBM %s / XI %s / DI %s)\n"
            u8"Draw %s ms (Begin %s / Scene %s / Overlay %s / Present %s)\n"
            u8"マウス (%.0f, %.0f) [F2で閉じる]",
            fpsText,
            GetSceneProfileName(perfLast.scene),
            cpuLastText,
            cpuAvgText,
            budget60Text,
            updateText,
            updateInputText,
            updateSceneText,
            updateInputText,
            inputKbmText,
            inputXiText,
            inputDiText,
            drawText,
            beginDrawText,
            sceneDrawText,
            overlayDrawText,
            endDrawText,
            io.MousePos.x,
            io.MousePos.y);

        // * hudTemplateを用意する。
        // hudTemplate は hudTemplateを保持し、CalcTextSize に渡すときに使う。
        const char* hudTemplate =
            u8"FPS 888.88\n"
            u8"Scene NarakuPieceEditor\n"
            u8"CPU Last 888.88 ms / Avg 888.88 ms / 60FPS 888.88 ms\n"
            u8"Update 888.88 ms (Input 888.88 / Scene 888.88)\n"
            u8"Input 888.88 ms (KBM 888.88 / XI 888.88 / DI 888.88)\n"
            u8"Draw 888.88 ms (Begin 888.88 / Scene 888.88 / Overlay 888.88 / Present 888.88)\n"
            u8"マウス (8888, 8888) [F2で閉じる]";

        // text サイズを用意する。
        // textSize は CalcTextSize から取得した テキスト サイズ。後続の計算や参照に使う。
        const ImVec2 textSize = ImGui::CalcTextSize(hudTemplate);
        // boxMin は box 最小を保持し、AddRectFilled に渡すときに使う。
        const ImVec2 boxMin(vp->Pos.x + vp->Size.x - textSize.x - pad.x * 2.0f - 10.0f, vp->Pos.y + 10.0f);
        // boxMax は box 最大を保持し、AddRectFilled に渡すときに使う。
        const ImVec2 boxMax(boxMin.x + textSize.x + pad.x * 2.0f, boxMin.y + textSize.y + pad.y * 2.0f);
        dl->AddRectFilled(boxMin, boxMax, IM_COL32(0, 0, 0, 160), 4.0f);
        dl->AddRect(boxMin, boxMax, borderColor, 4.0f);
        dl->AddText(ImVec2(boxMin.x + pad.x, boxMin.y + pad.y), IM_COL32(255, 255, 255, 255), hud);
    }
}
#endif

#include <crtdbg.h>
#include <cstdlib>
#include <ctime>

// _CrtSetDbgFlagを処理する。srandを処理する。
HRESULT Init(HWND hWnd, UINT width, UINT height)
{
#ifdef _DEBUG
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif

    // 結果を用意する。
    // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
    const HRESULT result = InitDirectX(hWnd, width, height, false);
    if (FAILED(result))
    {
        return result;
    }

    // srandを処理する。
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    // Initを処理する。
    Geometory::Init();
    Sprite::Init();
    InitInput(hWnd);
    ShaderList::Init();
    SceneManager::Init();
    return result;
}

// Uninitを処理する。入力を終了処理で解放する。
void Uninit()
{
    SceneManager::Uninit();
    ShaderList::Uninit();
    UninitInput();
    Sprite::Uninit();
    Geometory::Uninit();
    UninitDirectX();
}

// フレームを開始する。入力の状態を進める。
void Update()
{
#if defined(NARAKU_EDITOR_BUILD)
    EditorPerformanceProfiler::BeginFrame();
#endif

#ifdef _DEBUG
    // updateStart は NowMS から取得した update 開始。後続の計算や参照に使う。
    const double updateStart = NowMS();
    // sectionStart は section 開始を作業値として保持し、処理中に更新する。
    double sectionStart = updateStart;
#endif

    // 入力の状態を進める。
    UpdateInput();

#ifdef _DEBUG
    g_perfFrameWorking.updateInputMs = static_cast<float>(NowMS() - sectionStart);
    sectionStart = NowMS();
#endif

    // Updateを処理する。
    SceneManager::Update();

#ifdef _DEBUG
    g_perfFrameWorking.sceneUpdateMs = static_cast<float>(NowMS() - sectionStart);
    g_perfFrameWorking.updateTotalMs = static_cast<float>(NowMS() - updateStart);
    g_perfFrameWorking.scene = SceneManager::GetCurrent();
#endif
}

// 描画 Direct Xを開始する。g_perfFrameWorking.beginDrawMsを更新する。
void Draw()
{
#ifdef _DEBUG
    // drawStart は NowMS から取得した draw 開始。後続の計算や参照に使う。
    const double drawStart = NowMS();
    // sectionStart は section 開始を作業値として保持し、処理中に更新する。
    double sectionStart = drawStart;
#endif

    // 描画 Direct Xを開始する。
    BeginDrawDirectX();

#ifdef _DEBUG
    g_perfFrameWorking.beginDrawMs = static_cast<float>(NowMS() - sectionStart);
#endif

#if defined(NARAKU_EDITOR_BUILD)
    if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_DockingEnable)
    {
        ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);
    }
#endif

#ifdef _DEBUG
    sectionStart = NowMS();
#endif

    // 描画を処理する。
    SceneManager::Draw();

#ifdef _DEBUG
    g_perfFrameWorking.sceneDrawMs = static_cast<float>(NowMS() - sectionStart);
#endif

#if defined(NARAKU_EDITOR_BUILD)
    EditorPerformanceProfiler::DrawWindow();
#endif

#ifdef _DEBUG
    sectionStart = NowMS();
    DrawPerformanceOverlay();
    g_perfFrameWorking.overlayDrawMs = static_cast<float>(NowMS() - sectionStart);
    sectionStart = NowMS();
#endif

    // 描画 Direct Xを終える。
    EndDrawDirectX();

#ifdef _DEBUG
    g_perfFrameWorking.endDrawMs = static_cast<float>(NowMS() - sectionStart);
    g_perfFrameWorking.drawTotalMs = static_cast<float>(NowMS() - drawStart);
    g_perfFrameWorking.frameCpuMs = g_perfFrameWorking.updateTotalMs + g_perfFrameWorking.drawTotalMs;
    g_perfFrameWorking.scene = SceneManager::GetCurrent();
    CommitPerfFrame(g_perfFrameWorking);
#endif
}
