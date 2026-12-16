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

// Environment_Modelsのリソースを解放する。
void SceneNarakuPieceEditor::ReleaseEnvironmentModels()
{
    EDITOR_PROFILE_FUNCTION();

    // 対象コレクションの各要素を順に処理します。
    for (EnvironmentModelAsset& asset : m_environmentModels)
    {
        SAFE_DELETE(asset.thumbnailDepthStencil);
        SAFE_DELETE(asset.thumbnailRenderTarget);
        SAFE_DELETE(asset.model);
    }

    m_environmentModels.clear();
    m_selectedEnvironmentModelIndex = -1;
}

// Environment モデル 境界の状態を進める。
void SceneNarakuPieceEditor::UpdateEnvironmentModelBounds(EnvironmentModelAsset& asset)
{
    EDITOR_PROFILE_FUNCTION();
    asset.hasBounds = false;
    asset.boundsMin = { -0.5f, 0.0f, -0.5f };
    asset.boundsMax = { 0.5f, 1.0f, 0.5f };
    asset.previewAnchor = {};

    // 条件に該当する場合は、後続処理に必要な値を準備します。
    if (asset.model == nullptr) return;

    // 最小 値を用意する。
    // minValue は 最小 値を作業値として保持し、処理中に更新する。
    XMFLOAT3 minValue = { FLT_MAX, FLT_MAX, FLT_MAX };
    // maxValue は 最大 値を作業値として保持し、処理中に更新する。
    XMFLOAT3 maxValue = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
    // hasVertex は has 頂点のフラグ。条件分岐の切り替えに使う。
    bool hasVertex = false;

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (unsigned int meshIndex = 0; meshIndex < asset.model->GetMeshNum(); ++meshIndex)
    {
        // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
        const Model::Mesh* mesh = asset.model->GetMesh(meshIndex);

        // 条件に該当する場合は、`for` の処理を実行します。
        if (mesh == nullptr) continue;
        // 対象コレクションの各要素を順に処理します。
        for (const Model::Vertex& vertex : mesh->vertices)
        {
            minValue.x = std::min(minValue.x, vertex.pos.x);
            minValue.y = std::min(minValue.y, vertex.pos.y);
            minValue.z = std::min(minValue.z, vertex.pos.z);
            maxValue.x = std::max(maxValue.x, vertex.pos.x);
            maxValue.y = std::max(maxValue.y, vertex.pos.y);
            maxValue.z = std::max(maxValue.z, vertex.pos.z);
            hasVertex = true;
        }
    }

    // 条件に該当する場合は、`asset.boundsMin` の状態を更新します。
    if (!hasVertex) return;

    // asset.boundsMinを更新する。
    asset.boundsMin = minValue;
    asset.boundsMax = maxValue;
    asset.previewAnchor = {
        (minValue.x + maxValue.x) * 0.5f,
        minValue.y,
        (minValue.z + maxValue.z) * 0.5f };
    asset.hasBounds = true;
    asset.thumbnailDirty = true;
}

// EnsureEnvironmentModelThumbnail の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::EnsureEnvironmentModelThumbnail(EnvironmentModelAsset& asset, unsigned int size)
{
    EDITOR_PROFILE_FUNCTION();
    size = std::max(64U, size);

    // 条件に該当する場合は、現在の処理をここで終了します。
    if (asset.thumbnailRenderTarget != nullptr && asset.thumbnailDepthStencil != nullptr && asset.thumbnailSize == size)
    {
        return true;
    }

    // SAFE_DELETEを処理する。
    SAFE_DELETE(asset.thumbnailDepthStencil);
    SAFE_DELETE(asset.thumbnailRenderTarget);
    asset.thumbnailRenderTarget = new RenderTarget();

    // 条件に該当する場合は、不要になったリソースを解放します。
    if (FAILED(asset.thumbnailRenderTarget->Create(DXGI_FORMAT_R8G8B8A8_UNORM, size, size)))
    {
        SAFE_DELETE(asset.thumbnailRenderTarget);
        return false;
    }

    asset.thumbnailDepthStencil = new DepthStencil();

    // 条件に該当する場合は、不要になったリソースを解放します。
    if (FAILED(asset.thumbnailDepthStencil->Create(size, size, false)))
    {
        SAFE_DELETE(asset.thumbnailDepthStencil);
        SAFE_DELETE(asset.thumbnailRenderTarget);
        return false;
    }

    asset.thumbnailSize = size;
    asset.thumbnailDirty = true;
    return true;
}

// Environment モデル Thumbnailを描画する。
void SceneNarakuPieceEditor::RenderEnvironmentModelThumbnail(EnvironmentModelAsset& asset, unsigned int size)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、追加条件を確認して処理を絞り込みます。
    if (asset.model == nullptr || !EnsureEnvironmentModelThumbnail(asset, size)) return;
    // 条件に該当する場合は、対応する編集処理を実行します。
    if (!asset.thumbnailDirty && asset.thumbnailRenderTarget->GetResource() != nullptr) return;

    // * targets[1]を用意する。
    // targets は targetsを保持し、SetRenderTargets に渡すときに使う。
    RenderTarget* targets[1] = { asset.thumbnailRenderTarget };
    SetRenderTargets(1, targets, asset.thumbnailDepthStencil);
    // clearColor は clear 色を保持し、Clear に渡すときに使う。
    const float clearColor[4] = { 0.055f, 0.065f, 0.080f, 1.0f };
    asset.thumbnailRenderTarget->Clear(clearColor);
    asset.thumbnailDepthStencil->Clear();

    // モデル サイズを用意する。
    // modelSize は モデル サイズを保持し、処理対象の数や範囲を決めるために使う。
    const XMFLOAT3 modelSize = {
        std::max(0.001f, (asset.boundsMax.x - asset.boundsMin.x) * asset.defaultScale.x),
        std::max(0.001f, (asset.boundsMax.y - asset.boundsMin.y) * asset.defaultScale.y),
        std::max(0.001f, (asset.boundsMax.z - asset.boundsMin.z) * asset.defaultScale.z) };
    // extent は extentを保持し、XMMatrixPerspectiveFovLH に渡すときに使う。
    const float extent = std::max(0.25f, std::max(modelSize.x, std::max(modelSize.y, modelSize.z)));
    // eye は eyeを保持し、XMLoadFloat3 に渡すときに使う。
    const XMFLOAT3 eye = { extent * 1.45f, extent * 1.10f, -extent * 1.80f };
    // look は lookを保持し、XMLoadFloat3 に渡すときに使う。
    const XMFLOAT3 look = { 0.0f, modelSize.y * 0.45f, 0.0f };

    // wvp[3]を用意する。
    // wvp は wvpを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 wvp[3] = {};
    XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(
        XMMatrixTranslation(-asset.previewAnchor.x, -asset.previewAnchor.y, -asset.previewAnchor.z) *
        XMMatrixScaling(asset.defaultScale.x, asset.defaultScale.y, asset.defaultScale.z)));
    XMStoreFloat4x4(&wvp[1], XMMatrixTranspose(XMMatrixLookAtLH(
        XMLoadFloat3(&eye), XMLoadFloat3(&look), XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f))));
    XMStoreFloat4x4(&wvp[2], XMMatrixTranspose(XMMatrixPerspectiveFovLH(
        XMConvertToRadians(35.0f), 1.0f, 0.01f, std::max(100.0f, extent * 12.0f))));
    ShaderList::SetWVP(wvp);
    ShaderList::SetCameraPos(eye);
    asset.model->SetVertexShader(ShaderList::GetVS(ShaderList::VS_WORLD));
    asset.model->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (unsigned int meshIndex = 0; meshIndex < asset.model->GetMeshNum(); ++meshIndex)
    {
        // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
        const Model::Mesh* mesh = asset.model->GetMesh(meshIndex);

        // 条件に該当する場合は、対応する編集処理を実行します。
        if (mesh == nullptr) continue;
        // sourceMaterial は GetMaterial から取得した 元 マテリアル。後続処理を続けられるか判定するために使う。
        const Model::Material* sourceMaterial = asset.model->GetMaterial(mesh->materialID);

        // 条件に該当する場合は、対応する編集処理を実行します。
        if (sourceMaterial != nullptr)
        {
            // material は マテリアルを保持し、SetMaterial に渡すときに使う。
            Model::Material material = *sourceMaterial;
            material.ambient = { 0.72f, 0.72f, 0.72f, 1.0f };
            ShaderList::SetMaterial(material);
        }

        asset.model->Draw(static_cast<int>(meshIndex));
    }

    // * defaultTarget[1]を用意する。
    // defaultTarget は 既定 対象を保持し、SetRenderTargets に渡すときに使う。
    RenderTarget* defaultTarget[1] = { GetDefaultRTV() };
    SetRenderTargets(1, defaultTarget, GetDefaultDSV());
    asset.thumbnailDirty = false;
}

// Environment モデル Thumbnail テクスチャ IDを取得する。
void* SceneNarakuPieceEditor::GetEnvironmentModelThumbnailTextureId(int index, unsigned int size)
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (index < 0 || index >= static_cast<int>(m_environmentModels.size())) return nullptr;
    EnvironmentModelAsset& asset = m_environmentModels[static_cast<size_t>(index)];
    RenderEnvironmentModelThumbnail(asset, size);
    return asset.thumbnailRenderTarget != nullptr
        ? reinterpret_cast<void*>(asset.thumbnailRenderTarget->GetResource())
        : nullptr;
}

// EnsureEnvironmentModelPopupPreview の条件を判定して結果を返す。
bool SceneNarakuPieceEditor::EnsureEnvironmentModelPopupPreview(unsigned int size)
{
    EDITOR_PROFILE_FUNCTION();
    size = std::max(128U, size);

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (m_environmentModelPopupRenderTarget != nullptr &&
        m_environmentModelPopupDepthStencil != nullptr &&
        m_environmentModelPopupPreviewSize == size)
    {
        return true;
    }

    // SAFE_DELETEを処理する。
    SAFE_DELETE(m_environmentModelPopupDepthStencil);
    SAFE_DELETE(m_environmentModelPopupRenderTarget);
    m_environmentModelPopupRenderTarget = new RenderTarget();

    // 条件に該当する場合は、不要になったリソースを解放します。
    if (FAILED(m_environmentModelPopupRenderTarget->Create(DXGI_FORMAT_R8G8B8A8_UNORM, size, size)))
    {
        SAFE_DELETE(m_environmentModelPopupRenderTarget);
        return false;
    }

    m_environmentModelPopupDepthStencil = new DepthStencil();

    // 条件に該当する場合は、不要になったリソースを解放します。
    if (FAILED(m_environmentModelPopupDepthStencil->Create(size, size, false)))
    {
        SAFE_DELETE(m_environmentModelPopupDepthStencil);
        SAFE_DELETE(m_environmentModelPopupRenderTarget);
        return false;
    }

    m_environmentModelPopupPreviewSize = size;
    return true;
}

// Environment モデル Popup プレビューを描画する。
void SceneNarakuPieceEditor::RenderEnvironmentModelPopupPreview(unsigned int size)
{
    EDITOR_PROFILE_FUNCTION();
    // model は モデルを保持し、条件を満たすか判定するために使う。
    Model* model = nullptr;
    // boundsMin は 境界 最小を作業値として保持し、処理中に更新する。
    XMFLOAT3 boundsMin = m_environmentModelPopupBoundsMin;
    // boundsMax は 境界 最大を作業値として保持し、処理中に更新する。
    XMFLOAT3 boundsMax = m_environmentModelPopupBoundsMax;
    // anchor は anchorを保持し、XMMatrixTranslation に渡すときに使う。
    XMFLOAT3 anchor = m_environmentModelPopupPreviewAnchor;

    // 条件に該当する場合は、`model` の状態を更新します。
    if (m_environmentModelPopupIsNew)
    {
        model = m_environmentModelPopupPreviewModel;
    }
    // 先の条件に該当せず、この条件を満たす場合は、対応する編集処理を実行します。
    else if (m_selectedEnvironmentModelIndex >= 0 &&
        m_selectedEnvironmentModelIndex < static_cast<int>(m_environmentModels.size()))
    {
        const EnvironmentModelAsset& asset = m_environmentModels[m_selectedEnvironmentModelIndex];
        model = asset.model;
        boundsMin = asset.boundsMin;
        boundsMax = asset.boundsMax;
        anchor = asset.previewAnchor;
    }

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (model == nullptr || !EnsureEnvironmentModelPopupPreview(size)) return;

    // * targets[1]を用意する。
    // targets は targetsを保持し、SetRenderTargets に渡すときに使う。
    RenderTarget* targets[1] = { m_environmentModelPopupRenderTarget };
    SetRenderTargets(1, targets, m_environmentModelPopupDepthStencil);
    // clearColor は clear 色を保持し、Clear に渡すときに使う。
    const float clearColor[4] = { 0.055f, 0.065f, 0.080f, 1.0f };
    m_environmentModelPopupRenderTarget->Clear(clearColor);
    m_environmentModelPopupDepthStencil->Clear();

    // scaleを用意する。
    // scale は 倍率を保持し、XMMatrixScaling に渡すときに使う。
    const XMFLOAT3 scale = {
        std::max(0.01f, m_environmentModelScaleInput.x),
        std::max(0.01f, m_environmentModelScaleInput.y),
        std::max(0.01f, m_environmentModelScaleInput.z) };
    // modelSize は モデル サイズを保持し、処理対象の数や範囲を決めるために使う。
    const XMFLOAT3 modelSize = {
        std::max(0.001f, (boundsMax.x - boundsMin.x) * scale.x),
        std::max(0.001f, (boundsMax.y - boundsMin.y) * scale.y),
        std::max(0.001f, (boundsMax.z - boundsMin.z) * scale.z) };
    // colliderSize は collider サイズを保持し、DrawDebugWireBox3D に渡すときに使う。
    const XMFLOAT3 colliderSize = {
        std::max(0.01f, m_environmentModelColliderSizeInput.x),
        std::max(0.01f, m_environmentModelColliderSizeInput.y),
        std::max(0.01f, m_environmentModelColliderSizeInput.z) };
    const float colliderExtent = m_environmentModelColliderEnabledInput
        ? std::max(
            std::fabs(m_environmentModelColliderCenterInput.x) + colliderSize.x * 0.5f,
            std::max(
                std::fabs(m_environmentModelColliderCenterInput.y) + colliderSize.y * 0.5f,
                std::fabs(m_environmentModelColliderCenterInput.z) + colliderSize.z * 0.5f))
        : 0.0f;
    // cellSize は セル サイズを保持し、処理対象の数や範囲を決めるために使う。
    const float cellSize = std::max(0.1f, m_piece.cellSize);
    // extent は extentを保持し、XMMatrixPerspectiveFovLH に渡すときに使う。
    const float extent = std::max(
        cellSize * 2.25f,
        std::max(colliderExtent, std::max(modelSize.y, std::max(modelSize.x, modelSize.z))));
    // look は lookを保持し、XMLoadFloat3 に渡すときに使う。
    const XMFLOAT3 look = {
        m_environmentModelPopupCameraTargetOffset.x,
        modelSize.y * 0.35f + m_environmentModelPopupCameraTargetOffset.y,
        m_environmentModelPopupCameraTargetOffset.z };
    // cameraDistance は カメラ 距離を保持し、関連する処理で状態や値を参照するために使う。
    const float cameraDistance = extent * m_environmentModelPopupCameraZoom;
    // cosPitch は cos から取得した cos 上下角。後続の計算や参照に使う。
    const float cosPitch = std::cos(m_environmentModelPopupCameraPitch);
    // eye は eyeを保持し、XMLoadFloat3 に渡すときに使う。
    const XMFLOAT3 eye = {
        look.x + std::sin(m_environmentModelPopupCameraYaw) * cosPitch * cameraDistance,
        look.y + std::sin(m_environmentModelPopupCameraPitch) * cameraDistance,
        look.z + std::cos(m_environmentModelPopupCameraYaw) * cosPitch * cameraDistance };
    // view は XMMatrixLookAtLH から取得した ビュー。XMMatrixTranspose に渡すときに使う。
    const XMMATRIX view = XMMatrixLookAtLH(
        XMLoadFloat3(&eye), XMLoadFloat3(&look), XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
    // projection は XMMatrixPerspectiveFovLH から取得した projection。XMMatrixTranspose に渡すときに使う。
    const XMMATRIX projection = XMMatrixPerspectiveFovLH(
        XMConvertToRadians(35.0f), 1.0f, 0.01f, std::max(100.0f, extent * 12.0f));

    // wvp[3]を用意する。
    // wvp は wvpを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 wvp[3] = {};
    XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(XMMatrixIdentity()));
    XMStoreFloat4x4(&wvp[1], XMMatrixTranspose(view));
    XMStoreFloat4x4(&wvp[2], XMMatrixTranspose(projection));
    ShaderList::SetWVP(wvp);
    // gridExtent は gridExtentを保持し、AddLine に渡すときに使う。
    const float gridExtent = cellSize * 2.0f;

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (int line = -2; line <= 2; ++line)
    {
        // offset は オフセットを保持し、AddLine に渡すときに使う。
        const float offset = static_cast<float>(line) * cellSize;
        // color は 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 color = line == 0
            ? XMFLOAT4{ 0.45f, 0.65f, 0.85f, 1.0f }
            : XMFLOAT4{ 0.30f, 0.34f, 0.40f, 1.0f };
        Geometory::AddLine({ offset, 0.0f, -gridExtent }, { offset, 0.0f, gridExtent }, color);
        Geometory::AddLine({ -gridExtent, 0.0f, offset }, { gridExtent, 0.0f, offset }, color);
    }

    Geometory::DrawLines();

    // XMStoreFloat4x4を処理する。
    XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(
        XMMatrixTranslation(-anchor.x, -anchor.y, -anchor.z) *
        XMMatrixScaling(scale.x, scale.y, scale.z)));
    ShaderList::SetWVP(wvp);
    ShaderList::SetCameraPos(eye);
    model->SetVertexShader(ShaderList::GetVS(ShaderList::VS_WORLD));
    model->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (unsigned int meshIndex = 0; meshIndex < model->GetMeshNum(); ++meshIndex)
    {
        // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
        const Model::Mesh* mesh = model->GetMesh(meshIndex);

        // 条件に該当する場合は、対応する編集処理を実行します。
        if (mesh == nullptr) continue;
        // sourceMaterial は GetMaterial から取得した 元 マテリアル。後続処理を続けられるか判定するために使う。
        const Model::Material* sourceMaterial = model->GetMaterial(mesh->materialID);

        // 条件に該当する場合は、対応する編集処理を実行します。
        if (sourceMaterial != nullptr)
        {
            // material は マテリアルを保持し、SetMaterial に渡すときに使う。
            Model::Material material = *sourceMaterial;
            material.ambient = { 0.72f, 0.72f, 0.72f, 1.0f };
            ShaderList::SetMaterial(material);
        }

        model->Draw(static_cast<int>(meshIndex));
    }

    // 条件 (m_environmentModelColliderEnabledInput) を確認する。
    if (m_environmentModelColliderEnabledInput)
    {
        XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(XMMatrixIdentity()));
        ShaderList::SetWVP(wvp);
        DrawDebugWireBox3D(
            m_environmentModelColliderCenterInput,
            colliderSize,
            { 0.25f, 1.0f, 0.35f, 1.0f });
        Geometory::DrawLines();
    }

    // * defaultTarget[1]を用意する。
    // defaultTarget は 既定 対象を保持し、SetRenderTargets に渡すときに使う。
    RenderTarget* defaultTarget[1] = { GetDefaultRTV() };
    SetRenderTargets(1, defaultTarget, GetDefaultDSV());
}

// Environment モデル Popup プレビュー テクスチャ IDを取得する。
void* SceneNarakuPieceEditor::GetEnvironmentModelPopupPreviewTextureId(unsigned int size)
{
    EDITOR_PROFILE_FUNCTION();
    RenderEnvironmentModelPopupPreview(size);
    return m_environmentModelPopupRenderTarget != nullptr
        ? reinterpret_cast<void*>(m_environmentModelPopupRenderTarget->GetResource())
        : nullptr;
}

// Environment モデル Popup プレビューのリソースを解放する。
void SceneNarakuPieceEditor::ReleaseEnvironmentModelPopupPreview()
{
    EDITOR_PROFILE_FUNCTION();
    SAFE_DELETE(m_environmentModelPopupPreviewModel);
    SAFE_DELETE(m_environmentModelPopupDepthStencil);
    SAFE_DELETE(m_environmentModelPopupRenderTarget);
    m_environmentModelPopupPreviewSize = 0;
    m_environmentModelPopupBoundsMin = { -0.5f, 0.0f, -0.5f };
    m_environmentModelPopupBoundsMax = { 0.5f, 1.0f, 0.5f };
    m_environmentModelPopupPreviewAnchor = {};
}

// Environment モデル Catalogを読み込む。
void SceneNarakuPieceEditor::LoadEnvironmentModelCatalog()
{
    EDITOR_PROFILE_FUNCTION();
    ReleaseEnvironmentModels();
    // catalogPath は ResolvePieceHierarchyPath から取得した catalog パス。後続の計算や参照に使う。
    const std::wstring catalogPath = ResolvePieceHierarchyPath(Utf8ToWide(kEnvironmentModelCatalogPath));
    std::ifstream input(catalogPath, std::ios::binary);

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!input)
    {
        SetMessage(u8"環境モデルは未登録です");
        return;
    }

    // 線を用意する。
    // line は lineを保持し、条件を満たすか判定するために使う。
    std::string line;

    // 継続条件を満たす間、対象処理を繰り返します。
    while (std::getline(input, line))
    {
        // 条件に該当する場合は、後続処理に必要な値を準備します。
        if (line.empty() || line[0] == '#') continue;
        std::istringstream row(line);
        // asset は assetを保持し、条件を満たすか判定するために使う。
        EnvironmentModelAsset asset;

        // 条件に該当する場合は、対応する編集処理を実行します。
        if (!(row >> std::quoted(asset.id) >> std::quoted(asset.name) >> std::quoted(asset.path)
            >> asset.defaultScale.x >> asset.defaultScale.y >> asset.defaultScale.z))
        {
            continue;
        }

        // colliderEnabled は collider 有効を作業値として保持し、処理中に更新する。
        int colliderEnabled = 0;

        if (row >> asset.footprintX >> asset.footprintZ >> colliderEnabled
            >> asset.colliderCenter.x >> asset.colliderCenter.y >> asset.colliderCenter.z
            >> asset.colliderSize.x >> asset.colliderSize.y >> asset.colliderSize.z)
        {
            asset.footprintX = std::max(1, asset.footprintX);
            asset.footprintZ = std::max(1, asset.footprintZ);
            asset.colliderEnabled = colliderEnabled != 0;
        }

        // modelPath は ResolvePieceHierarchyPath から取得した モデル パス。WideToUtf8 に渡すときに使う。
        const std::wstring modelPath = ResolvePieceHierarchyPath(Utf8ToWide(asset.path));
        // modelPathUtf8 は WideToUtf8 から取得した モデル パス Utf8。後続処理を続けられるか判定するために使う。
        const std::string modelPathUtf8 = WideToUtf8(modelPath);
        asset.model = new Model();

        // 条件に該当する場合は、不要になったリソースを解放します。
        if (!asset.model->LoadStatic(modelPathUtf8.c_str(), 1.0f, Model::ZFlip))
        {
            SAFE_DELETE(asset.model);
            continue;
        }

        UpdateEnvironmentModelBounds(asset);
        m_environmentModels.push_back(asset);
    }

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (!m_environmentModels.empty()) m_selectedEnvironmentModelIndex = 0;
}

// Environment モデル Catalogを保存する。
bool SceneNarakuPieceEditor::SaveEnvironmentModelCatalog()
{
    EDITOR_PROFILE_FUNCTION();
    // catalogPath は ResolvePieceHierarchyPath から取得した catalog パス。後続処理を続けられるか判定するために使う。
    const std::wstring catalogPath = ResolvePieceHierarchyPath(Utf8ToWide(kEnvironmentModelCatalogPath));

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!EnsureDirectoryExists(GetDirectoryPart(catalogPath)))
    {
        SetMessage(u8"環境モデル登録簿の保存先を作成できませんでした");
        return false;
    }

    // output は outputを保持し、条件を満たすか判定するために使う。
    std::ofstream output(catalogPath, std::ios::binary | std::ios::trunc);

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!output)
    {
        SetMessage(u8"環境モデル登録簿を保存できませんでした");
        return false;
    }

    output << "# id name path scaleX scaleY scaleZ footprintX footprintZ colliderEnabled colliderCenterX colliderCenterY colliderCenterZ colliderSizeX colliderSizeY colliderSizeZ\n";

    // 対象コレクションの各要素を順に処理します。
    for (const EnvironmentModelAsset& asset : m_environmentModels)
    {
        output << std::quoted(asset.id) << ' '
            << std::quoted(asset.name) << ' '
            << std::quoted(asset.path) << ' '
            << asset.defaultScale.x << ' '
            << asset.defaultScale.y << ' '
            << asset.defaultScale.z << ' '
            << asset.footprintX << ' '
            << asset.footprintZ << ' '
            << (asset.colliderEnabled ? 1 : 0) << ' '
            << asset.colliderCenter.x << ' '
            << asset.colliderCenter.y << ' '
            << asset.colliderCenter.z << ' '
            << asset.colliderSize.x << ' '
            << asset.colliderSize.y << ' '
            << asset.colliderSize.z << '\n';
    }

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!output.good())
    {
        SetMessage(u8"環境モデル登録簿を書き込めませんでした");
        return false;
    }

    return true;
}

// Environment モデル インデックス By IDを検索する。
int SceneNarakuPieceEditor::FindEnvironmentModelIndexById(const std::string& modelId) const
{
    EDITOR_PROFILE_FUNCTION();

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (size_t index = 0; index < m_environmentModels.size(); ++index)
    {
        // 条件に該当する場合は、対応する編集処理を実行します。
        if (m_environmentModels[index].id == modelId) return static_cast<int>(index);
    }

    return -1;
}

// Environment オブジェクト インデックス By セルを検索する。
int SceneNarakuPieceEditor::FindEnvironmentObjectIndexByCell(int cellX, int cellZ) const
{
    EDITOR_PROFILE_FUNCTION();

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (size_t index = 0; index < m_piece.environmentObjects.size(); ++index)
    {
        const NarakuPiece::EnvironmentObjectData& object = m_piece.environmentObjects[index];

        if (object.floorLayerId != GetActiveFloorLayerId()) continue;
        // assetIndex は asset インデックスを保持し、配列や一覧の参照位置を指定する。
        const int assetIndex = FindEnvironmentModelIndexById(object.modelId);
        // footprintX は footprint X座標を保持し、条件を満たすか判定するために使う。
        int footprintX = 1;
        // footprintZ は footprint Z座標を保持し、条件を満たすか判定するために使う。
        int footprintZ = 1;

        if (assetIndex >= 0)
        {
            footprintX = m_environmentModels[assetIndex].footprintX;
            footprintZ = m_environmentModels[assetIndex].footprintZ;

            if ((object.rotationQuarterTurns & 1) != 0) std::swap(footprintX, footprintZ);
        }

        if (cellX >= object.cell.x && cellX < object.cell.x + footprintX &&
            cellZ >= object.cell.z && cellZ < object.cell.z + footprintZ)
            return static_cast<int>(index);
    }

    return -1;
}

// Environment オブジェクト Atが存在するか判定する。
bool SceneNarakuPieceEditor::HasEnvironmentObjectAt(int cellX, int cellZ) const
{
    EDITOR_PROFILE_FUNCTION();
    return FindEnvironmentObjectIndexByCell(cellX, cellZ) >= 0;
}

// Place Environment オブジェクトが可能か判定する。
bool SceneNarakuPieceEditor::CanPlaceEnvironmentObject(int cellX, int cellZ, std::string& outMessage) const
{
    EDITOR_PROFILE_FUNCTION();

    if (m_selectedEnvironmentModelIndex < 0 ||
        m_selectedEnvironmentModelIndex >= static_cast<int>(m_environmentModels.size()))
    {
        outMessage = u8"Assetsから配置するモデルを選択してください";
        return false;
    }

    const EnvironmentModelAsset& asset = m_environmentModels[m_selectedEnvironmentModelIndex];
    // object は オブジェクトを保持し、処理結果として呼び出し元へ返す。
    NarakuPiece::EnvironmentObjectData object;
    object.modelId = asset.id;
    object.cell = { cellX, cellZ };
    object.scaleX = asset.defaultScale.x;
    object.scaleY = asset.defaultScale.y;
    object.scaleZ = asset.defaultScale.z;
    object.floorLayerId = GetActiveFloorLayerId();
    return CanPlaceEnvironmentObjectData(object, -1, outMessage);
}

// Place Environment オブジェクト データが可能か判定する。
bool SceneNarakuPieceEditor::CanPlaceEnvironmentObjectData(
    const NarakuPiece::EnvironmentObjectData& object,
    int ignoredObjectIndex,
    std::string& outMessage) const
{
    // assetIndex は asset インデックスを保持し、配列や一覧の参照位置を指定する。
    const int assetIndex = FindEnvironmentModelIndexById(object.modelId);

    if (assetIndex < 0)
    {
        outMessage = u8"登録されていない環境モデルです";
        return false;
    }

    const EnvironmentModelAsset& asset = m_environmentModels[assetIndex];
    // footprintX は footprint X座標を保持し、swap に渡すときに使う。
    int footprintX = asset.footprintX;
    // footprintZ は footprint Z座標を保持し、swap に渡すときに使う。
    int footprintZ = asset.footprintZ;

    if ((object.rotationQuarterTurns & 1) != 0) std::swap(footprintX, footprintZ);

    // zがobject.cell.z + footprintZ未満の範囲を順に処理する。各回で outMessageを更新する。otherFootprintXを更新する。
    // z は Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int z = object.cell.z; z < object.cell.z + footprintZ; ++z)
    {
        // xがobject.cell.x + footprintX未満の範囲を順に処理する。各回で outMessageを更新する。otherFootprintXを更新する。
        // x は X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int x = object.cell.x; x < object.cell.x + footprintX; ++x)
        {
            // cell は GetCellData から取得した セル。後続処理を続けられるか判定するために使う。
            const NarakuPiece::CellData* cell = GetCellData(x, z);

            if (cell == nullptr || cell->deleted)
            {
                outMessage = u8"占有範囲に削除セルまたは範囲外セルがあります";
                return false;
            }

            // occupiedByOther は occupiedByOtherのフラグ。条件分岐の切り替えに使う。
            bool occupiedByOther = false;

            // m_piece.environmentObjectsの要素数分を順に処理する。各回で otherFootprintXを更新する。otherFootprintZを更新する。
            // otherIndex は other インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (size_t otherIndex = 0; otherIndex < m_piece.environmentObjects.size(); ++otherIndex)
            {
                if (static_cast<int>(otherIndex) == ignoredObjectIndex) continue;
                const NarakuPiece::EnvironmentObjectData& other = m_piece.environmentObjects[otherIndex];

                if (other.floorLayerId != object.floorLayerId) continue;
                // otherAssetIndex は other Asset インデックスを保持し、配列や一覧の参照位置を指定する。
                const int otherAssetIndex = FindEnvironmentModelIndexById(other.modelId);
                // otherFootprintX は other Footprint X座標を保持し、条件を満たすか判定するために使う。
                int otherFootprintX = 1;
                // otherFootprintZ は other Footprint Z座標を保持し、条件を満たすか判定するために使う。
                int otherFootprintZ = 1;

                if (otherAssetIndex >= 0)
                {
                    otherFootprintX = m_environmentModels[otherAssetIndex].footprintX;
                    otherFootprintZ = m_environmentModels[otherAssetIndex].footprintZ;

                    if ((other.rotationQuarterTurns & 1) != 0) std::swap(otherFootprintX, otherFootprintZ);
                }

                if (x >= other.cell.x && x < other.cell.x + otherFootprintX &&
                    z >= other.cell.z && z < other.cell.z + otherFootprintZ)
                {
                    occupiedByOther = true;
                    break;
                }
            }

            if (occupiedByOther)
            {
                outMessage = u8"占有セルが別の環境オブジェクトと重なります";
                return false;
            }

            if (FindFishingPointIndexByCell(x, z) >= 0 || IsFishingPointWaterCell(x, z))
            {
                outMessage = u8"占有範囲が釣り地点と重なります";
                return false;
            }

            if (FindMiningPointIndexByCell(x, z) >= 0 ||
                (m_piece.startReturnCandidate.enabled && m_piece.startReturnCandidate.cell.x == x && m_piece.startReturnCandidate.cell.z == z) ||
                (m_piece.layerTransition.loadPointEnabled && m_piece.layerTransition.loadPoint.x == x && m_piece.layerTransition.loadPoint.z == z))
            {
                outMessage = u8"占有範囲がロープ以外のゲームオブジェクトと重なります";
                return false;
            }
        }
    }

    // 条件 (!asset.colliderEnabled) を確認する。
    if (!asset.colliderEnabled) return true;
    // anchor は GetCellWorldPosition から取得した anchor。後続の計算や参照に使う。
    const XMFLOAT3 anchor = GetCellWorldPosition(object.cell.x, object.cell.z);
    // center は 中心を保持し、fabs に渡すときに使う。
    const XMFLOAT3 center = {
        anchor.x + static_cast<float>(footprintX - 1) * m_piece.cellSize * 0.5f + asset.colliderCenter.x * object.scaleX / asset.defaultScale.x,
        anchor.y + asset.colliderCenter.y * object.scaleY / asset.defaultScale.y,
        anchor.z + static_cast<float>(footprintZ - 1) * m_piece.cellSize * 0.5f + asset.colliderCenter.z * object.scaleZ / asset.defaultScale.z };
    // half は halfを保持し、条件を満たすか判定するために使う。
    const XMFLOAT3 half = {
        asset.colliderSize.x * object.scaleX / asset.defaultScale.x * 0.5f,
        asset.colliderSize.y * object.scaleY / asset.defaultScale.y * 0.5f,
        asset.colliderSize.z * object.scaleZ / asset.defaultScale.z * 0.5f };
    // m_piece.environmentObjectsの要素数分を順に処理する。各回で swapを処理する。outMessageを更新する。
    // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (size_t index = 0; index < m_piece.environmentObjects.size(); ++index)
    {
        if (static_cast<int>(index) == ignoredObjectIndex) continue;
        const NarakuPiece::EnvironmentObjectData& other = m_piece.environmentObjects[index];
        // otherAssetIndex は other Asset インデックスを保持し、配列や一覧の参照位置を指定する。
        const int otherAssetIndex = FindEnvironmentModelIndexById(other.modelId);

        if (otherAssetIndex < 0) continue;
        const EnvironmentModelAsset& otherAsset = m_environmentModels[otherAssetIndex];

        if (!otherAsset.colliderEnabled) continue;
        // otherFootprintX は other Footprint X座標を保持し、条件を満たすか判定するために使う。
        int otherFootprintX = otherAsset.footprintX;
        // otherFootprintZ は other Footprint Z座標を保持し、条件を満たすか判定するために使う。
        int otherFootprintZ = otherAsset.footprintZ;

        if ((other.rotationQuarterTurns & 1) != 0) std::swap(otherFootprintX, otherFootprintZ);
        // otherAnchor は GetCellWorldPosition から取得した otherAnchor。後続の計算や参照に使う。
        const XMFLOAT3 otherAnchor = GetCellWorldPosition(other.cell.x, other.cell.z);
        // otherCenter は other 中心を保持し、fabs に渡すときに使う。
        const XMFLOAT3 otherCenter = {
            otherAnchor.x + static_cast<float>(otherFootprintX - 1) * m_piece.cellSize * 0.5f + otherAsset.colliderCenter.x * other.scaleX / otherAsset.defaultScale.x,
            otherAnchor.y + otherAsset.colliderCenter.y * other.scaleY / otherAsset.defaultScale.y,
            otherAnchor.z + static_cast<float>(otherFootprintZ - 1) * m_piece.cellSize * 0.5f + otherAsset.colliderCenter.z * other.scaleZ / otherAsset.defaultScale.z };
        // otherHalf は otherHalfを保持し、条件を満たすか判定するために使う。
        const XMFLOAT3 otherHalf = {
            otherAsset.colliderSize.x * other.scaleX / otherAsset.defaultScale.x * 0.5f,
            otherAsset.colliderSize.y * other.scaleY / otherAsset.defaultScale.y * 0.5f,
            otherAsset.colliderSize.z * other.scaleZ / otherAsset.defaultScale.z * 0.5f };
        if (std::fabs(center.x - otherCenter.x) < half.x + otherHalf.x &&
            std::fabs(center.y - otherCenter.y) < half.y + otherHalf.y &&
            std::fabs(center.z - otherCenter.z) < half.z + otherHalf.z)
        {
            outMessage = u8"コライダーが別の環境オブジェクトと重なります";
            return false;
        }
    }

    return true;
}

// New Environment モデル Dialogを開く。
void SceneNarakuPieceEditor::OpenNewEnvironmentModelDialog()
{
    EDITOR_PROFILE_FUNCTION();
    // filePath は ファイル パスを保持し、NormalizePieceHierarchyPath に渡すときに使う。
    wchar_t filePath[MAX_PATH] = {};
    // dialog は dialogを保持し、条件を満たすか判定するために使う。
    OPENFILENAMEW dialog = {};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = GetPreviewHostWindow();
    dialog.lpstrFile = filePath;
    dialog.nMaxFile = MAX_PATH;
    dialog.lpstrFilter = L"3D Model Files\0*.fbx;*.obj;*.gltf;*.glb;*.pmx;*.pmd\0All Files\0*.*\0";
    dialog.nFilterIndex = 1;
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    // 条件に該当する場合は、後続処理に必要な値を準備します。
    if (!GetOpenFileNameW(&dialog)) return;

    // normalized パスを用意する。
    // normalizedPath は NormalizePieceHierarchyPath から取得した normalized パス。WideToUtf8 に渡すときに使う。
    const std::wstring normalizedPath = NormalizePieceHierarchyPath(filePath);
    // path は WideToUtf8 から取得した パス。snprintf に渡すときに使う。
    const std::string path = WideToUtf8(normalizedPath);
    // name は 名前を保持し、snprintf に渡すときに使う。
    std::string name = path;
    // slash は find_last_of から取得した slash。後続処理を続けられるか判定するために使う。
    const size_t slash = name.find_last_of('/');

    // 条件に該当する場合は、後続処理に必要な値を準備します。
    if (slash != std::string::npos) name = name.substr(slash + 1);
    // dot は find_last_of から取得した dot。後続処理を続けられるか判定するために使う。
    const size_t dot = name.find_last_of('.');

    // 条件に該当する場合は、`ReleaseEnvironmentModelPopupPreview` の処理を実行します。
    if (dot != std::string::npos) name.resize(dot);

    // Environment モデル Popup プレビューのリソースを解放する。
    ReleaseEnvironmentModelPopupPreview();
    // resolvedPath は WideToUtf8 から取得した resolved パス。後続処理を続けられるか判定するために使う。
    const std::string resolvedPath = WideToUtf8(ResolvePieceHierarchyPath(normalizedPath));
    m_environmentModelPopupPreviewModel = new Model();

    // 条件に該当する場合は、不要になったリソースを解放します。
    if (!m_environmentModelPopupPreviewModel->LoadStatic(resolvedPath.c_str(), 1.0f, Model::ZFlip))
    {
        SAFE_DELETE(m_environmentModelPopupPreviewModel);
    }
    else
    {
        // previewAsset は previewAssetを保持し、UpdateEnvironmentModelBounds に渡すときに使う。
        EnvironmentModelAsset previewAsset;
        previewAsset.model = m_environmentModelPopupPreviewModel;
        UpdateEnvironmentModelBounds(previewAsset);
        m_environmentModelPopupBoundsMin = previewAsset.boundsMin;
        m_environmentModelPopupBoundsMax = previewAsset.boundsMax;
        m_environmentModelPopupPreviewAnchor = previewAsset.previewAnchor;
    }

    // snprintfを処理する。
    std::snprintf(m_environmentModelNameInput.data(), m_environmentModelNameInput.size(), "%s", name.c_str());
    std::snprintf(m_environmentModelPathInput.data(), m_environmentModelPathInput.size(), "%s", path.c_str());
    m_environmentModelScaleInput = { 1.0f, 1.0f, 1.0f };
    m_environmentModelFootprintInput[0] = 1;
    m_environmentModelFootprintInput[1] = 1;
    m_environmentModelColliderEnabledInput = false;
    m_environmentModelColliderCenterInput = {};
    m_environmentModelColliderSizeInput = { 1.0f, 1.0f, 1.0f };
    ResetEnvironmentModelPopupCamera();
    m_environmentModelPopupIsNew = true;
    m_requestOpenEnvironmentModelPopup = true;
}

// Environment モデル Settingを開く。
void SceneNarakuPieceEditor::OpenEnvironmentModelSetting()
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (m_selectedEnvironmentModelIndex < 0 || m_selectedEnvironmentModelIndex >= static_cast<int>(m_environmentModels.size()))
    {
        SetMessage(u8"設定するモデルをAssetsから選択してください");
        return;
    }

    ReleaseEnvironmentModelPopupPreview();
    const EnvironmentModelAsset& asset = m_environmentModels[m_selectedEnvironmentModelIndex];
    std::snprintf(m_environmentModelNameInput.data(), m_environmentModelNameInput.size(), "%s", asset.name.c_str());
    std::snprintf(m_environmentModelPathInput.data(), m_environmentModelPathInput.size(), "%s", asset.path.c_str());
    m_environmentModelScaleInput = asset.defaultScale;
    m_environmentModelFootprintInput[0] = asset.footprintX;
    m_environmentModelFootprintInput[1] = asset.footprintZ;
    m_environmentModelColliderEnabledInput = asset.colliderEnabled;
    m_environmentModelColliderCenterInput = asset.colliderCenter;
    m_environmentModelColliderSizeInput = asset.colliderSize;
    ResetEnvironmentModelPopupCamera();
    m_environmentModelPopupIsNew = false;
    m_requestOpenEnvironmentModelPopup = true;
}

// Environment モデル Popup カメラを初期状態に戻す。
void SceneNarakuPieceEditor::ResetEnvironmentModelPopupCamera()
{
    m_environmentModelPopupCameraYaw = XMConvertToRadians(140.0f);
    m_environmentModelPopupCameraPitch = XMConvertToRadians(25.0f);
    m_environmentModelPopupCameraZoom = 2.60f;
    m_environmentModelPopupCameraTargetOffset = {};
}

// 選択済み Environment モデルを削除する。
void SceneNarakuPieceEditor::DeleteSelectedEnvironmentModel()
{
    EDITOR_PROFILE_FUNCTION();

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (m_selectedEnvironmentModelIndex < 0 || m_selectedEnvironmentModelIndex >= static_cast<int>(m_environmentModels.size()))
    {
        SetMessage(u8"削除するモデルをAssetsから選択してください");
        return;
    }

    // modelId は モデル IDを保持し、処理結果として呼び出し元へ返す。
    const std::string modelId = m_environmentModels[m_selectedEnvironmentModelIndex].id;
    // inUse は inUseのフラグ。条件分岐の切り替えに使う。
    const bool inUse = std::any_of(m_piece.environmentObjects.begin(), m_piece.environmentObjects.end(),
        [&](const NarakuPiece::EnvironmentObjectData& object) { return object.modelId == modelId; });
    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (inUse)
    {
        SetMessage(u8"現在の小ステージで使用中のモデルは削除できません");
        return;
    }

    // removedIndex は removed インデックスを保持し、配列や一覧の参照位置を指定する。
    const int removedIndex = m_selectedEnvironmentModelIndex;
    // removedAsset は removedAssetを保持し、insert に渡すときに使う。
    EnvironmentModelAsset removedAsset = m_environmentModels[removedIndex];
    m_environmentModels.erase(m_environmentModels.begin() + removedIndex);
    m_selectedEnvironmentModelIndex = m_environmentModels.empty()
        ? -1 : std::min(removedIndex, static_cast<int>(m_environmentModels.size()) - 1);
    // 条件に該当する場合は、対応する編集処理を実行します。
    if (!SaveEnvironmentModelCatalog())
    {
        m_environmentModels.insert(m_environmentModels.begin() + removedIndex, removedAsset);
        m_selectedEnvironmentModelIndex = removedIndex;
        return;
    }

    SAFE_DELETE(removedAsset.model);
    SAFE_DELETE(removedAsset.thumbnailDepthStencil);
    SAFE_DELETE(removedAsset.thumbnailRenderTarget);
    SetMessage(u8"環境モデルの登録を削除しました");
}

// Environment モデル Popupを反映する。
void SceneNarakuPieceEditor::ApplyEnvironmentModelPopup()
{
    EDITOR_PROFILE_FUNCTION();
    // name は data から取得した 名前。後続処理を続けられるか判定するために使う。
    const std::string name = m_environmentModelNameInput.data();
    // path は data から取得した パス。後続処理を続けられるか判定するために使う。
    const std::string path = m_environmentModelPathInput.data();

    // 必須入力が不足している場合は登録内容を変更しません。
    if (!IsEnvironmentModelPopupInputValid(name, path))
    {
        SetMessage(u8"モデル名、パス、0より大きいサイズが必要です");
        return;
    }

    // previous 選択済み インデックスを用意する。
    // previousSelectedIndex は 直前 選択 インデックスを保持し、一覧から対象を特定するために使う。
    const int previousSelectedIndex = m_selectedEnvironmentModelIndex;
    // previousName は 直前 名前を保持し、UpdateEnvironmentModelFromPopup に渡すときに使う。
    std::string previousName;
    // previousScale は 直前 倍率を保持し、UpdateEnvironmentModelFromPopup に渡すときに使う。
    XMFLOAT3 previousScale = {};
    // previousFootprintX は 直前 Footprint X座標を保持し、UpdateEnvironmentModelFromPopup に渡すときに使う。
    int previousFootprintX = 1;
    // previousFootprintZ は 直前 Footprint Z座標を保持し、UpdateEnvironmentModelFromPopup に渡すときに使う。
    int previousFootprintZ = 1;
    // previousColliderEnabled は 直前 Collider 有効のフラグ。UpdateEnvironmentModelFromPopup に渡す判定値として使う。
    bool previousColliderEnabled = false;
    // previousColliderCenter は 直前 Collider 中心を保持し、UpdateEnvironmentModelFromPopup に渡すときに使う。
    XMFLOAT3 previousColliderCenter = {};
    // previousColliderSize は 直前 Collider サイズを保持し、UpdateEnvironmentModelFromPopup に渡すときに使う。
    XMFLOAT3 previousColliderSize = { 1.0f, 1.0f, 1.0f };
    // previousThumbnailDirty は 直前 Thumbnail Dirtyのフラグ。UpdateEnvironmentModelFromPopup に渡す判定値として使う。
    bool previousThumbnailDirty = false;
    // applied は appliedのフラグ。条件分岐の切り替えに使う。
    const bool applied = m_environmentModelPopupIsNew
        ? AddEnvironmentModelFromPopup(name, path)
        : UpdateEnvironmentModelFromPopup(
            name, previousName, previousScale,
            previousFootprintX, previousFootprintZ,
            previousColliderEnabled, previousColliderCenter, previousColliderSize,
            previousThumbnailDirty);
    // モデル読込または選択状態が無効ならポップアップを開いたままにします。
    if (!applied)
    {
        return;
    }

    // カタログ保存に失敗した場合はメモリ上の変更も適用前へ戻します。
    if (!SaveEnvironmentModelCatalog())
    {
        RollbackEnvironmentModelPopup(
            previousSelectedIndex,
            previousName,
            previousScale,
            previousFootprintX,
            previousFootprintZ,
            previousColliderEnabled,
            previousColliderCenter,
            previousColliderSize,
            previousThumbnailDirty);
        return;
    }

    // 現在 Popupを閉じる。
    ImGui::CloseCurrentPopup();
    SetMessage(m_environmentModelPopupIsNew ? u8"環境モデルを登録しました" : u8"モデル設定を更新しました");
}

// Environment モデル Popup 入力 Validに該当するか判定する。
bool SceneNarakuPieceEditor::IsEnvironmentModelPopupInputValid(
    const std::string& name,
    const std::string& path) const
{
    EDITOR_PROFILE_FUNCTION();
    return !name.empty() &&
        !path.empty() &&
        m_environmentModelScaleInput.x > 0.0f &&
        m_environmentModelScaleInput.y > 0.0f &&
        m_environmentModelScaleInput.z > 0.0f &&
        m_environmentModelFootprintInput[0] > 0 &&
        m_environmentModelFootprintInput[1] > 0 &&
        (!m_environmentModelColliderEnabledInput ||
            (m_environmentModelColliderSizeInput.x > 0.0f &&
             m_environmentModelColliderSizeInput.y > 0.0f &&
             m_environmentModelColliderSizeInput.z > 0.0f));
}

// Environment モデル From Popupを加える。
bool SceneNarakuPieceEditor::AddEnvironmentModelFromPopup(
    const std::string& name,
    const std::string& path)
{
    EDITOR_PROFILE_FUNCTION();
    // model は AcquireEnvironmentModelPopupModel から取得した モデル。後続処理を続けられるか判定するために使う。
    Model* const model = AcquireEnvironmentModelPopupModel(path);

    // モデルファイルを読み込めない場合は一覧へ追加しません。
    if (model == nullptr)
    {
        SetMessage(u8"モデルを読み込めませんでした");
        return false;
    }

    // assetを用意する。
    // asset は assetを保持し、UpdateEnvironmentModelBounds に渡すときに使う。
    EnvironmentModelAsset asset;
    asset.id = GenerateEnvironmentModelId();
    asset.name = name;
    asset.path = path;
    asset.defaultScale = m_environmentModelScaleInput;
    asset.footprintX = m_environmentModelFootprintInput[0];
    asset.footprintZ = m_environmentModelFootprintInput[1];
    asset.colliderEnabled = m_environmentModelColliderEnabledInput;
    asset.colliderCenter = m_environmentModelColliderCenterInput;
    asset.colliderSize = m_environmentModelColliderSizeInput;
    asset.model = model;
    UpdateEnvironmentModelBounds(asset);
    m_environmentModels.push_back(asset);
    m_environmentModelPopupPreviewModel = nullptr;
    m_selectedEnvironmentModelIndex = static_cast<int>(m_environmentModels.size()) - 1;
    return true;
}

// Environment モデル From Popupの状態を進める。
bool SceneNarakuPieceEditor::UpdateEnvironmentModelFromPopup(
    const std::string& name,
    std::string& outPreviousName,
    XMFLOAT3& outPreviousScale,
    int& outPreviousFootprintX,
    int& outPreviousFootprintZ,
    bool& outPreviousColliderEnabled,
    XMFLOAT3& outPreviousColliderCenter,
    XMFLOAT3& outPreviousColliderSize,
    bool& outPreviousThumbnailDirty)
{
    EDITOR_PROFILE_FUNCTION();
    // hasSelectedModel は has 選択 モデルのフラグ。条件分岐の切り替えに使う。
    const bool hasSelectedModel =
        m_selectedEnvironmentModelIndex >= 0 &&
        m_selectedEnvironmentModelIndex < static_cast<int>(m_environmentModels.size());
    // 有効な登録モデルが選択されていない場合は設定を更新しません。
    if (!hasSelectedModel)
    {
        return false;
    }

    // & assetを用意する。
    EnvironmentModelAsset& asset = m_environmentModels[m_selectedEnvironmentModelIndex];
    outPreviousName = asset.name;
    outPreviousScale = asset.defaultScale;
    outPreviousFootprintX = asset.footprintX;
    outPreviousFootprintZ = asset.footprintZ;
    outPreviousColliderEnabled = asset.colliderEnabled;
    outPreviousColliderCenter = asset.colliderCenter;
    outPreviousColliderSize = asset.colliderSize;
    outPreviousThumbnailDirty = asset.thumbnailDirty;
    asset.name = name;
    asset.defaultScale = m_environmentModelScaleInput;
    asset.footprintX = m_environmentModelFootprintInput[0];
    asset.footprintZ = m_environmentModelFootprintInput[1];
    asset.colliderEnabled = m_environmentModelColliderEnabledInput;
    asset.colliderCenter = m_environmentModelColliderCenterInput;
    asset.colliderSize = m_environmentModelColliderSizeInput;

    // m_piece.environmentObjectsの要素数分を順に処理する。各回で asset.nameを更新する。asset.defaultScaleを更新する。
    // objectIndex は オブジェクト インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (size_t objectIndex = 0; objectIndex < m_piece.environmentObjects.size(); ++objectIndex)
    {
        if (m_piece.environmentObjects[objectIndex].modelId != asset.id) continue;
        // placementError は placement エラーを保持し、条件を満たすか判定するために使う。
        std::string placementError;

        if (!CanPlaceEnvironmentObjectData(m_piece.environmentObjects[objectIndex], static_cast<int>(objectIndex), placementError))
        {
            asset.name = outPreviousName;
            asset.defaultScale = outPreviousScale;
            asset.footprintX = outPreviousFootprintX;
            asset.footprintZ = outPreviousFootprintZ;
            asset.colliderEnabled = outPreviousColliderEnabled;
            asset.colliderCenter = outPreviousColliderCenter;
            asset.colliderSize = outPreviousColliderSize;
            SetMessage(u8"登録変更後の配置が競合します: " + placementError);
            return false;
        }
    }

    asset.thumbnailDirty = true;
    return true;
}

// エディタ PROFILE FUNCTIONを処理する。environment モデル Popup プレビュー モデルを更新する。
void SceneNarakuPieceEditor::RollbackEnvironmentModelPopup(
    int previousSelectedIndex,
    const std::string& previousName,
    const XMFLOAT3& previousScale,
    int previousFootprintX,
    int previousFootprintZ,
    bool previousColliderEnabled,
    const XMFLOAT3& previousColliderCenter,
    const XMFLOAT3& previousColliderSize,
    bool previousThumbnailDirty)
{
    EDITOR_PROFILE_FUNCTION();

    // 新規登録時は追加した末尾要素を取り除き、プレビューモデルの所有権を戻します。
    if (m_environmentModelPopupIsNew)
    {
        EnvironmentModelAsset& addedAsset = m_environmentModels.back();
        m_environmentModelPopupPreviewModel = addedAsset.model;
        addedAsset.model = nullptr;
        SAFE_DELETE(addedAsset.thumbnailDepthStencil);
        SAFE_DELETE(addedAsset.thumbnailRenderTarget);
        m_environmentModels.pop_back();
        m_selectedEnvironmentModelIndex = previousSelectedIndex;
        return;
    }

    // & assetを用意する。
    EnvironmentModelAsset& asset = m_environmentModels[m_selectedEnvironmentModelIndex];
    asset.name = previousName;
    asset.defaultScale = previousScale;
    asset.footprintX = previousFootprintX;
    asset.footprintZ = previousFootprintZ;
    asset.colliderEnabled = previousColliderEnabled;
    asset.colliderCenter = previousColliderCenter;
    asset.colliderSize = previousColliderSize;
    asset.thumbnailDirty = previousThumbnailDirty;
}

// エディタ PROFILE FUNCTIONを処理する。SAFE_DELETEを処理する。
Model* SceneNarakuPieceEditor::AcquireEnvironmentModelPopupModel(const std::string& path)
{
    EDITOR_PROFILE_FUNCTION();

    // 既にプレビューで読み込んだモデルがあれば同じインスタンスを登録へ引き継ぎます。
    if (m_environmentModelPopupPreviewModel != nullptr)
    {
        return m_environmentModelPopupPreviewModel;
    }

    // resolved パスを用意する。
    // resolvedPath は WideToUtf8 から取得した resolved パス。後続処理を続けられるか判定するために使う。
    const std::string resolvedPath = WideToUtf8(ResolvePieceHierarchyPath(Utf8ToWide(path)));
    // model は モデルを保持し、処理結果として呼び出し元へ返す。
    Model* model = new Model();

    // モデル読込に失敗したインスタンスは呼び出し元へ渡しません。
    if (!model->LoadStatic(resolvedPath.c_str(), 1.0f, Model::ZFlip))
    {
        SAFE_DELETE(model);
        return nullptr;
    }

    return model;
}

// Environment モデル IDを生成する。
std::string SceneNarakuPieceEditor::GenerateEnvironmentModelId() const
{
    EDITOR_PROFILE_FUNCTION();
    // suffix は suffixを保持し、snprintf に渡すときに使う。
    unsigned int suffix = 0;
    // id は IDを保持し、処理結果として呼び出し元へ返す。
    std::string id;
    // 同じ秒に複数登録しても衝突しないIDが得られるまで連番を進めます。
    do
    {
        // buffer は バッファを保持し、snprintf に渡すときに使う。
        char buffer[64] = {};
        std::snprintf(
            buffer,
            sizeof(buffer),
            "environment_model_%lld_%u",
            static_cast<long long>(std::time(nullptr)),
            suffix++);
        id = buffer;
    } while (FindEnvironmentModelIndexById(id) >= 0);
    return id;
}

// Environment_Objects3_Dを描画する。
void SceneNarakuPieceEditor::DrawEnvironmentObjects3D() const
{
    EDITOR_PROFILE_FUNCTION();
    // cosPitch は cos から取得した cos 上下角。後続の計算や参照に使う。
    const float cosPitch = std::cos(m_cameraPitch);
    // eye は eyeを保持し、SetCameraPos に渡すときに使う。
    const XMFLOAT3 eye =
    {
        m_cameraTarget.x + std::sin(m_cameraYaw) * cosPitch * m_cameraDistance,
        m_cameraTarget.y + std::sin(m_cameraPitch) * m_cameraDistance,
        m_cameraTarget.z + std::cos(m_cameraYaw) * cosPitch * m_cameraDistance
    };

    // 指定した範囲を順に走査し、対象要素を処理します。
    for (size_t index = 0; index < m_piece.environmentObjects.size(); ++index)
    {
        const NarakuPiece::EnvironmentObjectData& object = m_piece.environmentObjects[index];

        if (object.floorLayerId != GetActiveFloorLayerId()) continue;
        // assetIndex は asset インデックスを保持し、配列や一覧の参照位置を指定する。
        const int assetIndex = FindEnvironmentModelIndexById(object.modelId);

        // 条件に該当する場合は、対応する編集処理を実行します。
        if (assetIndex < 0 || !IsValidCell(object.cell.x, object.cell.z)) continue;
        const EnvironmentModelAsset& asset = m_environmentModels[assetIndex];

        // 条件に該当する場合は、後続処理に必要な値を準備します。
        if (asset.model == nullptr) continue;

        // footprintXを用意する。
        // footprintX は footprint X座標を保持し、swap に渡すときに使う。
        int footprintX = asset.footprintX;
        // footprintZ は footprint Z座標を保持し、swap に渡すときに使う。
        int footprintZ = asset.footprintZ;

        if ((object.rotationQuarterTurns & 1) != 0) std::swap(footprintX, footprintZ);
        // center は GetCellWorldPosition から取得した 中心。XMMatrixTranslation に渡すときに使う。
        XMFLOAT3 center = GetCellWorldPosition(object.cell.x, object.cell.z);
        center.x += static_cast<float>(footprintX - 1) * m_piece.cellSize * 0.5f;
        center.z += static_cast<float>(footprintZ - 1) * m_piece.cellSize * 0.5f;
        // wvp は wvpを保持し、XMStoreFloat4x4 に渡すときに使う。
        XMFLOAT4X4 wvp[3] = {};
        XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(
            XMMatrixTranslation(-asset.previewAnchor.x, -asset.previewAnchor.y, -asset.previewAnchor.z) *
            XMMatrixScaling(object.scaleX, object.scaleY, object.scaleZ) *
            XMMatrixRotationY(XM_PIDIV2 * static_cast<float>(object.rotationQuarterTurns)) *
            XMMatrixTranslation(center.x, center.y, center.z)));
        XMStoreFloat4x4(&wvp[1], XMMatrixTranspose(XMLoadFloat4x4(&m_viewMatrix)));
        XMStoreFloat4x4(&wvp[2], XMMatrixTranspose(XMLoadFloat4x4(&m_projectionMatrix)));
        ShaderList::SetWVP(wvp);
        ShaderList::SetCameraPos(eye);
        asset.model->SetVertexShader(ShaderList::GetVS(ShaderList::VS_WORLD));
        asset.model->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

        // 指定した範囲を順に走査し、対象要素を処理します。
        for (unsigned int meshIndex = 0; meshIndex < asset.model->GetMeshNum(); ++meshIndex)
        {
            // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
            const Model::Mesh* mesh = asset.model->GetMesh(meshIndex);

            // 条件に該当する場合は、対応する編集処理を実行します。
            if (mesh == nullptr) continue;
            // sourceMaterial は GetMaterial から取得した 元 マテリアル。後続処理を続けられるか判定するために使う。
            const Model::Material* sourceMaterial = asset.model->GetMaterial(mesh->materialID);

            // 条件に該当する場合は、対応する編集処理を実行します。
            if (sourceMaterial != nullptr)
            {
                // material は マテリアルを保持し、SetMaterial に渡すときに使う。
                Model::Material material = *sourceMaterial;
                ShaderList::SetMaterial(material);
            }

            asset.model->Draw(static_cast<int>(meshIndex));
        }

        // 条件 (asset.colliderEnabled) を確認する。
        if (asset.colliderEnabled)
        {
            // colliderCenter は collider 中心を保持し、DrawDebugWireBox3D に渡すときに使う。
            const XMFLOAT3 colliderCenter = {
                center.x + asset.colliderCenter.x * object.scaleX / asset.defaultScale.x,
                center.y + asset.colliderCenter.y * object.scaleY / asset.defaultScale.y,
                center.z + asset.colliderCenter.z * object.scaleZ / asset.defaultScale.z };
            // colliderSize は collider サイズを保持し、DrawDebugWireBox3D に渡すときに使う。
            const XMFLOAT3 colliderSize = {
                asset.colliderSize.x * object.scaleX / asset.defaultScale.x,
                asset.colliderSize.y * object.scaleY / asset.defaultScale.y,
                asset.colliderSize.z * object.scaleZ / asset.defaultScale.z };
            DrawDebugWireBox3D(colliderCenter, colliderSize, { 0.25f, 1.0f, 0.35f, 1.0f });
        }
        else if (m_selectedEnvironmentObjectIndex == static_cast<int>(index))
        {
            DrawDebugWireBox3D(
                { center.x, center.y + 0.5f * object.scaleY, center.z },
                { std::max(0.5f, object.scaleX), std::max(0.5f, object.scaleY), std::max(0.5f, object.scaleZ) },
                { 0.25f, 0.85f, 1.0f, 1.0f });
        }

        if (object.pointLightEnabled)
        {
            // lightCenter は 光 中心を保持し、AddLine に渡すときに使う。
            const XMFLOAT3 lightCenter = {
                center.x,
                center.y + object.pointLightOffsetY,
                center.z };
            // lightColor は 光 色を保持し、AddLine に渡すときに使う。
            const XMFLOAT4 lightColor = {
                object.pointLightColorR,
                object.pointLightColorG,
                object.pointLightColorB,
                1.0f };
            // markerRadius は marker 半径を保持し、AddLine に渡すときに使う。
            const float markerRadius = 0.20f;
            Geometory::AddLine(
                { lightCenter.x - markerRadius, lightCenter.y, lightCenter.z },
                { lightCenter.x + markerRadius, lightCenter.y, lightCenter.z }, lightColor);
            Geometory::AddLine(
                { lightCenter.x, lightCenter.y - markerRadius, lightCenter.z },
                { lightCenter.x, lightCenter.y + markerRadius, lightCenter.z }, lightColor);
            Geometory::AddLine(
                { lightCenter.x, lightCenter.y, lightCenter.z - markerRadius },
                { lightCenter.x, lightCenter.y, lightCenter.z + markerRadius }, lightColor);
            if (m_selectedEnvironmentObjectIndex == static_cast<int>(index))
            {
                // segmentCount は segment 件数を保持し、処理対象の数や範囲を決めるために使う。
                constexpr int segmentCount = 32;
                // range は 範囲を保持し、AddLine に渡すときに使う。
                const float range = object.pointLightRange;

                // segmentがsegmentCount未満の範囲を順に処理する。各回で 線を加える。
                for (int segment = 0; segment < segmentCount; ++segment)
                {
                    // angle0 は angle0を保持し、cos に渡すときに使う。
                    const float angle0 = XM_2PI * static_cast<float>(segment) / static_cast<float>(segmentCount);
                    // angle1 は angle1を保持し、cos に渡すときに使う。
                    const float angle1 = XM_2PI * static_cast<float>(segment + 1) / static_cast<float>(segmentCount);
                    // cos0 は cos から取得した cos0。AddLine に渡すときに使う。
                    const float cos0 = std::cos(angle0);
                    // sin0 は sin から取得した sin0。AddLine に渡すときに使う。
                    const float sin0 = std::sin(angle0);
                    // cos1 は cos から取得した cos1。AddLine に渡すときに使う。
                    const float cos1 = std::cos(angle1);
                    // sin1 は sin から取得した sin1。AddLine に渡すときに使う。
                    const float sin1 = std::sin(angle1);
                    Geometory::AddLine(
                        { lightCenter.x + cos0 * range, lightCenter.y, lightCenter.z + sin0 * range },
                        { lightCenter.x + cos1 * range, lightCenter.y, lightCenter.z + sin1 * range }, lightColor);
                    Geometory::AddLine(
                        { lightCenter.x + cos0 * range, lightCenter.y + sin0 * range, lightCenter.z },
                        { lightCenter.x + cos1 * range, lightCenter.y + sin1 * range, lightCenter.z }, lightColor);
                }
            }
        }
    }
}


// Environment オブジェクト Editingの状態を進める。
void SceneNarakuPieceEditor::UpdateEnvironmentObjectEditing()
{
    EDITOR_PROFILE_FUNCTION();
    ImGuiIO& io = ImGui::GetIO();
    // altPressed は altPressedのフラグ。条件分岐の切り替えに使う。
    const bool altPressed = IsEditorAltPressed(io);
    // mousePos は GetMousePosition から取得した mouse 位置。後続処理を続けられるか判定するために使う。
    const POINT mousePos = GetMousePosition();
    // allowPreviewInput は allow Preview 入力のフラグ。条件分岐の切り替えに使う。
    const bool allowPreviewInput = IsMouseInsidePreviewImage() || m_previewImageHovered;

    // 条件に該当する場合は、対応する編集処理を実行します。
    if (allowPreviewInput && PickTerrainCell(mousePos, m_hoverCellX, m_hoverCellZ))
    {
    }
    else
    {
        m_hoverCellX = -1;
        m_hoverCellZ = -1;
    }

    // 条件に該当する場合は、後続処理に必要な値を準備します。
    if (!allowPreviewInput || (io.WantCaptureMouse && !m_previewImageHovered) || altPressed || !IsMouseLeftTrigger()) return;

    // セル Xを用意する。
    // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
    int cellX = -1;
    // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
    int cellZ = -1;

    // 条件に該当する場合は、`m_selectedEnvironmentObjectIndex` の状態を更新します。
    if (!PickTerrainCell(mousePos, cellX, cellZ))
    {
        m_selectedEnvironmentObjectIndex = -1;
        return;
    }

    // existing インデックスを用意する。
    // existingIndex は existing インデックスを保持し、配列や一覧の参照位置を指定する。
    const int existingIndex = FindEnvironmentObjectIndexByCell(cellX, cellZ);

    // 条件に該当する場合は、`m_selectedEnvironmentObjectIndex` の状態を更新します。
    if (existingIndex >= 0)
    {
        m_selectedEnvironmentObjectIndex = existingIndex;
        // modelIndex は モデル インデックスを保持し、一覧から対象を特定するために使う。
        const int modelIndex = FindEnvironmentModelIndexById(m_piece.environmentObjects[existingIndex].modelId);

        // 条件に該当する場合は、`SetMessage` の処理を実行します。
        if (modelIndex >= 0) m_selectedEnvironmentModelIndex = modelIndex;
        SetMessage(u8"環境オブジェクトを選択しました");
        return;
    }

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (m_selectedEnvironmentModelIndex < 0 || m_selectedEnvironmentModelIndex >= static_cast<int>(m_environmentModels.size()))
    {
        SetMessage(u8"Assetsから配置するモデルを選択してください");
        return;
    }

    // placeErrorを用意する。
    // placeError は place エラーを保持し、条件を満たすか判定するために使う。
    std::string placeError;

    // 条件に該当する場合は、`SetMessage` の処理を実行します。
    if (!CanPlaceEnvironmentObject(cellX, cellZ, placeError))
    {
        SetMessage(placeError);
        return;
    }

    // & assetを用意する。
    const EnvironmentModelAsset& asset = m_environmentModels[m_selectedEnvironmentModelIndex];
    PushUndoSnapshot();
    // object は オブジェクトを作業値として保持し、処理中に更新する。
    NarakuPiece::EnvironmentObjectData object;
    object.modelId = asset.id;
    object.cell = { cellX, cellZ };
    object.scaleX = asset.defaultScale.x;
    object.scaleY = asset.defaultScale.y;
    object.scaleZ = asset.defaultScale.z;
    object.rotationQuarterTurns = 0;
    object.floorLayerId = GetActiveFloorLayerId();
    m_piece.environmentObjects.push_back(object);
    m_selectedEnvironmentObjectIndex = static_cast<int>(m_piece.environmentObjects.size()) - 1;
    MarkPieceDirty();
    SetMessage(u8"環境オブジェクトを配置しました");
}


