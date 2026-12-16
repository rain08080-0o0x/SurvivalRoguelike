#include "SceneNarakuPieceEditor.h"
#include "EditorPerformanceProfiler.h"

#include "Defines.h"
#include "DirectX.h"
#include "Geometory.h"
#include "Input.h"
#include "MeshBuffer.h"
#include "Model.h"
#include "NarakuMapData.h"
#include "Shader.h"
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
#include <queue>
#include <sstream>

using namespace DirectX;
#include "NarakuPieceEditorInternal.h"

// EnsurePreviewRenderTarget の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::EnsurePreviewRenderTarget(unsigned int width, unsigned int height)
{
    EDITOR_PROFILE_FUNCTION();
    // safeWidth は safe 幅を保持し、条件を満たすか判定するために使う。
    const unsigned int safeWidth = (width > 0U) ? width : 1U;
    // safeHeight は safe 高さを保持し、条件を満たすか判定するために使う。
    const unsigned int safeHeight = (height > 0U) ? height : 1U;

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (m_previewRenderTarget != nullptr &&
        m_previewDepthStencil != nullptr &&
        m_previewRenderWidth == safeWidth &&
        m_previewRenderHeight == safeHeight)
    {
        return true;
    }

    // プレビュー 描画 対象のリソースを解放する。
    ReleasePreviewRenderTarget();

    // プレビュー 描画 対象を更新する。
    m_previewRenderTarget = new RenderTarget();

    // 条件に該当する場合は、`ReleasePreviewRenderTarget` の処理を実行します。
    if (FAILED(m_previewRenderTarget->Create(DXGI_FORMAT_R8G8B8A8_UNORM, safeWidth, safeHeight)))
    {
        ReleasePreviewRenderTarget();
        return false;
    }

    // プレビュー 深度 Stencilを更新する。
    m_previewDepthStencil = new DepthStencil();

    // 条件に該当する場合は、`ReleasePreviewRenderTarget` の処理を実行します。
    if (FAILED(m_previewDepthStencil->Create(safeWidth, safeHeight, false)))
    {
        ReleasePreviewRenderTarget();
        return false;
    }

    // プレビュー 描画 幅を更新する。
    m_previewRenderWidth = safeWidth;
    m_previewRenderHeight = safeHeight;
    return true;
}

// プレビュー 描画 対象のリソースを解放する。
void SceneNarakuPieceEditor::ReleasePreviewRenderTarget()
{
    EDITOR_PROFILE_FUNCTION();
    SAFE_DELETE(m_previewDepthStencil);
    SAFE_DELETE(m_previewRenderTarget);
    m_previewRenderWidth = 0;
    m_previewRenderHeight = 0;
}

// Base プレビュー Modelsを読み込む。
void SceneNarakuPieceEditor::LoadBasePreviewModels()
{
    EDITOR_PROFILE_FUNCTION();
    ReleaseBasePreviewModels();
    // modelPaths は モデル Pathsを保持し、Utf8ToWide に渡すときに使う。
    const char* modelPaths[] =
    {
        "Assets/Base/second_base.fbx",
        "Assets/Base/frontline_base.fbx",
    };

    // m_basePreviewModelsの要素数分を順に処理する。各回で SAFE_DELETEを処理する。minimum.xを更新する。
    // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t index = 0; index < m_basePreviewModels.size(); ++index)
    {
        // resolvedPath は WideToUtf8 から取得した resolved パス。後続処理を続けられるか判定するために使う。
        const std::string resolvedPath = WideToUtf8(ResolvePieceHierarchyPath(Utf8ToWide(modelPaths[index])));
        // model は モデルを保持し、条件を満たすか判定するために使う。
        Model* model = new Model();

        if (!model->LoadStatic(resolvedPath.c_str(), 1.0f, Model::ZFlip))
        {
            SAFE_DELETE(model);
            continue;
        }

        // minimumを用意する。
        // minimum は 最小を作業値として保持し、処理中に更新する。
        XMFLOAT3 minimum = { FLT_MAX, FLT_MAX, FLT_MAX };
        // maximum は 最大を作業値として保持し、処理中に更新する。
        XMFLOAT3 maximum = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
        // hasVertex は has 頂点のフラグ。条件分岐の切り替えに使う。
        bool hasVertex = false;

        // meshIndexがmodel->GetMeshNum()未満の範囲を順に処理する。各回で minimum.xを更新する。minimum.yを更新する。
        // meshIndex は メッシュ インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (unsigned int meshIndex = 0; meshIndex < model->GetMeshNum(); ++meshIndex)
        {
            // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
            const Model::Mesh* mesh = model->GetMesh(meshIndex);

            if (mesh == nullptr) continue;
            // mesh->verticesの要素数分を順に処理する。各回で minimum.xを更新する。minimum.yを更新する。
            for (const Model::Vertex& vertex : mesh->vertices)
            {
                minimum.x = std::min(minimum.x, vertex.pos.x);
                minimum.y = std::min(minimum.y, vertex.pos.y);
                minimum.z = std::min(minimum.z, vertex.pos.z);
                maximum.x = std::max(maximum.x, vertex.pos.x);
                maximum.y = std::max(maximum.y, vertex.pos.y);
                maximum.z = std::max(maximum.z, vertex.pos.z);
                hasVertex = true;
            }
        }

        if (!hasVertex)
        {
            SAFE_DELETE(model);
            continue;
        }

        // & resourceを用意する。
        BasePreviewModelResource& resource = m_basePreviewModels[index];
        resource.model = model;
        resource.placementAnchor = {
            (minimum.x + maximum.x) * 0.5f,
            minimum.y,
            (minimum.z + maximum.z) * 0.5f };
        resource.horizontalSize = std::max(
            0.001f,
            std::max(maximum.x - minimum.x, maximum.z - minimum.z));
    }
}

// Base プレビュー Modelsのリソースを解放する。
void SceneNarakuPieceEditor::ReleaseBasePreviewModels()
{
    EDITOR_PROFILE_FUNCTION();

    // base プレビュー Modelsの要素数分を順に処理する。各回で SAFE_DELETEを処理する。resource.placementAnchorを更新する。
    for (BasePreviewModelResource& resource : m_basePreviewModels)
    {
        SAFE_DELETE(resource.model);
        resource.placementAnchor = {};
        resource.horizontalSize = 1.0f;
    }
}

// 地表 Facility プレビュー モデルのリソースを解放する。
void SceneNarakuPieceEditor::ReleaseSurfaceFacilityPreviewModel() const
{
    EDITOR_PROFILE_FUNCTION();
    SAFE_DELETE(m_surfaceFacilityPreviewModel);
    m_surfaceFacilityPreviewPath.clear();
    m_surfaceFacilityPreviewAnchor = {};
    m_surfaceFacilityPreviewWriteTime = 0;
}

// 水場 Overlay プレビューを初期化する。
void SceneNarakuPieceEditor::InitializeWaterOverlayPreview()
{
    EDITOR_PROFILE_FUNCTION();
    ReleaseWaterOverlayPreview();
    // vertexShaderCode は 頂点 シェーダー Codeを保持し、条件を満たすか判定するために使う。
    const char* vertexShaderCode = R"HLSL(
struct VS_IN {
    float3 position : POSITION0;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
};
struct VS_OUT {
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
};
cbuffer Matrix : register(b0) {
    float4x4 view;
    float4x4 projection;
};
VS_OUT main(VS_IN input) {
    VS_OUT output;
    output.position = mul(float4(input.position, 1.0f), view);
    output.position = mul(output.position, projection);
    output.uv = input.uv;
    output.color = input.color;
    return output;
})HLSL";
    // pixelShaderCode は pixel シェーダー Codeを保持し、条件を満たすか判定するために使う。
    const char* pixelShaderCode = R"HLSL(
struct PS_IN {
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
};
Texture2D overlayTexture : register(t0);
SamplerState overlaySampler : register(s0);
float4 main(PS_IN input) : SV_TARGET {
    return overlayTexture.Sample(overlaySampler, input.uv) * input.color;
})HLSL";

    // 水場 Overlay VSを更新する。
    m_waterOverlayVS = new VertexShader();

    if (FAILED(m_waterOverlayVS->Compile(vertexShaderCode))) SAFE_DELETE(m_waterOverlayVS);
    m_waterOverlayPS = new PixelShader();

    if (FAILED(m_waterOverlayPS->Compile(pixelShaderCode))) SAFE_DELETE(m_waterOverlayPS);

    // whitePixelを用意する。
    // whitePixel は whitePixelを保持し、条件を満たすか判定するために使う。
    const unsigned int whitePixel = 0xffffffff;
    m_waterOverlayTexture = new Texture();

    if (FAILED(m_waterOverlayTexture->Create(DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1, &whitePixel)))
        SAFE_DELETE(m_waterOverlayTexture);

    // * groundTexturePaths[GroundTextureCount]を用意する。
    // groundTexturePaths は ground テクスチャ Pathsを保持し、条件を満たすか判定するために使う。
    const char* groundTexturePaths[GroundTextureCount] =
    {
        "Assets/Texture/Tile/grass.png",
        "Assets/Texture/Tile/dirt.png",
        "Assets/Texture/Tile/cobble.png",
        "Assets/Texture/Tile/wetland.png"
    };

    // indexがGroundTextureCount未満の範囲を順に処理する。各回で m_groundTextures[index]を更新する。SAFE_DELETEを処理する。
    for (std::size_t index = 0; index < GroundTextureCount; ++index)
    {
        m_groundTextures[index] = new Texture();

        if (FAILED(m_groundTextures[index]->Create(groundTexturePaths[index])))
            SAFE_DELETE(m_groundTextures[index]);
    }

    // descriptionを用意する。
    // description は descriptionを保持し、条件を満たすか判定するために使う。
    MeshBuffer::Description description = {};
    description.pVtx = m_waterOverlayVertices.data();
    description.vtxSize = sizeof(WaterOverlayVertex);
    description.vtxCount = static_cast<UINT>(m_waterOverlayVertices.size());
    description.isWrite = true;
    description.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    m_waterOverlayMesh = new MeshBuffer();

    if (FAILED(m_waterOverlayMesh->Create(description))) SAFE_DELETE(m_waterOverlayMesh);
}

// 水場 Overlay プレビューのリソースを解放する。
void SceneNarakuPieceEditor::ReleaseWaterOverlayPreview()
{
    EDITOR_PROFILE_FUNCTION();
    SAFE_DELETE(m_waterOverlayMesh);
    SAFE_DELETE(m_waterOverlayTexture);

    // m_groundTexturesの要素数分を順に処理する。各回で SAFE_DELETEを処理する。
    for (Texture*& texture : m_groundTextures) SAFE_DELETE(texture);
    SAFE_DELETE(m_waterOverlayPS);
    SAFE_DELETE(m_waterOverlayVS);
}

// Ground_Textures3_Dを描画する。
void SceneNarakuPieceEditor::DrawGroundTextures3D() const
{
    EDITOR_PROFILE_FUNCTION();

    if (!m_showGroundTextures || m_waterOverlayMesh == nullptr ||
        m_waterOverlayVS == nullptr || m_waterOverlayPS == nullptr) return;

    // matrices[2]を用意する。
    // matrices は matricesを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 matrices[2] = {};
    XMStoreFloat4x4(&matrices[0], XMMatrixTranspose(XMLoadFloat4x4(&m_viewMatrix)));
    XMStoreFloat4x4(&matrices[1], XMMatrixTranspose(XMLoadFloat4x4(&m_projectionMatrix)));
    m_waterOverlayVS->WriteBuffer(0, matrices);
    m_waterOverlayVS->Bind();
    SetCullingMode(D3D11_CULL_NONE);
    // floorIds は 床 Idsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
    std::vector<int> floorIds{ GetActiveFloorLayerId() };

    if (m_showAllFloorLayers)
    {
        floorIds.clear();
        floorIds.push_back(0);

        // m_piece.additionalFloorLayersの要素数分を順に処理する。各回で push_backを処理する。
        for (const NarakuPiece::FloorLayerData& floor : m_piece.additionalFloorLayers) floorIds.push_back(floor.id);
    }

    // 床 Idsの要素数分を順に処理する。各回で Blend モードを設定する。destination[0]を更新する。
    for (int floorId : floorIds)
    {
        // active は 有効のフラグ。SetBlendMode に渡す判定値として使う。
        const bool active = floorId == GetActiveFloorLayerId();
        // cells は GetFloorCells から取得した cells。後続処理を続けられるか判定するために使う。
        const std::vector<NarakuPiece::CellData>* cells = GetFloorCells(floorId);

        if (cells == nullptr) continue;
        SetBlendMode(active ? BLEND_NONE : BLEND_ALPHA);

        // textureIndexがGroundTextureCount未満の範囲を順に処理する。各回で destination[0]を更新する。destination[1]を更新する。
        // textureIndex は テクスチャ インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t textureIndex = 0; textureIndex < GroundTextureCount; ++textureIndex)
        {
            // texture は テクスチャを保持し、条件を満たすか判定するために使う。
            Texture* const texture = m_groundTextures[textureIndex];

            if (texture == nullptr) continue;
            // vertexCount は 頂点 件数を保持し、条件を満たすか判定するために使う。
            unsigned int vertexCount = 0;

            // cellZがm_piece.gridDepth - 1未満の範囲を順に処理する。各回で destination[0]を更新する。destination[1]を更新する。
            // cellZ は セル Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int cellZ = 0; cellZ < m_piece.gridDepth - 1; ++cellZ)
            {
                // cellXがm_piece.gridWidth - 1未満の範囲を順に処理する。各回で destination[0]を更新する。destination[1]を更新する。
                // cellX は セル X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
                for (int cellX = 0; cellX < m_piece.gridWidth - 1; ++cellX)
                {
                    // cellIndex は セル インデックスを保持し、配列や一覧の参照位置を指定する。
                    const int cellIndex = cellZ * (m_piece.gridWidth - 1) + cellX;

                    if (cellIndex < 0 || cellIndex >= static_cast<int>(cells->size())) continue;
                    const NarakuPiece::CellData& cell = (*cells)[static_cast<size_t>(cellIndex)];

                    if (cell.deleted || cell.hole || cell.groundTextureId != static_cast<int>(textureIndex)) continue;
                    if (vertexCount + 6u > m_waterOverlayVertices.size()) continue;
                    const auto lower = [](XMFLOAT3 position) { position.y -= 0.01f; return position; };
                    // color は 色を保持し、関連する処理で状態や値を参照するために使う。
                    const XMFLOAT4 color = { 1.0f, 1.0f, 1.0f, active ? 1.0f : 0.35f };
                    const WaterOverlayVertex a = { lower(GetFloorVertexWorldPosition(floorId, cellX, cellZ)), { 0.0f, 0.0f }, color };
                    const WaterOverlayVertex b = { lower(GetFloorVertexWorldPosition(floorId, cellX + 1, cellZ)), { 1.0f, 0.0f }, color };
                    const WaterOverlayVertex c = { lower(GetFloorVertexWorldPosition(floorId, cellX, cellZ + 1)), { 0.0f, 1.0f }, color };
                    const WaterOverlayVertex d = { lower(GetFloorVertexWorldPosition(floorId, cellX + 1, cellZ + 1)), { 1.0f, 1.0f }, color };
                    // destination は 移動先を作業値として保持し、処理中に更新する。
                    WaterOverlayVertex* const destination = m_waterOverlayVertices.data() + vertexCount;
                    destination[0] = a; destination[1] = b; destination[2] = c;
                    destination[3] = c; destination[4] = b; destination[5] = d;
                    vertexCount += 6u;
                }
            }

            if (vertexCount == 0u) continue;
            m_waterOverlayPS->SetTexture(0, texture);
            m_waterOverlayPS->Bind();
            m_waterOverlayMesh->Write(m_waterOverlayVertices.data());
            m_waterOverlayMesh->Draw(static_cast<int>(vertexCount));
        }
    }

    // Blend モードを設定する。
    SetBlendMode(BLEND_NONE);
    SetCullingMode(D3D11_CULL_BACK);
}

// 水場 Overlays3 Dを描画する。
void SceneNarakuPieceEditor::DrawWaterOverlays3D() const
{
    EDITOR_PROFILE_FUNCTION();

    if (m_waterOverlayMesh == nullptr || m_waterOverlayVS == nullptr ||
        m_waterOverlayPS == nullptr || m_waterOverlayTexture == nullptr) return;

    // matrices[2]を用意する。
    // matrices は matricesを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 matrices[2] = {};
    XMStoreFloat4x4(&matrices[0], XMMatrixTranspose(XMLoadFloat4x4(&m_viewMatrix)));
    XMStoreFloat4x4(&matrices[1], XMMatrixTranspose(XMLoadFloat4x4(&m_projectionMatrix)));
    m_waterOverlayVS->WriteBuffer(0, matrices);
    m_waterOverlayVS->Bind();
    m_waterOverlayPS->SetTexture(0, m_waterOverlayTexture);
    m_waterOverlayPS->Bind();
    SetCullingMode(D3D11_CULL_NONE);
    SetBlendMode(BLEND_ALPHA);
    // floorIds は 床 Idsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
    std::vector<int> floorIds{ GetActiveFloorLayerId() };

    if (m_showAllFloorLayers)
    {
        floorIds.clear();
        floorIds.push_back(0);

        // m_piece.additionalFloorLayersの要素数分を順に処理する。各回で push_backを処理する。
        for (const NarakuPiece::FloorLayerData& floor : m_piece.additionalFloorLayers) floorIds.push_back(floor.id);
    }

    // 床 Idsの要素数分を順に処理する。各回で destination[0]を更新する。destination[1]を更新する。
    for (int floorId : floorIds)
    {
        // active は 有効のフラグ。対象の状態を表すために使う。
        const bool active = floorId == GetActiveFloorLayerId();
        // cells は GetFloorCells から取得した cells。後続処理を続けられるか判定するために使う。
        const std::vector<NarakuPiece::CellData>* cells = GetFloorCells(floorId);

        if (cells == nullptr) continue;
        // vertexCount は 頂点 件数を保持し、条件を満たすか判定するために使う。
        unsigned int vertexCount = 0;

        // cellZがm_piece.gridDepth - 1未満の範囲を順に処理する。各回で destination[0]を更新する。destination[1]を更新する。
        // cellZ は セル Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int cellZ = 0; cellZ < m_piece.gridDepth - 1; ++cellZ)
        {
            // cellXがm_piece.gridWidth - 1未満の範囲を順に処理する。各回で destination[0]を更新する。destination[1]を更新する。
            // cellX は セル X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int cellX = 0; cellX < m_piece.gridWidth - 1; ++cellX)
            {
                // cellIndex は セル インデックスを保持し、配列や一覧の参照位置を指定する。
                const int cellIndex = cellZ * (m_piece.gridWidth - 1) + cellX;

                if (cellIndex < 0 || cellIndex >= static_cast<int>(cells->size())) continue;
                const NarakuPiece::CellData& cell = (*cells)[static_cast<size_t>(cellIndex)];

                if (cell.deleted || cell.hole || cell.waterDepth == NarakuPiece::WaterDepth::None) continue;
                if (vertexCount + 6u > m_waterOverlayVertices.size()) continue;
                // alphaScale は alpha 倍率を保持し、関連する処理で状態や値を参照するために使う。
                const float alphaScale = active ? 1.0f : 0.35f;
                // color は 色を保持し、関連する処理で状態や値を参照するために使う。
                const XMFLOAT4 color = cell.waterDepth == NarakuPiece::WaterDepth::Puddle
                    ? XMFLOAT4{ 0.22f, 0.72f, 0.96f, 0.44f * alphaScale }
                    : (cell.waterDepth == NarakuPiece::WaterDepth::Pond
                        ? XMFLOAT4{ 0.12f, 0.58f, 0.90f, 0.54f * alphaScale }
                        : XMFLOAT4{ 0.06f, 0.40f, 0.78f, 0.64f * alphaScale });
                auto raised = [](XMFLOAT3 position) { position.y += kCellOverlayYOffset * 0.5f; return position; };
                const WaterOverlayVertex a = { raised(GetFloorVertexWorldPosition(floorId, cellX, cellZ)), { 0.0f, 0.0f }, color };
                const WaterOverlayVertex b = { raised(GetFloorVertexWorldPosition(floorId, cellX + 1, cellZ)), { 1.0f, 0.0f }, color };
                const WaterOverlayVertex c = { raised(GetFloorVertexWorldPosition(floorId, cellX, cellZ + 1)), { 0.0f, 1.0f }, color };
                const WaterOverlayVertex d = { raised(GetFloorVertexWorldPosition(floorId, cellX + 1, cellZ + 1)), { 1.0f, 1.0f }, color };
                // destination は 移動先を作業値として保持し、処理中に更新する。
                WaterOverlayVertex* destination = m_waterOverlayVertices.data() + vertexCount;
                destination[0] = a; destination[1] = b; destination[2] = c;
                destination[3] = c; destination[4] = b; destination[5] = d;
                vertexCount += 6u;
            }
        }

        if (vertexCount == 0u) continue;
        m_waterOverlayMesh->Write(m_waterOverlayVertices.data());
        m_waterOverlayMesh->Draw(static_cast<int>(vertexCount));
    }

    SetBlendMode(BLEND_NONE);
    SetCullingMode(D3D11_CULL_BACK);
}

// Base_Preview3_Dを描画する。
void SceneNarakuPieceEditor::DrawBasePreview3D() const
{
    EDITOR_PROFILE_FUNCTION();

    if (m_piece.baseType == NarakuPiece::BaseType::None) return;
    // resourceIndex は resource インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t resourceIndex = m_piece.baseType == NarakuPiece::BaseType::SecondBase ? 0u : 1u;
    const BasePreviewModelResource& resource = m_basePreviewModels[resourceIndex];

    if (resource.model == nullptr) return;

    // footprintを用意する。
    const int footprint = m_piece.baseType == NarakuPiece::BaseType::SecondBase ? 2 : 3;
    // center は GetCellWorldPosition から取得した 中心。XMMatrixTranslation に渡すときに使う。
    const XMFLOAT3 center = GetCellWorldPosition((m_piece.gridWidth - 2) / 2, (m_piece.gridDepth - 2) / 2);
    // modelScale は モデル 倍率を保持し、XMMatrixScaling に渡すときに使う。
    const float modelScale = static_cast<float>(footprint) * m_piece.cellSize / resource.horizontalSize;
    // cosPitch は cos から取得した cos 上下角。後続の計算や参照に使う。
    const float cosPitch = std::cos(m_cameraPitch);
    // eye は eyeを保持し、SetCameraPos に渡すときに使う。
    const XMFLOAT3 eye = {
        m_cameraTarget.x + std::sin(m_cameraYaw) * cosPitch * m_cameraDistance,
        m_cameraTarget.y + std::sin(m_cameraPitch) * m_cameraDistance,
        m_cameraTarget.z + std::cos(m_cameraYaw) * cosPitch * m_cameraDistance };

    // wvp[3]を用意する。
    // wvp は wvpを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 wvp[3] = {};
    XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(
        XMMatrixTranslation(-resource.placementAnchor.x, -resource.placementAnchor.y, -resource.placementAnchor.z) *
        XMMatrixScaling(modelScale, modelScale, modelScale) *
        XMMatrixTranslation(
            center.x + m_piece.baseModelOffsetX,
            center.y + m_piece.baseModelOffsetY,
            center.z + m_piece.baseModelOffsetZ)));
    XMStoreFloat4x4(&wvp[1], XMMatrixTranspose(XMLoadFloat4x4(&m_viewMatrix)));
    XMStoreFloat4x4(&wvp[2], XMMatrixTranspose(XMLoadFloat4x4(&m_projectionMatrix)));
    ShaderList::SetWVP(wvp);
    ShaderList::SetCameraPos(eye);
    ShaderList::SetLight({ 1.0f, 1.0f, 1.0f, 1.0f }, { 0.0f, -1.0f, 0.0f });
    SetBlendMode(BLEND_NONE);
    resource.model->SetVertexShader(ShaderList::GetVS(ShaderList::VS_WORLD));
    resource.model->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

    // meshIndexがresource.model->GetMeshNum()未満の範囲を順に処理する。各回で マテリアルを設定する。描画を処理する。
    for (unsigned int meshIndex = 0; meshIndex < resource.model->GetMeshNum(); ++meshIndex)
    {
        // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
        const Model::Mesh* mesh = resource.model->GetMesh(meshIndex);

        if (mesh == nullptr) continue;
        // sourceMaterial は GetMaterial から取得した 元 マテリアル。後続処理を続けられるか判定するために使う。
        const Model::Material* sourceMaterial = resource.model->GetMaterial(mesh->materialID);

        if (sourceMaterial != nullptr)
        {
            // material は マテリアルを保持し、SetMaterial に渡すときに使う。
            Model::Material material = *sourceMaterial;
            ShaderList::SetMaterial(material);
        }

        resource.model->Draw(static_cast<int>(meshIndex));
    }
}

// プレビュー ウィンドウを描画する。
void SceneNarakuPieceEditor::DrawPreviewWindow()
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、`m_previewImageHovered` の状態を更新します。
    if (!m_showPreviewWindow)
    {
        m_previewImageHovered = false;
        m_previewImageTopLeft = {};
        m_previewImageScreenTopLeft = {};
        m_previewImageSize = {};
        return;
    }

    // プレビュー Image Hoveredを更新する。
    m_previewImageHovered = false;
    EDITOR_PROFILE_WINDOW(u8"3Dプレビュー");
    // viewport は GetMainViewport から取得した viewport。後続の計算や参照に使う。
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();
    // workSize は work サイズを保持し、ImVec2 に渡すときに使う。
    const ImVec2 workSize = (viewport != nullptr) ? viewport->WorkSize : ImVec2(1280.0f, 720.0f);
    ImGui::SetNextWindowPos(ImVec2(392.0f, 16.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(
        ImVec2(std::max(520.0f, workSize.x - 408.0f), std::max(360.0f, workSize.y * 0.62f)),
        ImGuiCond_FirstUseEver);
    // 条件に該当する場合は、`m_previewImageTopLeft` の状態を更新します。
    if (!ImGui::Begin(u8"3Dプレビュー", &m_showPreviewWindow))
    {
        m_previewImageTopLeft = {};
        m_previewImageScreenTopLeft = {};
        m_previewImageSize = {};
        ImGui::End();
        return;
    }

    // エリアを用意する。
    // area は GetContentRegionAvail から取得した エリア。Image に渡すときに使う。
    ImVec2 area = ImGui::GetContentRegionAvail();
    area.x = std::max(area.x, 320.0f);
    area.y = std::max(area.y, 220.0f);

    // プレビュー Request 幅を更新する。
    m_previewRequestWidth = static_cast<unsigned int>(std::max(1.0f, area.x));
    m_previewRequestHeight = static_cast<unsigned int>(std::max(1.0f, area.y));

    // imageTopLeftを用意する。
    // imageTopLeft は GetCursorScreenPos から取得した imageTopLeft。後続の計算や参照に使う。
    const ImVec2 imageTopLeft = ImGui::GetCursorScreenPos();

    // 条件に該当する場合は、`ImGui::Image` の処理を実行します。
    if (m_previewRenderTarget != nullptr)
    {
        ImGui::Image(reinterpret_cast<ImTextureID>(m_previewRenderTarget->GetResource()), area);
        m_previewImageHovered = ImGui::IsItemHovered();
    }
    else
    {
        ImGui::InvisibleButton("##NarakuPiecePreviewPlaceholder", area);
        m_previewImageHovered = ImGui::IsItemHovered();
        // drawList は GetWindowDrawList から取得した draw 一覧。後続の計算や参照に使う。
        ImDrawList* const drawList = ImGui::GetWindowDrawList();
        // rectMin は rect 最小を保持し、AddRectFilled に渡すときに使う。
        const ImVec2 rectMin = imageTopLeft;
        // rectMax は rect 最大を保持し、AddRectFilled に渡すときに使う。
        const ImVec2 rectMax(imageTopLeft.x + area.x, imageTopLeft.y + area.y);
        drawList->AddRectFilled(rectMin, rectMax, IM_COL32(10, 12, 14, 255));
        drawList->AddRect(rectMin, rectMax, IM_COL32(90, 98, 110, 255), 0.0f, 0, 1.5f);
    }

    // アイテム 最小を用意する。
    // itemMin は GetItemRectMin から取得した アイテム 最小。ConvertImGuiScreenToClient に渡すときに使う。
    const ImVec2 itemMin = ImGui::GetItemRectMin();
    // itemMax は GetItemRectMax から取得した アイテム 最大。後続の計算や参照に使う。
    const ImVec2 itemMax = ImGui::GetItemRectMax();
    m_previewImageScreenTopLeft = { itemMin.x, itemMin.y };
    m_previewImageTopLeft = ConvertImGuiScreenToClient(itemMin);
    m_previewImageSize =
    {
        std::max(0.0f, itemMax.x - itemMin.x),
        std::max(0.0f, itemMax.y - itemMin.y)
    };

    // Selection_Rectangleを描画する。
    DrawSelectionRectangle();
    DrawPreviewAxisGizmo();
    DrawSlopeInfoOverlay();
    ImGui::End();
}

// Slope 情報 Overlayを描画する。
void SceneNarakuPieceEditor::DrawSlopeInfoOverlay() const
{
    EDITOR_PROFILE_FUNCTION();

    if (m_previewImageSize.x < 1.0f || m_previewImageSize.y < 1.0f) return;

    // セル Xを用意する。
    // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
    int cellX = m_hoverCellX;
    // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
    int cellZ = m_hoverCellZ;

    if (!IsValidCell(cellX, cellZ))
    {
        cellX = m_selectedCellX;
        cellZ = m_selectedCellZ;
    }

    // detailを用意する。
    // detail は detailを保持し、CalcTextSize に渡すときに使う。
    std::string detail = u8"対象セル: 未選択";
    // detailColor は IM_COL32 から取得した detail 色。AddText に渡すときに使う。
    ImU32 detailColor = IM_COL32(225, 230, 235, 255);

    if (IsValidCell(cellX, cellZ))
    {
        // p00 は GetVertexWorldPosition から取得した p00。CalculateMaximumSlopeDegrees に渡すときに使う。
        const XMFLOAT3 p00 = GetVertexWorldPosition(cellX, cellZ);
        // p10 は GetVertexWorldPosition から取得した p10。CalculateMaximumSlopeDegrees に渡すときに使う。
        const XMFLOAT3 p10 = GetVertexWorldPosition(cellX + 1, cellZ);
        // p01 は GetVertexWorldPosition から取得した p01。CalculateMaximumSlopeDegrees に渡すときに使う。
        const XMFLOAT3 p01 = GetVertexWorldPosition(cellX, cellZ + 1);
        // p11 は GetVertexWorldPosition から取得した p11。CalculateMaximumSlopeDegrees に渡すときに使う。
        const XMFLOAT3 p11 = GetVertexWorldPosition(cellX + 1, cellZ + 1);
        // slope は CalculateMaximumSlopeDegrees から取得した slope。snprintf に渡すときに使う。
        const float slope = NarakuMap::CalculateMaximumSlopeDegrees(
            p00.y, p10.y, p01.y, p11.y, m_piece.cellSize);
        // cell は GetCellData から取得した セル。後続の計算や参照に使う。
        const NarakuPiece::CellData* const cell = GetCellData(cellX, cellZ);
        // slopeWalkable は slopeWalkableのフラグ。対象の状態を表すために使う。
        const bool slopeWalkable = slope <= NarakuMap::MaximumWalkableSlopeDegrees;
        // walkable は walkableのフラグ。対象の状態を表すために使う。
        const bool walkable = cell != nullptr && !cell->deleted && !cell->hole && cell->walkable &&
            cell->waterDepth != NarakuPiece::WaterDepth::Lake && slopeWalkable;
        // status は statusを保持し、snprintf に渡すときに使う。
        const char* status = walkable ? u8"登坂可" :
            (cell == nullptr || cell->deleted ? u8"削除セル" :
                (cell->hole ? u8"段階穴" :
                    (!cell->walkable ? u8"手動歩行禁止" :
                        (cell->waterDepth == NarakuPiece::WaterDepth::Lake ? u8"水域歩行禁止" : u8"登坂不可"))));
        // buffer は バッファを保持し、snprintf に渡すときに使う。
        char buffer[192] = {};
        std::snprintf(buffer, sizeof(buffer),
            u8"セル(%d, %d)  傾斜 %.1f°  %s",
            cellX, cellZ, slope, status);
        detail = buffer;
        detailColor = walkable ? IM_COL32(130, 240, 170, 255) : IM_COL32(255, 80, 145, 255);
    }

    // limitBuffer[128]を用意する。
    // limitBuffer は 上限 バッファを保持し、snprintf に渡すときに使う。
    char limitBuffer[128] = {};
    std::snprintf(limitBuffer, sizeof(limitBuffer),
        u8"プレイヤー登坂上限: %.1f°",
        NarakuMap::MaximumWalkableSlopeDegrees);
    // imageMin は image 最小を保持し、関連する処理で状態や値を参照するために使う。
    const ImVec2 imageMin(m_previewImageScreenTopLeft.x, m_previewImageScreenTopLeft.y);
    // firstTextPosition は 先頭 テキスト 位置を保持し、ImVec2 に渡すときに使う。
    const ImVec2 firstTextPosition(imageMin.x + 12.0f, imageMin.y + 12.0f);
    // secondTextPosition は second テキスト 位置を保持し、AddText に渡すときに使う。
    const ImVec2 secondTextPosition(firstTextPosition.x, firstTextPosition.y + ImGui::GetTextLineHeightWithSpacing());
    // firstSize は CalcTextSize から取得した 先頭 サイズ。後続の計算や参照に使う。
    const ImVec2 firstSize = ImGui::CalcTextSize(limitBuffer);
    // secondSize は CalcTextSize から取得した second サイズ。後続の計算や参照に使う。
    const ImVec2 secondSize = ImGui::CalcTextSize(detail.c_str());
    // boxMax は box 最大を保持し、AddRectFilled に渡すときに使う。
    const ImVec2 boxMax(
        firstTextPosition.x + std::max(firstSize.x, secondSize.x) + 10.0f,
        secondTextPosition.y + secondSize.y + 6.0f);
    // drawList は GetWindowDrawList から取得した draw 一覧。後続の計算や参照に使う。
    ImDrawList* const drawList = ImGui::GetWindowDrawList();
    drawList->AddRectFilled(
        ImVec2(firstTextPosition.x - 6.0f, firstTextPosition.y - 5.0f),
        boxMax,
        IM_COL32(10, 14, 18, 205), 4.0f);
    drawList->AddText(firstTextPosition, IM_COL32(235, 240, 245, 255), limitBuffer);
    drawList->AddText(secondTextPosition, detailColor, detail.c_str());
}

// 軸 Screen Directionを取得する。
DirectX::XMFLOAT2 SceneNarakuPieceEditor::GetAxisScreenDirection(const XMFLOAT3& worldDirection) const
{
    EDITOR_PROFILE_FUNCTION();
    // viewDirection は XMVector3TransformNormal から取得した ビュー 方向。XMStoreFloat3 に渡すときに使う。
    const XMVECTOR viewDirection = XMVector3TransformNormal(
        XMVectorSet(worldDirection.x, worldDirection.y, worldDirection.z, 0.0f),
        XMLoadFloat4x4(&m_viewMatrix));

    // ビュー Space Directionを用意する。
    // viewSpaceDirection は ビュー Space 方向を保持し、処理結果として呼び出し元へ返す。
    XMFLOAT3 viewSpaceDirection = {};
    XMStoreFloat3(&viewSpaceDirection, viewDirection);
    // length は sqrt から取得した 長さ。処理結果として呼び出し元に返す。
    const float length = std::sqrt(
        viewSpaceDirection.x * viewSpaceDirection.x +
        viewSpaceDirection.y * viewSpaceDirection.y);
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (length <= 0.0001f)
    {
        return {};
    }

    // { viewSpaceDirection.x / length, -viewSpaceDirection.y / length }を返す。
    return
    {
        viewSpaceDirection.x / length,
        -viewSpaceDirection.y / length
    };
}

// プレビュー 軸 Gizmoを描画する。
void SceneNarakuPieceEditor::DrawPreviewAxisGizmo() const
{
    EDITOR_PROFILE_FUNCTION();
    // minimumGizmoSize は 最小 Gizmo サイズを保持し、条件を満たすか判定するために使う。
    const float minimumGizmoSize =
        kAxisGizmoRadius * 2.0f + kAxisGizmoMargin * 2.0f + kAxisGizmoLabelDistance * 2.0f;
    // 条件に該当する場合は、対応する編集処理を実行します。
    if (m_previewImageSize.x < minimumGizmoSize ||
        m_previewImageSize.y < minimumGizmoSize)
    {
        return;
    }

    // image 最小を用意する。
    // imageMin は image 最小を保持し、PushClipRect に渡すときに使う。
    const ImVec2 imageMin(m_previewImageScreenTopLeft.x, m_previewImageScreenTopLeft.y);
    // imageMax は image 最大を保持し、PushClipRect に渡すときに使う。
    const ImVec2 imageMax(
        imageMin.x + m_previewImageSize.x,
        imageMin.y + m_previewImageSize.y);
    // center は 中心を保持し、AddCircle に渡すときに使う。
    const ImVec2 center(
        imageMax.x - kAxisGizmoMargin - kAxisGizmoRadius,
        imageMin.y + kAxisGizmoMargin + kAxisGizmoRadius);
    // drawList は GetWindowDrawList から取得した draw 一覧。後続の計算や参照に使う。
    ImDrawList* const drawList = ImGui::GetWindowDrawList();
    drawList->PushClipRect(imageMin, imageMax, true);

    // Circleを加える。
    drawList->AddCircle(center, kAxisGizmoRadius, IM_COL32(115, 125, 140, 190), 32, kAxisGizmoLineThickness);
    drawList->AddCircleFilled(center, 2.5f, IM_COL32(220, 230, 240, 230));

    // worldAxes[]を用意する。
    // worldAxes は worldAxesを保持し、GetAxisScreenDirection に渡すときに使う。
    const XMFLOAT3 worldAxes[] =
    {
        { 1.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f },
    };
    // axisColors は 軸 Colorsを保持し、関連する処理で状態や値を参照するために使う。
    const ImU32 axisColors[] =
    {
        IM_COL32(245, 95, 95, 240),
        IM_COL32(95, 225, 125, 240),
        IM_COL32(90, 150, 250, 240),
    };

    // 対象コレクションの各要素を順に処理します。
    for (int index = 0; index < static_cast<int>(std::size(worldAxes)); ++index)
    {
        // direction は GetAxisScreenDirection から取得した 方向。後続処理を続けられるか判定するために使う。
        const XMFLOAT2 direction = GetAxisScreenDirection(worldAxes[index]);

        // 条件に該当する場合は、その要素を処理対象から除外します。
        if (direction.x == 0.0f && direction.y == 0.0f)
        {
            continue;
        }

        // endpointを用意する。
        // endpoint は endpointを保持し、AddLine に渡すときに使う。
        const ImVec2 endpoint(
            center.x + direction.x * (kAxisGizmoRadius - kAxisGizmoLinePadding),
            center.y + direction.y * (kAxisGizmoRadius - kAxisGizmoLinePadding));
        // lineColor は line 色を保持し、AddLine に渡すときに使う。
        const ImU32 lineColor = axisColors[index];
        drawList->AddLine(center, endpoint, lineColor, kAxisGizmoLineThickness);

        // text サイズを用意する。
        // textSize は CalcTextSize から取得した テキスト サイズ。後続の計算や参照に使う。
        const ImVec2 textSize = ImGui::CalcTextSize(kPreviewAxisLabels[index]);
        // labelCenter は label 中心を保持し、関連する処理で状態や値を参照するために使う。
        const ImVec2 labelCenter(
            center.x + direction.x * (kAxisGizmoRadius + kAxisGizmoLabelDistance),
            center.y + direction.y * (kAxisGizmoRadius + kAxisGizmoLabelDistance));
        // textPosition は テキスト 位置を保持し、ClampFloat に渡すときに使う。
        ImVec2 textPosition(
            labelCenter.x - textSize.x * 0.5f,
            labelCenter.y - textSize.y * 0.5f);
        // maxTextX は 最大 テキスト X座標を保持し、ClampFloat に渡すときに使う。
        const float maxTextX = std::max(imageMin.x, imageMax.x - textSize.x);
        // maxTextY は 最大 テキスト Y座標を保持し、ClampFloat に渡すときに使う。
        const float maxTextY = std::max(imageMin.y, imageMax.y - textSize.y);
        textPosition.x = ClampFloat(textPosition.x, imageMin.x, maxTextX);
        textPosition.y = ClampFloat(textPosition.y, imageMin.y, maxTextY);
        drawList->AddText(textPosition, lineColor, kPreviewAxisLabels[index]);
    }

    // Clip_Rectを取り出す。
    drawList->PopClipRect();
}

// 地形 プレビュー To テクスチャを描画する。
void SceneNarakuPieceEditor::RenderTerrainPreviewToTexture()
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!EnsurePreviewRenderTarget(m_previewRequestWidth, m_previewRequestHeight))
    {
        return;
    }

    // * previewTarget[]を用意する。
    // previewTarget は preview 対象を保持し、SetRenderTargets に渡すときに使う。
    RenderTarget* previewTarget[] = { m_previewRenderTarget };
    SetRenderTargets(1, previewTarget, m_previewDepthStencil);
    SetDepthTest(true);

    // clearColor[]を用意する。
    // clearColor は clear 色を保持し、Clear に渡すときに使う。
    const float clearColor[] = { 0.02f, 0.03f, 0.04f, 1.0f };
    m_previewRenderTarget->Clear(clearColor);
    m_previewDepthStencil->Clear();
    DrawTerrainPreview3D();

    // * defaultTarget[]を用意する。
    // defaultTarget は 既定 対象を保持し、SetRenderTargets に渡すときに使う。
    RenderTarget* defaultTarget[] = { GetDefaultRTV() };
    SetRenderTargets(1, defaultTarget, GetDefaultDSV());
    SetDepthTest(false);
}

// プレビュー Viewport サイズを取得する。
XMFLOAT2 SceneNarakuPieceEditor::GetPreviewViewportSize() const
{
    // 条件に該当する場合は、現在の処理をここで終了します。
    if (m_previewImageSize.x >= 1.0f && m_previewImageSize.y >= 1.0f)
    {
        return m_previewImageSize;
    }

    // GetEditorViewportSize()を返す。
    return GetEditorViewportSize();
}

// Im_Gui_Screen_To_Clientを変換する。
XMFLOAT2 SceneNarakuPieceEditor::ConvertImGuiScreenToClient(const ImVec2& screenPos) const
{
    EDITOR_PROFILE_FUNCTION();
    // client は clientを保持し、処理結果として呼び出し元へ返す。
    POINT client =
    {
        static_cast<LONG>(screenPos.x),
        static_cast<LONG>(screenPos.y)
    };

    // ウィンドウを用意する。
    // window は GetPreviewHostWindow から取得した ウィンドウ。後続処理を続けられるか判定するために使う。
    HWND window = GetPreviewHostWindow();

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (window != nullptr)
    {
        ::ScreenToClient(window, &client);
        return { static_cast<float>(client.x), static_cast<float>(client.y) };
    }

    // * const viewportを用意する。
    // viewport は GetMainViewport から取得した viewport。処理結果として呼び出し元に返す。
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (viewport != nullptr)
    {
        return
        {
            screenPos.x - viewport->Pos.x,
            screenPos.y - viewport->Pos.y
        };
    }

    // { static_cast<float>(client.x), static_cast<float>(client.y) }を返す。
    return { static_cast<float>(client.x), static_cast<float>(client.y) };
}

// Client_To_Im_Gui_Screenを変換する。
XMFLOAT2 SceneNarakuPieceEditor::ConvertClientToImGuiScreen(const POINT& clientPos) const
{
    EDITOR_PROFILE_FUNCTION();
    // screen は screenを保持し、処理結果として呼び出し元へ返す。
    POINT screen = clientPos;
    // window は GetPreviewHostWindow から取得した ウィンドウ。後続処理を続けられるか判定するために使う。
    HWND window = GetPreviewHostWindow();

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (window != nullptr)
    {
        ::ClientToScreen(window, &screen);
        return { static_cast<float>(screen.x), static_cast<float>(screen.y) };
    }

    // * const viewportを用意する。
    // viewport は GetMainViewport から取得した viewport。処理結果として呼び出し元に返す。
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (viewport != nullptr)
    {
        return
        {
            static_cast<float>(clientPos.x) + viewport->Pos.x,
            static_cast<float>(clientPos.y) + viewport->Pos.y
        };
    }

    // { static_cast<float>(clientPos.x), static_cast<float>(clientPos.y) }を返す。
    return { static_cast<float>(clientPos.x), static_cast<float>(clientPos.y) };
}

// Mouse Inside プレビュー Imageに該当するか判定する。
bool SceneNarakuPieceEditor::IsMouseInsidePreviewImage() const
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (!m_showPreviewWindow || m_previewImageSize.x < 1.0f || m_previewImageSize.y < 1.0f)
    {
        return false;
    }

    // mousePosを用意する。
    // mousePos は GetMousePosition から取得した mouse 位置。後続の計算や参照に使う。
    const POINT mousePos = GetMousePosition();
    // mouseX は mouse X座標を保持し、処理結果として呼び出し元へ返す。
    const float mouseX = static_cast<float>(mousePos.x);
    // mouseY は mouse Y座標を保持し、処理結果として呼び出し元へ返す。
    const float mouseY = static_cast<float>(mousePos.y);
    // minX は 最小 X座標を保持し、処理結果として呼び出し元へ返す。
    const float minX = m_previewImageTopLeft.x;
    // minY は 最小 Y座標を保持し、処理結果として呼び出し元へ返す。
    const float minY = m_previewImageTopLeft.y;
    // maxX は 最大 X座標を保持し、処理結果として呼び出し元へ返す。
    const float maxX = minX + m_previewImageSize.x;
    // maxY は 最大 Y座標を保持し、処理結果として呼び出し元へ返す。
    const float maxY = minY + m_previewImageSize.y;
    return mouseX >= minX && mouseX <= maxX && mouseY >= minY && mouseY <= maxY;
}


// 地形 Preview3 Dを描画する。
void SceneNarakuPieceEditor::DrawTerrainPreview3D() const
{
    EDITOR_PROFILE_FUNCTION();
    // world は worldを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 world = {};
    // view は ビューを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 view = {};
    // projection は projectionを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 projection = {};

    // XMStoreFloat4x4を処理する。
    XMStoreFloat4x4(&world, XMMatrixTranspose(XMMatrixIdentity()));
    XMStoreFloat4x4(&view, XMMatrixTranspose(XMLoadFloat4x4(&m_viewMatrix)));
    XMStoreFloat4x4(&projection, XMMatrixTranspose(XMLoadFloat4x4(&m_projectionMatrix)));

    // ワールドを設定する。
    Geometory::SetWorld(world);
    Geometory::SetView(view);
    Geometory::SetProjection(projection);
    // previewLight は preview 光を保持し、SetExtendedLight に渡すときに使う。
    const ShaderList::ExtendedLight previewLight;
    ShaderList::SetExtendedLight(previewLight);

    // Ground_Textures3_Dを描画する。
    DrawGroundTextures3D();

    // 軸 色を用意する。
    // axisColor は 軸 色を保持し、AddLine に渡すときに使う。
    const XMFLOAT4 axisColor = { 0.25f, 0.25f, 0.28f, 1.0f };
    // selectedColor は 選択 色を保持し、関連する処理で状態や値を参照するために使う。
    const XMFLOAT4 selectedColor = { 0.95f, 0.70f, 0.20f, 1.0f };
    // multiSelectedColor は multi 選択 色を保持し、関連する処理で状態や値を参照するために使う。
    const XMFLOAT4 multiSelectedColor = { 0.30f, 0.55f, 0.95f, 1.0f };
    // raisedColor は raised 色を保持し、関連する処理で状態や値を参照するために使う。
    const XMFLOAT4 raisedColor = { 0.30f, 0.75f, 0.55f, 1.0f };
    // flatColor は flat 色を保持し、関連する処理で状態や値を参照するために使う。
    const XMFLOAT4 flatColor = { 0.65f, 0.65f, 0.68f, 1.0f };
    // cellHoverColor は セル Hover 色を保持し、AddLine に渡すときに使う。
    const XMFLOAT4 cellHoverColor = { 1.0f, 1.0f, 1.0f, 1.0f };
    // cellSelectedColor は セル 選択 色を保持し、AddLine に渡すときに使う。
    const XMFLOAT4 cellSelectedColor = { 1.0f, 0.85f, 0.20f, 1.0f };
    // cellDeletedColor は セル Deleted 色を保持し、AddLine に渡すときに使う。
    const XMFLOAT4 cellDeletedColor = { 0.85f, 0.40f, 0.40f, 1.0f };
    // cellBlockedColor は セル Blocked 色を保持し、AddLine に渡すときに使う。
    const XMFLOAT4 cellBlockedColor = { 0.95f, 0.15f, 0.15f, 1.0f };
    // steepSlopeColor は steep Slope 色を保持し、AddLine に渡すときに使う。
    const XMFLOAT4 steepSlopeColor = { 1.0f, 0.20f, 0.55f, 1.0f };
    // puddleColor は puddle 色を保持し、関連する処理で状態や値を参照するために使う。
    const XMFLOAT4 puddleColor = { 0.20f, 0.72f, 0.95f, 1.0f };
    // pondColor は pond 色を保持し、関連する処理で状態や値を参照するために使う。
    const XMFLOAT4 pondColor = { 0.12f, 0.50f, 0.75f, 1.0f };
    // lakeColor は lake 色を保持し、関連する処理で状態や値を参照するために使う。
    const XMFLOAT4 lakeColor = { 0.06f, 0.28f, 0.48f, 1.0f };

    // extentXを用意する。
    // extentX は extent X座標を保持し、AddLine に渡すときに使う。
    const float extentX = (static_cast<float>(m_piece.gridWidth - 1) * m_piece.cellSize) * 0.5f;
    // extentZ は extent Z座標を保持し、AddLine に渡すときに使う。
    const float extentZ = (static_cast<float>(m_piece.gridDepth - 1) * m_piece.cellSize) * 0.5f;
    Geometory::AddLine({ -extentX - 2.0f, 0.0f, 0.0f }, { extentX + 2.0f, 0.0f, 0.0f }, axisColor);
    Geometory::AddLine({ 0.0f, 0.0f, -extentZ - 2.0f }, { 0.0f, 0.0f, extentZ + 2.0f }, axisColor);

    // 条件 (m_showAllFloorLayers) を確認する。
    if (m_showAllFloorLayers)
    {
        // inactiveLineColor は inactive Line 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 inactiveLineColor = { 0.48f, 0.68f, 0.78f, 0.32f };
        // floorIds は 床 Idsを保持し、処理結果として呼び出し元へ返す。
        std::vector<int> floorIds{ 0 };

        // m_piece.additionalFloorLayersの要素数分を順に処理する。各回で push_backを処理する。
        for (const NarakuPiece::FloorLayerData& floor : m_piece.additionalFloorLayers) floorIds.push_back(floor.id);
        // 床 Idsの要素数分を順に処理する。各回で 線を加える。
        for (int floorId : floorIds)
        {
            if (floorId == GetActiveFloorLayerId()) continue;
            // cells は GetFloorCells から取得した cells。後続処理を続けられるか判定するために使う。
            const std::vector<NarakuPiece::CellData>* cells = GetFloorCells(floorId);

            if (cells == nullptr) continue;
            // zがm_piece.gridDepth未満の範囲を順に処理する。各回で 線を加える。
            for (int z = 0; z < m_piece.gridDepth; ++z)
            {
                // xがm_piece.gridWidth未満の範囲を順に処理する。各回で 線を加える。
                for (int x = 0; x < m_piece.gridWidth; ++x)
                {
                    // current は 現在を保持し、配列や一覧の参照位置を指定する。
                    const XMFLOAT3 current = GetFloorVertexWorldPosition(floorId, x, z);

                    if (x + 1 < m_piece.gridWidth)
                        Geometory::AddLine(current, GetFloorVertexWorldPosition(floorId, x + 1, z), inactiveLineColor);
                    if (z + 1 < m_piece.gridDepth)
                        Geometory::AddLine(current, GetFloorVertexWorldPosition(floorId, x, z + 1), inactiveLineColor);
                }
            }
        }
    }

    // 条件 (m_showFloorPaths) を確認する。
    if (m_showFloorPaths)
    {
        // floorIds は 床 Idsを保持し、処理結果として呼び出し元へ返す。
        std::vector<int> floorIds{ 0 };

        // m_piece.additionalFloorLayersの要素数分を順に処理する。各回で push_backを処理する。
        for (const NarakuPiece::FloorLayerData& floor : m_piece.additionalFloorLayers) floorIds.push_back(floor.id);
        // cellWidth は セル 幅を保持し、配列や一覧の参照位置を指定する。
        const int cellWidth = m_piece.gridWidth - 1;
        // cellDepth は セル 深度を保持し、条件を満たすか判定するために使う。
        const int cellDepth = m_piece.gridDepth - 1;
        // cellCount は セル 件数を保持し、処理結果として呼び出し元へ返す。
        const int cellCount = std::max(0, cellWidth * cellDepth);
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
        // walkable は walkableを保持し、条件を満たすか判定するために使う。
        const auto walkable = [&](int floorId, int x, int z)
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

        // linksを用意する。
        // links は linksの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<std::vector<int>> links(static_cast<size_t>(floorIds.size() * cellCount));

        // ordinalがstatic_cast<int>(floorIds.size())未満の範囲を順に処理する。各回で push_backを処理する。
        for (int ordinal = 0; ordinal < static_cast<int>(floorIds.size()); ++ordinal)
        {
            // floorId は 床 IDを保持し、処理結果として呼び出し元へ返す。
            const int floorId = floorIds[ordinal];

            // zがcellDepth未満の範囲を順に処理する。各回で push_backを処理する。
            for (int z = 0; z < cellDepth; ++z)
            {
                // xがcellWidth未満の範囲を順に処理する。各回で push_backを処理する。
                for (int x = 0; x < cellWidth; ++x)
                {
                    if (!walkable(floorId, x, z)) continue;
                    // current は 現在を保持し、配列や一覧の参照位置を指定する。
                    const int current = nodeIndex(ordinal, x, z);
                    static const int dx[] = { 0, 1, 0, -1 };
                    static const int dz[] = { -1, 0, 1, 0 };

                    // directionが4未満の範囲を順に処理する。各回で push_backを処理する。
                    for (int direction = 0; direction < 4; ++direction)
                    {
                        // nextX は 次 X座標を保持し、条件を満たすか判定するために使う。
                        const int nextX = x + dx[direction];
                        // nextZ は 次 Z座標を保持し、条件を満たすか判定するために使う。
                        const int nextZ = z + dz[direction];

                        if (walkable(floorId, nextX, nextZ))
                            links[static_cast<size_t>(current)].push_back(nodeIndex(ordinal, nextX, nextZ));
                    }
                }
            }
        }

        // m_piece.floorConnectionsの要素数分を順に処理する。各回で push_backを処理する。
        for (const NarakuPiece::FloorConnectionData& connection : m_piece.floorConnections)
        {
            // fromOrdinal は fromOrdinalを保持し、配列や一覧の参照位置を指定する。
            const int fromOrdinal = floorOrdinal(connection.fromFloorLayerId);
            // toOrdinal は toOrdinalを保持し、配列や一覧の参照位置を指定する。
            const int toOrdinal = floorOrdinal(connection.toFloorLayerId);

            if (fromOrdinal < 0 || toOrdinal < 0 ||
                !walkable(connection.fromFloorLayerId, connection.fromCell.x, connection.fromCell.z) ||
                !walkable(connection.toFloorLayerId, connection.toCell.x, connection.toCell.z)) continue;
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
            if (!walkable(floorIds[ordinal], x, z)) return;
            // index は インデックスを保持し、配列や一覧の参照位置を指定する。
            const int index = nodeIndex(ordinal, x, z);

            if (reached[static_cast<size_t>(index)] != 0u) return;
            reached[static_cast<size_t>(index)] = 1u;
            pending.push(index);
        };

        if (!floorIds.empty())
        {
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

        // unreachable 色を用意する。
        // unreachableColor は unreachable 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 unreachableColor = { 1.0f, 0.20f, 0.20f, 0.92f };

        // ordinalがstatic_cast<int>(floorIds.size())未満の範囲を順に処理する。各回で 線を加える。
        for (int ordinal = 0; ordinal < static_cast<int>(floorIds.size()); ++ordinal)
        {
            // floorId は 床 IDを保持し、処理結果として呼び出し元へ返す。
            const int floorId = floorIds[ordinal];

            if (!m_showAllFloorLayers && floorId != GetActiveFloorLayerId()) continue;
            // pathColor は パス 色を保持し、AddLine に渡すときに使う。
            const XMFLOAT4 pathColor = floorId == GetActiveFloorLayerId()
                ? XMFLOAT4{ 0.20f, 1.0f, 0.45f, 0.78f }
                : XMFLOAT4{ 0.20f, 0.75f, 0.40f, 0.28f };
            // zがcellDepth未満の範囲を順に処理する。各回で 線を加える。
            for (int z = 0; z < cellDepth; ++z)
            {
                // xがcellWidth未満の範囲を順に処理する。各回で 線を加える。
                for (int x = 0; x < cellWidth; ++x)
                {
                    if (!walkable(floorId, x, z)) continue;
                    // current は 現在を保持し、配列や一覧の参照位置を指定する。
                    const XMFLOAT3 current = GetFloorCellWorldPosition(floorId, x, z);
                    // currentReached は 現在 Reachedのフラグ。AddLine に渡す判定値として使う。
                    const bool currentReached = reached[static_cast<size_t>(nodeIndex(ordinal, x, z))] != 0u;

                    if (walkable(floorId, x + 1, z))
                    {
                        // next は 次を保持し、配列や一覧の参照位置を指定する。
                        const XMFLOAT3 next = GetFloorCellWorldPosition(floorId, x + 1, z);
                        // nextReached は 次 Reachedのフラグ。AddLine に渡す判定値として使う。
                        const bool nextReached = reached[static_cast<size_t>(nodeIndex(ordinal, x + 1, z))] != 0u;
                        Geometory::AddLine({ current.x, current.y + 0.18f, current.z }, { next.x, next.y + 0.18f, next.z },
                            currentReached && nextReached ? pathColor : unreachableColor);
                    }

                    if (walkable(floorId, x, z + 1))
                    {
                        // next は 次を保持し、配列や一覧の参照位置を指定する。
                        const XMFLOAT3 next = GetFloorCellWorldPosition(floorId, x, z + 1);
                        // nextReached は 次 Reachedのフラグ。AddLine に渡す判定値として使う。
                        const bool nextReached = reached[static_cast<size_t>(nodeIndex(ordinal, x, z + 1))] != 0u;
                        Geometory::AddLine({ current.x, current.y + 0.18f, current.z }, { next.x, next.y + 0.18f, next.z },
                            currentReached && nextReached ? pathColor : unreachableColor);
                    }
                }
            }
        }

        // m_piece.floorConnectionsの要素数分を順に処理する。各回で 線を加える。デバッグ Wire Box3 Dを描画する。
        for (const NarakuPiece::FloorConnectionData& connection : m_piece.floorConnections)
        {
            // fromOrdinal は fromOrdinalを保持し、配列や一覧の参照位置を指定する。
            const int fromOrdinal = floorOrdinal(connection.fromFloorLayerId);
            // toOrdinal は toOrdinalを保持し、配列や一覧の参照位置を指定する。
            const int toOrdinal = floorOrdinal(connection.toFloorLayerId);

            if (fromOrdinal < 0 || toOrdinal < 0 ||
                !walkable(connection.fromFloorLayerId, connection.fromCell.x, connection.fromCell.z) ||
                !walkable(connection.toFloorLayerId, connection.toCell.x, connection.toCell.z)) continue;
            // from は GetFloorCellWorldPosition から取得した from。AddLine に渡すときに使う。
            const XMFLOAT3 from = GetFloorCellWorldPosition(connection.fromFloorLayerId, connection.fromCell.x, connection.fromCell.z);
            // to は GetFloorCellWorldPosition から取得した to。AddLine に渡すときに使う。
            const XMFLOAT3 to = GetFloorCellWorldPosition(connection.toFloorLayerId, connection.toCell.x, connection.toCell.z);
            // geometryValid は geometry 有効のフラグ。対象の状態を表すために使う。
            const bool geometryValid = connection.type != NarakuPiece::FloorConnectionType::Walk ||
                IsWalkFloorConnectionGeometryValid(connection);
            // connectionReached は connectionReachedのフラグ。対象の状態を表すために使う。
            const bool connectionReached =
                reached[static_cast<size_t>(nodeIndex(fromOrdinal, connection.fromCell.x, connection.fromCell.z))] != 0u &&
                reached[static_cast<size_t>(nodeIndex(toOrdinal, connection.toCell.x, connection.toCell.z))] != 0u;
            // color は 色を保持し、AddLine に渡すときに使う。
            const XMFLOAT4 color = !geometryValid || !connectionReached ? unreachableColor :
                (connection.type == NarakuPiece::FloorConnectionType::Rope
                    ? XMFLOAT4{ 1.0f, 0.78f, 0.18f, 1.0f }
                    : XMFLOAT4{ 0.20f, 1.0f, 0.45f, 1.0f });
            Geometory::AddLine({ from.x, from.y + 0.25f, from.z }, { to.x, to.y + 0.25f, to.z }, color);
            DrawDebugWireBox3D({ from.x, from.y + 0.25f, from.z }, { 0.32f, 0.32f, 0.32f }, color);
            DrawDebugWireBox3D({ to.x, to.y + 0.25f, to.z }, { 0.32f, 0.32f, 0.32f }, color);
        }
    }

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (int z = 0; z < m_piece.gridDepth; ++z)
    {
        // 指定した範囲を順に走査し、対象要素を処理します。
        for (int x = 0; x < m_piece.gridWidth; ++x)
        {
            // current は 現在を保持し、配列や一覧の参照位置を指定する。
            const XMFLOAT3 current = GetVertexWorldPosition(x, z);
            // isPrimarySelected は is Primary 選択のフラグ。対象の状態を表すために使う。
            const bool isPrimarySelected = (x == m_selectedX && z == m_selectedZ);
            // isMultiSelected は is Multi 選択のフラグ。条件分岐の切り替えに使う。
            const bool isMultiSelected = IsVertexSelected(x, z);
            // hasHeight は has 高さのフラグ。対象の状態を表すために使う。
            const bool hasHeight = std::fabs(current.y) > 0.001f;
            // lineColor は line 色を保持し、AddLine に渡すときに使う。
            const XMFLOAT4 lineColor = isPrimarySelected ? selectedColor :
                (isMultiSelected ? multiSelectedColor : (hasHeight ? raisedColor : flatColor));

            // 条件に該当する場合は、`Geometory::AddLine` の処理を実行します。
            if (x + 1 < m_piece.gridWidth)
            {
                Geometory::AddLine(current, GetVertexWorldPosition(x + 1, z), lineColor);
            }

            // 条件に該当する場合は、`Geometory::AddLine` の処理を実行します。
            if (z + 1 < m_piece.gridDepth)
            {
                Geometory::AddLine(current, GetVertexWorldPosition(x, z + 1), lineColor);
            }

            // 条件に該当する場合は、後続処理に必要な値を準備します。
            if (isMultiSelected)
            {
                // markerColor は marker 色を保持し、AddLine に渡すときに使う。
                const XMFLOAT4 markerColor = isPrimarySelected ? selectedColor : multiSelectedColor;
                Geometory::AddLine(
                    { current.x, current.y + 0.1f, current.z },
                    { current.x, current.y + kSelectionMarkerHeight, current.z },
                    markerColor);
            }
        }
    }

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (int cellZ = 0; cellZ < m_piece.gridDepth - 1; ++cellZ)
    {
        // 指定した範囲を順に走査し、対象要素を処理します。
        for (int cellX = 0; cellX < m_piece.gridWidth - 1; ++cellX)
        {
            // cellData は GetCellData から取得した セル データ。後続処理を続けられるか判定するために使う。
            const NarakuPiece::CellData* const cellData = GetCellData(cellX, cellZ);

            // 条件に該当する場合は、その要素を処理対象から除外します。
            if (cellData == nullptr)
            {
                continue;
            }

            // p00を用意する。
            // p00 は GetVertexWorldPosition から取得した p00。raise に渡すときに使う。
            const XMFLOAT3 p00 = GetVertexWorldPosition(cellX, cellZ);
            // p10 は GetVertexWorldPosition から取得した p10。raise に渡すときに使う。
            const XMFLOAT3 p10 = GetVertexWorldPosition(cellX + 1, cellZ);
            // p01 は GetVertexWorldPosition から取得した p01。raise に渡すときに使う。
            const XMFLOAT3 p01 = GetVertexWorldPosition(cellX, cellZ + 1);
            // p11 は GetVertexWorldPosition から取得した p11。raise に渡すときに使う。
            const XMFLOAT3 p11 = GetVertexWorldPosition(cellX + 1, cellZ + 1);
            const auto raise = [](const XMFLOAT3& pos)
            {
                return XMFLOAT3{ pos.x, pos.y + kCellOverlayYOffset, pos.z };
            };
            // e00 は raise から取得した e00。AddLine に渡すときに使う。
            const XMFLOAT3 e00 = raise(p00);
            // e10 は raise から取得した e10。AddLine に渡すときに使う。
            const XMFLOAT3 e10 = raise(p10);
            // e01 は raise から取得した e01。AddLine に渡すときに使う。
            const XMFLOAT3 e01 = raise(p01);
            // e11 は raise から取得した e11。AddLine に渡すときに使う。
            const XMFLOAT3 e11 = raise(p11);
            // center は GetCellWorldPosition から取得した 中心。DrawDebugWireBox3D に渡すときに使う。
            const XMFLOAT3 center = GetCellWorldPosition(cellX, cellZ);
            // raisedCenter は raised 中心を保持し、AddLine に渡すときに使う。
            const XMFLOAT3 raisedCenter = { center.x, center.y + kCellOverlayYOffset, center.z };
            // maximumSlopeDegrees は CalculateMaximumSlopeDegrees から取得した 最大 Slope Degrees。後続の計算や参照に使う。
            const float maximumSlopeDegrees = NarakuMap::CalculateMaximumSlopeDegrees(
                p00.y, p10.y, p01.y, p11.y, m_piece.cellSize);
            // automaticallyBlockedBySlope は automaticallyBlockedBySlopeのフラグ。条件分岐の切り替えに使う。
            const bool automaticallyBlockedBySlope =
                !cellData->deleted && !cellData->hole && cellData->walkable &&
                maximumSlopeDegrees > NarakuMap::MaximumWalkableSlopeDegrees;

            // 条件 (cellData->waterDepth != NarakuPiece::WaterDepth::None) を確認する。
            if (cellData->waterDepth != NarakuPiece::WaterDepth::None)
            {
                // waterColor は water 色を保持し、AddLine に渡すときに使う。
                const XMFLOAT4 waterColor = cellData->waterDepth == NarakuPiece::WaterDepth::Puddle
                    ? puddleColor : (cellData->waterDepth == NarakuPiece::WaterDepth::Pond ? pondColor : lakeColor);
                Geometory::AddLine(e00, e10, waterColor);
                Geometory::AddLine(e10, e11, waterColor);
                Geometory::AddLine(e11, e01, waterColor);
                Geometory::AddLine(e01, e00, waterColor);
                Geometory::AddLine(e00, e11, waterColor);
                Geometory::AddLine(e10, e01, waterColor);
            }

            // 条件に該当する場合は、`Geometory::AddLine` の処理を実行します。
            if (cellData->deleted || cellData->hole)
            {
                Geometory::AddLine(e00, e11, cellDeletedColor);
                Geometory::AddLine(e10, e01, cellDeletedColor);
            }

            // 条件に該当する場合は、`Geometory::AddLine` の処理を実行します。
            if (!cellData->walkable)
            {
                Geometory::AddLine(
                    { raisedCenter.x - 0.30f, raisedCenter.y, raisedCenter.z },
                    { raisedCenter.x + 0.30f, raisedCenter.y, raisedCenter.z },
                    cellBlockedColor);
                Geometory::AddLine(
                    { raisedCenter.x, raisedCenter.y, raisedCenter.z - 0.30f },
                    { raisedCenter.x, raisedCenter.y, raisedCenter.z + 0.30f },
                    cellBlockedColor);
            }

            if (automaticallyBlockedBySlope)
            {
                Geometory::AddLine(e00, e10, steepSlopeColor);
                Geometory::AddLine(e10, e11, steepSlopeColor);
                Geometory::AddLine(e11, e01, steepSlopeColor);
                Geometory::AddLine(e01, e00, steepSlopeColor);
                Geometory::AddLine(e00, e11, steepSlopeColor);
                Geometory::AddLine(e10, e01, steepSlopeColor);
            }

            // 条件に該当する場合は、`Geometory::AddLine` の処理を実行します。
            if (IsCellSelected(cellX, cellZ))
            {
                Geometory::AddLine(e00, e10, cellSelectedColor);
                Geometory::AddLine(e10, e11, cellSelectedColor);
                Geometory::AddLine(e11, e01, cellSelectedColor);
                Geometory::AddLine(e01, e00, cellSelectedColor);
            }
            // 先の条件に該当せず、この条件を満たす場合は、`Geometory::AddLine` の処理を実行します。
            else if (cellX == m_hoverCellX && cellZ == m_hoverCellZ)
            {
                Geometory::AddLine(e00, e10, cellHoverColor);
                Geometory::AddLine(e10, e11, cellHoverColor);
                Geometory::AddLine(e11, e01, cellHoverColor);
                Geometory::AddLine(e01, e00, cellHoverColor);
            }
        }
    }

    // Linesを描画する。
    Geometory::DrawLines();
    DrawWaterOverlays3D();

    // 対象コレクションの各要素を順に処理します。
    for (const VertexSelection& selection : m_selectedVertices)
    {
        // selectedPos は GetVertexWorldPosition から取得した 選択 位置。DrawDebugBox3D に渡すときに使う。
        const XMFLOAT3 selectedPos = GetVertexWorldPosition(selection.x, selection.z);
        // boxScale は box 倍率を保持し、DrawDebugBox3D に渡すときに使う。
        const XMFLOAT3 boxScale = (selection.x == m_selectedX && selection.z == m_selectedZ)
            ? XMFLOAT3{ 0.45f, 0.45f, 0.45f }
            : XMFLOAT3{ 0.25f, 0.25f, 0.25f };
        DrawDebugBox3D({ selectedPos.x, selectedPos.y + 0.2f, selectedPos.z }, boxScale);
    }

    // ワールドを設定する。
    Geometory::SetWorld(world);
    Geometory::SetView(view);
    Geometory::SetProjection(projection);

    // kMiningColors[]を用意する。
    static const XMFLOAT4 kMiningColors[] =
    {
        { 0.30f, 0.90f, 0.95f, 1.0f },
        { 0.25f, 0.95f, 0.45f, 1.0f },
        { 0.95f, 0.75f, 0.25f, 1.0f },
        { 0.95f, 0.45f, 0.70f, 1.0f },
    };

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (size_t index = 0; index < m_piece.miningPoints.size(); ++index)
    {
        const NarakuPiece::MiningPointData& point = m_piece.miningPoints[index];

        // 条件に該当する場合は、その要素を処理対象から除外します。
        if (!IsValidCell(point.cell.x, point.cell.z))
        {
            continue;
        }

        // 中心を用意する。
        // center は GetCellWorldPosition から取得した 中心。DrawDebugWireBox3D に渡すときに使う。
        const XMFLOAT3 center = GetCellWorldPosition(point.cell.x, point.cell.z);
        // color は 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 color = kMiningColors[ClampInt(point.visualType, 0, 3)];
        // scale は 倍率を保持し、DrawDebugWireBox3D に渡すときに使う。
        const XMFLOAT3 scale = (m_selectedGridObjectKind == GridObjectKind::MiningPoint &&
            m_selectedMiningPointIndex == static_cast<int>(index))
            ? XMFLOAT3{ 0.60f, 0.60f, 0.60f }
            : XMFLOAT3{ 0.38f, 0.38f, 0.38f };
        DrawDebugWireBox3D({ center.x, center.y + 0.25f, center.z }, scale, color);
        Geometory::AddLine({ center.x, center.y, center.z }, { center.x, center.y + 0.9f, center.z }, color);
    }

    // m_piece.fishingPointsの要素数分を順に処理する。各回で デバッグ Wire Box3 Dを描画する。線を加える。
    for (size_t index = 0; index < m_piece.fishingPoints.size(); ++index)
    {
        const NarakuPiece::FishingPointData& point = m_piece.fishingPoints[index];

        if (!IsValidCell(point.shoreCell.x, point.shoreCell.z) || !IsValidCell(point.waterCell.x, point.waterCell.z)) continue;
        // shore は GetCellWorldPosition から取得した shore。DrawDebugWireBox3D に渡すときに使う。
        const XMFLOAT3 shore = GetCellWorldPosition(point.shoreCell.x, point.shoreCell.z);
        // water は GetCellWorldPosition から取得した water。AddLine に渡すときに使う。
        const XMFLOAT3 water = GetCellWorldPosition(point.waterCell.x, point.waterCell.z);
        // selected は 選択のフラグ。DrawDebugWireBox3D に渡す判定値として使う。
        const bool selected = m_selectedGridObjectKind == GridObjectKind::FishingPoint &&
            m_selectedFishingPointIndex == static_cast<int>(index);
        // color は 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 color = selected
            ? XMFLOAT4{ 1.0f, 0.95f, 0.25f, 1.0f }
            : XMFLOAT4{ 0.20f, 0.75f, 1.0f, 1.0f };

        // rod 高さを用意する。
        // rodHeight は rod 高さを保持し、DrawDebugWireBox3D に渡すときに使う。
        const float rodHeight = selected ? 2.2f : 1.8f;
        // markerSize は marker サイズを保持し、DrawDebugWireBox3D に渡すときに使う。
        const float markerSize = selected ? 0.65f : 0.45f;
        // rodBase は rodBaseを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 rodBase{ shore.x, shore.y + 0.05f, shore.z };
        // rodTop は rodTopを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 rodTop{ shore.x, shore.y + rodHeight, shore.z };
        // floatCenter は float 中心を保持し、AddLine に渡すときに使う。
        const XMFLOAT3 floatCenter{ water.x, water.y + 0.20f, water.z };

        // デバッグ Wire Box3 Dを描画する。
        DrawDebugWireBox3D(
            { shore.x, shore.y + 0.08f, shore.z },
            { markerSize, 0.16f, markerSize },
            color);
        DrawDebugWireBox3D(
            { shore.x, shore.y + rodHeight * 0.5f, shore.z },
            { 0.12f, rodHeight, 0.12f },
            color);
        Geometory::AddLine(rodBase, rodTop, color);
        Geometory::AddLine(rodTop, floatCenter, color);

        // デバッグ Wire Box3 Dを描画する。
        DrawDebugWireBox3D(
            floatCenter,
            { selected ? 0.28f : 0.20f, selected ? 0.40f : 0.30f, selected ? 0.28f : 0.20f },
            color);
        Geometory::AddLine(
            { water.x - markerSize * 0.5f, water.y + 0.08f, water.z },
            { water.x + markerSize * 0.5f, water.y + 0.08f, water.z },
            color);
        Geometory::AddLine(
            { water.x, water.y + 0.08f, water.z - markerSize * 0.5f },
            { water.x, water.y + 0.08f, water.z + markerSize * 0.5f },
            color);
    }

    // 条件に該当する場合は、後続処理に必要な値を準備します。
    if (m_piece.rope.enabled && IsValidCell(m_piece.rope.top.x, m_piece.rope.top.z) && IsValidCell(m_piece.rope.bottom.x, m_piece.rope.bottom.z))
    {
        // ropeColor は ロープ 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 ropeColor = (m_selectedGridObjectKind == GridObjectKind::Rope)
            ? XMFLOAT4{ 1.0f, 0.82f, 0.35f, 1.0f }
            : XMFLOAT4{ 0.95f, 0.55f, 0.25f, 1.0f };
        // top は GetCellWorldPosition から取得した top。IsValidCell に渡すときに使う。
        const XMFLOAT3 top = GetCellWorldPosition(m_piece.rope.top.x, m_piece.rope.top.z);
        // bottom は GetCellWorldPosition から取得した bottom。後続処理を続けられるか判定するために使う。
        const XMFLOAT3 bottom = GetCellWorldPosition(m_piece.rope.bottom.x, m_piece.rope.bottom.z);
        Geometory::AddLine({ top.x, top.y, top.z }, { top.x, top.y + 1.2f, top.z }, ropeColor);
        Geometory::AddLine({ bottom.x, bottom.y, bottom.z }, { bottom.x, bottom.y + 1.2f, bottom.z }, ropeColor);
        Geometory::AddLine({ top.x, top.y + 1.2f, top.z }, { bottom.x, bottom.y + 1.2f, bottom.z }, ropeColor);
    }

    // 条件 (m_piece.holeRope.enabled && IsValidCell(m_piece.holeRope.supportCell.x, m_piece.h など を確認する。
    if (m_piece.holeRope.enabled &&
        IsValidCell(m_piece.holeRope.supportCell.x, m_piece.holeRope.supportCell.z) &&
        IsValidCell(m_piece.holeRope.holeCell.x, m_piece.holeRope.holeCell.z))
    {
        // color は 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 color = m_selectedGridObjectKind == GridObjectKind::HoleRope
            ? XMFLOAT4{ 1.0f, 0.90f, 0.25f, 1.0f }
            : XMFLOAT4{ 0.55f, 0.95f, 0.35f, 1.0f };
        // support は GetCellWorldPosition から取得した 支持。AddLine に渡すときに使う。
        const XMFLOAT3 support = GetCellWorldPosition(m_piece.holeRope.supportCell.x, m_piece.holeRope.supportCell.z);
        // hole は GetCellWorldPosition から取得した hole。後続処理を続けられるか判定するために使う。
        const XMFLOAT3 hole = GetCellWorldPosition(m_piece.holeRope.holeCell.x, m_piece.holeRope.holeCell.z);
        Geometory::AddLine({ support.x, support.y + 0.8f, support.z },
            { hole.x, hole.y + 0.8f, hole.z }, color);
        Geometory::AddLine({ hole.x, hole.y + 0.8f, hole.z },
            { hole.x, hole.y - 5.55f, hole.z }, color);
        DrawDebugWireBox3D({ support.x, support.y + 0.45f, support.z }, { 0.7f, 0.9f, 0.7f }, color);
    }

    // 条件に該当する場合は、後続処理に必要な値を準備します。
    if (m_piece.startReturnCandidate.enabled && IsValidCell(m_piece.startReturnCandidate.cell.x, m_piece.startReturnCandidate.cell.z))
    {
        // startColor は 開始 色を保持し、DrawDebugWireBox3D に渡すときに使う。
        const XMFLOAT4 startColor = (m_selectedGridObjectKind == GridObjectKind::StartReturn)
            ? XMFLOAT4{ 0.95f, 0.95f, 0.40f, 1.0f }
            : XMFLOAT4{ 0.90f, 0.25f, 0.85f, 1.0f };
        // center は GetCellWorldPosition から取得した 中心。DrawDebugWireBox3D に渡すときに使う。
        const XMFLOAT3 center = GetCellWorldPosition(
            m_piece.startReturnCandidate.cell.x,
            m_piece.startReturnCandidate.cell.z);
        DrawDebugWireBox3D({ center.x, center.y + 0.4f, center.z }, { 0.72f, 0.72f, 0.72f }, startColor);
        Geometory::AddLine({ center.x - 0.5f, center.y + 0.1f, center.z }, { center.x + 0.5f, center.y + 0.1f, center.z }, startColor);
        Geometory::AddLine({ center.x, center.y + 0.1f, center.z - 0.5f }, { center.x, center.y + 0.1f, center.z + 0.5f }, startColor);
    }

    // 条件 (m_piece.isSurface && m_piece.surfaceFacility.type != NarakuPiece::SurfaceFacility など を確認する。
    if (m_piece.isSurface && m_piece.surfaceFacility.type != NarakuPiece::SurfaceFacilityType::None &&
        IsValidCell(m_piece.surfaceFacility.cell.x, m_piece.surfaceFacility.cell.z) &&
        IsValidCell(m_piece.surfaceFacility.cell.x + 1, m_piece.surfaceFacility.cell.z + 1))
    {
        // first は GetCellWorldPosition から取得した 先頭。後続の計算や参照に使う。
        const XMFLOAT3 first = GetCellWorldPosition(m_piece.surfaceFacility.cell.x, m_piece.surfaceFacility.cell.z);
        // last は GetCellWorldPosition から取得した 末尾。後続の計算や参照に使う。
        const XMFLOAT3 last = GetCellWorldPosition(m_piece.surfaceFacility.cell.x + 1, m_piece.surfaceFacility.cell.z + 1);
        // center は 中心を保持し、DrawDebugWireBox3D に渡すときに使う。
        const XMFLOAT3 center = { (first.x + last.x) * 0.5f, std::max(first.y, last.y), (first.z + last.z) * 0.5f };
        // color は 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 color = m_piece.surfaceFacility.type == NarakuPiece::SurfaceFacilityType::AbyssEntrance
            ? XMFLOAT4{ 0.75f, 0.25f, 0.95f, 1.0f } : XMFLOAT4{ 0.25f, 0.95f, 0.55f, 1.0f };

        // 施設モデルの取得（環境モデルカタログから探索、または直接静的ロード）
        Model* facilityModel = nullptr;
        // placementAnchor は placementAnchorを保持し、XMMatrixTranslation に渡すときに使う。
        XMFLOAT3 placementAnchor = {};

        // m_environmentModelsの要素数分を順に処理する。各回で facility モデルを更新する。placement アンカーを更新する。
        for (const auto& asset : m_environmentModels)
        {
            if (asset.model != nullptr && (asset.path == m_piece.surfaceFacility.modelPath || asset.id == m_piece.surfaceFacility.modelPath))
            {
                facilityModel = asset.model;
                placementAnchor = asset.previewAnchor;
                break;
            }
        }

        // 条件 (facilityModel == nullptr && !m_piece.surfaceFacility.modelPath.empty()) を確認する。
        if (facilityModel == nullptr && !m_piece.surfaceFacility.modelPath.empty())
        {
            // resolvedWide は ResolvePieceHierarchyPath から取得した resolvedWide。後続処理を続けられるか判定するために使う。
            const std::wstring resolvedWide = ResolvePieceHierarchyPath(Utf8ToWide(m_piece.surfaceFacility.modelPath));
            // attributes は attributesを保持し、条件を満たすか判定するために使う。
            WIN32_FILE_ATTRIBUTE_DATA attributes = {};
            // writeTime は write 時間を保持し、条件を満たすか判定するために使う。
            unsigned long long writeTime = 0;

            if (::GetFileAttributesExW(resolvedWide.c_str(), GetFileExInfoStandard, &attributes))
            {
                writeTime = (static_cast<unsigned long long>(attributes.ftLastWriteTime.dwHighDateTime) << 32u) |
                    static_cast<unsigned long long>(attributes.ftLastWriteTime.dwLowDateTime);
            }

            if (m_surfaceFacilityPreviewPath != m_piece.surfaceFacility.modelPath ||
                m_surfaceFacilityPreviewWriteTime != writeTime)
            {
                ReleaseSurfaceFacilityPreviewModel();
                m_surfaceFacilityPreviewPath = m_piece.surfaceFacility.modelPath;
                m_surfaceFacilityPreviewWriteTime = writeTime;
                // resolved は WideToUtf8 から取得した resolved。後続処理を続けられるか判定するために使う。
                const std::string resolved = WideToUtf8(resolvedWide);
                m_surfaceFacilityPreviewModel = new Model();

                if (!m_surfaceFacilityPreviewModel->LoadStatic(resolved.c_str(), 1.0f, Model::ZFlip))
                {
                    SAFE_DELETE(m_surfaceFacilityPreviewModel);
                }
                else
                {
                    // minVal は 最小 Valを作業値として保持し、処理中に更新する。
                    XMFLOAT3 minVal = { FLT_MAX, FLT_MAX, FLT_MAX };
                    // maxVal は 最大 Valを作業値として保持し、処理中に更新する。
                    XMFLOAT3 maxVal = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
                    // hasV は hasVのフラグ。条件分岐の切り替えに使う。
                    bool hasV = false;

                    // mIdxがm_surfaceFacilityPreviewModel->GetMeshNum()未満の範囲を順に処理する。各回で hasVを更新する。minVal.xを更新する。
                    // mIdx は mIdxを現在の反復位置として保持し、その回で処理する要素の指定に使う。
                    for (unsigned int mIdx = 0; mIdx < m_surfaceFacilityPreviewModel->GetMeshNum(); ++mIdx)
                    {
                        // m は GetMesh から取得した m。後続処理を続けられるか判定するために使う。
                        const Model::Mesh* m = m_surfaceFacilityPreviewModel->GetMesh(mIdx);

                        if (!m) continue;
                        // m->verticesの要素数分を順に処理する。各回で hasVを更新する。minVal.xを更新する。
                        for (const auto& v : m->vertices)
                        {
                            hasV = true;
                            minVal.x = std::min(minVal.x, v.pos.x);
                            minVal.y = std::min(minVal.y, v.pos.y);
                            minVal.z = std::min(minVal.z, v.pos.z);
                            maxVal.x = std::max(maxVal.x, v.pos.x);
                            maxVal.y = std::max(maxVal.y, v.pos.y);
                            maxVal.z = std::max(maxVal.z, v.pos.z);
                        }
                    }

                    if (hasV)
                    {
                        m_surfaceFacilityPreviewAnchor = { (minVal.x + maxVal.x) * 0.5f, minVal.y, (minVal.z + maxVal.z) * 0.5f };
                    }
                }
            }

            facilityModel = m_surfaceFacilityPreviewModel;
            placementAnchor = m_surfaceFacilityPreviewAnchor;
        }

        // 施設モデルの描画（位置補正・拡大率・Y回転を反映）
        if (facilityModel != nullptr)
        {
            // cosPitch は cos から取得した cos 上下角。後続の計算や参照に使う。
            const float cosPitch = std::cos(m_cameraPitch);
            // eye は eyeを保持し、SetCameraPos に渡すときに使う。
            const XMFLOAT3 eye =
            {
                m_cameraTarget.x + std::sin(m_cameraYaw) * cosPitch * m_cameraDistance,
                m_cameraTarget.y + std::sin(m_cameraPitch) * m_cameraDistance,
                m_cameraTarget.z + std::cos(m_cameraYaw) * cosPitch * m_cameraDistance
            };

            // posXを用意する。
            // posX は 位置 X座標を保持し、XMMatrixTranslation に渡すときに使う。
            const float posX = center.x + m_piece.surfaceFacility.offsetX;
            // posY は 位置 Y座標を保持し、XMMatrixTranslation に渡すときに使う。
            const float posY = center.y + m_piece.surfaceFacility.offsetY;
            // posZ は 位置 Z座標を保持し、XMMatrixTranslation に渡すときに使う。
            const float posZ = center.z + m_piece.surfaceFacility.offsetZ;

            // wvp[3]を用意する。
            // wvp は wvpを保持し、XMStoreFloat4x4 に渡すときに使う。
            XMFLOAT4X4 wvp[3] = {};
            XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(
                XMMatrixTranslation(-placementAnchor.x, -placementAnchor.y, -placementAnchor.z) *
                XMMatrixScaling(m_piece.surfaceFacility.scaleX, m_piece.surfaceFacility.scaleY, m_piece.surfaceFacility.scaleZ) *
                XMMatrixRotationY(DirectX::XM_PIDIV2 * static_cast<float>(m_piece.surfaceFacility.rotationQuarterTurns)) *
                XMMatrixTranslation(posX, posY, posZ)));
            XMStoreFloat4x4(&wvp[1], XMMatrixTranspose(XMLoadFloat4x4(&m_viewMatrix)));
            XMStoreFloat4x4(&wvp[2], XMMatrixTranspose(XMLoadFloat4x4(&m_projectionMatrix)));
            ShaderList::SetWVP(wvp);
            ShaderList::SetCameraPos(eye);
            facilityModel->SetVertexShader(ShaderList::GetVS(ShaderList::VS_WORLD));
            facilityModel->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

            // meshIndexがfacilityModel->GetMeshNum()未満の範囲を順に処理する。各回で マテリアルを設定する。描画を処理する。
            for (unsigned int meshIndex = 0; meshIndex < facilityModel->GetMeshNum(); ++meshIndex)
            {
                // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
                const Model::Mesh* mesh = facilityModel->GetMesh(meshIndex);

                if (mesh == nullptr) continue;
                // sourceMaterial は GetMaterial から取得した 元 マテリアル。後続処理を続けられるか判定するために使う。
                const Model::Material* sourceMaterial = facilityModel->GetMaterial(mesh->materialID);

                if (sourceMaterial != nullptr)
                {
                    // material は マテリアルを保持し、SetMaterial に渡すときに使う。
                    Model::Material material = *sourceMaterial;
                    ShaderList::SetMaterial(material);
                }

                facilityModel->Draw(static_cast<int>(meshIndex));
            }
        }

        // 施設範囲枠の描画
        DrawDebugWireBox3D({ center.x, center.y + 0.4f, center.z },
            { m_piece.cellSize * 2.0f, 0.8f, m_piece.cellSize * 2.0f }, color);

        // 施設正面を示す矢印の描画
        XMFLOAT3 dir = { 0.0f, 0.0f, 1.0f }; // デフォルトSouth
        if (m_piece.surfaceFacility.facing == NarakuPiece::Direction::North) dir = { 0.0f, 0.0f, -1.0f };
        else if (m_piece.surfaceFacility.facing == NarakuPiece::Direction::South) dir = { 0.0f, 0.0f, 1.0f };
        else if (m_piece.surfaceFacility.facing == NarakuPiece::Direction::East) dir = { 1.0f, 0.0f, 0.0f };
        else if (m_piece.surfaceFacility.facing == NarakuPiece::Direction::West) dir = { -1.0f, 0.0f, 0.0f };

        // arrowYを用意する。
        // arrowY は arrow Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float arrowY = center.y + 0.15f;
        // arrowStart は arrow 開始を保持し、AddLine に渡すときに使う。
        const XMFLOAT3 arrowStart = { center.x, arrowY, center.z };
        // arrowLength は arrow 長さを保持し、処理対象の数や範囲を決めるために使う。
        const float arrowLength = m_piece.cellSize * 1.6f;
        // arrowEnd は arrow 終了を保持し、AddLine に渡すときに使う。
        const XMFLOAT3 arrowEnd = { center.x + dir.x * arrowLength, arrowY, center.z + dir.z * arrowLength };
        // arrowColor は arrow 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 arrowColor = { 1.0f, 0.85f, 0.15f, 1.0f };

        // 線を加える。
        Geometory::AddLine(arrowStart, arrowEnd, arrowColor);

        // sideを用意する。
        const XMFLOAT3 side = { -dir.z, 0.0f, dir.x };
        // headLength は head 長さを保持し、処理対象の数や範囲を決めるために使う。
        const float headLength = 0.45f;
        // headWidth は head 幅を保持し、関連する処理で状態や値を参照するために使う。
        const float headWidth = 0.25f;
        // headLeft は headLeftを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 headLeft = {
            arrowEnd.x - dir.x * headLength + side.x * headWidth,
            arrowY,
            arrowEnd.z - dir.z * headLength + side.z * headWidth
        };
        // headRight は headRightを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 headRight = {
            arrowEnd.x - dir.x * headLength - side.x * headWidth,
            arrowY,
            arrowEnd.z - dir.z * headLength - side.z * headWidth
        };
        Geometory::AddLine(arrowEnd, headLeft, arrowColor);
        Geometory::AddLine(arrowEnd, headRight, arrowColor);
    }

    // Base_Preview3_Dを描画する。
    DrawBasePreview3D();

    // 条件に該当する場合は、`IsValidCell` の処理を実行します。
    if (m_piece.layerTransition.ropePointEnabled &&
        IsValidCell(m_piece.layerTransition.ropePoint.x, m_piece.layerTransition.ropePoint.z))
    {
        // center は GetCellWorldPosition から取得した 中心。DrawDebugWireBox3D に渡すときに使う。
        const XMFLOAT3 center = GetCellWorldPosition(m_piece.layerTransition.ropePoint.x, m_piece.layerTransition.ropePoint.z);
        // color は 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 color = (m_selectedGridObjectKind == GridObjectKind::LayerRopePoint)
            ? XMFLOAT4{ 1.0f, 0.85f, 0.25f, 1.0f }
            : XMFLOAT4{ 0.95f, 0.65f, 0.15f, 1.0f };
        DrawDebugWireBox3D({ center.x, center.y + 0.55f, center.z }, { 0.65f, 1.10f, 0.65f }, color);
    }

    // 条件に該当する場合は、`IsValidCell` の処理を実行します。
    if (m_piece.layerTransition.loadPointEnabled &&
        IsValidCell(m_piece.layerTransition.loadPoint.x, m_piece.layerTransition.loadPoint.z))
    {
        // center は GetCellWorldPosition から取得した 中心。DrawDebugWireBox3D に渡すときに使う。
        const XMFLOAT3 center = GetCellWorldPosition(m_piece.layerTransition.loadPoint.x, m_piece.layerTransition.loadPoint.z);
        // color は 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 color = (m_selectedGridObjectKind == GridObjectKind::LayerLoadPoint)
            ? XMFLOAT4{ 0.35f, 0.95f, 1.0f, 1.0f }
            : XMFLOAT4{ 0.20f, 0.70f, 0.95f, 1.0f };
        DrawDebugWireBox3D({ center.x, center.y + 0.20f, center.z }, { 1.0f, 0.35f, 1.0f }, color);
    }

    // 条件に該当する場合は、`IsValidCell` の処理を実行します。
    if ((m_editMode == EditMode::GridObject || m_editMode == EditMode::EnvironmentObject) &&
        IsValidCell(m_hoverCellX, m_hoverCellZ))
    {
        // hoverColor は hover 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 hoverColor = { 1.0f, 1.0f, 1.0f, 0.95f };
        // p00 は GetVertexWorldPosition から取得した p00。raise に渡すときに使う。
        const XMFLOAT3 p00 = GetVertexWorldPosition(m_hoverCellX, m_hoverCellZ);
        // p10 は GetVertexWorldPosition から取得した p10。raise に渡すときに使う。
        const XMFLOAT3 p10 = GetVertexWorldPosition(m_hoverCellX + 1, m_hoverCellZ);
        // p01 は GetVertexWorldPosition から取得した p01。raise に渡すときに使う。
        const XMFLOAT3 p01 = GetVertexWorldPosition(m_hoverCellX, m_hoverCellZ + 1);
        // p11 は GetVertexWorldPosition から取得した p11。raise に渡すときに使う。
        const XMFLOAT3 p11 = GetVertexWorldPosition(m_hoverCellX + 1, m_hoverCellZ + 1);
        Geometory::AddLine(p00, p10, hoverColor);
        Geometory::AddLine(p10, p11, hoverColor);
        Geometory::AddLine(p11, p01, hoverColor);
        Geometory::AddLine(p01, p00, hoverColor);
    }

    // Environment_Objects3_Dを描画する。
    DrawEnvironmentObjects3D();
    Geometory::DrawLines();
}


// カメラの状態を進める。
void SceneNarakuPieceEditor::UpdateCamera()
{
    EDITOR_PROFILE_FUNCTION();
    ImGuiIO& io = ImGui::GetIO();
    // mouseInPreview は mouseInPreviewのフラグ。条件分岐の切り替えに使う。
    const bool mouseInPreview = IsMouseInsidePreviewImage();

    // 条件に該当する場合は、対応する編集処理を実行します。
    if ((!mouseInPreview && !m_previewImageHovered) ||
        (io.WantCaptureMouse && !m_previewImageHovered))
    {
        return;
    }

    // mouseDeltaを用意する。
    // mouseDelta は GetMouseDelta から取得した mouse 差分。後続の計算や参照に使う。
    const POINT mouseDelta = GetMouseDelta();
    // altPressed は altPressedのフラグ。条件分岐の切り替えに使う。
    const bool altPressed = IsEditorAltPressed(io);

    // 条件に該当する場合は、`m_cameraYaw` の状態を更新します。
    if (altPressed && IsMouseLeftPress())
    {
        m_cameraYaw += static_cast<float>(mouseDelta.x) * kCameraOrbitSpeed;
        // pitchSign は 上下角 Signを保持し、関連する処理で状態や値を参照するために使う。
        const float pitchSign = m_invertOrbitY ? -1.0f : 1.0f;
        m_cameraPitch += static_cast<float>(mouseDelta.y) * kCameraOrbitSpeed * pitchSign;
    }

    // カメラ Pitchを更新する。
    m_cameraPitch = ClampFloat(m_cameraPitch, kMinCameraPitch, kMaxCameraPitch);

    // 条件に該当する場合は、後続処理に必要な値を準備します。
    if (IsMouseMiddlePress())
    {
        // cosPitch は cos から取得した cos 上下角。XMVectorSet に渡すときに使う。
        const float cosPitch = std::cos(m_cameraPitch);
        // forward は XMVector3Normalize から取得した forward。XMVector3Cross に渡すときに使う。
        const XMVECTOR forward = XMVector3Normalize(XMVectorSet(
            -std::sin(m_cameraYaw) * cosPitch,
            -std::sin(m_cameraPitch),
            -std::cos(m_cameraYaw) * cosPitch,
            0.0f));
        // worldUp は XMVectorSet から取得した worldUp。XMVector3Cross に渡すときに使う。
        const XMVECTOR worldUp = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
        // right は XMVector3Normalize から取得した right。XMVector3Cross に渡すときに使う。
        const XMVECTOR right = XMVector3Normalize(XMVector3Cross(worldUp, forward));
        // cameraUp は XMVector3Normalize から取得した カメラ Up。XMStoreFloat3 に渡すときに使う。
        const XMVECTOR cameraUp = XMVector3Normalize(XMVector3Cross(forward, right));

        // right3を用意する。
        // right3 は right3を保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 right3 = {};
        // up3 は up3を保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 up3 = {};
        XMStoreFloat3(&right3, right);
        XMStoreFloat3(&up3, cameraUp);

        // panScaleを用意する。
        // panScale は pan 倍率を保持し、関連する処理で状態や値を参照するために使う。
        const float panScale = std::max(0.05f, m_cameraDistance * kCameraPanScaleFactor);
        // horizontalDelta は horizontal 差分を保持し、関連する処理で状態や値を参照するために使う。
        const float horizontalDelta = static_cast<float>(mouseDelta.x);
        // verticalDelta は vertical 差分を保持し、関連する処理で状態や値を参照するために使う。
        const float verticalDelta = static_cast<float>(mouseDelta.y);

        // m_cameraTarget.xを更新する。
        m_cameraTarget.x -= right3.x * horizontalDelta * panScale;
        m_cameraTarget.y -= right3.y * horizontalDelta * panScale;
        m_cameraTarget.z -= right3.z * horizontalDelta * panScale;

        // m_cameraTarget.xを更新する。
        m_cameraTarget.x += up3.x * verticalDelta * panScale;
        m_cameraTarget.y += up3.y * verticalDelta * panScale;
        m_cameraTarget.z += up3.z * verticalDelta * panScale;
    }

    // wheelDeltaを用意する。
    // wheelDelta は GetMouseWheelDelta から取得した wheel 差分。後続処理を続けられるか判定するために使う。
    const float wheelDelta = GetMouseWheelDelta();

    // 条件に該当する場合は、`m_cameraDistance` の状態を更新します。
    if (wheelDelta != 0.0f)
    {
        m_cameraDistance -= wheelDelta * std::max(1.0f, m_cameraDistance * 0.10f);
        m_cameraDistance = ClampFloat(m_cameraDistance, kMinCameraDistance, kMaxCameraDistance);
    }
}


// カメラ Matricesの状態を進める。
void SceneNarakuPieceEditor::UpdateCameraMatrices()
{
    EDITOR_PROFILE_FUNCTION();
    m_cameraPitch = ClampFloat(m_cameraPitch, kMinCameraPitch, kMaxCameraPitch);
    m_cameraDistance = ClampFloat(m_cameraDistance, kMinCameraDistance, kMaxCameraDistance);

    // cosPitchを用意する。
    // cosPitch は cos から取得した cos 上下角。後続の計算や参照に使う。
    const float cosPitch = std::cos(m_cameraPitch);
    // eyePos は eye 位置を保持し、XMVectorSet に渡すときに使う。
    const XMFLOAT3 eyePos =
    {
        m_cameraTarget.x + std::sin(m_cameraYaw) * cosPitch * m_cameraDistance,
        m_cameraTarget.y + std::sin(m_cameraPitch) * m_cameraDistance,
        m_cameraTarget.z + std::cos(m_cameraYaw) * cosPitch * m_cameraDistance
    };

    // eyeを用意する。
    // eye は XMVectorSet から取得した eye。XMMatrixLookAtLH に渡すときに使う。
    const XMVECTOR eye = XMVectorSet(eyePos.x, eyePos.y, eyePos.z, 1.0f);
    // target は XMVectorSet から取得した 対象。XMMatrixLookAtLH に渡すときに使う。
    const XMVECTOR target = XMVectorSet(m_cameraTarget.x, m_cameraTarget.y, m_cameraTarget.z, 1.0f);
    // up は XMVectorSet から取得した up。XMMatrixLookAtLH に渡すときに使う。
    const XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);

    // XMStoreFloat4x4を処理する。
    XMStoreFloat4x4(&m_viewMatrix, XMMatrixLookAtLH(eye, target, up));

    // viewport サイズを用意する。
    // viewportSize は GetPreviewViewportSize から取得した viewport サイズ。後続の計算や参照に使う。
    const XMFLOAT2 viewportSize = GetPreviewViewportSize();
    // aspect は aspectを保持し、XMMatrixPerspectiveFovLH に渡すときに使う。
    const float aspect = viewportSize.x / viewportSize.y;
    // projection は XMMatrixPerspectiveFovLH から取得した projection。XMStoreFloat4x4 に渡すときに使う。
    const XMMATRIX projection = XMMatrixPerspectiveFovLH(
        XMConvertToRadians(kCameraFovDegrees),
        aspect,
        kCameraNearPlane,
        kCameraFarPlane);
    XMStoreFloat4x4(&m_projectionMatrix, projection);
    XMStoreFloat4x4(&m_viewProjectionMatrix, XMLoadFloat4x4(&m_viewMatrix) * projection);
}

// カメラを初期状態に戻す。
void SceneNarakuPieceEditor::ResetCamera()
{
    EDITOR_PROFILE_FUNCTION();
    m_cameraTarget = { 0.0f, 0.0f, 0.0f };
    m_cameraYaw = kInitialCameraYaw;
    m_cameraPitch = kInitialCameraPitch;
    m_cameraDistance = kInitialCameraDistance;
}

// ProjectWorldToScreen の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::ProjectWorldToScreen(const XMFLOAT3& worldPos, XMFLOAT2& outScreen) const
{
    // clip は XMVector3TransformCoord から取得した clip。XMStoreFloat3 に渡すときに使う。
    const XMVECTOR clip = XMVector3TransformCoord(
        XMVectorSet(worldPos.x, worldPos.y, worldPos.z, 1.0f),
        XMLoadFloat4x4(&m_viewProjectionMatrix));

    // ndcを用意する。
    // ndc は ndcを保持し、条件を満たすか判定するために使う。
    XMFLOAT3 ndc = {};
    XMStoreFloat3(&ndc, clip);

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (ndc.z < 0.0f || ndc.z > 1.0f)
    {
        return false;
    }

    // viewport サイズを用意する。
    // viewportSize は GetPreviewViewportSize から取得した viewport サイズ。後続の計算や参照に使う。
    const XMFLOAT2 viewportSize = GetPreviewViewportSize();
    outScreen.x = (ndc.x * 0.5f + 0.5f) * viewportSize.x + m_previewImageTopLeft.x;
    outScreen.y = (-ndc.y * 0.5f + 0.5f) * viewportSize.y + m_previewImageTopLeft.y;
    return true;
}

// PickTerrainVertex の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::PickTerrainVertex(POINT mousePos, int& outX, int& outZ) const
{
    EDITOR_PROFILE_FUNCTION();
    // bestDistanceSquared は best 距離 Squaredを保持し、条件を満たすか判定するために使う。
    float bestDistanceSquared = kPickThresholdPx * kPickThresholdPx;
    // found は foundのフラグ。判定結果として呼び出し元に返す。
    bool found = false;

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

            // dxを用意する。
            const float dx = static_cast<float>(mousePos.x) - screen.x;
            const float dy = static_cast<float>(mousePos.y) - screen.y;
            // distanceSquared は 距離 Squaredを保持し、条件を満たすか判定するために使う。
            const float distanceSquared = dx * dx + dy * dy;

            // 条件に該当する場合は、最短距離の二乗値を更新します。
            if (distanceSquared < bestDistanceSquared)
            {
                bestDistanceSquared = distanceSquared;
                outX = x;
                outZ = z;
                found = true;
            }
        }
    }

    // foundを返す。
    return found;
}

// PickTerrainCell の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::PickTerrainCell(POINT mousePos, int& outX, int& outZ) const
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (m_piece.gridWidth < 2 || m_piece.gridDepth < 2)
    {
        return false;
    }

    // best 距離 Squaredを用意する。
    // bestDistanceSquared は best 距離 Squaredを保持し、条件を満たすか判定するために使う。
    float bestDistanceSquared = kCellPickThresholdPx * kCellPickThresholdPx;
    // found は foundのフラグ。判定結果として呼び出し元に返す。
    bool found = false;

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (int z = 0; z < m_piece.gridDepth - 1; ++z)
    {
        // 指定した範囲を順に走査し、対象要素を処理します。
        for (int x = 0; x < m_piece.gridWidth - 1; ++x)
        {
            // center は GetCellWorldPosition から取得した 中心。後続処理を続けられるか判定するために使う。
            const XMFLOAT3 center = GetCellWorldPosition(x, z);
            // screen は screenを保持し、条件を満たすか判定するために使う。
            XMFLOAT2 screen = {};

            // 条件に該当する場合は、その要素を処理対象から除外します。
            if (!ProjectWorldToScreen(center, screen))
            {
                continue;
            }

            // dxを用意する。
            const float dx = static_cast<float>(mousePos.x) - screen.x;
            const float dy = static_cast<float>(mousePos.y) - screen.y;
            // distanceSquared は 距離 Squaredを保持し、条件を満たすか判定するために使う。
            const float distanceSquared = dx * dx + dy * dy;

            // 条件に該当する場合は、最短距離の二乗値を更新します。
            if (distanceSquared < bestDistanceSquared)
            {
                bestDistanceSquared = distanceSquared;
                outX = x;
                outZ = z;
                found = true;
            }
        }
    }

    // foundを返す。
    return found;
}

// デバッグ Box3 Dを描画する。
void SceneNarakuPieceEditor::DrawDebugBox3D(const XMFLOAT3& pos, const XMFLOAT3& scale) const
{
    EDITOR_PROFILE_FUNCTION();
    // worldMatrix は worldMatrixを保持し、XMMatrixTranspose に渡すときに使う。
    const XMMATRIX worldMatrix = XMMatrixScaling(scale.x, scale.y, scale.z) * XMMatrixTranslation(pos.x, pos.y, pos.z);

    // ワールドを用意する。
    // world は worldを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 world = {};
    // view は ビューを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 view = {};
    // projection は projectionを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 projection = {};

    // XMStoreFloat4x4を処理する。
    XMStoreFloat4x4(&world, XMMatrixTranspose(worldMatrix));
    XMStoreFloat4x4(&view, XMMatrixTranspose(XMLoadFloat4x4(&m_viewMatrix)));
    XMStoreFloat4x4(&projection, XMMatrixTranspose(XMLoadFloat4x4(&m_projectionMatrix)));

    // ワールドを設定する。
    Geometory::SetWorld(world);
    Geometory::SetView(view);
    Geometory::SetProjection(projection);
    Geometory::DrawBox();
}

// デバッグ Wire Box3 Dを描画する。
void SceneNarakuPieceEditor::DrawDebugWireBox3D(const XMFLOAT3& pos, const XMFLOAT3& scale, const XMFLOAT4& color) const
{
    EDITOR_PROFILE_FUNCTION();
    // halfX は half X座標を保持し、関連する処理で状態や値を参照するために使う。
    const float halfX = scale.x * 0.5f;
    // halfY は half Y座標を保持し、関連する処理で状態や値を参照するために使う。
    const float halfY = scale.y * 0.5f;
    // halfZ は half Z座標を保持し、関連する処理で状態や値を参照するために使う。
    const float halfZ = scale.z * 0.5f;
    // corners は cornersを保持し、AddLine に渡すときに使う。
    const XMFLOAT3 corners[8] =
    {
        { pos.x - halfX, pos.y - halfY, pos.z - halfZ },
        { pos.x + halfX, pos.y - halfY, pos.z - halfZ },
        { pos.x - halfX, pos.y - halfY, pos.z + halfZ },
        { pos.x + halfX, pos.y - halfY, pos.z + halfZ },
        { pos.x - halfX, pos.y + halfY, pos.z - halfZ },
        { pos.x + halfX, pos.y + halfY, pos.z - halfZ },
        { pos.x - halfX, pos.y + halfY, pos.z + halfZ },
        { pos.x + halfX, pos.y + halfY, pos.z + halfZ },
    };
    const int edges[12][2] =
    {
        { 0, 1 }, { 1, 3 }, { 3, 2 }, { 2, 0 },
        { 4, 5 }, { 5, 7 }, { 7, 6 }, { 6, 4 },
        { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 },
    };

    // 対象コレクションの各要素を順に処理します。
    for (const auto& edge : edges)
    {
        Geometory::AddLine(corners[edge[0]], corners[edge[1]], color);
    }
}


