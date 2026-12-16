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

using namespace DirectX;
#include "NarakuPieceEditorInternal.h"

// 有効 床 Heights()を取得する。
std::vector<float>& SceneNarakuPieceEditor::GetActiveFloorHeights()
{
    if (m_activeFloorLayer <= 0 || m_activeFloorLayer > static_cast<int>(m_piece.additionalFloorLayers.size())) return m_piece.heights;
    return m_piece.additionalFloorLayers[static_cast<size_t>(m_activeFloorLayer - 1)].heights;
}

// 有効 床 Heights() constを取得する。
const std::vector<float>& SceneNarakuPieceEditor::GetActiveFloorHeights() const
{
    if (m_activeFloorLayer <= 0 || m_activeFloorLayer > static_cast<int>(m_piece.additionalFloorLayers.size())) return m_piece.heights;
    return m_piece.additionalFloorLayers[static_cast<size_t>(m_activeFloorLayer - 1)].heights;
}

// 有効 床 Cells()を取得する。
std::vector<NarakuPiece::CellData>& SceneNarakuPieceEditor::GetActiveFloorCells()
{
    if (m_activeFloorLayer <= 0 || m_activeFloorLayer > static_cast<int>(m_piece.additionalFloorLayers.size())) return m_piece.cells;
    return m_piece.additionalFloorLayers[static_cast<size_t>(m_activeFloorLayer - 1)].cells;
}

// 有効 床 Cells() constを取得する。
const std::vector<NarakuPiece::CellData>& SceneNarakuPieceEditor::GetActiveFloorCells() const
{
    if (m_activeFloorLayer <= 0 || m_activeFloorLayer > static_cast<int>(m_piece.additionalFloorLayers.size())) return m_piece.cells;
    return m_piece.additionalFloorLayers[static_cast<size_t>(m_activeFloorLayer - 1)].cells;
}

// 有効 床 Base 高さを取得する。
float SceneNarakuPieceEditor::GetActiveFloorBaseHeight() const
{
    if (m_activeFloorLayer <= 0 || m_activeFloorLayer > static_cast<int>(m_piece.additionalFloorLayers.size())) return 0.0f;
    return m_piece.additionalFloorLayers[static_cast<size_t>(m_activeFloorLayer - 1)].baseHeight;
}

// 有効 床 レイヤー IDを取得する。
int SceneNarakuPieceEditor::GetActiveFloorLayerId() const
{
    if (m_activeFloorLayer <= 0 || m_activeFloorLayer > static_cast<int>(m_piece.additionalFloorLayers.size())) return 0;
    return m_piece.additionalFloorLayers[static_cast<size_t>(m_activeFloorLayer - 1)].id;
}

// 高さ インデックスを取得する。
int SceneNarakuPieceEditor::GetHeightIndex(int x, int z) const
{
    return z * m_piece.gridWidth + x;
}

// Valid 頂点に該当するか判定する。
bool SceneNarakuPieceEditor::IsValidVertex(int x, int z) const
{
    return x >= 0 && z >= 0 && x < m_piece.gridWidth && z < m_piece.gridDepth;
}

// 高さを取得する。
float SceneNarakuPieceEditor::GetHeight(int x, int z) const
{
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidVertex(x, z))
    {
        return 0.0f;
    }

    // インデックスを用意する。
    // index は インデックスを保持し、配列や一覧の参照位置を指定する。
    const int index = GetHeightIndex(x, z);
    // 条件に該当する場合は、現在の処理をここで終了します。
    const std::vector<float>& heights = GetActiveFloorHeights();

    if (index < 0 || index >= static_cast<int>(heights.size()))
    {
        return 0.0f;
    }

    // heights[static_cast<size_t>(index)] + GetActiveFloorBaseHeight()を返す。
    return heights[static_cast<size_t>(index)] + GetActiveFloorBaseHeight();
}

// 高さを設定する。
void SceneNarakuPieceEditor::SetHeight(int x, int z, float height)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidVertex(x, z))
    {
        return;
    }

    // インデックスを用意する。
    // index は インデックスを保持し、配列や一覧の参照位置を指定する。
    const int index = GetHeightIndex(x, z);
    // 条件に該当する場合は、現在の処理をここで終了します。
    std::vector<float>& heights = GetActiveFloorHeights();

    if (index < 0 || index >= static_cast<int>(heights.size()))
    {
        return;
    }

    // base 高さを用意する。
    // baseHeight は GetActiveFloorBaseHeight から取得した base 高さ。ClampFloat に渡すときに使う。
    const float baseHeight = GetActiveFloorBaseHeight();
    // clampedWorldHeight は ClampFloat から取得した clamped World 高さ。ClampFloat に渡すときに使う。
    const float clampedWorldHeight = ClampFloat(height, -60.0f, 60.0f);
    heights[static_cast<size_t>(index)] = ClampFloat(clampedWorldHeight - baseHeight, -20.0f, 20.0f);
    MarkPieceDirty();
}

// 床 Cellsを取得する。
const std::vector<NarakuPiece::CellData>* SceneNarakuPieceEditor::GetFloorCells(int floorLayerId) const
{
    if (floorLayerId == 0) return &m_piece.cells;
    // found は find_if から取得した found。処理結果として呼び出し元に返す。
    const auto found = std::find_if(m_piece.additionalFloorLayers.begin(), m_piece.additionalFloorLayers.end(),
        [floorLayerId](const NarakuPiece::FloorLayerData& floor) { return floor.id == floorLayerId; });
    return found == m_piece.additionalFloorLayers.end() ? nullptr : &found->cells;
}

// 床 Heightsを取得する。
const std::vector<float>* SceneNarakuPieceEditor::GetFloorHeights(int floorLayerId) const
{
    if (floorLayerId == 0) return &m_piece.heights;
    // found は find_if から取得した found。処理結果として呼び出し元に返す。
    const auto found = std::find_if(m_piece.additionalFloorLayers.begin(), m_piece.additionalFloorLayers.end(),
        [floorLayerId](const NarakuPiece::FloorLayerData& floor) { return floor.id == floorLayerId; });
    return found == m_piece.additionalFloorLayers.end() ? nullptr : &found->heights;
}

// 床 Base 高さを取得する。
float SceneNarakuPieceEditor::GetFloorBaseHeight(int floorLayerId) const
{
    if (floorLayerId == 0) return 0.0f;
    // found は find_if から取得した found。処理結果として呼び出し元に返す。
    const auto found = std::find_if(m_piece.additionalFloorLayers.begin(), m_piece.additionalFloorLayers.end(),
        [floorLayerId](const NarakuPiece::FloorLayerData& floor) { return floor.id == floorLayerId; });
    return found == m_piece.additionalFloorLayers.end() ? 0.0f : found->baseHeight;
}

// 床 高さを取得する。
float SceneNarakuPieceEditor::GetFloorHeight(int floorLayerId, int x, int z) const
{
    if (!IsValidVertex(x, z)) return 0.0f;
    // heights は GetFloorHeights から取得した heights。処理結果として呼び出し元に返す。
    const std::vector<float>* heights = GetFloorHeights(floorLayerId);
    // index は インデックスを保持し、配列や一覧の参照位置を指定する。
    const int index = GetHeightIndex(x, z);

    if (heights == nullptr || index < 0 || index >= static_cast<int>(heights->size())) return 0.0f;
    return GetFloorBaseHeight(floorLayerId) + (*heights)[static_cast<size_t>(index)];
}

// 別の床へ歩いて渡れるかを頂点の高さで判定する。
// 同じセルなら四隅、隣接セルなら境界の両端を比較し、最大差が許容範囲に収まるかを返す。
bool SceneNarakuPieceEditor::IsWalkFloorConnectionGeometryValid(
    const NarakuPiece::FloorConnectionData& connection,
    float* outMaximumHeightDifference) const
{
    if (outMaximumHeightDifference != nullptr) *outMaximumHeightDifference = 0.0f;
    if (connection.type != NarakuPiece::FloorConnectionType::Walk) return true;
    if (connection.fromFloorLayerId == connection.toFloorLayerId) return false;

    // XとZのセル差から、同じセル同士か、辺を共有する隣接セルかを調べる。
    // 斜めや離れたセルには共通辺がないため、歩いて渡る接続として検証できない。
    const int deltaX = connection.toCell.x - connection.fromCell.x;
    // deltaZ は 差分 Z座標を保持し、条件を満たすか判定するために使う。
    const int deltaZ = connection.toCell.z - connection.fromCell.z;

    if (std::abs(deltaX) + std::abs(deltaZ) > 1) return false;

    // 比較した頂点のうち一番大きい高さ差を残す。平均では見逃す片側だけの段差もここで検出する。
    float maximumDifference = 0.0f;
    // compareVertex は compare 頂点を保持し、関連する処理で状態や値を参照するために使う。
    const auto compareVertex = [&](int fromX, int fromZ, int toX, int toZ)
    {
        maximumDifference = std::max(maximumDifference, std::fabs(
            GetFloorHeight(connection.fromFloorLayerId, fromX, fromZ) -
            GetFloorHeight(connection.toFloorLayerId, toX, toZ)));
    };

    if (deltaX == 0 && deltaZ == 0)
    {
        compareVertex(connection.fromCell.x, connection.fromCell.z, connection.toCell.x, connection.toCell.z);
        compareVertex(connection.fromCell.x + 1, connection.fromCell.z, connection.toCell.x + 1, connection.toCell.z);
        compareVertex(connection.fromCell.x, connection.fromCell.z + 1, connection.toCell.x, connection.toCell.z + 1);
        compareVertex(connection.fromCell.x + 1, connection.fromCell.z + 1, connection.toCell.x + 1, connection.toCell.z + 1);
    }
    else if (deltaX == 1)
    {
        compareVertex(connection.fromCell.x + 1, connection.fromCell.z, connection.toCell.x, connection.toCell.z);
        compareVertex(connection.fromCell.x + 1, connection.fromCell.z + 1, connection.toCell.x, connection.toCell.z + 1);
    }
    else if (deltaX == -1)
    {
        compareVertex(connection.fromCell.x, connection.fromCell.z, connection.toCell.x + 1, connection.toCell.z);
        compareVertex(connection.fromCell.x, connection.fromCell.z + 1, connection.toCell.x + 1, connection.toCell.z + 1);
    }
    else if (deltaZ == 1)
    {
        compareVertex(connection.fromCell.x, connection.fromCell.z + 1, connection.toCell.x, connection.toCell.z);
        compareVertex(connection.fromCell.x + 1, connection.fromCell.z + 1, connection.toCell.x + 1, connection.toCell.z);
    }
    else
    {
        compareVertex(connection.fromCell.x, connection.fromCell.z, connection.toCell.x, connection.toCell.z + 1);
        compareVertex(connection.fromCell.x + 1, connection.fromCell.z, connection.toCell.x + 1, connection.toCell.z + 1);
    }

    // 条件 (outMaximumHeightDifference != nullptr) を確認する。
    if (outMaximumHeightDifference != nullptr) *outMaximumHeightDifference = maximumDifference;
    return maximumDifference < 0.55f;
}

// 床 頂点 ワールド 位置を取得する。
XMFLOAT3 SceneNarakuPieceEditor::GetFloorVertexWorldPosition(int floorLayerId, int x, int z) const
{
    // offsetX は オフセット X座標を保持し、処理結果として呼び出し元へ返す。
    const float offsetX = (static_cast<float>(m_piece.gridWidth - 1) * m_piece.cellSize) * 0.5f;
    // offsetZ は オフセット Z座標を保持し、処理結果として呼び出し元へ返す。
    const float offsetZ = (static_cast<float>(m_piece.gridDepth - 1) * m_piece.cellSize) * 0.5f;
    return { static_cast<float>(x) * m_piece.cellSize - offsetX, GetFloorHeight(floorLayerId, x, z),
        static_cast<float>(z) * m_piece.cellSize - offsetZ };
}

// 床 セル ワールド 位置を取得する。
XMFLOAT3 SceneNarakuPieceEditor::GetFloorCellWorldPosition(int floorLayerId, int cellX, int cellZ) const
{
    // p00 は GetFloorVertexWorldPosition から取得した p00。後続の計算や参照に使う。
    const XMFLOAT3 p00 = GetFloorVertexWorldPosition(floorLayerId, cellX, cellZ);
    // p10 は GetFloorVertexWorldPosition から取得した p10。後続の計算や参照に使う。
    const XMFLOAT3 p10 = GetFloorVertexWorldPosition(floorLayerId, cellX + 1, cellZ);
    // p01 は GetFloorVertexWorldPosition から取得した p01。後続の計算や参照に使う。
    const XMFLOAT3 p01 = GetFloorVertexWorldPosition(floorLayerId, cellX, cellZ + 1);
    // p11 は GetFloorVertexWorldPosition から取得した p11。処理結果として呼び出し元に返す。
    const XMFLOAT3 p11 = GetFloorVertexWorldPosition(floorLayerId, cellX + 1, cellZ + 1);
    return { (p00.x + p10.x + p01.x + p11.x) * 0.25f,
        (p00.y + p10.y + p01.y + p11.y) * 0.25f,
        (p00.z + p10.z + p01.z + p11.z) * 0.25f };
}

// 頂点 ワールド 位置を取得する。
XMFLOAT3 SceneNarakuPieceEditor::GetVertexWorldPosition(int x, int z) const
{
    // offsetX は オフセット X座標を保持し、処理結果として呼び出し元へ返す。
    const float offsetX = (static_cast<float>(m_piece.gridWidth - 1) * m_piece.cellSize) * 0.5f;
    // offsetZ は オフセット Z座標を保持し、処理結果として呼び出し元へ返す。
    const float offsetZ = (static_cast<float>(m_piece.gridDepth - 1) * m_piece.cellSize) * 0.5f;
    return
    {
        static_cast<float>(x) * m_piece.cellSize - offsetX,
        GetHeight(x, z),
        static_cast<float>(z) * m_piece.cellSize - offsetZ
    };
}

// セル ワールド 位置を取得する。
XMFLOAT3 SceneNarakuPieceEditor::GetCellWorldPosition(int cellX, int cellZ) const
{
    // p00 は GetVertexWorldPosition から取得した p00。後続の計算や参照に使う。
    const XMFLOAT3 p00 = GetVertexWorldPosition(cellX, cellZ);
    // p10 は GetVertexWorldPosition から取得した p10。後続の計算や参照に使う。
    const XMFLOAT3 p10 = GetVertexWorldPosition(cellX + 1, cellZ);
    // p01 は GetVertexWorldPosition から取得した p01。後続の計算や参照に使う。
    const XMFLOAT3 p01 = GetVertexWorldPosition(cellX, cellZ + 1);
    // p11 は GetVertexWorldPosition から取得した p11。処理結果として呼び出し元に返す。
    const XMFLOAT3 p11 = GetVertexWorldPosition(cellX + 1, cellZ + 1);
    return
    {
        (p00.x + p10.x + p01.x + p11.x) * 0.25f,
        (p00.y + p10.y + p01.y + p11.y) * 0.25f,
        (p00.z + p10.z + p01.z + p11.z) * 0.25f
    };
}

// Valid セルに該当するか判定する。
bool SceneNarakuPieceEditor::IsValidCell(int cellX, int cellZ) const
{
    return cellX >= 0 && cellZ >= 0 &&
        cellX < std::max(0, m_piece.gridWidth - 1) &&
        cellZ < std::max(0, m_piece.gridDepth - 1);
}

// セル インデックスを取得する。
int SceneNarakuPieceEditor::GetCellIndex(int cellX, int cellZ) const
{
    return cellZ * std::max(0, m_piece.gridWidth - 1) + cellX;
}

// セル データを取得する。
NarakuPiece::CellData* SceneNarakuPieceEditor::GetCellData(int cellX, int cellZ)
{
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidCell(cellX, cellZ))
    {
        return nullptr;
    }

    // インデックスを用意する。
    // index は インデックスを保持し、配列や一覧の参照位置を指定する。
    const int index = GetCellIndex(cellX, cellZ);
    // 条件に該当する場合は、現在の処理をここで終了します。
    std::vector<NarakuPiece::CellData>& cells = GetActiveFloorCells();

    if (index < 0 || index >= static_cast<int>(cells.size()))
    {
        return nullptr;
    }

    // &cells[static_cast<size_t>(index)]を返す。
    return &cells[static_cast<size_t>(index)];
}

// セル データを取得する。
const NarakuPiece::CellData* SceneNarakuPieceEditor::GetCellData(int cellX, int cellZ) const
{
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidCell(cellX, cellZ))
    {
        return nullptr;
    }

    // インデックスを用意する。
    // index は インデックスを保持し、配列や一覧の参照位置を指定する。
    const int index = GetCellIndex(cellX, cellZ);
    // 条件に該当する場合は、現在の処理をここで終了します。
    const std::vector<NarakuPiece::CellData>& cells = GetActiveFloorCells();

    if (index < 0 || index >= static_cast<int>(cells.size()))
    {
        return nullptr;
    }

    // &cells[static_cast<size_t>(index)]を返す。
    return &cells[static_cast<size_t>(index)];
}

// Fishing 地点 インデックス By セルを検索する。
int SceneNarakuPieceEditor::FindFishingPointIndexByCell(int cellX, int cellZ) const
{
    // m_piece.fishingPointsの要素数分を順に処理する。
    for (size_t index = 0; index < m_piece.fishingPoints.size(); ++index)
        if (m_piece.fishingPoints[index].floorLayerId == GetActiveFloorLayerId() &&
            m_piece.fishingPoints[index].shoreCell.x == cellX && m_piece.fishingPoints[index].shoreCell.z == cellZ)
            return static_cast<int>(index);
    return -1;
}

// Fishing 地点 水場 セルに該当するか判定する。
bool SceneNarakuPieceEditor::IsFishingPointWaterCell(int cellX, int cellZ) const
{
    return std::any_of(m_piece.fishingPoints.begin(), m_piece.fishingPoints.end(),
        [this, cellX, cellZ](const NarakuPiece::FishingPointData& point)
        {
            return point.floorLayerId == GetActiveFloorLayerId() &&
                point.waterCell.x == cellX && point.waterCell.z == cellZ;
        });
}

// Change Fishing セル 水場 深度が可能か判定する。
bool SceneNarakuPieceEditor::CanChangeFishingCellWaterDepth(
    int cellX,
    int cellZ,
    NarakuPiece::WaterDepth waterDepth,
    std::string& outMessage) const
{
    if (FindFishingPointIndexByCell(cellX, cellZ) >= 0 &&
        waterDepth != NarakuPiece::WaterDepth::None &&
        waterDepth != NarakuPiece::WaterDepth::Puddle)
    {
        outMessage = u8"釣り地点の岸は陸地または溜りである必要があるため、水場属性を変更できません";
        return false;
    }

    if (IsFishingPointWaterCell(cellX, cellZ) &&
        waterDepth != NarakuPiece::WaterDepth::Pond &&
        waterDepth != NarakuPiece::WaterDepth::Lake)
    {
        outMessage = u8"釣り地点の対象水面は池または湖である必要があるため、水場属性を変更できません";
        return false;
    }

    return true;
}

// 採掘 地点 インデックス By セルを検索する。
int SceneNarakuPieceEditor::FindMiningPointIndexByCell(int cellX, int cellZ) const
{
    EDITOR_PROFILE_FUNCTION();

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (size_t index = 0; index < m_piece.miningPoints.size(); ++index)
    {
        const NarakuPiece::MiningPointData& point = m_piece.miningPoints[index];

        // 条件に該当する場合は、現在の処理をここで終了します。
        if (point.floorLayerId == GetActiveFloorLayerId() &&
            point.cell.x == cellX && point.cell.z == cellZ)
        {
            return static_cast<int>(index);
        }
    }

    // -1を返す。
    return -1;
}

// 採掘 地点 IDを生成する。
std::string SceneNarakuPieceEditor::GenerateMiningPointId() const
{
    EDITOR_PROFILE_FUNCTION();
    // maxNumber は 最大 Numberを保持し、snprintf に渡すときに使う。
    int maxNumber = 0;

    // 対象コレクションの各要素を順に処理します。
    for (const NarakuPiece::MiningPointData& point : m_piece.miningPoints)
    {
        // number は numberを保持し、条件を満たすか判定するために使う。
        int number = 0;

        // 条件に該当する場合は、`maxNumber` の状態を更新します。
        if (sscanf_s(point.id.c_str(), "mining_%d", &number) == 1)
        {
            maxNumber = std::max(maxNumber, number);
        }
    }

    // buffer[32]を用意する。
    // buffer は バッファを保持し、処理結果として呼び出し元へ返す。
    char buffer[32] = {};
    std::snprintf(buffer, sizeof(buffer), "mining_%02d", maxNumber + 1);
    return buffer;
}

// Fishing 地点 IDを生成する。
std::string SceneNarakuPieceEditor::GenerateFishingPointId() const
{
    // maxNumber は 最大 Numberを保持し、snprintf に渡すときに使う。
    int maxNumber = 0;

    // m_piece.fishingPointsの要素数分を順に処理する。各回で 最大 Numberを更新する。
    for (const NarakuPiece::FishingPointData& point : m_piece.fishingPoints)
    {
        // number は numberを保持し、条件を満たすか判定するために使う。
        int number = 0;

        if (sscanf_s(point.id.c_str(), "fishing_%d", &number) == 1) maxNumber = std::max(maxNumber, number);
    }

    // buffer は バッファを保持し、処理結果として呼び出し元へ返す。
    char buffer[32] = {};
    std::snprintf(buffer, sizeof(buffer), "fishing_%02d", maxNumber + 1);
    return buffer;
}

// 地形 Selectionを空にする。
void SceneNarakuPieceEditor::ClearTerrainSelection()
{
    EDITOR_PROFILE_FUNCTION();
    m_selectedVertices.clear();
    m_selectedCells.clear();
    m_selectedX = -1;
    m_selectedZ = -1;
    m_selectedCellX = -1;
    m_selectedCellZ = -1;
    m_draggingHeight = false;
    m_dragSelecting = false;
    m_selectionDragActive = false;
}

// Grid オブジェクト Selectionを空にする。
void SceneNarakuPieceEditor::ClearGridObjectSelection()
{
    EDITOR_PROFILE_FUNCTION();
    m_selectedGridObjectKind = GridObjectKind::None;
    m_selectedMiningPointIndex = -1;
    m_selectedFishingPointIndex = -1;
}

// 採掘 地点を選択する。
void SceneNarakuPieceEditor::SelectMiningPoint(int index)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、`ClearGridObjectSelection` の処理を実行します。
    if (index < 0 || index >= static_cast<int>(m_piece.miningPoints.size()))
    {
        ClearGridObjectSelection();
        return;
    }

    // 選択済み Grid オブジェクト Kindを更新する。
    m_selectedGridObjectKind = GridObjectKind::MiningPoint;
    m_selectedMiningPointIndex = index;
    m_selectedFishingPointIndex = -1;
}

// Fishing 地点を選択する。
void SceneNarakuPieceEditor::SelectFishingPoint(int index)
{
    if (index < 0 || index >= static_cast<int>(m_piece.fishingPoints.size()))
    {
        ClearGridObjectSelection();
        return;
    }

    m_selectedGridObjectKind = GridObjectKind::FishingPoint;
    m_selectedFishingPointIndex = index;
    m_selectedMiningPointIndex = -1;
}

// ロープを選択する。
void SceneNarakuPieceEditor::SelectRope()
{
    EDITOR_PROFILE_FUNCTION();
    m_selectedGridObjectKind = GridObjectKind::Rope;
    m_selectedMiningPointIndex = -1;
    m_selectedFishingPointIndex = -1;
}

// 開始 帰還を選択する。
void SceneNarakuPieceEditor::SelectStartReturn()
{
    EDITOR_PROFILE_FUNCTION();
    m_selectedGridObjectKind = GridObjectKind::StartReturn;
    m_selectedMiningPointIndex = -1;
    m_selectedFishingPointIndex = -1;
}

// Place Grid オブジェクトが可能か判定する。
bool SceneNarakuPieceEditor::CanPlaceGridObject(GridObjectTool tool, int cellX, int cellZ, std::string& outMessage) const
{
    EDITOR_PROFILE_FUNCTION();
    // cellData は GetCellData から取得した セル データ。後続処理を続けられるか判定するために使う。
    const NarakuPiece::CellData* const cellData = GetCellData(cellX, cellZ);

    // 条件に該当する場合は、`outMessage` の状態を更新します。
    if (cellData == nullptr)
    {
        outMessage = u8"範囲内にセルがありません";
        return false;
    }

    // 条件に該当する場合は、`outMessage` の状態を更新します。
    if (cellData->deleted)
    {
        outMessage = u8"削除セルには配置できません";
        return false;
    }

    // 条件 (m_piece.isSurface && m_piece.surfaceFacility.type != NarakuPiece::SurfaceFacility など を確認する。
    if (m_piece.isSurface && m_piece.surfaceFacility.type != NarakuPiece::SurfaceFacilityType::None &&
        cellX >= m_piece.surfaceFacility.cell.x && cellX < m_piece.surfaceFacility.cell.x + 2 &&
        cellZ >= m_piece.surfaceFacility.cell.z && cellZ < m_piece.surfaceFacility.cell.z + 2)
    {
        outMessage = u8"地上施設の2x2占有セルには配置できません";
        return false;
    }

    // fishingFromPuddleを用意する。
    // fishingFromPuddle は fishingFromPuddleのフラグ。条件分岐の切り替えに使う。
    const bool fishingFromPuddle = tool == GridObjectTool::FishingPoint &&
        cellData->waterDepth == NarakuPiece::WaterDepth::Puddle;
    if (tool != GridObjectTool::Water && !fishingFromPuddle &&
        cellData->waterDepth != NarakuPiece::WaterDepth::None)
    {
        outMessage = u8"水場セルには配置できません";
        return false;
    }

    // 条件 (tool == GridObjectTool::Water && !CanChangeFishingCellWaterDepth(cellX, cellZ, m_ など を確認する。
    if (tool == GridObjectTool::Water &&
        !CanChangeFishingCellWaterDepth(cellX, cellZ, m_newWaterDepth, outMessage))
    {
        return false;
    }

    // 条件 (tool == GridObjectTool::Water && m_newWaterDepth != NarakuPiece::WaterDepth::None) を確認する。
    if (tool == GridObjectTool::Water && m_newWaterDepth != NarakuPiece::WaterDepth::None)
    {
        // hasMiningPoint は has Mining 地点のフラグ。条件分岐の切り替えに使う。
        const bool hasMiningPoint = FindMiningPointIndexByCell(cellX, cellZ) >= 0;
        // hasRopePoint は has ロープ 地点のフラグ。条件分岐の切り替えに使う。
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
        if (hasMiningPoint || hasRopePoint || hasStartReturn || hasLayerRopePoint ||
            hasLayerLoadPoint || HasEnvironmentObjectAt(cellX, cellZ))
        {
            outMessage = u8"配置物があるセルには水場属性を設定できません";
            return false;
        }
    }

    // ロープ Toolを用意する。
    // ropeTool は ロープ Toolのフラグ。条件分岐の切り替えに使う。
    const bool ropeTool = tool == GridObjectTool::RopeTop ||
        tool == GridObjectTool::RopeBottom ||
        tool == GridObjectTool::LayerRopePoint ||
        tool == GridObjectTool::HoleRope;
    // cellAttributeTool は セル Attribute Toolのフラグ。条件分岐の切り替えに使う。
    const bool cellAttributeTool = tool == GridObjectTool::Water;

    // 条件に該当する場合は、`outMessage` の状態を更新します。
    if (!ropeTool && !cellAttributeTool && HasEnvironmentObjectAt(cellX, cellZ))
    {
        outMessage = u8"環境オブジェクトと同じセルにはロープ以外を配置できません";
        return false;
    }

    // 条件 (tool != GridObjectTool::FishingPoint && tool != GridObjectTool::Water && FindFish など を確認する。
    if (tool != GridObjectTool::FishingPoint && tool != GridObjectTool::Water &&
        FindFishingPointIndexByCell(cellX, cellZ) >= 0)
    {
        outMessage = u8"釣り地点の岸セルには別の配置物を配置できません";
        return false;
    }

    // 値の種類に対応する処理を選択します。
    switch (tool)
    {
    case GridObjectTool::MiningPoint:
        if (FindFishingPointIndexByCell(cellX, cellZ) >= 0)
        {
            outMessage = u8"釣り地点と同じセルには配置できません";
            return false;
        }

        // 条件に該当する場合は、`outMessage` の状態を更新します。
        if (!cellData->miningAllowed)
        {
            outMessage = u8"このセルには採掘ポイントを配置できません";
            return false;
        }

        return true;

    case GridObjectTool::RopeTop:
    case GridObjectTool::RopeBottom:
        // 条件に該当する場合は、`outMessage` の状態を更新します。
        if (!cellData->ropeAllowed)
        {
            outMessage = u8"このセルにはロープを配置できません";
            return false;
        }

        return true;

    case GridObjectTool::StartReturn:
        // 条件に該当する場合は、`outMessage` の状態を更新します。
        if (!cellData->walkable)
        {
            outMessage = u8"このセルには開始・帰還地点を配置できません";
            return false;
        }

        return true;

    case GridObjectTool::LayerRopePoint:
        // 条件に該当する場合は、`outMessage` の状態を更新します。
        if (m_piece.layerTransition.role == NarakuPiece::LayerTransitionRole::None)
        {
            outMessage = u8"先に層間口役割を設定してください";
            return false;
        }

        // 条件に該当する場合は、`outMessage` の状態を更新します。
        if (!cellData->ropeAllowed)
        {
            outMessage = u8"このセルには層間口ロープを配置できません";
            return false;
        }

        return true;

    case GridObjectTool::LayerLoadPoint:
        // 条件に該当する場合は、`outMessage` の状態を更新します。
        if (m_piece.layerTransition.role != NarakuPiece::LayerTransitionRole::Exit)
        {
            outMessage = u8"ロード地点は層出口にだけ配置できます";
            return false;
        }

        // 条件に該当する場合は、`outMessage` の状態を更新します。
        if (!cellData->walkable)
        {
            outMessage = u8"歩行不可セルにはロード地点を配置できません";
            return false;
        }

        return true;

    case GridObjectTool::HoleRope:
    {
        if (m_piece.sublayerTag == NarakuPiece::SublayerTag::Lower)
        {
            outMessage = u8"下層には穴用ロープを配置できません";
            return false;
        }

        // dx は dxを保持し、GetCellData に渡すときに使う。
        static const int dx[] = { 0, 1, 0, -1 };
        // dz は dzを保持し、GetCellData に渡すときに使う。
        static const int dz[] = { -1, 0, 1, 0 };

        // directionが4未満の範囲を順に処理する。
        for (int direction = 0; direction < 4; ++direction)
        {
            // adjacent は GetCellData から取得した adjacent。後続処理を続けられるか判定するために使う。
            const NarakuPiece::CellData* adjacent = GetCellData(cellX + dx[direction], cellZ + dz[direction]);

            if (adjacent != nullptr && adjacent->hole) return true;
        }

        outMessage = u8"穴用ロープは段階穴に隣接する通常セルへ配置してください";
        return false;
    }

    case GridObjectTool::FishingPoint:
    {
        if (FindMiningPointIndexByCell(cellX, cellZ) >= 0)
        {
            outMessage = u8"採掘ポイントと同じセルには配置できません";
            return false;
        }

        if (!cellData->walkable)
        {
            outMessage = u8"釣り地点は歩行可能な岸セルへ配置してください";
            return false;
        }

        // dx は dxを保持し、GetCellData に渡すときに使う。
        static const int dx[] = { 1, -1, 0, 0 };
        // dz は dzを保持し、GetCellData に渡すときに使う。
        static const int dz[] = { 0, 0, 1, -1 };

        // iが4未満の範囲を順に処理する。
        for (int i = 0; i < 4; ++i)
        {
            // water は GetCellData から取得した water。後続処理を続けられるか判定するために使う。
            const NarakuPiece::CellData* water = GetCellData(cellX + dx[i], cellZ + dz[i]);

            if (water && (water->waterDepth == NarakuPiece::WaterDepth::Pond ||
                water->waterDepth == NarakuPiece::WaterDepth::Lake)) return true;
        }

        outMessage = u8"隣接する池または湖がありません";
        return false;
    }

    case GridObjectTool::Water:
        return true;

    default:
        outMessage.clear();
        return true;
    }
}

// 選択済み Grid オブジェクトを削除する。
bool SceneNarakuPieceEditor::DeleteSelectedGridObject()
{
    EDITOR_PROFILE_FUNCTION();

    // 値の種類に対応する処理を選択します。
    switch (m_selectedGridObjectKind)
    {
    case GridObjectKind::MiningPoint:
        // 条件に該当する場合は、現在の処理をここで終了します。
        if (m_selectedMiningPointIndex < 0 || m_selectedMiningPointIndex >= static_cast<int>(m_piece.miningPoints.size()))
        {
            return false;
        }

        PushUndoSnapshot();
        m_piece.miningPoints.erase(m_piece.miningPoints.begin() + m_selectedMiningPointIndex);
        ClearGridObjectSelection();
        MarkPieceDirty();
        SetMessage(u8"採掘ポイントを削除しました");
        return true;

    case GridObjectKind::FishingPoint:
        if (m_selectedFishingPointIndex < 0 || m_selectedFishingPointIndex >= static_cast<int>(m_piece.fishingPoints.size()))
            return false;
        PushUndoSnapshot();
        m_piece.fishingPoints.erase(m_piece.fishingPoints.begin() + m_selectedFishingPointIndex);
        ClearGridObjectSelection();
        MarkPieceDirty();
        SetMessage(u8"釣り地点を削除しました");
        return true;

    case GridObjectKind::Rope:
        // 条件に該当する場合は、現在の処理をここで終了します。
        if (!m_piece.rope.enabled)
        {
            return false;
        }

        PushUndoSnapshot();
        m_piece.rope.enabled = false;
        MarkPieceDirty();
        SetMessage(u8"ロープを削除しました");
        return true;

    case GridObjectKind::HoleRope:
        if (!m_piece.holeRope.enabled)
        {
            return false;
        }

        PushUndoSnapshot();
        m_piece.holeRope = {};
        ClearGridObjectSelection();
        MarkPieceDirty();
        SetMessage(u8"穴用ロープ設置を削除しました");
        return true;

    case GridObjectKind::StartReturn:
        // 条件に該当する場合は、現在の処理をここで終了します。
        if (!m_piece.startReturnCandidate.enabled)
        {
            return false;
        }

        PushUndoSnapshot();
        m_piece.startReturnCandidate.enabled = false;
        MarkPieceDirty();
        SetMessage(u8"開始・帰還地点を削除しました");
        return true;

    case GridObjectKind::LayerRopePoint:
        // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
        if (!m_piece.layerTransition.ropePointEnabled) return false;
        PushUndoSnapshot();
        m_piece.layerTransition.ropePointEnabled = false;
        ClearGridObjectSelection();
        MarkPieceDirty();
        SetMessage(u8"層間口ロープ端点を削除しました");
        return true;

    case GridObjectKind::LayerLoadPoint:
        // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
        if (!m_piece.layerTransition.loadPointEnabled) return false;
        PushUndoSnapshot();
        m_piece.layerTransition.loadPointEnabled = false;
        ClearGridObjectSelection();
        MarkPieceDirty();
        SetMessage(u8"層間口ロード地点を削除しました");
        return true;

    case GridObjectKind::None:
    default:
        return false;
    }
}



// 頂点 選択済みに該当するか判定する。
bool SceneNarakuPieceEditor::IsVertexSelected(int x, int z) const
{
    return std::any_of(
        m_selectedVertices.begin(),
        m_selectedVertices.end(),
        [&](const VertexSelection& selection)
        {
            return selection.x == x && selection.z == z;
        });
}

// セル 選択済みに該当するか判定する。
bool SceneNarakuPieceEditor::IsCellSelected(int cellX, int cellZ) const
{
    return std::any_of(
        m_selectedCells.begin(),
        m_selectedCells.end(),
        [&](const CellSelection& selection)
        {
            return selection.x == cellX && selection.z == cellZ;
        });
}

// Single 頂点を選択する。
void SceneNarakuPieceEditor::SelectSingleVertex(int x, int z)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidVertex(x, z))
    {
        return;
    }

    // 選択済み Xを更新する。
    m_selectedX = x;
    m_selectedZ = z;
    m_selectedVertices.clear();
    m_selectedVertices.push_back({ x, z });
}

// 選択済み 頂点を加える。
void SceneNarakuPieceEditor::AddSelectedVertex(int x, int z)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidVertex(x, z) || IsVertexSelected(x, z))
    {
        return;
    }

    // push_backを処理する。
    m_selectedVertices.push_back({ x, z });
}

// 選択済み 頂点を切り替える。
void SceneNarakuPieceEditor::ToggleSelectedVertex(int x, int z)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidVertex(x, z))
    {
        return;
    }

    // itを用意する。
    // it は find_if から取得した it。後続処理を続けられるか判定するために使う。
    const auto it = std::find_if(
        m_selectedVertices.begin(),
        m_selectedVertices.end(),
        [&](const VertexSelection& selection)
        {
            return selection.x == x && selection.z == z;
        });

    // 条件に該当する場合は、追加条件を確認して処理を絞り込みます。
    if (it != m_selectedVertices.end())
    {
        // 条件に該当する場合は、現在の処理をここで終了します。
        if (m_selectedVertices.size() == 1)
        {
            return;
        }

        // eraseを処理する。
        m_selectedVertices.erase(it);
    }
    else
    {
        m_selectedVertices.push_back({ x, z });
    }

    // EnsureSelectionNotEmptyを処理する。
    EnsureSelectionNotEmpty();
}

// Single セルを選択する。
void SceneNarakuPieceEditor::SelectSingleCell(int cellX, int cellZ)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidCell(cellX, cellZ))
    {
        return;
    }

    // 選択済み セル Xを更新する。
    m_selectedCellX = cellX;
    m_selectedCellZ = cellZ;
    m_selectedCells.clear();
    m_selectedCells.push_back({ cellX, cellZ });
}

// 選択済み セルを加える。
void SceneNarakuPieceEditor::AddSelectedCell(int cellX, int cellZ)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidCell(cellX, cellZ) || IsCellSelected(cellX, cellZ))
    {
        return;
    }

    // push_backを処理する。
    m_selectedCells.push_back({ cellX, cellZ });
}

// 選択済み セルを切り替える。
void SceneNarakuPieceEditor::ToggleSelectedCell(int cellX, int cellZ)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidCell(cellX, cellZ))
    {
        return;
    }

    // itを用意する。
    // it は find_if から取得した it。後続処理を続けられるか判定するために使う。
    const auto it = std::find_if(
        m_selectedCells.begin(),
        m_selectedCells.end(),
        [&](const CellSelection& selection)
        {
            return selection.x == cellX && selection.z == cellZ;
        });

    // 条件に該当する場合は、追加条件を確認して処理を絞り込みます。
    if (it != m_selectedCells.end())
    {
        // 条件に該当する場合は、現在の処理をここで終了します。
        if (m_selectedCells.size() == 1)
        {
            return;
        }

        m_selectedCells.erase(it);
    }
    else
    {
        m_selectedCells.push_back({ cellX, cellZ });
    }

    // Ensure セル Selection Validを処理する。
    EnsureCellSelectionValid();
}

// セル From 入力を選択する。
void SceneNarakuPieceEditor::SelectCellFromInput(int cellX, int cellZ, bool ctrlPressed, bool shiftPressed)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidCell(cellX, cellZ))
    {
        return;
    }

    // 選択済み セル Xを更新する。
    m_selectedCellX = cellX;
    m_selectedCellZ = cellZ;

    // 条件に該当する場合は、`ToggleSelectedCell` の処理を実行します。
    if (ctrlPressed)
    {
        ToggleSelectedCell(cellX, cellZ);
    }
    // 先の条件に該当せず、この条件を満たす場合は、`AddSelectedCell` の処理を実行します。
    else if (shiftPressed)
    {
        AddSelectedCell(cellX, cellZ);
    }
    else
    {
        SelectSingleCell(cellX, cellZ);
    }

    // Ensure セル Selection Validを処理する。
    EnsureCellSelectionValid();
}

// 頂点 From 入力を選択する。
void SceneNarakuPieceEditor::SelectVertexFromInput(int x, int z, bool ctrlPressed, bool shiftPressed)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidVertex(x, z))
    {
        return;
    }

    // 選択済み Xを更新する。
    m_selectedX = x;
    m_selectedZ = z;

    // 条件に該当する場合は、`ToggleSelectedVertex` の処理を実行します。
    if (ctrlPressed)
    {
        ToggleSelectedVertex(x, z);
    }
    // 先の条件に該当せず、この条件を満たす場合は、`AddSelectedVertex` の処理を実行します。
    else if (shiftPressed)
    {
        AddSelectedVertex(x, z);
    }
    else
    {
        SelectSingleVertex(x, z);
    }

    // EnsureSelectionNotEmptyを処理する。
    EnsureSelectionNotEmpty();
}

// Selection_Rectangleを描画する。
void SceneNarakuPieceEditor::DrawSelectionRectangle() const
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!m_dragSelecting || !m_selectionDragActive)
    {
        return;
    }

    // 最小 Client Xを用意する。
    // minClientX は 最小 Client X座標を保持し、ConvertClientToImGuiScreen に渡すときに使う。
    const long minClientX = std::min(m_selectionDragStart.x, m_selectionDragCurrent.x);
    // minClientY は 最小 Client Y座標を保持し、ConvertClientToImGuiScreen に渡すときに使う。
    const long minClientY = std::min(m_selectionDragStart.y, m_selectionDragCurrent.y);
    // maxClientX は 最大 Client X座標を保持し、ConvertClientToImGuiScreen に渡すときに使う。
    const long maxClientX = std::max(m_selectionDragStart.x, m_selectionDragCurrent.x);
    // maxClientY は 最大 Client Y座標を保持し、ConvertClientToImGuiScreen に渡すときに使う。
    const long maxClientY = std::max(m_selectionDragStart.y, m_selectionDragCurrent.y);
    // minPoint は ConvertClientToImGuiScreen から取得した 最小 地点。ImVec2 に渡すときに使う。
    const XMFLOAT2 minPoint = ConvertClientToImGuiScreen({ minClientX, minClientY });
    // maxPoint は ConvertClientToImGuiScreen から取得した 最大 地点。ImVec2 に渡すときに使う。
    const XMFLOAT2 maxPoint = ConvertClientToImGuiScreen({ maxClientX, maxClientY });

    // * const drawListを用意する。
    // drawList は GetForegroundDrawList から取得した draw 一覧。後続の計算や参照に使う。
    ImDrawList* const drawList = ImGui::GetForegroundDrawList();
    drawList->AddRectFilled(
        ImVec2(minPoint.x, minPoint.y),
        ImVec2(maxPoint.x, maxPoint.y),
        IM_COL32(80, 150, 255, 48));
    drawList->AddRect(
        ImVec2(minPoint.x, minPoint.y),
        ImVec2(maxPoint.x, maxPoint.y),
        IM_COL32(80, 150, 255, 220),
        0.0f,
        0,
        1.5f);
}

// 頂点一覧 In Screen Rectを集める。
std::vector<SceneNarakuPieceEditor::VertexSelection> SceneNarakuPieceEditor::CollectVerticesInScreenRect(POINT start, POINT end) const
{
    EDITOR_PROFILE_FUNCTION();
    // vertices は 頂点一覧を保持し、処理結果として呼び出し元へ返す。
    std::vector<VertexSelection> vertices;
    // minX は 最小 X座標を保持し、条件を満たすか判定するために使う。
    const float minX = static_cast<float>(std::min(start.x, end.x));
    // minY は 最小 Y座標を保持し、条件を満たすか判定するために使う。
    const float minY = static_cast<float>(std::min(start.y, end.y));
    // maxX は 最大 X座標を保持し、条件を満たすか判定するために使う。
    const float maxX = static_cast<float>(std::max(start.x, end.x));
    // maxY は 最大 Y座標を保持し、条件を満たすか判定するために使う。
    const float maxY = static_cast<float>(std::max(start.y, end.y));

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (int z = 0; z < m_piece.gridDepth; ++z)
    {
        // 指定した範囲を順に走査し、対象要素を処理します。
        for (int x = 0; x < m_piece.gridWidth; ++x)
        {
            // screen は screenを保持し、条件を満たすか判定するために使う。
            XMFLOAT2 screen = {};

            // 条件に該当する場合は、その要素を処理対象から除外します。
            if (!ProjectWorldToScreen(GetVertexWorldPosition(x, z), screen))
            {
                continue;
            }

            // 条件に該当する場合は、その要素を処理対象から除外します。
            if (screen.x < minX || screen.x > maxX || screen.y < minY || screen.y > maxY)
            {
                continue;
            }

            // push_backを処理する。
            vertices.push_back({ x, z });
        }
    }

    // 頂点一覧を返す。
    return vertices;
}

// Cells_In_Screen_Rectを集める。
std::vector<SceneNarakuPieceEditor::CellSelection> SceneNarakuPieceEditor::CollectCellsInScreenRect(POINT start, POINT end) const
{
    EDITOR_PROFILE_FUNCTION();
    // cells は cellsを保持し、処理結果として呼び出し元へ返す。
    std::vector<CellSelection> cells;
    // minX は 最小 X座標を保持し、条件を満たすか判定するために使う。
    const float minX = static_cast<float>(std::min(start.x, end.x));
    // minY は 最小 Y座標を保持し、条件を満たすか判定するために使う。
    const float minY = static_cast<float>(std::min(start.y, end.y));
    // maxX は 最大 X座標を保持し、条件を満たすか判定するために使う。
    const float maxX = static_cast<float>(std::max(start.x, end.x));
    // maxY は 最大 Y座標を保持し、条件を満たすか判定するために使う。
    const float maxY = static_cast<float>(std::max(start.y, end.y));

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (int z = 0; z < m_piece.gridDepth - 1; ++z)
    {
        // 指定した範囲を順に走査し、対象要素を処理します。
        for (int x = 0; x < m_piece.gridWidth - 1; ++x)
        {
            // screen は screenを保持し、条件を満たすか判定するために使う。
            XMFLOAT2 screen = {};

            // 条件に該当する場合は、その要素を処理対象から除外します。
            if (!ProjectWorldToScreen(GetCellWorldPosition(x, z), screen))
            {
                continue;
            }

            // 条件に該当する場合は、その要素を処理対象から除外します。
            if (screen.x < minX || screen.x > maxX || screen.y < minY || screen.y > maxY)
            {
                continue;
            }

            cells.push_back({ x, z });
        }
    }

    // cellsを返す。
    return cells;
}

// Rectangle_Selectionを反映する。
void SceneNarakuPieceEditor::ApplyRectangleSelection(const std::vector<VertexSelection>& vertices, bool ctrlPressed, bool shiftPressed)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (vertices.empty())
    {
        SetMessage(u8"範囲内に頂点がありません");
        return;
    }

    // & primaryを用意する。
    const VertexSelection& primary = vertices.front();
    m_selectedX = primary.x;
    m_selectedZ = primary.z;

    // 条件に該当する場合は、`for` の処理を実行します。
    if (ctrlPressed)
    {
        // 対象コレクションの各要素を順に処理します。
        for (const VertexSelection& vertex : vertices)
        {
            ToggleSelectedVertex(vertex.x, vertex.z);
        }
    }
    // 先の条件に該当せず、この条件を満たす場合は、`for` の処理を実行します。
    else if (shiftPressed)
    {
        // 対象コレクションの各要素を順に処理します。
        for (const VertexSelection& vertex : vertices)
        {
            AddSelectedVertex(vertex.x, vertex.z);
        }
    }
    else
    {
        m_selectedVertices = vertices;
    }

    // EnsureSelectionNotEmptyを処理する。
    EnsureSelectionNotEmpty();
}

// セル Rectangle Selectionを反映する。
void SceneNarakuPieceEditor::ApplyCellRectangleSelection(const std::vector<CellSelection>& cells, bool ctrlPressed, bool shiftPressed)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (cells.empty())
    {
        SetMessage(u8"範囲内にセルがありません");
        return;
    }

    // & primaryを用意する。
    const CellSelection& primary = cells.front();
    m_selectedCellX = primary.x;
    m_selectedCellZ = primary.z;

    // 条件に該当する場合は、`for` の処理を実行します。
    if (ctrlPressed)
    {
        // 対象コレクションの各要素を順に処理します。
        for (const CellSelection& cell : cells)
        {
            ToggleSelectedCell(cell.x, cell.z);
        }
    }
    // 先の条件に該当せず、この条件を満たす場合は、`for` の処理を実行します。
    else if (shiftPressed)
    {
        // 対象コレクションの各要素を順に処理します。
        for (const CellSelection& cell : cells)
        {
            AddSelectedCell(cell.x, cell.z);
        }
    }
    else
    {
        m_selectedCells = cells;
    }

    // Ensure セル Selection Validを処理する。
    EnsureCellSelectionValid();
}

// エディタ PROFILE FUNCTIONを処理する。clearを処理する。
void SceneNarakuPieceEditor::KeepOnlyActiveVertexSelected()
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!IsValidVertex(m_selectedX, m_selectedZ))
    {
        return;
    }

    // clearを処理する。
    m_selectedVertices.clear();
    m_selectedVertices.push_back({ m_selectedX, m_selectedZ });
}

// エディタ PROFILE FUNCTIONを処理する。選択済み Xを更新する。
void SceneNarakuPieceEditor::EnsureSelectionNotEmpty()
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、`m_selectedX` の状態を更新します。
    if (!IsValidVertex(m_selectedX, m_selectedZ))
    {
        m_selectedX = ClampInt(m_selectedX, 0, std::max(0, m_piece.gridWidth - 1));
        m_selectedZ = ClampInt(m_selectedZ, 0, std::max(0, m_piece.gridDepth - 1));
    }

    // validSelectionsを用意する。
    // validSelections は 有効 Selectionsを保持し、any_of に渡すときに使う。
    std::vector<VertexSelection> validSelections;
    validSelections.reserve(m_selectedVertices.size());

    // 対象コレクションの各要素を順に処理します。
    for (const VertexSelection& selection : m_selectedVertices)
    {
        // 条件に該当する場合は、その要素を処理対象から除外します。
        if (!IsValidVertex(selection.x, selection.z))
        {
            continue;
        }

        // alreadyExistsを用意する。
        // alreadyExists は alreadyExistsのフラグ。条件分岐の切り替えに使う。
        const bool alreadyExists = std::any_of(
            validSelections.begin(),
            validSelections.end(),
            [&](const VertexSelection& existing)
            {
                return existing.x == selection.x && existing.z == selection.z;
            });
        // 条件に該当する場合は、対応する編集処理を実行します。
        if (!alreadyExists)
        {
            validSelections.push_back(selection);
        }
    }

    // 選択済み 頂点一覧を更新する。
    m_selectedVertices = std::move(validSelections);

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (m_selectedVertices.empty())
    {
        m_selectedVertices.push_back({ m_selectedX, m_selectedZ });
    }

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (!IsVertexSelected(m_selectedX, m_selectedZ))
    {
        const VertexSelection& fallback = m_selectedVertices.back();
        m_selectedX = fallback.x;
        m_selectedZ = fallback.z;
    }
}

// 高さ Delta To 選択済み 頂点一覧を反映する。
void SceneNarakuPieceEditor::ApplyHeightDeltaToSelectedVertices(float delta)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (std::fabs(delta) <= 0.0f)
    {
        return;
    }

    // 対象コレクションの各要素を順に処理します。
    for (const VertexSelection& selection : m_selectedVertices)
    {
        SetHeight(selection.x, selection.z, GetHeight(selection.x, selection.z) + delta);
    }
}

// 選択済み 頂点一覧 高さを設定する。
void SceneNarakuPieceEditor::SetSelectedVerticesHeight(float height)
{
    EDITOR_PROFILE_FUNCTION();

    // 選択中の全頂点を同じ高さへ揃えます。
    for (const VertexSelection& selection : m_selectedVertices)
    {
        SetHeight(selection.x, selection.z, height);
    }
}

// 選択済み 頂点 Heightsを初期状態に戻す。
void SceneNarakuPieceEditor::ResetSelectedVertexHeights()
{
    EDITOR_PROFILE_FUNCTION();
    PushUndoSnapshot();
    SetSelectedVerticesHeight(0.0f);
    SetMessage(u8"選択頂点の高さを0に戻しました");
}

// All 頂点 Heightsを初期状態に戻す。
void SceneNarakuPieceEditor::ResetAllVertexHeights()
{
    EDITOR_PROFILE_FUNCTION();
    PushUndoSnapshot();

    // ピース内の全頂点を初期高さへ戻します。
    for (float& height : GetActiveFloorHeights())
    {
        height = 0.0f;
    }

    MarkPieceDirty();
    SetMessage(u8"全頂点の高さを0に戻しました");
}

// 選択済み セル Flagを反映する。
void SceneNarakuPieceEditor::ApplySelectedCellFlag(
    bool NarakuPiece::CellData::* field,
    bool value)
{
    EDITOR_PROFILE_FUNCTION();
    // deletingCell は deleting セルのフラグ。条件分岐の切り替えに使う。
    const bool deletingCell = field == &NarakuPiece::CellData::deleted && value;
    // disablingWalkable は disablingWalkableのフラグ。条件分岐の切り替えに使う。
    const bool disablingWalkable = field == &NarakuPiece::CellData::walkable && !value;

    if (deletingCell || disablingWalkable)
    {
        // 選択済み Cellsの要素数分を順に処理する。各回で Messageを設定する。
        for (const CellSelection& selection : m_selectedCells)
        {
            if (FindFishingPointIndexByCell(selection.x, selection.z) >= 0)
            {
                SetMessage(deletingCell
                    ? u8"釣り地点の岸セルは削除できません"
                    : u8"釣り地点の岸セルは歩行不可に変更できません");
                return;
            }

            if (deletingCell && IsFishingPointWaterCell(selection.x, selection.z))
            {
                SetMessage(u8"釣り地点の対象水面は削除できません");
                return;
            }
        }
    }

    PushUndoSnapshot();

    // 選択中の全セルへ指定されたbool属性を反映します。
    for (const CellSelection& selection : m_selectedCells)
    {
        // cell は GetCellData から取得した セル。後続処理を続けられるか判定するために使う。
        NarakuPiece::CellData* const cell = GetCellData(selection.x, selection.z);

        // 有効範囲内にあるセルだけを更新します。
        if (cell != nullptr)
        {
            cell->*field = value;
        }
    }

    MarkPieceDirty();
}

// 選択済み セル Ground テクスチャ IDを反映する。
void SceneNarakuPieceEditor::ApplySelectedCellGroundTextureId(int groundTextureId)
{
    EDITOR_PROFILE_FUNCTION();
    PushUndoSnapshot();
    // normalizedTextureId は normalized テクスチャ IDを保持し、関連する処理で状態や値を参照するために使う。
    const int normalizedTextureId = std::max(0, groundTextureId);

    // 選択中の全セルへ正規化済みのテクスチャIDを反映します。
    for (const CellSelection& selection : m_selectedCells)
    {
        // cell は GetCellData から取得した セル。後続処理を続けられるか判定するために使う。
        NarakuPiece::CellData* const cell = GetCellData(selection.x, selection.z);

        // 有効範囲内にあるセルだけを更新します。
        if (cell != nullptr)
        {
            cell->groundTextureId = normalizedTextureId;
        }
    }

    MarkPieceDirty();
}

// 選択済み セル 水場 深度を反映する。
void SceneNarakuPieceEditor::ApplySelectedCellWaterDepth(NarakuPiece::WaterDepth waterDepth)
{
    EDITOR_PROFILE_FUNCTION();

    // 選択済み Cellsの要素数分を順に処理する。各回で Messageを設定する。
    for (const CellSelection& selection : m_selectedCells)
    {
        // changeError は change エラーを保持し、条件を満たすか判定するために使う。
        std::string changeError;

        if (!CanChangeFishingCellWaterDepth(selection.x, selection.z, waterDepth, changeError))
        {
            SetMessage(changeError);
            return;
        }
    }

    PushUndoSnapshot();

    // 選択済み Cellsの要素数分を順に処理する。各回で cell->waterDepthを更新する。
    for (const CellSelection& selection : m_selectedCells)
    {
        // cell は GetCellData から取得した セル。後続処理を続けられるか判定するために使う。
        NarakuPiece::CellData* const cell = GetCellData(selection.x, selection.z);

        if (cell != nullptr)
        {
            cell->waterDepth = waterDepth;
        }
    }

    MarkPieceDirty();
}

// エディタ PROFILE FUNCTIONを処理する。選択済み セル Xを更新する。
void SceneNarakuPieceEditor::EnsureCellSelectionValid()
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、`m_selectedCellX` の状態を更新します。
    if (!IsValidCell(m_selectedCellX, m_selectedCellZ))
    {
        m_selectedCellX = ClampInt(m_selectedCellX, 0, std::max(0, m_piece.gridWidth - 2));
        m_selectedCellZ = ClampInt(m_selectedCellZ, 0, std::max(0, m_piece.gridDepth - 2));
    }

    // validSelectionsを用意する。
    // validSelections は 有効 Selectionsを保持し、any_of に渡すときに使う。
    std::vector<CellSelection> validSelections;
    validSelections.reserve(m_selectedCells.size());

    // 対象コレクションの各要素を順に処理します。
    for (const CellSelection& selection : m_selectedCells)
    {
        // 条件に該当する場合は、その要素を処理対象から除外します。
        if (!IsValidCell(selection.x, selection.z))
        {
            continue;
        }

        // alreadyExistsを用意する。
        // alreadyExists は alreadyExistsのフラグ。条件分岐の切り替えに使う。
        const bool alreadyExists = std::any_of(
            validSelections.begin(),
            validSelections.end(),
            [&](const CellSelection& existing)
            {
                return existing.x == selection.x && existing.z == selection.z;
            });
        // 条件に該当する場合は、対応する編集処理を実行します。
        if (!alreadyExists)
        {
            validSelections.push_back(selection);
        }
    }

    // 選択済み Cellsを更新する。
    m_selectedCells = std::move(validSelections);

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (m_selectedCells.empty() && IsValidCell(m_selectedCellX, m_selectedCellZ))
    {
        m_selectedCells.push_back({ m_selectedCellX, m_selectedCellZ });
    }

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (!m_selectedCells.empty() && !IsCellSelected(m_selectedCellX, m_selectedCellZ))
    {
        const CellSelection& fallback = m_selectedCells.back();
        m_selectedCellX = fallback.x;
        m_selectedCellZ = fallback.z;
    }
}

// エディタ Snapshotを作成する。
SceneNarakuPieceEditor::EditorSnapshot SceneNarakuPieceEditor::CreateEditorSnapshot() const
{
    EDITOR_PROFILE_FUNCTION();
    // snapshot は snapshotを保持し、処理結果として呼び出し元へ返す。
    EditorSnapshot snapshot = {};
    snapshot.piece = m_piece;
    snapshot.selectedX = m_selectedX;
    snapshot.selectedZ = m_selectedZ;
    snapshot.selectedVertices = m_selectedVertices;
    snapshot.editMode = m_editMode;
    snapshot.terrainSelectionMode = m_terrainSelectionMode;
    snapshot.selectedCellX = m_selectedCellX;
    snapshot.selectedCellZ = m_selectedCellZ;
    snapshot.selectedCells = m_selectedCells;
    snapshot.gridObjectTool = m_gridObjectTool;
    snapshot.selectedGridObjectKind = m_selectedGridObjectKind;
    snapshot.selectedMiningPointIndex = m_selectedMiningPointIndex;
    snapshot.selectedFishingPointIndex = m_selectedFishingPointIndex;
    snapshot.selectedEnvironmentObjectIndex = m_selectedEnvironmentObjectIndex;
    return snapshot;
}

// Undo_Snapshotを積む。
void SceneNarakuPieceEditor::PushUndoSnapshot()
{
    EDITOR_PROFILE_FUNCTION();
    m_history.Push(CreateEditorSnapshot());
}

// エディタ PROFILE FUNCTIONを処理する。小ステージを更新する。
void SceneNarakuPieceEditor::RestoreEditorSnapshot(const EditorSnapshot& snapshot)
{
    EDITOR_PROFILE_FUNCTION();
    m_piece = snapshot.piece;

    if (m_activeFloorLayer < 0) m_activeFloorLayer = 0;
    // maxFloorLayer はこの時点での m_piece.additionalFloorLayers の要素数。要素の選択や反復の上限を決めるために保持する。
    const int maxFloorLayer = static_cast<int>(m_piece.additionalFloorLayers.size());

    if (m_activeFloorLayer > maxFloorLayer) m_activeFloorLayer = maxFloorLayer;
    m_selectedX = snapshot.selectedX;
    m_selectedZ = snapshot.selectedZ;
    m_selectedVertices = snapshot.selectedVertices;
    m_editMode = snapshot.editMode;
    m_terrainSelectionMode = snapshot.terrainSelectionMode;
    m_selectedCellX = snapshot.selectedCellX;
    m_selectedCellZ = snapshot.selectedCellZ;
    m_selectedCells = snapshot.selectedCells;
    m_gridObjectTool = snapshot.gridObjectTool;
    m_selectedGridObjectKind = snapshot.selectedGridObjectKind;
    m_selectedMiningPointIndex = snapshot.selectedMiningPointIndex;
    m_selectedFishingPointIndex = snapshot.selectedFishingPointIndex;
    m_selectedEnvironmentObjectIndex = snapshot.selectedEnvironmentObjectIndex;
    EnsureSelectionNotEmpty();
    EnsureCellSelectionValid();

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (m_selectedGridObjectKind == GridObjectKind::MiningPoint &&
        (m_selectedMiningPointIndex < 0 || m_selectedMiningPointIndex >= static_cast<int>(m_piece.miningPoints.size())))
    {
        ClearGridObjectSelection();
    }

    if (m_selectedGridObjectKind == GridObjectKind::FishingPoint &&
        (m_selectedFishingPointIndex < 0 || m_selectedFishingPointIndex >= static_cast<int>(m_piece.fishingPoints.size())))
        ClearGridObjectSelection();
    // 条件に該当する場合は、対応する編集処理を実行します。
    if (m_selectedEnvironmentObjectIndex < 0 ||
        m_selectedEnvironmentObjectIndex >= static_cast<int>(m_piece.environmentObjects.size()))
    {
        m_selectedEnvironmentObjectIndex = -1;
    }

    MarkPieceDirty();
    m_heightDragFloatEditing = false;
    m_draggingHeight = false;
    m_hoverCellX = -1;
    m_hoverCellZ = -1;
}

// エディタ PROFILE FUNCTIONを処理する。Restore エディタ Snapshotを処理する。
void SceneNarakuPieceEditor::UndoEdit()
{
    EDITOR_PROFILE_FUNCTION();
    // snapshot は snapshotを保持し、条件を満たすか判定するために使う。
    EditorSnapshot snapshot = {};

    // 履歴管理クラスがUndo状態を返した場合だけ編集状態へ復元します。
    if (!m_history.TryUndo(CreateEditorSnapshot(), snapshot))
    {
        return;
    }

    RestoreEditorSnapshot(snapshot);
    SetMessage(u8"元に戻しました");
}

// エディタ PROFILE FUNCTIONを処理する。Restore エディタ Snapshotを処理する。
void SceneNarakuPieceEditor::RedoEdit()
{
    EDITOR_PROFILE_FUNCTION();
    // snapshot は snapshotを保持し、条件を満たすか判定するために使う。
    EditorSnapshot snapshot = {};

    // 履歴管理クラスがRedo状態を返した場合だけ編集状態へ復元します。
    if (!m_history.TryRedo(CreateEditorSnapshot(), snapshot))
    {
        return;
    }

    RestoreEditorSnapshot(snapshot);
    SetMessage(u8"やり直しました");
}

// Undo_Redo_Shortcutsに対応する入力やイベントを処理する。
void SceneNarakuPieceEditor::HandleUndoRedoShortcuts()
{
    EDITOR_PROFILE_FUNCTION();
    ImGuiIO& io = ImGui::GetIO();

    // 条件に該当する場合は、`m_prevUndoShortcutPressed` の状態を更新します。
    if (io.WantTextInput)
    {
        m_prevUndoShortcutPressed = false;
        m_prevRedoShortcutPressed = false;
        return;
    }

    // ctrlPressedを用意する。
    // ctrlPressed は ctrlPressedのフラグ。対象の状態を表すために使う。
    const bool ctrlPressed = IsEditorCtrlPressed(io);
    // undoPressed は undoPressedのフラグ。条件分岐の切り替えに使う。
    const bool undoPressed = ctrlPressed && IsAsyncModifierPressed('Z');
    // redoPressed は redoPressedのフラグ。条件分岐の切り替えに使う。
    const bool redoPressed = ctrlPressed && IsAsyncModifierPressed('Y');

    // 条件に該当する場合は、`UndoEdit` の処理を実行します。
    if (IsShortcutTriggered(undoPressed, m_prevUndoShortcutPressed))
    {
        UndoEdit();
    }

    // 条件に該当する場合は、`RedoEdit` の処理を実行します。
    if (IsShortcutTriggered(redoPressed, m_prevRedoShortcutPressed))
    {
        RedoEdit();
    }
}


// 高さ Editingの状態を進める。
void SceneNarakuPieceEditor::UpdateHeightEditing()
{
    EDITOR_PROFILE_FUNCTION();

    // 地形の選択単位に対応する入力処理へ委譲します。
    if (m_terrainSelectionMode == TerrainSelectionMode::Cell)
    {
        UpdateCellHeightEditing();
        return;
    }

    UpdateVertexHeightEditing();
}

// Hovered セルの状態を進める。
void SceneNarakuPieceEditor::UpdateHoveredCell(POINT mousePos, bool allowPreviewInput)
{
    EDITOR_PROFILE_FUNCTION();

    // プレビュー内の有効なセルを指している間はホバー座標を保持します。
    if (allowPreviewInput && PickTerrainCell(mousePos, m_hoverCellX, m_hoverCellZ))
    {
        return;
    }

    m_hoverCellX = -1;
    m_hoverCellZ = -1;
}

// セル 高さ Editingの状態を進める。
void SceneNarakuPieceEditor::UpdateCellHeightEditing()
{
    EDITOR_PROFILE_FUNCTION();
    ImGuiIO& io = ImGui::GetIO();
    // altPressed は altPressedのフラグ。条件分岐の切り替えに使う。
    const bool altPressed = IsEditorAltPressed(io);
    // ctrlPressed は ctrlPressedのフラグ。BeginSelectionDrag に渡す判定値として使う。
    const bool ctrlPressed = IsEditorCtrlPressed(io);
    // shiftPressed は shiftPressedのフラグ。条件分岐の切り替えに使う。
    const bool shiftPressed = IsEditorShiftPressed(io);
    // mousePos は GetMousePosition から取得した mouse 位置。後続処理を続けられるか判定するために使う。
    const POINT mousePos = GetMousePosition();
    // allowPreviewInput は allow Preview 入力のフラグ。条件分岐の切り替えに使う。
    const bool allowPreviewInput = IsMouseInsidePreviewImage() || m_previewImageHovered;
    UpdateHoveredCell(mousePos, allowPreviewInput);

    // 継続中のセル選択ドラッグを通常クリックより先に処理します。
    if (m_dragSelecting)
    {
        UpdateCellSelectionDrag(mousePos);
        return;
    }

    // プレビュー外のクリックは地形編集へ渡しません。
    if (!allowPreviewInput)
    {
        return;
    }

    // ImGui操作中、カメラ操作中、またはクリック開始でない入力を除外します。
    if ((io.WantCaptureMouse && !m_previewImageHovered) || altPressed || !IsMouseLeftTrigger())
    {
        return;
    }

    // picked セル Xを用意する。
    // pickedCellX は picked セル X座標を保持し、条件を満たすか判定するために使う。
    int pickedCellX = -1;
    // pickedCellZ は picked セル Z座標を保持し、条件を満たすか判定するために使う。
    int pickedCellZ = -1;

    // クリック位置からセルを取得できない場合は選択を変えません。
    if (!PickTerrainCell(mousePos, pickedCellX, pickedCellZ))
    {
        return;
    }

    // Shift操作はクリック確定まで範囲選択として追跡します。
    if (shiftPressed)
    {
        BeginSelectionDrag(mousePos, ctrlPressed, true);
        return;
    }

    SelectCellFromInput(pickedCellX, pickedCellZ, ctrlPressed, false);
}

// 頂点 高さ Editingの状態を進める。
void SceneNarakuPieceEditor::UpdateVertexHeightEditing()
{
    EDITOR_PROFILE_FUNCTION();
    ImGuiIO& io = ImGui::GetIO();
    // altPressed は altPressedのフラグ。条件分岐の切り替えに使う。
    const bool altPressed = IsEditorAltPressed(io);
    // ctrlPressed は ctrlPressedのフラグ。条件分岐の切り替えに使う。
    const bool ctrlPressed = IsEditorCtrlPressed(io);
    // shiftPressed は shiftPressedのフラグ。条件分岐の切り替えに使う。
    const bool shiftPressed = IsEditorShiftPressed(io);
    // mousePos は GetMousePosition から取得した mouse 位置。後続処理を続けられるか判定するために使う。
    const POINT mousePos = GetMousePosition();
    // allowPreviewInput は allow Preview 入力のフラグ。条件分岐の切り替えに使う。
    const bool allowPreviewInput = IsMouseInsidePreviewImage() || m_previewImageHovered;

    // 高さ変更または範囲選択の継続中でなければプレビュー外入力を除外します。
    if (!allowPreviewInput && !m_draggingHeight && !m_dragSelecting)
    {
        return;
    }

    // 継続中の高さドラッグを新しい選択入力より先に処理します。
    if (m_draggingHeight)
    {
        UpdateVertexHeightDrag(altPressed);
        return;
    }

    // 継続中の頂点選択ドラッグを通常クリックより先に処理します。
    if (m_dragSelecting)
    {
        UpdateVertexSelectionDrag(mousePos);
        return;
    }

    // 新しい選択操作はプレビュー内でだけ開始します。
    if (!allowPreviewInput)
    {
        return;
    }

    // ImGui操作中、カメラ操作中、またはクリック開始でない入力を除外します。
    if ((io.WantCaptureMouse && !m_previewImageHovered) || altPressed || !IsMouseLeftTrigger())
    {
        return;
    }

    // pickedXを用意する。
    // pickedX は picked X座標を保持し、条件を満たすか判定するために使う。
    int pickedX = -1;
    // pickedZ は picked Z座標を保持し、条件を満たすか判定するために使う。
    int pickedZ = -1;

    // クリック位置から頂点を取得できない場合は選択を変えません。
    if (!PickTerrainVertex(mousePos, pickedX, pickedZ))
    {
        return;
    }

    // 修飾キー付き操作はクリック確定まで範囲選択として追跡します。
    if (ctrlPressed || shiftPressed)
    {
        BeginSelectionDrag(mousePos, ctrlPressed, shiftPressed);
        return;
    }

    // 既に選択済みの頂点は主選択だけを切り替えます。
    if (IsVertexSelected(pickedX, pickedZ))
    {
        m_selectedX = pickedX;
        m_selectedZ = pickedZ;
    }
    else
    {
        SelectVertexFromInput(pickedX, pickedZ, false, false);
    }

    PushUndoSnapshot();
    m_draggingHeight = true;
}

// Selection_Dragを開始する。
void SceneNarakuPieceEditor::BeginSelectionDrag(
    POINT mousePos,
    bool ctrlPressed,
    bool shiftPressed)
{
    EDITOR_PROFILE_FUNCTION();
    m_dragSelecting = true;
    m_selectionDragActive = false;
    m_selectionDragStart = mousePos;
    m_selectionDragCurrent = mousePos;
    m_selectionDragCtrl = ctrlPressed;
    m_selectionDragShift = shiftPressed;
}

// Selection_Dragを終える。
void SceneNarakuPieceEditor::EndSelectionDrag()
{
    EDITOR_PROFILE_FUNCTION();
    m_dragSelecting = false;
    m_selectionDragActive = false;
}

// Selection_Drag_Activationの状態を進める。
void SceneNarakuPieceEditor::UpdateSelectionDragActivation()
{
    EDITOR_PROFILE_FUNCTION();
    // deltaX は 差分 X座標を保持し、関連する処理で状態や値を参照するために使う。
    const float deltaX = static_cast<float>(m_selectionDragCurrent.x - m_selectionDragStart.x);
    // deltaY は 差分 Y座標を保持し、関連する処理で状態や値を参照するために使う。
    const float deltaY = static_cast<float>(m_selectionDragCurrent.y - m_selectionDragStart.y);
    // dragDistanceSq は drag 距離 Sqを保持し、条件を満たすか判定するために使う。
    const float dragDistanceSq = deltaX * deltaX + deltaY * deltaY;
    // thresholdSq は 閾値 Sqを保持し、条件を満たすか判定するために使う。
    const float thresholdSq = kDragSelectThresholdPx * kDragSelectThresholdPx;

    // しきい値以上移動した操作だけを矩形選択として扱います。
    if (!m_selectionDragActive && dragDistanceSq >= thresholdSq)
    {
        m_selectionDragActive = true;
    }
}

// セル Selection Dragの状態を進める。
void SceneNarakuPieceEditor::UpdateCellSelectionDrag(POINT mousePos)
{
    EDITOR_PROFILE_FUNCTION();
    m_selectionDragCurrent = mousePos;
    UpdateSelectionDragActivation();

    // ボタンを離すまではドラッグ終点だけを更新します。
    if (!IsMouseLeftRelease())
    {
        return;
    }

    // 移動量がしきい値以上なら矩形範囲へ選択を反映します。
    if (m_selectionDragActive)
    {
        // cells は CollectCellsInScreenRect から取得した cells。ApplyCellRectangleSelection に渡すときに使う。
        const std::vector<CellSelection> cells =
            CollectCellsInScreenRect(m_selectionDragStart, m_selectionDragCurrent);
        ApplyCellRectangleSelection(cells, m_selectionDragCtrl, m_selectionDragShift);
    }
    else
    {
        SelectCellFromDragEndpoint();
    }

    EndSelectionDrag();
}

// 頂点 Selection Dragの状態を進める。
void SceneNarakuPieceEditor::UpdateVertexSelectionDrag(POINT mousePos)
{
    EDITOR_PROFILE_FUNCTION();
    m_selectionDragCurrent = mousePos;
    UpdateSelectionDragActivation();

    // ボタンを離すまではドラッグ終点だけを更新します。
    if (!IsMouseLeftRelease())
    {
        return;
    }

    // 移動量がしきい値以上なら矩形範囲へ選択を反映します。
    if (m_selectionDragActive)
    {
        // vertices は CollectVerticesInScreenRect から取得した 頂点一覧。ApplyRectangleSelection に渡すときに使う。
        const std::vector<VertexSelection> vertices =
            CollectVerticesInScreenRect(m_selectionDragStart, m_selectionDragCurrent);
        ApplyRectangleSelection(vertices, m_selectionDragCtrl, m_selectionDragShift);
    }
    else
    {
        SelectVertexFromDragEndpoint();
    }

    EndSelectionDrag();
}

// セル From Drag Endpointを選択する。
void SceneNarakuPieceEditor::SelectCellFromDragEndpoint()
{
    EDITOR_PROFILE_FUNCTION();
    // pickedCellX は picked セル X座標を保持し、条件を満たすか判定するために使う。
    int pickedCellX = -1;
    // pickedCellZ は picked セル Z座標を保持し、条件を満たすか判定するために使う。
    int pickedCellZ = -1;
    // pickPoint は pick 地点を保持し、条件を満たすか判定するために使う。
    POINT pickPoint = m_selectionDragCurrent;

    // 終点で取得できなければドラッグ開始位置をクリック位置として再試行します。
    if (!PickTerrainCell(pickPoint, pickedCellX, pickedCellZ))
    {
        pickPoint = m_selectionDragStart;
    }

    // どちらの位置でもセルを取得できない場合は選択を変えません。
    if (!PickTerrainCell(pickPoint, pickedCellX, pickedCellZ))
    {
        return;
    }

    SelectCellFromInput(pickedCellX, pickedCellZ, m_selectionDragCtrl, m_selectionDragShift);
}

// 頂点 From Drag Endpointを選択する。
void SceneNarakuPieceEditor::SelectVertexFromDragEndpoint()
{
    EDITOR_PROFILE_FUNCTION();
    // pickedX は picked X座標を保持し、条件を満たすか判定するために使う。
    int pickedX = -1;
    // pickedZ は picked Z座標を保持し、条件を満たすか判定するために使う。
    int pickedZ = -1;
    // pickPoint は pick 地点を保持し、条件を満たすか判定するために使う。
    POINT pickPoint = m_selectionDragCurrent;

    // 終点で取得できなければドラッグ開始位置をクリック位置として再試行します。
    if (!PickTerrainVertex(pickPoint, pickedX, pickedZ))
    {
        pickPoint = m_selectionDragStart;
    }

    // どちらの位置でも頂点を取得できない場合は選択を変えません。
    if (!PickTerrainVertex(pickPoint, pickedX, pickedZ))
    {
        return;
    }

    SelectVertexFromInput(pickedX, pickedZ, m_selectionDragCtrl, m_selectionDragShift);
}

// 頂点 高さ Dragの状態を進める。
void SceneNarakuPieceEditor::UpdateVertexHeightDrag(bool altPressed)
{
    EDITOR_PROFILE_FUNCTION();

    // 左ボタンを離したフレームで高さドラッグを終了します。
    if (!IsMouseLeftPress())
    {
        m_draggingHeight = false;
        return;
    }

    // Altによるカメラ操作中は高さを変更しません。
    if (altPressed)
    {
        return;
    }

    // mouseDeltaを用意する。
    // mouseDelta は GetMouseDelta から取得した mouse 差分。後続処理を続けられるか判定するために使う。
    const POINT mouseDelta = GetMouseDelta();

    // 垂直方向に移動したフレームだけ高さ差分を適用します。
    if (mouseDelta.y != 0)
    {
        ApplyHeightDeltaToSelectedVertices(-static_cast<float>(mouseDelta.y) * m_heightDragScale);
    }
}
// Grid オブジェクト Editingの状態を進める。
void SceneNarakuPieceEditor::UpdateGridObjectEditing()
{
    EDITOR_PROFILE_FUNCTION();
    ImGuiIO& io = ImGui::GetIO();
    // altPressed は altPressedのフラグ。条件分岐の切り替えに使う。
    const bool altPressed = IsEditorAltPressed(io);
    // mousePos は GetMousePosition から取得した mouse 位置。後続処理を続けられるか判定するために使う。
    const POINT mousePos = GetMousePosition();
    // mouseInPreview は mouseInPreviewのフラグ。対象の状態を表すために使う。
    const bool mouseInPreview = IsMouseInsidePreviewImage();
    // allowPreviewInput は allow Preview 入力のフラグ。条件分岐の切り替えに使う。
    const bool allowPreviewInput = mouseInPreview || m_previewImageHovered;

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (allowPreviewInput && PickTerrainCell(mousePos, m_hoverCellX, m_hoverCellZ))
    {
    }
    else
    {
        m_hoverCellX = -1;
        m_hoverCellZ = -1;
    }

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!allowPreviewInput)
    {
        return;
    }

    // 条件に該当する場合は、現在の処理をここで終了します。
    if ((io.WantCaptureMouse && !m_previewImageHovered) || altPressed || !IsMouseLeftTrigger())
    {
        return;
    }

    // セル Xを用意する。
    // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
    int cellX = -1;
    // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
    int cellZ = -1;

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!PickTerrainCell(mousePos, cellX, cellZ))
    {
        return;
    }

    // clicked Fishing 水場 セルを用意する。
    // clickedFishingWaterCell は clicked Fishing Water セルを作業値として保持し、処理中に更新する。
    NarakuPiece::GridPoint clickedFishingWaterCell = {};
    // fishingWaterClicked は fishingWaterClickedのフラグ。条件分岐の切り替えに使う。
    bool fishingWaterClicked = false;

    if (m_gridObjectTool == GridObjectTool::FishingPoint)
    {
        // clickedCell は GetCellData から取得した clicked セル。後続の計算や参照に使う。
        const NarakuPiece::CellData* clickedCell = GetCellData(cellX, cellZ);
        fishingWaterClicked = clickedCell &&
            (clickedCell->waterDepth == NarakuPiece::WaterDepth::Pond ||
                clickedCell->waterDepth == NarakuPiece::WaterDepth::Lake);
        if (fishingWaterClicked)
        {
            clickedFishingWaterCell = { cellX, cellZ };
            static const int shoreDx[] = { 0, 1, 0, -1 };
            static const int shoreDz[] = { -1, 0, 1, 0 };
            // foundShore は foundShoreのフラグ。条件分岐の切り替えに使う。
            bool foundShore = false;

            // directionが4未満の範囲を順に処理する。各回で セル Xを更新する。セル Zを更新する。
            // direction は 方向を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int direction = 0; direction < 4; ++direction)
            {
                // shoreX は shore X座標を保持し、条件を満たすか判定するために使う。
                const int shoreX = cellX + shoreDx[direction];
                // shoreZ は shore Z座標を保持し、条件を満たすか判定するために使う。
                const int shoreZ = cellZ + shoreDz[direction];

                if (FindFishingPointIndexByCell(shoreX, shoreZ) >= 0)
                {
                    continue;
                }

                // shoreErrorを用意する。
                // shoreError は shore エラーを保持し、条件を満たすか判定するために使う。
                std::string shoreError;

                if (CanPlaceGridObject(GridObjectTool::FishingPoint, shoreX, shoreZ, shoreError))
                {
                    cellX = shoreX;
                    cellZ = shoreZ;
                    foundShore = true;
                    break;
                }
            }

            if (!foundShore)
            {
                SetMessage(u8"水場に隣接する配置可能な未使用の岸セルがありません");
                return;
            }
        }
    }

    // placeErrorを用意する。
    // placeError は place エラーを保持し、条件を満たすか判定するために使う。
    std::string placeError;

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!CanPlaceGridObject(m_gridObjectTool, cellX, cellZ, placeError))
    {
        SetMessage(placeError);
        return;
    }

    // 値の種類に対応する処理を選択します。
    switch (m_gridObjectTool)
    {
    case GridObjectTool::MiningPoint:
    {
        // existingIndex は existing インデックスを保持し、一覧から対象を特定するために使う。
        const int existingIndex = FindMiningPointIndexByCell(cellX, cellZ);

        // 条件に該当する場合は、`SelectMiningPoint` の処理を実行します。
        if (existingIndex >= 0)
        {
            SelectMiningPoint(existingIndex);
            SetMessage(u8"既存の採掘ポイントを選択しました");
            return;
        }

        // 条件に該当する場合は、`SetMessage` の処理を実行します。
        if (m_piece.miningPoints.size() >= 5)
        {
            SetMessage(u8"採掘ポイントは最大5件までです");
            return;
        }

        // Undo_Snapshotを積む。
        PushUndoSnapshot();
        // point は 地点を作業値として保持し、処理中に更新する。
        NarakuPiece::MiningPointData point = {};
        point.id = GenerateMiningPointId();
        point.cell.x = cellX;
        point.cell.z = cellZ;
        point.visualType = ClampInt(m_newMiningVisualType, 0, 3);
        point.initiallyRecorded = m_newMiningInitiallyRecorded;
        point.floorLayerId = GetActiveFloorLayerId();
        m_piece.miningPoints.push_back(point);
        SelectMiningPoint(static_cast<int>(m_piece.miningPoints.size()) - 1);
        MarkPieceDirty();
        SetMessage(u8"採掘ポイントを追加しました");
        return;
    }

    case GridObjectTool::FishingPoint:
    {
        // existingIndex は existing インデックスを保持し、一覧から対象を特定するために使う。
        const int existingIndex = FindFishingPointIndexByCell(cellX, cellZ);

        if (existingIndex >= 0)
        {
            SelectFishingPoint(existingIndex);
            SetMessage(u8"既存の釣り地点を選択しました");
            return;
        }

        // waterDx は waterDxを保持し、GetCellData に渡すときに使う。
        static const int waterDx[] = { 0, 1, 0, -1 };
        // waterDz は waterDzを保持し、GetCellData に渡すときに使う。
        static const int waterDz[] = { -1, 0, 1, 0 };
        // waterCell は water セルを作業値として保持し、処理中に更新する。
        NarakuPiece::GridPoint waterCell = clickedFishingWaterCell;

        if (!fishingWaterClicked)
        {
            // directionが4未満の範囲を順に処理する。各回で 水場 セルを更新する。
            // direction は 方向を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int direction = 0; direction < 4; ++direction)
            {
                // water は GetCellData から取得した water。後続処理を続けられるか判定するために使う。
                const NarakuPiece::CellData* water = GetCellData(
                    cellX + waterDx[direction], cellZ + waterDz[direction]);
                if (water && (water->waterDepth == NarakuPiece::WaterDepth::Pond ||
                    water->waterDepth == NarakuPiece::WaterDepth::Lake))
                {
                    waterCell = { cellX + waterDx[direction], cellZ + waterDz[direction] };
                    break;
                }
            }
        }

        PushUndoSnapshot();
        // point は 地点を作業値として保持し、処理中に更新する。
        NarakuPiece::FishingPointData point = {};
        point.id = GenerateFishingPointId();
        point.shoreCell = { cellX, cellZ };
        point.waterCell = waterCell;
        point.floorLayerId = GetActiveFloorLayerId();
        m_piece.fishingPoints.push_back(point);
        SelectFishingPoint(static_cast<int>(m_piece.fishingPoints.size()) - 1);
        MarkPieceDirty();
        SetMessage(u8"釣り地点を追加しました");
        return;
    }

    case GridObjectTool::RopeTop:
        PushUndoSnapshot();
        m_piece.rope.enabled = true;
        m_piece.rope.top.x = cellX;
        m_piece.rope.top.z = cellZ;
        SelectRope();
        MarkPieceDirty();
        SetMessage(u8"ロープ上端を設定しました");
        return;

    case GridObjectTool::RopeBottom:
        PushUndoSnapshot();
        m_piece.rope.enabled = true;
        m_piece.rope.bottom.x = cellX;
        m_piece.rope.bottom.z = cellZ;
        SelectRope();
        MarkPieceDirty();
        SetMessage(u8"ロープ下端を設定しました");
        return;

    case GridObjectTool::StartReturn:
        PushUndoSnapshot();
        m_piece.startReturnCandidate.enabled = true;
        m_piece.startReturnCandidate.cell.x = cellX;
        m_piece.startReturnCandidate.cell.z = cellZ;
        SelectStartReturn();
        MarkPieceDirty();
        SetMessage(u8"開始・帰還地点を設定しました");
        return;

    case GridObjectTool::LayerRopePoint:
        PushUndoSnapshot();
        m_piece.layerTransition.ropePointEnabled = true;
        m_piece.layerTransition.ropePoint = { cellX, cellZ };
        m_selectedGridObjectKind = GridObjectKind::LayerRopePoint;
        m_selectedMiningPointIndex = -1;
        MarkPieceDirty();
        SetMessage(u8"層間口ロープ端点を設定しました");
        return;

    case GridObjectTool::LayerLoadPoint:
        PushUndoSnapshot();
        m_piece.layerTransition.loadPointEnabled = true;
        m_piece.layerTransition.loadPoint = { cellX, cellZ };
        m_selectedGridObjectKind = GridObjectKind::LayerLoadPoint;
        m_selectedMiningPointIndex = -1;
        MarkPieceDirty();
        SetMessage(u8"層間口ロード地点を設定しました");
        return;

    case GridObjectTool::HoleRope:
    {
        static const int dx[] = { 0, 1, 0, -1 };
        static const int dz[] = { -1, 0, 1, 0 };
        // holeCell は hole セルを作業値として保持し、処理中に更新する。
        NarakuPiece::GridPoint holeCell = {};
        // found は foundのフラグ。条件分岐の切り替えに使う。
        bool found = false;

        // directionが4未満の範囲を順に処理する。各回で hole セルを更新する。foundを更新する。
        // direction は 方向を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int direction = 0; direction < 4; ++direction)
        {
            // holeX は hole X座標を保持し、GetCellData に渡すときに使う。
            const int holeX = cellX + dx[direction];
            // holeZ は hole Z座標を保持し、GetCellData に渡すときに使う。
            const int holeZ = cellZ + dz[direction];
            // adjacent は GetCellData から取得した adjacent。後続処理を続けられるか判定するために使う。
            const NarakuPiece::CellData* adjacent = GetCellData(holeX, holeZ);

            if (adjacent != nullptr && adjacent->hole)
            {
                holeCell = { holeX, holeZ };
                found = true;
                break;
            }
        }

        if (!found) return;
        PushUndoSnapshot();
        m_piece.holeRope.enabled = true;
        m_piece.holeRope.supportCell = { cellX, cellZ };
        m_piece.holeRope.holeCell = holeCell;
        m_piece.holeRope.floorLayerId = 0;
        m_selectedGridObjectKind = GridObjectKind::HoleRope;
        MarkPieceDirty();
        SetMessage(u8"隣接する段階穴へ穴用ロープを設置しました");
        return;
    }

    case GridObjectTool::Water:
    {
        // cell は GetCellData から取得した セル。後続処理を続けられるか判定するために使う。
        NarakuPiece::CellData* const cell = GetCellData(cellX, cellZ);

        if (cell == nullptr || cell->waterDepth == m_newWaterDepth)
        {
            return;
        }

        PushUndoSnapshot();
        cell->waterDepth = m_newWaterDepth;
        ClearGridObjectSelection();
        MarkPieceDirty();
        SetMessage(m_newWaterDepth == NarakuPiece::WaterDepth::None
            ? u8"水場属性を解除しました" : u8"水場属性を設定しました");
        return;
    }

    default:
        return;
    }
}


