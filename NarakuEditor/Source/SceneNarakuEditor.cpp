#include "SceneNarakuEditor.h"
#include "EditorPerformanceProfiler.h"

#include "Defines.h"
#include "DirectX.h"
#include "Geometory.h"
#include "Input.h"
#include "SceneManager.h"
#include "Sprite.h"
#include "Texture.h"
#include "imgui.h"
#include <commdlg.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <cstdio>
#include <string>

using namespace DirectX;

namespace
{
    // Shared constants for editor timing, picking, and camera behavior.
    // kDt は kDtを保持し、UpdateCamera に渡すときに使う。
    const float kDt = 1.0f / fFPS;

    // kDepthScale は k 深度 倍率の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kDepthScale = 0.35f;

    // kPickThresholdPx は k Pick 閾値 Pxの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kPickThresholdPx = 18.0f;

    // kVertexDragScale は k 頂点 Drag 倍率の固定値。ApplyHeightDeltaToSelectedVertices に渡すときの基準にする。
    constexpr float kVertexDragScale = 0.035f;
    // kCellDragScale は k セル Drag 倍率の固定値。ApplyHeightDeltaToSelectedCells に渡すときの基準にする。
    constexpr float kCellDragScale = 0.035f;

    // kMinPitch は k 最小 上下角の固定値。ClampValue に渡すときの基準にする。
    constexpr float kMinPitch = 0.15f;

    // kMaxPitch は k 最大 上下角の固定値。ClampValue に渡すときの基準にする。
    constexpr float kMaxPitch = 1.35f;

    // kMinDistance は k 最小 距離の固定値。ClampValue に渡すときの基準にする。
    constexpr float kMinDistance = 6.0f;

    // kMaxDistance は k 最大 距離の固定値。ClampValue に渡すときの基準にする。
    constexpr float kMaxDistance = 120.0f;

    // エディタ Viewport サイズを取得する。
    DirectX::XMFLOAT2 GetEditorViewportSize()
    {
        EDITOR_PROFILE_FUNCTION();
        // displaySize は display サイズを保持し、処理対象の数や範囲を決めるために使う。
        const ImVec2 displaySize = ImGui::GetIO().DisplaySize;
        // width は 幅を保持し、処理結果として呼び出し元へ返す。
        const float width = (displaySize.x > 1.0f) ? displaySize.x : static_cast<float>(SCREEN_WIDTH);
        // height は 高さを保持し、処理結果として呼び出し元へ返す。
        const float height = (displaySize.y > 1.0f) ? displaySize.y : static_cast<float>(SCREEN_HEIGHT);
        return { width, height };
    }


    // Labels used by the ground texture selector.
    // kGroundTextureLabels は k Ground テクスチャ Labelsを保持し、処理結果として呼び出し元へ返す。
    const char* kGroundTextureLabels[] =
{
    u8"草地",
    u8"土",
    u8"岩",
    u8"湿地"
};

    // Convert size_t to int for index-based editor code.
    // Intへ変換する。
    int ToInt(size_t value)
    {
        EDITOR_PROFILE_FUNCTION();
        return static_cast<int>(value);
    }

    // Clamp helper kept local so the editor does not depend on newer STL helpers.
    // 値を許容範囲へ収める。
    template<typename T>
    T ClampValue(const T& value, const T& minValue, const T& maxValue)
    {
        EDITOR_PROFILE_FUNCTION();
        return (value < minValue) ? minValue : ((value > maxValue) ? maxValue : value);
    }

    // Return a 2D vector length in screen space.
    // エディタ PROFILE FUNCTIONを処理する。
    float Length2D(float x, float y)
    {
        EDITOR_PROFILE_FUNCTION();
        return std::sqrt(x * x + y * y);
    }

    // メニュー Check 状態を設定する。
    void SetMenuCheckState(HMENU menuBar, UINT commandId, bool checked)
    {
        EDITOR_PROFILE_FUNCTION();
        CheckMenuItem(menuBar, commandId, MF_BYCOMMAND | (checked ? MF_CHECKED : MF_UNCHECKED));
    }

    // メニュー Radio 状態を設定する。
    void SetMenuRadioState(HMENU menuBar, UINT commandId, const UINT* commandIds, int count)
    {
        EDITOR_PROFILE_FUNCTION();

        // iがcount未満の範囲を順に処理する。各回で メニュー Check 状態を設定する。
        for (int i = 0; i < count; ++i)
        {
            SetMenuCheckState(menuBar, commandIds[i], commandIds[i] == commandId);
        }
    }
}


    // Extract the parent directory portion from an absolute file path.
    // Directory_Partを取得する。
    std::wstring GetDirectoryPart(const wchar_t* path)
    {
        EDITOR_PROFILE_FUNCTION();

        if (path == nullptr || path[0] == L'\0')
        {
            return {};
        }

        // full パスを用意する。
        const std::wstring fullPath(path);
        // slashPos は find_last_of から取得した slash 位置。処理結果として呼び出し元に返す。
        const size_t slashPos = fullPath.find_last_of(L"\\/");
        return (slashPos == std::wstring::npos) ? std::wstring() : fullPath.substr(0, slashPos);
    }

// Build editor-only resources and load the current map.
// SceneNarakuEditor のインスタンスを初期化する。
SceneNarakuEditor::SceneNarakuEditor()
{
    EDITOR_PROFILE_FUNCTION();

    // デバッグ White テクスチャを更新する。
    m_debugWhiteTexture = new Texture();

    // whitePixelを用意する。
    // whitePixel は whitePixelを保持し、Create に渡すときに使う。
    const unsigned int whitePixel = 0xffffffff;

    // Createを処理する。
    m_debugWhiteTexture->Create(DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1, &whitePixel);
    InitializeMap();
}

// Release editor-only temporary resources.
// SceneNarakuEditor が破棄されるときに保持している状態を終了する。
SceneNarakuEditor::~SceneNarakuEditor()
{
    EDITOR_PROFILE_FUNCTION();
    SAFE_DELETE(m_debugWhiteTexture);
}

// show Generated プレビュー ウィンドウを更新する。
void SceneNarakuEditor::ShowGeneratedPreviewWindow()
{
    m_showGeneratedPreviewWindow = true;
}

// Native メニュー コマンドに対応する入力やイベントを処理する。
bool SceneNarakuEditor::HandleNativeMenuCommand(unsigned int commandId)
{
    EDITOR_PROFILE_FUNCTION();

    // (commandId) に応じて メニュー 保存 マップ と メニュー 保存 マップ As と メニュー Open マップ と メニュー Create New マップ と メニュー Publish Maps などの処理を振り分ける。
    switch (commandId)
    {
    case MenuSaveMap:
        SaveCurrentMap();
        return true;
    case MenuSaveMapAs:
        SaveCurrentMapAs();
        return true;
    case MenuOpenMap:
        OpenMapByDialog();
        return true;
    case MenuCreateNewMap:
        CreateNewMap();
        return true;
    case MenuPublishMaps:
    {
        // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
        const int result = std::system("powershell -NoProfile -ExecutionPolicy Bypass -File ..\\Tools\\Publish-NarakuMaps.ps1 -Action Publish");
        m_lastIoMessage = result == 0 ? u8"ゲーム側へMapsを発行しました。" : u8"実行中なので保存できません";
        AppendOperationLog(m_lastIoMessage);
        return true;
    }

    case MenuRestorePublishedMaps:
    {
        // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
        const int result = std::system("powershell -NoProfile -ExecutionPolicy Bypass -File ..\\Tools\\Publish-NarakuMaps.ps1 -Action Restore");
        m_lastIoMessage = result == 0 ? u8"直近のMaps発行バックアップを復元しました。" : u8"Mapsの復元に失敗しました。";
        AppendOperationLog(m_lastIoMessage);
        return true;
    }

    case MenuToggleGeneratedPreview:
        m_showGeneratedPreviewWindow = !m_showGeneratedPreviewWindow;
        return true;
    case MenuStartGeneratedWalkPreview:
        TryLaunchPlaytest();
        return true;
    case MenuToggleAutoFocus:
        m_autoFocusSelection = !m_autoFocusSelection;
        AppendOperationLog(std::string(u8"メニュー設定: 自動フォーカス同期 = ") + (m_autoFocusSelection ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleDisplaySettingsWindow:
        m_showDisplaySettingsWindow = !m_showDisplaySettingsWindow;
        AppendOperationLog(std::string(u8"メニュー設定: 表示設定ウィンドウ = ") + (m_showDisplaySettingsWindow ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleFloorPreview:
        m_showFloorPreview = !m_showFloorPreview;
        AppendOperationLog(std::string(u8"メニュー設定: 床プレビュー = ") + (m_showFloorPreview ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleGridLines:
        m_showGridLines = !m_showGridLines;
        AppendOperationLog(std::string(u8"メニュー設定: グリッド線 = ") + (m_showGridLines ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleFullGridLines:
        m_showFullGridLines = !m_showFullGridLines;
        AppendOperationLog(std::string(u8"メニュー設定: 全グリッド線 = ") + (m_showFullGridLines ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleDetailedFloorPreview:
        m_useDetailedFloorPreview = !m_useDetailedFloorPreview;
        AppendOperationLog(std::string(u8"メニュー設定: 高精細床プレビュー = ") + (m_useDetailedFloorPreview ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleRopePreview:
        m_showRopePreview = !m_showRopePreview;
        AppendOperationLog(std::string(u8"メニュー設定: ロープ表示 = ") + (m_showRopePreview ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleMiningPreview:
        m_showMiningPreview = !m_showMiningPreview;
        AppendOperationLog(std::string(u8"メニュー設定: 採掘ポイント表示 = ") + (m_showMiningPreview ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleStartReturnPreview:
        m_showStartReturnPreview = !m_showStartReturnPreview;
        AppendOperationLog(std::string(u8"メニュー設定: 開始/帰還地点表示 = ") + (m_showStartReturnPreview ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleBoundaryPreview:
        m_showBoundaryPreview = !m_showBoundaryPreview;
        AppendOperationLog(std::string(u8"メニュー設定: 境界表示 = ") + (m_showBoundaryPreview ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleHoveredVertexPreview:
        m_showHoveredVertexPreview = !m_showHoveredVertexPreview;
        AppendOperationLog(std::string(u8"メニュー設定: ホバー頂点 = ") + (m_showHoveredVertexPreview ? u8"ON" : u8"OFF"));
        return true;
    case MenuTogglePositionSnap:
        m_enablePositionSnap = !m_enablePositionSnap;
        AppendOperationLog(std::string(u8"メニュー設定: 位置スナップ = ") + (m_enablePositionSnap ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleCellCenterSnap:
        m_snapToCellCenter = !m_snapToCellCenter;
        AppendOperationLog(std::string(u8"メニュー設定: セル中心スナップ = ") + (m_snapToCellCenter ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleInvertOrbitY:
        m_invertOrbitY = !m_invertOrbitY;
        AppendOperationLog(std::string(u8"メニュー設定: Alt+左ドラッグY反転 = ") + (m_invertOrbitY ? u8"ON" : u8"OFF"));
        return true;
    case MenuSnapTopView:
        SnapCameraToTopView();
        AppendOperationLog(u8"メニュー操作: 真上ビューへ切り替え");
        return true;
    case MenuFocusSelection:
        FocusSelection();
        AppendOperationLog(u8"メニュー操作: 選択対象へフォーカス");
        return true;
    case MenuToggleMapWindow:
        m_showMapWindow = !m_showMapWindow;
        AppendOperationLog(std::string(u8"メニュー表示: 地形エディタ本体 = ") + (m_showMapWindow ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleLayerWindow:
        m_showLayerWindow = !m_showLayerWindow;
        AppendOperationLog(std::string(u8"メニュー表示: レイヤー = ") + (m_showLayerWindow ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleRopeWindow:
        m_showRopeWindow = !m_showRopeWindow;
        AppendOperationLog(std::string(u8"メニュー表示: ロープ = ") + (m_showRopeWindow ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleMiningWindow:
        m_showMiningWindow = !m_showMiningWindow;
        AppendOperationLog(std::string(u8"メニュー表示: 採掘ポイント = ") + (m_showMiningWindow ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleInspectorWindow:
        m_showInspectorWindow = !m_showInspectorWindow;
        AppendOperationLog(std::string(u8"メニュー表示: インスペクタ = ") + (m_showInspectorWindow ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleFeatureWindow:
        m_showFeatureWindow = !m_showFeatureWindow;
        AppendOperationLog(std::string(u8"メニュー表示: 機能紹介 = ") + (m_showFeatureWindow ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleOperationLogWindow:
        m_showOperationLogWindow = !m_showOperationLogWindow;
        AppendOperationLog(std::string(u8"メニュー表示: 操作ログ = ") + (m_showOperationLogWindow ? u8"ON" : u8"OFF"));
        return true;
    case MenuToggleHelpWindow:
        m_showHelpWindow = !m_showHelpWindow;
        AppendOperationLog(std::string(u8"メニュー表示: 操作説明 = ") + (m_showHelpWindow ? u8"ON" : u8"OFF"));
        return true;
    case MenuFrontAlpha015:
        m_frontLayerAlpha = 0.15f;
        AppendOperationLog(u8"メニュー設定: 前景地形アルファ = 0.15");
        return true;
    case MenuFrontAlpha030:
        m_frontLayerAlpha = 0.30f;
        AppendOperationLog(u8"メニュー設定: 前景地形アルファ = 0.30");
        return true;
    case MenuFrontAlpha050:
        m_frontLayerAlpha = 0.50f;
        AppendOperationLog(u8"メニュー設定: 前景地形アルファ = 0.50");
        return true;
    case MenuFrontAlpha075:
        m_frontLayerAlpha = 0.75f;
        AppendOperationLog(u8"メニュー設定: 前景地形アルファ = 0.75");
        return true;
    case MenuFrontAlpha100:
        m_frontLayerAlpha = 1.00f;
        AppendOperationLog(u8"メニュー設定: 前景地形アルファ = 1.00");
        return true;
    case MenuDetailedLimit128:
        m_detailedFloorPreviewCellLimit = 128;
        AppendOperationLog(u8"メニュー設定: 高精細セル上限 = 128");
        return true;
    case MenuDetailedLimit256:
        m_detailedFloorPreviewCellLimit = 256;
        AppendOperationLog(u8"メニュー設定: 高精細セル上限 = 256");
        return true;
    case MenuDetailedLimit512:
        m_detailedFloorPreviewCellLimit = 512;
        AppendOperationLog(u8"メニュー設定: 高精細セル上限 = 512");
        return true;
    case MenuDetailedLimit1024:
        m_detailedFloorPreviewCellLimit = 1024;
        AppendOperationLog(u8"メニュー設定: 高精細セル上限 = 1024");
        return true;
    case MenuDetailedLimit2048:
        m_detailedFloorPreviewCellLimit = 2048;
        AppendOperationLog(u8"メニュー設定: 高精細セル上限 = 2048");
        return true;
    case MenuDetailedLimit4096:
        m_detailedFloorPreviewCellLimit = 4096;
        AppendOperationLog(u8"メニュー設定: 高精細セル上限 = 4096");
        return true;
    default:
        return false;
    }
}

// Native メニュー 状態を同期する。
void SceneNarakuEditor::SyncNativeMenuState(HMENU menuBar) const
{
    EDITOR_PROFILE_FUNCTION();

    if (menuBar == nullptr)
    {
        return;
    }

    // メニュー Check 状態を設定する。
    SetMenuCheckState(menuBar, MenuToggleAutoFocus, m_autoFocusSelection);
    SetMenuCheckState(menuBar, MenuToggleDisplaySettingsWindow, m_showDisplaySettingsWindow);
    SetMenuCheckState(menuBar, MenuToggleFloorPreview, m_showFloorPreview);
    SetMenuCheckState(menuBar, MenuToggleGridLines, m_showGridLines);
    SetMenuCheckState(menuBar, MenuToggleFullGridLines, m_showFullGridLines);
    SetMenuCheckState(menuBar, MenuToggleDetailedFloorPreview, m_useDetailedFloorPreview);
    SetMenuCheckState(menuBar, MenuToggleRopePreview, m_showRopePreview);
    SetMenuCheckState(menuBar, MenuToggleMiningPreview, m_showMiningPreview);
    SetMenuCheckState(menuBar, MenuToggleStartReturnPreview, m_showStartReturnPreview);
    SetMenuCheckState(menuBar, MenuToggleBoundaryPreview, m_showBoundaryPreview);
    SetMenuCheckState(menuBar, MenuToggleHoveredVertexPreview, m_showHoveredVertexPreview);
    SetMenuCheckState(menuBar, MenuTogglePositionSnap, m_enablePositionSnap);
    SetMenuCheckState(menuBar, MenuToggleCellCenterSnap, m_snapToCellCenter);
    SetMenuCheckState(menuBar, MenuToggleInvertOrbitY, m_invertOrbitY);
    SetMenuCheckState(menuBar, MenuToggleMapWindow, m_showMapWindow);
    SetMenuCheckState(menuBar, MenuToggleLayerWindow, m_showLayerWindow);
    SetMenuCheckState(menuBar, MenuToggleRopeWindow, m_showRopeWindow);
    SetMenuCheckState(menuBar, MenuToggleMiningWindow, m_showMiningWindow);
    SetMenuCheckState(menuBar, MenuToggleInspectorWindow, m_showInspectorWindow);
    SetMenuCheckState(menuBar, MenuToggleFeatureWindow, m_showFeatureWindow);
    SetMenuCheckState(menuBar, MenuToggleOperationLogWindow, m_showOperationLogWindow);
    SetMenuCheckState(menuBar, MenuToggleHelpWindow, m_showHelpWindow);
    SetMenuCheckState(menuBar, MenuToggleGeneratedPreview, m_showGeneratedPreviewWindow);

    // alphaIds[]を用意する。
    // alphaIds は alphaIdsを保持し、SetMenuRadioState に渡すときに使う。
    const UINT alphaIds[] =
    {
        MenuFrontAlpha015,
        MenuFrontAlpha030,
        MenuFrontAlpha050,
        MenuFrontAlpha075,
        MenuFrontAlpha100
    };
    // selectedAlphaId は 選択 Alpha IDを保持し、SetMenuRadioState に渡すときに使う。
    UINT selectedAlphaId = MenuFrontAlpha030;

    if (m_frontLayerAlpha <= 0.22f) selectedAlphaId = MenuFrontAlpha015;
    else if (m_frontLayerAlpha <= 0.40f) selectedAlphaId = MenuFrontAlpha030;
    else if (m_frontLayerAlpha <= 0.62f) selectedAlphaId = MenuFrontAlpha050;
    else if (m_frontLayerAlpha <= 0.87f) selectedAlphaId = MenuFrontAlpha075;
    else selectedAlphaId = MenuFrontAlpha100;
    SetMenuRadioState(menuBar, selectedAlphaId, alphaIds, _countof(alphaIds));

    // detailedLimitIds[]を用意する。
    // detailedLimitIds は detailed 上限 Idsを保持し、SetMenuRadioState に渡すときに使う。
    const UINT detailedLimitIds[] =
    {
        MenuDetailedLimit128,
        MenuDetailedLimit256,
        MenuDetailedLimit512,
        MenuDetailedLimit1024,
        MenuDetailedLimit2048,
        MenuDetailedLimit4096
    };
    // selectedLimitId は 選択 上限 IDを保持し、SetMenuRadioState に渡すときに使う。
    UINT selectedLimitId = MenuDetailedLimit128;

    if (m_detailedFloorPreviewCellLimit <= 128) selectedLimitId = MenuDetailedLimit128;
    else if (m_detailedFloorPreviewCellLimit <= 256) selectedLimitId = MenuDetailedLimit256;
    else if (m_detailedFloorPreviewCellLimit <= 512) selectedLimitId = MenuDetailedLimit512;
    else if (m_detailedFloorPreviewCellLimit <= 1024) selectedLimitId = MenuDetailedLimit1024;
    else if (m_detailedFloorPreviewCellLimit <= 2048) selectedLimitId = MenuDetailedLimit2048;
    else selectedLimitId = MenuDetailedLimit4096;
    SetMenuRadioState(menuBar, selectedLimitId, detailedLimitIds, _countof(detailedLimitIds));
}

// Load the current map and normalize the initial selection state.
// マップを初期化する。
void SceneNarakuEditor::InitializeMap()
{
    EDITOR_PROFILE_FUNCTION();
    LoadCurrentMap();
    EnsureSelectionValid();
    FocusSelection();
}

// Advance camera input, picking, and edit interactions for one frame.
// エディタ PROFILE FUNCTIONを処理する。Shortcutsに対応する入力やイベントを処理する。
void SceneNarakuEditor::Update()
{
    EDITOR_PROFILE_FUNCTION();
    HandleShortcuts();
    UpdateCamera(kDt);
    ApplyCameraMatrices();
    UpdateSelectionAndEditing();

    // 条件 (IsRawKeyTrigger('F')) を確認する。
    if (IsRawKeyTrigger('F'))
    {
        FocusSelection();
    }
}

// Render the 3D preview first, then draw the editor UI.
// エディタ PROFILE FUNCTIONを処理する。カメラ Matricesを反映する。
void SceneNarakuEditor::Draw()
{
    EDITOR_PROFILE_FUNCTION();
    ApplyCameraMatrices();

    // ワールドを描画する。
    DrawWorld();

    // エディタ UIを描画する。
    DrawEditorUi();
    DrawMarqueeOverlay();
}

// Update the Unity-style editor camera from mouse and keyboard input.
// カメラの状態を進める。
void SceneNarakuEditor::UpdateCamera(float dt)
{
    EDITOR_PROFILE_FUNCTION();
    ImGuiIO& io = ImGui::GetIO();

    // allow Mouse カメラを用意する。
    // allowMouseCamera は allow Mouse カメラのフラグ。条件分岐の切り替えに使う。
    const bool allowMouseCamera = !io.WantCaptureMouse;
    // allowKeyboardCamera は allow Keyboard カメラのフラグ。条件分岐の切り替えに使う。
    const bool allowKeyboardCamera = !io.WantCaptureKeyboard;

    // mouseDeltaを用意する。
    // mouseDelta は GetMouseDelta から取得した mouse 差分。後続の計算や参照に使う。
    const POINT mouseDelta = GetMouseDelta();

    // 条件 (allowMouseCamera && io.KeyAlt && IsMouseLeftPress()) を確認する。
    if (allowMouseCamera && io.KeyAlt && IsMouseLeftPress())
    {
        m_cameraYaw -= static_cast<float>(mouseDelta.x) * 0.010f;
        // orbitPitchSign は orbit 上下角 Signを保持し、関連する処理で状態や値を参照するために使う。
        const float orbitPitchSign = m_invertOrbitY ? -1.0f : 1.0f;
        m_cameraPitch += static_cast<float>(mouseDelta.y) * 0.010f * orbitPitchSign;
    }

    // カメラ Pitchを更新する。
    m_cameraPitch = ClampValue(m_cameraPitch, kMinPitch, kMaxPitch);

    // 条件 (allowMouseCamera && IsMouseMiddlePress()) を確認する。
    if (allowMouseCamera && IsMouseMiddlePress())
    {
        // eye は XMVectorSet から取得した eye。XMVector3Cross に渡すときに使う。
        const XMVECTOR eye = XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f);
        // target は XMVectorSet から取得した 対象。XMVector3Cross に渡すときに使う。
        const XMVECTOR target = XMVectorSet(
            std::cos(m_cameraPitch) * std::cos(m_cameraYaw),
            std::sin(m_cameraPitch),
            std::cos(m_cameraPitch) * std::sin(m_cameraYaw),
            0.0f);
        // up は XMVectorSet から取得した up。XMVector3Cross に渡すときに使う。
        const XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
        // right は XMVector3Normalize から取得した right。XMVector3Cross に渡すときに使う。
        XMVECTOR right = XMVector3Normalize(XMVector3Cross(up, target - eye));
        // cameraUp は XMVector3Normalize から取得した カメラ Up。XMStoreFloat3 に渡すときに使う。
        XMVECTOR cameraUp = XMVector3Normalize(XMVector3Cross(target - eye, right));

        // right3を用意する。
        // right3 は right3を保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 right3 = {};
        // up3 は up3を保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 up3 = {};
        XMStoreFloat3(&right3, right);
        XMStoreFloat3(&up3, cameraUp);

        // panScaleを用意する。
        // panScale は pan 倍率を保持し、関連する処理で状態や値を参照するために使う。
        const float panScale = std::max(0.05f, m_cameraDistance * 0.0025f);
        // horizontalDelta は horizontal 差分を保持し、関連する処理で状態や値を参照するために使う。
        const float horizontalDelta = static_cast<float>(mouseDelta.x);
        // verticalDelta は vertical 差分を保持し、関連する処理で状態や値を参照するために使う。
        const float verticalDelta = static_cast<float>(mouseDelta.y);

        // m_cameraTarget.xを更新する。
        m_cameraTarget.x += right3.x * horizontalDelta * panScale;
        m_cameraTarget.y += right3.y * horizontalDelta * panScale;
        m_cameraTarget.z += right3.z * horizontalDelta * panScale;

        // m_cameraTarget.xを更新する。
        m_cameraTarget.x -= up3.x * verticalDelta * panScale;
        m_cameraTarget.y -= up3.y * verticalDelta * panScale;
        m_cameraTarget.z -= up3.z * verticalDelta * panScale;
    }

    // mouseWheelDeltaを用意する。
    // mouseWheelDelta は GetMouseWheelDelta から取得した mouse Wheel 差分。後続処理を続けられるか判定するために使う。
    const float mouseWheelDelta = GetMouseWheelDelta();

    if (allowMouseCamera && mouseWheelDelta != 0.0f)
    {
        m_cameraDistance -= mouseWheelDelta * std::max(1.0f, m_cameraDistance * 0.10f);
        m_cameraDistance = ClampValue(m_cameraDistance, kMinDistance, kMaxDistance);
    }

    // 条件 (allowMouseCamera && allowKeyboardCamera && IsMouseRightPress()) を確認する。
    if (allowMouseCamera && allowKeyboardCamera && IsMouseRightPress())
    {
        // moveSpeed は 移動 速度を保持し、関連する処理で状態や値を参照するために使う。
        const float moveSpeed = std::max(4.0f, m_cameraDistance * 0.35f) * dt;
        // forwardX は cos から取得した forward X座標。後続の計算や参照に使う。
        const float forwardX = std::cos(m_cameraYaw);
        // forwardZ は sin から取得した forward Z座標。後続の計算や参照に使う。
        const float forwardZ = std::sin(m_cameraYaw);
        // rightX は right X座標を保持し、関連する処理で状態や値を参照するために使う。
        const float rightX = -forwardZ;
        // rightZ は right Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const float rightZ = forwardX;

        // 条件 (IsRawKeyPress('W')) を確認する。
        if (IsRawKeyPress('W'))
        {
            m_cameraTarget.x -= forwardX * moveSpeed;
            m_cameraTarget.z -= forwardZ * moveSpeed;
        }

        if (IsRawKeyPress('S'))
        {
            m_cameraTarget.x += forwardX * moveSpeed;
            m_cameraTarget.z += forwardZ * moveSpeed;
        }

        if (IsRawKeyPress('D'))
        {
            m_cameraTarget.x += rightX * moveSpeed;
            m_cameraTarget.z += rightZ * moveSpeed;
        }

        if (IsRawKeyPress('A'))
        {
            m_cameraTarget.x -= rightX * moveSpeed;
            m_cameraTarget.z -= rightZ * moveSpeed;
        }

        if (IsRawKeyPress('E'))
        {
            m_cameraTarget.y += moveSpeed;
        }

        if (IsRawKeyPress('Q'))
        {
            m_cameraTarget.y -= moveSpeed;
        }
    }
}

// Handle picking, gizmo drags, and mode-specific edit input.
// Selection_And_Editingの状態を進める。
void SceneNarakuEditor::UpdateSelectionAndEditing()
{
    EDITOR_PROFILE_FUNCTION();
    EnsureSelectionValid();

    // 条件 (ImGui::GetIO().WantCaptureMouse) を確認する。
    if (ImGui::GetIO().WantCaptureMouse)
    {
        m_draggingVertexHeight = false;
        m_draggingCellHeight = false;
        m_draggingRopePosition = false;
        m_draggingMiningPointPosition = false;
        m_draggingLayerPointPosition = false;
        m_marqueeSelecting = false;
        return;
    }

    // mousePosを用意する。
    // mousePos は GetMousePosition から取得した mouse 位置。後続処理を続けられるか判定するために使う。
    const POINT mousePos = GetMousePosition();
    // mouseDelta は GetMouseDelta から取得した mouse 差分。後続の計算や参照に使う。
    const POINT mouseDelta = GetMouseDelta();
    // shiftPressed は shiftPressedのフラグ。条件分岐の切り替えに使う。
    const bool shiftPressed = IsRawKeyPress(VK_SHIFT) || IsRawKeyPress(VK_LSHIFT) || IsRawKeyPress(VK_RSHIFT);
    // ctrlPressed は ctrlPressedのフラグ。条件分岐の切り替えに使う。
    const bool ctrlPressed = IsRawKeyPress(VK_CONTROL) || IsRawKeyPress(VK_LCONTROL) || IsRawKeyPress(VK_RCONTROL);

    // 条件 (m_editMode == EditMode::Terrain && !ImGui::GetIO().KeyAlt) を確認する。
    if (m_editMode == EditMode::Terrain && !ImGui::GetIO().KeyAlt)
    {
        if (m_marqueeSelecting)
        {
            m_marqueeEnd = mousePos;

            if (!IsMouseLeftPress())
            {
                ApplyMarqueeSelection();
                m_marqueeSelecting = false;
            }

            return;
        }

        // 条件 (shiftPressed && IsMouseLeftTrigger()) を確認する。
        if (shiftPressed && IsMouseLeftTrigger())
        {
            m_marqueeSelecting = true;
            m_marqueeStart = mousePos;
            m_marqueeEnd = mousePos;
            return;
        }
    }

    // 条件 (m_editMode == EditMode::Rope) を確認する。
    if (m_editMode == EditMode::Rope)
    {
        if (m_draggingRopePosition)
        {
            if (IsMouseLeftPress() &&
                m_selectedRope >= 0 &&
                m_selectedRope < ToInt(m_mapData.ropes.size()))
            {
                NarakuMap::RopePoint& rope = m_mapData.ropes[m_selectedRope];
                // previousTop は 直前 Topを保持し、関連する処理で状態や値を参照するために使う。
                const NarakuMap::Vec2 previousTop = rope.topXZ;
                DragPointOnLayerPlane(rope.topXZ, rope.topLayerId);
                rope.bottomXZ.x += rope.topXZ.x - previousTop.x;
                rope.bottomXZ.z += rope.topXZ.z - previousTop.z;
                return;
            }

            m_draggingRopePosition = false;
        }
    }

    // 条件 (m_editMode == EditMode::MiningPoint) を確認する。
    if (m_editMode == EditMode::MiningPoint)
    {
        if (m_draggingMiningPointPosition)
        {
            if (IsMouseLeftPress() &&
                m_selectedMiningPoint >= 0 &&
                m_selectedMiningPoint < ToInt(m_mapData.miningPoints.size()))
            {
                DragPointOnLayerPlane(m_mapData.miningPoints[m_selectedMiningPoint].xz, m_mapData.miningPoints[m_selectedMiningPoint].layerId);
                return;
            }

            m_draggingMiningPointPosition = false;
        }
    }

    // 条件 (m_draggingLayerPointPosition) を確認する。
    if (m_draggingLayerPointPosition)
    {
        if (IsMouseLeftPress())
        {
            if (NarakuMap::LayerPoint* point = GetSelectedLayerPoint())
            {
                DragPointOnLayerPlane(point->xz, point->layerId);
                return;
            }
        }

        m_draggingLayerPointPosition = false;
    }

    // 条件 (m_editMode == EditMode::Terrain) を確認する。
    if (m_editMode == EditMode::Terrain)
    {
        if (m_terrainEditTarget == TerrainEditTarget::Vertex &&
            m_selectedVertex.layerIndex >= 0 &&
            m_draggingVertexHeight &&
            IsMouseLeftPress())
        {
            ApplyHeightDeltaToSelectedVertices(-static_cast<float>(mouseDelta.y) * kVertexDragScale);
            return;
        }

        // 条件 (m_terrainEditTarget == TerrainEditTarget::Face && m_selectedCell.layerIndex >= 0  など を確認する。
        if (m_terrainEditTarget == TerrainEditTarget::Face &&
            m_selectedCell.layerIndex >= 0 &&
            m_draggingCellHeight &&
            IsMouseLeftPress())
        {
            ApplyHeightDeltaToSelectedCells(-static_cast<float>(mouseDelta.y) * kCellDragScale);
            return;
        }

        // 条件 (!IsMouseLeftPress()) を確認する。
        if (!IsMouseLeftPress())
        {
            m_draggingVertexHeight = false;
            m_draggingCellHeight = false;
        }
    }

    // 条件 (!IsMouseLeftTrigger()) を確認する。
    if (!IsMouseLeftTrigger())
    {
        return;
    }

    // 条件 (ImGui::GetIO().KeyAlt) を確認する。
    if (ImGui::GetIO().KeyAlt)
    {
        return;
    }

    // 条件 (m_armLayerPointPlacement && m_selectedLayerPoint != LayerPointSelectionTarget::None) を確認する。
    if (m_armLayerPointPlacement && m_selectedLayerPoint != LayerPointSelectionTarget::None)
    {
        if (NarakuMap::LayerPoint* point = GetSelectedLayerPoint())
        {
            PushUndoSnapshot();
            m_draggingLayerPointPosition = true;
            m_armLayerPointPlacement = false;
            DragPointOnLayerPlane(point->xz, point->layerId);

            if (m_autoFocusSelection)
            {
                FocusSelection();
            }

            return;
        }

        m_armLayerPointPlacement = false;
    }

    // picked レイヤー 地点を用意する。
    // pickedLayerPoint は picked レイヤー 地点を保持し、条件を満たすか判定するために使う。
    LayerPointSelectionTarget pickedLayerPoint = LayerPointSelectionTarget::None;

    if (PickLayerPoint(mousePos, pickedLayerPoint))
    {
        if (pickedLayerPoint == m_selectedLayerPoint)
        {
            if (NarakuMap::LayerPoint* point = GetSelectedLayerPoint())
            {
                PushUndoSnapshot();
                m_draggingLayerPointPosition = true;
                m_armLayerPointPlacement = false;
                DragPointOnLayerPlane(point->xz, point->layerId);
                return;
            }
        }

        // 選択済み レイヤー 地点を更新する。
        m_selectedLayerPoint = pickedLayerPoint;
        m_armLayerPointPlacement = false;

        if (m_autoFocusSelection)
        {
            FocusSelection();
        }

        return;
    }

    // 条件 (m_editMode == EditMode::Terrain && m_terrainEditTarget == TerrainEditTarget::Vert など を確認する。
    if (m_editMode == EditMode::Terrain &&
        m_terrainEditTarget == TerrainEditTarget::Vertex &&
        IsMouseNearSelectedVertexHandle(mousePos))
    {
        PushUndoSnapshot();
        m_draggingVertexHeight = true;
        return;
    }

    // 条件 (m_editMode == EditMode::Terrain && m_terrainEditTarget == TerrainEditTarget::Face など を確認する。
    if (m_editMode == EditMode::Terrain &&
        m_terrainEditTarget == TerrainEditTarget::Face &&
        IsMouseNearSelectedCellHandle(mousePos))
    {
        PushUndoSnapshot();
        m_draggingCellHeight = true;
        return;
    }


    // 条件 (m_editMode == EditMode::Terrain) を確認する。
    if (m_editMode == EditMode::Terrain)
    {
        if (m_terrainEditTarget == TerrainEditTarget::Vertex)
        {
            // gridX は grid X座標を保持し、条件を満たすか判定するために使う。
            int gridX = -1;
            // gridZ は grid Z座標を保持し、条件を満たすか判定するために使う。
            int gridZ = -1;

            if (PickTerrainVertex(mousePos, gridX, gridZ))
            {
                if (!ctrlPressed)
                {
                    ClearMultiSelection();
                }

                m_selectedLayerPoint = LayerPointSelectionTarget::None;
                m_armLayerPointPlacement = false;
                m_selectedVertex.layerIndex = m_selectedLayer;
                m_selectedVertex.gridX = gridX;
                m_selectedVertex.gridZ = gridZ;
                m_selectedCell.layerIndex = m_selectedLayer;
                m_selectedCell.cellX = ClampValue(gridX, 0, std::max(0, m_mapData.terrainLayers[m_selectedLayer].gridWidth - 2));
                m_selectedCell.cellZ = ClampValue(gridZ, 0, std::max(0, m_mapData.terrainLayers[m_selectedLayer].gridHeight - 2));
                AddSelectedVertex(m_selectedLayer, gridX, gridZ);

                if (m_autoFocusSelection)
                {
                    FocusSelection();
                }
            }
        }
        else
        {
            // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
            int cellX = -1;
            // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
            int cellZ = -1;

            if (PickTerrainCell(mousePos, cellX, cellZ))
            {
                if (!ctrlPressed)
                {
                    ClearMultiSelection();
                }

                m_selectedLayerPoint = LayerPointSelectionTarget::None;
                m_armLayerPointPlacement = false;
                m_selectedCell.layerIndex = m_selectedLayer;
                m_selectedCell.cellX = cellX;
                m_selectedCell.cellZ = cellZ;
                m_selectedVertex.layerIndex = m_selectedLayer;
                m_selectedVertex.gridX = cellX;
                m_selectedVertex.gridZ = cellZ;
                AddSelectedCell(m_selectedLayer, cellX, cellZ);

                if (m_autoFocusSelection)
                {
                    FocusSelection();
                }
            }
        }

        return;
    }

    // 条件 (m_editMode == EditMode::Rope) を確認する。
    if (m_editMode == EditMode::Rope)
    {
        // pickedRope は PickRope から取得した picked ロープ。後続処理を続けられるか判定するために使う。
        const int pickedRope = PickRope(mousePos);

        if (pickedRope >= 0)
        {
            m_editMode = EditMode::Rope;

            if (shiftPressed)
            {
                AddSelectedRope(pickedRope);
                m_selectedRope = pickedRope;
                m_selectedLayerPoint = LayerPointSelectionTarget::None;
                m_armLayerPointPlacement = false;

                if (m_autoFocusSelection)
                {
                    FocusSelection();
                }

                return;
            }

            // 条件 (pickedRope == m_selectedRope) を確認する。
            if (pickedRope == m_selectedRope)
            {
                if (m_multiSelectedRopes.empty())
                {
                    AddSelectedRope(m_selectedRope);
                }

                PushUndoSnapshot();
                m_draggingRopePosition = true;
                NarakuMap::RopePoint& rope = m_mapData.ropes[m_selectedRope];
                // previousTop は 直前 Topを保持し、関連する処理で状態や値を参照するために使う。
                const NarakuMap::Vec2 previousTop = rope.topXZ;
                DragPointOnLayerPlane(rope.topXZ, rope.topLayerId);
                rope.bottomXZ.x += rope.topXZ.x - previousTop.x;
                rope.bottomXZ.z += rope.topXZ.z - previousTop.z;
                return;
            }

            // Multi_Selectionを空にする。
            ClearMultiSelection();
            AddSelectedRope(pickedRope);
            m_selectedRope = pickedRope;
            m_selectedLayerPoint = LayerPointSelectionTarget::None;
            m_armLayerPointPlacement = false;

            if (m_autoFocusSelection)
            {
                FocusSelection();
            }
        }

        return;
    }

    // 条件 (m_editMode == EditMode::MiningPoint) を確認する。
    if (m_editMode == EditMode::MiningPoint)
    {
        // pickedPoint は PickMiningPoint から取得した picked 地点。後続処理を続けられるか判定するために使う。
        const int pickedPoint = PickMiningPoint(mousePos);

        if (pickedPoint >= 0)
        {
            m_editMode = EditMode::MiningPoint;

            if (shiftPressed)
            {
                AddSelectedMiningPoint(pickedPoint);
                m_selectedMiningPoint = pickedPoint;
                m_selectedLayerPoint = LayerPointSelectionTarget::None;
                m_armLayerPointPlacement = false;

                if (m_autoFocusSelection)
                {
                    FocusSelection();
                }

                return;
            }

            // 条件 (pickedPoint == m_selectedMiningPoint) を確認する。
            if (pickedPoint == m_selectedMiningPoint)
            {
                if (m_multiSelectedMiningPoints.empty())
                {
                    AddSelectedMiningPoint(m_selectedMiningPoint);
                }

                PushUndoSnapshot();
                m_draggingMiningPointPosition = true;
                DragPointOnLayerPlane(m_mapData.miningPoints[m_selectedMiningPoint].xz, m_mapData.miningPoints[m_selectedMiningPoint].layerId);
                return;
            }

            // Multi_Selectionを空にする。
            ClearMultiSelection();
            AddSelectedMiningPoint(pickedPoint);
            m_selectedMiningPoint = pickedPoint;
            m_selectedLayerPoint = LayerPointSelectionTarget::None;
            m_armLayerPointPlacement = false;

            if (m_autoFocusSelection)
            {
                FocusSelection();
            }
        }
    }
}

// Move the camera focus target to the currently selected object.
// エディタ PROFILE FUNCTIONを処理する。カメラ 対象を更新する。
void SceneNarakuEditor::FocusSelection()
{
    EDITOR_PROFILE_FUNCTION();

    // 条件 (m_selectedLayerPoint != LayerPointSelectionTarget::None) を確認する。
    if (m_selectedLayerPoint != LayerPointSelectionTarget::None)
    {
        // point は GetSelectedLayerPoint から取得した 地点。後続処理を続けられるか判定するために使う。
        const NarakuMap::LayerPoint* point = GetSelectedLayerPoint();

        if (point != nullptr)
        {
            // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            const int layerIndex = FindLayerIndexById(point->layerId);
            // depth は 深度を保持し、ToWorldY に渡すときに使う。
            const float depth = (layerIndex >= 0) ? m_mapData.terrainLayers[layerIndex].layerDepth : 0.0f;
            m_cameraTarget = XMFLOAT3(point->xz.x, ToWorldY(depth, 0.5f), point->xz.z);
            return;
        }
    }

    // 条件 (m_editMode == EditMode::Terrain && m_terrainEditTarget == TerrainEditTarget::Vert など を確認する。
    if (m_editMode == EditMode::Terrain &&
        m_terrainEditTarget == TerrainEditTarget::Vertex &&
        m_selectedVertex.layerIndex >= 0 &&
        m_selectedVertex.layerIndex < ToInt(m_mapData.terrainLayers.size()))
    {
        const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedVertex.layerIndex];
        // world は GetVertexWorldPosition から取得した world。後続の計算や参照に使う。
        const XMFLOAT3 world = GetVertexWorldPosition(layer, m_selectedVertex.gridX, m_selectedVertex.gridZ);
        m_cameraTarget = world;
        return;
    }

    // 条件 (m_editMode == EditMode::Terrain && m_terrainEditTarget == TerrainEditTarget::Face など を確認する。
    if (m_editMode == EditMode::Terrain &&
        m_terrainEditTarget == TerrainEditTarget::Face &&
        m_selectedCell.layerIndex >= 0 &&
        m_selectedCell.layerIndex < ToInt(m_mapData.terrainLayers.size()))
    {
        const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedCell.layerIndex];
        // cellX は セル X座標を保持し、GetSelectedCellCoords に渡すときに使う。
        int cellX = 0;
        // cellZ は セル Z座標を保持し、GetSelectedCellCoords に渡すときに使う。
        int cellZ = 0;
        GetSelectedCellCoords(layer, cellX, cellZ);
        // p00 は GetVertexWorldPosition から取得した p00。後続の計算や参照に使う。
        const XMFLOAT3 p00 = GetVertexWorldPosition(layer, cellX, cellZ);
        // p10 は GetVertexWorldPosition から取得した p10。後続の計算や参照に使う。
        const XMFLOAT3 p10 = GetVertexWorldPosition(layer, cellX + 1, cellZ);
        // p01 は GetVertexWorldPosition から取得した p01。後続の計算や参照に使う。
        const XMFLOAT3 p01 = GetVertexWorldPosition(layer, cellX, cellZ + 1);
        // p11 は GetVertexWorldPosition から取得した p11。XMFLOAT3 に渡すときに使う。
        const XMFLOAT3 p11 = GetVertexWorldPosition(layer, cellX + 1, cellZ + 1);
        m_cameraTarget = XMFLOAT3(
            (p00.x + p10.x + p01.x + p11.x) * 0.25f,
            (p00.y + p10.y + p01.y + p11.y) * 0.25f,
            (p00.z + p10.z + p01.z + p11.z) * 0.25f);
        return;
    }

    // 条件 (m_editMode == EditMode::Rope && m_selectedRope >= 0 && m_selectedRope < ToInt(m_m など を確認する。
    if (m_editMode == EditMode::Rope &&
        m_selectedRope >= 0 &&
        m_selectedRope < ToInt(m_mapData.ropes.size()))
    {
        const NarakuMap::RopePoint& rope = m_mapData.ropes[m_selectedRope];
        // topIndex は top インデックスを保持し、配列や一覧の参照位置を指定する。
        const int topIndex = FindLayerIndexById(rope.topLayerId);
        // bottomIndex は bottom インデックスを保持し、配列や一覧の参照位置を指定する。
        const int bottomIndex = FindLayerIndexById(rope.bottomLayerId);
        // topDepth は top 深度を保持し、ToWorldY に渡すときに使う。
        const float topDepth = (topIndex >= 0) ? m_mapData.terrainLayers[topIndex].layerDepth : 0.0f;
        // bottomDepth は bottom 深度を保持し、ToWorldY に渡すときに使う。
        const float bottomDepth = (bottomIndex >= 0) ? m_mapData.terrainLayers[bottomIndex].layerDepth : topDepth;
        m_cameraTarget = XMFLOAT3(
            (rope.topXZ.x + rope.bottomXZ.x) * 0.5f,
            ToWorldY((topDepth + bottomDepth) * 0.5f, 0.8f),
            (rope.topXZ.z + rope.bottomXZ.z) * 0.5f);
        return;
    }

    // 条件 (m_editMode == EditMode::MiningPoint && m_selectedMiningPoint >= 0 && m_selectedMi など を確認する。
    if (m_editMode == EditMode::MiningPoint &&
        m_selectedMiningPoint >= 0 &&
        m_selectedMiningPoint < ToInt(m_mapData.miningPoints.size()))
    {
        const NarakuMap::MiningPoint& point = m_mapData.miningPoints[m_selectedMiningPoint];
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = FindLayerIndexById(point.layerId);
        // depth は 深度を保持し、ToWorldY に渡すときに使う。
        const float depth = (layerIndex >= 0) ? m_mapData.terrainLayers[layerIndex].layerDepth : 0.0f;
        m_cameraTarget = XMFLOAT3(point.xz.x, ToWorldY(depth, 0.5f), point.xz.z);
        return;
    }

    // カメラ 対象を更新する。
    m_cameraTarget = { 0.0f, 0.0f, 0.0f };
}

// Build an unused path for a new map file in the default map directory.
// Unique Untitled マップ パスを生成する。
std::wstring SceneNarakuEditor::MakeUniqueUntitledMapPath() const
{
    EDITOR_PROFILE_FUNCTION();
    // baseDirectory は GetDirectoryPart から取得した baseDirectory。処理結果として呼び出し元に返す。
    const std::wstring baseDirectory = GetDirectoryPart(NarakuMap::GetDefaultMapPath());
    // absoluteBaseDirectory は GetDirectoryPart から取得した absoluteBaseDirectory。後続の計算や参照に使う。
    const std::wstring absoluteBaseDirectory = GetDirectoryPart(NarakuMap::ResolveMapPathForFileSystem(NarakuMap::GetDefaultMapPath()).c_str());

    if (baseDirectory.empty())
    {
        return L"Untitled_01.json";
    }

    // indexが999以下の範囲を順に処理する。各回で swprintf_sを処理する。
    for (int index = 1; index <= 999; ++index)
    {
        // fileName は ファイル 名前を保持し、swprintf_s に渡すときに使う。
        wchar_t fileName[64] = {};
        swprintf_s(fileName, L"Untitled_%02d.json", index);
        // candidate は candidateを保持し、処理結果として呼び出し元へ返す。
        const std::wstring candidate = baseDirectory + L"\\" + fileName;
        // absoluteCandidate は absoluteCandidateを保持し、条件を満たすか判定するために使う。
        const std::wstring absoluteCandidate = absoluteBaseDirectory + L"\\" + fileName;

        if (GetFileAttributesW(absoluteCandidate.c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            return candidate;
        }
    }

    // baseDirectory + L"\\Untitled_Overflow.json"を返す。
    return baseDirectory + L"\\Untitled_Overflow.json";
}

// Open a Win32 file dialog and return the chosen map path.
// PromptMapPath の条件を判定して結果を返す。
bool SceneNarakuEditor::PromptMapPath(bool saveDialog, std::wstring& outPath) const
{
    EDITOR_PROFILE_FUNCTION();
    // filePath は ファイル パスを保持し、wcsncpy_s に渡すときに使う。
    wchar_t filePath[MAX_PATH] = {};
    // currentPath は GetCurrentMapPath から取得した 現在 パス。後続処理を続けられるか判定するために使う。
    const wchar_t* currentPath = NarakuMap::GetCurrentMapPath();

    if (currentPath != nullptr && currentPath[0] != L'\0')
    {
        // absoluteCurrentPath は ResolveMapPathForFileSystem から取得した absolute 現在 パス。wcsncpy_s に渡すときに使う。
        const std::wstring absoluteCurrentPath = NarakuMap::ResolveMapPathForFileSystem(currentPath);
        wcsncpy_s(filePath, absoluteCurrentPath.c_str(), _TRUNCATE);
    }

    // initialDirectoryを用意する。
    // initialDirectory は GetDirectoryPart から取得した initialDirectory。後続の計算や参照に使う。
    const std::wstring initialDirectory = GetDirectoryPart(NarakuMap::ResolveMapPathForFileSystem(NarakuMap::GetDefaultMapPath()).c_str());

    // ofnを用意する。
    // ofn は ofnを保持し、GetSaveFileNameW に渡すときに使う。
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    ofn.lpstrFilter = L"JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = filePath;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrInitialDir = initialDirectory.empty() ? nullptr : initialDirectory.c_str();
    ofn.lpstrDefExt = L"json";
    ofn.Flags = OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    ofn.Flags |= saveDialog
        ? (OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT)
        : (OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST);

    // dialog 結果を用意する。
    // dialogResult は dialog 結果を保持し、条件を満たすか判定するために使う。
    const BOOL dialogResult = saveDialog ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);

    if (!dialogResult)
    {
        return false;
    }

    // out パスを更新する。
    outPath = filePath;
    return true;
}

// Save the current map data to the active JSON file.
// 現在 マップを保存する。
bool SceneNarakuEditor::SaveCurrentMap()
{
    EDITOR_PROFILE_FUNCTION();
    // errorMessage は エラー Messageを保持し、条件を満たすか判定するために使う。
    std::string errorMessage;
    // savePath は GetCurrentMapPath から取得した 保存 パス。後続処理を続けられるか判定するために使う。
    const wchar_t* savePath = NarakuMap::GetCurrentMapPath();

    if (NarakuMap::SaveMap(savePath, m_mapData, &errorMessage))
    {
        m_lastIoMessage = u8"保存しました: " + WideToUtf8(savePath);
        AppendOperationLog(m_lastIoMessage);
        return true;
    }

    // m_lastIoMessageを更新する。
    m_lastIoMessage = u8"保存失敗: " + errorMessage;
    AppendOperationLog(m_lastIoMessage);
    return false;
}

// Choose a new path and save the current map there.
// 現在 マップ Asを保存する。
bool SceneNarakuEditor::SaveCurrentMapAs()
{
    EDITOR_PROFILE_FUNCTION();
    // selectedPath は 選択 パスを保持し、条件を満たすか判定するために使う。
    std::wstring selectedPath;

    if (!PromptMapPath(true, selectedPath))
    {
        m_lastIoMessage = u8"別名保存をキャンセルしました";
        AppendOperationLog(m_lastIoMessage);
        return false;
    }

    // 選択済み パス Beforeを用意する。
    // selectedPathBefore は 選択 パス 変更前を保持し、条件を満たすか判定するために使う。
    const std::wstring selectedPathBefore = selectedPath;
    NarakuMap::SetCurrentMapPath(selectedPath.c_str());
    // resolvedCurrentPath は ResolveMapPathForFileSystem から取得した resolved 現在 パス。後続処理を続けられるか判定するために使う。
    const std::wstring resolvedCurrentPath = NarakuMap::ResolveMapPathForFileSystem(NarakuMap::GetCurrentMapPath());

    if (_wcsicmp(selectedPathBefore.c_str(), resolvedCurrentPath.c_str()) != 0)
    {
        m_lastIoMessage = u8"保存先を Assets/Maps 配下へ正規化しました: " + WideToUtf8(NarakuMap::GetCurrentMapPath());
        AppendOperationLog(m_lastIoMessage);
    }

    return SaveCurrentMap();
}

// Load the active JSON file or regenerate a default map when missing.
// 現在 マップを読み込む。
bool SceneNarakuEditor::LoadCurrentMap()
{
    EDITOR_PROFILE_FUNCTION();
    // errorMessage は エラー Messageを保持し、条件を満たすか判定するために使う。
    std::string errorMessage;

    if (NarakuMap::LoadMap(NarakuMap::GetCurrentMapPath(), m_mapData, &errorMessage))
    {
        EnsureSelectionValid();
        m_undoStack.clear();
        m_redoStack.clear();
        InvalidateValidationCache();
        m_lastIoMessage = u8"読込しました: " + WideToUtf8(NarakuMap::GetCurrentMapPath());
        AppendOperationLog(m_lastIoMessage);
        return true;
    }

    // マップ データを更新する。
    m_mapData = NarakuMap::CreateDefaultMap();

    // m_mapData.terrainLayersの要素数分を順に処理する。各回で Ensure レイヤー Heightsを処理する。Ensure レイヤー 頂点 Enabledを処理する。
    for (NarakuMap::TerrainLayer& layer : m_mapData.terrainLayers)
    {
        NarakuMap::EnsureLayerHeights(layer);
        NarakuMap::EnsureLayerVertexEnabled(layer);
        NarakuMap::EnsureLayerCellAttributes(layer);
    }

    // 保存 Errorを用意する。
    // saveError は 保存 エラーを保持し、条件を満たすか判定するために使う。
    std::string saveError;

    if (NarakuMap::SaveMap(NarakuMap::GetCurrentMapPath(), m_mapData, &saveError))
    {
        EnsureSelectionValid();
        m_undoStack.clear();
        m_redoStack.clear();
        InvalidateValidationCache();
        m_lastIoMessage = u8"初期マップを作成しました: " + WideToUtf8(NarakuMap::GetCurrentMapPath());
        AppendOperationLog(m_lastIoMessage);
        return true;
    }

    // m_lastIoMessageを更新する。
    m_lastIoMessage = u8"読込失敗: " + errorMessage + u8" / 保存失敗: " + saveError;
    AppendOperationLog(m_lastIoMessage);
    return false;
}

// Select a map file and load it into the editor.
// マップ By Dialogを開く。
bool SceneNarakuEditor::OpenMapByDialog()
{
    EDITOR_PROFILE_FUNCTION();
    // selectedPath は 選択 パスを保持し、条件を満たすか判定するために使う。
    std::wstring selectedPath;

    if (!PromptMapPath(false, selectedPath))
    {
        m_lastIoMessage = u8"読込をキャンセルしました";
        AppendOperationLog(m_lastIoMessage);
        return false;
    }

    // 選択済み パス Beforeを用意する。
    // selectedPathBefore は 選択 パス 変更前を保持し、条件を満たすか判定するために使う。
    const std::wstring selectedPathBefore = selectedPath;
    NarakuMap::SetCurrentMapPath(selectedPath.c_str());
    // resolvedCurrentPath は ResolveMapPathForFileSystem から取得した resolved 現在 パス。後続処理を続けられるか判定するために使う。
    const std::wstring resolvedCurrentPath = NarakuMap::ResolveMapPathForFileSystem(NarakuMap::GetCurrentMapPath());

    if (_wcsicmp(selectedPathBefore.c_str(), resolvedCurrentPath.c_str()) != 0)
    {
        m_lastIoMessage = u8"読込先を Assets/Maps 配下へ正規化しました: " + WideToUtf8(NarakuMap::GetCurrentMapPath());
        AppendOperationLog(m_lastIoMessage);
    }

    // loaded は loadedのフラグ。条件分岐の切り替えに使う。
    const bool loaded = LoadCurrentMap();

    if (loaded)
    {
        FocusSelection();
    }

    return loaded;
}

// Create a new map from the default template and assign an untitled path.
// New マップを作成する。
void SceneNarakuEditor::CreateNewMap()
{
    EDITOR_PROFILE_FUNCTION();
    NarakuMap::SetCurrentMapPath(MakeUniqueUntitledMapPath().c_str());
    m_mapData = NarakuMap::CreateDefaultMap();

    // m_mapData.terrainLayersの要素数分を順に処理する。各回で Ensure レイヤー Heightsを処理する。Ensure レイヤー 頂点 Enabledを処理する。
    for (NarakuMap::TerrainLayer& layer : m_mapData.terrainLayers)
    {
        NarakuMap::EnsureLayerHeights(layer);
        NarakuMap::EnsureLayerVertexEnabled(layer);
        NarakuMap::EnsureLayerCellAttributes(layer);
    }

    // EnsureSelectionValidを処理する。
    EnsureSelectionValid();
    m_undoStack.clear();
    m_redoStack.clear();
    InvalidateValidationCache();
    m_lastIoMessage = u8"新規マップを作成しました。必要なら別名保存してください: " + WideToUtf8(NarakuMap::GetCurrentMapPath());
    AppendOperationLog(m_lastIoMessage);
    FocusSelection();
}

// Clamp all selection indices and repair per-layer height storage.
// エディタ PROFILE FUNCTIONを処理する。選択済み レイヤーを更新する。
void SceneNarakuEditor::EnsureSelectionValid()
{
    EDITOR_PROFILE_FUNCTION();

    if (m_mapData.terrainLayers.empty())
    {
        m_selectedLayer = -1;
        m_selectedRope = -1;
        m_selectedMiningPoint = -1;
        m_selectedVertex = {};
        m_selectedCell = {};
        ClearMultiSelection();
        return;
    }

    // m_mapData.terrainLayersの要素数分を順に処理する。各回で Ensure レイヤー Heightsを処理する。Ensure レイヤー セル Attributesを処理する。
    for (NarakuMap::TerrainLayer& layer : m_mapData.terrainLayers)
    {
        NarakuMap::EnsureLayerHeights(layer);
        NarakuMap::EnsureLayerCellAttributes(layer);
    }

    // 選択済み レイヤーを更新する。
    m_selectedLayer = ClampValue(m_selectedLayer, 0, ToInt(m_mapData.terrainLayers.size()) - 1);

    // fallback レイヤー IDを用意する。
    // fallbackLayerId は fallback レイヤー IDを保持し、関連する処理で状態や値を参照するために使う。
    const int fallbackLayerId = m_mapData.terrainLayers[m_selectedLayer].id;

    if (NarakuMap::FindLayerIndexById(m_mapData, m_mapData.playerStartPoint.layerId) < 0)
    {
        m_mapData.playerStartPoint.layerId = fallbackLayerId;
    }

    if (NarakuMap::FindLayerIndexById(m_mapData, m_mapData.returnPoint.layerId) < 0)
    {
        m_mapData.returnPoint.layerId = fallbackLayerId;
    }

    // 条件 (m_mapData.ropes.empty()) を確認する。
    if (m_mapData.ropes.empty())
    {
        m_selectedRope = -1;
        m_multiSelectedRopes.clear();
    }
    else
    {
        m_selectedRope = ClampValue(m_selectedRope, -1, ToInt(m_mapData.ropes.size()) - 1);
        m_multiSelectedRopes.erase(
            std::remove_if(
                m_multiSelectedRopes.begin(),
                m_multiSelectedRopes.end(),
                [this](int index)
                {
                    return index < 0 || index >= ToInt(m_mapData.ropes.size());
                }),
            m_multiSelectedRopes.end());
        if (m_selectedRope < 0 && !m_multiSelectedRopes.empty())
        {
            m_selectedRope = m_multiSelectedRopes.front();
        }
    }

    // 条件 (m_mapData.miningPoints.empty()) を確認する。
    if (m_mapData.miningPoints.empty())
    {
        m_selectedMiningPoint = -1;
        m_multiSelectedMiningPoints.clear();
    }
    else
    {
        m_selectedMiningPoint = ClampValue(m_selectedMiningPoint, -1, ToInt(m_mapData.miningPoints.size()) - 1);
        m_multiSelectedMiningPoints.erase(
            std::remove_if(
                m_multiSelectedMiningPoints.begin(),
                m_multiSelectedMiningPoints.end(),
                [this](int index)
                {
                    return index < 0 || index >= ToInt(m_mapData.miningPoints.size());
                }),
            m_multiSelectedMiningPoints.end());
        if (m_selectedMiningPoint < 0 && !m_multiSelectedMiningPoints.empty())
        {
            m_selectedMiningPoint = m_multiSelectedMiningPoints.front();
        }
    }

    // & currentLayerを用意する。
    NarakuMap::TerrainLayer& currentLayer = m_mapData.terrainLayers[m_selectedLayer];

    if (m_selectedVertex.layerIndex < 0 ||
        m_selectedVertex.layerIndex >= ToInt(m_mapData.terrainLayers.size()))
    {
        m_selectedVertex.layerIndex = m_selectedLayer;
        m_selectedVertex.gridX = 0;
        m_selectedVertex.gridZ = 0;
    }

    // 条件 (m_selectedVertex.layerIndex == m_selectedLayer) を確認する。
    if (m_selectedVertex.layerIndex == m_selectedLayer)
    {
        m_selectedVertex.gridX = ClampValue(m_selectedVertex.gridX, 0, std::max(0, currentLayer.gridWidth - 1));
        m_selectedVertex.gridZ = ClampValue(m_selectedVertex.gridZ, 0, std::max(0, currentLayer.gridHeight - 1));

        if (!NarakuMap::IsVertexEnabled(currentLayer, m_selectedVertex.gridX, m_selectedVertex.gridZ))
        {
            // foundEnabledVertex は found 有効 頂点のフラグ。対象の状態を表すために使う。
            bool foundEnabledVertex = false;

            // 継続条件 gridZ < currentLayer.gridHeight && !foundEnabledVertex を満たす間繰り返す。各回で m_selectedVertex.gridXを更新する。m_selectedVertex.gridZを更新する。
            // gridZ は grid Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int gridZ = 0; gridZ < currentLayer.gridHeight && !foundEnabledVertex; ++gridZ)
            {
                // gridXがcurrentLayer.gridWidth未満の範囲を順に処理する。各回で m_selectedVertex.gridXを更新する。m_selectedVertex.gridZを更新する。
                // gridX は grid X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
                for (int gridX = 0; gridX < currentLayer.gridWidth; ++gridX)
                {
                    if (!NarakuMap::IsVertexEnabled(currentLayer, gridX, gridZ))
                    {
                        continue;
                    }

                    // m_selectedVertex.gridXを更新する。
                    m_selectedVertex.gridX = gridX;
                    m_selectedVertex.gridZ = gridZ;
                    foundEnabledVertex = true;
                    break;
                }
            }
        }
    }

    // 条件 (m_selectedCell.layerIndex < 0 || m_selectedCell.layerIndex >= ToInt(m_mapData.ter など を確認する。
    if (m_selectedCell.layerIndex < 0 ||
        m_selectedCell.layerIndex >= ToInt(m_mapData.terrainLayers.size()))
    {
        m_selectedCell.layerIndex = m_selectedLayer;
        m_selectedCell.cellX = 0;
        m_selectedCell.cellZ = 0;
    }

    // 条件 (m_selectedCell.layerIndex == m_selectedLayer) を確認する。
    if (m_selectedCell.layerIndex == m_selectedLayer)
    {
        m_selectedCell.cellX = ClampValue(m_selectedCell.cellX, 0, std::max(0, currentLayer.gridWidth - 2));
        m_selectedCell.cellZ = ClampValue(m_selectedCell.cellZ, 0, std::max(0, currentLayer.gridHeight - 2));
    }

    // eraseを処理する。
    m_multiSelectedVertices.erase(
        std::remove_if(
            m_multiSelectedVertices.begin(),
            m_multiSelectedVertices.end(),
            [this](const VertexSelection& selection)
            {
                if (selection.layerIndex < 0 || selection.layerIndex >= ToInt(m_mapData.terrainLayers.size()))
                {
                    return true;
                }

                const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[selection.layerIndex];
                return selection.gridX < 0 || selection.gridX >= layer.gridWidth || selection.gridZ < 0 || selection.gridZ >= layer.gridHeight ||
                    !NarakuMap::IsVertexEnabled(layer, selection.gridX, selection.gridZ);
            }),
        m_multiSelectedVertices.end());

    // eraseを処理する。
    m_multiSelectedCells.erase(
        std::remove_if(
            m_multiSelectedCells.begin(),
            m_multiSelectedCells.end(),
            [this](const CellSelection& selection)
            {
                if (selection.layerIndex < 0 || selection.layerIndex >= ToInt(m_mapData.terrainLayers.size()))
                {
                    return true;
                }

                const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[selection.layerIndex];
                return selection.cellX < 0 || selection.cellX >= std::max(0, layer.gridWidth - 1) ||
                    selection.cellZ < 0 || selection.cellZ >= std::max(0, layer.gridHeight - 1);
            }),
        m_multiSelectedCells.end());
}

// Build and submit view and projection matrices for rendering and picking.
// カメラ Matricesを反映する。
void SceneNarakuEditor::ApplyCameraMatrices()
{
    EDITOR_PROFILE_FUNCTION();

    // cosPitchを用意する。
    // cosPitch は cos から取得した cos 上下角。後続の計算や参照に使う。
    const float cosPitch = std::cos(m_cameraPitch);
    // eyePos は eye 位置を保持し、XMVectorSet に渡すときに使う。
    const XMFLOAT3 eyePos =
    {
        m_cameraTarget.x + std::cos(m_cameraYaw) * cosPitch * m_cameraDistance,
        m_cameraTarget.y + std::sin(m_cameraPitch) * m_cameraDistance,
        m_cameraTarget.z + std::sin(m_cameraYaw) * cosPitch * m_cameraDistance
    };

    // eyeを用意する。
    // eye は XMVectorSet から取得した eye。XMMatrixLookAtLH に渡すときに使う。
    const XMVECTOR eye = XMVectorSet(eyePos.x, eyePos.y, eyePos.z, 1.0f);
    // target は XMVectorSet から取得した 対象。XMMatrixLookAtLH に渡すときに使う。
    const XMVECTOR target = XMVectorSet(m_cameraTarget.x, m_cameraTarget.y, m_cameraTarget.z, 1.0f);
    // up は XMVectorSet から取得した up。XMMatrixLookAtLH に渡すときに使う。
    const XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
    // viewMatrix は XMMatrixLookAtLH から取得した ビュー Matrix。XMStoreFloat4x4 に渡すときに使う。
    const XMMATRIX viewMatrix = XMMatrixLookAtLH(eye, target, up);

    // viewport サイズを用意する。
    // viewportSize は GetEditorViewportSize から取得した viewport サイズ。後続の計算や参照に使う。
    const DirectX::XMFLOAT2 viewportSize = GetEditorViewportSize();
    // aspect は aspectを保持し、XMMatrixPerspectiveFovLH に渡すときに使う。
    const float aspect = viewportSize.x / viewportSize.y;
    // projectionMatrix は XMMatrixPerspectiveFovLH から取得した projectionMatrix。XMStoreFloat4x4 に渡すときに使う。
    const XMMATRIX projectionMatrix = XMMatrixPerspectiveFovLH(XMConvertToRadians(55.0f), aspect, 0.1f, 1000.0f);

    // XMStoreFloat4x4を処理する。
    XMStoreFloat4x4(&m_viewMatrix, viewMatrix);
    XMStoreFloat4x4(&m_projectionMatrix, projectionMatrix);

    // 描画 ビューを用意する。
    // drawView は draw ビューを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 drawView = {};
    // drawProjection は drawProjectionを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 drawProjection = {};
    XMStoreFloat4x4(&drawView, XMMatrixTranspose(viewMatrix));
    XMStoreFloat4x4(&drawProjection, XMMatrixTranspose(projectionMatrix));
    Geometory::SetView(drawView);
    Geometory::SetProjection(drawProjection);
    Sprite::SetView(drawView);
    Sprite::SetProjection(drawProjection);
}

// Draw terrain, helpers, ropes, and mining points in the 3D preview.
// ワールドを描画する。
void SceneNarakuEditor::DrawWorld()
{
    EDITOR_PROFILE_FUNCTION();

    // iがToInt(m_mapData.terrainLayers.size())未満の範囲を順に処理する。各回で 地形 レイヤーを描画する。
    for (int i = 0; i < ToInt(m_mapData.terrainLayers.size()); ++i)
    {
        DrawTerrainLayer(m_mapData.terrainLayers[i], i);
    }

    // 条件 (m_editMode == EditMode::Terrain && m_terrainEditTarget == TerrainEditTarget::Vert など を確認する。
    if (m_editMode == EditMode::Terrain && m_terrainEditTarget == TerrainEditTarget::Vertex && m_showHoveredVertexPreview)
    {
        DrawHoveredVertexHighlight();
    }

    // 条件 (m_showRopePreview) を確認する。
    if (m_showRopePreview)
    {
        DrawRopes();
    }

    // 条件 (m_showMiningPreview) を確認する。
    if (m_showMiningPreview)
    {
        DrawMiningPoints();
    }

    // 条件 (m_showStartReturnPreview) を確認する。
    if (m_showStartReturnPreview)
    {
        DrawStartAndReturnPoints();
    }


    // 条件 (m_editMode == EditMode::Terrain) を確認する。
    if (m_editMode == EditMode::Terrain)
    {
        DrawVertexGizmo();
    }

    // Linesを描画する。
    Geometory::DrawLines();
}

// Draw every ImGui window that makes up the editor UI.
// エディタ UIを描画する。
void SceneNarakuEditor::DrawEditorUi()
{
    EDITOR_PROFILE_FUNCTION();

    if (m_showMapWindow)
    {
        DrawMapWindow();
    }

    // 条件 (m_showDisplaySettingsWindow) を確認する。
    if (m_showDisplaySettingsWindow)
    {
        DrawDisplaySettingsWindow();
    }

    // 条件 (m_showLayerWindow) を確認する。
    if (m_showLayerWindow)
    {
        DrawLayerWindow();
    }

    // 条件 (m_showRopeWindow) を確認する。
    if (m_showRopeWindow)
    {
        DrawRopeWindow();
    }

    // 条件 (m_showMiningWindow) を確認する。
    if (m_showMiningWindow)
    {
        DrawMiningWindow();
    }

    // 条件 (m_showInspectorWindow) を確認する。
    if (m_showInspectorWindow)
    {
        DrawInspectorWindow();
    }

    // 条件 (m_showFeatureWindow) を確認する。
    if (m_showFeatureWindow)
    {
        DrawFeatureWindow();
    }

    // 条件 (m_showOperationLogWindow) を確認する。
    if (m_showOperationLogWindow)
    {
        DrawOperationLogWindow();
    }

    // 条件 (m_showHelpWindow) を確認する。
    if (m_showHelpWindow)
    {
        DrawHelpWindow();
    }

    // 条件 (m_showGeneratedPreviewWindow) を確認する。
    if (m_showGeneratedPreviewWindow)
    {
        DrawGeneratedPreviewWindow();
    }

    // Transient_Popupsを描画する。
    DrawTransientPopups();
}

// Generated プレビュー ウィンドウを描画する。
void SceneNarakuEditor::DrawGeneratedPreviewWindow()
{
    EDITOR_PROFILE_WINDOW(u8"15段階生成プレビュー");
    ImGui::SetNextWindowSize(ImVec2(430.0f, 330.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin(u8"15段階生成プレビュー", &m_showGeneratedPreviewWindow))
    {
        ImGui::End();
        return;
    }

    // TextUnformattedを処理する。
    ImGui::TextUnformatted(u8"ゲームと同じ生成器で第一層上層～第五層下層を構成します。");
    ImGui::InputScalar(u8"乱数シード", ImGuiDataType_U64, &m_generatedPreviewSeed);
    ImGui::Checkbox(u8"シードを固定", &m_generatedPreviewSeedFixed);
    ImGui::SliderInt(u8"開始深度", &m_generatedPreviewDepth, 1, 5);
    // sublayers は sublayersを保持し、Combo に渡すときに使う。
    const char* sublayers[] = { u8"上層", u8"中層", u8"下層" };
    ImGui::Combo(u8"開始段階", &m_generatedPreviewSublayer, sublayers, 3);
    ImGui::SliderInt(u8"開始エリア番号", &m_generatedPreviewArea, 1, 4);
    ImGui::Checkbox(u8"開始・帰還地点のあるエリアでスポーン", &m_generatedPreviewSpawnAtReturnArea);

    if (m_generatedPreviewSpawnAtReturnArea)
    {
        ImGui::TextDisabled(u8"開始深度・段階・エリア番号の指定より優先されます。");
    }

    // areaModes は エリア Modesを保持し、条件を満たすか判定するために使う。
    const char* areaModes[] = { u8"ゲーム抽選（2または4）", "2", "4" };

    if (ImGui::BeginChild("PreviewAreaCounts", ImVec2(0.0f, 120.0f), true))
    {
        // stageが15未満の範囲を順に処理する。各回で IDを積む。Next アイテム 幅を設定する。
        for (int stage = 0; stage < 15; ++stage)
        {
            ImGui::PushID(stage);
            // layer は レイヤーを保持し、Text に渡すときに使う。
            const char* layer = sublayers[stage % 3];
            ImGui::SetNextItemWidth(150.0f);
            int& storedCount = m_generatedPreviewAreaCounts[static_cast<std::size_t>(stage)];
            // displayMode は display モードを保持し、条件を満たすか判定するために使う。
            int displayMode = storedCount == 2 ? 1 : (storedCount == 4 ? 2 : 0);

            if (ImGui::Combo("##count", &displayMode, areaModes, 3))
                storedCount = displayMode == 1 ? 2 : (displayMode == 2 ? 4 : 0);
            ImGui::SameLine();
            ImGui::Text(u8"第%d層 %s", stage / 3 + 1, layer);
            ImGui::PopID();
        }
    }

    ImGui::EndChild();
    ImGui::Separator();

    // 条件 (ImGui::Button(u8"15段階を再生成して歩行確認", ImVec2(250.0f, 0.0f))) を確認する。
    if (ImGui::Button(u8"15段階を再生成して歩行確認", ImVec2(250.0f, 0.0f)))
    {
        // selectedStage は 選択 ステージを保持し、配列や一覧の参照位置を指定する。
        const int selectedStage = (m_generatedPreviewDepth - 1) * 3 + m_generatedPreviewSublayer;
        // selectedAreaMode は 選択 エリア モードを保持し、条件を満たすか判定するために使う。
        const int selectedAreaMode = m_generatedPreviewAreaCounts[static_cast<std::size_t>(selectedStage)];

        if (selectedAreaMode > 0)
        {
            m_generatedPreviewArea = std::min(m_generatedPreviewArea, selectedAreaMode);
        }

        if (!m_generatedPreviewSeedFixed)
        {
            m_generatedPreviewSeed =
                (static_cast<unsigned long long>(std::time(nullptr)) << 32) ^
                static_cast<unsigned long long>(std::clock());
        }

        // config は configを保持し、条件を満たすか判定するために使う。
        std::ofstream config("Assets/Config/naraku_editor_preview.cfg", std::ios::trunc);

        if (!config)
        {
            m_lastIoMessage = u8"生成プレビュー設定を保存できません。";
        }
        else
        {
            config << "seed=" << m_generatedPreviewSeed << '\n';
            config << "depth=" << m_generatedPreviewDepth << '\n';
            config << "sublayer=" << m_generatedPreviewSublayer << '\n';
            config << "area=" << m_generatedPreviewArea << '\n';
            config << "spawnAtReturnArea=" << (m_generatedPreviewSpawnAtReturnArea ? 1 : 0) << '\n';

            // stageが15未満の範囲を順に処理する。
            for (int stage = 0; stage < 15; ++stage)
            {
                config << "areaCount" << stage << '=' <<
                    m_generatedPreviewAreaCounts[static_cast<std::size_t>(stage)] << '\n';
            }

            config.close();
            TryLaunchPlaytest();
        }
    }

    ImGui::SameLine();

    if (ImGui::Button(u8"シードをコピー"))
    {
        // seed は to_string から取得した seed。SetClipboardText に渡すときに使う。
        const std::string seed = std::to_string(m_generatedPreviewSeed);
        ImGui::SetClipboardText(seed.c_str());
    }

    ImGui::TextWrapped(u8"歩行確認中は敵が停止し、採掘・各資源消費・死亡・本番セーブ更新を無効化します。");
    ImGui::End();
}

// Draw file IO controls and the top-level edit mode selector.
// マップ ウィンドウを描画する。
void SceneNarakuEditor::DrawMapWindow()
{
    EDITOR_PROFILE_FUNCTION();
    EDITOR_PROFILE_WINDOW(u8"奈落塔地形エディタ");
    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(420.0f, 420.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin(u8"奈落塔地形エディタ", &m_showMapWindow))
    {
        ImGui::End();
        return;
    }

    // パス Textを用意する。
    // pathText は WideToUtf8 から取得した パス テキスト。TextWrapped に渡すときに使う。
    const std::string pathText = WideToUtf8(NarakuMap::GetCurrentMapPath());
    ImGui::TextUnformatted(u8"現在のマップ");
    ImGui::TextWrapped("%s", pathText.c_str());

    // 条件 (ImGui::Button(u8"既定マップ内容に戻す", ImVec2(180.0f, 0.0f))) を確認する。
    if (ImGui::Button(u8"既定マップ内容に戻す", ImVec2(180.0f, 0.0f)))
    {
        PushUndoSnapshot();
        m_mapData = NarakuMap::CreateDefaultMap();
        EnsureSelectionValid();
        m_lastIoMessage = u8"既定内容に戻しました";
        AppendOperationLog(m_lastIoMessage);
        FocusSelection();
    }

    // Separatorを処理する。
    ImGui::Separator();
    ImGui::Text(u8"状態: %s", m_lastIoMessage.c_str());
    ImGui::Text(u8"Undo: %d / Redo: %d", ToInt(m_undoStack.size()), ToInt(m_redoStack.size()));
    ImGui::Text(u8"複数選択: 頂点 %d / 面 %d", ToInt(m_multiSelectedVertices.size()), ToInt(m_multiSelectedCells.size()));

    // Separatorを処理する。
    ImGui::Separator();
    ImGui::TextUnformatted(u8"編集モード");
    // modeValue は モード 値を保持し、RadioButton に渡すときに使う。
    int modeValue = static_cast<int>(m_editMode);
    ImGui::RadioButton(u8"地形", &modeValue, static_cast<int>(EditMode::Terrain));
    ImGui::SameLine();
    ImGui::RadioButton(u8"ロープ", &modeValue, static_cast<int>(EditMode::Rope));
    ImGui::SameLine();
    ImGui::RadioButton(u8"採掘ポイント", &modeValue, static_cast<int>(EditMode::MiningPoint));
    m_editMode = static_cast<EditMode>(modeValue);

    // Separatorを処理する。
    ImGui::Separator();
    ImGui::SliderFloat(u8"前景地形アルファ", &m_frontLayerAlpha, 0.05f, 1.0f, "%.2f");
    ImGui::SliderFloat(u8"非作業レイヤー透明度", &m_inactiveLayerAlpha, 0.05f, 1.0f, "%.2f");

    // 描画 レイヤー 地点 エディタを用意する。
    // drawLayerPointEditor は draw レイヤー 地点 Editorを保持し、関連する処理で状態や値を参照するために使う。
    auto drawLayerPointEditor = [this](const char* label, NarakuMap::LayerPoint& point, LayerPointSelectionTarget target)
    {
        ImGui::PushID(label);
        ImGui::Separator();
        ImGui::TextUnformatted(label);

        if (ImGui::Button(u8"選択してフォーカス", ImVec2(140.0f, 0.0f)))
        {
            m_selectedLayerPoint = target;
            m_armLayerPointPlacement = false;
            FocusSelection();
        }

        ImGui::SameLine();

        if (ImGui::Button(u8"3D配置", ImVec2(96.0f, 0.0f)))
        {
            m_selectedLayerPoint = target;
            m_armLayerPointPlacement = true;
            m_lastIoMessage = std::string(label) + u8": シーン上を左クリックで配置します";
            AppendOperationLog(m_lastIoMessage);
            FocusSelection();
        }

        // tempXZを用意する。
        // tempXZ は tempXZを保持し、条件を満たすか判定するために使う。
        NarakuMap::Vec2 tempXZ = point.xz;

        if (ImGui::InputFloat2(u8"位置XZ", &tempXZ.x, "%.2f"))
        {
            PushUndoSnapshot();
            point.xz = tempXZ;

            if (m_enablePositionSnap)
            {
                ApplySnapToPoint(point.xz, point.layerId, m_snapToCellCenter);
            }
        }

        // プレビュー レイヤー Labelを用意する。
        // previewLayerLabel は to_string から取得した preview レイヤー Label。後続処理を続けられるか判定するために使う。
        const std::string previewLayerLabel = std::to_string(point.layerId);

        if (ImGui::BeginCombo(u8"所属レイヤー", previewLayerLabel.c_str()))
        {
            // m_mapData.terrainLayersの要素数分を順に処理する。各回で Undo_Snapshotを積む。point.layerIdを更新する。
            for (const NarakuMap::TerrainLayer& layer : m_mapData.terrainLayers)
            {
                // selected は 選択のフラグ。条件分岐の切り替えに使う。
                const bool selected = (point.layerId == layer.id);
                // comboLabel は comboLabelを保持し、条件を満たすか判定するために使う。
                const std::string comboLabel = "Layer " + std::to_string(layer.id);

                if (ImGui::Selectable(comboLabel.c_str(), selected))
                {
                    PushUndoSnapshot();
                    point.layerId = layer.id;

                    if (m_enablePositionSnap)
                    {
                        ApplySnapToPoint(point.xz, point.layerId, m_snapToCellCenter);
                    }
                }

                if (selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }

            ImGui::EndCombo();
        }

        ImGui::PopID();
    };

    // 描画 レイヤー 地点 エディタを処理する。
    drawLayerPointEditor(u8"プレイヤー開始地点", m_mapData.playerStartPoint, LayerPointSelectionTarget::PlayerStart);
    drawLayerPointEditor(u8"帰還地点", m_mapData.returnPoint, LayerPointSelectionTarget::ReturnPoint);

    // Separatorを処理する。
    ImGui::Separator();

    // auto Fall 開始 高さを用意する。
    // autoFallStartHeight は auto Fall 開始 高さを保持し、条件を満たすか判定するために使う。
    float autoFallStartHeight = m_mapData.autoFallStartHeight;

    if (ImGui::SliderFloat(u8"自動落下開始高さ", &autoFallStartHeight, 0.10f, 3.00f, "%.2fm"))
    {
        PushUndoSnapshot();
        m_mapData.autoFallStartHeight = autoFallStartHeight;
    }

    // & issuesを用意する。
    const std::vector<NarakuMap::ValidationIssue>& issues = GetValidationIssues();
    ImGui::Text(u8"検証結果: %d件", static_cast<int>(issues.size()));

    // issuesの要素数分を順に処理する。各回で TextColoredを処理する。
    for (const NarakuMap::ValidationIssue& issue : issues)
    {
        // color は 色を保持し、TextColored に渡すときに使う。
        const ImVec4 color = (issue.severity == NarakuMap::ValidationIssue::Error)
            ? ImVec4(1.0f, 0.38f, 0.34f, 1.0f)
            : ImVec4(1.0f, 0.82f, 0.32f, 1.0f);
        ImGui::TextColored(color, "%s", issue.message.c_str());
    }

    // 条件 (ImGui::Button(u8"真上ビュー", ImVec2(110.0f, 0.0f))) を確認する。
    if (ImGui::Button(u8"真上ビュー", ImVec2(110.0f, 0.0f)))
    {
        SnapCameraToTopView();
    }

    ImGui::SameLine();

    if (ImGui::Button(u8"プレイテスト起動", ImVec2(180.0f, 0.0f)))
    {
        TryLaunchPlaytest();
    }

    // Endを処理する。
    ImGui::End();
}

// Draw preview visibility settings opened from the native Settings menu.
// Display 設定 ウィンドウを描画する。
void SceneNarakuEditor::DrawDisplaySettingsWindow()
{
    EDITOR_PROFILE_FUNCTION();
    EDITOR_PROFILE_WINDOW(u8"表示設定");
    ImGui::SetNextWindowPos(ImVec2(460.0f, 300.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360.0f, 180.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin(u8"表示設定", &m_showDisplaySettingsWindow))
    {
        ImGui::End();
        return;
    }

    // TextUnformattedを処理する。
    ImGui::TextUnformatted(u8"レイヤー透明度");
    ImGui::SliderFloat(u8"作業手前レイヤー", &m_frontLayerAlpha, 0.05f, 1.0f, "%.2f");
    ImGui::SliderFloat(u8"非作業レイヤー", &m_inactiveLayerAlpha, 0.05f, 1.0f, "%.2f");
    ImGui::Separator();
    ImGui::TextWrapped(u8"作業レイヤーは現在選択中のレイヤーです。非作業レイヤー透明度を下げると、編集対象を見分けやすくなります。");

    // Endを処理する。
    ImGui::End();
}

// Draw terrain layer settings and terrain edit controls.
// レイヤー ウィンドウを描画する。
void SceneNarakuEditor::DrawLayerWindow()
{
    EDITOR_PROFILE_FUNCTION();
    EDITOR_PROFILE_WINDOW(u8"レイヤー");
    ImGui::SetNextWindowPos(ImVec2(20.0f, 452.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(420.0f, 520.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin(u8"レイヤー", &m_showLayerWindow))
    {
        ImGui::End();
        return;
    }

    // 条件 (ImGui::Button(u8"レイヤー追加", ImVec2(110.0f, 0.0f))) を確認する。
    if (ImGui::Button(u8"レイヤー追加", ImVec2(110.0f, 0.0f)))
    {
        PushUndoSnapshot();
        m_mapData.terrainLayers.push_back(CreateNewLayer());
        m_selectedLayer = ToInt(m_mapData.terrainLayers.size()) - 1;
        m_selectedVertex = { m_selectedLayer, 0, 0 };
        m_selectedCell = { m_selectedLayer, 0, 0 };
        AppendOperationLog(u8"レイヤーを追加しました。");
        FocusSelection();
    }

    // Same 線を処理する。
    ImGui::SameLine();

    if (ImGui::Button(u8"選択レイヤー削除", ImVec2(150.0f, 0.0f)) && m_mapData.terrainLayers.size() > 1)
    {
        PushUndoSnapshot();
        // removeLayerId は remove レイヤー IDを保持し、処理結果として呼び出し元へ返す。
        const int removeLayerId = m_mapData.terrainLayers[m_selectedLayer].id;
        m_mapData.ropes.erase(
            std::remove_if(
                m_mapData.ropes.begin(),
                m_mapData.ropes.end(),
                [removeLayerId](const NarakuMap::RopePoint& rope)
                {
                    return rope.topLayerId == removeLayerId || rope.bottomLayerId == removeLayerId;
                }),
            m_mapData.ropes.end());

        // eraseを処理する。
        m_mapData.miningPoints.erase(
            std::remove_if(
                m_mapData.miningPoints.begin(),
                m_mapData.miningPoints.end(),
                [removeLayerId](const NarakuMap::MiningPoint& point)
                {
                    return point.layerId == removeLayerId;
                }),
            m_mapData.miningPoints.end());

        // 条件 (m_mapData.playerStartPoint.layerId == removeLayerId) を確認する。
        if (m_mapData.playerStartPoint.layerId == removeLayerId)
        {
            m_mapData.playerStartPoint.layerId = m_mapData.terrainLayers.front().id;
            m_mapData.playerStartPoint.xz = { 0.0f, 0.0f };
        }

        if (m_mapData.returnPoint.layerId == removeLayerId)
        {
            m_mapData.returnPoint.layerId = m_mapData.terrainLayers.front().id;
            m_mapData.returnPoint.xz = { 0.0f, 0.0f };
        }

        // eraseを処理する。
        m_mapData.terrainLayers.erase(m_mapData.terrainLayers.begin() + m_selectedLayer);
        EnsureSelectionValid();
        AppendOperationLog(u8"選択レイヤーを削除しました。");
        FocusSelection();
    }

    // Separatorを処理する。
    ImGui::Separator();

    // iがToInt(m_mapData.terrainLayers.size())未満の範囲を順に処理する。各回で snprintfを処理する。選択済み レイヤーを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int i = 0; i < ToInt(m_mapData.terrainLayers.size()); ++i)
    {
        const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[i];
        // label は labelを保持し、条件を満たすか判定するために使う。
        char label[160] = {};
        std::snprintf(
            label,
            sizeof(label),
            u8"Layer %d (depth %.2f)%s%s",
            layer.id,
            layer.layerDepth,
            layer.visible ? "" : " [Hidden]",
            layer.locked ? " [Locked]" : "");
        if (ImGui::Selectable(label, m_selectedLayer == i))
        {
            m_selectedLayer = i;
            m_selectedVertex.layerIndex = i;
            m_selectedCell.layerIndex = i;
            FocusSelection();
        }
    }

    // 条件 (m_selectedLayer < 0 || m_selectedLayer >= ToInt(m_mapData.terrainLayers.size())) を確認する。
    if (m_selectedLayer < 0 || m_selectedLayer >= ToInt(m_mapData.terrainLayers.size()))
    {
        ImGui::End();
        return;
    }

    // Separatorを処理する。
    ImGui::Separator();
    NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedLayer];
    NarakuMap::EnsureLayerHeights(layer);
    NarakuMap::EnsureLayerVertexEnabled(layer);
    NarakuMap::EnsureLayerCellAttributes(layer);

    // 地形 対象 値を用意する。
    // terrainTargetValue は 地形 対象 値を保持し、RadioButton に渡すときに使う。
    int terrainTargetValue = static_cast<int>(m_terrainEditTarget);
    ImGui::TextUnformatted(u8"地形編集対象");
    ImGui::RadioButton(u8"頂点", &terrainTargetValue, static_cast<int>(TerrainEditTarget::Vertex));
    ImGui::SameLine();
    ImGui::RadioButton(u8"面", &terrainTargetValue, static_cast<int>(TerrainEditTarget::Face));
    m_terrainEditTarget = static_cast<TerrainEditTarget>(terrainTargetValue);
    ImGui::Separator();

    // 可視を用意する。
    // visible は 表示のフラグ。条件分岐の切り替えに使う。
    bool visible = layer.visible;

    if (ImGui::Checkbox(u8"表示", &visible))
    {
        PushUndoSnapshot();
        layer.visible = visible;
    }

    ImGui::SameLine();
    // locked は lockedのフラグ。条件分岐の切り替えに使う。
    bool locked = layer.locked;

    if (ImGui::Checkbox(u8"編集ロック", &locked))
    {
        PushUndoSnapshot();
        layer.locked = locked;
    }

    // Disabledを開始する。
    ImGui::BeginDisabled(layer.locked);

    // レイヤー IDを用意する。
    // layerId は レイヤー IDを保持し、処理結果として呼び出し元へ返す。
    int layerId = layer.id;

    if (ImGui::InputInt(u8"ID", &layerId))
    {
        PushUndoSnapshot();
        layer.id = layerId;
    }

    // 中心を用意する。
    // center は 中心を保持し、条件を満たすか判定するために使う。
    NarakuMap::Vec2 center = layer.center;

    if (ImGui::InputFloat2(u8"中心XZ", &center.x, "%.2f"))
    {
        PushUndoSnapshot();
        layer.center = center;
    }

    // レイヤー 深度を用意する。
    // layerDepth は レイヤー 深度を保持し、条件を満たすか判定するために使う。
    float layerDepth = layer.layerDepth;

    if (ImGui::InputFloat(u8"層深度", &layerDepth, 0.1f, 1.0f, "%.2f"))
    {
        PushUndoSnapshot();
        layer.layerDepth = layerDepth;
    }

    // grid 幅を用意する。
    // gridWidth は grid 幅を保持し、条件を満たすか判定するために使う。
    int gridWidth = layer.gridWidth;

    if (ImGui::InputInt(u8"Grid Width", &gridWidth))
    {
        PushUndoSnapshot();
        layer.gridWidth = std::max(gridWidth, 2);
        NarakuMap::EnsureLayerHeights(layer);
        NarakuMap::EnsureLayerVertexEnabled(layer);
        NarakuMap::EnsureLayerCellAttributes(layer);
    }

    // grid 高さを用意する。
    // gridHeight は grid 高さを保持し、条件を満たすか判定するために使う。
    int gridHeight = layer.gridHeight;

    if (ImGui::InputInt(u8"Grid Height", &gridHeight))
    {
        PushUndoSnapshot();
        layer.gridHeight = std::max(gridHeight, 2);
        NarakuMap::EnsureLayerHeights(layer);
        NarakuMap::EnsureLayerVertexEnabled(layer);
        NarakuMap::EnsureLayerCellAttributes(layer);
    }

    // セル サイズを用意する。
    // cellSize は セル サイズを保持し、条件を満たすか判定するために使う。
    float cellSize = layer.cellSize;

    if (ImGui::InputFloat(u8"Cell Size", &cellSize, 0.1f, 1.0f, "%.2f"))
    {
        PushUndoSnapshot();
        layer.cellSize = std::max(cellSize, 0.25f);
    }

    // layer.gridWidthを更新する。
    layer.gridWidth = std::max(layer.gridWidth, 2);
    layer.gridHeight = std::max(layer.gridHeight, 2);
    layer.cellSize = std::max(layer.cellSize, 0.25f);
    NarakuMap::EnsureLayerHeights(layer);
    NarakuMap::EnsureLayerVertexEnabled(layer);
    NarakuMap::EnsureLayerCellAttributes(layer);

    // テクスチャ IDを用意する。
    // textureId は ClampValue から取得した テクスチャ ID。後続処理を続けられるか判定するために使う。
    int textureId = ClampValue(layer.groundTextureId, 0, 3);

    if (ImGui::BeginCombo(u8"地面テクスチャ", GetGroundTextureLabel(textureId)))
    {
        // iが4未満の範囲を順に処理する。各回で Undo_Snapshotを積む。テクスチャ IDを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int i = 0; i < 4; ++i)
        {
            // selected は 選択のフラグ。条件分岐の切り替えに使う。
            const bool selected = (textureId == i);

            if (ImGui::Selectable(GetGroundTextureLabel(i), selected))
            {
                PushUndoSnapshot();
                textureId = i;
                layer.groundTextureId = textureId;
                NarakuMap::EnsureLayerCellGroundTextures(layer);
                std::fill(layer.cellGroundTextureIds.begin(), layer.cellGroundTextureIds.end(), textureId);
            }

            if (selected)
            {
                ImGui::SetItemDefaultFocus();
            }
        }

        ImGui::EndCombo();
    }

    layer.groundTextureId = textureId;

    // Separatorを処理する。
    ImGui::Separator();

    if (m_terrainEditTarget == TerrainEditTarget::Vertex)
    {
        ImGui::Text(u8"選択頂点: (%d, %d)", m_selectedVertex.gridX, m_selectedVertex.gridZ);
        // vertexHeight は GetVertexHeight から取得した 頂点 高さ。後続処理を続けられるか判定するために使う。
        float vertexHeight = NarakuMap::GetVertexHeight(layer, m_selectedVertex.gridX, m_selectedVertex.gridZ);

        if (ImGui::InputFloat(u8"頂点高さY", &vertexHeight, 0.05f, 0.25f, "%.2f"))
        {
            PushUndoSnapshot();
            NarakuMap::SetVertexHeight(layer, m_selectedVertex.gridX, m_selectedVertex.gridZ, vertexHeight);
        }

        // Textを処理する。
        ImGui::Text(u8"複数選択頂点数: %d", m_multiSelectedVertices.empty() ? 1 : ToInt(m_multiSelectedVertices.size()));

        if (ImGui::Button(u8"頂点を0に戻す", ImVec2(110.0f, 0.0f)))
        {
            PushUndoSnapshot();

            if (m_multiSelectedVertices.empty())
            {
                NarakuMap::SetVertexHeight(layer, m_selectedVertex.gridX, m_selectedVertex.gridZ, 0.0f);
            }
            else
            {
                // multi 選択済み 頂点一覧の要素数分を順に処理する。各回で 頂点 高さを設定する。
                for (const VertexSelection& selection : m_multiSelectedVertices)
                {
                    if (selection.layerIndex >= 0 && selection.layerIndex < ToInt(m_mapData.terrainLayers.size()))
                    {
                        NarakuMap::TerrainLayer& targetLayer = m_mapData.terrainLayers[selection.layerIndex];
                        NarakuMap::SetVertexHeight(targetLayer, selection.gridX, selection.gridZ, 0.0f);
                    }
                }
            }
        }

        ImGui::SameLine();

        if (ImGui::Button(u8"選択頂点を+0.25m", ImVec2(140.0f, 0.0f)))
        {
            PushUndoSnapshot();
            ApplyHeightDeltaToSelectedVertices(0.25f);
        }

        ImGui::SameLine();

        if (ImGui::Button(u8"選択頂点を-0.25m", ImVec2(140.0f, 0.0f)))
        {
            PushUndoSnapshot();
            ApplyHeightDeltaToSelectedVertices(-0.25f);
        }

        if (ImGui::Button(u8"選択頂点削除", ImVec2(140.0f, 0.0f)))
        {
            PushUndoSnapshot();

            if (!DeleteSelectedTerrainVertices() && !m_undoStack.empty())
            {
                m_undoStack.pop_back();
            }
        }

        ImGui::SameLine();

        if (ImGui::Button(u8"無効頂点を復活", ImVec2(140.0f, 0.0f)))
        {
            PushUndoSnapshot();

            if (!RestoreSelectedTerrainGeometry() && !m_undoStack.empty())
            {
                m_undoStack.pop_back();
            }
        }
    }
    else
    {
        // cellX は セル X座標を保持し、GetSelectedCellCoords に渡すときに使う。
        int cellX = 0;
        // cellZ は セル Z座標を保持し、GetSelectedCellCoords に渡すときに使う。
        int cellZ = 0;
        GetSelectedCellCoords(layer, cellX, cellZ);
        ImGui::Text(u8"選択セル: (%d, %d)", cellX, cellZ);
        ImGui::Text(u8"複数選択セル数: %d", m_multiSelectedCells.empty() ? 1 : ToInt(m_multiSelectedCells.size()));

        // セル Average 高さを用意する。
        // cellAverageHeight は GetSelectedCellAverageHeight から取得した セル Average 高さ。後続処理を続けられるか判定するために使う。
        float cellAverageHeight = GetSelectedCellAverageHeight(layer);

        if (ImGui::InputFloat(u8"面平均高さY", &cellAverageHeight, 0.05f, 0.25f, "%.2f"))
        {
            PushUndoSnapshot();
            // currentAverageHeight は GetSelectedCellAverageHeight から取得した 現在 Average 高さ。ApplyHeightDeltaToCell に渡すときに使う。
            const float currentAverageHeight = GetSelectedCellAverageHeight(layer);
            ApplyHeightDeltaToCell(layer, cellX, cellZ, cellAverageHeight - currentAverageHeight);
        }

        // 条件 (ImGui::Button(u8"面を+0.25m", ImVec2(110.0f, 0.0f))) を確認する。
        if (ImGui::Button(u8"面を+0.25m", ImVec2(110.0f, 0.0f)))
        {
            PushUndoSnapshot();
            ApplyHeightDeltaToSelectedCells(0.25f);
        }

        ImGui::SameLine();

        if (ImGui::Button(u8"面を-0.25m", ImVec2(110.0f, 0.0f)))
        {
            PushUndoSnapshot();
            ApplyHeightDeltaToSelectedCells(-0.25f);
        }

        ImGui::SameLine();

        if (ImGui::Button(u8"選択面削除", ImVec2(110.0f, 0.0f)))
        {
            PushUndoSnapshot();

            if (!DeleteSelectedTerrainCells() && !m_undoStack.empty())
            {
                m_undoStack.pop_back();
            }
        }

        if (ImGui::Button(u8"選択面を復活", ImVec2(110.0f, 0.0f)))
        {
            PushUndoSnapshot();

            if (!RestoreSelectedTerrainGeometry() && !m_undoStack.empty())
            {
                m_undoStack.pop_back();
            }
        }

        // Separatorを処理する。
        ImGui::Separator();
        // cellFlags は GetCellAttributeFlags から取得した セル フラグ。後続の計算や参照に使う。
        std::uint32_t cellFlags = NarakuMap::GetCellAttributeFlags(layer, cellX, cellZ);
        // blocked は blockedのフラグ。条件分岐の切り替えに使う。
        bool blocked = (cellFlags & NarakuMap::CellAttributeBlocked) != 0u;
        // cliffEdge は cliffEdgeのフラグ。条件分岐の切り替えに使う。
        bool cliffEdge = (cellFlags & NarakuMap::CellAttributeCliffEdge) != 0u;
        // dropAllowed は dropAllowedのフラグ。条件分岐の切り替えに使う。
        bool dropAllowed = (cellFlags & NarakuMap::CellAttributeDropAllowed) != 0u;
        // ropeAnchor は ロープ Anchorのフラグ。条件分岐の切り替えに使う。
        bool ropeAnchor = (cellFlags & NarakuMap::CellAttributeRopeAnchor) != 0u;
        // hazard は hazardのフラグ。条件分岐の切り替えに使う。
        bool hazard = (cellFlags & NarakuMap::CellAttributeHazard) != 0u;
        // removed は removedのフラグ。条件分岐の切り替えに使う。
        const bool removed = (cellFlags & NarakuMap::CellAttributeRemoved) != 0u;

        // TextUnformattedを処理する。
        ImGui::TextUnformatted(u8"セル属性");

        if (removed)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.25f, 1.0f), u8"このセルは削除済みです");
        }

        // cellFlagsChanged は セル フラグ Changedのフラグ。条件分岐の切り替えに使う。
        bool cellFlagsChanged = false;
        cellFlagsChanged |= ImGui::Checkbox(u8"歩行不可", &blocked);
        ImGui::SameLine();
        cellFlagsChanged |= ImGui::Checkbox(u8"崖境界", &cliffEdge);
        cellFlagsChanged |= ImGui::Checkbox(u8"落下可", &dropAllowed);
        ImGui::SameLine();
        cellFlagsChanged |= ImGui::Checkbox(u8"ロープ接続候補", &ropeAnchor);
        cellFlagsChanged |= ImGui::Checkbox(u8"危険地形", &hazard);

        // new フラグを用意する。
        // newFlags は new フラグを保持し、SetCellAttributeFlags に渡すときに使う。
        std::uint32_t newFlags = NarakuMap::CellAttributeNone;

        if (blocked) newFlags |= NarakuMap::CellAttributeBlocked;
        if (cliffEdge) newFlags |= NarakuMap::CellAttributeCliffEdge;
        if (dropAllowed) newFlags |= NarakuMap::CellAttributeDropAllowed;
        if (ropeAnchor) newFlags |= NarakuMap::CellAttributeRopeAnchor;
        if (hazard) newFlags |= NarakuMap::CellAttributeHazard;
        if (removed) newFlags |= NarakuMap::CellAttributeRemoved;
        if (cellFlagsChanged)
        {
            PushUndoSnapshot();
        }

        if (m_multiSelectedCells.empty())
        {
            NarakuMap::SetCellAttributeFlags(layer, cellX, cellZ, newFlags);
        }
        else
        {
            // multi 選択済み Cellsの要素数分を順に処理する。各回で セル Attribute フラグを設定する。
            for (const CellSelection& selection : m_multiSelectedCells)
            {
                if (selection.layerIndex >= 0 && selection.layerIndex < ToInt(m_mapData.terrainLayers.size()))
                {
                    NarakuMap::TerrainLayer& targetLayer = m_mapData.terrainLayers[selection.layerIndex];
                    NarakuMap::SetCellAttributeFlags(targetLayer, selection.cellX, selection.cellZ, newFlags);
                }
            }
        }
    }

    // Same 線を処理する。
    ImGui::SameLine();

    if (ImGui::Button(u8"全頂点を0に戻す", ImVec2(130.0f, 0.0f)))
    {
        PushUndoSnapshot();
        std::fill(layer.heights.begin(), layer.heights.end(), 0.0f);
    }

    ImGui::EndDisabled();

    // Endを処理する。
    ImGui::End();
}

// Draw the rope list and rope property controls.
// ロープ ウィンドウを描画する。
void SceneNarakuEditor::DrawRopeWindow()
{
    EDITOR_PROFILE_FUNCTION();
    EDITOR_PROFILE_WINDOW(u8"ロープ");
    ImGui::SetNextWindowPos(ImVec2(900.0f, 20.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360.0f, 320.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin(u8"ロープ", &m_showRopeWindow))
    {
        ImGui::End();
        return;
    }

    // 条件 (ImGui::Button(u8"ロープ追加", ImVec2(100.0f, 0.0f))) を確認する。
    if (ImGui::Button(u8"ロープ追加", ImVec2(100.0f, 0.0f)))
    {
        PushUndoSnapshot();
        m_mapData.ropes.push_back(CreateNewRope());
        m_selectedRope = ToInt(m_mapData.ropes.size()) - 1;
        m_editMode = EditMode::Rope;
        ClearMultiSelection();
        AddSelectedRope(m_selectedRope);
        AppendOperationLog(u8"ロープを追加しました。");
        FocusSelection();
    }

    ImGui::SameLine();

    if (ImGui::Button(u8"選択ロープ削除", ImVec2(130.0f, 0.0f)))
    {
        PushUndoSnapshot();
        DeleteCurrentSelection();
    }

    // Separatorを処理する。
    ImGui::Separator();

    // iがToInt(m_mapData.ropes.size())未満の範囲を順に処理する。各回で snprintfを処理する。edit モードを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int i = 0; i < ToInt(m_mapData.ropes.size()); ++i)
    {
        const NarakuMap::RopePoint& rope = m_mapData.ropes[i];
        // label は labelを保持し、条件を満たすか判定するために使う。
        char label[128] = {};
        std::snprintf(label, sizeof(label), u8"Rope %d (Top %d / Bottom %d)", i, rope.topLayerId, rope.bottomLayerId);
        // selected は 選択のフラグ。条件分岐の切り替えに使う。
        const bool selected = IsRopeMultiSelected(i) || m_selectedRope == i;

        if (ImGui::Selectable(label, selected))
        {
            m_editMode = EditMode::Rope;

            if (ImGui::GetIO().KeyShift)
            {
                AddSelectedRope(i);
            }
            else
            {
                ClearMultiSelection();
                AddSelectedRope(i);
            }

            m_selectedRope = i;
            FocusSelection();
        }
    }

    // 選択済み ロープ 件数を用意する。
    // selectedRopeCount は 選択 ロープ 件数を保持し、条件を満たすか判定するために使う。
    const int selectedRopeCount = m_multiSelectedRopes.empty()
        ? ((m_selectedRope >= 0 && m_selectedRope < ToInt(m_mapData.ropes.size())) ? 1 : 0)
        : ToInt(m_multiSelectedRopes.size());
    ImGui::Text(u8"複数選択ロープ数: %d", selectedRopeCount);

    // 条件 (m_selectedRope < 0 || m_selectedRope >= ToInt(m_mapData.ropes.size())) を確認する。
    if (m_selectedRope < 0 || m_selectedRope >= ToInt(m_mapData.ropes.size()))
    {
        ImGui::End();
        return;
    }

    // Separatorを処理する。
    ImGui::Separator();
    NarakuMap::RopePoint& rope = m_mapData.ropes[m_selectedRope];
    // topXZ は topXZを保持し、条件を満たすか判定するために使う。
    NarakuMap::Vec2 topXZ = rope.topXZ;

    if (ImGui::InputFloat2(u8"上端位置XZ", &topXZ.x, "%.2f"))
    {
        PushUndoSnapshot();
        rope.topXZ = topXZ;

        if (m_enablePositionSnap)
        {
            ApplySnapToPoint(rope.topXZ, rope.topLayerId, m_snapToCellCenter);
        }
    }

    // bottomXZを用意する。
    // bottomXZ は bottomXZを保持し、条件を満たすか判定するために使う。
    NarakuMap::Vec2 bottomXZ = rope.bottomXZ;

    if (ImGui::InputFloat2(u8"下端位置XZ", &bottomXZ.x, "%.2f"))
    {
        PushUndoSnapshot();
        rope.bottomXZ = bottomXZ;

        if (m_enablePositionSnap)
        {
            ApplySnapToPoint(rope.bottomXZ, rope.bottomLayerId, m_snapToCellCenter);
        }
    }

    // 条件 (ImGui::BeginCombo(u8"上層レイヤー", std::to_string(rope.topLayerId).c_str())) を確認する。
    if (ImGui::BeginCombo(u8"上層レイヤー", std::to_string(rope.topLayerId).c_str()))
    {
        // m_mapData.terrainLayersの要素数分を順に処理する。各回で Undo_Snapshotを積む。rope.topLayerIdを更新する。
        for (const NarakuMap::TerrainLayer& layer : m_mapData.terrainLayers)
        {
            // selected は 選択のフラグ。条件分岐の切り替えに使う。
            const bool selected = (rope.topLayerId == layer.id);
            // label は labelを保持し、条件を満たすか判定するために使う。
            const std::string label = "Layer " + std::to_string(layer.id);

            if (ImGui::Selectable(label.c_str(), selected))
            {
                PushUndoSnapshot();
                rope.topLayerId = layer.id;

                if (m_enablePositionSnap)
                {
                    ApplySnapToPoint(rope.topXZ, rope.topLayerId, m_snapToCellCenter);
                }
            }

            if (selected)
            {
                ImGui::SetItemDefaultFocus();
            }
        }

        ImGui::EndCombo();
    }

    // 条件 (ImGui::BeginCombo(u8"下層レイヤー", std::to_string(rope.bottomLayerId).c_str())) を確認する。
    if (ImGui::BeginCombo(u8"下層レイヤー", std::to_string(rope.bottomLayerId).c_str()))
    {
        // m_mapData.terrainLayersの要素数分を順に処理する。各回で Undo_Snapshotを積む。rope.bottomLayerIdを更新する。
        for (const NarakuMap::TerrainLayer& layer : m_mapData.terrainLayers)
        {
            // selected は 選択のフラグ。条件分岐の切り替えに使う。
            const bool selected = (rope.bottomLayerId == layer.id);
            // label は labelを保持し、条件を満たすか判定するために使う。
            const std::string label = "Layer " + std::to_string(layer.id);

            if (ImGui::Selectable(label.c_str(), selected))
            {
                PushUndoSnapshot();
                rope.bottomLayerId = layer.id;

                if (m_enablePositionSnap)
                {
                    ApplySnapToPoint(rope.bottomXZ, rope.bottomLayerId, m_snapToCellCenter);
                }
            }

            if (selected)
            {
                ImGui::SetItemDefaultFocus();
            }
        }

        ImGui::EndCombo();
    }

    // 条件 (selectedRopeCount > 1) を確認する。
    if (selectedRopeCount > 1)
    {
        ImGui::Separator();
        ImGui::TextUnformatted(u8"複数選択一括反映");

        if (ImGui::Button(u8"主選択の上下端位置を一括反映", ImVec2(-1.0f, 0.0f)))
        {
            PushUndoSnapshot();

            // multi 選択済み Ropesの要素数分を順に処理する。各回で m_mapData.ropes[ropeIndex].topXZを更新する。m_mapData.ropes[ropeIndex].bottomXZを更新する。
            for (const int ropeIndex : m_multiSelectedRopes)
            {
                if (ropeIndex == m_selectedRope || ropeIndex < 0 || ropeIndex >= ToInt(m_mapData.ropes.size()))
                {
                    continue;
                }

                m_mapData.ropes[ropeIndex].topXZ = rope.topXZ;
                m_mapData.ropes[ropeIndex].bottomXZ = rope.bottomXZ;

                if (m_enablePositionSnap)
                {
                    ApplySnapToPoint(m_mapData.ropes[ropeIndex].topXZ, m_mapData.ropes[ropeIndex].topLayerId, m_snapToCellCenter);
                    ApplySnapToPoint(m_mapData.ropes[ropeIndex].bottomXZ, m_mapData.ropes[ropeIndex].bottomLayerId, m_snapToCellCenter);
                }
            }
        }

        if (ImGui::Button(u8"主選択の上層レイヤーを一括反映", ImVec2(-1.0f, 0.0f)))
        {
            PushUndoSnapshot();

            // multi 選択済み Ropesの要素数分を順に処理する。各回で m_mapData.ropes[ropeIndex].topLayerIdを更新する。Snap To 地点を反映する。
            for (const int ropeIndex : m_multiSelectedRopes)
            {
                if (ropeIndex < 0 || ropeIndex >= ToInt(m_mapData.ropes.size()))
                {
                    continue;
                }

                m_mapData.ropes[ropeIndex].topLayerId = rope.topLayerId;

                if (m_enablePositionSnap)
                {
                    ApplySnapToPoint(m_mapData.ropes[ropeIndex].topXZ, m_mapData.ropes[ropeIndex].topLayerId, m_snapToCellCenter);
                }
            }
        }

        if (ImGui::Button(u8"主選択の下層レイヤーを一括反映", ImVec2(-1.0f, 0.0f)))
        {
            PushUndoSnapshot();

            // multi 選択済み Ropesの要素数分を順に処理する。各回で m_mapData.ropes[ropeIndex].bottomLayerIdを更新する。Snap To 地点を反映する。
            for (const int ropeIndex : m_multiSelectedRopes)
            {
                if (ropeIndex < 0 || ropeIndex >= ToInt(m_mapData.ropes.size()))
                {
                    continue;
                }

                m_mapData.ropes[ropeIndex].bottomLayerId = rope.bottomLayerId;

                if (m_enablePositionSnap)
                {
                    ApplySnapToPoint(m_mapData.ropes[ropeIndex].bottomXZ, m_mapData.ropes[ropeIndex].bottomLayerId, m_snapToCellCenter);
                }
            }
        }
    }

    // Endを処理する。
    ImGui::End();
}

// Draw the mining point list and mining point property controls.
// 採掘 ウィンドウを描画する。
void SceneNarakuEditor::DrawMiningWindow()
{
    EDITOR_PROFILE_FUNCTION();
    EDITOR_PROFILE_WINDOW(u8"採掘ポイント");
    ImGui::SetNextWindowPos(ImVec2(900.0f, 352.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(380.0f, 380.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin(u8"採掘ポイント", &m_showMiningWindow))
    {
        ImGui::End();
        return;
    }

    // 条件 (ImGui::Button(u8"採掘ポイント追加", ImVec2(130.0f, 0.0f))) を確認する。
    if (ImGui::Button(u8"採掘ポイント追加", ImVec2(130.0f, 0.0f)))
    {
        PushUndoSnapshot();
        m_mapData.miningPoints.push_back(CreateNewMiningPoint());
        m_selectedMiningPoint = ToInt(m_mapData.miningPoints.size()) - 1;
        m_editMode = EditMode::MiningPoint;
        ClearMultiSelection();
        AddSelectedMiningPoint(m_selectedMiningPoint);
        AppendOperationLog(u8"採掘ポイントを追加しました。");
        FocusSelection();
    }

    ImGui::SameLine();

    if (ImGui::Button(u8"選択ポイント削除", ImVec2(130.0f, 0.0f)))
    {
        PushUndoSnapshot();
        DeleteCurrentSelection();
    }

    // Separatorを処理する。
    ImGui::Separator();

    // iがToInt(m_mapData.miningPoints.size())未満の範囲を順に処理する。各回で snprintfを処理する。edit モードを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int i = 0; i < ToInt(m_mapData.miningPoints.size()); ++i)
    {
        const NarakuMap::MiningPoint& point = m_mapData.miningPoints[i];
        // label は labelを保持し、条件を満たすか判定するために使う。
        char label[160] = {};
        std::snprintf(label, sizeof(label), u8"Point %d (Layer %d / Type %d)%s", i, point.layerId, point.visualType, point.enabled ? "" : " [Disabled]");
        // selected は 選択のフラグ。条件分岐の切り替えに使う。
        const bool selected = IsMiningPointMultiSelected(i) || m_selectedMiningPoint == i;

        if (ImGui::Selectable(label, selected))
        {
            m_editMode = EditMode::MiningPoint;

            if (ImGui::GetIO().KeyShift)
            {
                AddSelectedMiningPoint(i);
            }
            else
            {
                ClearMultiSelection();
                AddSelectedMiningPoint(i);
            }

            m_selectedMiningPoint = i;
            FocusSelection();
        }
    }

    // 選択済み 地点 件数を用意する。
    // selectedPointCount は 選択 地点 件数を保持し、条件を満たすか判定するために使う。
    const int selectedPointCount = m_multiSelectedMiningPoints.empty()
        ? ((m_selectedMiningPoint >= 0 && m_selectedMiningPoint < ToInt(m_mapData.miningPoints.size())) ? 1 : 0)
        : ToInt(m_multiSelectedMiningPoints.size());
    ImGui::Text(u8"複数選択採掘ポイント数: %d", selectedPointCount);

    // 条件 (m_selectedMiningPoint < 0 || m_selectedMiningPoint >= ToInt(m_mapData.miningPoint など を確認する。
    if (m_selectedMiningPoint < 0 || m_selectedMiningPoint >= ToInt(m_mapData.miningPoints.size()))
    {
        ImGui::End();
        return;
    }

    // Separatorを処理する。
    ImGui::Separator();
    NarakuMap::MiningPoint& point = m_mapData.miningPoints[m_selectedMiningPoint];
    // pointXZ は 地点 XZを保持し、条件を満たすか判定するために使う。
    NarakuMap::Vec2 pointXZ = point.xz;

    if (ImGui::InputFloat2(u8"位置XZ", &pointXZ.x, "%.2f"))
    {
        PushUndoSnapshot();
        point.xz = pointXZ;

        if (m_enablePositionSnap)
        {
            ApplySnapToPoint(point.xz, point.layerId, m_snapToCellCenter);
        }
    }

    // visualTypeを用意する。
    // visualType は visualTypeを保持し、条件を満たすか判定するために使う。
    int visualType = point.visualType;

    if (ImGui::InputInt(u8"見た目種別", &visualType))
    {
        PushUndoSnapshot();
        point.visualType = ClampValue(visualType, 0, 3);
    }

    point.visualType = ClampValue(point.visualType, 0, 3);

    // discoveredを用意する。
    // discovered は discoveredのフラグ。条件分岐の切り替えに使う。
    bool discovered = point.discovered;

    if (ImGui::Checkbox(u8"初期発見済み", &discovered))
    {
        PushUndoSnapshot();
        point.discovered = discovered;
    }

    // enabledを用意する。
    // enabled は 有効のフラグ。条件分岐の切り替えに使う。
    bool enabled = point.enabled;

    if (ImGui::Checkbox(u8"有効", &enabled))
    {
        PushUndoSnapshot();
        point.enabled = enabled;
    }

    ImGui::SameLine();
    // respawnCandidate は respawnCandidateのフラグ。条件分岐の切り替えに使う。
    bool respawnCandidate = point.respawnCandidate;

    if (ImGui::Checkbox(u8"再出現候補", &respawnCandidate))
    {
        PushUndoSnapshot();
        point.respawnCandidate = respawnCandidate;
    }

    // relicNameBuffer[128]を用意する。
    // relicNameBuffer は relic 名前 バッファを保持し、条件を満たすか判定するために使う。
    char relicNameBuffer[128] = {};
    std::snprintf(relicNameBuffer, sizeof(relicNameBuffer), "%s", point.relicName.c_str());

    if (ImGui::InputText(u8"旧器名", relicNameBuffer, sizeof(relicNameBuffer)))
    {
        PushUndoSnapshot();
        point.relicName = relicNameBuffer;
    }

    // 条件 (ImGui::BeginCombo(u8"所属レイヤー", std::to_string(point.layerId).c_str())) を確認する。
    if (ImGui::BeginCombo(u8"所属レイヤー", std::to_string(point.layerId).c_str()))
    {
        // m_mapData.terrainLayersの要素数分を順に処理する。各回で Undo_Snapshotを積む。point.layerIdを更新する。
        for (const NarakuMap::TerrainLayer& layer : m_mapData.terrainLayers)
        {
            // selected は 選択のフラグ。条件分岐の切り替えに使う。
            const bool selected = (point.layerId == layer.id);
            // label は labelを保持し、条件を満たすか判定するために使う。
            const std::string label = "Layer " + std::to_string(layer.id);

            if (ImGui::Selectable(label.c_str(), selected))
            {
                PushUndoSnapshot();
                point.layerId = layer.id;

                if (m_enablePositionSnap)
                {
                    ApplySnapToPoint(point.xz, point.layerId, m_snapToCellCenter);
                }
            }

            if (selected)
            {
                ImGui::SetItemDefaultFocus();
            }
        }

        ImGui::EndCombo();
    }

    // 条件 (selectedPointCount > 1) を確認する。
    if (selectedPointCount > 1)
    {
        ImGui::Separator();
        ImGui::TextUnformatted(u8"複数選択一括反映");

        if (ImGui::Button(u8"位置XZを一括反映", ImVec2(-1.0f, 0.0f)))
        {
            PushUndoSnapshot();

            // multi 選択済み 採掘 Pointsの要素数分を順に処理する。各回で m_mapData.miningPoints[pointIndex].xzを更新する。Snap To 地点を反映する。
            for (const int pointIndex : m_multiSelectedMiningPoints)
            {
                if (pointIndex == m_selectedMiningPoint || pointIndex < 0 || pointIndex >= ToInt(m_mapData.miningPoints.size()))
                {
                    continue;
                }

                m_mapData.miningPoints[pointIndex].xz = point.xz;

                if (m_enablePositionSnap)
                {
                    ApplySnapToPoint(m_mapData.miningPoints[pointIndex].xz, m_mapData.miningPoints[pointIndex].layerId, m_snapToCellCenter);
                }
            }
        }

        if (ImGui::Button(u8"見た目種別を一括反映", ImVec2(-1.0f, 0.0f)))
        {
            PushUndoSnapshot();

            // multi 選択済み 採掘 Pointsの要素数分を順に処理する。各回で m_mapData.miningPoints[pointIndex].visualTypeを更新する。
            for (const int pointIndex : m_multiSelectedMiningPoints)
            {
                if (pointIndex < 0 || pointIndex >= ToInt(m_mapData.miningPoints.size()))
                {
                    continue;
                }

                m_mapData.miningPoints[pointIndex].visualType = point.visualType;
            }
        }

        if (ImGui::Button(u8"初期発見済みを一括反映", ImVec2(-1.0f, 0.0f)))
        {
            PushUndoSnapshot();

            // multi 選択済み 採掘 Pointsの要素数分を順に処理する。各回で m_mapData.miningPoints[pointIndex].discoveredを更新する。
            for (const int pointIndex : m_multiSelectedMiningPoints)
            {
                if (pointIndex < 0 || pointIndex >= ToInt(m_mapData.miningPoints.size()))
                {
                    continue;
                }

                m_mapData.miningPoints[pointIndex].discovered = point.discovered;
            }
        }

        if (ImGui::Button(u8"有効 / 再出現候補を一括反映", ImVec2(-1.0f, 0.0f)))
        {
            PushUndoSnapshot();

            // multi 選択済み 採掘 Pointsの要素数分を順に処理する。各回で m_mapData.miningPoints[pointIndex].enabledを更新する。m_mapData.miningPoints[pointIndex].respawnCandidateを更新する。
            for (const int pointIndex : m_multiSelectedMiningPoints)
            {
                if (pointIndex < 0 || pointIndex >= ToInt(m_mapData.miningPoints.size()))
                {
                    continue;
                }

                m_mapData.miningPoints[pointIndex].enabled = point.enabled;
                m_mapData.miningPoints[pointIndex].respawnCandidate = point.respawnCandidate;
            }
        }

        if (ImGui::Button(u8"旧器名を一括反映", ImVec2(-1.0f, 0.0f)))
        {
            PushUndoSnapshot();

            // multi 選択済み 採掘 Pointsの要素数分を順に処理する。各回で m_mapData.miningPoints[pointIndex].relicNameを更新する。
            for (const int pointIndex : m_multiSelectedMiningPoints)
            {
                if (pointIndex < 0 || pointIndex >= ToInt(m_mapData.miningPoints.size()))
                {
                    continue;
                }

                m_mapData.miningPoints[pointIndex].relicName = point.relicName;
            }
        }

        if (ImGui::Button(u8"所属レイヤーを一括反映", ImVec2(-1.0f, 0.0f)))
        {
            PushUndoSnapshot();

            // multi 選択済み 採掘 Pointsの要素数分を順に処理する。各回で m_mapData.miningPoints[pointIndex].layerIdを更新する。Snap To 地点を反映する。
            for (const int pointIndex : m_multiSelectedMiningPoints)
            {
                if (pointIndex < 0 || pointIndex >= ToInt(m_mapData.miningPoints.size()))
                {
                    continue;
                }

                m_mapData.miningPoints[pointIndex].layerId = point.layerId;

                if (m_enablePositionSnap)
                {
                    ApplySnapToPoint(m_mapData.miningPoints[pointIndex].xz, m_mapData.miningPoints[pointIndex].layerId, m_snapToCellCenter);
                }
            }
        }
    }

    // Endを処理する。
    ImGui::End();
}

// Draw the editor control reference window.
// Help ウィンドウを描画する。
void SceneNarakuEditor::DrawHelpWindow()
{
    EDITOR_PROFILE_FUNCTION();
    EDITOR_PROFILE_WINDOW(u8"操作説明");
    ImGui::SetNextWindowPos(ImVec2(390.0f, 560.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(560.0f, 170.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin(u8"操作説明", &m_showHelpWindow))
    {
        ImGui::End();
        return;
    }

    ImGui::Text(u8"Alt + 左ドラッグ: Orbit");
    ImGui::Text(u8"中ドラッグ: Pan");
    ImGui::Text(u8"ホイール: Zoom");
    ImGui::Text(u8"右ドラッグ + WASD / Q / E: Fly");
    ImGui::Text(u8"左クリック: 選択 / ハンドルドラッグ");
    ImGui::Text(u8"Shift + 左ドラッグ: Terrain 矩形選択");
    ImGui::Text(u8"Delete: 選択削除   Ctrl+Z / Ctrl+Y: Undo / Redo");
    ImGui::Text(u8"T: 真上ビュー   F: 選択対象へフォーカス");
    ImGui::End();
}

// Feature ウィンドウを描画する。
void SceneNarakuEditor::DrawFeatureWindow()
{
    EDITOR_PROFILE_FUNCTION();
    EDITOR_PROFILE_WINDOW(u8"機能紹介");
    ImGui::SetNextWindowPos(ImVec2(390.0f, 20.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(280.0f, 260.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin(u8"機能紹介", &m_showFeatureWindow))
    {
        ImGui::End();
        return;
    }

    ImGui::TextUnformatted(u8"地形");
    ImGui::BulletText(u8"頂点 / 面の高さ編集");
    ImGui::BulletText(u8"面削除と面復活");
    ImGui::BulletText(u8"孤立頂点削除と無効頂点復活");
    ImGui::BulletText(u8"セル属性編集");
    ImGui::Separator();
    ImGui::TextUnformatted(u8"配置物");
    ImGui::BulletText(u8"ロープ配置と複数選択");
    ImGui::BulletText(u8"採掘ポイント配置と複数選択");
    ImGui::BulletText(u8"開始地点 / 帰還地点の3D配置");
    ImGui::Separator();
    ImGui::TextUnformatted(u8"運用");
    ImGui::BulletText(u8"保存 / 別名保存 / 読込 / 新規");
    ImGui::BulletText(u8"Undo / Redo");
    ImGui::BulletText(u8"検証結果表示");
    ImGui::BulletText(u8"プレイテスト起動");
    ImGui::Separator();
    ImGui::TextWrapped(u8"面を作る時は、削除済み面を選んで「選択面を復活」を使います。頂点は面復活で自動復活し、頂点モードでは無効頂点をまとめて復活できます。");
    ImGui::End();
}

// Draw a compact inspector window for the current primary selection.
// Inspector ウィンドウを描画する。
void SceneNarakuEditor::DrawInspectorWindow()
{
    EDITOR_PROFILE_FUNCTION();
    EDITOR_PROFILE_WINDOW(u8"インスペクタ");
    ImGui::SetNextWindowPos(ImVec2(1288.0f, 20.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(300.0f, 280.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin(u8"インスペクタ", &m_showInspectorWindow))
    {
        ImGui::End();
        return;
    }

    // 頂点 件数を用意する。
    // vertexCount は 頂点 件数を保持し、Text に渡すときに使う。
    const int vertexCount = m_multiSelectedVertices.empty() ? 1 : ToInt(m_multiSelectedVertices.size());
    // cellCount は セル 件数を保持し、Text に渡すときに使う。
    const int cellCount = m_multiSelectedCells.empty() ? 1 : ToInt(m_multiSelectedCells.size());
    // modeLabel は モード Labelを保持し、Text に渡すときに使う。
    const char* modeLabel = (m_editMode == EditMode::Terrain)
        ? ((m_terrainEditTarget == TerrainEditTarget::Vertex) ? u8"地形 / 頂点" : u8"地形 / 面")
        : ((m_editMode == EditMode::Rope) ? u8"ロープ" : u8"採掘ポイント");
    ImGui::Text(u8"現在モード: %s", modeLabel);
    ImGui::Checkbox(u8"自動フォーカス同期", &m_autoFocusSelection);
    ImGui::Text(u8"開始/帰還地点選択: %s",
        (m_selectedLayerPoint == LayerPointSelectionTarget::PlayerStart) ? u8"開始地点" :
        (m_selectedLayerPoint == LayerPointSelectionTarget::ReturnPoint) ? u8"帰還地点" : u8"なし");

    // 条件 (m_editMode == EditMode::Terrain) を確認する。
    if (m_editMode == EditMode::Terrain)
    {
        if (m_terrainEditTarget == TerrainEditTarget::Vertex)
        {
            ImGui::Text(u8"主選択頂点: L%d (%d, %d)", m_selectedVertex.layerIndex, m_selectedVertex.gridX, m_selectedVertex.gridZ);
            ImGui::Text(u8"複数選択頂点数: %d", vertexCount);
        }
        else
        {
            ImGui::Text(u8"主選択セル: L%d (%d, %d)", m_selectedCell.layerIndex, m_selectedCell.cellX, m_selectedCell.cellZ);
            ImGui::Text(u8"複数選択セル数: %d", cellCount);
        }

        if (ImGui::Button(u8"複数選択をクリア", ImVec2(150.0f, 0.0f)))
        {
            ClearMultiSelection();

            if (m_terrainEditTarget == TerrainEditTarget::Vertex)
            {
                AddSelectedVertex(m_selectedVertex.layerIndex, m_selectedVertex.gridX, m_selectedVertex.gridZ);
            }
            else
            {
                AddSelectedCell(m_selectedCell.layerIndex, m_selectedCell.cellX, m_selectedCell.cellZ);
            }
        }
    }
    else if (m_editMode == EditMode::Rope)
    {
        ImGui::Text(u8"主選択ロープ: %d", m_selectedRope);
        ImGui::Text(u8"複数選択ロープ数: %d", m_multiSelectedRopes.empty() ? ((m_selectedRope >= 0) ? 1 : 0) : ToInt(m_multiSelectedRopes.size()));

        if (ImGui::Button(u8"ロープ複数選択をクリア", ImVec2(170.0f, 0.0f)))
        {
            ClearMultiSelection();

            if (m_selectedRope >= 0)
            {
                AddSelectedRope(m_selectedRope);
            }
        }
    }
    else
    {
        ImGui::Text(u8"主選択採掘ポイント: %d", m_selectedMiningPoint);
        ImGui::Text(u8"複数選択採掘ポイント数: %d", m_multiSelectedMiningPoints.empty() ? ((m_selectedMiningPoint >= 0) ? 1 : 0) : ToInt(m_multiSelectedMiningPoints.size()));

        if (ImGui::Button(u8"採掘ポイント複数選択をクリア", ImVec2(210.0f, 0.0f)))
        {
            ClearMultiSelection();

            if (m_selectedMiningPoint >= 0)
            {
                AddSelectedMiningPoint(m_selectedMiningPoint);
            }
        }
    }

    // 条件 (ImGui::Button(u8"選択対象へフォーカス", ImVec2(160.0f, 0.0f))) を確認する。
    if (ImGui::Button(u8"選択対象へフォーカス", ImVec2(160.0f, 0.0f)))
    {
        FocusSelection();
    }

    ImGui::SameLine();

    if (ImGui::Button(u8"プレイテスト起動", ImVec2(120.0f, 0.0f)))
    {
        TryLaunchPlaytest();
    }

    // Separatorを処理する。
    ImGui::Separator();
    ImGui::TextUnformatted(u8"表示切替");
    ImGui::Checkbox(u8"床プレビュー", &m_showFloorPreview);
    ImGui::SameLine();
    ImGui::Checkbox(u8"グリッド線", &m_showGridLines);

    if (m_showGridLines)
    {
        ImGui::Checkbox(u8"全グリッド線", &m_showFullGridLines);
    }

    if (m_showFloorPreview)
    {
        ImGui::Checkbox(u8"高精細床プレビュー", &m_useDetailedFloorPreview);
        ImGui::SliderInt(u8"高精細セル上限", &m_detailedFloorPreviewCellLimit, 64, 4096);
    }

    ImGui::Checkbox(u8"ロープ", &m_showRopePreview);
    ImGui::SameLine();
    ImGui::Checkbox(u8"採掘ポイント", &m_showMiningPreview);
    ImGui::Checkbox(u8"開始/帰還地点", &m_showStartReturnPreview);
    ImGui::SameLine();
    ImGui::Checkbox(u8"境界表示", &m_showBoundaryPreview);
    ImGui::Checkbox(u8"ホバー頂点", &m_showHoveredVertexPreview);

    // Separatorを処理する。
    ImGui::Separator();
    ImGui::TextUnformatted(u8"位置スナップ");
    ImGui::Checkbox(u8"有効", &m_enablePositionSnap);
    ImGui::SameLine();
    ImGui::Checkbox(u8"セル中心へ", &m_snapToCellCenter);

    // Endを処理する。
    ImGui::End();
}

// Operation Log ウィンドウを描画する。
void SceneNarakuEditor::DrawOperationLogWindow()
{
    EDITOR_PROFILE_FUNCTION();
    EDITOR_PROFILE_WINDOW(u8"操作ログ");
    ImGui::SetNextWindowPos(ImVec2(1288.0f, 320.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(300.0f, 320.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin(u8"操作ログ", &m_showOperationLogWindow))
    {
        ImGui::End();
        return;
    }

    ImGui::Checkbox(u8"末尾へ自動追従", &m_autoScrollOperationLog);
    ImGui::SameLine();

    if (ImGui::Button(u8"クリア", ImVec2(70.0f, 0.0f)))
    {
        m_operationLogs.clear();
        m_lastIoMessage = u8"操作ログをクリアしました。";
    }

    // Separatorを処理する。
    ImGui::Separator();
    ImGui::BeginChild("OperationLogList", ImVec2(0.0f, 0.0f), true);

    // m_operationLogsの要素数分を順に処理する。各回で TextWrappedを処理する。
    for (const std::string& logLine : m_operationLogs)
    {
        ImGui::TextWrapped("%s", logLine.c_str());
    }

    if (m_autoScrollOperationLog && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 20.0f)
    {
        ImGui::SetScrollHereY(1.0f);
    }

    ImGui::EndChild();
    ImGui::End();
}

// Launch_Playtestの条件を満たす場合に処理する。
bool SceneNarakuEditor::TryLaunchPlaytest()
{
    EDITOR_PROFILE_FUNCTION();

    if (SaveCurrentMap())
    {
        m_lastIoMessage = u8"保存成功。プレイテストを起動します。";
        AppendOperationLog(m_lastIoMessage);
        SceneManager::ChangeScene(SceneManager::SCENE_NARAKU);
        return true;
    }

    // m_modalErrorMessageを更新する。
    m_modalErrorMessage = m_lastIoMessage.empty()
        ? u8"プレイテスト起動前の保存に失敗しました。"
        : m_lastIoMessage;
    m_openIoErrorPopup = true;
    AppendOperationLog(u8"プレイテスト起動失敗: " + m_modalErrorMessage);
    return false;
}

// Transient_Popupsを描画する。
void SceneNarakuEditor::DrawTransientPopups()
{
    EDITOR_PROFILE_FUNCTION();

    if (m_openIoErrorPopup)
    {
        ImGui::OpenPopup(u8"プレイテスト起動失敗");
        m_openIoErrorPopup = false;
    }

    // 条件 (ImGui::BeginPopupModal(u8"プレイテスト起動失敗", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) を確認する。
    if (ImGui::BeginPopupModal(u8"プレイテスト起動失敗", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        EDITOR_PROFILE_WINDOW(u8"プレイテスト起動失敗");
        ImGui::TextWrapped("%s", m_modalErrorMessage.c_str());
        ImGui::Spacing();

        if (ImGui::Button(u8"閉じる", ImVec2(120.0f, 0.0f)))
        {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

// Draw the current marquee rectangle as a 2D overlay.
// Marquee_Overlayを描画する。
void SceneNarakuEditor::DrawMarqueeOverlay()
{
    EDITOR_PROFILE_FUNCTION();

    if (!m_marqueeSelecting)
    {
        return;
    }

    // * drawListを用意する。
    // drawList は GetForegroundDrawList から取得した draw 一覧。後続の計算や参照に使う。
    ImDrawList* drawList = ImGui::GetForegroundDrawList();
    // viewportPos は viewport 位置を保持し、関連する処理で状態や値を参照するために使う。
    const ImVec2 viewportPos = ImGui::GetMainViewport()->Pos;
    // minPos は 最小 位置を保持し、AddRectFilled に渡すときに使う。
    const ImVec2 minPos(
        viewportPos.x + static_cast<float>(std::min(m_marqueeStart.x, m_marqueeEnd.x)),
        viewportPos.y + static_cast<float>(std::min(m_marqueeStart.y, m_marqueeEnd.y)));
    // maxPos は 最大 位置を保持し、AddRectFilled に渡すときに使う。
    const ImVec2 maxPos(
        viewportPos.x + static_cast<float>(std::max(m_marqueeStart.x, m_marqueeEnd.x)),
        viewportPos.y + static_cast<float>(std::max(m_marqueeStart.y, m_marqueeEnd.y)));

    // Rect_Filledを加える。
    drawList->AddRectFilled(minPos, maxPos, IM_COL32(255, 196, 64, 40));
    drawList->AddRect(minPos, maxPos, IM_COL32(255, 196, 64, 220), 0.0f, 0, 2.0f);
}

// Draw the active vertex or face height gizmo.
// 頂点 Gizmoを描画する。
void SceneNarakuEditor::DrawVertexGizmo()
{
    EDITOR_PROFILE_FUNCTION();

    // 条件 (m_selectedVertex.layerIndex < 0 || m_selectedVertex.layerIndex >= ToInt(m_mapData など を確認する。
    if (m_selectedVertex.layerIndex < 0 ||
        m_selectedVertex.layerIndex >= ToInt(m_mapData.terrainLayers.size()))
    {
        return;
    }

    // & layerを用意する。
    const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedVertex.layerIndex];
    // base は baseを保持し、AddLine に渡すときに使う。
    XMFLOAT3 base = {};

    if (m_terrainEditTarget == TerrainEditTarget::Face)
    {
        // cellX は セル X座標を保持し、GetSelectedCellCoords に渡すときに使う。
        int cellX = 0;
        // cellZ は セル Z座標を保持し、GetSelectedCellCoords に渡すときに使う。
        int cellZ = 0;
        GetSelectedCellCoords(layer, cellX, cellZ);
        // p00 は GetVertexWorldPosition から取得した p00。後続の計算や参照に使う。
        const XMFLOAT3 p00 = GetVertexWorldPosition(layer, cellX, cellZ);
        // p10 は GetVertexWorldPosition から取得した p10。後続の計算や参照に使う。
        const XMFLOAT3 p10 = GetVertexWorldPosition(layer, cellX + 1, cellZ);
        // p01 は GetVertexWorldPosition から取得した p01。後続の計算や参照に使う。
        const XMFLOAT3 p01 = GetVertexWorldPosition(layer, cellX, cellZ + 1);
        // p11 は GetVertexWorldPosition から取得した p11。XMFLOAT3 に渡すときに使う。
        const XMFLOAT3 p11 = GetVertexWorldPosition(layer, cellX + 1, cellZ + 1);
        base = XMFLOAT3(
            (p00.x + p10.x + p01.x + p11.x) * 0.25f,
            (p00.y + p10.y + p01.y + p11.y) * 0.25f,
            (p00.z + p10.z + p01.z + p11.z) * 0.25f);
    }
    else
    {
        base = GetVertexWorldPosition(layer, m_selectedVertex.gridX, m_selectedVertex.gridZ);
    }

    // topを用意する。
    // top は topを保持し、AddLine に渡すときに使う。
    const XMFLOAT3 top = { base.x, base.y + 2.0f, base.z };
    Geometory::AddLine(base, top, { 0.2f, 0.95f, 0.35f, 1.0f });

    // デバッグ Box3 Dを描画する。
    DrawDebugBox3D(base, { 0.14f, 0.14f, 0.14f });

    // デバッグ Box3 Dを描画する。
    DrawDebugBox3D(top, { 0.20f, 0.20f, 0.20f });
}

// Draw one terrain layer, its preview floor, grid, and selection highlights.
// 地形 レイヤーを描画する。
void SceneNarakuEditor::DrawTerrainLayer(const NarakuMap::TerrainLayer& layer, int layerIndex)
{
    EDITOR_PROFILE_FUNCTION();

    if (!layer.visible)
    {
        return;
    }

    // 床 色を用意する。
    // floorColor は GetGroundTextureTint から取得した 床 色。DrawTransparentFloor3D に渡すときに使う。
    XMFLOAT4 floorColor = GetGroundTextureTint(layer.groundTextureId);
    floorColor.w = GetLayerAlpha(layer, layerIndex);

    // wire 色を用意する。
    // wireColor は wire 色を保持し、AddLine に渡すときに使う。
    const XMFLOAT4 wireColor = (layerIndex == m_selectedLayer)
        ? XMFLOAT4(0.90f, 0.95f, 1.00f, 1.0f)
        : XMFLOAT4(0.55f * m_inactiveLayerAlpha, 0.58f * m_inactiveLayerAlpha, 0.65f * m_inactiveLayerAlpha, m_inactiveLayerAlpha);
    const float kGridLineLift = 0.03f;
    // drawDetailedFloorPreview は draw Detailed 床 Previewのフラグ。条件分岐の切り替えに使う。
    const bool drawDetailedFloorPreview = ShouldDrawDetailedFloorPreview(layer, layerIndex);

    // 条件 (m_showFloorPreview && !drawDetailedFloorPreview) を確認する。
    if (m_showFloorPreview && !drawDetailedFloorPreview)
    {
        DrawTransparentFloor3D(GetLayerFloorCenter(layer), GetLayerFloorSize(layer), floorColor);
    }

    // cellZがlayer.gridHeight - 1未満の範囲を順に処理する。各回で 地形 セル プレビューを描画する。a.yを更新する。
    // cellZ は セル Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int cellZ = 0; cellZ < layer.gridHeight - 1; ++cellZ)
    {
        // cellXがlayer.gridWidth - 1未満の範囲を順に処理する。各回で 地形 セル プレビューを描画する。a.yを更新する。
        // cellX は セル X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int cellX = 0; cellX < layer.gridWidth - 1; ++cellX)
        {
            if (IsCellRemoved(layer, cellX, cellZ))
            {
                continue;
            }

            // all 頂点一覧 Enabledを用意する。
            // allVerticesEnabled は all 頂点一覧 有効のフラグ。条件分岐の切り替えに使う。
            const bool allVerticesEnabled =
                NarakuMap::IsVertexEnabled(layer, cellX, cellZ) &&
                NarakuMap::IsVertexEnabled(layer, cellX + 1, cellZ) &&
                NarakuMap::IsVertexEnabled(layer, cellX, cellZ + 1) &&
                NarakuMap::IsVertexEnabled(layer, cellX + 1, cellZ + 1);
            if (!allVerticesEnabled)
            {
                continue;
            }

            // 条件 (drawDetailedFloorPreview) を確認する。
            if (drawDetailedFloorPreview)
            {
                DrawTerrainCellPreview(layer, cellX, cellZ, floorColor);
            }

            // 条件 (m_showGridLines) を確認する。
            if (m_showGridLines)
            {
                // a は GetVertexWorldPosition から取得した a。AddLine に渡すときに使う。
                XMFLOAT3 a = GetVertexWorldPosition(layer, cellX, cellZ);
                // b は GetVertexWorldPosition から取得した b。AddLine に渡すときに使う。
                XMFLOAT3 b = GetVertexWorldPosition(layer, cellX + 1, cellZ);
                // c は GetVertexWorldPosition から取得した c。AddLine に渡すときに使う。
                XMFLOAT3 c = GetVertexWorldPosition(layer, cellX, cellZ + 1);
                // d は GetVertexWorldPosition から取得した d。AddLine に渡すときに使う。
                XMFLOAT3 d = GetVertexWorldPosition(layer, cellX + 1, cellZ + 1);
                a.y += kGridLineLift;
                b.y += kGridLineLift;
                c.y += kGridLineLift;
                d.y += kGridLineLift;

                // 描画 Top Edgeを用意する。
                // drawTopEdge は drawTopEdgeのフラグ。条件分岐の切り替えに使う。
                const bool drawTopEdge = m_showFullGridLines || (cellZ == 0) || IsCellRemoved(layer, cellX, cellZ - 1);
                // drawLeftEdge は drawLeftEdgeのフラグ。条件分岐の切り替えに使う。
                const bool drawLeftEdge = m_showFullGridLines || (cellX == 0) || IsCellRemoved(layer, cellX - 1, cellZ);
                // drawBottomEdge は drawBottomEdgeのフラグ。条件分岐の切り替えに使う。
                const bool drawBottomEdge = m_showFullGridLines || (cellZ == layer.gridHeight - 2) || IsCellRemoved(layer, cellX, cellZ + 1);
                // drawRightEdge は drawRightEdgeのフラグ。条件分岐の切り替えに使う。
                const bool drawRightEdge = m_showFullGridLines || (cellX == layer.gridWidth - 2) || IsCellRemoved(layer, cellX + 1, cellZ);

                // 条件 (drawTopEdge) を確認する。
                if (drawTopEdge)
                {
                    Geometory::AddLine(a, b, wireColor);
                }

                if (drawLeftEdge)
                {
                    Geometory::AddLine(c, a, wireColor);
                }

                if (drawBottomEdge)
                {
                    Geometory::AddLine(d, c, wireColor);
                }

                if (drawRightEdge)
                {
                    Geometory::AddLine(b, d, wireColor);
                }
            }
        }
    }

    // 条件 (layerIndex == m_selectedLayer) を確認する。
    if (layerIndex == m_selectedLayer)
    {
        // center は GetLayerFloorCenter から取得した 中心。DrawDebugBox3D に渡すときに使う。
        const XMFLOAT3 center = GetLayerFloorCenter(layer);
        DrawDebugBox3D({ center.x, center.y + 0.10f, center.z }, { 0.35f, 0.20f, 0.35f });
    }

    // 条件 (m_showBoundaryPreview) を確認する。
    if (m_showBoundaryPreview)
    {
        DrawBoundaryOverlay(layer);
    }

    // 条件 (m_terrainEditTarget == TerrainEditTarget::Vertex && !m_multiSelectedVertices.empt など を確認する。
    if (m_terrainEditTarget == TerrainEditTarget::Vertex && !m_multiSelectedVertices.empty())
    {
        // multi 選択済み 頂点一覧の要素数分を順に処理する。各回で 線を加える。
        for (const VertexSelection& selection : m_multiSelectedVertices)
        {
            if (selection.layerIndex != layerIndex)
            {
                continue;
            }

            // pos は GetVertexWorldPosition から取得した 位置。AddLine に渡すときに使う。
            const XMFLOAT3 pos = GetVertexWorldPosition(layer, selection.gridX, selection.gridZ);
            // color は 色を保持し、AddLine に渡すときに使う。
            const XMFLOAT4 color = (selection.gridX == m_selectedVertex.gridX && selection.gridZ == m_selectedVertex.gridZ)
                ? XMFLOAT4(1.0f, 0.95f, 0.55f, 1.0f)
                : XMFLOAT4(0.35f, 0.85f, 1.0f, 1.0f);
            // radius は 半径を保持し、AddLine に渡すときに使う。
            const float radius = 0.16f;
            Geometory::AddLine({ pos.x - radius, pos.y, pos.z }, { pos.x + radius, pos.y, pos.z }, color);
            Geometory::AddLine({ pos.x, pos.y, pos.z - radius }, { pos.x, pos.y, pos.z + radius }, color);
        }
    }

    // 条件 (m_terrainEditTarget == TerrainEditTarget::Face && !m_multiSelectedCells.empty()) を確認する。
    if (m_terrainEditTarget == TerrainEditTarget::Face && !m_multiSelectedCells.empty())
    {
        // multi 選択済み Cellsの要素数分を順に処理する。各回で 線を加える。
        for (const CellSelection& selection : m_multiSelectedCells)
        {
            if (selection.layerIndex != layerIndex)
            {
                continue;
            }

            // a は GetVertexWorldPosition から取得した a。AddLine に渡すときに使う。
            const XMFLOAT3 a = GetVertexWorldPosition(layer, selection.cellX, selection.cellZ);
            // b は GetVertexWorldPosition から取得した b。AddLine に渡すときに使う。
            const XMFLOAT3 b = GetVertexWorldPosition(layer, selection.cellX + 1, selection.cellZ);
            // c は GetVertexWorldPosition から取得した c。AddLine に渡すときに使う。
            const XMFLOAT3 c = GetVertexWorldPosition(layer, selection.cellX, selection.cellZ + 1);
            // d は GetVertexWorldPosition から取得した d。AddLine に渡すときに使う。
            const XMFLOAT3 d = GetVertexWorldPosition(layer, selection.cellX + 1, selection.cellZ + 1);
            // color は 色を保持し、AddLine に渡すときに使う。
            const XMFLOAT4 color = (selection.cellX == m_selectedCell.cellX && selection.cellZ == m_selectedCell.cellZ)
                ? XMFLOAT4(1.0f, 0.78f, 0.20f, 1.0f)
                : XMFLOAT4(0.20f, 0.85f, 1.0f, 0.95f);
            Geometory::AddLine(a, b, color);
            Geometory::AddLine(b, d, color);
            Geometory::AddLine(d, c, color);
            Geometory::AddLine(c, a, color);
        }
    }

    // 条件 (((m_terrainEditTarget == TerrainEditTarget::Vertex) && layerIndex == m_selectedVe など を確認する。
    if (((m_terrainEditTarget == TerrainEditTarget::Vertex) && layerIndex == m_selectedVertex.layerIndex) ||
        ((m_terrainEditTarget == TerrainEditTarget::Face) && layerIndex == m_selectedCell.layerIndex))
    {
        if (layer.gridWidth < 2 || layer.gridHeight < 2)
        {
            return;
        }

        // セル Xを用意する。
        // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
        int cellX = 0;
        // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
        int cellZ = 0;
        GetSelectedCellCoords(layer, cellX, cellZ);

        // p00を用意する。
        // p00 は GetVertexWorldPosition から取得した p00。AddLine に渡すときに使う。
        const XMFLOAT3 p00 = GetVertexWorldPosition(layer, cellX, cellZ);
        // p10 は GetVertexWorldPosition から取得した p10。AddLine に渡すときに使う。
        const XMFLOAT3 p10 = GetVertexWorldPosition(layer, cellX + 1, cellZ);
        // p01 は GetVertexWorldPosition から取得した p01。AddLine に渡すときに使う。
        const XMFLOAT3 p01 = GetVertexWorldPosition(layer, cellX, cellZ + 1);
        // p11 は GetVertexWorldPosition から取得した p11。AddLine に渡すときに使う。
        const XMFLOAT3 p11 = GetVertexWorldPosition(layer, cellX + 1, cellZ + 1);

        // セル 中心を用意する。
        // cellCenter は セル 中心を保持し、DrawTransparentFloor3D に渡すときに使う。
        const XMFLOAT3 cellCenter(
            (p00.x + p10.x + p01.x + p11.x) * 0.25f,
            (p00.y + p10.y + p01.y + p11.y) * 0.25f + 0.02f,
            (p00.z + p10.z + p01.z + p11.z) * 0.25f);

        // 条件 (m_showFloorPreview) を確認する。
        if (m_showFloorPreview)
        {
            DrawTransparentFloor3D(cellCenter,
                XMFLOAT2(layer.cellSize, layer.cellSize),
                XMFLOAT4(1.0f, 0.55f, 0.10f, 0.18f));
        }

        // highlight 色を用意する。
        // highlightColor は highlight 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 highlightColor = { 1.0f, 0.60f, 0.12f, 1.0f };
        Geometory::AddLine(p00, p10, highlightColor);
        Geometory::AddLine(p10, p11, highlightColor);
        Geometory::AddLine(p11, p01, highlightColor);
        Geometory::AddLine(p01, p00, highlightColor);
        Geometory::AddLine(p00, p11, { 1.0f, 0.75f, 0.25f, 0.65f });
        Geometory::AddLine(p10, p01, { 1.0f, 0.75f, 0.25f, 0.65f });
    }
}

// Highlight the terrain vertex currently under the cursor.
// Hovered 頂点 Highlightを描画する。
void SceneNarakuEditor::DrawHoveredVertexHighlight()
{
    EDITOR_PROFILE_FUNCTION();

    // 条件 (m_editMode != EditMode::Terrain) を確認する。
    if (m_editMode != EditMode::Terrain)
    {
        return;
    }

    // 条件 (ImGui::GetIO().WantCaptureMouse) を確認する。
    if (ImGui::GetIO().WantCaptureMouse)
    {
        return;
    }

    // 条件 (m_selectedLayer < 0 || m_selectedLayer >= ToInt(m_mapData.terrainLayers.size())) を確認する。
    if (m_selectedLayer < 0 || m_selectedLayer >= ToInt(m_mapData.terrainLayers.size()))
    {
        return;
    }

    // hoverGridXを用意する。
    // hoverGridX は hover Grid X座標を保持し、条件を満たすか判定するために使う。
    int hoverGridX = -1;
    // hoverGridZ は hover Grid Z座標を保持し、条件を満たすか判定するために使う。
    int hoverGridZ = -1;

    if (!PickTerrainVertex(GetMousePosition(), hoverGridX, hoverGridZ))
    {
        return;
    }

    // & layerを用意する。
    const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedLayer];
    // hoverPos は GetVertexWorldPosition から取得した hover 位置。XMFLOAT3 に渡すときに使う。
    const XMFLOAT3 hoverPos = GetVertexWorldPosition(layer, hoverGridX, hoverGridZ);

    // is 選択済み 頂点を用意する。
    // isSelectedVertex は is 選択 頂点のフラグ。DrawDebugBox3D に渡す判定値として使う。
    const bool isSelectedVertex =
        m_selectedVertex.layerIndex == m_selectedLayer &&
        m_selectedVertex.gridX == hoverGridX &&
        m_selectedVertex.gridZ == hoverGridZ;

    // cross 色を用意する。
    // crossColor は cross 色を保持し、AddLine に渡すときに使う。
    const XMFLOAT4 crossColor = isSelectedVertex
        ? XMFLOAT4(1.0f, 1.0f, 0.85f, 1.0f)
        : XMFLOAT4(0.35f, 1.0f, 0.35f, 1.0f);

    // crossRadiusを用意する。
    // crossRadius は cross 半径を保持し、XMFLOAT3 に渡すときに使う。
    const float crossRadius = 0.22f;
    Geometory::AddLine(
        XMFLOAT3(hoverPos.x - crossRadius, hoverPos.y, hoverPos.z),
        XMFLOAT3(hoverPos.x + crossRadius, hoverPos.y, hoverPos.z),
        crossColor);
    Geometory::AddLine(
        XMFLOAT3(hoverPos.x, hoverPos.y, hoverPos.z - crossRadius),
        XMFLOAT3(hoverPos.x, hoverPos.y, hoverPos.z + crossRadius),
        crossColor);
    Geometory::AddLine(
        XMFLOAT3(hoverPos.x, hoverPos.y - crossRadius, hoverPos.z),
        XMFLOAT3(hoverPos.x, hoverPos.y + crossRadius, hoverPos.z),
        crossColor);

    // デバッグ Box3 Dを描画する。
    DrawDebugBox3D(
        hoverPos,
        isSelectedVertex ? XMFLOAT3(0.12f, 0.12f, 0.12f) : XMFLOAT3(0.10f, 0.10f, 0.10f));
}

// Draw start and return point markers.
// 開始 And 帰還 Pointsを描画する。
void SceneNarakuEditor::DrawStartAndReturnPoints()
{
    EDITOR_PROFILE_FUNCTION();
    // drawPoint は draw 地点を保持し、関連する処理で状態や値を参照するために使う。
    auto drawPoint = [this](const NarakuMap::LayerPoint& point, const XMFLOAT4& color, float heightOffset)
    {
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = FindLayerIndexById(point.layerId);

        if (layerIndex < 0 || !m_mapData.terrainLayers[layerIndex].visible)
        {
            return;
        }

        // depth は 深度を保持し、ToWorldY に渡すときに使う。
        const float depth = m_mapData.terrainLayers[layerIndex].layerDepth;
        // base は baseを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 base = { point.xz.x, ToWorldY(depth, heightOffset), point.xz.z };
        Geometory::AddLine(base, { base.x, base.y + 1.6f, base.z }, color);
        DrawDebugBox3D({ base.x, base.y + 0.22f, base.z }, { 0.30f, 0.30f, 0.30f });
    };

    // 描画 地点を処理する。
    drawPoint(
        m_mapData.playerStartPoint,
        (m_selectedLayerPoint == LayerPointSelectionTarget::PlayerStart) ? XMFLOAT4{ 0.95f, 1.00f, 0.32f, 1.0f } : XMFLOAT4{ 0.22f, 0.95f, 0.32f, 1.0f },
        0.10f);
    drawPoint(
        m_mapData.returnPoint,
        (m_selectedLayerPoint == LayerPointSelectionTarget::ReturnPoint) ? XMFLOAT4{ 1.00f, 0.95f, 0.32f, 1.0f } : XMFLOAT4{ 0.25f, 0.72f, 1.00f, 1.0f },
        0.10f);
}

// Draw colored boundary overlays for cell attributes.
// Boundary_Overlayを描画する。
void SceneNarakuEditor::DrawBoundaryOverlay(const NarakuMap::TerrainLayer& layer) const
{
    EDITOR_PROFILE_FUNCTION();

    // cellZがlayer.gridHeight - 1未満の範囲を順に処理する。各回で 色を更新する。a.yを更新する。
    // cellZ は セル Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int cellZ = 0; cellZ < layer.gridHeight - 1; ++cellZ)
    {
        // cellXがlayer.gridWidth - 1未満の範囲を順に処理する。各回で 色を更新する。a.yを更新する。
        // cellX は セル X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int cellX = 0; cellX < layer.gridWidth - 1; ++cellX)
        {
            // flags は GetCellAttributeFlags から取得した フラグ。後続処理を続けられるか判定するために使う。
            const std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, cellX, cellZ);

            if (flags == NarakuMap::CellAttributeNone)
            {
                continue;
            }

            // 色を用意する。
            // color は 色を保持し、AddLine に渡すときに使う。
            XMFLOAT4 color = { 0.90f, 0.50f, 0.20f, 0.90f };

            if ((flags & NarakuMap::CellAttributeRemoved) != 0u)
            {
                color = { 0.95f, 0.35f, 0.12f, 0.95f };
            }
            else if ((flags & NarakuMap::CellAttributeBlocked) != 0u)
            {
                color = { 1.00f, 0.28f, 0.22f, 0.95f };
            }
            else if ((flags & NarakuMap::CellAttributeHazard) != 0u)
            {
                color = { 1.00f, 0.20f, 0.82f, 0.95f };
            }
            else if ((flags & NarakuMap::CellAttributeRopeAnchor) != 0u)
            {
                color = { 1.00f, 0.86f, 0.18f, 0.95f };
            }
            else if ((flags & NarakuMap::CellAttributeDropAllowed) != 0u)
            {
                color = { 0.20f, 0.82f, 1.00f, 0.95f };
            }

            // aを用意する。
            // a は GetVertexWorldPosition から取得した a。AddLine に渡すときに使う。
            XMFLOAT3 a = GetVertexWorldPosition(layer, cellX, cellZ);
            // b は GetVertexWorldPosition から取得した b。AddLine に渡すときに使う。
            XMFLOAT3 b = GetVertexWorldPosition(layer, cellX + 1, cellZ);
            // c は GetVertexWorldPosition から取得した c。AddLine に渡すときに使う。
            XMFLOAT3 c = GetVertexWorldPosition(layer, cellX, cellZ + 1);
            // d は GetVertexWorldPosition から取得した d。AddLine に渡すときに使う。
            XMFLOAT3 d = GetVertexWorldPosition(layer, cellX + 1, cellZ + 1);
            a.y += 0.05f; b.y += 0.05f; c.y += 0.05f; d.y += 0.05f;
            Geometory::AddLine(a, b, color);
            Geometory::AddLine(b, d, color);
            Geometory::AddLine(d, c, color);
            Geometory::AddLine(c, a, color);
        }
    }
}

// Draw rope markers and the line that connects their layers.
// Ropesを描画する。
void SceneNarakuEditor::DrawRopes()
{
    EDITOR_PROFILE_FUNCTION();

    // iがToInt(m_mapData.ropes.size())未満の範囲を順に処理する。各回で ロープ 色を更新する。線を加える。
    for (int i = 0; i < ToInt(m_mapData.ropes.size()); ++i)
    {
        const NarakuMap::RopePoint& rope = m_mapData.ropes[i];
        // topIndex は top インデックスを保持し、配列や一覧の参照位置を指定する。
        const int topIndex = FindLayerIndexById(rope.topLayerId);
        // bottomIndex は bottom インデックスを保持し、配列や一覧の参照位置を指定する。
        const int bottomIndex = FindLayerIndexById(rope.bottomLayerId);

        if (topIndex < 0 || bottomIndex < 0)
        {
            continue;
        }

        // top 深度を用意する。
        // topDepth は top 深度を保持し、ToWorldY に渡すときに使う。
        const float topDepth = m_mapData.terrainLayers[topIndex].layerDepth;
        // bottomDepth は bottom 深度を保持し、ToWorldY に渡すときに使う。
        const float bottomDepth = m_mapData.terrainLayers[bottomIndex].layerDepth;
        // top は topを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 top = { rope.topXZ.x, ToWorldY(topDepth, 1.1f), rope.topXZ.z };
        // bottom は bottomを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 bottom = { rope.bottomXZ.x, ToWorldY(bottomDepth, 0.1f), rope.bottomXZ.z };

        // ロープ 色を用意する。
        // ropeColor は XMFLOAT4 から取得した ロープ 色。AddLine に渡すときに使う。
        XMFLOAT4 ropeColor = XMFLOAT4(0.92f, 0.64f, 0.18f, 1.0f);

        if (IsRopeMultiSelected(i))
        {
            ropeColor = XMFLOAT4(0.35f, 0.88f, 1.00f, 1.0f);
        }

        if (i == m_selectedRope)
        {
            ropeColor = XMFLOAT4(1.0f, 0.82f, 0.22f, 1.0f);
        }

        // 線を加える。
        Geometory::AddLine(top, bottom, ropeColor);
        DrawDebugBox3D(top, { 0.22f, 0.22f, 0.22f });
        DrawDebugBox3D(bottom, { 0.18f, 0.18f, 0.18f });
    }
}

// Draw mining point markers in the preview world.
// 採掘 Pointsを描画する。
void SceneNarakuEditor::DrawMiningPoints()
{
    EDITOR_PROFILE_FUNCTION();

    // iがToInt(m_mapData.miningPoints.size())未満の範囲を順に処理する。各回で 色を更新する。デバッグ Box3 Dを描画する。
    for (int i = 0; i < ToInt(m_mapData.miningPoints.size()); ++i)
    {
        const NarakuMap::MiningPoint& point = m_mapData.miningPoints[i];
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = FindLayerIndexById(point.layerId);

        if (layerIndex < 0 || !m_mapData.terrainLayers[layerIndex].visible)
        {
            continue;
        }

        // 深度を用意する。
        // depth は 深度を保持し、ToWorldY に渡すときに使う。
        const float depth = m_mapData.terrainLayers[layerIndex].layerDepth;
        // width は 幅を保持し、DrawDebugBox3D に渡すときに使う。
        const float width = 0.35f + 0.08f * static_cast<float>(ClampValue(point.visualType, 0, 3));
        // base は baseを保持し、DrawDebugBox3D に渡すときに使う。
        const XMFLOAT3 base = { point.xz.x, ToWorldY(depth, 0.15f), point.xz.z };

        // 色を用意する。
        // color は 色を保持し、AddLine に渡すときに使う。
        XMFLOAT4 color = point.discovered
            ? XMFLOAT4(0.20f, 0.88f, 0.95f, 1.0f)
            : XMFLOAT4(1.00f, 0.82f, 0.22f, 1.0f);
        if (!point.enabled)
        {
            color = { 0.45f, 0.45f, 0.45f, 1.0f };
        }

        if (IsMiningPointMultiSelected(i))
        {
            color = { 0.30f, 0.90f, 1.00f, 1.0f };
        }

        if (i == m_selectedMiningPoint)
        {
            color = { 1.00f, 0.36f, 0.22f, 1.0f };
        }

        // デバッグ Box3 Dを描画する。
        DrawDebugBox3D({ base.x, base.y + 0.20f, base.z }, { width, 0.40f, width });
        Geometory::AddLine(base, { base.x, base.y + 1.4f, base.z }, color);
    }
}

// Draw a simple wire box in world space.
// デバッグ Box3 Dを描画する。
void SceneNarakuEditor::DrawDebugBox3D(const DirectX::XMFLOAT3& pos, const DirectX::XMFLOAT3& scale) const
{
    EDITOR_PROFILE_FUNCTION();

    // scalingを用意する。
    // scaling は XMMatrixScaling から取得した scaling。後続の計算や参照に使う。
    const XMMATRIX scaling = XMMatrixScaling(scale.x, scale.y, scale.z);

    // translationを用意する。
    // translation は XMMatrixTranslation から取得した translation。後続の計算や参照に使う。
    const XMMATRIX translation = XMMatrixTranslation(pos.x, pos.y, pos.z);
    // worldMatrix は worldMatrixを保持し、XMMatrixTranspose に渡すときに使う。
    const XMMATRIX worldMatrix = scaling * translation;

    // ワールドを用意する。
    // world は worldを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 world = {};
    XMStoreFloat4x4(&world, XMMatrixTranspose(worldMatrix));
    Geometory::SetWorld(world);
    Geometory::DrawBox();
}

// Draw a tinted quad used for translucent floor previews.
// Transparent_Floor3_Dを描画する。
void SceneNarakuEditor::DrawTransparentFloor3D(const DirectX::XMFLOAT3& center, const DirectX::XMFLOAT2& size, const DirectX::XMFLOAT4& color) const
{
    EDITOR_PROFILE_FUNCTION();

    // 条件 (!m_debugWhiteTexture) を確認する。
    if (!m_debugWhiteTexture)
    {
        return;
    }

    // 頂点 シェーダーを設定する。
    Sprite::SetVertexShader(nullptr);
    Sprite::SetPixelShader(nullptr);

    // テクスチャを設定する。
    Sprite::SetTexture(m_debugWhiteTexture);
    Sprite::SetSize(size);
    Sprite::SetOffset({ 0.0f, 0.0f });
    Sprite::SetUVPos({ 0.0f, 0.0f });
    Sprite::SetUVScale({ 1.0f, 1.0f });
    Sprite::SetColor(color);

    // rotationを用意する。
    // rotation は XMMatrixRotationX から取得した rotation。後続の計算や参照に使う。
    const XMMATRIX rotation = XMMatrixRotationX(XMConvertToRadians(90.0f));
    // translation は XMMatrixTranslation から取得した translation。後続の計算や参照に使う。
    const XMMATRIX translation = XMMatrixTranslation(center.x, center.y, center.z);
    // worldMatrix は worldMatrixを保持し、XMMatrixTranspose に渡すときに使う。
    const XMMATRIX worldMatrix = rotation * translation;
    // world は worldを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 world = {};
    XMStoreFloat4x4(&world, XMMatrixTranspose(worldMatrix));
    Sprite::SetWorld(world);
    Sprite::Draw();
}

// 地形 セル プレビューを描画する。
void SceneNarakuEditor::DrawTerrainCellPreview(
    const NarakuMap::TerrainLayer& layer,
    int cellX,
    int cellZ,
    const DirectX::XMFLOAT4& color) const
{
    EDITOR_PROFILE_FUNCTION();
    // p00 は GetVertexWorldPosition から取得した p00。後続の計算や参照に使う。
    const XMFLOAT3 p00 = GetVertexWorldPosition(layer, cellX, cellZ);
    // p10 は GetVertexWorldPosition から取得した p10。後続の計算や参照に使う。
    const XMFLOAT3 p10 = GetVertexWorldPosition(layer, cellX + 1, cellZ);
    // p01 は GetVertexWorldPosition から取得した p01。後続の計算や参照に使う。
    const XMFLOAT3 p01 = GetVertexWorldPosition(layer, cellX, cellZ + 1);
    // p11 は GetVertexWorldPosition から取得した p11。後続の計算や参照に使う。
    const XMFLOAT3 p11 = GetVertexWorldPosition(layer, cellX + 1, cellZ + 1);
    // center は 中心を保持し、DrawTransparentFloor3D に渡すときに使う。
    const XMFLOAT3 center(
        (p00.x + p10.x + p01.x + p11.x) * 0.25f,
        (p00.y + p10.y + p01.y + p11.y) * 0.25f - 0.03f,
        (p00.z + p10.z + p01.z + p11.z) * 0.25f);
    DrawTransparentFloor3D(center, { layer.cellSize, layer.cellSize }, color);
}

// Convert layer depth and local height into world-space Y.
// ワールド Yへ変換する。
float SceneNarakuEditor::ToWorldY(float layerDepth, float height) const
{
    EDITOR_PROFILE_FUNCTION();

    // height - layerDepth * kDepthScaleを返す。
    return height - layerDepth * kDepthScale;
}

// Convert a terrain grid vertex into world space.
// 頂点 ワールド 位置を取得する。
DirectX::XMFLOAT3 SceneNarakuEditor::GetVertexWorldPosition(const NarakuMap::TerrainLayer& layer, int gridX, int gridZ) const
{
    EDITOR_PROFILE_FUNCTION();

    // originXを用意する。
    // originX は 原点 X座標を保持し、関連する処理で状態や値を参照するために使う。
    const float originX = layer.center.x - (static_cast<float>(layer.gridWidth - 1) * layer.cellSize * 0.5f);
    // originZ は 原点 Z座標を保持し、関連する処理で状態や値を参照するために使う。
    const float originZ = layer.center.z - (static_cast<float>(layer.gridHeight - 1) * layer.cellSize * 0.5f);

    // xを用意する。
    // x は X座標を保持し、処理結果として呼び出し元へ返す。
    const float x = originX + static_cast<float>(gridX) * layer.cellSize;
    // z は Z座標を保持し、処理結果として呼び出し元へ返す。
    const float z = originZ + static_cast<float>(gridZ) * layer.cellSize;
    // y は ToWorldY から取得した Y座標。処理結果として呼び出し元に返す。
    const float y = ToWorldY(layer.layerDepth, NarakuMap::GetVertexHeight(layer, gridX, gridZ));
    return { x, y, z };
}

// Return the preview floor center for one terrain layer.
// レイヤー 床 中心を取得する。
DirectX::XMFLOAT3 SceneNarakuEditor::GetLayerFloorCenter(const NarakuMap::TerrainLayer& layer) const
{
    EDITOR_PROFILE_FUNCTION();

    // { layer.center.x, ToWorldY(layer.layerDepth, -0.03f), layer.center.z }を返す。
    return { layer.center.x, ToWorldY(layer.layerDepth, -0.03f), layer.center.z };
}

// Return the preview floor size for one terrain layer.
// レイヤー 床 サイズを取得する。
DirectX::XMFLOAT2 SceneNarakuEditor::GetLayerFloorSize(const NarakuMap::TerrainLayer& layer) const
{
    EDITOR_PROFILE_FUNCTION();

    // 幅を用意する。
    // width は 幅を保持し、処理結果として呼び出し元へ返す。
    const float width = static_cast<float>(layer.gridWidth - 1) * layer.cellSize;
    // height は 高さを保持し、処理結果として呼び出し元へ返す。
    const float height = static_cast<float>(layer.gridHeight - 1) * layer.cellSize;
    return { std::max(width, layer.cellSize), std::max(height, layer.cellSize) };
}

// Resolve the selected cell coordinates for the active layer.
// 選択済み セル Coordsを取得する。
void SceneNarakuEditor::GetSelectedCellCoords(const NarakuMap::TerrainLayer& layer, int& outCellX, int& outCellZ) const
{
    EDITOR_PROFILE_FUNCTION();

    if (m_selectedCell.layerIndex == m_selectedLayer)
    {
        outCellX = ClampValue(m_selectedCell.cellX, 0, std::max(0, layer.gridWidth - 2));
        outCellZ = ClampValue(m_selectedCell.cellZ, 0, std::max(0, layer.gridHeight - 2));
        return;
    }

    // out セル Xを更新する。
    outCellX = ClampValue(m_selectedVertex.gridX, 0, std::max(0, layer.gridWidth - 2));
    outCellZ = ClampValue(m_selectedVertex.gridZ, 0, std::max(0, layer.gridHeight - 2));
}

// Return the average height of the selected terrain cell.
// 選択済み セル Average 高さを取得する。
float SceneNarakuEditor::GetSelectedCellAverageHeight(const NarakuMap::TerrainLayer& layer) const
{
    EDITOR_PROFILE_FUNCTION();
    // cellX は セル X座標を保持し、GetSelectedCellCoords に渡すときに使う。
    int cellX = 0;
    // cellZ は セル Z座標を保持し、GetSelectedCellCoords に渡すときに使う。
    int cellZ = 0;
    GetSelectedCellCoords(layer, cellX, cellZ);
    // h00 は GetVertexHeight から取得した h00。処理結果として呼び出し元に返す。
    const float h00 = NarakuMap::GetVertexHeight(layer, cellX, cellZ);
    // h10 は GetVertexHeight から取得した h10。処理結果として呼び出し元に返す。
    const float h10 = NarakuMap::GetVertexHeight(layer, cellX + 1, cellZ);
    // h01 は GetVertexHeight から取得した h01。処理結果として呼び出し元に返す。
    const float h01 = NarakuMap::GetVertexHeight(layer, cellX, cellZ + 1);
    // h11 は GetVertexHeight から取得した h11。処理結果として呼び出し元に返す。
    const float h11 = NarakuMap::GetVertexHeight(layer, cellX + 1, cellZ + 1);
    return (h00 + h10 + h01 + h11) * 0.25f;
}

// Offset the four vertices that make up a selected terrain cell.
// 高さ Delta To セルを反映する。
void SceneNarakuEditor::ApplyHeightDeltaToCell(NarakuMap::TerrainLayer& layer, int cellX, int cellZ, float deltaHeight)
{
    EDITOR_PROFILE_FUNCTION();
    NarakuMap::SetVertexHeight(layer, cellX, cellZ, NarakuMap::GetVertexHeight(layer, cellX, cellZ) + deltaHeight);
    NarakuMap::SetVertexHeight(layer, cellX + 1, cellZ, NarakuMap::GetVertexHeight(layer, cellX + 1, cellZ) + deltaHeight);
    NarakuMap::SetVertexHeight(layer, cellX, cellZ + 1, NarakuMap::GetVertexHeight(layer, cellX, cellZ + 1) + deltaHeight);
    NarakuMap::SetVertexHeight(layer, cellX + 1, cellZ + 1, NarakuMap::GetVertexHeight(layer, cellX + 1, cellZ + 1) + deltaHeight);
}

// Apply a height delta to the current vertex multi-selection.
// 高さ Delta To 選択済み 頂点一覧を反映する。
void SceneNarakuEditor::ApplyHeightDeltaToSelectedVertices(float deltaHeight)
{
    EDITOR_PROFILE_FUNCTION();

    if (m_multiSelectedVertices.empty())
    {
        if (m_selectedVertex.layerIndex >= 0 && m_selectedVertex.layerIndex < ToInt(m_mapData.terrainLayers.size()))
        {
            NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedVertex.layerIndex];
            NarakuMap::SetVertexHeight(layer, m_selectedVertex.gridX, m_selectedVertex.gridZ, NarakuMap::GetVertexHeight(layer, m_selectedVertex.gridX, m_selectedVertex.gridZ) + deltaHeight);
        }

        return;
    }

    // multi 選択済み 頂点一覧の要素数分を順に処理する。各回で 頂点 高さを設定する。
    for (const VertexSelection& selection : m_multiSelectedVertices)
    {
        if (selection.layerIndex >= 0 && selection.layerIndex < ToInt(m_mapData.terrainLayers.size()))
        {
            NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[selection.layerIndex];
            NarakuMap::SetVertexHeight(layer, selection.gridX, selection.gridZ, NarakuMap::GetVertexHeight(layer, selection.gridX, selection.gridZ) + deltaHeight);
        }
    }
}

// Apply a height delta to the current face multi-selection.
// 高さ Delta To 選択済み Cellsを反映する。
void SceneNarakuEditor::ApplyHeightDeltaToSelectedCells(float deltaHeight)
{
    EDITOR_PROFILE_FUNCTION();

    if (m_multiSelectedCells.empty())
    {
        if (m_selectedCell.layerIndex >= 0 && m_selectedCell.layerIndex < ToInt(m_mapData.terrainLayers.size()))
        {
            NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedCell.layerIndex];
            ApplyHeightDeltaToCell(layer, m_selectedCell.cellX, m_selectedCell.cellZ, deltaHeight);
        }

        return;
    }

    // multi 選択済み Cellsの要素数分を順に処理する。各回で 高さ Delta To セルを反映する。
    for (const CellSelection& selection : m_multiSelectedCells)
    {
        if (selection.layerIndex >= 0 && selection.layerIndex < ToInt(m_mapData.terrainLayers.size()))
        {
            NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[selection.layerIndex];
            ApplyHeightDeltaToCell(layer, selection.cellX, selection.cellZ, deltaHeight);
        }
    }
}

// Clear all multi-selection buffers.
// Multi_Selectionを空にする。
void SceneNarakuEditor::ClearMultiSelection()
{
    EDITOR_PROFILE_FUNCTION();
    m_multiSelectedVertices.clear();
    m_multiSelectedCells.clear();
    m_multiSelectedRopes.clear();
    m_multiSelectedMiningPoints.clear();
}

// Add one vertex to the current multi-selection set.
// 選択済み 頂点を加える。
void SceneNarakuEditor::AddSelectedVertex(int layerIndex, int gridX, int gridZ)
{
    EDITOR_PROFILE_FUNCTION();

    if (layerIndex < 0 || layerIndex >= ToInt(m_mapData.terrainLayers.size()))
    {
        return;
    }

    // 条件 (!NarakuMap::IsVertexEnabled(m_mapData.terrainLayers[layerIndex], gridX, gridZ)) を確認する。
    if (!NarakuMap::IsVertexEnabled(m_mapData.terrainLayers[layerIndex], gridX, gridZ))
    {
        return;
    }

    // multi 選択済み 頂点一覧の要素数分を順に処理する。
    for (const VertexSelection& selection : m_multiSelectedVertices)
    {
        if (selection.layerIndex == layerIndex && selection.gridX == gridX && selection.gridZ == gridZ)
        {
            return;
        }
    }

    m_multiSelectedVertices.push_back({ layerIndex, gridX, gridZ });
}

// Add one cell to the current multi-selection set.
// 選択済み セルを加える。
void SceneNarakuEditor::AddSelectedCell(int layerIndex, int cellX, int cellZ)
{
    EDITOR_PROFILE_FUNCTION();

    // multi 選択済み Cellsの要素数分を順に処理する。
    for (const CellSelection& selection : m_multiSelectedCells)
    {
        if (selection.layerIndex == layerIndex && selection.cellX == cellX && selection.cellZ == cellZ)
        {
            return;
        }
    }

    m_multiSelectedCells.push_back({ layerIndex, cellX, cellZ });
}

// Add one rope to the current multi-selection set.
// 選択済み ロープを加える。
void SceneNarakuEditor::AddSelectedRope(int ropeIndex)
{
    EDITOR_PROFILE_FUNCTION();

    if (ropeIndex < 0 || ropeIndex >= ToInt(m_mapData.ropes.size()))
    {
        return;
    }

    // 条件 (std::find(m_multiSelectedRopes.begin(), m_multiSelectedRopes.end(), ropeIndex) != など を確認する。
    if (std::find(m_multiSelectedRopes.begin(), m_multiSelectedRopes.end(), ropeIndex) != m_multiSelectedRopes.end())
    {
        return;
    }

    // push_backを処理する。
    m_multiSelectedRopes.push_back(ropeIndex);
}

// Add one mining point to the current multi-selection set.
// 選択済み 採掘 地点を加える。
void SceneNarakuEditor::AddSelectedMiningPoint(int pointIndex)
{
    EDITOR_PROFILE_FUNCTION();

    if (pointIndex < 0 || pointIndex >= ToInt(m_mapData.miningPoints.size()))
    {
        return;
    }

    // 条件 (std::find(m_multiSelectedMiningPoints.begin(), m_multiSelectedMiningPoints.end(), など を確認する。
    if (std::find(m_multiSelectedMiningPoints.begin(), m_multiSelectedMiningPoints.end(), pointIndex) != m_multiSelectedMiningPoints.end())
    {
        return;
    }

    // push_backを処理する。
    m_multiSelectedMiningPoints.push_back(pointIndex);
}

// Test whether a vertex is currently inside the multi-selection set.
// 頂点 Multi 選択済みに該当するか判定する。
bool SceneNarakuEditor::IsVertexMultiSelected(int layerIndex, int gridX, int gridZ) const
{
    EDITOR_PROFILE_FUNCTION();

    // multi 選択済み 頂点一覧の要素数分を順に処理する。
    for (const VertexSelection& selection : m_multiSelectedVertices)
    {
        if (selection.layerIndex == layerIndex && selection.gridX == gridX && selection.gridZ == gridZ)
        {
            return true;
        }
    }

    return false;
}

// Test whether a cell is currently inside the multi-selection set.
// セル Multi 選択済みに該当するか判定する。
bool SceneNarakuEditor::IsCellMultiSelected(int layerIndex, int cellX, int cellZ) const
{
    EDITOR_PROFILE_FUNCTION();

    // multi 選択済み Cellsの要素数分を順に処理する。
    for (const CellSelection& selection : m_multiSelectedCells)
    {
        if (selection.layerIndex == layerIndex && selection.cellX == cellX && selection.cellZ == cellZ)
        {
            return true;
        }
    }

    return false;
}

// Test whether a rope is currently inside the multi-selection set.
// ロープ Multi 選択済みに該当するか判定する。
bool SceneNarakuEditor::IsRopeMultiSelected(int ropeIndex) const
{
    EDITOR_PROFILE_FUNCTION();
    return std::find(m_multiSelectedRopes.begin(), m_multiSelectedRopes.end(), ropeIndex) != m_multiSelectedRopes.end();
}

// Test whether a mining point is currently inside the multi-selection set.
// 採掘 地点 Multi 選択済みに該当するか判定する。
bool SceneNarakuEditor::IsMiningPointMultiSelected(int pointIndex) const
{
    EDITOR_PROFILE_FUNCTION();
    return std::find(m_multiSelectedMiningPoints.begin(), m_multiSelectedMiningPoints.end(), pointIndex) != m_multiSelectedMiningPoints.end();
}

// セル Removedに該当するか判定する。
bool SceneNarakuEditor::IsCellRemoved(const NarakuMap::TerrainLayer& layer, int cellX, int cellZ) const
{
    EDITOR_PROFILE_FUNCTION();
    return (NarakuMap::GetCellAttributeFlags(layer, cellX, cellZ) & NarakuMap::CellAttributeRemoved) != 0u;
}

// Delete セルが可能か判定する。
bool SceneNarakuEditor::CanDeleteCell(
    const NarakuMap::TerrainLayer& layer,
    int cellX,
    int cellZ,
    const std::vector<CellSelection>& removingCells) const
{
    EDITOR_PROFILE_FUNCTION();

    if (cellX < 0 || cellZ < 0 || cellX >= layer.gridWidth - 1 || cellZ >= layer.gridHeight - 1)
    {
        return false;
    }

    // 条件 (IsCellRemoved(layer, cellX, cellZ)) を確認する。
    if (IsCellRemoved(layer, cellX, cellZ))
    {
        return false;
    }

    // isOuterBorderを用意する。
    // isOuterBorder は isOuterBorderのフラグ。条件分岐の切り替えに使う。
    const bool isOuterBorder =
        cellX == 0 ||
        cellZ == 0 ||
        cellX == layer.gridWidth - 2 ||
        cellZ == layer.gridHeight - 2;
    if (isOuterBorder)
    {
        return true;
    }

    // isPlannedRemovalを用意する。
    // isPlannedRemoval は isPlannedRemovalを保持し、処理結果として呼び出し元へ返す。
    auto isPlannedRemoval = [this, &removingCells](int targetLayerIndex, int targetCellX, int targetCellZ) -> bool
    {
        // removingCellsの要素数分を順に処理する。
        for (const CellSelection& selection : removingCells)
        {
            if (selection.layerIndex == targetLayerIndex &&
                selection.cellX == targetCellX &&
                selection.cellZ == targetCellZ)
            {
                return true;
            }
        }

        return false;
    };

    // IsCellRemoved(layer, cellX - 1, cellZ) || isPlannedRemoval(m_selectedLayer, cellX  などを返す。
    return IsCellRemoved(layer, cellX - 1, cellZ) || isPlannedRemoval(m_selectedLayer, cellX - 1, cellZ) ||
        IsCellRemoved(layer, cellX + 1, cellZ) || isPlannedRemoval(m_selectedLayer, cellX + 1, cellZ) ||
        IsCellRemoved(layer, cellX, cellZ - 1) || isPlannedRemoval(m_selectedLayer, cellX, cellZ - 1) ||
        IsCellRemoved(layer, cellX, cellZ + 1) || isPlannedRemoval(m_selectedLayer, cellX, cellZ + 1);
}

// Delete 頂点が可能か判定する。
bool SceneNarakuEditor::CanDeleteVertex(const NarakuMap::TerrainLayer& layer, int gridX, int gridZ) const
{
    EDITOR_PROFILE_FUNCTION();

    if (!NarakuMap::IsVertexEnabled(layer, gridX, gridZ))
    {
        return false;
    }

    // adjacentOffsets[4][2]を用意する。
    const int adjacentOffsets[4][2] =
    {
        { -1, -1 },
        {  0, -1 },
        { -1,  0 },
        {  0,  0 }
    };

    // offsetIndexが4未満の範囲を順に処理する。
    for (int offsetIndex = 0; offsetIndex < 4; ++offsetIndex)
    {
        // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
        const int cellX = gridX + adjacentOffsets[offsetIndex][0];
        // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
        const int cellZ = gridZ + adjacentOffsets[offsetIndex][1];

        if (cellX < 0 || cellZ < 0 || cellX >= layer.gridWidth - 1 || cellZ >= layer.gridHeight - 1)
        {
            continue;
        }

        // 条件 (!IsCellRemoved(layer, cellX, cellZ)) を確認する。
        if (!IsCellRemoved(layer, cellX, cellZ))
        {
            return false;
        }
    }

    // trueを返す。
    return true;
}

// Apply the current marquee rectangle to terrain multi-selection.
// Marquee_Selectionを反映する。
void SceneNarakuEditor::ApplyMarqueeSelection()
{
    EDITOR_PROFILE_FUNCTION();
    ClearMultiSelection();

    // 条件 (m_selectedLayer < 0 || m_selectedLayer >= ToInt(m_mapData.terrainLayers.size())) を確認する。
    if (m_selectedLayer < 0 || m_selectedLayer >= ToInt(m_mapData.terrainLayers.size()))
    {
        return;
    }

    // 最小 Xを用意する。
    // minX は 最小 X座標を保持し、条件を満たすか判定するために使う。
    const int minX = std::min(m_marqueeStart.x, m_marqueeEnd.x);
    // maxX は 最大 X座標を保持し、条件を満たすか判定するために使う。
    const int maxX = std::max(m_marqueeStart.x, m_marqueeEnd.x);
    // minY は 最小 Y座標を保持し、条件を満たすか判定するために使う。
    const int minY = std::min(m_marqueeStart.y, m_marqueeEnd.y);
    // maxY は 最大 Y座標を保持し、条件を満たすか判定するために使う。
    const int maxY = std::max(m_marqueeStart.y, m_marqueeEnd.y);
    const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedLayer];

    // 条件 (m_terrainEditTarget == TerrainEditTarget::Vertex) を確認する。
    if (m_terrainEditTarget == TerrainEditTarget::Vertex)
    {
        // gridZがlayer.gridHeight未満の範囲を順に処理する。各回で 選択済み 頂点を加える。
        for (int gridZ = 0; gridZ < layer.gridHeight; ++gridZ)
        {
            // gridXがlayer.gridWidth未満の範囲を順に処理する。各回で 選択済み 頂点を加える。
            for (int gridX = 0; gridX < layer.gridWidth; ++gridX)
            {
                // screen は screenを保持し、条件を満たすか判定するために使う。
                XMFLOAT2 screen = {};

                if (!ProjectWorldToScreen(GetVertexWorldPosition(layer, gridX, gridZ), screen))
                {
                    continue;
                }

                if (screen.x >= minX && screen.x <= maxX && screen.y >= minY && screen.y <= maxY)
                {
                    AddSelectedVertex(m_selectedLayer, gridX, gridZ);
                }
            }
        }

        // 条件 (!m_multiSelectedVertices.empty()) を確認する。
        if (!m_multiSelectedVertices.empty())
        {
            m_selectedVertex = m_multiSelectedVertices.front();
            m_selectedCell = { m_selectedVertex.layerIndex, ClampValue(m_selectedVertex.gridX, 0, std::max(0, layer.gridWidth - 2)), ClampValue(m_selectedVertex.gridZ, 0, std::max(0, layer.gridHeight - 2)) };
        }
    }
    else
    {
        // cellZがlayer.gridHeight - 1未満の範囲を順に処理する。各回で 選択済み セルを加える。
        for (int cellZ = 0; cellZ < layer.gridHeight - 1; ++cellZ)
        {
            // cellXがlayer.gridWidth - 1未満の範囲を順に処理する。各回で 選択済み セルを加える。
            for (int cellX = 0; cellX < layer.gridWidth - 1; ++cellX)
            {
                // p00 は GetVertexWorldPosition から取得した p00。後続の計算や参照に使う。
                const XMFLOAT3 p00 = GetVertexWorldPosition(layer, cellX, cellZ);
                // p10 は GetVertexWorldPosition から取得した p10。後続の計算や参照に使う。
                const XMFLOAT3 p10 = GetVertexWorldPosition(layer, cellX + 1, cellZ);
                // p01 は GetVertexWorldPosition から取得した p01。後続の計算や参照に使う。
                const XMFLOAT3 p01 = GetVertexWorldPosition(layer, cellX, cellZ + 1);
                // p11 は GetVertexWorldPosition から取得した p11。後続の計算や参照に使う。
                const XMFLOAT3 p11 = GetVertexWorldPosition(layer, cellX + 1, cellZ + 1);
                // center は 中心を保持し、条件を満たすか判定するために使う。
                const XMFLOAT3 center(
                    (p00.x + p10.x + p01.x + p11.x) * 0.25f,
                    (p00.y + p10.y + p01.y + p11.y) * 0.25f,
                    (p00.z + p10.z + p01.z + p11.z) * 0.25f);
                // screen は screenを保持し、条件を満たすか判定するために使う。
                XMFLOAT2 screen = {};

                if (!ProjectWorldToScreen(center, screen))
                {
                    continue;
                }

                if (screen.x >= minX && screen.x <= maxX && screen.y >= minY && screen.y <= maxY)
                {
                    AddSelectedCell(m_selectedLayer, cellX, cellZ);
                }
            }
        }

        // 条件 (!m_multiSelectedCells.empty()) を確認する。
        if (!m_multiSelectedCells.empty())
        {
            m_selectedCell = m_multiSelectedCells.front();
            m_selectedVertex = { m_selectedCell.layerIndex, m_selectedCell.cellX, m_selectedCell.cellZ };
        }
    }

    // 条件 (m_autoFocusSelection) を確認する。
    if (m_autoFocusSelection)
    {
        FocusSelection();
    }
}

// Snap an editable XZ point to the selected layer grid.
// Snap To 地点を反映する。
void SceneNarakuEditor::ApplySnapToPoint(NarakuMap::Vec2& pointXZ, int layerId, bool snapToCellCenter) const
{
    EDITOR_PROFILE_FUNCTION();
    // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
    const int layerIndex = FindLayerIndexById(layerId);

    if (layerIndex < 0 || layerIndex >= ToInt(m_mapData.terrainLayers.size()))
    {
        return;
    }

    // & layerを用意する。
    const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[layerIndex];
    // originX は 原点 X座標を保持し、round に渡すときに使う。
    const float originX = layer.center.x - (static_cast<float>(layer.gridWidth - 1) * layer.cellSize * 0.5f);
    // originZ は 原点 Z座標を保持し、round に渡すときに使う。
    const float originZ = layer.center.z - (static_cast<float>(layer.gridHeight - 1) * layer.cellSize * 0.5f);
    // offset は オフセットを保持し、round に渡すときに使う。
    const float offset = snapToCellCenter ? (layer.cellSize * 0.5f) : 0.0f;
    // snappedX は snapped X座標を保持し、関連する処理で状態や値を参照するために使う。
    const float snappedX = std::round((pointXZ.x - originX - offset) / layer.cellSize) * layer.cellSize + originX + offset;
    // snappedZ は snapped Z座標を保持し、関連する処理で状態や値を参照するために使う。
    const float snappedZ = std::round((pointXZ.z - originZ - offset) / layer.cellSize) * layer.cellSize + originZ + offset;
    pointXZ.x = snappedX;
    pointXZ.z = snappedZ;
}

// Project the mouse cursor onto a layer-aligned horizontal plane.
// ProjectMouseToLayerPlane の条件を判定して結果を返す。
bool SceneNarakuEditor::ProjectMouseToLayerPlane(POINT mousePos, float layerDepth, NarakuMap::Vec2& outPointXZ) const
{
    EDITOR_PROFILE_FUNCTION();
    // viewportSize は GetEditorViewportSize から取得した viewport サイズ。XMVector3Unproject に渡すときに使う。
    const DirectX::XMFLOAT2 viewportSize = GetEditorViewportSize();
    // view は XMLoadFloat4x4 から取得した ビュー。XMVector3Unproject に渡すときに使う。
    const XMMATRIX view = XMLoadFloat4x4(&m_viewMatrix);
    // projection は XMLoadFloat4x4 から取得した projection。XMVector3Unproject に渡すときに使う。
    const XMMATRIX projection = XMLoadFloat4x4(&m_projectionMatrix);
    // world は XMMatrixIdentity から取得した world。XMVector3Unproject に渡すときに使う。
    const XMMATRIX world = XMMatrixIdentity();

    // near 地点を用意する。
    // nearPoint は XMVector3Unproject から取得した near 地点。XMVectorGetY に渡すときに使う。
    const XMVECTOR nearPoint = XMVector3Unproject(
        XMVectorSet(static_cast<float>(mousePos.x), static_cast<float>(mousePos.y), 0.0f, 1.0f),
        0.0f,
        0.0f,
        viewportSize.x,
        viewportSize.y,
        0.0f,
        1.0f,
        projection,
        view,
        world);

    // far 地点を用意する。
    // farPoint は XMVector3Unproject から取得した far 地点。後続の計算や参照に使う。
    const XMVECTOR farPoint = XMVector3Unproject(
        XMVectorSet(static_cast<float>(mousePos.x), static_cast<float>(mousePos.y), 1.0f, 1.0f),
        0.0f,
        0.0f,
        viewportSize.x,
        viewportSize.y,
        0.0f,
        1.0f,
        projection,
        view,
        world);

    // directionを用意する。
    // direction は 方向を保持し、XMVectorGetY に渡すときに使う。
    const XMVECTOR direction = farPoint - nearPoint;
    // directionY は XMVectorGetY から取得した 方向 Y座標。後続処理を続けられるか判定するために使う。
    const float directionY = XMVectorGetY(direction);

    if (std::fabs(directionY) < 0.0001f)
    {
        return false;
    }

    // planeYを用意する。
    // planeY は ToWorldY から取得した plane Y座標。後続の計算や参照に使う。
    const float planeY = ToWorldY(layerDepth, 0.0f);
    // t は tを保持し、条件を満たすか判定するために使う。
    const float t = (planeY - XMVectorGetY(nearPoint)) / directionY;

    if (t < 0.0f)
    {
        return false;
    }

    // 命中 地点を用意する。
    // hitPoint は 命中 地点を保持し、XMVectorGetX に渡すときに使う。
    const XMVECTOR hitPoint = nearPoint + direction * t;
    outPointXZ.x = XMVectorGetX(hitPoint);
    outPointXZ.z = XMVectorGetZ(hitPoint);
    return true;
}

// Move an XZ point by projecting the cursor onto the chosen layer plane.
// エディタ PROFILE FUNCTIONを処理する。地点 XZを更新する。
void SceneNarakuEditor::DragPointOnLayerPlane(NarakuMap::Vec2& pointXZ, int layerId)
{
    EDITOR_PROFILE_FUNCTION();
    // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
    const int layerIndex = FindLayerIndexById(layerId);

    if (layerIndex < 0 || layerIndex >= ToInt(m_mapData.terrainLayers.size()))
    {
        return;
    }

    // projected 地点を用意する。
    // projectedPoint は projected 地点を保持し、条件を満たすか判定するために使う。
    NarakuMap::Vec2 projectedPoint = {};

    if (!ProjectMouseToLayerPlane(GetMousePosition(), m_mapData.terrainLayers[layerIndex].layerDepth, projectedPoint))
    {
        return;
    }

    // 地点 XZを更新する。
    pointXZ = projectedPoint;

    if (m_enablePositionSnap)
    {
        ApplySnapToPoint(pointXZ, layerId, m_snapToCellCenter);
    }
}

// Project a world-space point into screen coordinates.
// ProjectWorldToScreen の条件を判定して結果を返す。
bool SceneNarakuEditor::ProjectWorldToScreen(const DirectX::XMFLOAT3& worldPos, DirectX::XMFLOAT2& outScreen) const
{
    EDITOR_PROFILE_FUNCTION();

    // ビューを用意する。
    // view は XMLoadFloat4x4 から取得した ビュー。XMVector3TransformCoord に渡すときに使う。
    const XMMATRIX view = XMLoadFloat4x4(&m_viewMatrix);
    // projection は XMLoadFloat4x4 から取得した projection。XMVector3TransformCoord に渡すときに使う。
    const XMMATRIX projection = XMLoadFloat4x4(&m_projectionMatrix);
    // clip は XMVector3TransformCoord から取得した clip。XMStoreFloat3 に渡すときに使う。
    XMVECTOR clip = XMVector3TransformCoord(XMVectorSet(worldPos.x, worldPos.y, worldPos.z, 1.0f), view * projection);
    // ndc は ndcを保持し、条件を満たすか判定するために使う。
    XMFLOAT3 ndc = {};
    XMStoreFloat3(&ndc, clip);

    // 条件 (ndc.z < 0.0f || ndc.z > 1.0f) を確認する。
    if (ndc.z < 0.0f || ndc.z > 1.0f)
    {
        return false;
    }

    // viewport サイズを用意する。
    // viewportSize は GetEditorViewportSize から取得した viewport サイズ。後続の計算や参照に使う。
    const DirectX::XMFLOAT2 viewportSize = GetEditorViewportSize();
    outScreen.x = (ndc.x * 0.5f + 0.5f) * viewportSize.x;
    outScreen.y = (-ndc.y * 0.5f + 0.5f) * viewportSize.y;
    return true;
}

// Pick the nearest visible terrain vertex in screen space.
// PickTerrainVertex の条件を判定して結果を返す。
bool SceneNarakuEditor::PickTerrainVertex(POINT mousePos, int& outGridX, int& outGridZ) const
{
    EDITOR_PROFILE_FUNCTION();

    // 条件 (m_selectedLayer < 0 || m_selectedLayer >= ToInt(m_mapData.terrainLayers.size())) を確認する。
    if (m_selectedLayer < 0 || m_selectedLayer >= ToInt(m_mapData.terrainLayers.size()))
    {
        return false;
    }

    // & layerを用意する。
    const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedLayer];
    // bestDistance は best 距離を保持し、条件を満たすか判定するために使う。
    float bestDistance = kPickThresholdPx;
    // found は foundのフラグ。判定結果として呼び出し元に返す。
    bool found = false;

    // gridZがlayer.gridHeight未満の範囲を順に処理する。各回で best 距離を更新する。outGridXを更新する。
    // gridZ は grid Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int gridZ = 0; gridZ < layer.gridHeight; ++gridZ)
    {
        // gridXがlayer.gridWidth未満の範囲を順に処理する。各回で best 距離を更新する。outGridXを更新する。
        // gridX は grid X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int gridX = 0; gridX < layer.gridWidth; ++gridX)
        {
            if (!NarakuMap::IsVertexEnabled(layer, gridX, gridZ))
            {
                continue;
            }

            // screenを用意する。
            // screen は screenを保持し、条件を満たすか判定するために使う。
            XMFLOAT2 screen = {};

            if (!ProjectWorldToScreen(GetVertexWorldPosition(layer, gridX, gridZ), screen))
            {
                continue;
            }

            // dxを用意する。
            // dx は dxを保持し、Length2D に渡すときに使う。
            const float dx = static_cast<float>(mousePos.x) - screen.x;
            // dy は dyを保持し、Length2D に渡すときに使う。
            const float dy = static_cast<float>(mousePos.y) - screen.y;
            // distance は Length2D から取得した 距離。後続処理を続けられるか判定するために使う。
            const float distance = Length2D(dx, dy);

            if (distance < bestDistance)
            {
                bestDistance = distance;
                outGridX = gridX;
                outGridZ = gridZ;
                found = true;
            }
        }
    }

    // foundを返す。
    return found;
}

// Pick the nearest visible terrain cell center in screen space.
// PickTerrainCell の条件を判定して結果を返す。
bool SceneNarakuEditor::PickTerrainCell(POINT mousePos, int& outCellX, int& outCellZ) const
{
    EDITOR_PROFILE_FUNCTION();

    if (m_selectedLayer < 0 || m_selectedLayer >= ToInt(m_mapData.terrainLayers.size()))
    {
        return false;
    }

    // & layerを用意する。
    const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedLayer];

    if (layer.gridWidth < 2 || layer.gridHeight < 2)
    {
        return false;
    }

    // best 距離を用意する。
    // bestDistance は best 距離を保持し、条件を満たすか判定するために使う。
    float bestDistance = kPickThresholdPx * 1.5f;
    // found は foundのフラグ。判定結果として呼び出し元に返す。
    bool found = false;

    // cellZがlayer.gridHeight - 1未満の範囲を順に処理する。各回で best 距離を更新する。out セル Xを更新する。
    // cellZ は セル Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int cellZ = 0; cellZ < layer.gridHeight - 1; ++cellZ)
    {
        // cellXがlayer.gridWidth - 1未満の範囲を順に処理する。各回で best 距離を更新する。out セル Xを更新する。
        // cellX は セル X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int cellX = 0; cellX < layer.gridWidth - 1; ++cellX)
        {
            // p00 は GetVertexWorldPosition から取得した p00。後続の計算や参照に使う。
            const XMFLOAT3 p00 = GetVertexWorldPosition(layer, cellX, cellZ);
            // p10 は GetVertexWorldPosition から取得した p10。後続の計算や参照に使う。
            const XMFLOAT3 p10 = GetVertexWorldPosition(layer, cellX + 1, cellZ);
            // p01 は GetVertexWorldPosition から取得した p01。後続の計算や参照に使う。
            const XMFLOAT3 p01 = GetVertexWorldPosition(layer, cellX, cellZ + 1);
            // p11 は GetVertexWorldPosition から取得した p11。後続の計算や参照に使う。
            const XMFLOAT3 p11 = GetVertexWorldPosition(layer, cellX + 1, cellZ + 1);
            // center は 中心を保持し、条件を満たすか判定するために使う。
            const XMFLOAT3 center(
                (p00.x + p10.x + p01.x + p11.x) * 0.25f,
                (p00.y + p10.y + p01.y + p11.y) * 0.25f,
                (p00.z + p10.z + p01.z + p11.z) * 0.25f);

            // screenを用意する。
            // screen は screenを保持し、条件を満たすか判定するために使う。
            XMFLOAT2 screen = {};

            if (!ProjectWorldToScreen(center, screen))
            {
                continue;
            }

            // dxを用意する。
            // dx は dxを保持し、Length2D に渡すときに使う。
            const float dx = static_cast<float>(mousePos.x) - screen.x;
            // dy は dyを保持し、Length2D に渡すときに使う。
            const float dy = static_cast<float>(mousePos.y) - screen.y;
            // distance は Length2D から取得した 距離。後続処理を続けられるか判定するために使う。
            const float distance = Length2D(dx, dy);

            if (distance < bestDistance)
            {
                bestDistance = distance;
                outCellX = cellX;
                outCellZ = cellZ;
                found = true;
            }
        }
    }

    // foundを返す。
    return found;
}

// Pick the nearest rope handle in screen space.
// エディタ PROFILE FUNCTIONを処理する。best 距離を更新する。
int SceneNarakuEditor::PickRope(POINT mousePos) const
{
    EDITOR_PROFILE_FUNCTION();

    // best 距離を用意する。
    // bestDistance は best 距離を保持し、条件を満たすか判定するために使う。
    float bestDistance = kPickThresholdPx;
    // bestIndex は best インデックスを保持し、一覧から対象を特定するために使う。
    int bestIndex = -1;

    // iがToInt(m_mapData.ropes.size())未満の範囲を順に処理する。各回で best 距離を更新する。best インデックスを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int i = 0; i < ToInt(m_mapData.ropes.size()); ++i)
    {
        const NarakuMap::RopePoint& rope = m_mapData.ropes[i];
        // topIndex は top インデックスを保持し、配列や一覧の参照位置を指定する。
        const int topIndex = FindLayerIndexById(rope.topLayerId);
        // bottomIndex は bottom インデックスを保持し、配列や一覧の参照位置を指定する。
        const int bottomIndex = FindLayerIndexById(rope.bottomLayerId);

        if (topIndex < 0 || bottomIndex < 0)
        {
            continue;
        }

        // focus 深度を用意する。
        // focusDepth は focus 深度を保持し、ToWorldY に渡すときに使う。
        const float focusDepth = (m_mapData.terrainLayers[topIndex].layerDepth + m_mapData.terrainLayers[bottomIndex].layerDepth) * 0.5f;
        // screen は screenを保持し、条件を満たすか判定するために使う。
        XMFLOAT2 screen = {};
        // focusPos は focus 位置を保持し、条件を満たすか判定するために使う。
        const XMFLOAT3 focusPos(
            (rope.topXZ.x + rope.bottomXZ.x) * 0.5f,
            ToWorldY(focusDepth, 0.8f),
            (rope.topXZ.z + rope.bottomXZ.z) * 0.5f);
        if (!ProjectWorldToScreen(focusPos, screen))
        {
            continue;
        }

        // dxを用意する。
        // dx は dxを保持し、Length2D に渡すときに使う。
        const float dx = static_cast<float>(mousePos.x) - screen.x;
        // dy は dyを保持し、Length2D に渡すときに使う。
        const float dy = static_cast<float>(mousePos.y) - screen.y;
        // distance は Length2D から取得した 距離。後続処理を続けられるか判定するために使う。
        const float distance = Length2D(dx, dy);

        if (distance < bestDistance)
        {
            bestDistance = distance;
            bestIndex = i;
        }
    }

    return bestIndex;
}

// Pick the nearest mining point marker in screen space.
// エディタ PROFILE FUNCTIONを処理する。best 距離を更新する。
int SceneNarakuEditor::PickMiningPoint(POINT mousePos) const
{
    EDITOR_PROFILE_FUNCTION();

    // best 距離を用意する。
    // bestDistance は best 距離を保持し、条件を満たすか判定するために使う。
    float bestDistance = kPickThresholdPx;
    // bestIndex は best インデックスを保持し、一覧から対象を特定するために使う。
    int bestIndex = -1;

    // iがToInt(m_mapData.miningPoints.size())未満の範囲を順に処理する。各回で best 距離を更新する。best インデックスを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int i = 0; i < ToInt(m_mapData.miningPoints.size()); ++i)
    {
        const NarakuMap::MiningPoint& point = m_mapData.miningPoints[i];
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = FindLayerIndexById(point.layerId);

        if (layerIndex < 0)
        {
            continue;
        }

        // screenを用意する。
        // screen は screenを保持し、条件を満たすか判定するために使う。
        XMFLOAT2 screen = {};
        // focusPos は focus 位置を保持し、条件を満たすか判定するために使う。
        const XMFLOAT3 focusPos(point.xz.x, ToWorldY(m_mapData.terrainLayers[layerIndex].layerDepth, 0.4f), point.xz.z);

        if (!ProjectWorldToScreen(focusPos, screen))
        {
            continue;
        }

        // dxを用意する。
        // dx は dxを保持し、Length2D に渡すときに使う。
        const float dx = static_cast<float>(mousePos.x) - screen.x;
        // dy は dyを保持し、Length2D に渡すときに使う。
        const float dy = static_cast<float>(mousePos.y) - screen.y;
        // distance は Length2D から取得した 距離。後続処理を続けられるか判定するために使う。
        const float distance = Length2D(dx, dy);

        if (distance < bestDistance)
        {
            bestDistance = distance;
            bestIndex = i;
        }
    }

    return bestIndex;
}

// Test whether the cursor is near the selected vertex handle.
// Mouse Near 選択済み 頂点 Handleに該当するか判定する。
bool SceneNarakuEditor::IsMouseNearSelectedVertexHandle(POINT mousePos) const
{
    EDITOR_PROFILE_FUNCTION();

    // 条件 (m_selectedVertex.layerIndex < 0 || m_selectedVertex.layerIndex >= ToInt(m_mapData など を確認する。
    if (m_selectedVertex.layerIndex < 0 ||
        m_selectedVertex.layerIndex >= ToInt(m_mapData.terrainLayers.size()))
    {
        return false;
    }

    // & layerを用意する。
    const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedVertex.layerIndex];
    // vertex は GetVertexWorldPosition から取得した 頂点。後続の計算や参照に使う。
    const XMFLOAT3 vertex = GetVertexWorldPosition(layer, m_selectedVertex.gridX, m_selectedVertex.gridZ);
    // handle は handleを保持し、条件を満たすか判定するために使う。
    const XMFLOAT3 handle = { vertex.x, vertex.y + 2.0f, vertex.z };
    // screen は screenを保持し、条件を満たすか判定するために使う。
    XMFLOAT2 screen = {};

    if (!ProjectWorldToScreen(handle, screen))
    {
        return false;
    }

    // dxを用意する。
    // dx は dxを保持し、処理結果として呼び出し元へ返す。
    const float dx = static_cast<float>(mousePos.x) - screen.x;
    // dy は dyを保持し、処理結果として呼び出し元へ返す。
    const float dy = static_cast<float>(mousePos.y) - screen.y;
    return Length2D(dx, dy) <= kPickThresholdPx;
}

// Test whether the cursor is near the selected face handle.
// Mouse Near 選択済み セル Handleに該当するか判定する。
bool SceneNarakuEditor::IsMouseNearSelectedCellHandle(POINT mousePos) const
{
    EDITOR_PROFILE_FUNCTION();

    if (m_selectedCell.layerIndex < 0 ||
        m_selectedCell.layerIndex >= ToInt(m_mapData.terrainLayers.size()))
    {
        return false;
    }

    // & layerを用意する。
    const NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedCell.layerIndex];

    if (layer.gridWidth < 2 || layer.gridHeight < 2)
    {
        return false;
    }

    // セル Xを用意する。
    // cellX は セル X座標を保持し、GetSelectedCellCoords に渡すときに使う。
    int cellX = 0;
    // cellZ は セル Z座標を保持し、GetSelectedCellCoords に渡すときに使う。
    int cellZ = 0;
    GetSelectedCellCoords(layer, cellX, cellZ);
    // p00 は GetVertexWorldPosition から取得した p00。後続の計算や参照に使う。
    const XMFLOAT3 p00 = GetVertexWorldPosition(layer, cellX, cellZ);
    // p10 は GetVertexWorldPosition から取得した p10。後続の計算や参照に使う。
    const XMFLOAT3 p10 = GetVertexWorldPosition(layer, cellX + 1, cellZ);
    // p01 は GetVertexWorldPosition から取得した p01。後続の計算や参照に使う。
    const XMFLOAT3 p01 = GetVertexWorldPosition(layer, cellX, cellZ + 1);
    // p11 は GetVertexWorldPosition から取得した p11。後続の計算や参照に使う。
    const XMFLOAT3 p11 = GetVertexWorldPosition(layer, cellX + 1, cellZ + 1);
    // handle は handleを保持し、条件を満たすか判定するために使う。
    const XMFLOAT3 handle(
        (p00.x + p10.x + p01.x + p11.x) * 0.25f,
        (p00.y + p10.y + p01.y + p11.y) * 0.25f + 2.0f,
        (p00.z + p10.z + p01.z + p11.z) * 0.25f);

    // screenを用意する。
    // screen は screenを保持し、条件を満たすか判定するために使う。
    XMFLOAT2 screen = {};

    if (!ProjectWorldToScreen(handle, screen))
    {
        return false;
    }

    // dxを用意する。
    // dx は dxを保持し、処理結果として呼び出し元へ返す。
    const float dx = static_cast<float>(mousePos.x) - screen.x;
    // dy は dyを保持し、処理結果として呼び出し元へ返す。
    const float dy = static_cast<float>(mousePos.y) - screen.y;
    return Length2D(dx, dy) <= kPickThresholdPx;
}

// Return the depth currently used to drive foreground fading.
// Focus 深度を取得する。
float SceneNarakuEditor::GetFocusDepth() const
{
    EDITOR_PROFILE_FUNCTION();

    // 条件 (m_editMode == EditMode::Terrain && m_selectedLayer >= 0 && m_selectedLayer < ToIn など を確認する。
    if (m_editMode == EditMode::Terrain &&
        m_selectedLayer >= 0 &&
        m_selectedLayer < ToInt(m_mapData.terrainLayers.size()))
    {
        return m_mapData.terrainLayers[m_selectedLayer].layerDepth;
    }

    // 条件 (m_editMode == EditMode::Rope && m_selectedRope >= 0 && m_selectedRope < ToInt(m_m など を確認する。
    if (m_editMode == EditMode::Rope &&
        m_selectedRope >= 0 &&
        m_selectedRope < ToInt(m_mapData.ropes.size()))
    {
        // bottomIndex は bottom インデックスを保持し、配列や一覧の参照位置を指定する。
        const int bottomIndex = FindLayerIndexById(m_mapData.ropes[m_selectedRope].bottomLayerId);

        if (bottomIndex >= 0)
        {
            return m_mapData.terrainLayers[bottomIndex].layerDepth;
        }
    }

    // 条件 (m_editMode == EditMode::MiningPoint && m_selectedMiningPoint >= 0 && m_selectedMi など を確認する。
    if (m_editMode == EditMode::MiningPoint &&
        m_selectedMiningPoint >= 0 &&
        m_selectedMiningPoint < ToInt(m_mapData.miningPoints.size()))
    {
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = FindLayerIndexById(m_mapData.miningPoints[m_selectedMiningPoint].layerId);

        if (layerIndex >= 0)
        {
            return m_mapData.terrainLayers[layerIndex].layerDepth;
        }
    }

    // m_mapData.terrainLayers.empty() ? 0.0f : m_mapData.terrainLayers.front().layerDepthを返す。
    return m_mapData.terrainLayers.empty() ? 0.0f : m_mapData.terrainLayers.front().layerDepth;
}

// Choose a display alpha for a layer based on the focus depth.
// レイヤー Alphaを取得する。
float SceneNarakuEditor::GetLayerAlpha(const NarakuMap::TerrainLayer& layer, int layerIndex) const
{
    EDITOR_PROFILE_FUNCTION();

    if (layerIndex == m_selectedLayer)
    {
        return (layer.layerDepth < GetFocusDepth()) ? m_frontLayerAlpha : 0.32f;
    }

    // inactive レイヤー Alphaを返す。
    return m_inactiveLayerAlpha;
}

// Return the UI label for a ground texture slot.
// Ground テクスチャ Labelを取得する。
const char* SceneNarakuEditor::GetGroundTextureLabel(int textureId) const
{
    EDITOR_PROFILE_FUNCTION();

    // kGroundTextureLabels[ClampValue(textureId, 0, 3)]を返す。
    return kGroundTextureLabels[ClampValue(textureId, 0, 3)];
}

// Return a temporary color tint for the preview floor.
// Ground テクスチャ Tintを取得する。
DirectX::XMFLOAT4 SceneNarakuEditor::GetGroundTextureTint(int textureId) const
{
    EDITOR_PROFILE_FUNCTION();

    // (ClampValue(textureId, 0, 3)) に応じて 1 と 2 と 3 と 既定値 などの処理を振り分ける。
    switch (ClampValue(textureId, 0, 3))
    {
    case 1: return { 0.44f, 0.31f, 0.18f, 0.32f };
    case 2: return { 0.36f, 0.40f, 0.46f, 0.32f };
    case 3: return { 0.26f, 0.42f, 0.35f, 0.32f };
    default: return { 0.23f, 0.48f, 0.28f, 0.32f };
    }
}

// Convert a UTF-16 string to UTF-8 for ImGui display.
// エディタ PROFILE FUNCTIONを処理する。WideCharToMultiByteを処理する。
std::string SceneNarakuEditor::WideToUtf8(const wchar_t* text) const
{
    EDITOR_PROFILE_FUNCTION();

    // 条件 (!text) を確認する。
    if (!text)
    {
        return {};
    }

    // requiredを用意する。
    // required は WideCharToMultiByte から取得した required。後続処理を続けられるか判定するために使う。
    const int required = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);

    if (required <= 1)
    {
        return {};
    }

    // 結果を用意する。
    // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
    std::string result(static_cast<size_t>(required), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, &result[0], required, nullptr, nullptr);
    result.pop_back();
    return result;
}

// Operation_Logを末尾に追加する。
void SceneNarakuEditor::AppendOperationLog(const std::string& message)
{
    EDITOR_PROFILE_FUNCTION();

    if (message.empty())
    {
        return;
    }

    // push_backを処理する。
    m_operationLogs.push_back(message);

    if (m_operationLogs.size() > 120)
    {
        m_operationLogs.erase(m_operationLogs.begin(), m_operationLogs.begin() + (m_operationLogs.size() - 120));
    }
}

// エディタ PROFILE FUNCTIONを処理する。m_validationDirtyを更新する。
void SceneNarakuEditor::InvalidateValidationCache()
{
    EDITOR_PROFILE_FUNCTION();
    m_validationDirty = true;
}

// Validation_Issues()を取得する。
const std::vector<NarakuMap::ValidationIssue>& SceneNarakuEditor::GetValidationIssues()
{
    EDITOR_PROFILE_FUNCTION();

    if (m_validationDirty)
    {
        m_cachedValidationIssues = NarakuMap::ValidateMapData(m_mapData);
        m_validationDirty = false;
    }

    return m_cachedValidationIssues;
}

// 描画 Detailed 床 プレビューを実行する条件か判定する。
bool SceneNarakuEditor::ShouldDrawDetailedFloorPreview(const NarakuMap::TerrainLayer& layer, int layerIndex) const
{
    EDITOR_PROFILE_FUNCTION();

    if (!m_showFloorPreview || !m_useDetailedFloorPreview)
    {
        return false;
    }

    // 条件 (layerIndex != m_selectedLayer) を確認する。
    if (layerIndex != m_selectedLayer)
    {
        return false;
    }

    // セル 件数を用意する。
    // cellCount は セル 件数を保持し、処理結果として呼び出し元へ返す。
    const int cellCount = std::max(0, layer.gridWidth - 1) * std::max(0, layer.gridHeight - 1);
    return cellCount <= m_detailedFloorPreviewCellLimit;
}

// Find the terrain layer index that matches a layer ID.
// レイヤー インデックス By IDを検索する。
int SceneNarakuEditor::FindLayerIndexById(int layerId) const
{
    EDITOR_PROFILE_FUNCTION();

    // iがToInt(m_mapData.terrainLayers.size())未満の範囲を順に処理する。
    for (int i = 0; i < ToInt(m_mapData.terrainLayers.size()); ++i)
    {
        if (m_mapData.terrainLayers[i].id == layerId)
        {
            return i;
        }
    }

    return -1;
}

// Create a default terrain layer for the editor.
// 選択済み レイヤー 地点を取得する。
NarakuMap::LayerPoint* SceneNarakuEditor::GetSelectedLayerPoint()
{
    EDITOR_PROFILE_FUNCTION();

    // (m_selectedLayerPoint) に応じて LayerPointSelectionTarget::PlayerStart と LayerPointSelectionTarget::ReturnPoint と 既定値 などの処理を振り分ける。
    switch (m_selectedLayerPoint)
    {
    case LayerPointSelectionTarget::PlayerStart:
        return &m_mapData.playerStartPoint;
    case LayerPointSelectionTarget::ReturnPoint:
        return &m_mapData.returnPoint;
    default:
        return nullptr;
    }
}

// 選択済み レイヤー 地点を取得する。
const NarakuMap::LayerPoint* SceneNarakuEditor::GetSelectedLayerPoint() const
{
    EDITOR_PROFILE_FUNCTION();

    // (m_selectedLayerPoint) に応じて LayerPointSelectionTarget::PlayerStart と LayerPointSelectionTarget::ReturnPoint と 既定値 などの処理を振り分ける。
    switch (m_selectedLayerPoint)
    {
    case LayerPointSelectionTarget::PlayerStart:
        return &m_mapData.playerStartPoint;
    case LayerPointSelectionTarget::ReturnPoint:
        return &m_mapData.returnPoint;
    default:
        return nullptr;
    }
}

// PickLayerPoint の条件を判定して結果を返す。
bool SceneNarakuEditor::PickLayerPoint(POINT mousePos, LayerPointSelectionTarget& outTarget) const
{
    EDITOR_PROFILE_FUNCTION();
    outTarget = LayerPointSelectionTarget::None;
    // bestDistance は best 距離を保持し、条件を満たすか判定するために使う。
    float bestDistance = kPickThresholdPx;

    // try 地点を用意する。
    // tryPoint は try 地点を保持し、関連する処理で状態や値を参照するために使う。
    auto tryPoint = [this, mousePos, &outTarget, &bestDistance](const NarakuMap::LayerPoint& point, LayerPointSelectionTarget target)
    {
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = FindLayerIndexById(point.layerId);

        if (layerIndex < 0 || layerIndex >= ToInt(m_mapData.terrainLayers.size()) || !m_mapData.terrainLayers[layerIndex].visible)
        {
            return;
        }

        // 深度を用意する。
        // depth は 深度を保持し、ToWorldY に渡すときに使う。
        const float depth = m_mapData.terrainLayers[layerIndex].layerDepth;
        // world は worldを保持し、条件を満たすか判定するために使う。
        const XMFLOAT3 world = { point.xz.x, ToWorldY(depth, 0.35f), point.xz.z };
        // screen は screenを保持し、条件を満たすか判定するために使う。
        XMFLOAT2 screen = {};

        if (!ProjectWorldToScreen(world, screen))
        {
            return;
        }

        // 距離を用意する。
        // distance は Length2D から取得した 距離。後続処理を続けられるか判定するために使う。
        const float distance = Length2D(screen.x - static_cast<float>(mousePos.x), screen.y - static_cast<float>(mousePos.y));

        if (distance <= bestDistance)
        {
            bestDistance = distance;
            outTarget = target;
        }
    };

    // try 地点を処理する。
    tryPoint(m_mapData.playerStartPoint, LayerPointSelectionTarget::PlayerStart);
    tryPoint(m_mapData.returnPoint, LayerPointSelectionTarget::ReturnPoint);
    return outTarget != LayerPointSelectionTarget::None;
}
// New レイヤーを作成する。
NarakuMap::TerrainLayer SceneNarakuEditor::CreateNewLayer() const
{
    EDITOR_PROFILE_FUNCTION();
    // layer は レイヤーを保持し、処理結果として呼び出し元へ返す。
    NarakuMap::TerrainLayer layer = {};
    layer.id = m_mapData.terrainLayers.empty() ? 0 : (m_mapData.terrainLayers.back().id + 1);
    layer.center = { 0.0f, 0.0f };
    layer.layerDepth = m_mapData.terrainLayers.empty() ? 0.0f : (m_mapData.terrainLayers.back().layerDepth + 4.0f);
    layer.gridWidth = 32;
    layer.gridHeight = 32;
    layer.cellSize = 1.0f;
    layer.groundTextureId = 0;
    layer.visible = true;
    layer.locked = false;
    NarakuMap::EnsureLayerHeights(layer);
    NarakuMap::EnsureLayerVertexEnabled(layer);
    NarakuMap::EnsureLayerCellAttributes(layer);
    return layer;
}

// Create a default rope that links the outermost layers.
// New ロープを作成する。
NarakuMap::RopePoint SceneNarakuEditor::CreateNewRope() const
{
    EDITOR_PROFILE_FUNCTION();

    // ロープを用意する。
    // rope は ロープを保持し、処理結果として呼び出し元へ返す。
    NarakuMap::RopePoint rope = {};
    rope.topXZ = { 0.0f, 0.0f };
    rope.bottomXZ = { 0.0f, 0.0f };

    if (!m_mapData.terrainLayers.empty())
    {
        rope.topLayerId = m_mapData.terrainLayers.front().id;
        rope.bottomLayerId = m_mapData.terrainLayers.back().id;
    }

    return rope;
}

// Create a default mining point on the selected layer.
// New 採掘 地点を作成する。
NarakuMap::MiningPoint SceneNarakuEditor::CreateNewMiningPoint() const
{
    EDITOR_PROFILE_FUNCTION();
    // point は 地点を保持し、処理結果として呼び出し元へ返す。
    NarakuMap::MiningPoint point = {};
    point.xz = { 0.0f, 0.0f };
    point.layerId = (m_selectedLayer >= 0 && m_selectedLayer < ToInt(m_mapData.terrainLayers.size()))
        ? m_mapData.terrainLayers[m_selectedLayer].id
        : 0;
    point.visualType = 0;
    point.discovered = false;
    point.enabled = true;
    point.respawnCandidate = false;
    point.relicName.clear();
    return point;
}



// Snapshotを生成する。
SceneNarakuEditor::EditorSnapshot SceneNarakuEditor::MakeSnapshot() const
{
    EDITOR_PROFILE_FUNCTION();
    // snapshot は snapshotを保持し、処理結果として呼び出し元へ返す。
    EditorSnapshot snapshot = {};
    snapshot.mapData = m_mapData;
    snapshot.editMode = m_editMode;
    snapshot.terrainEditTarget = m_terrainEditTarget;
    snapshot.selectedLayer = m_selectedLayer;
    snapshot.selectedRope = m_selectedRope;
    snapshot.selectedMiningPoint = m_selectedMiningPoint;
    snapshot.selectedLayerPoint = m_selectedLayerPoint;
    snapshot.selectedVertex = m_selectedVertex;
    snapshot.selectedCell = m_selectedCell;
    snapshot.multiSelectedVertices = m_multiSelectedVertices;
    snapshot.multiSelectedCells = m_multiSelectedCells;
    snapshot.multiSelectedRopes = m_multiSelectedRopes;
    snapshot.multiSelectedMiningPoints = m_multiSelectedMiningPoints;
    return snapshot;
}

// エディタ PROFILE FUNCTIONを処理する。マップ データを更新する。
void SceneNarakuEditor::RestoreSnapshot(const EditorSnapshot& snapshot)
{
    EDITOR_PROFILE_FUNCTION();
    m_mapData = snapshot.mapData;
    m_editMode = snapshot.editMode;
    m_terrainEditTarget = snapshot.terrainEditTarget;
    m_selectedLayer = snapshot.selectedLayer;
    m_selectedRope = snapshot.selectedRope;
    m_selectedMiningPoint = snapshot.selectedMiningPoint;
    m_selectedLayerPoint = snapshot.selectedLayerPoint;
    m_selectedVertex = snapshot.selectedVertex;
    m_selectedCell = snapshot.selectedCell;
    m_multiSelectedVertices = snapshot.multiSelectedVertices;
    m_multiSelectedCells = snapshot.multiSelectedCells;
    m_multiSelectedRopes = snapshot.multiSelectedRopes;
    m_multiSelectedMiningPoints = snapshot.multiSelectedMiningPoints;
    m_draggingVertexHeight = false;
    m_draggingCellHeight = false;
    m_draggingRopePosition = false;
    m_draggingMiningPointPosition = false;
    m_draggingLayerPointPosition = false;
    m_armLayerPointPlacement = false;
    EnsureSelectionValid();
    FocusSelection();
}

// Undo_Snapshotを積む。
void SceneNarakuEditor::PushUndoSnapshot()
{
    EDITOR_PROFILE_FUNCTION();
    m_undoStack.push_back(MakeSnapshot());

    if (m_undoStack.size() > 64)
    {
        m_undoStack.erase(m_undoStack.begin());
    }

    m_redoStack.clear();
    InvalidateValidationCache();
}

// Undo の条件を判定して結果を返す。
bool SceneNarakuEditor::Undo()
{
    EDITOR_PROFILE_FUNCTION();

    if (m_undoStack.empty())
    {
        return false;
    }

    // push_backを処理する。
    m_redoStack.push_back(MakeSnapshot());
    // snapshot は back から取得した snapshot。RestoreSnapshot に渡すときに使う。
    const EditorSnapshot snapshot = m_undoStack.back();
    m_undoStack.pop_back();
    RestoreSnapshot(snapshot);
    InvalidateValidationCache();
    m_lastIoMessage = u8"Undo を実行しました";
    AppendOperationLog(m_lastIoMessage);
    return true;
}

// Redo の条件を判定して結果を返す。
bool SceneNarakuEditor::Redo()
{
    EDITOR_PROFILE_FUNCTION();

    if (m_redoStack.empty())
    {
        return false;
    }

    // push_backを処理する。
    m_undoStack.push_back(MakeSnapshot());
    // snapshot は back から取得した snapshot。RestoreSnapshot に渡すときに使う。
    const EditorSnapshot snapshot = m_redoStack.back();
    m_redoStack.pop_back();
    RestoreSnapshot(snapshot);
    InvalidateValidationCache();
    m_lastIoMessage = u8"Redo を実行しました";
    AppendOperationLog(m_lastIoMessage);
    return true;
}

// 選択済み 地形 Cellsを削除する。
bool SceneNarakuEditor::DeleteSelectedTerrainCells()
{
    EDITOR_PROFILE_FUNCTION();

    if (m_selectedLayer < 0 || m_selectedLayer >= ToInt(m_mapData.terrainLayers.size()))
    {
        return false;
    }

    // & layerを用意する。
    NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedLayer];

    if (layer.locked)
    {
        m_lastIoMessage = u8"編集ロック中のレイヤーではセル削除できません。";
        return false;
    }

    // removingCellsを用意する。
    // removingCells は removingCellsを保持し、条件を満たすか判定するために使う。
    std::vector<CellSelection> removingCells = m_multiSelectedCells;

    if (removingCells.empty())
    {
        removingCells.push_back({ m_selectedLayer, m_selectedCell.cellX, m_selectedCell.cellZ });
    }

    // pendingCellsを用意する。
    // pendingCells は pendingCellsを保持し、条件を満たすか判定するために使う。
    std::vector<CellSelection> pendingCells = removingCells;
    // resolvedCells は resolvedCellsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
    std::vector<CellSelection> resolvedCells;
    auto isResolved = [&resolvedCells](int cellX, int cellZ) -> bool
    {
        // resolvedCellsの要素数分を順に処理する。
        for (const CellSelection& selection : resolvedCells)
        {
            if (selection.cellX == cellX && selection.cellZ == cellZ)
            {
                return true;
            }
        }

        return false;
    };

    // 条件 (!pendingCells.empty()) を満たす間繰り返す。各回で push_backを処理する。itを更新する。
    while (!pendingCells.empty())
    {
        // removedAnyCell は removed Any セルのフラグ。条件分岐の切り替えに使う。
        bool removedAnyCell = false;

        // 継続条件 it != pendingCells.end() を満たす間繰り返す。各回で push_backを処理する。itを更新する。
        // it は itを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (auto it = pendingCells.begin(); it != pendingCells.end();)
        {
            // isOuterBorder は isOuterBorderのフラグ。条件分岐の切り替えに使う。
            const bool isOuterBorder =
                it->cellX == 0 ||
                it->cellZ == 0 ||
                it->cellX == layer.gridWidth - 2 ||
                it->cellZ == layer.gridHeight - 2;

            // touchesRemovedBoundaryを用意する。
            // touchesRemovedBoundary は touchesRemovedBoundaryのフラグ。条件分岐の切り替えに使う。
            const bool touchesRemovedBoundary =
                IsCellRemoved(layer, it->cellX - 1, it->cellZ) || isResolved(it->cellX - 1, it->cellZ) ||
                IsCellRemoved(layer, it->cellX + 1, it->cellZ) || isResolved(it->cellX + 1, it->cellZ) ||
                IsCellRemoved(layer, it->cellX, it->cellZ - 1) || isResolved(it->cellX, it->cellZ - 1) ||
                IsCellRemoved(layer, it->cellX, it->cellZ + 1) || isResolved(it->cellX, it->cellZ + 1);

            // 条件 (it->layerIndex != m_selectedLayer || IsCellRemoved(layer, it->cellX, it->cellZ) | など を確認する。
            if (it->layerIndex != m_selectedLayer || IsCellRemoved(layer, it->cellX, it->cellZ) || (!isOuterBorder && !touchesRemovedBoundary))
            {
                ++it;
                continue;
            }

            // push_backを処理する。
            resolvedCells.push_back(*it);
            it = pendingCells.erase(it);
            removedAnyCell = true;
        }

        // 条件 (!removedAnyCell) を確認する。
        if (!removedAnyCell)
        {
            m_lastIoMessage = u8"この面は削除できません。外周セルから連続する形でだけ削除できます。";
            return false;
        }
    }

    // resolvedCellsの要素数分を順に処理する。各回で セル Attribute フラグを設定する。
    for (const CellSelection& selection : resolvedCells)
    {
        // flags は GetCellAttributeFlags から取得した フラグ。SetCellAttributeFlags に渡すときに使う。
        const std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, selection.cellX, selection.cellZ);
        NarakuMap::SetCellAttributeFlags(layer, selection.cellX, selection.cellZ, flags | NarakuMap::CellAttributeRemoved);
    }

    // m_lastIoMessageを更新する。
    m_lastIoMessage = u8"選択面を削除しました。";
    AppendOperationLog(m_lastIoMessage);
    return true;
}

// 選択済み 地形 頂点一覧を削除する。
bool SceneNarakuEditor::DeleteSelectedTerrainVertices()
{
    EDITOR_PROFILE_FUNCTION();

    if (m_selectedLayer < 0 || m_selectedLayer >= ToInt(m_mapData.terrainLayers.size()))
    {
        return false;
    }

    // & layerを用意する。
    NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedLayer];

    if (layer.locked)
    {
        m_lastIoMessage = u8"編集ロック中のレイヤーでは頂点削除できません。";
        return false;
    }

    // removing 頂点一覧を用意する。
    // removingVertices は removing 頂点一覧を保持し、条件を満たすか判定するために使う。
    std::vector<VertexSelection> removingVertices = m_multiSelectedVertices;

    if (removingVertices.empty())
    {
        removingVertices.push_back(m_selectedVertex);
    }

    // removing 頂点一覧の要素数分を順に処理する。各回で m_lastIoMessageを更新する。
    for (const VertexSelection& selection : removingVertices)
    {
        if (selection.layerIndex != m_selectedLayer || !CanDeleteVertex(layer, selection.gridX, selection.gridZ))
        {
            m_lastIoMessage = u8"この頂点は削除できません。先に周囲の面を削除して孤立頂点にしてください。";
            return false;
        }
    }

    // removing 頂点一覧の要素数分を順に処理する。各回で 頂点 Enabledを設定する。
    for (const VertexSelection& selection : removingVertices)
    {
        NarakuMap::SetVertexEnabled(layer, selection.gridX, selection.gridZ, false);
    }

    // EnsureSelectionValidを処理する。
    EnsureSelectionValid();
    m_lastIoMessage = u8"孤立頂点を削除しました。";
    AppendOperationLog(m_lastIoMessage);
    return true;
}

// RestoreSelectedTerrainGeometry の条件を判定して結果を返す。
bool SceneNarakuEditor::RestoreSelectedTerrainGeometry()
{
    EDITOR_PROFILE_FUNCTION();

    if (m_selectedLayer < 0 || m_selectedLayer >= ToInt(m_mapData.terrainLayers.size()))
    {
        return false;
    }

    // 条件 (m_terrainEditTarget == TerrainEditTarget::Face) を確認する。
    if (m_terrainEditTarget == TerrainEditTarget::Face)
    {
        // restoredAnyCell は restored Any セルのフラグ。条件分岐の切り替えに使う。
        bool restoredAnyCell = false;
        // restoreCell は restore セルを保持し、関連する処理で状態や値を参照するために使う。
        auto restoreCell = [&restoredAnyCell](NarakuMap::TerrainLayer& targetLayer, int targetCellX, int targetCellZ)
        {
            // flags は GetCellAttributeFlags から取得した フラグ。後続処理を続けられるか判定するために使う。
            const std::uint32_t flags = NarakuMap::GetCellAttributeFlags(targetLayer, targetCellX, targetCellZ);

            if ((flags & NarakuMap::CellAttributeRemoved) == 0u)
            {
                return;
            }

            // セル Attribute フラグを設定する。
            NarakuMap::SetCellAttributeFlags(targetLayer, targetCellX, targetCellZ, flags & ~NarakuMap::CellAttributeRemoved);
            NarakuMap::SetVertexEnabled(targetLayer, targetCellX, targetCellZ, true);
            NarakuMap::SetVertexEnabled(targetLayer, targetCellX + 1, targetCellZ, true);
            NarakuMap::SetVertexEnabled(targetLayer, targetCellX, targetCellZ + 1, true);
            NarakuMap::SetVertexEnabled(targetLayer, targetCellX + 1, targetCellZ + 1, true);
            restoredAnyCell = true;
        };

        // 条件 (m_multiSelectedCells.empty()) を確認する。
        if (m_multiSelectedCells.empty())
        {
            restoreCell(m_mapData.terrainLayers[m_selectedLayer], m_selectedCell.cellX, m_selectedCell.cellZ);
        }
        else
        {
            // multi 選択済み Cellsの要素数分を順に処理する。各回で restore セルを処理する。
            for (const CellSelection& selection : m_multiSelectedCells)
            {
                if (selection.layerIndex < 0 || selection.layerIndex >= ToInt(m_mapData.terrainLayers.size()))
                {
                    continue;
                }

                // restore セルを処理する。
                restoreCell(m_mapData.terrainLayers[selection.layerIndex], selection.cellX, selection.cellZ);
            }
        }

        // 条件 (!restoredAnyCell) を確認する。
        if (!restoredAnyCell)
        {
            m_lastIoMessage = u8"復活できる削除済み面がありません。";
            return false;
        }

        // m_lastIoMessageを更新する。
        m_lastIoMessage = u8"選択面を復活しました。";
        AppendOperationLog(m_lastIoMessage);
        return true;
    }

    // & layerを用意する。
    NarakuMap::TerrainLayer& layer = m_mapData.terrainLayers[m_selectedLayer];
    // restoredAnyVertex は restored Any 頂点のフラグ。条件分岐の切り替えに使う。
    bool restoredAnyVertex = false;

    // gridZがlayer.gridHeight未満の範囲を順に処理する。各回で 頂点 Enabledを設定する。restored Any 頂点を更新する。
    // gridZ は grid Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int gridZ = 0; gridZ < layer.gridHeight; ++gridZ)
    {
        // gridXがlayer.gridWidth未満の範囲を順に処理する。各回で 頂点 Enabledを設定する。restored Any 頂点を更新する。
        // gridX は grid X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int gridX = 0; gridX < layer.gridWidth; ++gridX)
        {
            if (NarakuMap::IsVertexEnabled(layer, gridX, gridZ))
            {
                continue;
            }

            // 頂点 Enabledを設定する。
            NarakuMap::SetVertexEnabled(layer, gridX, gridZ, true);
            restoredAnyVertex = true;
        }
    }

    // 条件 (!restoredAnyVertex) を確認する。
    if (!restoredAnyVertex)
    {
        m_lastIoMessage = u8"復活できる無効頂点がありません。";
        return false;
    }

    // EnsureSelectionValidを処理する。
    EnsureSelectionValid();
    m_lastIoMessage = u8"現在レイヤーの無効頂点を復活しました。";
    AppendOperationLog(m_lastIoMessage);
    return true;
}

// 現在 Selectionを削除する。
bool SceneNarakuEditor::DeleteCurrentSelection()
{
    EDITOR_PROFILE_FUNCTION();

    if (m_editMode == EditMode::Terrain)
    {
        return (m_terrainEditTarget == TerrainEditTarget::Face)
            ? DeleteSelectedTerrainCells()
            : DeleteSelectedTerrainVertices();
    }

    // 条件 (m_editMode == EditMode::Rope && m_selectedRope >= 0 && m_selectedRope < ToInt(m_m など を確認する。
    if (m_editMode == EditMode::Rope && m_selectedRope >= 0 && m_selectedRope < ToInt(m_mapData.ropes.size()))
    {
        // removeIndices は removeIndicesを保持し、条件を満たすか判定するために使う。
        std::vector<int> removeIndices = m_multiSelectedRopes;

        if (removeIndices.empty())
        {
            removeIndices.push_back(m_selectedRope);
        }

        std::sort(removeIndices.begin(), removeIndices.end());
        removeIndices.erase(std::unique(removeIndices.begin(), removeIndices.end()), removeIndices.end());

        // 継続条件 it != removeIndices.rend() を満たす間繰り返す。各回で eraseを処理する。
        for (auto it = removeIndices.rbegin(); it != removeIndices.rend(); ++it)
        {
            if (*it >= 0 && *it < ToInt(m_mapData.ropes.size()))
            {
                m_mapData.ropes.erase(m_mapData.ropes.begin() + *it);
            }
        }

        EnsureSelectionValid();
        AppendOperationLog(u8"選択ロープを削除しました。");
        FocusSelection();
        return true;
    }

    // 条件 (m_editMode == EditMode::MiningPoint && m_selectedMiningPoint >= 0 && m_selectedMi など を確認する。
    if (m_editMode == EditMode::MiningPoint && m_selectedMiningPoint >= 0 && m_selectedMiningPoint < ToInt(m_mapData.miningPoints.size()))
    {
        // removeIndices は removeIndicesを保持し、条件を満たすか判定するために使う。
        std::vector<int> removeIndices = m_multiSelectedMiningPoints;

        if (removeIndices.empty())
        {
            removeIndices.push_back(m_selectedMiningPoint);
        }

        std::sort(removeIndices.begin(), removeIndices.end());
        removeIndices.erase(std::unique(removeIndices.begin(), removeIndices.end()), removeIndices.end());

        // 継続条件 it != removeIndices.rend() を満たす間繰り返す。各回で eraseを処理する。
        for (auto it = removeIndices.rbegin(); it != removeIndices.rend(); ++it)
        {
            if (*it >= 0 && *it < ToInt(m_mapData.miningPoints.size()))
            {
                m_mapData.miningPoints.erase(m_mapData.miningPoints.begin() + *it);
            }
        }

        EnsureSelectionValid();
        AppendOperationLog(u8"選択採掘ポイントを削除しました。");
        FocusSelection();
        return true;
    }

    // falseを返す。
    return false;
}

// エディタ PROFILE FUNCTIONを処理する。カメラ Pitchを更新する。
void SceneNarakuEditor::SnapCameraToTopView()
{
    EDITOR_PROFILE_FUNCTION();
    m_cameraPitch = DirectX::XMConvertToRadians(89.0f);
    m_cameraDistance = std::max(m_cameraDistance, 24.0f);
}

// Shortcutsに対応する入力やイベントを処理する。
void SceneNarakuEditor::HandleShortcuts()
{
    EDITOR_PROFILE_FUNCTION();
    ImGuiIO& io = ImGui::GetIO();

    if (io.WantTextInput)
    {
        return;
    }

    // ctrlを用意する。
    // ctrl は ctrlのフラグ。条件分岐の切り替えに使う。
    const bool ctrl = IsRawKeyPress(VK_CONTROL) || IsRawKeyPress(VK_LCONTROL) || IsRawKeyPress(VK_RCONTROL);

    if (ctrl && IsRawKeyTrigger('Z'))
    {
        Undo();
        return;
    }

    // 条件 (ctrl && IsRawKeyTrigger('Y')) を確認する。
    if (ctrl && IsRawKeyTrigger('Y'))
    {
        Redo();
        return;
    }

    // 条件 (!io.WantCaptureKeyboard && IsRawKeyTrigger(VK_DELETE)) を確認する。
    if (!io.WantCaptureKeyboard && IsRawKeyTrigger(VK_DELETE))
    {
        PushUndoSnapshot();

        if (DeleteCurrentSelection())
        {
            if (m_editMode != EditMode::Terrain)
            {
                m_lastIoMessage = u8"選択対象を削除しました";
            }
        }
        else if (!m_undoStack.empty())
        {
            m_undoStack.pop_back();
        }
    }

    // 条件 (!io.WantCaptureKeyboard && IsRawKeyTrigger('T')) を確認する。
    if (!io.WantCaptureKeyboard && IsRawKeyTrigger('T'))
    {
        SnapCameraToTopView();
    }
}
