#include "SceneNarakuPieceEditor.h"
#include "EditorPerformanceProfiler.h"

#include "Defines.h"
#include "DirectX.h"
#include "Geometory.h"
#include "Input.h"
#include "Model.h"
#include "NarakuMapData.h"
#include "ShaderList.h"
#include "Texture.h"
#include "imgui.h"
#include <commdlg.h>

#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cstdio>
#include <ctime>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <cstdlib>
#include <queue>

using namespace DirectX;
#include "NarakuPieceEditorInternal.h"

namespace
{
    // Run 小ステージ Publish Scriptを処理する。
    int RunPiecePublishScript(const char* action)
    {
        const char* candidates[] =
        {
            "Tools\\Publish-NarakuPieces.ps1",
            "..\\Tools\\Publish-NarakuPieces.ps1",
            "..\\..\\..\\Tools\\Publish-NarakuPieces.ps1",
        };

        // candidatesの要素数分を順に処理する。
        for (const char* scriptPath : candidates)
        {
            if (GetFileAttributesA(scriptPath) == INVALID_FILE_ATTRIBUTES)
            {
                continue;
            }

            // コマンドを用意する。
            // command は commandを保持し、処理結果として呼び出し元へ返す。
            const std::string command =
                "powershell -NoProfile -ExecutionPolicy Bypass -File \"" +
                std::string(scriptPath) + "\" -Action " + action + " -EditorAssetsPath Assets";
            return std::system(command.c_str());
        }

        // -1を返す。
        return -1;
    }
}

// SceneNarakuPieceEditor のインスタンスを初期化する。
SceneNarakuPieceEditor::SceneNarakuPieceEditor()
    : m_piece(NarakuPiece::CreateDefaultPiece(NarakuPiece::SizePreset::Size16x16))
    , m_selectedX(0)
    , m_selectedZ(0)
    , m_selectedVertices{ VertexSelection{ 0, 0 } }
    , m_selectedCellX(0)
    , m_selectedCellZ(0)
    , m_selectedCells{ CellSelection{ 0, 0 } }
    , m_saveFileName(L"piece_0001.json")
    , m_validationDirty(true)
{
    EDITOR_PROFILE_FUNCTION();
    SyncSaveFileNameInput();
    ReloadPieceHierarchyEntries();
    LoadEnvironmentModelCatalog();
    LoadBasePreviewModels();
    InitializeWaterOverlayPreview();
    UpdateMainWindowTitle();
    ResetCamera();
    UpdateCameraMatrices();
    RefreshValidationIssues();
}

// SceneNarakuPieceEditor が破棄されるときに保持している状態を終了する。
SceneNarakuPieceEditor::~SceneNarakuPieceEditor()
{
    EDITOR_PROFILE_FUNCTION();
    ReleaseWaterOverlayPreview();
    ReleaseBasePreviewModels();
    ReleaseSurfaceFacilityPreviewModel();
    ReleaseEnvironmentModelPopupPreview();
    ReleaseEnvironmentModels();
    ReleasePreviewRenderTarget();
}

// エディタ PROFILE FUNCTIONを処理する。Undo_Redo_Shortcutsに対応する入力やイベントを処理する。
void SceneNarakuPieceEditor::Update()
{
    EDITOR_PROFILE_FUNCTION();
    HandleUndoRedoShortcuts();
    ImGuiIO& io = ImGui::GetIO();
    // deletePressed は deletePressedのフラグ。IsShortcutTriggered に渡す判定値として使う。
    const bool deletePressed = !io.WantTextInput && !io.WantCaptureKeyboard && IsAsyncModifierPressed(VK_DELETE);
    // deleteTriggered は deleteTriggeredのフラグ。UpdateHeightMode に渡す判定値として使う。
    const bool deleteTriggered = IsShortcutTriggered(deletePressed, m_prevDeletePressed);
    UpdateCamera();

    // 現在の編集モードに対応する入力処理だけを実行します。
    if (m_editMode == EditMode::Height)
    {
        UpdateHeightMode(deleteTriggered);
    }
    // 先の条件に該当せず、この条件を満たす場合は、`UpdateGridObjectMode` の処理を実行します。
    else if (m_editMode == EditMode::GridObject)
    {
        UpdateGridObjectMode(deleteTriggered);
    }
    else
    {
        UpdateEnvironmentObjectMode(deleteTriggered);
    }

    UpdateCameraMatrices();

    // 編集で無効化された検証結果だけを必要なフレームに再計算します。
    if (m_validationDirty)
    {
        RefreshValidationIssues();
    }
}

// 高さ モードの状態を進める。
void SceneNarakuPieceEditor::UpdateHeightMode(bool deleteTriggered)
{
    EDITOR_PROFILE_FUNCTION();
    // canDeleteCells は canDeleteCellsのフラグ。条件分岐の切り替えに使う。
    const bool canDeleteCells =
        m_terrainSelectionMode == TerrainSelectionMode::Cell && !m_selectedCells.empty();
    // セル選択中にDeleteが押された場合だけ選択セルを削除します。
    if (deleteTriggered && canDeleteCells)
    {
        DeleteSelectedCells();
    }

    UpdateHeightEditing();
}

// Grid オブジェクト モードの状態を進める。
void SceneNarakuPieceEditor::UpdateGridObjectMode(bool deleteTriggered)
{
    EDITOR_PROFILE_FUNCTION();

    // Delete入力が発生したフレームだけ選択オブジェクトを削除します。
    if (deleteTriggered)
    {
        DeleteSelectedGridObject();
    }

    UpdateGridObjectEditing();
}

// Environment オブジェクト モードの状態を進める。
void SceneNarakuPieceEditor::UpdateEnvironmentObjectMode(bool deleteTriggered)
{
    EDITOR_PROFILE_FUNCTION();
    // hasSelectedObject は has 選択 オブジェクトのフラグ。条件分岐の切り替えに使う。
    const bool hasSelectedObject =
        m_selectedEnvironmentObjectIndex >= 0 &&
        m_selectedEnvironmentObjectIndex < static_cast<int>(m_piece.environmentObjects.size());
    // 有効な環境オブジェクトを選択している時だけDelete入力を反映します。
    if (deleteTriggered && hasSelectedObject)
    {
        DeleteSelectedEnvironmentObject();
    }

    UpdateEnvironmentObjectEditing();
}

// 選択済み Cellsを削除する。
void SceneNarakuPieceEditor::DeleteSelectedCells()
{
    EDITOR_PROFILE_FUNCTION();

    // 選択済み Cellsの要素数分を順に処理する。各回で Messageを設定する。
    for (const CellSelection& selection : m_selectedCells)
    {
        if (FindFishingPointIndexByCell(selection.x, selection.z) >= 0)
        {
            SetMessage(u8"釣り地点の岸セルは削除できません");
            return;
        }

        if (IsFishingPointWaterCell(selection.x, selection.z))
        {
            SetMessage(u8"釣り地点の対象水面は削除できません");
            return;
        }
    }

    PushUndoSnapshot();

    // 複数選択中の全セルへ削除状態を反映します。
    for (const CellSelection& selection : m_selectedCells)
    {
        // cell は GetCellData から取得した セル。後続処理を続けられるか判定するために使う。
        NarakuPiece::CellData* const cell = GetCellData(selection.x, selection.z);

        // 有効範囲内に存在するセルだけを書き換えます。
        if (cell != nullptr)
        {
            cell->deleted = true;
        }
    }

    MarkPieceDirty();
    SetMessage(u8"選択セルを削除しました");
}

// 選択済み Environment オブジェクトを削除する。
void SceneNarakuPieceEditor::DeleteSelectedEnvironmentObject()
{
    EDITOR_PROFILE_FUNCTION();
    PushUndoSnapshot();
    m_piece.environmentObjects.erase(
        m_piece.environmentObjects.begin() + m_selectedEnvironmentObjectIndex);
    m_selectedEnvironmentObjectIndex = -1;
    MarkPieceDirty();
    SetMessage(u8"環境オブジェクトを削除しました");
}

// エディタ PROFILE FUNCTIONを処理する。地形 プレビュー To テクスチャを描画する。
void SceneNarakuPieceEditor::Draw()
{
    EDITOR_PROFILE_FUNCTION();

    if (m_showPreviewWindow)
    {
        RenderTerrainPreviewToTexture();
    }

    OpenRequestedPopups();
    DrawEditorWindow();
    DrawPreviewWindow();
    DrawHeightGridWindow();
    DrawPieceHierarchyWindow();
    DrawEnvironmentAssetsWindow();
    DrawNewPiecePopup();
    DrawSavePiecePopup();
    DrawUnreachableWalkablePopup();
    DrawRenamePiecePopup();
    DrawEnvironmentModelPopup();
}

// Requested_Popupsを開く。
void SceneNarakuPieceEditor::OpenRequestedPopups()
{
    EDITOR_PROFILE_FUNCTION();

    // 新規作成要求を一度だけImGuiへ渡します。
    if (m_requestOpenNewPiecePopup)
    {
        ImGui::OpenPopup(u8"新規ピースを作成");
        m_requestOpenNewPiecePopup = false;
    }

    // 保存要求を一度だけImGuiへ渡します。
    if (m_requestOpenSavePiecePopup)
    {
        ImGui::OpenPopup(u8"ピースを保存");
        m_requestOpenSavePiecePopup = false;
    }

    if (m_requestOpenUnreachableWalkablePopup)
    {
        ImGui::OpenPopup(u8"到達不能な歩行可能領域");
        m_requestOpenUnreachableWalkablePopup = false;
    }

    // 名前変更要求を一度だけImGuiへ渡します。
    if (m_requestOpenRenamePiecePopup)
    {
        ImGui::OpenPopup(u8"ピース名を変更");
        m_requestOpenRenamePiecePopup = false;
    }
}

// Native メニュー コマンドに対応する入力やイベントを処理する。
bool SceneNarakuPieceEditor::HandleNativeMenuCommand(unsigned int commandId)
{
    EDITOR_PROFILE_FUNCTION();

    // 値の種類に対応する処理を選択します。
    switch (commandId)
    {
    case MenuNewPiece:
        // 条件に該当する場合は、現在の処理をここで終了します。
        if (!ConfirmDiscardDirtyChanges(L"新規作成"))
        {
            return true;
        }

        std::fill(m_newPieceFileNameInput.begin(), m_newPieceFileNameInput.end(), '\0');
        {
            // fileNameUtf8 は WideToUtf8 から取得した ファイル 名前 Utf8。copy_n に渡すときに使う。
            const std::string fileNameUtf8 = WideToUtf8(EnsureJsonFileName(m_saveFileName));
            // copyLength は copy 長さを保持し、配列や一覧の参照位置を指定する。
            const size_t copyLength = std::min(fileNameUtf8.size(), m_newPieceFileNameInput.size() - 1);
            std::copy_n(fileNameUtf8.data(), copyLength, m_newPieceFileNameInput.data());
            m_newPieceFileNameInput[copyLength] = '\0';
        }

        m_newPieceFileName = EnsureJsonFileName(m_saveFileName);
        m_newPieceIsSurface = m_piece.isSurface;
        m_requestOpenNewPiecePopup = true;
        return true;
    case MenuSavePiece:
        SyncSaveFileNameInput();
        m_saveAsDraft = true;
        m_requestOpenSavePiecePopup = true;
        return true;
    case MenuLoadPiece:
        // 条件に該当する場合は、現在の処理をここで終了します。
        if (!ConfirmDiscardDirtyChanges(L"読込"))
        {
            return true;
        }

        OpenLoadPieceDialog();
        return true;
    case MenuRenamePiece:
        // 条件に該当する場合は、現在の処理をここで終了します。
        if (!ConfirmDiscardDirtyChanges(L"名前変更"))
        {
            return true;
        }

        std::fill(m_renameFileNameInput.begin(), m_renameFileNameInput.end(), '\0');
        {
            // fileNameUtf8 は WideToUtf8 から取得した ファイル 名前 Utf8。copy_n に渡すときに使う。
            const std::string fileNameUtf8 = WideToUtf8(EnsureJsonFileName(m_saveFileName));
            // copyLength は copy 長さを保持し、配列や一覧の参照位置を指定する。
            const size_t copyLength = std::min(fileNameUtf8.size(), m_renameFileNameInput.size() - 1);
            std::copy_n(fileNameUtf8.data(), copyLength, m_renameFileNameInput.data());
            m_renameFileNameInput[copyLength] = '\0';
        }

        m_requestOpenRenamePiecePopup = true;
        return true;
    case MenuDeletePiece:
        // 条件に該当する場合は、現在の処理をここで終了します。
        if (!ConfirmDiscardDirtyChanges(L"削除"))
        {
            return true;
        }

        DeleteCurrentPiece();
        return true;
    case MenuPublishPieces:
        if (m_isPieceDirty)
        {
            SetMessage(u8"未保存の変更があります。先に保存してください");
            return true;
        }

        {
            // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
            const int result = RunPiecePublishScript("Publish");
            SetMessage(result == 0
                ? u8"ゲーム側へ小ステージを発行しました"
                : (result == 2 ? u8"実行中なので保存できません" : u8"小ステージの発行に失敗しました"));
        }

        return true;
    case MenuRestorePublishedPieces:
        if (m_isPieceDirty)
        {
            SetMessage(u8"未保存の変更があります。先に保存してください");
            return true;
        }

        {
            // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
            const int result = RunPiecePublishScript("Restore");
            SetMessage(result == 0
                ? u8"直近の小ステージ発行バックアップを復元しました"
                : (result == 2 ? u8"実行中なので保存できません" : u8"小ステージの復元に失敗しました"));
        }

        return true;
    case MenuTogglePieceBasicWindow:
        m_showPieceBasicWindow = !m_showPieceBasicWindow;
        return true;
    case MenuTogglePieceConnectionWindow:
        m_showPieceConnectionWindow = !m_showPieceConnectionWindow;
        return true;
    case MenuToggleTerrainEditWindow:
        m_showTerrainEditWindow = !m_showTerrainEditWindow;
        return true;
    case MenuToggleGridObjectPlacementWindow:
        m_showGridObjectPlacementWindow = !m_showGridObjectPlacementWindow;
        return true;
    case MenuToggleGridObjectSelectionWindow:
        m_showGridObjectSelectionWindow = !m_showGridObjectSelectionWindow;
        return true;
    case MenuTogglePieceFileAndValidationWindow:
        m_showPieceFileAndValidationWindow = !m_showPieceFileAndValidationWindow;
        return true;
    case MenuTogglePreviewWindow:
        m_showPreviewWindow = !m_showPreviewWindow;
        return true;
    case MenuToggleHeightGridWindow:
        m_showHeightGridWindow = !m_showHeightGridWindow;
        return true;
    case MenuTogglePieceHierarchyWindow:
        m_showPieceHierarchyWindow = !m_showPieceHierarchyWindow;
        return true;
    case MenuNewEnvironmentModel:
        OpenNewEnvironmentModelDialog();
        return true;
    case MenuDeleteEnvironmentModel:
        DeleteSelectedEnvironmentModel();
        return true;
    case MenuEnvironmentModelSetting:
        OpenEnvironmentModelSetting();
        return true;
    case MenuToggleEnvironmentAssetsWindow:
        m_showEnvironmentAssetsWindow = !m_showEnvironmentAssetsWindow;
        return true;
    case MenuToggleGroundTextures:
        m_showGroundTextures = !m_showGroundTextures;
        return true;
    case MenuToggleAllFloorLayers:
        m_showAllFloorLayers = !m_showAllFloorLayers;
        return true;
    case MenuToggleFloorPaths:
        m_showFloorPaths = !m_showFloorPaths;
        return true;
    default:
        return false;
    }
}

// Native メニュー 状態を同期する。
void SceneNarakuPieceEditor::SyncNativeMenuState(HMENU menuBar) const
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (menuBar == nullptr)
    {
        return;
    }

    // 状態 Maskを用意する。
    // stateMask は stateMaskを保持し、条件を満たすか判定するために使う。
    const unsigned int stateMask =
        (m_showPieceBasicWindow ? 1U << 0 : 0U) |
        (m_showPieceConnectionWindow ? 1U << 1 : 0U) |
        (m_showTerrainEditWindow ? 1U << 2 : 0U) |
        (m_showGridObjectPlacementWindow ? 1U << 3 : 0U) |
        (m_showGridObjectSelectionWindow ? 1U << 4 : 0U) |
        (m_showPieceFileAndValidationWindow ? 1U << 5 : 0U) |
        (m_showPreviewWindow ? 1U << 6 : 0U) |
        (m_showHeightGridWindow ? 1U << 7 : 0U) |
        (m_showPieceHierarchyWindow ? 1U << 8 : 0U) |
        (m_showEnvironmentAssetsWindow ? 1U << 9 : 0U) |
        (m_showGroundTextures ? 1U << 10 : 0U) |
        (m_showAllFloorLayers ? 1U << 11 : 0U) |
        (m_showFloorPaths ? 1U << 12 : 0U);
    // menuChanged は menuChangedのフラグ。条件分岐の切り替えに使う。
    bool menuChanged = false;

    if (stateMask != m_lastNativeMenuStateMask)
    {
        SetMenuCheckState(menuBar, MenuTogglePieceBasicWindow, m_showPieceBasicWindow);
        SetMenuCheckState(menuBar, MenuTogglePieceConnectionWindow, m_showPieceConnectionWindow);
        SetMenuCheckState(menuBar, MenuToggleTerrainEditWindow, m_showTerrainEditWindow);
        SetMenuCheckState(menuBar, MenuToggleGridObjectPlacementWindow, m_showGridObjectPlacementWindow);
        SetMenuCheckState(menuBar, MenuToggleGridObjectSelectionWindow, m_showGridObjectSelectionWindow);
        SetMenuCheckState(menuBar, MenuTogglePieceFileAndValidationWindow, m_showPieceFileAndValidationWindow);
        SetMenuCheckState(menuBar, MenuTogglePreviewWindow, m_showPreviewWindow);
        SetMenuCheckState(menuBar, MenuToggleHeightGridWindow, m_showHeightGridWindow);
        SetMenuCheckState(menuBar, MenuTogglePieceHierarchyWindow, m_showPieceHierarchyWindow);
        SetMenuCheckState(menuBar, MenuToggleEnvironmentAssetsWindow, m_showEnvironmentAssetsWindow);
        SetMenuCheckState(menuBar, MenuToggleGroundTextures, m_showGroundTextures);
        SetMenuCheckState(menuBar, MenuToggleAllFloorLayers, m_showAllFloorLayers);
        SetMenuCheckState(menuBar, MenuToggleFloorPaths, m_showFloorPaths);
        m_lastNativeMenuStateMask = stateMask;
        menuChanged = true;
    }

    // 状態 Labelを用意する。
    // statusLabel は BuildEditingStatusLabel から取得した statusLabel。後続処理を続けられるか判定するために使う。
    const std::wstring statusLabel = BuildEditingStatusLabel();

    if (statusLabel != m_lastNativeMenuStatusLabel)
    {
        SetMenuItemLabel(menuBar, MenuFileStatus, statusLabel);
        m_lastNativeMenuStatusLabel = statusLabel;
        menuChanged = true;
    }

    // 条件に該当する場合は、`DrawMenuBar` の処理を実行します。
    if (menuChanged)
    {
        if (HWND window = GetPreviewHostWindow())
        {
            DrawMenuBar(window);
        }
    }
}

// PrepareToOpenGeneratedPreview の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::PrepareToOpenGeneratedPreview()
{
    EDITOR_PROFILE_FUNCTION();
    return ConfirmDiscardDirtyChanges(L"Generated Previewへの移動");
}

// Unreachable_Walkable_Regionsを検索する。
SceneNarakuPieceEditor::UnreachableWalkableResult
SceneNarakuPieceEditor::FindUnreachableWalkableRegions() const
{
    EDITOR_PROFILE_FUNCTION();
    // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
    UnreachableWalkableResult result;
    // cellWidth は セル 幅を保持し、処理結果として呼び出し元へ返す。
    const int cellWidth = m_piece.gridWidth - 1;
    // cellDepth は セル 深度を保持し、処理結果として呼び出し元へ返す。
    const int cellDepth = m_piece.gridDepth - 1;
    // expectedHeightCount は 期待 高さ 件数を保持し、条件を満たすか判定するために使う。
    const std::size_t expectedHeightCount = static_cast<std::size_t>(std::max(0, m_piece.gridWidth)) *
        static_cast<std::size_t>(std::max(0, m_piece.gridDepth));
    // expectedCellCount は 期待 セル 件数を保持し、条件を満たすか判定するために使う。
    const std::size_t expectedCellCount = static_cast<std::size_t>(std::max(0, cellWidth)) *
        static_cast<std::size_t>(std::max(0, cellDepth));
    const std::vector<float>& activeHeights = GetActiveFloorHeights();
    const std::vector<NarakuPiece::CellData>& activeCells = GetActiveFloorCells();

    if (cellWidth <= 0 || cellDepth <= 0 || m_piece.cellSize <= 0.0f ||
        activeHeights.size() != expectedHeightCount || activeCells.size() != expectedCellCount)
    {
        return result;
    }

    // セル インデックスを用意する。
    // cellIndex は セル インデックスを保持し、配列や一覧の参照位置を指定する。
    const auto cellIndex = [cellWidth](int x, int z)
    {
        return z * cellWidth + x;
    };
    // isInRange は is In 範囲を保持し、条件を満たすか判定するために使う。
    const auto isInRange = [cellWidth, cellDepth](int x, int z)
    {
        return x >= 0 && z >= 0 && x < cellWidth && z < cellDepth;
    };
    // isWalkable は isWalkableを保持し、条件を満たすか判定するために使う。
    const auto isWalkable = [&](int x, int z)
    {
        if (!isInRange(x, z)) return false;
        const NarakuPiece::CellData& cell = activeCells[static_cast<std::size_t>(cellIndex(x, z))];

        if (cell.deleted || cell.hole || !cell.walkable || cell.waterDepth == NarakuPiece::WaterDepth::Lake)
        {
            return false;
        }

        // height は 高さを保持し、処理結果として呼び出し元へ返す。
        const auto height = [&](int vertexX, int vertexZ)
        {
            return activeHeights[static_cast<std::size_t>(vertexZ * m_piece.gridWidth + vertexX)];
        };
        return NarakuMap::CalculateMaximumSlopeDegrees(
            height(x, z), height(x + 1, z), height(x, z + 1), height(x + 1, z + 1),
            m_piece.cellSize) <= NarakuMap::MaximumWalkableSlopeDegrees;
    };

    // reachableを用意する。
    // reachable は reachableを保持し、条件を満たすか判定するために使う。
    std::vector<unsigned char> reachable(expectedCellCount, 0u);
    // pending は pendingを保持し、visitReachable に渡すときに使う。
    std::queue<CellSelection> pending;
    const auto enqueue = [&](int x, int z)
    {
        if (!isWalkable(x, z)) return;
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const int index = cellIndex(x, z);

        if (reachable[static_cast<std::size_t>(index)] != 0u) return;
        reachable[static_cast<std::size_t>(index)] = 1u;
        pending.push({ x, z });
    };

    // xがcellWidth未満の範囲を順に処理する。各回で enqueueを処理する。
    for (int x = 0; x < cellWidth; ++x)
    {
        if (m_piece.edgeCategories.north != NarakuPiece::StageCategory::Blocked) enqueue(x, 0);
        if (m_piece.edgeCategories.south != NarakuPiece::StageCategory::Blocked) enqueue(x, cellDepth - 1);
    }

    // zがcellDepth未満の範囲を順に処理する。各回で enqueueを処理する。
    for (int z = 0; z < cellDepth; ++z)
    {
        if (m_piece.edgeCategories.west != NarakuPiece::StageCategory::Blocked) enqueue(0, z);
        if (m_piece.edgeCategories.east != NarakuPiece::StageCategory::Blocked) enqueue(cellWidth - 1, z);
    }

    if (m_piece.startReturnCandidate.enabled)
        enqueue(m_piece.startReturnCandidate.cell.x, m_piece.startReturnCandidate.cell.z);
    if (m_piece.layerTransition.ropePointEnabled)
        enqueue(m_piece.layerTransition.ropePoint.x, m_piece.layerTransition.ropePoint.z);
    if (m_piece.layerTransition.loadPointEnabled)
        enqueue(m_piece.layerTransition.loadPoint.x, m_piece.layerTransition.loadPoint.z);
    if (m_piece.rope.enabled)
    {
        enqueue(m_piece.rope.top.x, m_piece.rope.top.z);
        enqueue(m_piece.rope.bottom.x, m_piece.rope.bottom.z);
    }

    // kNeighborX[]を用意する。
    // kNeighborX は k Neighbor X座標を保持し、enqueue に渡すときに使う。
    static const int kNeighborX[] = { 0, 1, 0, -1 };
    // kNeighborZ は k Neighbor Z座標を保持し、enqueue に渡すときに使う。
    static const int kNeighborZ[] = { -1, 0, 1, 0 };
    const auto visitReachable = [&](std::queue<CellSelection>& queue)
    {
        // 条件 (!queue.empty()) を満たす間繰り返す。各回で popを処理する。enqueueを処理する。
        while (!queue.empty())
        {
            // current は front から取得した 現在。後続処理を続けられるか判定するために使う。
            const CellSelection current = queue.front();
            queue.pop();

            // directionが4未満の範囲を順に処理する。各回で enqueueを処理する。
            for (int direction = 0; direction < 4; ++direction)
                enqueue(current.x + kNeighborX[direction], current.z + kNeighborZ[direction]);
            if (m_piece.rope.enabled)
            {
                if (current.x == m_piece.rope.top.x && current.z == m_piece.rope.top.z)
                    enqueue(m_piece.rope.bottom.x, m_piece.rope.bottom.z);
                else if (current.x == m_piece.rope.bottom.x && current.z == m_piece.rope.bottom.z)
                    enqueue(m_piece.rope.top.x, m_piece.rope.top.z);
            }
        }
    };
    visitReachable(pending);

    // isolatedVisitedを用意する。
    // isolatedVisited は isolatedVisitedを保持し、条件を満たすか判定するために使う。
    std::vector<unsigned char> isolatedVisited(expectedCellCount, 0u);

    // zがcellDepth未満の範囲を順に処理する。各回で pushを処理する。isolatedVisited[static_cast<std::size_t>(startIndex)]を更新する。
    // z は Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int z = 0; z < cellDepth; ++z)
    {
        // xがcellWidth未満の範囲を順に処理する。各回で pushを処理する。isolatedVisited[static_cast<std::size_t>(startIndex)]を更新する。
        // x は X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int x = 0; x < cellWidth; ++x)
        {
            // startIndex は 開始 インデックスを保持し、配列や一覧の参照位置を指定する。
            const int startIndex = cellIndex(x, z);

            if (!isWalkable(x, z) || reachable[static_cast<std::size_t>(startIndex)] != 0u ||
                isolatedVisited[static_cast<std::size_t>(startIndex)] != 0u)
            {
                continue;
            }

            ++result.regionCount;
            // isolatedPending は isolatedPendingを保持し、条件を満たすか判定するために使う。
            std::queue<CellSelection> isolatedPending;
            isolatedPending.push({ x, z });
            isolatedVisited[static_cast<std::size_t>(startIndex)] = 1u;

            // 条件 (!isolatedPending.empty()) を満たす間繰り返す。各回で popを処理する。push_backを処理する。
            while (!isolatedPending.empty())
            {
                // current は front から取得した 現在。後続処理を続けられるか判定するために使う。
                const CellSelection current = isolatedPending.front();
                isolatedPending.pop();
                result.cells.push_back(current);

                // directionが4未満の範囲を順に処理する。各回で isolatedVisited[static_cast<std::size_t>(nextIndex)]を更新する。pushを処理する。
                for (int direction = 0; direction < 4; ++direction)
                {
                    // nextX は 次 X座標を保持し、条件を満たすか判定するために使う。
                    const int nextX = current.x + kNeighborX[direction];
                    // nextZ は 次 Z座標を保持し、条件を満たすか判定するために使う。
                    const int nextZ = current.z + kNeighborZ[direction];

                    if (!isWalkable(nextX, nextZ)) continue;
                    // nextIndex は 次 インデックスを保持し、配列や一覧の参照位置を指定する。
                    const int nextIndex = cellIndex(nextX, nextZ);

                    if (reachable[static_cast<std::size_t>(nextIndex)] != 0u ||
                        isolatedVisited[static_cast<std::size_t>(nextIndex)] != 0u) continue;
                    isolatedVisited[static_cast<std::size_t>(nextIndex)] = 1u;
                    isolatedPending.push({ nextX, nextZ });
                }
            }
        }
    }

    return result;
}

// Unreachable_Walkable_Cellsを選択する。
void SceneNarakuPieceEditor::SelectUnreachableWalkableCells()
{
    EDITOR_PROFILE_FUNCTION();

    if (m_unreachableWalkableCells.empty()) return;
    m_selectedCells = m_unreachableWalkableCells;
    m_selectedCellX = m_selectedCells.front().x;
    m_selectedCellZ = m_selectedCells.front().z;
    m_terrainSelectionMode = TerrainSelectionMode::Cell;
}


// エディタ PROFILE FUNCTIONを処理する。m_validationIssuesを更新する。
void SceneNarakuPieceEditor::RefreshValidationIssues()
{
    EDITOR_PROFILE_FUNCTION();
    m_validationIssues = NarakuPiece::ValidatePieceData(m_piece);

    // cellZがm_piece.gridDepth - 1未満の範囲を順に処理する。各回で issue.severityを更新する。issue.messageを更新する。
    // cellZ は セル Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int cellZ = 0; cellZ < m_piece.gridDepth - 1; ++cellZ)
    {
        // cellXがm_piece.gridWidth - 1未満の範囲を順に処理する。各回で issue.severityを更新する。issue.messageを更新する。
        // cellX は セル X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int cellX = 0; cellX < m_piece.gridWidth - 1; ++cellX)
        {
            // cell は GetCellData から取得した セル。後続処理を続けられるか判定するために使う。
            const NarakuPiece::CellData* const cell = GetCellData(cellX, cellZ);

            if (cell == nullptr || cell->waterDepth == NarakuPiece::WaterDepth::None) continue;

            // has 採掘 地点を用意する。
            // hasMiningPoint は has Mining 地点のフラグ。対象の状態を表すために使う。
            const bool hasMiningPoint = FindMiningPointIndexByCell(cellX, cellZ) >= 0;
            // hasRopePoint は has ロープ 地点のフラグ。対象の状態を表すために使う。
            const bool hasRopePoint = m_piece.rope.enabled &&
                ((m_piece.rope.top.x == cellX && m_piece.rope.top.z == cellZ) ||
                    (m_piece.rope.bottom.x == cellX && m_piece.rope.bottom.z == cellZ));
            // hasStartReturn は has 開始 Returnのフラグ。条件分岐の切り替えに使う。
            const bool hasStartReturn = m_piece.startReturnCandidate.enabled &&
                m_piece.startReturnCandidate.cell.x == cellX && m_piece.startReturnCandidate.cell.z == cellZ;
            // hasLayerRopePoint は has レイヤー ロープ 地点のフラグ。条件分岐の切り替えに使う。
            const bool hasLayerRopePoint = m_piece.layerTransition.ropePointEnabled &&
                m_piece.layerTransition.ropePoint.x == cellX && m_piece.layerTransition.ropePoint.z == cellZ;
            // hasLayerLoadPoint は has レイヤー Load 地点のフラグ。条件分岐の切り替えに使う。
            const bool hasLayerLoadPoint = m_piece.layerTransition.loadPointEnabled &&
                m_piece.layerTransition.loadPoint.x == cellX && m_piece.layerTransition.loadPoint.z == cellZ;
            if (!hasMiningPoint && !hasRopePoint && !hasStartReturn && !hasLayerRopePoint &&
                !hasLayerLoadPoint && !HasEnvironmentObjectAt(cellX, cellZ)) continue;

            // issueを用意する。
            // issue は issueを作業値として保持し、処理中に更新する。
            NarakuPiece::ValidationIssue issue;
            issue.severity = NarakuPiece::ValidationIssue::Severity::Error;
            issue.message = "水場セルに配置物があります: (" + std::to_string(cellX) + ", " + std::to_string(cellZ) + ")";
            m_validationIssues.push_back(issue);
        }
    }

    // 対象コレクションの各要素を順に処理します。
    for (const NarakuPiece::EnvironmentObjectData& object : m_piece.environmentObjects)
    {
        // 条件に該当する場合は、対応する編集処理を実行します。
        if (FindEnvironmentModelIndexById(object.modelId) < 0)
        {
            // issue は issueを作業値として保持し、処理中に更新する。
            NarakuPiece::ValidationIssue issue;
            issue.severity = NarakuPiece::ValidationIssue::Severity::Error;
            issue.message = "environmentObject が未登録モデルを参照しています: " + object.modelId;
            m_validationIssues.push_back(issue);
        }
    }

    // セル 幅を用意する。
    // cellWidth は セル 幅を保持し、配列や一覧の参照位置を指定する。
    const int cellWidth = m_piece.gridWidth - 1;
    // cellDepth は セル 深度を保持し、条件を満たすか判定するために使う。
    const int cellDepth = m_piece.gridDepth - 1;
    // cellCount は セル 件数を保持し、処理結果として呼び出し元へ返す。
    const int cellCount = std::max(0, cellWidth * cellDepth);

    if (cellCount > 0)
    {
        // floorIds は 床 Idsを保持し、処理結果として呼び出し元へ返す。
        std::vector<int> floorIds{ 0 };

        // m_piece.additionalFloorLayersの要素数分を順に処理する。各回で push_backを処理する。
        for (const NarakuPiece::FloorLayerData& floor : m_piece.additionalFloorLayers) floorIds.push_back(floor.id);
        // floorOrdinal は 床 Ordinalを保持し、関連する処理で状態や値を参照するために使う。
        const auto floorOrdinal = [&floorIds](int floorId)
        {
            // found は find から取得した found。処理結果として呼び出し元に返す。
            const auto found = std::find(floorIds.begin(), floorIds.end(), floorId);
            return found == floorIds.end() ? -1 : static_cast<int>(std::distance(floorIds.begin(), found));
        };
        // nodeIndex は node インデックスを保持し、配列や一覧の参照位置を指定する。
        const auto nodeIndex = [cellCount, cellWidth](int ordinal, int x, int z)
        { return ordinal * cellCount + z * cellWidth + x; };
        // traversable は traversableを保持し、条件を満たすか判定するために使う。
        const auto traversable = [&](int floorId, int x, int z)
        {
            if (x < 0 || z < 0 || x >= cellWidth || z >= cellDepth) return false;
            // cells は GetFloorCells から取得した cells。後続処理を続けられるか判定するために使う。
            const std::vector<NarakuPiece::CellData>* cells = GetFloorCells(floorId);

            if (cells == nullptr) return false;
            const NarakuPiece::CellData& cell = (*cells)[static_cast<size_t>(z * cellWidth + x)];

            if (cell.deleted || cell.hole || !cell.walkable || cell.waterDepth == NarakuPiece::WaterDepth::Lake)
                return false;
            return NarakuMap::CalculateMaximumSlopeDegrees(
                GetFloorHeight(floorId, x, z), GetFloorHeight(floorId, x + 1, z),
                GetFloorHeight(floorId, x, z + 1), GetFloorHeight(floorId, x + 1, z + 1),
                m_piece.cellSize) <= NarakuMap::MaximumWalkableSlopeDegrees;
        };
        // links は linksの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<std::vector<int>> links(static_cast<size_t>(floorIds.size() * cellCount));

        // ordinalがstatic_cast<int>(floorIds.size())未満の範囲を順に処理する。各回で push_backを処理する。
        for (int ordinal = 0; ordinal < static_cast<int>(floorIds.size()); ++ordinal)
        {
            // zがcellDepth未満の範囲を順に処理する。各回で push_backを処理する。
            for (int z = 0; z < cellDepth; ++z)
            {
                // xがcellWidth未満の範囲を順に処理する。各回で push_backを処理する。
                for (int x = 0; x < cellWidth; ++x)
                {
                    if (!traversable(floorIds[ordinal], x, z)) continue;
                    // current は 現在を保持し、配列や一覧の参照位置を指定する。
                    const int current = nodeIndex(ordinal, x, z);
                    static const int dx[] = { 0, 1, 0, -1 };
                    static const int dz[] = { -1, 0, 1, 0 };

                    // directionが4未満の範囲を順に処理する。各回で push_backを処理する。
                    for (int direction = 0; direction < 4; ++direction)
                    {
                        // nx は nxを保持し、条件を満たすか判定するために使う。
                        const int nx = x + dx[direction];
                        // nz は nzを保持し、条件を満たすか判定するために使う。
                        const int nz = z + dz[direction];

                        if (traversable(floorIds[ordinal], nx, nz))
                            links[static_cast<size_t>(current)].push_back(nodeIndex(ordinal, nx, nz));
                    }
                }
            }
        }

        // m_piece.floorConnectionsの要素数分を順に処理する。各回で push_backを処理する。
        for (const NarakuPiece::FloorConnectionData& connection : m_piece.floorConnections)
        {
            // fromOrdinal は floorOrdinal から取得した fromOrdinal。後続処理を続けられるか判定するために使う。
            const int fromOrdinal = floorOrdinal(connection.fromFloorLayerId);
            // toOrdinal は floorOrdinal から取得した toOrdinal。後続処理を続けられるか判定するために使う。
            const int toOrdinal = floorOrdinal(connection.toFloorLayerId);

            if (fromOrdinal < 0 || toOrdinal < 0 ||
                !traversable(connection.fromFloorLayerId, connection.fromCell.x, connection.fromCell.z) ||
                !traversable(connection.toFloorLayerId, connection.toCell.x, connection.toCell.z)) continue;
            if (connection.type == NarakuPiece::FloorConnectionType::Walk &&
                !IsWalkFloorConnectionGeometryValid(connection)) continue;
            // fromNode は fromNodeを保持し、配列や一覧の参照位置を指定する。
            const int fromNode = nodeIndex(fromOrdinal, connection.fromCell.x, connection.fromCell.z);
            // toNode は toNodeを保持し、配列や一覧の参照位置を指定する。
            const int toNode = nodeIndex(toOrdinal, connection.toCell.x, connection.toCell.z);
            links[static_cast<size_t>(fromNode)].push_back(toNode);
            links[static_cast<size_t>(toNode)].push_back(fromNode);
        }

        // reachedを用意する。
        // reached は reachedを保持し、条件を満たすか判定するために使う。
        std::vector<unsigned char> reached(links.size(), 0u);
        // pending は pendingを保持し、条件を満たすか判定するために使う。
        std::queue<int> pending;
        const auto enqueue = [&](int ordinal, int x, int z)
        {
            if (!traversable(floorIds[ordinal], x, z)) return;
            // index は インデックスを保持し、配列や一覧の参照位置を指定する。
            const int index = nodeIndex(ordinal, x, z);

            if (reached[static_cast<size_t>(index)] != 0u) return;
            reached[static_cast<size_t>(index)] = 1u;
            pending.push(index);
        };

        // xがcellWidth未満の範囲を順に処理する。各回で enqueueを処理する。
        for (int x = 0; x < cellWidth; ++x)
        {
            if (m_piece.edgeCategories.north != NarakuPiece::StageCategory::Blocked) enqueue(0, x, 0);
            if (m_piece.edgeCategories.south != NarakuPiece::StageCategory::Blocked) enqueue(0, x, cellDepth - 1);
        }

        // zがcellDepth未満の範囲を順に処理する。各回で enqueueを処理する。
        for (int z = 0; z < cellDepth; ++z)
        {
            if (m_piece.edgeCategories.west != NarakuPiece::StageCategory::Blocked) enqueue(0, 0, z);
            if (m_piece.edgeCategories.east != NarakuPiece::StageCategory::Blocked) enqueue(0, cellWidth - 1, z);
        }

        if (m_piece.startReturnCandidate.enabled)
            enqueue(0, m_piece.startReturnCandidate.cell.x, m_piece.startReturnCandidate.cell.z);
        if (pending.empty())
        {
            // 継続条件 z < cellDepth && pending.empty() を満たす間繰り返す。各回で enqueueを処理する。
            for (int z = 0; z < cellDepth && pending.empty(); ++z)
                // 継続条件 x < cellWidth && pending.empty() を満たす間繰り返す。各回で enqueueを処理する。
                for (int x = 0; x < cellWidth && pending.empty(); ++x) enqueue(0, x, z);
        }
        // 条件 (!pending.empty()) を満たす間繰り返す。各回で popを処理する。reached[static_cast<size_t>(next)]を更新する。
        while (!pending.empty())
        {
            // current は 現在を保持し、配列や一覧の参照位置を指定する。
            const int current = pending.front();
            pending.pop();

            // links[static_cast<size_t>(current)]の要素数分を順に処理する。各回で reached[static_cast<size_t>(next)]を更新する。pushを処理する。
            for (int next : links[static_cast<size_t>(current)])
            {
                if (reached[static_cast<size_t>(next)] != 0u) continue;
                reached[static_cast<size_t>(next)] = 1u;
                pending.push(next);
            }
        }

        // ordinalがstatic_cast<int>(floorIds.size())未満の範囲を順に処理する。各回で issue.severityを更新する。issue.messageを更新する。
        // ordinal は ordinalを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int ordinal = 0; ordinal < static_cast<int>(floorIds.size()); ++ordinal)
        {
            // unreachableCount は unreachable 件数を保持し、条件を満たすか判定するために使う。
            int unreachableCount = 0;

            // zがcellDepth未満の範囲を順に処理する。
            for (int z = 0; z < cellDepth; ++z)
                // xがcellWidth未満の範囲を順に処理する。
                for (int x = 0; x < cellWidth; ++x)
                    if (traversable(floorIds[ordinal], x, z) &&
                        reached[static_cast<size_t>(nodeIndex(ordinal, x, z))] == 0u) ++unreachableCount;
            if (unreachableCount > 0)
            {
                // issue は issueを作業値として保持し、処理中に更新する。
                NarakuPiece::ValidationIssue issue;
                issue.severity = NarakuPiece::ValidationIssue::Severity::Warning;
                issue.message = "床ID " + std::to_string(floorIds[ordinal]) + " に到達経路のないセルが " +
                    std::to_string(unreachableCount) + " 件あります。";
                m_validationIssues.push_back(issue);
            }
        }
    }

    m_validationDirty = false;
}

// エディタ PROFILE FUNCTIONを処理する。m_validationDirtyを更新する。
void SceneNarakuPieceEditor::InvalidateValidationState()
{
    EDITOR_PROFILE_FUNCTION();
    m_validationDirty = true;
}

// エディタ PROFILE FUNCTIONを処理する。is 小ステージ Dirtyを更新する。
void SceneNarakuPieceEditor::MarkPieceDirty()
{
    EDITOR_PROFILE_FUNCTION();
    // wasDirty は wasDirtyのフラグ。条件分岐の切り替えに使う。
    const bool wasDirty = m_isPieceDirty;
    m_isPieceDirty = true;
    InvalidateValidationState();

    // 条件に該当する場合は、`UpdateMainWindowTitle` の処理を実行します。
    if (!wasDirty)
    {
        UpdateMainWindowTitle();
    }
}

// エディタ PROFILE FUNCTIONを処理する。is 小ステージ Dirtyを更新する。
void SceneNarakuPieceEditor::MarkPieceClean()
{
    EDITOR_PROFILE_FUNCTION();
    // wasDirty は wasDirtyのフラグ。条件分岐の切り替えに使う。
    const bool wasDirty = m_isPieceDirty;
    m_isPieceDirty = false;

    // 条件に該当する場合は、`UpdateMainWindowTitle` の処理を実行します。
    if (wasDirty)
    {
        UpdateMainWindowTitle();
    }
}

// Messageを設定する。
void SceneNarakuPieceEditor::SetMessage(const std::string& message)
{
    EDITOR_PROFILE_FUNCTION();
    m_message = message;
}

// エディタ PROFILE FUNCTIONを処理する。reserveを処理する。
std::wstring SceneNarakuPieceEditor::Utf8ToWide(const std::string& text) const
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (text.empty())
    {
        return std::wstring();
    }

    // lengthを用意する。
    // length は MultiByteToWideChar から取得した 長さ。後続処理を続けられるか判定するために使う。
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);

    // 条件に該当する場合は、後続処理に必要な値を準備します。
    if (length <= 0)
    {
        // fallback は fallbackを保持し、処理結果として呼び出し元へ返す。
        std::wstring fallback;
        fallback.reserve(text.size());

        // 対象コレクションの各要素を順に処理します。
        for (unsigned char ch : text)
        {
            fallback.push_back(static_cast<wchar_t>(ch));
        }

        return fallback;
    }

    // 結果を用意する。
    // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
    std::wstring result(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &result[0], length);

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (!result.empty())
    {
        result.pop_back();
    }

    return result;
}

// エディタ PROFILE FUNCTIONを処理する。reserveを処理する。
std::string SceneNarakuPieceEditor::WideToUtf8(const std::wstring& text) const
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (text.empty())
    {
        return std::string();
    }

    // lengthを用意する。
    // length は WideCharToMultiByte から取得した 長さ。後続処理を続けられるか判定するために使う。
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);

    // 条件に該当する場合は、後続処理に必要な値を準備します。
    if (length <= 0)
    {
        // fallback は fallbackを保持し、処理結果として呼び出し元へ返す。
        std::string fallback;
        fallback.reserve(text.size());

        // 対象コレクションの各要素を順に処理します。
        for (wchar_t ch : text)
        {
            fallback.push_back((ch >= 0 && ch <= 0x7f) ? static_cast<char>(ch) : '?');
        }

        return fallback;
    }

    // 結果を用意する。
    // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
    std::string result(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, &result[0], length, nullptr, nullptr);

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (!result.empty())
    {
        result.pop_back();
    }

    return result;
}
