#pragma once

#include "NarakuPieceData.h"

#include <cstddef>
#include <vector>

/**
 * @brief ピースエディタのUndo/Redo履歴と選択状態のスナップショットを管理します。
 */
class NarakuPieceEditorHistory
{
public:
    struct VertexSelection
    {
        /// x は X座標を保持し、関連する処理で状態や値を参照するために使う。
        int x = 0;
        /// z は Z座標を保持し、関連する処理で状態や値を参照するために使う。
        int z = 0;
    };

    struct CellSelection
    {
        /// x は X座標を保持し、関連する処理で状態や値を参照するために使う。
        int x = 0;
        /// z は Z座標を保持し、関連する処理で状態や値を参照するために使う。
        int z = 0;
    };

    enum class EditMode
    {
        Height,
        GridObject,
        EnvironmentObject,
    };

    enum class TerrainSelectionMode
    {
        Vertex,
        Cell,
    };

    enum class GridObjectTool
    {
        MiningPoint,
        FishingPoint,
        RopeTop,
        RopeBottom,
        StartReturn,
        LayerRopePoint,
        LayerLoadPoint,
        HoleRope,
        Water,
    };

    enum class GridObjectKind
    {
        None,
        MiningPoint,
        FishingPoint,
        Rope,
        StartReturn,
        LayerRopePoint,
        LayerLoadPoint,
        HoleRope,
    };

    struct Snapshot
    {
        /// piece は 小ステージを保持し、関連する処理で状態や値を参照するために使う。
        NarakuPiece::PieceData piece;
        /// selectedX は 選択 X座標を保持し、関連する処理で状態や値を参照するために使う。
        int selectedX = 0;
        /// selectedZ は 選択 Z座標を保持し、関連する処理で状態や値を参照するために使う。
        int selectedZ = 0;
        /// selectedVertices は 選択 頂点一覧の一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<VertexSelection> selectedVertices;
        /// editMode は edit モードを保持し、関連する処理で状態や値を参照するために使う。
        EditMode editMode = EditMode::Height;
        /// terrainSelectionMode は 地形 Selection モードを保持し、関連する処理で状態や値を参照するために使う。
        TerrainSelectionMode terrainSelectionMode = TerrainSelectionMode::Vertex;
        /// selectedCellX は 選択 セル X座標を保持し、関連する処理で状態や値を参照するために使う。
        int selectedCellX = -1;
        /// selectedCellZ は 選択 セル Z座標を保持し、関連する処理で状態や値を参照するために使う。
        int selectedCellZ = -1;
        /// selectedCells は 選択 Cellsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<CellSelection> selectedCells;
        /// gridObjectTool は grid オブジェクト Toolを保持し、関連する処理で状態や値を参照するために使う。
        GridObjectTool gridObjectTool = GridObjectTool::MiningPoint;
        /// selectedGridObjectKind は 選択 Grid オブジェクト Kindを保持し、関連する処理で状態や値を参照するために使う。
        GridObjectKind selectedGridObjectKind = GridObjectKind::None;
        /// selectedMiningPointIndex は 選択 Mining 地点 インデックスを保持し、一覧から対象を特定するために使う。
        int selectedMiningPointIndex = -1;
        /// selectedFishingPointIndex は 選択 Fishing 地点 インデックスを保持し、一覧から対象を特定するために使う。
        int selectedFishingPointIndex = -1;
        /// selectedEnvironmentObjectIndex は 選択 環境 オブジェクト インデックスを保持し、一覧から対象を特定するために使う。
        int selectedEnvironmentObjectIndex = -1;
    };

    /// @brief Pushを処理する。
    void Push(const Snapshot& snapshot);
    /// @brief Undoの条件を満たす場合に処理する。
    bool TryUndo(const Snapshot& currentSnapshot, Snapshot& outSnapshot);
    /// @brief Redoの条件を満たす場合に処理する。
    bool TryRedo(const Snapshot& currentSnapshot, Snapshot& outSnapshot);
    /// @brief Clearを処理する。
    void Clear();

    /// @brief Undoが可能か判定する。
    bool CanUndo() const;
    /// @brief Redoが可能か判定する。
    bool CanRedo() const;
    /// @brief Undo 件数を取得する。
    size_t GetUndoCount() const;
    /// @brief Redo 件数を取得する。
    size_t GetRedoCount() const;

private:
    /// kMaximumHistoryCount は k 最大 History 件数の固定値。対応する処理の既定値や計算の基準にする。
    static constexpr size_t kMaximumHistoryCount = 64;

    /// @brief Trimを処理する。
    static void Trim(std::vector<Snapshot>& stack);

    /// m_undoStack は m_undoStackの一覧。対応する要素を取り出すときや順番に処理するときに使う。
    std::vector<Snapshot> m_undoStack;
    /// m_redoStack は m_redoStackの一覧。対応する要素を取り出すときや順番に処理するときに使う。
    std::vector<Snapshot> m_redoStack;
};
