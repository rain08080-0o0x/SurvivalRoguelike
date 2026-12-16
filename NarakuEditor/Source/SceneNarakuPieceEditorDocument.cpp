#include "SceneNarakuPieceEditor.h"
#include "EditorPerformanceProfiler.h"

#include "Defines.h"
#include "DirectX.h"
#include "Geometory.h"
#include "Input.h"
#include "Model.h"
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
#include <utility>

using namespace DirectX;
#include "NarakuPieceEditorInternal.h"

// 保存 ファイル Name 入力を同期する。
void SceneNarakuPieceEditor::SyncSaveFileNameInput()
{
    EDITOR_PROFILE_FUNCTION();
    m_saveFileName = EnsureJsonFileName(m_saveFileName);
    std::fill(m_saveFileNameInput.begin(), m_saveFileNameInput.end(), '\0');

    // ファイル Name Utf8を用意する。
    // fileNameUtf8 は WideToUtf8 から取得した ファイル 名前 Utf8。copy_n に渡すときに使う。
    const std::string fileNameUtf8 = WideToUtf8(m_saveFileName);
    // copyLength は copy 長さを保持し、配列や一覧の参照位置を指定する。
    const size_t copyLength = std::min(fileNameUtf8.size(), m_saveFileNameInput.size() - 1);
    std::copy_n(fileNameUtf8.data(), copyLength, m_saveFileNameInput.data());
    m_saveFileNameInput[copyLength] = '\0';
    UpdateMainWindowTitle();
}

// エディタ PROFILE FUNCTIONを処理する。保存 ファイル Nameを更新する。
void SceneNarakuPieceEditor::CommitSaveFileNameInput()
{
    EDITOR_PROFILE_FUNCTION();
    m_saveFileName = EnsureJsonFileName(Utf8ToWide(m_saveFileNameInput.data()));
    UpdateMainWindowTitle();
}

// エディタ PROFILE FUNCTIONを処理する。new 小ステージ ファイル Nameを更新する。
void SceneNarakuPieceEditor::CommitNewPieceFileNameInput()
{
    EDITOR_PROFILE_FUNCTION();
    m_newPieceFileName = EnsureJsonFileName(Utf8ToWide(m_newPieceFileNameInput.data()));
}

// Display ファイル Nameを取得する。
std::wstring SceneNarakuPieceEditor::GetDisplayFileName() const
{
    EDITOR_PROFILE_FUNCTION();
    return m_saveFileName.empty() ? L"(unnamed)" : m_saveFileName;
}

// Editing 状態 Labelを組み立てる。
std::wstring SceneNarakuPieceEditor::BuildEditingStatusLabel() const
{
    EDITOR_PROFILE_FUNCTION();
    // label は labelを保持し、処理結果として呼び出し元へ返す。
    std::wstring label = L"\x7DE8\x96C6\x4E2D: ";
    label += GetDisplayFileName();

    // 条件に該当する場合は、`label` の状態を更新します。
    if (m_isPieceDirty)
    {
        label += L" *";
    }

    label += m_isPieceDirty ? L" [\x672A\x4FDD\x5B58]" : L" [\x4FDD\x5B58\x6E08\x307F]";
    label += m_saveAsDraft ? L" [\x4E0B\x66F8\x304D]" : L" [\x5B8C\x6210]";
    return label;
}

// Main ウィンドウ タイトルの状態を進める。
void SceneNarakuPieceEditor::UpdateMainWindowTitle() const
{
    EDITOR_PROFILE_FUNCTION();
    // mainWindow は main ウィンドウを保持し、条件を満たすか判定するために使う。
    HWND mainWindow = ImGui::GetCurrentContext() != nullptr
        ? static_cast<HWND>(ImGui::GetMainViewport()->PlatformHandleRaw)
        : ::GetActiveWindow();
    // ownerProcess は ownerProcessを保持し、条件を満たすか判定するために使う。
    DWORD ownerProcess = 0;

    if (mainWindow == nullptr ||
        ::GetWindowThreadProcessId(mainWindow, &ownerProcess) == 0 ||
        ownerProcess != ::GetCurrentProcessId())
    {
        return;
    }

    // タイトルを用意する。
    // title は titleを保持し、SetWindowTextW に渡すときに使う。
    std::wstring title = L"Naraku - PieceEditor - ";
    title += GetDisplayFileName();

    // 条件に該当する場合は、`title` の状態を更新します。
    if (m_isPieceDirty)
    {
        title += L" *";
    }

    title += m_saveAsDraft ? L" [Draft]" : L" [Completed]";
    ::SetWindowTextW(mainWindow, title.c_str());

    // 条件に該当する場合は、`SyncNativeMenuState` の処理を実行します。
    if (HMENU menuBar = ::GetMenu(mainWindow))
    {
        SyncNativeMenuState(menuBar);
    }
}

// 現在 保存 対象 パスを取得する。
std::wstring SceneNarakuPieceEditor::GetCurrentSaveTargetPath() const
{
    EDITOR_PROFILE_FUNCTION();
    // fileName は EnsureJsonFileName から取得した ファイル 名前。処理結果として呼び出し元に返す。
    const std::wstring fileName = EnsureJsonFileName(m_saveFileName);

    if (m_piece.isSurface)
        return m_saveAsDraft ? NarakuPiece::MakeSurfaceDraftPiecePath(fileName)
            : NarakuPiece::MakeSurfaceCompletedPiecePath(fileName);
    return m_saveAsDraft ? NarakuPiece::MakeDraftPiecePath(m_piece.abyssLayer, fileName)
        : NarakuPiece::MakeCompletedPiecePath(m_piece.abyssLayer, fileName);
}

// 入力欄の名前を確定し、辺カテゴリを現在の地形とそろえてから小ステージを保存する。
// 完成保存では検証エラーを確認し、到達不能な歩行セルは呼び出し時の指定に応じて扱う。
bool SceneNarakuPieceEditor::SavePiece(bool saveAsDraft, bool allowUnreachableWalkable)
{
    EDITOR_PROFILE_FUNCTION();
    CommitSaveFileNameInput();

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (m_saveFileName.empty())
    {
        SetMessage(u8"保存ファイル名を入力してください");
        return false;
    }

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (HasInvalidFileNameChar(m_saveFileName))
    {
        SetMessage(u8"保存ファイル名に使用できない文字が含まれています");
        return false;
    }

    // 編集中の地形から四辺のカテゴリを再計算する。保存値と差があれば、新旧の値を並べて補正を確認する。
    const NarakuPiece::EdgeCategories calculatedEdges = NarakuPiece::CalculateEdgeCategories(m_piece);
    // 四辺のうち一つでも違えば確認画面を開く。すべて同じなら補正の確認を省いて保存処理を進める。
    const bool edgeCategoriesChanged = calculatedEdges.north != m_piece.edgeCategories.north ||
        calculatedEdges.south != m_piece.edgeCategories.south || calculatedEdges.east != m_piece.edgeCategories.east ||
        calculatedEdges.west != m_piece.edgeCategories.west;
    if (edgeCategoriesChanged)
    {
        // text は テキストを保持し、Utf8ToWide に渡すときに使う。
        std::ostringstream text;
        text << u8"地形から辺カテゴリを再計算しました。\n\n"
            << "North: " << NarakuPiece::ToString(m_piece.edgeCategories.north) << " -> " << NarakuPiece::ToString(calculatedEdges.north) << '\n'
            << "South: " << NarakuPiece::ToString(m_piece.edgeCategories.south) << " -> " << NarakuPiece::ToString(calculatedEdges.south) << '\n'
            << "East: " << NarakuPiece::ToString(m_piece.edgeCategories.east) << " -> " << NarakuPiece::ToString(calculatedEdges.east) << '\n'
            << "West: " << NarakuPiece::ToString(m_piece.edgeCategories.west) << " -> " << NarakuPiece::ToString(calculatedEdges.west) << u8"\n\n変更を適用して保存しますか？";
        // answer は MessageBoxW から取得した answer。後続処理を続けられるか判定するために使う。
        const int answer = ::MessageBoxW(::GetActiveWindow(), Utf8ToWide(text.str()).c_str(),
            L"PieceEditor - Edge Categories", MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON1);
        if (answer != IDYES)
        {
            SetMessage(u8"辺カテゴリの自動補正が拒否されたため保存を中止しました");
            return false;
        }

        m_piece.edgeCategories = calculatedEdges;
        MarkPieceDirty();
    }

    // 条件に該当する場合は、`RefreshValidationIssues` の処理を実行します。
    if (!saveAsDraft)
    {
        RefreshValidationIssues();

        // 条件に該当する場合は、`SetMessage` の処理を実行します。
        if (NarakuPiece::HasValidationError(m_validationIssues))
        {
            SetMessage(u8"検証エラーがあるため、完成保存を中止しました");
            return false;
        }
    }

    // 条件 (!allowUnreachableWalkable) を確認する。
    if (!allowUnreachableWalkable)
    {
        // unreachable は FindUnreachableWalkableRegions から取得した unreachable。後続処理を続けられるか判定するために使う。
        const UnreachableWalkableResult unreachable = FindUnreachableWalkableRegions();

        if (!unreachable.cells.empty())
        {
            m_unreachableWalkableCells = unreachable.cells;
            m_unreachableWalkableRegionCount = unreachable.regionCount;
            m_unreachableWalkableAction = 1;
            m_pendingUnreachableSaveAsDraft = saveAsDraft;
            m_requestOpenUnreachableWalkablePopup = true;
            SetMessage(u8"通常経路から到達できない歩行可能領域があります。保存を保留しました");
            return false;
        }
    }

    // m_piece.lastModifiedを更新する。
    m_piece.lastModified = WideToUtf8(BuildCurrentDateTimeString());
    // error は エラーを保持し、条件を満たすか判定するために使う。
    std::string error;
    // savePath は 保存 パスを保持し、条件を満たすか判定するために使う。
    const std::wstring savePath = m_piece.isSurface
        ? (saveAsDraft ? NarakuPiece::MakeSurfaceDraftPiecePath(m_saveFileName)
            : NarakuPiece::MakeSurfaceCompletedPiecePath(m_saveFileName))
        : (saveAsDraft ? NarakuPiece::MakeDraftPiecePath(m_piece.abyssLayer, m_saveFileName)
            : NarakuPiece::MakeCompletedPiecePath(m_piece.abyssLayer, m_saveFileName));
    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!NarakuPiece::SavePieceData(m_piece, savePath, &error))
    {
        SetMessage(std::string(saveAsDraft ? u8"下書き保存失敗: " : u8"完成保存失敗: ") + error);
        return false;
    }

    // Messageを設定する。
    SetMessage(saveAsDraft ? u8"下書き保存に成功しました" : u8"完成保存に成功しました");
    m_saveAsDraft = saveAsDraft;
    RegisterPieceHierarchyEntry(savePath, !saveAsDraft, Utf8ToWide(m_piece.lastModified));

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!SavePieceHierarchyEntries())
    {
        SetMessage(u8"ピース保存には成功しましたがHierarchy登録ファイルの保存に失敗しました");
    }

    SyncSaveFileNameInput();
    MarkPieceClean();
    return true;
}

// ConfirmDiscardDirtyChanges の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::ConfirmDiscardDirtyChanges(const wchar_t* actionName)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!m_isPieceDirty)
    {
        return true;
    }

    // messageを用意する。
    // message は messageを保持し、MessageBoxW に渡すときに使う。
    std::wstring message = L"現在のピースは未保存です。";

    // 条件に該当する場合は、`message` の状態を更新します。
    if (actionName != nullptr && actionName[0] != L'\0')
    {
        message += actionName;
        message += L"の前に保存しますか?";
    }
    else
    {
        message += L"保存しますか?";
    }

    // 結果を用意する。
    // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
    const int result = ::MessageBoxW(
        ::GetActiveWindow(),
        message.c_str(),
        L"PieceEditor",
        MB_ICONQUESTION | MB_YESNOCANCEL | MB_DEFBUTTON1);
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (result == IDYES)
    {
        return SavePiece(m_saveAsDraft);
    }

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (result == IDNO)
    {
        return true;
    }

    return false;
}

// 小ステージ From パスを読み込む。
bool SceneNarakuPieceEditor::LoadPieceFromPath(const std::wstring& path)
{
    EDITOR_PROFILE_FUNCTION();
    // loadedPiece は loaded 小ステージを保持し、条件を満たすか判定するために使う。
    NarakuPiece::PieceData loadedPiece;
    // error は エラーを保持し、条件を満たすか判定するために使う。
    std::string error;

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!NarakuPiece::LoadPieceData(path, loadedPiece, &error))
    {
        SetMessage(std::string(u8"下書き読込失敗: ") + error);
        return false;
    }

    // 条件に該当する場合は、対応する編集処理を実行します。
    const bool supportedAbyss = loadedPiece.sizePreset == NarakuPiece::SizePreset::Size16x16 &&
        loadedPiece.gridWidth == 16 && loadedPiece.gridDepth == 16;
    // supportedSurface は supportedSurfaceのフラグ。条件分岐の切り替えに使う。
    const bool supportedSurface = loadedPiece.isSurface &&
        loadedPiece.sizePreset == NarakuPiece::SizePreset::Size8x8 &&
        loadedPiece.gridWidth == 8 && loadedPiece.gridDepth == 8;
    if (!supportedAbyss && !supportedSurface)
    {
        SetMessage(u8"奈落16x16または地上8x8以外のピースは読込できません");
        return false;
    }

    // Loaded 小ステージを反映する。
    ApplyLoadedPiece(loadedPiece);
    m_saveFileName = EnsureJsonFileName(GetFileNamePart(path));
    m_saveAsDraft = !IsCompletedPiecePath(path);
    SyncSaveFileNameInput();
    MarkPieceClean();
    RegisterPieceHierarchyEntry(path, IsCompletedPiecePath(path), Utf8ToWide(m_piece.lastModified));

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!SavePieceHierarchyEntries())
    {
        SetMessage(u8"ピース読込には成功しましたがHierarchy登録ファイルの保存に失敗しました");
        return true;
    }

    SetMessage(u8"下書き読込に成功しました");
    return true;
}

// Loaded 小ステージを反映する。
void SceneNarakuPieceEditor::ApplyLoadedPiece(const NarakuPiece::PieceData& loadedPiece)
{
    EDITOR_PROFILE_FUNCTION();
    ReleaseSurfaceFacilityPreviewModel();
    m_piece = loadedPiece;
    m_activeFloorLayer = 0;
    ClearTerrainSelection();
    m_selectedX = ClampInt(0, 0, m_piece.gridWidth - 1);
    m_selectedZ = ClampInt(0, 0, m_piece.gridDepth - 1);
    m_selectedCellX = ClampInt(0, 0, std::max(0, m_piece.gridWidth - 2));
    m_selectedCellZ = ClampInt(0, 0, std::max(0, m_piece.gridDepth - 2));
    EnsureSelectionNotEmpty();
    EnsureCellSelectionValid();
    ClearGridObjectSelection();
    m_selectedEnvironmentObjectIndex = -1;
    m_history.Clear();
    m_hoverCellX = -1;
    m_hoverCellZ = -1;
    InvalidateValidationState();
    RefreshValidationIssues();
}

// New 小ステージを作成する。
void SceneNarakuPieceEditor::CreateNewPiece(
    const std::wstring& fileName,
    NarakuPiece::SizePreset sizePreset)
{
    EDITOR_PROFILE_FUNCTION();
    ReleaseSurfaceFacilityPreviewModel();
    m_piece = NarakuPiece::CreateDefaultPiece(sizePreset);
    m_activeFloorLayer = 0;

    // 対象コレクションの各要素を順に処理します。
    for (NarakuPiece::CellData& cell : m_piece.cells)
    {
        cell.deleted = false;
    }

    // 選択済み Xを更新する。
    m_selectedX = 0;
    m_selectedZ = 0;
    m_selectedVertices.clear();
    m_selectedVertices.push_back(VertexSelection{ 0, 0 });
    m_selectedCellX = 0;
    m_selectedCellZ = 0;
    m_selectedCells.clear();
    m_selectedCells.push_back(CellSelection{ 0, 0 });
    m_editMode = EditMode::Height;
    m_terrainSelectionMode = TerrainSelectionMode::Vertex;
    m_gridObjectTool = GridObjectTool::MiningPoint;
    m_selectedGridObjectKind = GridObjectKind::None;
    m_selectedMiningPointIndex = -1;
    m_selectedFishingPointIndex = -1;
    m_selectedEnvironmentObjectIndex = -1;
    m_hoverCellX = -1;
    m_hoverCellZ = -1;
    m_newMiningVisualType = 0;
    m_newMiningInitiallyRecorded = false;
    m_newWaterDepth = NarakuPiece::WaterDepth::Puddle;
    m_saveFileName = EnsureJsonFileName(fileName);
    m_saveAsDraft = true;
    m_history.Clear();
    m_validationIssues.clear();
    m_message.clear();
    m_heightDragFloatEditing = false;
    m_draggingHeight = false;
    SyncSaveFileNameInput();
    InvalidateValidationState();
    RefreshValidationIssues();
    MarkPieceDirty();
}

// Load 小ステージ Dialogを開く。
void SceneNarakuPieceEditor::OpenLoadPieceDialog()
{
    EDITOR_PROFILE_FUNCTION();
    // filePath は ファイル パスを保持し、LoadPieceFromPath に渡すときに使う。
    wchar_t filePath[MAX_PATH] = {};
    // initialPath は initial パスを保持し、GetDirectoryPart に渡すときに使う。
    const std::wstring initialPath = m_piece.isSurface
        ? NarakuPiece::MakeSurfaceDraftPiecePath(L"sample.json")
        : NarakuPiece::MakeDraftPiecePath(m_piece.abyssLayer, L"sample.json");
    // initialDirectory は GetDirectoryPart から取得した initialDirectory。後続の計算や参照に使う。
    const std::wstring initialDirectory = GetDirectoryPart(initialPath);

    // ofnを用意する。
    // ofn は ofnを保持し、条件を満たすか判定するために使う。
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = ::GetActiveWindow();
    ofn.lpstrFilter = L"JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = filePath;
    ofn.nMaxFile = static_cast<DWORD>(std::size(filePath));
    ofn.lpstrInitialDir = initialDirectory.empty() ? nullptr : initialDirectory.c_str();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    ofn.lpstrDefExt = L"json";

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!::GetOpenFileNameW(&ofn))
    {
        return;
    }

    // 小ステージ From パスを読み込む。
    LoadPieceFromPath(filePath);
}

// RenameCurrentPiece の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::RenameCurrentPiece()
{
    EDITOR_PROFILE_FUNCTION();
    // newFileName は EnsureJsonFileName から取得した new ファイル 名前。後続処理を続けられるか判定するために使う。
    const std::wstring newFileName = EnsureJsonFileName(Utf8ToWide(m_renameFileNameInput.data()));

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (newFileName.empty() || HasInvalidFileNameChar(newFileName))
    {
        SetMessage(u8"変更後ファイル名に使用できない文字が含まれています");
        return false;
    }

    // old パスを用意する。
    // oldPath は GetCurrentSaveTargetPath から取得した old パス。NormalizePieceHierarchyPath に渡すときに使う。
    const std::wstring oldPath = GetCurrentSaveTargetPath();
    // oldRelativePath は NormalizePieceHierarchyPath から取得した old Relative パス。後続処理を続けられるか判定するために使う。
    const std::wstring oldRelativePath = NormalizePieceHierarchyPath(oldPath);
    // newPath は new パスを保持し、NormalizePieceHierarchyPath に渡すときに使う。
    const std::wstring newPath = m_piece.isSurface
        ? (m_saveAsDraft ? NarakuPiece::MakeSurfaceDraftPiecePath(newFileName)
            : NarakuPiece::MakeSurfaceCompletedPiecePath(newFileName))
        : (m_saveAsDraft ? NarakuPiece::MakeDraftPiecePath(m_piece.abyssLayer, newFileName)
            : NarakuPiece::MakeCompletedPiecePath(m_piece.abyssLayer, newFileName));
    // newRelativePath は NormalizePieceHierarchyPath から取得した new Relative パス。後続処理を続けられるか判定するために使う。
    const std::wstring newRelativePath = NormalizePieceHierarchyPath(newPath);

    // 条件に該当する場合は、`ToLowerWide` の処理を実行します。
    if (ToLowerWide(NormalizePathSeparators(oldRelativePath)) ==
        ToLowerWide(NormalizePathSeparators(newRelativePath)))
    {
        m_saveFileName = newFileName;
        SyncSaveFileNameInput();
        SetMessage(u8"ピース名を更新しました");
        return true;
    }

    // old Absolute パスを用意する。
    // oldAbsolutePath は ResolvePieceHierarchyPath から取得した old Absolute パス。後続処理を続けられるか判定するために使う。
    const std::wstring oldAbsolutePath = ResolvePieceHierarchyPath(oldRelativePath);
    // newAbsolutePath は ResolvePieceHierarchyPath から取得した new Absolute パス。後続処理を続けられるか判定するために使う。
    const std::wstring newAbsolutePath = ResolvePieceHierarchyPath(newRelativePath);
    // hadExistingFile は had Existing ファイルのフラグ。条件分岐の切り替えに使う。
    const bool hadExistingFile = PathExists(oldAbsolutePath);

    // 条件に該当する場合は、追加条件を確認して処理を絞り込みます。
    if (hadExistingFile)
    {
        // 条件に該当する場合は、`SetMessage` の処理を実行します。
        if (PathExists(newAbsolutePath))
        {
            SetMessage(u8"変更先のファイル名は既に存在します");
            return false;
        }

        // 条件に該当する場合は、`SetMessage` の処理を実行します。
        if (!::MoveFileExW(oldAbsolutePath.c_str(), newAbsolutePath.c_str(), MOVEFILE_COPY_ALLOWED))
        {
            SetMessage(u8"ファイル名の変更に失敗しました");
            return false;
        }
    }

    // lastModifiedを用意する。
    // lastModified は 末尾 Modifiedを保持し、条件を満たすか判定するために使う。
    const std::wstring lastModified = hadExistingFile
        ? BuildCurrentDateTimeString()
        : Utf8ToWide(m_piece.lastModified);
    RemovePieceHierarchyEntry(oldRelativePath);
    RegisterPieceHierarchyEntry(newRelativePath, !m_saveAsDraft, lastModified);
    SavePieceHierarchyEntries();

    // 保存 ファイル Nameを更新する。
    m_saveFileName = newFileName;

    // 条件に該当する場合は、`m_piece.lastModified` の状態を更新します。
    if (!lastModified.empty())
    {
        m_piece.lastModified = WideToUtf8(lastModified);
    }

    SyncSaveFileNameInput();

    // 条件に該当する場合は、`MarkPieceClean` の処理を実行します。
    if (hadExistingFile)
    {
        MarkPieceClean();
    }
    else
    {
        MarkPieceDirty();
    }

    // Messageを設定する。
    SetMessage(u8"ピース名を変更しました");
    return true;
}

// 現在 小ステージを削除する。
bool SceneNarakuPieceEditor::DeleteCurrentPiece()
{
    EDITOR_PROFILE_FUNCTION();
    // targetPath は GetCurrentSaveTargetPath から取得した 対象 パス。NormalizePieceHierarchyPath に渡すときに使う。
    const std::wstring targetPath = GetCurrentSaveTargetPath();
    // targetRelativePath は NormalizePieceHierarchyPath から取得した 対象 Relative パス。ResolvePieceHierarchyPath に渡すときに使う。
    const std::wstring targetRelativePath = NormalizePieceHierarchyPath(targetPath);
    // targetAbsolutePath は ResolvePieceHierarchyPath から取得した 対象 Absolute パス。後続処理を続けられるか判定するために使う。
    const std::wstring targetAbsolutePath = ResolvePieceHierarchyPath(targetRelativePath);
    // displayName は GetDisplayFileName から取得した display 名前。CreateNewPiece に渡すときに使う。
    const std::wstring displayName = GetDisplayFileName();
    // currentSizePreset は 現在 サイズ Presetを保持し、CreateNewPiece に渡すときに使う。
    const NarakuPiece::SizePreset currentSizePreset = m_piece.isSurface
        ? NarakuPiece::SizePreset::Size8x8
        : NarakuPiece::SizePreset::Size16x16;

    // confirmMessageを用意する。
    // confirmMessage は confirmMessageを保持し、条件を満たすか判定するために使う。
    std::wstring confirmMessage = L"";
    confirmMessage += displayName;
    confirmMessage += L" を削除しますか?";

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (::MessageBoxW(::GetActiveWindow(), confirmMessage.c_str(), L"PieceEditor", MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) != IDYES)
    {
        return false;
    }

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (PathExists(targetAbsolutePath) && !::DeleteFileW(targetAbsolutePath.c_str()))
    {
        SetMessage(u8"ファイル削除に失敗しました");
        return false;
    }

    // 小ステージ Hierarchy Entryを取り除く。
    RemovePieceHierarchyEntry(targetRelativePath);
    SavePieceHierarchyEntries();
    CreateNewPiece(displayName, currentSizePreset);
    SetMessage(u8"ピースを削除して新規状態へ移行しました");
    return true;
}

// 小ステージ Hierarchy ウィンドウを描画する。
void SceneNarakuPieceEditor::DrawPieceHierarchyWindow()
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!m_showPieceHierarchyWindow)
    {
        return;
    }

    // エディタ PROFILE ウィンドウを処理する。
    EDITOR_PROFILE_WINDOW(u8"小ステージHierarchy");
    ImGui::SetNextWindowPos(ImVec2(1204.0f, 16.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(320.0f, 300.0f), ImGuiCond_FirstUseEver);

    // 条件に該当する場合は、`ImGui::End` の処理を実行します。
    if (!ImGui::Begin(u8"小ステージHierarchy", &m_showPieceHierarchyWindow))
    {
        ImGui::End();
        return;
    }

    // 条件に該当する場合は、`ReloadPieceHierarchyEntries` の処理を実行します。
    if (ImGui::Button(u8"再読込"))
    {
        ReloadPieceHierarchyEntries();
    }

    ImGui::SameLine();

    // 条件に該当する場合は、`RegisterCurrentPieceToHierarchy` の処理を実行します。
    if (ImGui::Button(u8"現在のピースを登録"))
    {
        RegisterCurrentPieceToHierarchy();
    }

    // * sortModeLabels[]を用意する。
    // sortModeLabels は sort モード Labelsを保持し、条件を満たすか判定するために使う。
    const char* sortModeLabels[] = { u8"デフォルト", u8"日付", u8"名前" };
    // sortMode は sort モードを保持し、条件を満たすか判定するために使う。
    int sortMode = static_cast<int>(m_pieceHierarchySortMode);
    ImGui::SetNextItemWidth(150.0f);

    // 条件に該当する場合は、`m_pieceHierarchySortMode` の状態を更新します。
    if (ImGui::Combo(u8"並び順", &sortMode, sortModeLabels, IM_ARRAYSIZE(sortModeLabels)))
    {
        m_pieceHierarchySortMode = static_cast<PieceHierarchySortMode>(sortMode);
        m_pieceHierarchyDisplayDirty = true;
    }

    ImGui::SameLine();

    if (ImGui::Checkbox(u8"降順", &m_pieceHierarchySortDescending))
    {
        m_pieceHierarchyDisplayDirty = true;
    }

    // Separatorを処理する。
    ImGui::Separator();

    // 条件に該当する場合は、`ImGui::TextUnformatted` の処理を実行します。
    if (m_pieceHierarchyEntries.empty())
    {
        ImGui::TextUnformatted(u8"登録済みの小ステージはありません");
        ImGui::End();
        return;
    }

    // 条件 (m_pieceHierarchyDisplayDirty) を確認する。
    if (m_pieceHierarchyDisplayDirty)
    {
        RebuildPieceHierarchyDisplayCache();
    }

    // 現在 パスを用意する。
    // currentPath は ToLowerWide から取得した 現在 パス。後続の計算や参照に使う。
    const std::wstring currentPath = ToLowerWide(NormalizePathSeparators(GetCurrentEditingPieceRelativePath()));
    // clipper は clipperを保持し、条件を満たすか判定するために使う。
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(m_pieceHierarchyDisplayEntries.size()));

    // 条件 (clipper.Step()) を満たす間繰り返す。各回で Missing_Hierarchy_Entryに対応する入力やイベントを処理する。Endを処理する。
    while (clipper.Step())
    {
        // indexがclipper.DisplayEnd未満の範囲を順に処理する。各回で Missing_Hierarchy_Entryに対応する入力やイベントを処理する。Endを処理する。
        for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
        {
            const PieceHierarchyDisplayEntry& displayEntry =
                m_pieceHierarchyDisplayEntries[static_cast<size_t>(index)];
            const PieceHierarchyEntry& entry = m_pieceHierarchyEntries[displayEntry.sourceIndex];
            // isSelected は is 選択のフラグ。条件分岐の切り替えに使う。
            const bool isSelected = displayEntry.normalizedRelativePath == currentPath;

            if (ImGui::Selectable(displayEntry.label.c_str(), isSelected))
            {
                if (!ConfirmDiscardDirtyChanges(L"読込"))
                {
                    continue;
                }

                // absolute パスを用意する。
                // absolutePath は ResolvePieceHierarchyPath から取得した absolute パス。後続処理を続けられるか判定するために使う。
                const std::wstring absolutePath = ResolvePieceHierarchyPath(entry.relativePath);

                if (!PathExists(absolutePath) || !LoadPieceFromPath(absolutePath))
                {
                    HandleMissingHierarchyEntry(entry);
                    ImGui::End();
                    return;
                }

                ImGui::End();
                return;
            }

            // 条件 (ImGui::IsItemHovered()) を確認する。
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", displayEntry.tooltip.c_str());
            }
        }
    }

    // Endを処理する。
    ImGui::End();
}

// 小ステージ Hierarchy 設定 パスを取得する。
std::wstring SceneNarakuPieceEditor::GetPieceHierarchyConfigPath() const
{
    EDITOR_PROFILE_FUNCTION();
    return L"Assets/Naraku/Pieces/piece_hierarchy.cfg";
}

// 小ステージ Hierarchy パスを正規化する。
std::wstring SceneNarakuPieceEditor::NormalizePieceHierarchyPath(const std::wstring& path) const
{
    EDITOR_PROFILE_FUNCTION();
    // normalizedPath は NormalizePathSeparators から取得した normalized パス。処理結果として呼び出し元に返す。
    const std::wstring normalizedPath = NormalizePathSeparators(path);

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsAbsoluteWindowsPath(normalizedPath))
    {
        return normalizedPath;
    }

    // projectRootを用意する。
    // projectRoot は GetPieceHierarchyProjectRoot から取得した projectRoot。処理結果として呼び出し元に返す。
    std::wstring projectRoot = GetPieceHierarchyProjectRoot();
    // absoluteLower は ToLowerWide から取得した absoluteLower。後続処理を続けられるか判定するために使う。
    const std::wstring absoluteLower = ToLowerWide(normalizedPath);
    // projectRootLower は ToLowerWide から取得した projectRootLower。後続処理を続けられるか判定するために使う。
    std::wstring projectRootLower = ToLowerWide(projectRoot);

    // 条件に該当する場合は、`projectRoot` の状態を更新します。
    if (!projectRootLower.empty() && projectRootLower.back() != L'/')
    {
        projectRoot += L"/";
        projectRootLower += L"/";
    }

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (absoluteLower.find(projectRootLower) == 0)
    {
        return normalizedPath.substr(projectRoot.size());
    }

    // normalized パスを返す。
    return normalizedPath;
}

// 小ステージ Hierarchy パスを解決する。
std::wstring SceneNarakuPieceEditor::ResolvePieceHierarchyPath(const std::wstring& relativePath) const
{
    EDITOR_PROFILE_FUNCTION();
    // normalizedPath は NormalizePathSeparators から取得した normalized パス。処理結果として呼び出し元に返す。
    const std::wstring normalizedPath = NormalizePathSeparators(relativePath);

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (IsAbsoluteWindowsPath(normalizedPath))
    {
        return normalizedPath;
    }

    // projectRootを用意する。
    // projectRoot は GetPieceHierarchyProjectRoot から取得した projectRoot。処理結果として呼び出し元に返す。
    const std::wstring projectRoot = GetPieceHierarchyProjectRoot();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (normalizedPath.empty())
    {
        return projectRoot;
    }

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!projectRoot.empty() && projectRoot.back() == L'/')
    {
        return projectRoot + normalizedPath;
    }

    return projectRoot + L"/" + normalizedPath;
}

// Completed 小ステージ パスに該当するか判定する。
bool SceneNarakuPieceEditor::IsCompletedPiecePath(const std::wstring& path) const
{
    EDITOR_PROFILE_FUNCTION();
    // normalizedPath は ToLowerWide から取得した normalized パス。処理結果として呼び出し元に返す。
    const std::wstring normalizedPath = ToLowerWide(NormalizePathSeparators(path));
    return normalizedPath.find(L"/completed/") != std::wstring::npos;
}

// 現在 Editing 小ステージ Relative パスを取得する。
std::wstring SceneNarakuPieceEditor::GetCurrentEditingPieceRelativePath() const
{
    EDITOR_PROFILE_FUNCTION();
    return NormalizePieceHierarchyPath(GetCurrentSaveTargetPath());
}

// ReloadPieceHierarchyEntries の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::ReloadPieceHierarchyEntries()
{
    EDITOR_PROFILE_FUNCTION();
    m_pieceHierarchyEntries.clear();
    m_pieceHierarchyDisplayEntries.clear();
    m_pieceHierarchyDisplayDirty = true;
    m_nextPieceHierarchyInsertionOrder = 0;
    // configPath は ResolvePieceHierarchyPath から取得した config パス。後続処理を続けられるか判定するために使う。
    const std::wstring configPath = ResolvePieceHierarchyPath(GetPieceHierarchyConfigPath());

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!PathExists(configPath))
    {
        SetMessage(u8"Hierarchy登録ファイルが未作成のため空一覧で開始しました");
        return true;
    }

    // streamを用意する。
    std::ifstream stream(configPath, std::ios::binary);

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!stream)
    {
        SetMessage(u8"Hierarchy登録ファイルを開けませんでした");
        return false;
    }

    // 線を用意する。
    // line は lineを保持し、条件を満たすか判定するために使う。
    std::string line;
    // headerChecked は headerCheckedのフラグ。条件分岐の切り替えに使う。
    bool headerChecked = false;
    // recoveredLastModified は recovered 末尾 Modifiedのフラグ。条件分岐の切り替えに使う。
    bool recoveredLastModified = false;
    // readPieceLastModified は read 小ステージ 末尾 Modifiedを保持し、関連する処理で状態や値を参照するために使う。
    const auto readPieceLastModified = [this](const std::wstring& relativePath)
    {
        // piecePath は ResolvePieceHierarchyPath から取得した 小ステージ パス。後続の計算や参照に使う。
        const std::wstring piecePath = ResolvePieceHierarchyPath(relativePath);
        std::ifstream pieceStream(piecePath, std::ios::binary);
        // pieceLine は 小ステージ Lineを保持し、処理結果として呼び出し元へ返す。
        std::string pieceLine;

        // 継続条件 pieceStream && lineIndex < 32 && std::getline(pieceStream, pieceLine) を満たす間繰り返す。
        for (int lineIndex = 0; pieceStream && lineIndex < 32 && std::getline(pieceStream, pieceLine); ++lineIndex)
        {
            // keyPosition は find から取得した キー 位置。後続処理を続けられるか判定するために使う。
            const std::size_t keyPosition = pieceLine.find("\"lastModified\"");

            if (keyPosition == std::string::npos)
            {
                continue;
            }

            // colonPosition は find から取得した colon 位置。find に渡すときに使う。
            const std::size_t colonPosition = pieceLine.find(':', keyPosition + 14);
            // valueBegin は 値 Beginを保持し、処理結果として呼び出し元へ返す。
            const std::size_t valueBegin = colonPosition == std::string::npos
                ? std::string::npos
                : pieceLine.find('"', colonPosition + 1);
            // valueEnd は 値 終了を保持し、条件を満たすか判定するために使う。
            const std::size_t valueEnd = valueBegin == std::string::npos
                ? std::string::npos
                : pieceLine.find('"', valueBegin + 1);
            if (valueBegin != std::string::npos && valueEnd != std::string::npos)
            {
                return Utf8ToWide(pieceLine.substr(valueBegin + 1, valueEnd - valueBegin - 1));
            }

            break;
        }

        return std::wstring();
    };

    // 継続条件を満たす間、対象処理を繰り返します。
    while (std::getline(stream, line))
    {
        // 条件に該当する場合は、対応する編集処理を実行します。
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        // 条件に該当する場合は、その要素を処理対象から除外します。
        if (line.empty())
        {
            continue;
        }

        // 条件に該当する場合は、`headerChecked` の状態を更新します。
        if (!headerChecked)
        {
            headerChecked = true;

            // 条件に該当する場合は、その要素を処理対象から除外します。
            if (line == kPieceHierarchyHeader)
            {
                continue;
            }
        }

        // 線 Streamを用意する。
        std::istringstream lineStream(line);
        // fileNameUtf8 は ファイル 名前 Utf8を保持し、条件を満たすか判定するために使う。
        std::string fileNameUtf8;
        // relativePathUtf8 は relative パス Utf8を保持し、条件を満たすか判定するために使う。
        std::string relativePathUtf8;
        // completedFlag は completedFlagを保持し、条件を満たすか判定するために使う。
        std::string completedFlag;
        // lastModifiedUtf8 は 末尾 Modified Utf8を保持し、getline に渡すときに使う。
        std::string lastModifiedUtf8;

        // 条件に該当する場合は、対応する編集処理を実行します。
        if (!std::getline(lineStream, fileNameUtf8, '\t') ||
            !std::getline(lineStream, relativePathUtf8, '\t') ||
            !std::getline(lineStream, completedFlag))
        {
            continue;
        }

        std::getline(lineStream, lastModifiedUtf8);

        // relative パスを用意する。
        // relativePath は NormalizePathSeparators から取得した relative パス。ResolvePieceHierarchyPath に渡すときに使う。
        const std::wstring relativePath = NormalizePathSeparators(Utf8ToWide(relativePathUtf8));
        // isCompleted は isCompletedのフラグ。RegisterPieceHierarchyEntry に渡す判定値として使う。
        const bool isCompleted = (completedFlag == "1");
        // lastModified は Utf8ToWide から取得した 末尾 Modified。後続処理を続けられるか判定するために使う。
        std::wstring lastModified = Utf8ToWide(lastModifiedUtf8);

        if (lastModified.empty())
        {
            lastModified = readPieceLastModified(relativePath);
            recoveredLastModified = recoveredLastModified || !lastModified.empty();
        }

        RegisterPieceHierarchyEntry(relativePath, isCompleted, lastModified);
        // normalizedKey は ToLowerWide から取得した normalized キー。後続処理を続けられるか判定するために使う。
        const std::wstring normalizedKey = ToLowerWide(NormalizePathSeparators(NormalizePieceHierarchyPath(relativePath)));

        // 対象コレクションの各要素を順に処理します。
        for (PieceHierarchyEntry& registeredEntry : m_pieceHierarchyEntries)
        {
            // 条件に該当する場合は、後続処理に必要な値を準備します。
            if (ToLowerWide(NormalizePathSeparators(registeredEntry.relativePath)) == normalizedKey)
            {
                // explicitFileName は Utf8ToWide から取得した explicit ファイル 名前。後続の計算や参照に使う。
                const std::wstring explicitFileName = Utf8ToWide(fileNameUtf8);
                registeredEntry.fileName = explicitFileName.empty() ? GetFileNamePart(relativePath) : explicitFileName;
                break;
            }
        }
    }

    // closeを処理する。
    stream.close();

    if (recoveredLastModified)
    {
        SavePieceHierarchyEntries();
    }

    // Messageを設定する。
    SetMessage(u8"Hierarchy登録ファイルを再読込しました");
    return true;
}

// 小ステージ Hierarchy Entriesを保存する。
bool SceneNarakuPieceEditor::SavePieceHierarchyEntries() const
{
    EDITOR_PROFILE_FUNCTION();
    // configPath は ResolvePieceHierarchyPath から取得した config パス。後続処理を続けられるか判定するために使う。
    const std::wstring configPath = ResolvePieceHierarchyPath(GetPieceHierarchyConfigPath());

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!EnsureDirectoryExists(GetDirectoryPart(configPath)))
    {
        return false;
    }

    // stream は streamを保持し、処理結果として呼び出し元へ返す。
    std::ofstream stream(configPath, std::ios::binary | std::ios::trunc);

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!stream)
    {
        return false;
    }

    stream << kPieceHierarchyHeader << "\n";

    // 対象コレクションの各要素を順に処理します。
    for (const PieceHierarchyEntry& entry : m_pieceHierarchyEntries)
    {
        stream << WideToUtf8(entry.fileName) << '\t'
            << WideToUtf8(entry.relativePath) << '\t'
            << (entry.isCompleted ? '1' : '0') << '\t'
            << WideToUtf8(entry.lastModified) << "\n";
    }

    return static_cast<bool>(stream);
}

// RegisterPieceHierarchyEntry の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::RegisterPieceHierarchyEntry(const std::wstring& path, bool isCompleted)
{
    EDITOR_PROFILE_FUNCTION();
    return RegisterPieceHierarchyEntry(path, isCompleted, std::wstring());
}

// RegisterPieceHierarchyEntry の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::RegisterPieceHierarchyEntry(const std::wstring& path, bool isCompleted, const std::wstring& lastModified)
{
    EDITOR_PROFILE_FUNCTION();
    // normalizedPath は NormalizePieceHierarchyPath から取得した normalized パス。NormalizePathSeparators に渡すときに使う。
    const std::wstring normalizedPath = NormalizePieceHierarchyPath(path);
    // normalizedKey は ToLowerWide から取得した normalized キー。後続処理を続けられるか判定するために使う。
    const std::wstring normalizedKey = ToLowerWide(NormalizePathSeparators(normalizedPath));
    // fileName は EnsureJsonFileName から取得した ファイル 名前。処理に合わせて更新する。
    const std::wstring fileName = EnsureJsonFileName(GetFileNamePart(normalizedPath));

    // 対象コレクションの各要素を順に処理します。
    for (PieceHierarchyEntry& entry : m_pieceHierarchyEntries)
    {
        // 条件に該当する場合は、後続処理に必要な値を準備します。
        if (ToLowerWide(NormalizePathSeparators(entry.relativePath)) == normalizedKey)
        {
            // nextLastModified は 次 末尾 Modifiedを保持し、関連する処理で状態や値を参照するために使う。
            const std::wstring nextLastModified = lastModified.empty() ? entry.lastModified : lastModified;
            // changed は changedのフラグ。条件分岐の切り替えに使う。
            const bool changed = entry.fileName != fileName ||
                entry.relativePath != normalizedPath ||
                entry.isCompleted != isCompleted ||
                entry.lastModified != nextLastModified;
            entry.fileName = fileName;
            entry.relativePath = normalizedPath;
            entry.isCompleted = isCompleted;
            entry.lastModified = nextLastModified;

            if (changed)
            {
                m_pieceHierarchyDisplayDirty = true;
            }

            return changed;
        }
    }

    // entryを用意する。
    // entry は entryを保持し、NormalizePathSeparators に渡すときに使う。
    PieceHierarchyEntry entry;
    entry.fileName = fileName;
    entry.relativePath = normalizedPath;
    entry.isCompleted = isCompleted;
    entry.lastModified = lastModified;
    entry.insertionOrder = m_nextPieceHierarchyInsertionOrder++;
    m_pieceHierarchyEntries.push_back(entry);
    m_pieceHierarchyDisplayDirty = true;
    return true;
}

// 小ステージ Hierarchy Entryを取り除く。
bool SceneNarakuPieceEditor::RemovePieceHierarchyEntry(const std::wstring& path)
{
    EDITOR_PROFILE_FUNCTION();
    // normalizedKey は ToLowerWide から取得した normalized キー。処理結果として呼び出し元に返す。
    const std::wstring normalizedKey = ToLowerWide(NormalizePathSeparators(NormalizePieceHierarchyPath(path)));
    // it は remove_if から取得した it。後続処理を続けられるか判定するために使う。
    const auto it = std::remove_if(
        m_pieceHierarchyEntries.begin(),
        m_pieceHierarchyEntries.end(),
        [&normalizedKey](const PieceHierarchyEntry& entry)
        {
            return ToLowerWide(NormalizePathSeparators(entry.relativePath)) == normalizedKey;
        });
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (it == m_pieceHierarchyEntries.end())
    {
        return false;
    }

    // eraseを処理する。
    m_pieceHierarchyEntries.erase(it, m_pieceHierarchyEntries.end());
    m_pieceHierarchyDisplayDirty = true;
    return true;
}

// 小ステージ Hierarchy Entryを検索する。
SceneNarakuPieceEditor::PieceHierarchyEntry* SceneNarakuPieceEditor::FindPieceHierarchyEntry(const std::wstring& path)
{
    EDITOR_PROFILE_FUNCTION();
    // normalizedKey は ToLowerWide から取得した normalized キー。後続処理を続けられるか判定するために使う。
    const std::wstring normalizedKey = ToLowerWide(NormalizePathSeparators(NormalizePieceHierarchyPath(path)));

    // 対象コレクションの各要素を順に処理します。
    for (PieceHierarchyEntry& entry : m_pieceHierarchyEntries)
    {
        // 条件に該当する場合は、現在の処理をここで終了します。
        if (ToLowerWide(NormalizePathSeparators(entry.relativePath)) == normalizedKey)
        {
            return &entry;
        }
    }

    return nullptr;
}

// Sorted 小ステージ Hierarchy Entriesを組み立てる。
std::vector<const SceneNarakuPieceEditor::PieceHierarchyEntry*> SceneNarakuPieceEditor::BuildSortedPieceHierarchyEntries() const
{
    EDITOR_PROFILE_FUNCTION();
    // entries は entriesを保持し、処理結果として呼び出し元へ返す。
    std::vector<const PieceHierarchyEntry*> entries;
    entries.reserve(m_pieceHierarchyEntries.size());

    // 対象コレクションの各要素を順に処理します。
    for (const PieceHierarchyEntry& entry : m_pieceHierarchyEntries)
    {
        entries.push_back(&entry);
    }

    // comparatorを用意する。
    // comparator は comparatorを保持し、sort に渡すときに使う。
    auto comparator = [this](const PieceHierarchyEntry* lhs, const PieceHierarchyEntry* rhs)
    {
        // 値の種類に対応する処理を選択します。
        switch (m_pieceHierarchySortMode)
        {
        case PieceHierarchySortMode::LastModified:
            // 条件に該当する場合は、現在の処理をここで終了します。
            if (lhs->lastModified != rhs->lastModified)
            {
                return lhs->lastModified < rhs->lastModified;
            }

            break;
        case PieceHierarchySortMode::FileName:
            // 条件に該当する場合は、現在の処理をここで終了します。
            if (lhs->fileName != rhs->fileName)
            {
                return lhs->fileName < rhs->fileName;
            }

            break;
        case PieceHierarchySortMode::Insertion:
        default:
            // 条件に該当する場合は、現在の処理をここで終了します。
            if (lhs->insertionOrder != rhs->insertionOrder)
            {
                return lhs->insertionOrder < rhs->insertionOrder;
            }

            break;
        }

        // lhs->relativePath < rhs->relativePathを返す。
        return lhs->relativePath < rhs->relativePath;
    };
    std::sort(entries.begin(), entries.end(), comparator);

    // 条件に該当する場合は、`std::reverse` の処理を実行します。
    if (m_pieceHierarchySortDescending)
    {
        std::reverse(entries.begin(), entries.end());
    }

    return entries;
}

// 小ステージ Hierarchy Display Cacheを再構築する。
void SceneNarakuPieceEditor::RebuildPieceHierarchyDisplayCache()
{
    EDITOR_PROFILE_FUNCTION();
    m_pieceHierarchyDisplayEntries.clear();
    m_pieceHierarchyDisplayEntries.reserve(m_pieceHierarchyEntries.size());

    // sortedEntriesを用意する。
    // sortedEntries は BuildSortedPieceHierarchyEntries から取得した sortedEntries。後続の計算や参照に使う。
    const std::vector<const PieceHierarchyEntry*> sortedEntries = BuildSortedPieceHierarchyEntries();

    // sortedEntriesの要素数分を順に処理する。各回で displayEntry.sourceIndexを更新する。displayEntry.normalizedRelativePathを更新する。
    for (const PieceHierarchyEntry* entry : sortedEntries)
    {
        // displayEntry は displayEntryを作業値として保持し、処理中に更新する。
        PieceHierarchyDisplayEntry displayEntry;
        displayEntry.sourceIndex = static_cast<size_t>(entry - m_pieceHierarchyEntries.data());
        displayEntry.normalizedRelativePath = ToLowerWide(NormalizePathSeparators(entry->relativePath));
        // prefix は prefixを保持し、WideToUtf8 に渡すときに使う。
        const std::wstring prefix =
            L"[" + BuildHierarchyDateLabel(entry->lastModified) + L" : " +
            (entry->isCompleted ? L"完成" : L"下書き") + L"] ";
        displayEntry.label = WideToUtf8(prefix + entry->fileName);
        displayEntry.tooltip = WideToUtf8(entry->relativePath);
        m_pieceHierarchyDisplayEntries.push_back(std::move(displayEntry));
    }

    // 小ステージ Hierarchy Display Dirtyを更新する。
    m_pieceHierarchyDisplayDirty = false;
}

// Hierarchy_Date_Labelを組み立てる。
std::wstring SceneNarakuPieceEditor::BuildHierarchyDateLabel(const std::wstring& lastModified) const
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (lastModified.size() >= 10)
    {
        return lastModified.substr(0, 10);
    }

    return L"未記録";
}

// Missing_Hierarchy_Entryに対応する入力やイベントを処理する。
void SceneNarakuPieceEditor::HandleMissingHierarchyEntry(const PieceHierarchyEntry& entry)
{
    EDITOR_PROFILE_FUNCTION();
    // message は messageを保持し、MessageBoxW に渡すときに使う。
    const std::wstring message =
        entry.fileName + L" の読込に失敗しました。Hierarchyから削除しますか?";
    // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
    const int result = ::MessageBoxW(::GetActiveWindow(), message.c_str(), L"PieceEditor", MB_ICONWARNING | MB_YESNO);

    // 条件に該当する場合は、`RemovePieceHierarchyEntry` の処理を実行します。
    if (result == IDYES)
    {
        RemovePieceHierarchyEntry(entry.relativePath);
        SavePieceHierarchyEntries();
        SetMessage(u8"読込不能なHierarchy項目を削除しました");
        return;
    }

    // 保存 ファイル Nameを更新する。
    m_saveFileName = EnsureJsonFileName(entry.fileName);
    m_saveAsDraft = !entry.isCompleted;
    // normalizedEntryPath は ToLowerWide から取得した normalized Entry パス。後続の計算や参照に使う。
    const std::wstring normalizedEntryPath = ToLowerWide(NormalizePathSeparators(entry.relativePath));
    // isSurfaceEntry は isSurfaceEntryのフラグ。CreateNewPiece に渡す判定値として使う。
    const bool isSurfaceEntry = normalizedEntryPath.find(L"/surface/") != std::wstring::npos;
    CreateNewPiece(
        m_saveFileName,
        isSurfaceEntry ? NarakuPiece::SizePreset::Size8x8 : NarakuPiece::SizePreset::Size16x16);
    m_saveAsDraft = !entry.isCompleted;
    SyncSaveFileNameInput();

    // 条件に該当する場合は、`m_piece.lastModified` の状態を更新します。
    if (!entry.lastModified.empty())
    {
        m_piece.lastModified = WideToUtf8(entry.lastModified);
    }

    SetMessage(u8"読込不能のため同名新規ピース状態へ移行しました");
}

// RegisterCurrentPieceToHierarchy の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::RegisterCurrentPieceToHierarchy()
{
    EDITOR_PROFILE_FUNCTION();
    CommitSaveFileNameInput();

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (m_saveFileName.empty())
    {
        SetMessage(u8"登録対象の保存ファイル名が未設定です");
        return false;
    }

    // 対象 パスを用意する。
    // targetPath は GetCurrentSaveTargetPath から取得した 対象 パス。RegisterPieceHierarchyEntry に渡すときに使う。
    const std::wstring targetPath = GetCurrentSaveTargetPath();
    // changed は changedのフラグ。SetMessage に渡す判定値として使う。
    const bool changed = RegisterPieceHierarchyEntry(targetPath, !m_saveAsDraft, Utf8ToWide(m_piece.lastModified));

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!SavePieceHierarchyEntries())
    {
        SetMessage(u8"Hierarchy登録ファイルの保存に失敗しました");
        return false;
    }

    // Messageを設定する。
    SetMessage(changed ? u8"現在のピースをHierarchyへ登録しました" : u8"現在のピースのHierarchy登録情報を更新しました");
    return true;
}


