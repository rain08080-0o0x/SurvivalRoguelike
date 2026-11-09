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

void SceneNarakuPieceEditor::DrawEditorWindow()
{
    EDITOR_PROFILE_FUNCTION();
    EDITOR_PROFILE_WINDOW(u8"奈落塔ピースエディタ");
    ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360.0f, 260.0f), ImGuiCond_FirstUseEver);
    // 条件に該当する場合は、`m_previewImageSize` の状態を更新します。
    if (!ImGui::Begin(u8"奈落塔ピースエディタ"))
    {
        m_previewImageSize = {};
        ImGui::End();
        return;
    }

    ImGui::SeparatorText(u8"共通操作");
    ImGui::TextUnformatted(u8"Alt+左ドラッグ: カメラ回転");
    ImGui::TextUnformatted(u8"中ドラッグ: パン");
    ImGui::TextUnformatted(u8"ホイール: ズーム");

    const bool canUndo = m_history.CanUndo();
    const bool canRedo = m_history.CanRedo();
    // 条件に該当する場合は、`ImGui::BeginDisabled` の処理を実行します。
    if (!canUndo)
    {
        ImGui::BeginDisabled();
    }
    // 条件に該当する場合は、`UndoEdit` の処理を実行します。
    if (ImGui::Button(u8"元に戻す"))
    {
        UndoEdit();
    }
    // 条件に該当する場合は、`ImGui::EndDisabled` の処理を実行します。
    if (!canUndo)
    {
        ImGui::EndDisabled();
    }
    ImGui::SameLine();
    // 条件に該当する場合は、`ImGui::BeginDisabled` の処理を実行します。
    if (!canRedo)
    {
        ImGui::BeginDisabled();
    }
    // 条件に該当する場合は、`RedoEdit` の処理を実行します。
    if (ImGui::Button(u8"やり直す"))
    {
        RedoEdit();
    }
    // 条件に該当する場合は、`ImGui::EndDisabled` の処理を実行します。
    if (!canRedo)
    {
        ImGui::EndDisabled();
    }
    ImGui::SameLine();
    ImGui::Text("%s %d / %d", u8"履歴",
        static_cast<int>(m_history.GetUndoCount()),
        static_cast<int>(m_history.GetRedoCount()));

    ImGui::SeparatorText(u8"カメラ");
    ImGui::DragFloat(u8"ヨー", &m_cameraYaw, 0.01f);
    ImGui::DragFloat(u8"ピッチ", &m_cameraPitch, 0.01f, kMinCameraPitch, kMaxCameraPitch, "%.3f");
    ImGui::DragFloat(u8"距離", &m_cameraDistance, 0.1f, kMinCameraDistance, kMaxCameraDistance, "%.2f");
    ImGui::DragFloat3(u8"注視点", &m_cameraTarget.x, 0.05f);
    ImGui::Checkbox(u8"Y反転", &m_invertOrbitY);
    // 条件に該当する場合は、`ResetCamera` の処理を実行します。
    if (ImGui::Button(u8"カメラリセット"))
    {
        ResetCamera();
        UpdateCameraMatrices();
    }

    ImGui::End();

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (m_editMode != EditMode::Height ||
        m_terrainSelectionMode != TerrainSelectionMode::Vertex ||
        !m_showTerrainEditWindow)
    {
        m_heightDragFloatEditing = false;
    }

    DrawPieceBasicWindow();
    DrawPieceConnectionWindow();
    DrawTerrainEditWindow();
    DrawGridObjectPlacementWindow();
    DrawGridObjectSelectionWindow();
    DrawPieceFileAndValidationWindow();
}

void SceneNarakuPieceEditor::DrawPieceBasicWindow()
{
    EDITOR_PROFILE_FUNCTION();
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!m_showPieceBasicWindow)
    {
        return;
    }

    EDITOR_PROFILE_WINDOW(u8"基本情報");
    ImGui::SetNextWindowPos(ImVec2(16.0f, 292.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360.0f, 300.0f), ImGuiCond_FirstUseEver);
    // 条件に該当する場合は、`m_previewImageSize` の状態を更新します。
    if (!ImGui::Begin(u8"基本情報", &m_showPieceBasicWindow))
    {
        m_previewImageSize = {};
        ImGui::End();
        return;
    }

    char idBuffer[128] = {};
    std::snprintf(idBuffer, sizeof(idBuffer), "%s", m_piece.id.c_str());
    const bool idChanged = ImGui::InputText(u8"ID", idBuffer, sizeof(idBuffer));
    // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
    if (ImGui::IsItemActivated())
    {
        PushUndoSnapshot();
    }
    // 条件に該当する場合は、`m_piece.id` の状態を更新します。
    if (idChanged)
    {
        m_piece.id = idBuffer;
        MarkPieceDirty();
    }

    char displayNameBuffer[128] = {};
    std::snprintf(displayNameBuffer, sizeof(displayNameBuffer), "%s", m_piece.displayName.c_str());
    const bool displayNameChanged = ImGui::InputText(u8"表示名", displayNameBuffer, sizeof(displayNameBuffer));
    // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
    if (ImGui::IsItemActivated())
    {
        PushUndoSnapshot();
    }
    // 条件に該当する場合は、`m_piece.displayName` の状態を更新します。
    if (displayNameChanged)
    {
        m_piece.displayName = displayNameBuffer;
        MarkPieceDirty();
    }

    ImGui::Text("%s %s", u8"小ステージ種別:", m_piece.isSurface ? u8"地上 8x8" : u8"奈落 16x16");
    ImGui::BeginDisabled(m_piece.isSurface);
    int abyssLayer = ClampInt(m_piece.abyssLayer, 0, 7);
    if (ImGui::Combo(u8"奈落階層", &abyssLayer, kAbyssLayerLabels, IM_ARRAYSIZE(kAbyssLayerLabels)))
    {
        PushUndoSnapshot();
        m_piece.abyssLayer = abyssLayer;
        MarkPieceDirty();
    }

    int sublayerTag = static_cast<int>(m_piece.sublayerTag);
    if (ImGui::Combo(u8"上中下層タグ", &sublayerTag, kSublayerTagLabels, IM_ARRAYSIZE(kSublayerTagLabels)))
    {
        PushUndoSnapshot();
        m_piece.sublayerTag = static_cast<NarakuPiece::SublayerTag>(sublayerTag);
        MarkPieceDirty();
    }
    ImGui::EndDisabled();

    int layerTransitionRole = static_cast<int>(m_piece.layerTransition.role);
    // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
    if (ImGui::Combo(u8"層間口役割", &layerTransitionRole, kLayerTransitionRoleLabels, IM_ARRAYSIZE(kLayerTransitionRoleLabels)))
    {
        PushUndoSnapshot();
        m_piece.layerTransition.role = static_cast<NarakuPiece::LayerTransitionRole>(layerTransitionRole);
        // 条件に該当する場合は、`m_piece.layerTransition.loadPointEnabled` の状態を更新します。
        if (m_piece.layerTransition.role != NarakuPiece::LayerTransitionRole::Exit)
        {
            m_piece.layerTransition.loadPointEnabled = false;
        }
        MarkPieceDirty();
    }

    ImGui::Text("%s %s", u8"サイズプリセット:", NarakuPiece::ToString(m_piece.sizePreset));
    ImGui::Text("%s %dx%d", u8"グリッド:", m_piece.gridWidth, m_piece.gridDepth);

    int editModeIndex = static_cast<int>(m_editMode);
    // 条件に該当する場合は、`m_editMode` の状態を更新します。
    if (ImGui::Combo(u8"編集モード", &editModeIndex, kEditModeLabels, IM_ARRAYSIZE(kEditModeLabels)))
    {
        m_editMode = static_cast<EditMode>(editModeIndex);
        ClearTerrainSelection();
        ClearGridObjectSelection();
        m_selectedEnvironmentObjectIndex = -1;
        m_hoverCellX = -1;
        m_hoverCellZ = -1;
    }

    // 条件に該当する場合は、後続処理に必要な値を準備します。
    if (m_editMode == EditMode::Height)
    {
        int terrainSelectionModeIndex = static_cast<int>(m_terrainSelectionMode);
        // 条件に該当する場合は、`m_terrainSelectionMode` の状態を更新します。
        if (ImGui::Combo(u8"地形選択", &terrainSelectionModeIndex, kTerrainSelectionModeLabels, IM_ARRAYSIZE(kTerrainSelectionModeLabels)))
        {
            m_terrainSelectionMode = static_cast<TerrainSelectionMode>(terrainSelectionModeIndex);
            ClearTerrainSelection();
        }
    }

    ImGui::End();
}

void SceneNarakuPieceEditor::DrawPieceConnectionWindow()
{
    EDITOR_PROFILE_FUNCTION();
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!m_showPieceConnectionWindow)
    {
        return;
    }

    EDITOR_PROFILE_WINDOW(u8"接続設定");
    ImGui::SetNextWindowPos(ImVec2(16.0f, 480.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(380.0f, 420.0f), ImGuiCond_FirstUseEver);
    // 条件に該当する場合は、`m_previewImageSize` の状態を更新します。
    if (!ImGui::Begin(u8"接続設定", &m_showPieceConnectionWindow))
    {
        m_previewImageSize = {};
        ImGui::End();
        return;
    }

    if (m_piece.isSurface)
    {
        ImGui::SeparatorText(u8"地上施設設定");
        ImGui::BeginChild("SurfaceFacilitySettings", ImVec2(0.0f, 240.0f), true, ImGuiWindowFlags_AlwaysVerticalScrollbar);

        static const char* kFacilityLabels[] = {
            u8"なし", u8"自宅", u8"商店", u8"武具屋", u8"レストラン＋受注受付", u8"奈落塔出入口" };
        static const char* kDirectionLabels[] = { u8"北", u8"南", u8"東", u8"西" };
        int facilityType = static_cast<int>(m_piece.surfaceFacility.type);
        if (ImGui::Combo(u8"地上施設", &facilityType, kFacilityLabels, IM_ARRAYSIZE(kFacilityLabels)))
        {
            PushUndoSnapshot();
            m_piece.surfaceFacility.type = static_cast<NarakuPiece::SurfaceFacilityType>(facilityType);
            MarkPieceDirty();
        }
        int facilityCell[2] = { m_piece.surfaceFacility.cell.x, m_piece.surfaceFacility.cell.z };
        if (ImGui::InputInt2(u8"施設左上セル", facilityCell))
        {
            PushUndoSnapshot();
            m_piece.surfaceFacility.cell = { facilityCell[0], facilityCell[1] };
            MarkPieceDirty();
        }
        if (ImGui::Button(u8"選択セルへ2x2施設を配置"))
        {
            PushUndoSnapshot();
            m_piece.surfaceFacility.cell = { m_selectedCellX, m_selectedCellZ };
            MarkPieceDirty();
        }
        int facing = static_cast<int>(m_piece.surfaceFacility.facing);
        if (ImGui::Combo(u8"施設正面", &facing, kDirectionLabels, IM_ARRAYSIZE(kDirectionLabels)))
        {
            PushUndoSnapshot();
            m_piece.surfaceFacility.facing = static_cast<NarakuPiece::Direction>(facing);
            MarkPieceDirty();
        }
        char modelPath[260] = {};
        std::snprintf(modelPath, sizeof(modelPath), "%s", m_piece.surfaceFacility.modelPath.c_str());
        if (ImGui::InputText(u8"施設モデル相対パス", modelPath, sizeof(modelPath)))
        {
            if (ImGui::IsItemActivated()) PushUndoSnapshot();
            m_piece.surfaceFacility.modelPath = modelPath;
            MarkPieceDirty();
        }
        if (ImGui::Button(u8"モデル再読込"))
        {
            ReleaseSurfaceFacilityPreviewModel();
            SetMessage(u8"地上施設モデルを再読み込みします");
        }
        float offset[3] = { m_piece.surfaceFacility.offsetX, m_piece.surfaceFacility.offsetY, m_piece.surfaceFacility.offsetZ };
        if (ImGui::DragFloat3(u8"施設位置補正", offset, 0.05f))
        {
            if (ImGui::IsItemActivated()) PushUndoSnapshot();
            m_piece.surfaceFacility.offsetX = offset[0]; m_piece.surfaceFacility.offsetY = offset[1]; m_piece.surfaceFacility.offsetZ = offset[2];
            MarkPieceDirty();
        }
        float scale[3] = { m_piece.surfaceFacility.scaleX, m_piece.surfaceFacility.scaleY, m_piece.surfaceFacility.scaleZ };
        if (ImGui::DragFloat3(u8"施設拡大率", scale, 0.05f, 0.01f, 100.0f))
        {
            if (ImGui::IsItemActivated()) PushUndoSnapshot();
            m_piece.surfaceFacility.scaleX = scale[0]; m_piece.surfaceFacility.scaleY = scale[1]; m_piece.surfaceFacility.scaleZ = scale[2];
            MarkPieceDirty();
        }
        int rotation = m_piece.surfaceFacility.rotationQuarterTurns;
        if (ImGui::SliderInt(u8"施設Y回転(90度単位)", &rotation, 0, 3))
        {
            PushUndoSnapshot();
            m_piece.surfaceFacility.rotationQuarterTurns = rotation;
            MarkPieceDirty();
        }

        ImGui::EndChild();
        ImGui::Separator();
    }

    ImGui::BeginDisabled(m_piece.isSurface);

    int stageRoleIndex = ToStageRoleIndex(m_piece.stageRole);
    // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
    if (ImGui::Combo(u8"ステージ役割", &stageRoleIndex, kStageRoleLabels, IM_ARRAYSIZE(kStageRoleLabels)))
    {
        PushUndoSnapshot();
        m_piece.stageRole = FromStageRoleIndex(stageRoleIndex);
        if (m_piece.stageRole != NarakuPiece::StageRole::Base)
        {
            m_piece.baseType = NarakuPiece::BaseType::None;
        }
        MarkPieceDirty();
    }

    int baseTypeIndex = static_cast<int>(m_piece.baseType);
    if (ImGui::Combo(u8"拠点種別", &baseTypeIndex, kBaseTypeLabels, IM_ARRAYSIZE(kBaseTypeLabels)))
    {
        PushUndoSnapshot();
        m_piece.baseType = static_cast<NarakuPiece::BaseType>(baseTypeIndex);
        m_piece.stageRole = m_piece.baseType == NarakuPiece::BaseType::None
            ? NarakuPiece::StageRole::Normal
            : NarakuPiece::StageRole::Base;
        MarkPieceDirty();
    }

    int stageCategoryIndex = ToStageCategoryIndex(m_piece.stageCategory);
    // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
    if (ImGui::Combo(u8"ステージカテゴリ", &stageCategoryIndex, kStageCategoryLabels, IM_ARRAYSIZE(kStageCategoryLabels)))
    {
        PushUndoSnapshot();
        m_piece.stageCategory = FromStageCategoryIndex(stageCategoryIndex);
        MarkPieceDirty();
    }

    const auto drawEdgeCategoryCombo = [&](const char* label, NarakuPiece::StageCategory& category)
    {
        int edgeIndex = ToStageCategoryIndex(category);
        // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
        if (ImGui::Combo(label, &edgeIndex, kStageCategoryLabels, IM_ARRAYSIZE(kStageCategoryLabels)))
        {
            PushUndoSnapshot();
            category = FromStageCategoryIndex(edgeIndex);
            MarkPieceDirty();
        }
    };

    ImGui::SeparatorText(u8"接続辺カテゴリ");
    drawEdgeCategoryCombo(u8"北", m_piece.edgeCategories.north);
    drawEdgeCategoryCombo(u8"南", m_piece.edgeCategories.south);
    drawEdgeCategoryCombo(u8"東", m_piece.edgeCategories.east);
    drawEdgeCategoryCombo(u8"西", m_piece.edgeCategories.west);

    ImGui::SeparatorText(u8"接続辺ロック");
    bool northLocked = m_piece.lockedEdges.north;
    // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
    if (ImGui::Checkbox(u8"北をロック", &northLocked))
    {
        PushUndoSnapshot();
        m_piece.lockedEdges.north = northLocked;
        MarkPieceDirty();
    }
    bool southLocked = m_piece.lockedEdges.south;
    // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
    if (ImGui::Checkbox(u8"南をロック", &southLocked))
    {
        PushUndoSnapshot();
        m_piece.lockedEdges.south = southLocked;
        MarkPieceDirty();
    }
    bool eastLocked = m_piece.lockedEdges.east;
    // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
    if (ImGui::Checkbox(u8"東をロック", &eastLocked))
    {
        PushUndoSnapshot();
        m_piece.lockedEdges.east = eastLocked;
        MarkPieceDirty();
    }
    bool westLocked = m_piece.lockedEdges.west;
    // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
    if (ImGui::Checkbox(u8"西をロック", &westLocked))
    {
        PushUndoSnapshot();
        m_piece.lockedEdges.west = westLocked;
        MarkPieceDirty();
    }

    ImGui::SeparatorText(u8"床間接続");
    ImGui::Text(u8"現在の床ID: %d / 選択セル: (%d, %d)",
        GetActiveFloorLayerId(), m_selectedCellX, m_selectedCellZ);
    if (ImGui::Button(u8"選択セルを接続元に設定") && IsValidCell(m_selectedCellX, m_selectedCellZ))
    {
        m_floorConnectionStartSet = true;
        m_floorConnectionStartLayerId = GetActiveFloorLayerId();
        m_floorConnectionStartCell = { m_selectedCellX, m_selectedCellZ };
        SetMessage(u8"接続先の床とセルを選択してください");
    }
    if (m_floorConnectionStartSet)
    {
        ImGui::Text(u8"接続元: 床%d (%d, %d)", m_floorConnectionStartLayerId,
            m_floorConnectionStartCell.x, m_floorConnectionStartCell.z);
    }
    int connectionType = static_cast<int>(m_newFloorConnectionType);
    static const char* kConnectionTypeLabels[] = { u8"徒歩接続", u8"ロープ接続" };
    ImGui::Combo(u8"接続方法", &connectionType, kConnectionTypeLabels, IM_ARRAYSIZE(kConnectionTypeLabels));
    m_newFloorConnectionType = static_cast<NarakuPiece::FloorConnectionType>(connectionType);
    if (ImGui::Button(u8"選択セルを接続先にして追加") && m_floorConnectionStartSet &&
        IsValidCell(m_selectedCellX, m_selectedCellZ))
    {
        const int targetFloorId = GetActiveFloorLayerId();
        const int cellDeltaX = m_selectedCellX - m_floorConnectionStartCell.x;
        const int cellDeltaZ = m_selectedCellZ - m_floorConnectionStartCell.z;
        if (targetFloorId == m_floorConnectionStartLayerId &&
            m_newFloorConnectionType == NarakuPiece::FloorConnectionType::Walk)
        {
            SetMessage(u8"同じ床のセル同士を結ぶ場合はロープ接続を選択してください");
        }
        else if (m_newFloorConnectionType == NarakuPiece::FloorConnectionType::Walk &&
            std::abs(cellDeltaX) + std::abs(cellDeltaZ) > 1)
        {
            SetMessage(u8"離れたセル同士は徒歩接続にできません。隣接セルを選択してください");
        }
        else
        {
            PushUndoSnapshot();
            NarakuPiece::FloorConnectionData connection;
            connection.fromFloorLayerId = m_floorConnectionStartLayerId;
            connection.fromCell = m_floorConnectionStartCell;
            connection.toFloorLayerId = targetFloorId;
            connection.toCell = { m_selectedCellX, m_selectedCellZ };
            connection.type = m_newFloorConnectionType;

            const auto setFloorVertexWorld = [&](int floorId, int vertexX, int vertexZ, float worldY)
            {
                std::vector<float>* heights = nullptr;
                float baseHeight = 0.0f;
                if (floorId == 0)
                {
                    heights = &m_piece.heights;
                }
                else
                {
                    const auto found = std::find_if(m_piece.additionalFloorLayers.begin(), m_piece.additionalFloorLayers.end(),
                        [floorId](const NarakuPiece::FloorLayerData& floor) { return floor.id == floorId; });
                    if (found == m_piece.additionalFloorLayers.end()) return;
                    heights = &found->heights;
                    baseHeight = found->baseHeight;
                }
                const int index = vertexZ * m_piece.gridWidth + vertexX;
                if (index < 0 || index >= static_cast<int>(heights->size())) return;
                (*heights)[static_cast<size_t>(index)] = ClampFloat(ClampFloat(worldY, -60.0f, 60.0f) - baseHeight, -20.0f, 20.0f);
            };

            struct VertexPair
            {
                int fromX;
                int fromZ;
                int toX;
                int toZ;
            };
            std::vector<VertexPair> sharedVertices;
            if (connection.type == NarakuPiece::FloorConnectionType::Walk)
            {
                if (cellDeltaX == 0 && cellDeltaZ == 0)
                {
                    sharedVertices = {
                        { connection.fromCell.x, connection.fromCell.z, connection.toCell.x, connection.toCell.z },
                        { connection.fromCell.x + 1, connection.fromCell.z, connection.toCell.x + 1, connection.toCell.z },
                        { connection.fromCell.x, connection.fromCell.z + 1, connection.toCell.x, connection.toCell.z + 1 },
                        { connection.fromCell.x + 1, connection.fromCell.z + 1, connection.toCell.x + 1, connection.toCell.z + 1 }
                    };
                }
                else if (cellDeltaX == 1)
                {
                    sharedVertices = {
                        { connection.fromCell.x + 1, connection.fromCell.z, connection.toCell.x, connection.toCell.z },
                        { connection.fromCell.x + 1, connection.fromCell.z + 1, connection.toCell.x, connection.toCell.z + 1 }
                    };
                }
                else if (cellDeltaX == -1)
                {
                    sharedVertices = {
                        { connection.fromCell.x, connection.fromCell.z, connection.toCell.x + 1, connection.toCell.z },
                        { connection.fromCell.x, connection.fromCell.z + 1, connection.toCell.x + 1, connection.toCell.z + 1 }
                    };
                }
                else if (cellDeltaZ == 1)
                {
                    sharedVertices = {
                        { connection.fromCell.x, connection.fromCell.z + 1, connection.toCell.x, connection.toCell.z },
                        { connection.fromCell.x + 1, connection.fromCell.z + 1, connection.toCell.x + 1, connection.toCell.z }
                    };
                }
                else
                {
                    sharedVertices = {
                        { connection.fromCell.x, connection.fromCell.z, connection.toCell.x, connection.toCell.z + 1 },
                        { connection.fromCell.x + 1, connection.fromCell.z, connection.toCell.x + 1, connection.toCell.z + 1 }
                    };
                }
            }

            float maximumDifference = 0.0f;
            for (const VertexPair& pair : sharedVertices)
            {
                const float fromY = GetFloorHeight(connection.fromFloorLayerId, pair.fromX, pair.fromZ);
                const float toY = GetFloorHeight(connection.toFloorLayerId, pair.toX, pair.toZ);
                const float difference = std::fabs(fromY - toY);
                maximumDifference = std::max(maximumDifference, difference);
                if (difference < 0.55f)
                {
                    const float lower = std::min(fromY, toY);
                    setFloorVertexWorld(connection.fromFloorLayerId, pair.fromX, pair.fromZ, lower);
                    setFloorVertexWorld(connection.toFloorLayerId, pair.toX, pair.toZ, lower);
                }
                else if (difference < 2.0f)
                {
                    const float lower = std::min(fromY, toY);
                    if (fromY >= toY) setFloorVertexWorld(connection.fromFloorLayerId, pair.fromX, pair.fromZ, lower + 2.0f);
                    else setFloorVertexWorld(connection.toFloorLayerId, pair.toX, pair.toZ, lower + 2.0f);
                }
            }
            if (connection.type == NarakuPiece::FloorConnectionType::Walk && maximumDifference >= 0.55f)
                connection.type = NarakuPiece::FloorConnectionType::Rope;
            m_piece.floorConnections.push_back(connection);
            m_floorConnectionStartSet = false;
            MarkPieceDirty();
            SetMessage(connection.type == NarakuPiece::FloorConnectionType::Rope
                ? u8"徒歩移動できない高低差のためロープ接続を追加しました"
                : u8"徒歩接続を追加しました");
        }
    }
    for (size_t index = 0; index < m_piece.floorConnections.size(); ++index)
    {
        const NarakuPiece::FloorConnectionData& connection = m_piece.floorConnections[index];
        ImGui::PushID(static_cast<int>(index));
        ImGui::Text(u8"床%d(%d,%d) → 床%d(%d,%d) [%s]",
            connection.fromFloorLayerId, connection.fromCell.x, connection.fromCell.z,
            connection.toFloorLayerId, connection.toCell.x, connection.toCell.z,
            connection.type == NarakuPiece::FloorConnectionType::Rope ? u8"ロープ" : u8"徒歩");
        ImGui::SameLine();
        if (ImGui::SmallButton(u8"削除"))
        {
            PushUndoSnapshot();
            m_piece.floorConnections.erase(m_piece.floorConnections.begin() + static_cast<std::ptrdiff_t>(index));
            MarkPieceDirty();
            ImGui::PopID();
            break;
        }
        ImGui::PopID();
    }

    ImGui::EndDisabled();
    ImGui::End();
}

void SceneNarakuPieceEditor::DrawTerrainEditWindow()
{
    EDITOR_PROFILE_FUNCTION();
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!m_showTerrainEditWindow)
    {
        return;
    }

    EDITOR_PROFILE_WINDOW(u8"地形編集");
    ImGui::SetNextWindowPos(ImVec2(392.0f, 16.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(420.0f, 340.0f), ImGuiCond_FirstUseEver);
    // 条件に該当する場合は、`m_previewImageSize` の状態を更新します。
    if (!ImGui::Begin(u8"地形編集", &m_showTerrainEditWindow))
    {
        m_previewImageSize = {};
        ImGui::End();
        return;
    }

    ImGui::SeparatorText(u8"床レイヤー");
    ImGui::Text(u8"編集中: %s (%d/%d)",
        m_activeFloorLayer == 0 ? u8"主床" : u8"追加床",
        m_activeFloorLayer,
        static_cast<int>(m_piece.additionalFloorLayers.size()));
    if (ImGui::Button(u8"前の床") && m_activeFloorLayer > 0) --m_activeFloorLayer;
    ImGui::SameLine();
    if (ImGui::Button(u8"次の床") && m_activeFloorLayer < static_cast<int>(m_piece.additionalFloorLayers.size())) ++m_activeFloorLayer;
    ImGui::SameLine();
    if (ImGui::Button(u8"床を追加"))
    {
        PushUndoSnapshot();
        NarakuPiece::FloorLayerData floor;
        floor.id = static_cast<int>(m_piece.additionalFloorLayers.size()) + 1;
        floor.category = NarakuPiece::FloorCategory::Unspecified;
        floor.baseHeight = 4.0f;
        floor.heights.assign(m_piece.heights.size(), 0.0f);
        floor.cells.assign(m_piece.cells.size(), NarakuPiece::CellData{});
        for (NarakuPiece::CellData& cell : floor.cells) cell.deleted = true;
        m_piece.additionalFloorLayers.push_back(std::move(floor));
        m_activeFloorLayer = static_cast<int>(m_piece.additionalFloorLayers.size());
        MarkPieceDirty();
        SetMessage(u8"追加床を作成しました。橋にするセルの削除状態を解除してください。");
    }
    static const char* kFloorCategoryLabels[] = { u8"指定なし", u8"通常床", u8"橋", u8"足場" };
    NarakuPiece::FloorCategory* activeCategory = &m_piece.mainFloorCategory;
    if (m_activeFloorLayer > 0)
        activeCategory = &m_piece.additionalFloorLayers[static_cast<size_t>(m_activeFloorLayer - 1)].category;
    int floorCategoryIndex = static_cast<int>(*activeCategory);
    if (ImGui::Combo(u8"床カテゴリ", &floorCategoryIndex, kFloorCategoryLabels, IM_ARRAYSIZE(kFloorCategoryLabels)))
    {
        PushUndoSnapshot();
        *activeCategory = static_cast<NarakuPiece::FloorCategory>(floorCategoryIndex);
        MarkPieceDirty();
    }
    const int totalFloorCount = 1 + static_cast<int>(m_piece.additionalFloorLayers.size());
    ImGui::Text(u8"床構成: %s (%d床)", totalFloorCount == 1 ? u8"単床" : (totalFloorCount == 2 ? u8"二重床" : u8"多重床"), totalFloorCount);
    if (m_activeFloorLayer > 0)
    {
        NarakuPiece::FloorLayerData& floor = m_piece.additionalFloorLayers[static_cast<size_t>(m_activeFloorLayer - 1)];
        float baseHeight = floor.baseHeight;
        if (ImGui::DragFloat(u8"床の基準Y", &baseHeight, 0.1f, -40.0f, 40.0f, "%.2f"))
        {
            floor.baseHeight = baseHeight;
            MarkPieceDirty();
        }
        if (ImGui::Button(u8"現在の追加床を削除"))
        {
            PushUndoSnapshot();
            const int deletedFloorId = floor.id;
            m_piece.floorConnections.erase(
                std::remove_if(m_piece.floorConnections.begin(), m_piece.floorConnections.end(),
                    [deletedFloorId](const NarakuPiece::FloorConnectionData& connection)
                    { return connection.fromFloorLayerId == deletedFloorId || connection.toFloorLayerId == deletedFloorId; }),
                m_piece.floorConnections.end());
            m_piece.additionalFloorLayers.erase(m_piece.additionalFloorLayers.begin() + (m_activeFloorLayer - 1));
            m_activeFloorLayer = std::max(0, m_activeFloorLayer - 1);
            MarkPieceDirty();
        }
    }

    // 条件に該当する場合は、`ImGui::TextUnformatted` の処理を実行します。
    if (m_editMode != EditMode::Height)
    {
        ImGui::TextUnformatted(u8"地形編集モードを高さ編集にすると操作できます。");
        m_previewImageSize = {};
        ImGui::End();
        return;
    }

    // 現在の選択単位に対応する地形編集UIだけを描画します。
    if (m_terrainSelectionMode == TerrainSelectionMode::Vertex)
    {
        DrawVertexTerrainControls();
    }
    else
    {
        DrawCellTerrainControls();
    }

    ImGui::End();
}

void SceneNarakuPieceEditor::DrawVertexTerrainControls()
{
    EDITOR_PROFILE_FUNCTION();
    ImGui::TextUnformatted(u8"左クリック: 単一選択");
    ImGui::TextUnformatted(u8"左ドラッグ: 選択頂点の高さ編集");
    ImGui::TextUnformatted(u8"Shift+左クリック/左ドラッグ: 追加選択");
    ImGui::TextUnformatted(u8"Ctrl+左クリック/左ドラッグ: トグル選択");
    ImGui::Checkbox(u8"高さグリッドを表示", &m_showHeightGridWindow);
    ImGui::Text("%s (%d, %d)", u8"主選択頂点", m_selectedX, m_selectedZ);
    ImGui::Text("%s %d", u8"選択数", static_cast<int>(m_selectedVertices.size()));

    float selectedRelativeHeight = GetHeight(m_selectedX, m_selectedZ) - GetActiveFloorBaseHeight();
    // 高さ入力のドラッグ開始時に一度だけUndo状態を保存します。
    if (ImGui::DragFloat(u8"相対頂点高さ", &selectedRelativeHeight, 0.05f, -20.0f, 20.0f, "%.2f"))
    {
        // 同じドラッグ操作で履歴を重複作成しないよう開始時だけ保存します。
        if (!m_heightDragFloatEditing)
        {
            PushUndoSnapshot();
            m_heightDragFloatEditing = true;
        }
        SetSelectedVerticesHeight(GetActiveFloorBaseHeight() + selectedRelativeHeight);
    }
    // 入力終了後は次のドラッグ操作を新しい編集として扱います。
    if (ImGui::IsItemDeactivatedAfterEdit())
    {
        m_heightDragFloatEditing = false;
    }
    // 項目が操作中でない場合もドラッグ状態を確実に解除します。
    else if (!ImGui::IsItemActive())
    {
        m_heightDragFloatEditing = false;
    }
    ImGui::Text(u8"最終Y: %.2f", GetHeight(m_selectedX, m_selectedZ));

    // 主選択だけを残す操作が押された時に複数選択を整理します。
    if (ImGui::Button(u8"主選択だけにする"))
    {
        KeepOnlyActiveVertexSelected();
    }
    // 選択頂点のリセット操作を履歴付きで実行します。
    if (ImGui::Button(u8"選択頂点を0に戻す"))
    {
        ResetSelectedVertexHeights();
    }
    // 全頂点のリセット操作を履歴付きで実行します。
    if (ImGui::Button(u8"全頂点を0に戻す"))
    {
        ResetAllVertexHeights();
    }
}

void SceneNarakuPieceEditor::DrawCellTerrainControls()
{
    EDITOR_PROFILE_FUNCTION();
    m_heightDragFloatEditing = false;
    ImGui::TextUnformatted(u8"左クリック: 単一選択");
    ImGui::TextUnformatted(u8"Shift+左クリック: 追加選択");
    ImGui::TextUnformatted(u8"Ctrl+左クリック: トグル選択");
    ImGui::TextUnformatted(u8"Shift+左ドラッグ: 範囲選択");
    ImGui::TextUnformatted(u8"Delete: 選択セルを削除");
    ImGui::Text("%s (%d, %d)", u8"主選択セル", m_selectedCellX, m_selectedCellZ);
    ImGui::Text("%s %d", u8"選択数", static_cast<int>(m_selectedCells.size()));

    // セルが一つも選択されていない場合は属性UIを表示しません。
    if (m_selectedCells.empty())
    {
        return;
    }

    const NarakuPiece::CellData* const primaryCell = GetCellData(m_selectedCellX, m_selectedCellZ);
    // 主選択セルが有効範囲外の場合は属性参照を行いません。
    if (primaryCell == nullptr)
    {
        return;
    }
    DrawSelectedCellControls(*primaryCell);
}

void SceneNarakuPieceEditor::DrawSelectedCellControls(const NarakuPiece::CellData& primaryCell)
{
    EDITOR_PROFILE_FUNCTION();
    bool deleted = primaryCell.deleted;
    // 削除状態の変更を選択中の全セルへ反映します。
    if (ImGui::Checkbox(u8"削除済みセル", &deleted))
    {
        ApplySelectedCellFlag(&NarakuPiece::CellData::deleted, deleted);
    }

    bool walkable = primaryCell.walkable;
    // 歩行可否の変更を選択中の全セルへ反映します。
    if (ImGui::Checkbox(u8"歩行可能", &walkable))
    {
        ApplySelectedCellFlag(&NarakuPiece::CellData::walkable, walkable);
    }

    bool hole = primaryCell.hole;
    if (ImGui::Checkbox(u8"段階穴", &hole))
    {
        ApplySelectedCellFlag(&NarakuPiece::CellData::hole, hole);
        if (hole)
        {
            for (const CellSelection& selection : m_selectedCells)
            {
                NarakuPiece::CellData* cell = GetCellData(selection.x, selection.z);
                if (cell == nullptr) continue;
                cell->deleted = false;
                cell->walkable = true;
                cell->ropeAllowed = false;
                cell->miningAllowed = false;
                cell->enemySpawnAllowed = false;
                cell->waterDepth = NarakuPiece::WaterDepth::None;
            }
        }
    }

    bool ropeAllowed = primaryCell.ropeAllowed;
    // ロープ設置可否の変更を選択中の全セルへ反映します。
    if (ImGui::Checkbox(u8"ロープ設置可", &ropeAllowed))
    {
        ApplySelectedCellFlag(&NarakuPiece::CellData::ropeAllowed, ropeAllowed);
    }

    bool miningAllowed = primaryCell.miningAllowed;
    // 採掘ポイント設置可否の変更を選択中の全セルへ反映します。
    if (ImGui::Checkbox(u8"採掘ポイント設置可", &miningAllowed))
    {
        ApplySelectedCellFlag(&NarakuPiece::CellData::miningAllowed, miningAllowed);
    }

    bool enemySpawnAllowed = primaryCell.enemySpawnAllowed;
    // 敵スポーン可否の変更を選択中の全セルへ反映します。
    if (ImGui::Checkbox(u8"敵スポーン可", &enemySpawnAllowed))
    {
        ApplySelectedCellFlag(&NarakuPiece::CellData::enemySpawnAllowed, enemySpawnAllowed);
    }

    int groundTextureId = std::max(0, primaryCell.groundTextureId);
    // 地面テクスチャIDの変更を選択中の全セルへ反映します。
    if (ImGui::DragInt(u8"地面テクスチャID", &groundTextureId, 0.1f, 0, 999))
    {
        ApplySelectedCellGroundTextureId(groundTextureId);
    }

    // 削除ボタンで選択中の全セルを削除状態へ変更します。
    if (ImGui::Button(u8"削除"))
    {
        ApplySelectedCellFlag(&NarakuPiece::CellData::deleted, true);
    }
    ImGui::SameLine();
    // 復元ボタンで選択中の全セルを有効状態へ戻します。
    if (ImGui::Button(u8"復元"))
    {
        ApplySelectedCellFlag(&NarakuPiece::CellData::deleted, false);
    }
}

void SceneNarakuPieceEditor::DrawGridObjectPlacementWindow()
{
    EDITOR_PROFILE_FUNCTION();
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!m_showGridObjectPlacementWindow)
    {
        return;
    }

    EDITOR_PROFILE_WINDOW(u8"配置ツール");
    ImGui::SetNextWindowPos(ImVec2(16.0f, 780.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360.0f, 190.0f), ImGuiCond_FirstUseEver);
    // 条件に該当する場合は、`m_previewImageSize` の状態を更新します。
    if (!ImGui::Begin(u8"配置ツール", &m_showGridObjectPlacementWindow))
    {
        m_previewImageSize = {};
        ImGui::End();
        return;
    }

    // 条件に該当する場合は、`ImGui::TextUnformatted` の処理を実行します。
    if (m_editMode != EditMode::GridObject)
    {
        ImGui::TextUnformatted(u8"編集モードをゲームオブジェクト配置にすると操作できます。");
        m_previewImageSize = {};
        ImGui::End();
        return;
    }

    int toolIndex = static_cast<int>(m_gridObjectTool);
    // 条件に該当する場合は、`m_gridObjectTool` の状態を更新します。
    if (ImGui::Combo(u8"配置ツール", &toolIndex, kGridObjectToolLabels, IM_ARRAYSIZE(kGridObjectToolLabels)))
    {
        m_gridObjectTool = static_cast<GridObjectTool>(toolIndex);
    }
    ImGui::TextUnformatted(u8"左クリックでセルにゲームオブジェクトを配置または選択します。");
    ImGui::TextUnformatted(u8"採掘ポイントは同一セルに重複配置できません。");
    ImGui::TextUnformatted(u8"釣り地点は池・湖をクリックすると、隣接する歩行可能な陸地・溜りへ自動配置されます。");
    ImGui::TextUnformatted(u8"ロープ上端と下端はロープ用セルに配置します。");
    ImGui::TextUnformatted(u8"開始帰還候補は候補セルに配置します。");
    ImGui::Text("%s (%d, %d)", u8"ホバーセル", m_hoverCellX, m_hoverCellZ);

    // 条件に該当する場合は、`ImGui::SeparatorText` の処理を実行します。
    if (m_gridObjectTool == GridObjectTool::MiningPoint)
    {
        ImGui::SeparatorText(u8"新規採掘ポイント設定");
        ImGui::SliderInt(u8"見た目タイプ", &m_newMiningVisualType, 0, 3);
        ImGui::Checkbox(u8"初回採取済み", &m_newMiningInitiallyRecorded);
    }
    else if (m_gridObjectTool == GridObjectTool::Water)
    {
        static const char* kWaterDepthLabels[] = { u8"解除", u8"溜り", u8"池", u8"湖" };
        int waterDepth = static_cast<int>(m_newWaterDepth);
        if (ImGui::Combo(u8"水場属性", &waterDepth, kWaterDepthLabels, IM_ARRAYSIZE(kWaterDepthLabels)))
        {
            m_newWaterDepth = static_cast<NarakuPiece::WaterDepth>(waterDepth);
        }
    }

    ImGui::End();
}

void SceneNarakuPieceEditor::DrawGridObjectSelectionWindow()
{
    EDITOR_PROFILE_FUNCTION();
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!m_showGridObjectSelectionWindow)
    {
        return;
    }

    EDITOR_PROFILE_WINDOW(u8"選択オブジェクト");
    ImGui::SetNextWindowPos(ImVec2(392.0f, 372.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360.0f, 280.0f), ImGuiCond_FirstUseEver);
    // 条件に該当する場合は、`m_previewImageSize` の状態を更新します。
    if (!ImGui::Begin(u8"選択オブジェクト", &m_showGridObjectSelectionWindow))
    {
        m_previewImageSize = {};
        ImGui::End();
        return;
    }

    // 値の種類に対応する処理を選択します。
    switch (m_selectedGridObjectKind)
    {
    case GridObjectKind::MiningPoint:
        // 条件に該当する場合は、対応する編集処理を実行します。
        if (m_selectedMiningPointIndex >= 0 &&
            m_selectedMiningPointIndex < static_cast<int>(m_piece.miningPoints.size()))
        {
            NarakuPiece::MiningPointData& point = m_piece.miningPoints[static_cast<size_t>(m_selectedMiningPointIndex)];
            ImGui::Text("%s (%d, %d)", u8"採掘ポイント", point.cell.x, point.cell.z);

            char miningIdBuffer[128] = {};
            std::snprintf(miningIdBuffer, sizeof(miningIdBuffer), "%s", point.id.c_str());
            const bool miningIdChanged = ImGui::InputText(u8"ID", miningIdBuffer, sizeof(miningIdBuffer));
            // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
            if (ImGui::IsItemActivated())
            {
                PushUndoSnapshot();
            }
            // 条件に該当する場合は、`point.id` の状態を更新します。
            if (miningIdChanged)
            {
                point.id = miningIdBuffer;
                MarkPieceDirty();
            }

            int visualType = point.visualType;
            // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
            if (ImGui::SliderInt(u8"見た目タイプ", &visualType, 0, 3))
            {
                PushUndoSnapshot();
                point.visualType = visualType;
                MarkPieceDirty();
            }

            bool initiallyRecorded = point.initiallyRecorded;
            // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
            if (ImGui::Checkbox(u8"初期記録済み", &initiallyRecorded))
            {
                PushUndoSnapshot();
                point.initiallyRecorded = initiallyRecorded;
                MarkPieceDirty();
            }

            // 条件に該当する場合は、`DeleteSelectedGridObject` の処理を実行します。
            if (ImGui::Button(u8"採掘ポイントを削除"))
            {
                DeleteSelectedGridObject();
            }
        }
        else
        {
            ClearGridObjectSelection();
            ImGui::TextUnformatted(u8"採掘ポイントが未選択です");
        }
        break;

    case GridObjectKind::FishingPoint:
        if (m_selectedFishingPointIndex >= 0 &&
            m_selectedFishingPointIndex < static_cast<int>(m_piece.fishingPoints.size()))
        {
            NarakuPiece::FishingPointData& point = m_piece.fishingPoints[static_cast<size_t>(m_selectedFishingPointIndex)];
            ImGui::Text("%s (%d, %d)", u8"釣り地点（岸）", point.shoreCell.x, point.shoreCell.z);
            ImGui::Text("%s (%d, %d)", u8"対象水面", point.waterCell.x, point.waterCell.z);
            char idBuffer[128] = {};
            std::snprintf(idBuffer, sizeof(idBuffer), "%s", point.id.c_str());
            if (ImGui::InputText(u8"ID", idBuffer, sizeof(idBuffer)))
            {
                point.id = idBuffer;
                MarkPieceDirty();
            }
            if (ImGui::Button(u8"釣り地点を削除")) DeleteSelectedGridObject();
        }
        else
        {
            ClearGridObjectSelection();
            ImGui::TextUnformatted(u8"釣り地点が未選択です");
        }
        break;

    case GridObjectKind::Rope:
    {
        bool enabled = m_piece.rope.enabled;
        // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
        if (ImGui::Checkbox(u8"ロープを有効化", &enabled))
        {
            PushUndoSnapshot();
            m_piece.rope.enabled = enabled;
            MarkPieceDirty();
        }
        ImGui::Text("%s (%d, %d)", u8"ロープ上端", m_piece.rope.top.x, m_piece.rope.top.z);
        ImGui::Text("%s (%d, %d)", u8"ロープ下端", m_piece.rope.bottom.x, m_piece.rope.bottom.z);
        // 条件に該当する場合は、`DeleteSelectedGridObject` の処理を実行します。
        if (ImGui::Button(u8"ロープを削除"))
        {
            DeleteSelectedGridObject();
        }
        break;
    }

    case GridObjectKind::HoleRope:
        ImGui::Text("%s (%d, %d)", u8"穴用ロープ支柱", m_piece.holeRope.supportCell.x, m_piece.holeRope.supportCell.z);
        ImGui::Text("%s (%d, %d)", u8"対象の段階穴", m_piece.holeRope.holeCell.x, m_piece.holeRope.holeCell.z);
        if (ImGui::Button(u8"穴用ロープ設置を削除")) DeleteSelectedGridObject();
        break;

    case GridObjectKind::StartReturn:
    {
        bool enabled = m_piece.startReturnCandidate.enabled;
        // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
        if (ImGui::Checkbox(u8"開始帰還候補を有効化", &enabled))
        {
            PushUndoSnapshot();
            m_piece.startReturnCandidate.enabled = enabled;
            MarkPieceDirty();
        }
        ImGui::Text("%s (%d, %d)", u8"セル", m_piece.startReturnCandidate.cell.x, m_piece.startReturnCandidate.cell.z);
        int facingIndex = ToDirectionIndex(m_piece.startReturnCandidate.facing);
        // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
        if (ImGui::Combo(u8"向き", &facingIndex, kDirectionLabels, IM_ARRAYSIZE(kDirectionLabels)))
        {
            PushUndoSnapshot();
            m_piece.startReturnCandidate.facing = FromDirectionIndex(facingIndex);
            MarkPieceDirty();
        }
        // 条件に該当する場合は、`DeleteSelectedGridObject` の処理を実行します。
        if (ImGui::Button(u8"開始帰還候補を削除"))
        {
            DeleteSelectedGridObject();
        }
        break;
    }

    case GridObjectKind::LayerRopePoint:
        ImGui::Text("%s (%d, %d)", u8"層間口ロープ端点", m_piece.layerTransition.ropePoint.x, m_piece.layerTransition.ropePoint.z);
        // 条件に該当する場合は、現在の繰り返し処理を終了します。
        if (ImGui::Button(u8"層間口ロープ端点を削除")) DeleteSelectedGridObject();
        break;

    case GridObjectKind::LayerLoadPoint:
        ImGui::Text("%s (%d, %d)", u8"層間口ロード地点", m_piece.layerTransition.loadPoint.x, m_piece.layerTransition.loadPoint.z);
        // 条件に該当する場合は、現在の繰り返し処理を終了します。
        if (ImGui::Button(u8"層間口ロード地点を削除")) DeleteSelectedGridObject();
        break;

    case GridObjectKind::None:
    default:
        ImGui::TextUnformatted(u8"ゲームオブジェクトが未選択です");
        break;
    }

    ImGui::End();
}

void SceneNarakuPieceEditor::DrawEnvironmentAssetsWindow()
{
    EDITOR_PROFILE_FUNCTION();
    // 条件に該当する場合は、`EDITOR_PROFILE_WINDOW` の処理を実行します。
    if (!m_showEnvironmentAssetsWindow) return;

    EDITOR_PROFILE_WINDOW(u8"Assets");
    ImGui::SetNextWindowPos(ImVec2(768.0f, 668.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(460.0f, 330.0f), ImGuiCond_FirstUseEver);
    // 条件に該当する場合は、`ImGui::End` の処理を実行します。
    if (!ImGui::Begin("Assets", &m_showEnvironmentAssetsWindow))
    {
        ImGui::End();
        return;
    }

    ImGui::SetNextItemWidth(160.0f);
    ImGui::SliderFloat(u8"表示サイズ", &m_environmentAssetTileSize, 72.0f, 160.0f, "%.0f px");
    ImGui::Separator();

    // 条件に該当する場合は、`ImGui::TextUnformatted` の処理を実行します。
    if (m_environmentModels.empty())
    {
        ImGui::TextUnformatted(u8"登録モデルなし");
    }
    else
    {
        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        const float availableWidth = ImGui::GetContentRegionAvail().x;
        const float tileSize = std::max(48.0f, std::min(m_environmentAssetTileSize, availableWidth));
        const int columnCount = std::max(1, static_cast<int>((availableWidth + spacing) / (tileSize + spacing)));
        const float padding = 5.0f;
        // 条件に該当する場合は、`for` の処理を実行します。
        if (ImGui::BeginTable("EnvironmentAssetTiles", columnCount, ImGuiTableFlags_SizingStretchSame))
        {
            // 指定した範囲を順に走査し、対象要素を処理します。
            for (size_t index = 0; index < m_environmentModels.size(); ++index)
            {
                ImGui::TableNextColumn();
                ImGui::PushID(static_cast<int>(index));
                const bool selected = m_selectedEnvironmentModelIndex == static_cast<int>(index);
                const ImVec2 tileMin = ImGui::GetCursorScreenPos();
                ImGui::InvisibleButton("##EnvironmentAssetTile", ImVec2(tileSize, tileSize));
                const bool hovered = ImGui::IsItemHovered();
                const bool clicked = ImGui::IsItemClicked();
                ImDrawList* drawList = ImGui::GetWindowDrawList();
                const ImVec2 tileMax(tileMin.x + tileSize, tileMin.y + tileSize);
                const ImU32 backgroundColor = selected
                    ? IM_COL32(48, 102, 156, 255)
                    : hovered ? IM_COL32(47, 55, 67, 255) : IM_COL32(31, 36, 45, 255);
                const ImU32 borderColor = selected ? IM_COL32(125, 200, 255, 255) : IM_COL32(76, 85, 101, 255);
                drawList->AddRectFilled(tileMin, tileMax, backgroundColor, 6.0f);
                drawList->AddRect(tileMin, tileMax, borderColor, 6.0f, 0, selected ? 2.0f : 1.0f);

                const ImVec2 imageMin(tileMin.x + padding, tileMin.y + padding);
                const ImVec2 imageMax(tileMax.x - padding, tileMax.y - 25.0f);
                void* textureId = GetEnvironmentModelThumbnailTextureId(static_cast<int>(index), 128U);
                // 条件に該当する場合は、対応する編集処理を実行します。
                if (textureId != nullptr)
                {
                    drawList->AddImage(textureId, imageMin, imageMax);
                }
                else
                {
                    drawList->AddRectFilled(imageMin, imageMax, IM_COL32(22, 26, 33, 255), 4.0f);
                }

                const std::string& name = m_environmentModels[index].name;
                const ImVec2 textSize = ImGui::CalcTextSize(name.c_str());
                const float textX = textSize.x <= tileSize - padding * 2.0f
                    ? tileMin.x + (tileSize - textSize.x) * 0.5f
                    : tileMin.x + padding;
                drawList->PushClipRect(
                    ImVec2(tileMin.x + padding, tileMax.y - 23.0f),
                    ImVec2(tileMax.x - padding, tileMax.y - 3.0f),
                    true);
                drawList->AddText(ImVec2(textX, tileMax.y - 20.0f), IM_COL32(235, 239, 245, 255), name.c_str());
                drawList->PopClipRect();

                // 条件に該当する場合は、追加条件を確認して処理を絞り込みます。
                if (hovered) ImGui::SetTooltip("%s", name.c_str());
                // 条件に該当する場合は、`m_selectedEnvironmentModelIndex` の状態を更新します。
                if (clicked)
                {
                    m_selectedEnvironmentModelIndex = static_cast<int>(index);
                    m_editMode = EditMode::EnvironmentObject;
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (m_selectedEnvironmentModelIndex >= 0 && m_selectedEnvironmentModelIndex < static_cast<int>(m_environmentModels.size()))
    {
        const EnvironmentModelAsset& asset = m_environmentModels[m_selectedEnvironmentModelIndex];
        ImGui::SeparatorText(u8"選択モデル");
        ImGui::TextUnformatted(asset.name.c_str());
        ImGui::TextWrapped("%s", asset.path.c_str());
        ImGui::Text("%s %.3f, %.3f, %.3f", u8"既定サイズ", asset.defaultScale.x, asset.defaultScale.y, asset.defaultScale.z);
        ImGui::Text("%s %d x %d", u8"セル占有数", asset.footprintX, asset.footprintZ);
        ImGui::TextUnformatted(asset.colliderEnabled ? u8"当たり判定: あり" : u8"当たり判定: なし");
    }

    ImGui::SeparatorText(u8"配置オブジェクト");
    // 条件に該当する場合は、対応する編集処理を実行します。
    if (m_selectedEnvironmentObjectIndex >= 0 &&
        m_selectedEnvironmentObjectIndex < static_cast<int>(m_piece.environmentObjects.size()))
    {
        NarakuPiece::EnvironmentObjectData& object = m_piece.environmentObjects[m_selectedEnvironmentObjectIndex];
        const int assetIndex = FindEnvironmentModelIndexById(object.modelId);
        const char* modelName = assetIndex >= 0 ? m_environmentModels[assetIndex].name.c_str() : object.modelId.c_str();
        ImGui::Text("%s: %s", u8"モデル", modelName);
        ImGui::Text("%s: (%d, %d)", u8"セル", object.cell.x, object.cell.z);
        float scale[3] = { object.scaleX, object.scaleY, object.scaleZ };
        const bool scaleChanged = ImGui::DragFloat3(u8"サイズ", scale, 0.01f, 0.01f, 100.0f, "%.3f");
        // 条件に該当する場合は、追加条件を確認して処理を絞り込みます。
        if (ImGui::IsItemActivated()) PushUndoSnapshot();
        // 条件に該当する場合は、`object.scaleX` の状態を更新します。
        if (scaleChanged)
        {
            NarakuPiece::EnvironmentObjectData candidate = object;
            candidate.scaleX = std::max(0.01f, scale[0]);
            candidate.scaleY = std::max(0.01f, scale[1]);
            candidate.scaleZ = std::max(0.01f, scale[2]);
            std::string placeError;
            if (CanPlaceEnvironmentObjectData(candidate, m_selectedEnvironmentObjectIndex, placeError))
            {
                object.scaleX = candidate.scaleX;
                object.scaleY = candidate.scaleY;
                object.scaleZ = candidate.scaleZ;
                MarkPieceDirty();
            }
            else
            {
                SetMessage(placeError);
            }
        }
        const char* rotations[] = { u8"0度", u8"90度", u8"180度", u8"270度" };
        int rotation = (object.rotationQuarterTurns % 4 + 4) % 4;
        if (ImGui::Combo(u8"回転", &rotation, rotations, IM_ARRAYSIZE(rotations)))
        {
            NarakuPiece::EnvironmentObjectData candidate = object;
            candidate.rotationQuarterTurns = rotation;
            std::string placeError;
            if (CanPlaceEnvironmentObjectData(candidate, m_selectedEnvironmentObjectIndex, placeError))
            {
                PushUndoSnapshot();
                object.rotationQuarterTurns = rotation;
                MarkPieceDirty();
            }
            else
            {
                SetMessage(placeError);
            }
        }
        bool pointLightEnabled = object.pointLightEnabled;
        if (ImGui::Checkbox(u8"固定点光源", &pointLightEnabled))
        {
            PushUndoSnapshot();
            object.pointLightEnabled = pointLightEnabled;
            MarkPieceDirty();
        }
        if (object.pointLightEnabled)
        {
            float color[3] = {
                object.pointLightColorR,
                object.pointLightColorG,
                object.pointLightColorB };
            const bool colorChanged = ImGui::ColorEdit3(u8"光源色", color, ImGuiColorEditFlags_Float);
            if (ImGui::IsItemActivated()) PushUndoSnapshot();
            if (colorChanged)
            {
                object.pointLightColorR = color[0];
                object.pointLightColorG = color[1];
                object.pointLightColorB = color[2];
                MarkPieceDirty();
            }
            float offsetY = object.pointLightOffsetY;
            const bool offsetChanged = ImGui::DragFloat(u8"光源高さ", &offsetY, 0.05f, -20.0f, 50.0f, "%.2fm");
            if (ImGui::IsItemActivated()) PushUndoSnapshot();
            if (offsetChanged)
            {
                object.pointLightOffsetY = offsetY;
                MarkPieceDirty();
            }
            float intensity = object.pointLightIntensity;
            const bool intensityChanged = ImGui::DragFloat(u8"光源強度", &intensity, 0.05f, 0.05f, 10.0f, "%.2f");
            if (ImGui::IsItemActivated()) PushUndoSnapshot();
            if (intensityChanged)
            {
                object.pointLightIntensity = std::max(0.05f, intensity);
                MarkPieceDirty();
            }
            float range = object.pointLightRange;
            const bool rangeChanged = ImGui::DragFloat(u8"光源半径", &range, 0.1f, 0.1f, 100.0f, "%.1fm");
            if (ImGui::IsItemActivated()) PushUndoSnapshot();
            if (rangeChanged)
            {
                object.pointLightRange = std::max(0.1f, range);
                MarkPieceDirty();
            }
        }
        // 条件に該当する場合は、`PushUndoSnapshot` の処理を実行します。
        if (ImGui::Button(u8"環境オブジェクトを削除"))
        {
            PushUndoSnapshot();
            m_piece.environmentObjects.erase(m_piece.environmentObjects.begin() + m_selectedEnvironmentObjectIndex);
            m_selectedEnvironmentObjectIndex = -1;
            MarkPieceDirty();
            SetMessage(u8"環境オブジェクトを削除しました");
        }
    }
    else
    {
        ImGui::TextUnformatted(u8"配置オブジェクトが未選択です");
    }
    ImGui::End();
}

void SceneNarakuPieceEditor::DrawEnvironmentModelPopup()
{
    EDITOR_PROFILE_FUNCTION();
    // 条件に該当する場合は、`ImGui::OpenPopup` の処理を実行します。
    if (m_requestOpenEnvironmentModelPopup)
    {
        ImGui::OpenPopup(u8"環境モデル設定");
        m_requestOpenEnvironmentModelPopup = false;
    }
    // 条件に該当する場合は、`ReleaseEnvironmentModelPopupPreview` の処理を実行します。
    if (!ImGui::BeginPopupModal(u8"環境モデル設定", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ReleaseEnvironmentModelPopupPreview();
        return;
    }
    EDITOR_PROFILE_WINDOW(u8"環境モデル設定");

    ImGui::InputText(u8"モデル名", m_environmentModelNameInput.data(), m_environmentModelNameInput.size());
    ImGui::InputText(u8"モデルパス", m_environmentModelPathInput.data(), m_environmentModelPathInput.size(), ImGuiInputTextFlags_ReadOnly);
    ImGui::DragFloat3(u8"既定サイズ", &m_environmentModelScaleInput.x, 0.01f, 0.01f, 100.0f, "%.3f");
    ImGui::InputInt2(u8"セル占有数 X/Z", m_environmentModelFootprintInput);
    m_environmentModelFootprintInput[0] = std::max(1, m_environmentModelFootprintInput[0]);
    m_environmentModelFootprintInput[1] = std::max(1, m_environmentModelFootprintInput[1]);
    ImGui::Checkbox(u8"当たり判定を使用", &m_environmentModelColliderEnabledInput);
    if (m_environmentModelColliderEnabledInput)
    {
        ImGui::DragFloat3(u8"当たり判定の中心", &m_environmentModelColliderCenterInput.x, 0.01f, -100.0f, 100.0f, "%.3f");
        ImGui::DragFloat3(u8"当たり判定の大きさ", &m_environmentModelColliderSizeInput.x, 0.01f, 0.01f, 100.0f, "%.3f");
    }
    ImGui::SeparatorText(u8"サイズプレビュー");
    constexpr unsigned int previewSize = 320U;
    // 条件に該当する場合は、`ImGui::Image` の処理を実行します。
    if (void* textureId = GetEnvironmentModelPopupPreviewTextureId(previewSize))
    {
        ImGui::Image(textureId, ImVec2(static_cast<float>(previewSize), static_cast<float>(previewSize)));
        if (ImGui::IsItemHovered())
        {
            ImGuiIO& io = ImGui::GetIO();
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f))
            {
                m_environmentModelPopupCameraYaw -= io.MouseDelta.x * 0.01f;
                m_environmentModelPopupCameraPitch = std::max(
                    XMConvertToRadians(-80.0f),
                    std::min(
                        XMConvertToRadians(80.0f),
                        m_environmentModelPopupCameraPitch - io.MouseDelta.y * 0.01f));
            }
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.0f))
            {
                const float panSpeed = std::max(0.1f, m_piece.cellSize) *
                    m_environmentModelPopupCameraZoom * 0.0025f;
                const XMFLOAT3 radial = {
                    std::sin(m_environmentModelPopupCameraYaw) * std::cos(m_environmentModelPopupCameraPitch),
                    std::sin(m_environmentModelPopupCameraPitch),
                    std::cos(m_environmentModelPopupCameraYaw) * std::cos(m_environmentModelPopupCameraPitch) };
                const XMVECTOR forward = XMVector3Normalize(XMVectorNegate(XMLoadFloat3(&radial)));
                const XMVECTOR right = XMVector3Normalize(XMVector3Cross(
                    XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f), forward));
                const XMVECTOR up = XMVector3Normalize(XMVector3Cross(forward, right));
                XMVECTOR targetOffset = XMLoadFloat3(&m_environmentModelPopupCameraTargetOffset);
                targetOffset = XMVectorAdd(
                    targetOffset,
                    XMVectorAdd(
                        XMVectorScale(right, -io.MouseDelta.x * panSpeed),
                        XMVectorScale(up, io.MouseDelta.y * panSpeed)));
                XMStoreFloat3(&m_environmentModelPopupCameraTargetOffset, targetOffset);
            }
            if (io.MouseWheel != 0.0f)
            {
                m_environmentModelPopupCameraZoom = std::max(
                    0.75f,
                    std::min(
                        8.0f,
                        m_environmentModelPopupCameraZoom * std::pow(0.85f, io.MouseWheel)));
            }
        }
    }
    else
    {
        ImGui::Dummy(ImVec2(static_cast<float>(previewSize), 1.0f));
        ImGui::TextUnformatted(u8"モデルを表示できません");
    }
    ImGui::TextUnformatted(u8"左ドラッグ: 回転 / 中ドラッグ: 平行移動 / ホイール: ズーム");
    if (ImGui::Button(u8"カメラをリセット"))
    {
        ResetEnvironmentModelPopupCamera();
    }
    // 条件に該当する場合は、`ApplyEnvironmentModelPopup` の処理を実行します。
    if (ImGui::Button(m_environmentModelPopupIsNew ? u8"追加" : u8"更新"))
    {
        ApplyEnvironmentModelPopup();
    }
    ImGui::SameLine();
    // 条件に該当する場合は、`ImGui::EndPopup` の処理を実行します。
    if (ImGui::Button(u8"キャンセル")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void SceneNarakuPieceEditor::DrawPieceFileAndValidationWindow()
{
    EDITOR_PROFILE_FUNCTION();
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!m_showPieceFileAndValidationWindow)
    {
        return;
    }

    EDITOR_PROFILE_WINDOW(u8"保存・検証");
    ImGui::SetNextWindowPos(ImVec2(768.0f, 372.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(420.0f, 280.0f), ImGuiCond_FirstUseEver);
    // 条件に該当する場合は、`m_previewImageSize` の状態を更新します。
    if (!ImGui::Begin(u8"保存・検証", &m_showPieceFileAndValidationWindow))
    {
        m_previewImageSize = {};
        ImGui::End();
        return;
    }

    // 条件に該当する場合は、`RefreshValidationIssues` の処理を実行します。
    if (ImGui::Button(u8"検証を実行"))
    {
        RefreshValidationIssues();
    }

    ImGui::SeparatorText(u8"検証結果");
    // 条件に該当する場合は、`ImGui::TextUnformatted` の処理を実行します。
    if (m_validationIssues.empty())
    {
        ImGui::TextUnformatted(u8"問題はありません");
    }
    else
    {
        // 対象コレクションの各要素を順に処理します。
        for (const NarakuPiece::ValidationIssue& issue : m_validationIssues)
        {
            ImVec4 color = ImVec4(0.80f, 0.80f, 0.80f, 1.0f);
            // 条件に該当する場合は、`color` の状態を更新します。
            if (issue.severity == NarakuPiece::ValidationIssue::Severity::Warning)
            {
                color = ImVec4(0.95f, 0.80f, 0.15f, 1.0f);
            }
            // 先の条件に該当せず、この条件を満たす場合は、`color` の状態を更新します。
            else if (issue.severity == NarakuPiece::ValidationIssue::Severity::Error)
            {
                color = ImVec4(0.95f, 0.35f, 0.35f, 1.0f);
            }

            ImGui::TextColored(color, "[%s] %s", GetSeverityLabel(issue.severity), issue.message.c_str());
        }
    }

    ImGui::SeparatorText(u8"メッセージ");
    ImGui::TextWrapped("%s", m_message.empty() ? u8"メッセージはありません" : m_message.c_str());

    ImGui::End();
}

void SceneNarakuPieceEditor::DrawNewPiecePopup()
{
    EDITOR_PROFILE_FUNCTION();
    bool keepOpen = true;
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!ImGui::BeginPopupModal(u8"新規ピースを作成", &keepOpen, ImGuiWindowFlags_AlwaysAutoResize))
    {
        return;
    }
    EDITOR_PROFILE_WINDOW(u8"新規ピースを作成");

    ImGui::TextUnformatted(u8"新規ファイル名");
    ImGui::SetNextItemWidth(320.0f);
    // 条件に該当する場合は、`CommitNewPieceFileNameInput` の処理を実行します。
    if (ImGui::InputText(u8"##NewPieceFileName", m_newPieceFileNameInput.data(), m_newPieceFileNameInput.size()))
    {
        CommitNewPieceFileNameInput();
    }

    int pieceType = m_newPieceIsSurface ? 1 : 0;
    static const char* kNewPieceTypeLabels[] = { u8"奈落 16x16", u8"地上 8x8" };
    if (ImGui::Combo(u8"小ステージ種別", &pieceType, kNewPieceTypeLabels, IM_ARRAYSIZE(kNewPieceTypeLabels)))
    {
        m_newPieceIsSurface = pieceType == 1;
    }

    // 条件に該当する場合は、`CommitNewPieceFileNameInput` の処理を実行します。
    if (ImGui::Button(u8"作成", ImVec2(120.0f, 0.0f)))
    {
        CommitNewPieceFileNameInput();
        // 条件に該当する場合は、`SetMessage` の処理を実行します。
        if (m_newPieceFileName.empty())
        {
            SetMessage(u8"新規ファイル名を入力してください");
        }
        // 先の条件に該当せず、この条件を満たす場合は、`SetMessage` の処理を実行します。
        else if (HasInvalidFileNameChar(m_newPieceFileName))
        {
            SetMessage(u8"新規ファイル名に使用できない文字が含まれています");
        }
        else
        {
            CreateNewPiece(
                m_newPieceFileName,
                m_newPieceIsSurface ? NarakuPiece::SizePreset::Size8x8 : NarakuPiece::SizePreset::Size16x16);
            SetMessage(u8"新規ピースを作成しました");
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::SameLine();
    // 条件に該当する場合は、`ImGui::CloseCurrentPopup` の処理を実行します。
    if (ImGui::Button(u8"キャンセル", ImVec2(120.0f, 0.0f)))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void SceneNarakuPieceEditor::DrawSavePiecePopup()
{
    EDITOR_PROFILE_FUNCTION();
    bool keepOpen = true;
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!ImGui::BeginPopupModal(u8"ピースを保存", &keepOpen, ImGuiWindowFlags_AlwaysAutoResize))
    {
        return;
    }
    EDITOR_PROFILE_WINDOW(u8"ピースを保存");

    ImGui::TextUnformatted(u8"保存ファイル名");
    ImGui::SetNextItemWidth(320.0f);
    // 条件に該当する場合は、`CommitSaveFileNameInput` の処理を実行します。
    if (ImGui::InputText(u8"##SavePieceFileName", m_saveFileNameInput.data(), m_saveFileNameInput.size()))
    {
        CommitSaveFileNameInput();
    }

    // 条件に該当する場合は、`m_saveAsDraft` の状態を更新します。
    if (ImGui::RadioButton(u8"下書き保存", m_saveAsDraft))
    {
        m_saveAsDraft = true;
    }
    ImGui::SameLine();
    // 条件に該当する場合は、`m_saveAsDraft` の状態を更新します。
    if (ImGui::RadioButton(u8"完成保存", !m_saveAsDraft))
    {
        m_saveAsDraft = false;
    }

    const std::wstring saveTargetPath = GetCurrentSaveTargetPath();
    ImGui::SeparatorText(u8"保存先");
    ImGui::TextWrapped("%s", WideToUtf8(saveTargetPath).c_str());

    // 条件に該当する場合は、追加条件を確認して処理を絞り込みます。
    if (ImGui::Button(u8"保存", ImVec2(120.0f, 0.0f)))
    {
        // 条件に該当する場合は、`ImGui::CloseCurrentPopup` の処理を実行します。
        if (SavePiece(m_saveAsDraft))
        {
            ImGui::CloseCurrentPopup();
        }
        else if (m_requestOpenUnreachableWalkablePopup)
        {
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::SameLine();
    // 条件に該当する場合は、`ImGui::CloseCurrentPopup` の処理を実行します。
    if (ImGui::Button(u8"キャンセル", ImVec2(120.0f, 0.0f)))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void SceneNarakuPieceEditor::DrawUnreachableWalkablePopup()
{
    EDITOR_PROFILE_FUNCTION();
    bool keepOpen = true;
    if (!ImGui::BeginPopupModal(
        u8"到達不能な歩行可能領域", &keepOpen, ImGuiWindowFlags_AlwaysAutoResize))
    {
        return;
    }
    EDITOR_PROFILE_WINDOW(u8"到達不能な歩行可能領域");

    ImGui::TextWrapped(
        u8"通常の進入地点から到達できない歩行可能領域が%d箇所、合計%dセルあります。",
        m_unreachableWalkableRegionCount,
        static_cast<int>(m_unreachableWalkableCells.size()));
    ImGui::TextWrapped(u8"保存前に対応方法を選択してください。対象セルは編集へ戻ると選択表示されます。");
    ImGui::Separator();

    ImGui::RadioButton(u8"ロープを設置して編集", &m_unreachableWalkableAction, 0);
    ImGui::RadioButton(u8"地形を調節", &m_unreachableWalkableAction, 1);
    ImGui::RadioButton(u8"そのまま保存", &m_unreachableWalkableAction, 2);

    if (ImGui::Button(u8"実行", ImVec2(120.0f, 0.0f)))
    {
        if (m_unreachableWalkableAction == 2)
        {
            if (SavePiece(m_pendingUnreachableSaveAsDraft, true))
            {
                m_unreachableWalkableCells.clear();
                m_unreachableWalkableRegionCount = 0;
                ImGui::CloseCurrentPopup();
            }
        }
        else
        {
            SelectUnreachableWalkableCells();
            if (m_unreachableWalkableAction == 0)
            {
                m_editMode = EditMode::GridObject;
                m_gridObjectTool = GridObjectTool::RopeTop;
                SetMessage(u8"到達不能セルを選択しました。ロープ上端と下端を配置してください");
            }
            else
            {
                m_editMode = EditMode::Height;
                SetMessage(u8"到達不能セルを選択しました。周囲との傾斜が35度以下になるよう調節してください");
            }
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::SameLine();
    if (ImGui::Button(u8"キャンセル", ImVec2(120.0f, 0.0f)))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void SceneNarakuPieceEditor::DrawRenamePiecePopup()
{
    EDITOR_PROFILE_FUNCTION();
    bool keepOpen = true;
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!ImGui::BeginPopupModal(u8"ピース名を変更", &keepOpen, ImGuiWindowFlags_AlwaysAutoResize))
    {
        return;
    }
    EDITOR_PROFILE_WINDOW(u8"ピース名を変更");

    ImGui::TextUnformatted(u8"新しいファイル名");
    ImGui::SetNextItemWidth(320.0f);
    ImGui::InputText(u8"##RenamePieceFileName", m_renameFileNameInput.data(), m_renameFileNameInput.size());

    // 条件に該当する場合は、追加条件を確認して処理を絞り込みます。
    if (ImGui::Button(u8"変更", ImVec2(120.0f, 0.0f)))
    {
        // 条件に該当する場合は、`ImGui::CloseCurrentPopup` の処理を実行します。
        if (RenameCurrentPiece())
        {
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::SameLine();
    // 条件に該当する場合は、`ImGui::CloseCurrentPopup` の処理を実行します。
    if (ImGui::Button(u8"キャンセル", ImVec2(120.0f, 0.0f)))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}


void SceneNarakuPieceEditor::DrawHeightGridWindow()
{
    EDITOR_PROFILE_FUNCTION();
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!m_showHeightGridWindow || m_terrainSelectionMode != TerrainSelectionMode::Vertex)
    {
        return;
    }

    EDITOR_PROFILE_WINDOW(u8"高さグリッド");
    ImGui::SetNextWindowPos(ImVec2(1204.0f, 332.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(320.0f, 360.0f), ImGuiCond_FirstUseEver);
    // 条件に該当する場合は、`m_previewImageSize` の状態を更新します。
    if (!ImGui::Begin(u8"高さグリッド", &m_showHeightGridWindow))
    {
        m_previewImageSize = {};
        ImGui::End();
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    ImGui::TextUnformatted(u8"Ctrl+クリック: トグル / Shift+クリック: 追加");
    const bool ctrlPressed = IsEditorCtrlPressed(io);
    const bool shiftPressed = IsEditorShiftPressed(io);

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (int z = 0; z < m_piece.gridDepth; ++z)
    {
        // 指定した範囲を順に走査し、対象要素を処理します。
        for (int x = 0; x < m_piece.gridWidth; ++x)
        {
            const bool isPrimarySelected = (x == m_selectedX && z == m_selectedZ);
            const bool isMultiSelected = IsVertexSelected(x, z);
            const float height = GetHeight(x, z);
            const bool hasHeight = std::fabs(height) > 0.001f;

            ImVec4 buttonColor = ImVec4(0.20f, 0.20f, 0.22f, 1.0f);
            ImVec4 hoveredColor = ImVec4(0.30f, 0.30f, 0.35f, 1.0f);
            ImVec4 activeColor = ImVec4(0.35f, 0.35f, 0.40f, 1.0f);
            // 条件に該当する場合は、`buttonColor` の状態を更新します。
            if (hasHeight)
            {
                buttonColor = ImVec4(0.20f, 0.35f, 0.30f, 1.0f);
                hoveredColor = ImVec4(0.25f, 0.45f, 0.38f, 1.0f);
                activeColor = ImVec4(0.28f, 0.52f, 0.43f, 1.0f);
            }
            // 条件に該当する場合は、`buttonColor` の状態を更新します。
            if (isMultiSelected)
            {
                buttonColor = ImVec4(0.22f, 0.42f, 0.78f, 1.0f);
                hoveredColor = ImVec4(0.30f, 0.50f, 0.88f, 1.0f);
                activeColor = ImVec4(0.18f, 0.36f, 0.70f, 1.0f);
            }
            // 条件に該当する場合は、`buttonColor` の状態を更新します。
            if (isPrimarySelected)
            {
                buttonColor = ImVec4(0.85f, 0.55f, 0.15f, 1.0f);
                hoveredColor = ImVec4(0.92f, 0.64f, 0.22f, 1.0f);
                activeColor = ImVec4(0.98f, 0.72f, 0.28f, 1.0f);
            }

            ImGui::PushStyleColor(ImGuiCol_Button, buttonColor);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hoveredColor);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, activeColor);

            char buttonLabel[16] = {};
            std::snprintf(buttonLabel, sizeof(buttonLabel), "%d,%d", x, z);
            // 条件に該当する場合は、`SelectVertexFromInput` の処理を実行します。
            if (ImGui::Button(buttonLabel, ImVec2(44.0f, 24.0f)))
            {
                SelectVertexFromInput(x, z, ctrlPressed, shiftPressed);
            }

            ImGui::PopStyleColor(3);
            // 条件に該当する場合は、`ImGui::SameLine` の処理を実行します。
            if (x + 1 < m_piece.gridWidth)
            {
                ImGui::SameLine();
            }
        }
    }

    ImGui::End();
}


