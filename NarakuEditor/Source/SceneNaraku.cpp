/**
 * @file SceneNaraku.Lifecycle.cpp
 * @brief 生成、破棄、Editorプレビュー、および描画バッチのライフサイクルを実装します。
 *
 * SceneNarakuImplementation.h の内部定数と乱数状態を共有して実装します。
 */

#include "SceneNarakuImplementation.h"

using namespace SceneNarakuImplementation;

// SceneNaraku のインスタンスを初期化する。
SceneNaraku::SceneNaraku(bool loadExisting)
    : SceneNaraku(Initialization::Deferred)
{
    LoadInitialVisuals();
    LoadInitialModels();
    InitializeProgressAndWorld(loadExisting);
}

// SceneNaraku のインスタンスを初期化する。
SceneNaraku::SceneNaraku(Initialization)
    : m_mode(Mode::Home)
{
}

// Initial_Visualsを読み込む。
void SceneNaraku::LoadInitialVisuals()
{
    if (!NarakuCombat::LoadCatalog("Assets/Data/Combat", m_combatCatalog, &m_combatDataError))
    {
        m_combatCatalog = {};
    }

    InitializeTerrainFloorBatch();
    InitializeEnemyBillboardBatch();

    // 攻撃 命中 テクスチャを更新する。
    m_attackHitTexture = new Texture();

    if (FAILED(m_attackHitTexture->Create("Assets/Texture/Effect/yellow_bom.png")))
    {
        SAFE_DELETE(m_attackHitTexture);
    }

    // プレイヤー テクスチャを更新する。
    m_playerTexture = new Texture();

    if (FAILED(m_playerTexture->Create("Assets/Player/Chara/hero.png")))
    {
        SAFE_DELETE(m_playerTexture);
    }

    // jump 演出 テクスチャを更新する。
    m_jumpEffectTexture = new Texture();

    if (FAILED(m_jumpEffectTexture->Create("Assets/Player/VFX/jumpFX.png")))
    {
        SAFE_DELETE(m_jumpEffectTexture);
    }
}

// Initial_Modelsを読み込む。
void SceneNaraku::LoadInitialModels()
{
    m_skyModel = new Model();

    if (!m_skyModel->Load("Assets/Model/sky/sky.obj"))
    {
        SAFE_DELETE(m_skyModel);
    }

    // Base_Modelsを読み込む。
    LoadBaseModels();
    LoadRopeModel();
    LoadMiningPointModel();
    LoadPickaxeModel();
}

// 進行状況 And ワールドを初期化する。
void SceneNaraku::InitializeProgressAndWorld(bool loadExisting)
{
    // プレイテスト用の調整値を既定値で初期化します。
    ResetDebugPlayerParams();
    LoadDebugPlayerParams();

    // 初期装備を所有・装備済みにします。
    m_ownedHeadArmor[static_cast<std::size_t>(ArmorTier::Leather)] = true;
    m_ownedBodyArmor[static_cast<std::size_t>(ArmorTier::Leather)] = true;
    m_ownedWeapons[static_cast<std::size_t>(WeaponTier::RustyPickaxe)] = true;

    // New 進行状況を初期化する。
    InitializeNewProgress();
    m_progressReady = loadExisting && LoadProgress();

#if defined(NARAKU_EDITOR_BUILD)
    // preview は LoadEditorPreviewConfiguration から取得した preview。後続の計算や参照に使う。
    const EditorPreviewConfiguration preview = LoadEditorPreviewConfiguration();
    m_editorPreviewGenerationActive = true;
    m_editorPreviewGenerationSeed = preview.seed;
    m_loadingStatus = u8"15段階の構成を準備しています...";
    m_loadingProgress = 0.0f;
    m_loadingStep = 0;
    m_mode = Mode::Loading;
#else
    // 奈落の生成と初到達EXPは、地上から実際に潜行を開始するまで行わない。
    ResetDiveRuntimeState(m_money);
    LoadEnvironmentModels();

    if (m_deathRecoveryPending)
    {
        m_result.reason = m_pendingDeathReason.empty() ? u8"死亡しました。" : m_pendingDeathReason;
        m_result.lostRelics = static_cast<int>(m_pendingDeathRecoveryRelics.size());
        m_result.levelBeforeDeath = m_pendingDeathLevelBefore;
        m_result.levelAfterDeath = m_pendingDeathLevelAfter;
        m_result.protectionConsumed = m_pendingDeathProtectionConsumed;
        m_mode = Mode::DeathResult;
    }
    else
    {
        BuildSurfaceRuntime(false);
        m_mode = Mode::Home;
    }
#endif
}

// SceneNaraku が破棄されるときに保持している状態を終了する。
SceneNaraku::~SceneNaraku()
{
#if !defined(NARAKU_EDITOR_BUILD)
    if (m_mode == Mode::Explore || (m_mode == Mode::Inventory && m_overlayReturnMode == Mode::Explore) ||
        m_mode == Mode::RelicPrompt || m_mode == Mode::WaterPrompt ||
        m_mode == Mode::ReturnConfirm || m_mode == Mode::AbandonConfirm || m_mode == Mode::Loading ||
        m_mode == Mode::LayerTransition || m_mode == Mode::UninsuredDescentConfirm ||
        m_mode == Mode::SecondBase || m_mode == Mode::ForwardBase ||
        (m_mode == Mode::SaveError && m_pendingModeAfterSave == Mode::Explore))
    {
        if (m_mode == Mode::RelicPrompt && m_pendingRelicMiningIndex >= 0)
        {
            m_groundRelics.push_back({ m_pendingRelic, m_pendingRelicPos, m_pendingRelicDepth, true,
                m_pendingRelicMiningIndex });
            m_pendingRelicMiningIndex = -1;
        }

        FailActivePromotionQuest();
        ApplyAbandonPenalty();
        m_inventory.clear();
        m_foodCount = 0;
        m_heatedFoodCount = 0;
        m_rationOneCount = 0;
        m_rawFishCount = 0;
        m_cookedFishCount = 0;
        m_rawSizedFish.fill(0);
        m_cookedSizedFish.fill(0);
        m_cartridgeCount = 0;
        m_waterBottles.clear();
        m_cookingKits.clear();
    }

    if (m_progressReady) SaveProgress();
#endif
    ReleaseBaseModels();
    ReleaseRopeModel();
    ReleaseMiningPointModel();
    ReleasePickaxeModel();
    ReleaseEnvironmentModels();
    ReleaseEnemyBillboardBatch();
    ReleaseTerrainFloorBatch();
    SAFE_DELETE(m_skyModel);
    SAFE_DELETE(m_attackHitTexture);
    SAFE_DELETE(m_jumpEffectTexture);
    SAFE_DELETE(m_playerTexture);

    // 深度 Direction Texturesの要素数分を順に処理する。各回で SAFE_DELETEを処理する。
    for (Texture*& texture : m_depthDirectionTextures)
    {
        SAFE_DELETE(texture);
    }
}

#if defined(NARAKU_EDITOR_BUILD)
// VerifyPreviewGenerationDeterminism の条件を判定して結果を返す。
bool SceneNaraku::VerifyPreviewGenerationDeterminism(std::string& outError)
{
    if (!NarakuStageGenerator::VerifyPieceAreaTagRules(outError)) return false;
    // preview は LoadEditorPreviewConfiguration から取得した preview。後続処理を続けられるか判定するために使う。
    const EditorPreviewConfiguration preview = LoadEditorPreviewConfiguration();
    // finishGeneration は finishGenerationを保持し、条件を満たすか判定するために使う。
    const auto finishGeneration = [&outError](SceneNaraku& scene)
    {
        // maximumFrames は 最大 Framesを保持し、関連する処理で状態や値を参照するために使う。
        constexpr int maximumFrames = 256;

        // 継続条件 frame < maximumFrames && scene.m_mode == Mode::Loading を満たす間繰り返す。各回で Loadingの状態を進める。
        for (int frame = 0; frame < maximumFrames && scene.m_mode == Mode::Loading; ++frame)
        {
            scene.UpdateLoading();
        }

        if (scene.m_mode == Mode::Loading || scene.m_editorPreviewGenerationFailed)
        {
            outError = scene.m_generationFailureSummary;

            if (!scene.m_generationFailureDetail.empty())
            {
                outError += "\n" + scene.m_generationFailureDetail;
            }

            if (outError.empty()) outError = u8"15段階生成が規定フレーム内に完了しませんでした。";
            return false;
        }

        return true;
    };

    // createSignatureを用意する。
    const auto createSignature = [](const SceneNaraku& scene)
    {
        // signature は signatureを保持し、処理結果として呼び出し元へ返す。
        std::ostringstream signature;
        signature << "startArea=" << scene.m_currentAreaIndex << '\n';
        // stageCounts は ステージ Countsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::array<int, 15> stageCounts = {};

        // scene.m_areasの要素数分を順に処理する。
        for (const AreaState& area : scene.m_areas)
        {
            // stage は ステージを保持し、配列や一覧の参照位置を指定する。
            const int stage = (area.depth - 1) * 3 + area.sublayer;

            if (stage >= 0 && stage < 15) ++stageCounts[static_cast<std::size_t>(stage)];
            signature << area.depth << ',' << area.sublayer << ',' << area.areaNumber << ':';
            signature << "grid=" << area.horizontalGridX << ',' << area.horizontalGridZ << ':';
            signature << "neighbors=";

            // area.horizontalNeighborsの要素数分を順に処理する。
            for (int neighbor : area.horizontalNeighbors) signature << neighbor << ',';
            signature << ':';

            // area.plannedGatesの要素数分を順に処理する。
            for (const PlannedLayerGate& gate : area.plannedGates)
                signature << gate.isEntry << ',' << gate.destinationAreaIndex << ',' << gate.connectionId << ';';
            signature << '|';

            // area.map.pieceNamesの要素数分を順に処理する。
            for (const std::string& pieceName : area.map.pieceNames) signature << pieceName << ';';
            signature << '\n';
        }

        signature << "counts:";

        // ステージ Countsの要素数分を順に処理する。
        for (int count : stageCounts) signature << count << ',';
        return signature.str();
    };

    // firstSignatureを用意する。
    // firstSignature は 先頭 Signatureを保持し、条件を満たすか判定するために使う。
    std::string firstSignature;
    {
        // first は 先頭を保持し、配列や一覧の参照位置を指定する。
        SceneNaraku first;

        if (!finishGeneration(first)) return false;
        if (preview.spawnAtReturnArea &&
            (first.m_currentAreaIndex < 0 ||
                first.m_currentAreaIndex >= static_cast<int>(first.m_areas.size()) ||
                !first.m_areas[static_cast<std::size_t>(first.m_currentAreaIndex)].canReturn))
        {
            outError = u8"開始・帰還地点のあるエリアがプレビュー開始位置に選ばれていません。";
            return false;
        }

        firstSignature = createSignature(first);

        // 保存済みマップを再現するため、明示的な床間接続なしで継ぎ目を往復する。
        first.m_runtimeMap = {};
        first.m_runtimeMap.pieceNames = { "left", "right" };
        // left は leftを保持し、条件を満たすか判定するために使う。
        NarakuMap::TerrainLayer left;
        left.id = 0;
        left.center = { -1.0f, 0.0f };
        left.gridWidth = 2;
        left.gridHeight = 2;
        left.cellSize = 2.0f;
        left.heights = { 0.0f, 0.0f, 0.0f, 0.0f };
        // right は rightを保持し、条件を満たすか判定するために使う。
        auto right = left;
        right.id = 1;
        right.center.x = 1.0f;
        right.heights = { 0.55f, 1.70f, 0.55f, 1.70f };
        first.m_runtimeMap.terrainLayers = { left, right };
        first.m_floorRegions = {
            { { -1.0f, 0.0f }, { 1.0f, 1.0f }, 0.0f, {}, left.id },
            { { 1.0f, 0.0f }, { 1.0f, 1.0f }, 0.0f, {}, right.id } };
        // layerId は レイヤー IDを保持し、条件を満たすか判定するために使う。
        int layerId = -1;
        first.ResolveFloorMove({ -0.01f, 0.0f }, { 0.23f, 0.0f }, 0.0f, 0.30f, 1.40f, nullptr, left.id, &layerId);

        if (layerId != right.id)
        {
            outError = "Could not walk uphill across a valid cached piece seam.";
            return false;
        }

        first.ResolveFloorMove({ 0.23f, 0.0f }, { -0.01f, 0.0f }, 0.0f, 0.30f, 1.40f, nullptr, right.id, &layerId);

        if (layerId != left.id)
        {
            outError = "Could not return across a valid cached piece seam.";
            return false;
        }

        first.m_runtimeMap.terrainLayers[1].heights = { 0.75f, 1.90f, 0.75f, 1.90f };
        first.ResolveFloorMove({ -0.01f, 0.0f }, { 0.23f, 0.0f }, 0.0f, 0.30f, 1.40f, nullptr, left.id, &layerId);

        if (layerId != left.id)
        {
            outError = "A cached piece seam accepted an excessive step.";
            return false;
        }

        // clearを処理する。
        first.m_runtimeMap.pieceNames.clear();
        left.center.x = 0.0f;
        left.gridWidth = 3;
        left.heights.assign(6, 0.0f);
        right = left;
        right.id = 1;
        right.baseWorldY = 0.1f;
        right.layerDepth = -0.1f;
        first.m_runtimeMap.terrainLayers = { left, right };
        first.m_floorRegions = {
            { {}, { 2.0f, 1.0f }, left.layerDepth, {}, left.id },
            { {}, { 2.0f, 1.0f }, right.layerDepth, {}, right.id } };
        first.m_runtimeMap.floorWalkConnections = {
            { { 1.0f, 0.0f }, { 1.0f, 0.0f }, left.id, right.id } };
        first.ResolveFloorMove({ -0.1f, 0.0f }, { 0.1f, 0.0f }, left.layerDepth, 0.30f, 1.40f, nullptr, left.id, &layerId);

        if (layerId != right.id)
        {
            outError = "Could not enter an overlapping floor connection.";
            return false;
        }

        first.ResolveFloorMove({ 0.1f, 0.0f }, { 0.2f, 0.0f }, right.layerDepth, 0.30f, 1.40f, nullptr, right.id, &layerId);

        if (layerId != right.id)
        {
            outError = "An overlapping floor connection reversed inside the same cell.";
            return false;
        }

        first.m_runtimeMap.floorWalkConnections[0].fromXZ.x = -1.0f;
        first.ResolveFloorMove({ 0.1f, 0.0f }, { -0.1f, 0.0f }, right.layerDepth, 0.30f, 1.40f, nullptr, right.id, &layerId);

        if (layerId != left.id)
        {
            outError = "Could not cross an adjacent floor connection in reverse.";
            return false;
        }

        // right.center.xを更新する。
        right.center.x = 4.0f;
        right.baseWorldY = 1.0f;
        right.layerDepth = -1.0f;
        first.m_runtimeMap.terrainLayers[1] = right;
        first.m_floorRegions[1] = { { 4.0f, 0.0f }, { 2.0f, 1.0f }, -1.0f, {}, right.id };
        first.m_player.feetWorldY = 1.1f;

        if (first.ResolveAirMove({ 1.9f, 0.0f }, { 2.1f, 0.0f }, left.layerDepth, left.id).x < 2.0f)
        {
            outError = "Air movement could not reach a floor at another depth.";
            return false;
        }

        first.m_player.pos = { 2.1f, 0.0f };
        first.m_player.depth = left.layerDepth;
        first.m_player.floorLayerId = left.id;
        first.m_player.grounded = false;
        first.m_player.onRope = false;
        first.m_player.verticalSpeed = -2.0f;
        first.m_player.peakFeetWorldY = 1.1f;
        first.UpdateAirborneMotion(0.1f, first.m_player.pos, 0.0f, true);

        if (!first.m_player.grounded || first.m_player.floorLayerId != right.id)
        {
            outError = "Descending jump missed a valid floor at another depth.";
            return false;
        }

        // { NarakuMap::CellAttributeHole, NarakuMap::CellAttributeRemoved }の要素数分を順に処理する。各回で セル Attribute フラグを設定する。first.m_player.groundedを更新する。
        for (const auto flag : { NarakuMap::CellAttributeHole, NarakuMap::CellAttributeRemoved })
        {
            NarakuMap::SetCellAttributeFlags(first.m_runtimeMap.terrainLayers[1], 0, 0, flag);
            first.m_player.grounded = false;
            first.m_player.feetWorldY = 1.1f;
            first.m_player.verticalSpeed = -2.0f;
            first.UpdateAirborneMotion(0.1f, first.m_player.pos, 0.0f, true);

            if (first.m_player.grounded)
            {
                outError = "Descending jump landed on a hole or removed cell.";
                return false;
            }
        }

        // resizeを処理する。
        first.m_areas.resize(2);
        first.m_currentAreaIndex = 0;
        first.m_areas[0].generated = true;
        first.m_areas[1] = {};
        AreaState& gateArea = first.m_areas[1];
        gateArea.generated = true;
        gateArea.firstAreaExpAwarded = true;
        gateArea.map.terrainLayers = { first.m_runtimeMap.terrainLayers[1] };
        gateArea.floorRegions = { first.m_floorRegions[1] };
        auto& gateFloor = gateArea.map.terrainLayers[0];
        NarakuMap::SetCellAttributeFlags(gateFloor, 0, 0, NarakuMap::CellAttributeHole);
        gateArea.map.layerGates.push_back({ false, { 3.0f, 0.0f }, { 5.0f, 0.0f }, right.id });
        // gate は gateを作業値として保持し、処理中に更新する。
        LayerGateState gate;
        gate.ropePos = { 3.0f, 0.0f };
        gate.loadPos = { 5.0f, 0.0f };
        gate.depth = right.layerDepth;
        gateArea.layerGates = { gate };
        first.m_transitionDestinationAreaIndex = 1;
        first.m_transitionDestinationGateIndex = 0;
        first.CompleteLayerTransition();

        if (first.m_currentAreaIndex != 1 || first.m_player.pos.x != 5.0f ||
            first.m_player.floorLayerId != right.id || !first.m_player.hasSafeGroundPos)
        {
            outError = "A layer gate did not land on its walkable support cell.";
            return false;
        }

        first.ActivateArea(0, false);
        NarakuMap::SetCellAttributeFlags(gateFloor, 1, 0, NarakuMap::CellAttributeRemoved);
        first.m_transitionDestinationAreaIndex = 1;
        first.m_transitionDestinationGateIndex = 0;
        first.CompleteLayerTransition();

        if (first.m_currentAreaIndex != 0)
        {
            outError = "An unsafe layer gate did not return to the departure area.";
            return false;
        }
    }

    // secondSignature は secondSignatureを保持し、条件を満たすか判定するために使う。
    std::string secondSignature;
    {
        // second は secondを保持し、条件を満たすか判定するために使う。
        SceneNaraku second;

        if (!finishGeneration(second)) return false;
        secondSignature = createSignature(second);
    }

    if (firstSignature != secondSignature)
    {
        outError = u8"段階別エリア数・接続ID・小ステージ配置IDが一致しません。";
        return false;
    }

    return true;
}

// 中心 Xを更新する。中心 Zを更新する。
void SceneNaraku::FocusEditorOverviewOnCurrentArea()
{
    if (m_runtimeMap.terrainLayers.empty()) return;
    // centerX は 中心 X座標を作業値として保持し、処理中に更新する。
    float centerX = 0.0f;
    // centerZ は 中心 Z座標を作業値として保持し、処理中に更新する。
    float centerZ = 0.0f;

    // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で 中心 Xを更新する。中心 Zを更新する。
    for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
    {
        centerX += layer.center.x;
        centerZ += layer.center.z;
    }

    const float divisor = static_cast<float>(m_runtimeMap.terrainLayers.size());
    m_player.pos = { centerX / divisor, centerZ / divisor };
    m_player.depth = m_runtimeMap.terrainLayers.front().layerDepth;
    m_player.floorLayerId = m_runtimeMap.terrainLayers.front().id;
    m_player.feetWorldY = GetGroundWorldY(
        m_player.pos, m_player.depth, m_player.floorLayerId);
    m_cameraMaxPitchDegrees = 89.0f;
    m_cameraPitch = DirectX::XMConvertToRadians(89.0f);
    m_cameraDistance = std::max(20.0f, std::min(120.0f, m_worldHalfSize * 1.6f));
}

// エディタ プレビュー Overviewを設定する。
void SceneNaraku::SetEditorPreviewOverview(bool enabled)
{
    if (enabled == m_editorOverviewMode) return;
    if (enabled)
    {
        m_editorWalkPlayerState = m_player;
        m_editorWalkCameraPitch = m_cameraPitch;
        m_editorWalkCameraDistance = m_cameraDistance;
        m_editorWalkCameraMaxPitch = m_cameraMaxPitchDegrees;
        m_editorOverviewMode = true;
        FocusEditorOverviewOnCurrentArea();
    }
    else
    {
        m_editorOverviewMode = false;
        m_player = m_editorWalkPlayerState;
        m_cameraPitch = m_editorWalkCameraPitch;
        m_cameraDistance = m_editorWalkCameraDistance;
        m_cameraMaxPitchDegrees = m_editorWalkCameraMaxPitch;
    }
}

// エディタ プレビュー Overviewを設定する。Activate エリアを処理する。
void SceneNaraku::ReturnEditorPreviewToStart()
{
    SetEditorPreviewOverview(false);

    // areaIndexがstatic_cast<int>(m_areas.size())未満の範囲を順に処理する。各回で Activate エリアを処理する。m_player.posを更新する。
    // areaIndex は エリア インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int areaIndex = 0; areaIndex < static_cast<int>(m_areas.size()); ++areaIndex)
    {
        if (!m_areas[static_cast<std::size_t>(areaIndex)].canReturn) continue;
        ActivateArea(areaIndex, false);
        m_player.pos = m_startPoint;
        m_player.depth = m_startDepth;
        m_player.floorLayerId = m_startLayerId;
        m_player.feetWorldY = GetGroundWorldY(
            m_player.pos, m_player.depth, m_player.floorLayerId);
        m_player.peakFeetWorldY = m_player.feetWorldY;
        break;
    }
}
#endif

// 地形 床 バッチを初期化する。
void SceneNaraku::InitializeTerrainFloorBatch()
{
    // vertexShaderCode は 頂点 シェーダー Codeを保持し、条件を満たすか判定するために使う。
    const char* vertexShaderCode = R"HLSL(
struct VS_IN {
    float3 position : POSITION0;
    float3 normal : NORMAL0;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
};
struct VS_OUT {
    float4 position : SV_POSITION;
    float3 worldPosition : POSITION0;
    float3 normal : NORMAL0;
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
    output.worldPosition = input.position;
    output.normal = input.normal;
    output.uv = input.uv;
    output.color = input.color;
    return output;
})HLSL";

    // * pixelShaderCodeを用意する。
    // pixelShaderCode は pixel シェーダー Codeを保持し、条件を満たすか判定するために使う。
    const char* pixelShaderCode = R"HLSL(
struct PS_IN {
    float4 position : SV_POSITION;
    float3 worldPosition : POSITION0;
    float3 normal : NORMAL0;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
};
cbuffer Light : register(b0) {
    float4 directionalColor;
    float4 directionalDirection;
    float4 pointColorEnabled[8];
    float4 pointPositionRange[8];
    float4 spotColorEnabled;
    float4 spotPositionRange;
    float4 spotDirectionInnerCos;
    float4 spotOuterCos;
    float4 atmosphereColorStrength;
    float4 atmosphereOriginStart;
    float4 atmosphereRange;
};
Texture2D terrainTexture : register(t0);
SamplerState terrainSampler : register(s0);
float4 main(PS_IN input) : SV_TARGET {
    float4 color = terrainTexture.Sample(terrainSampler, input.uv) * input.color;
    float3 normal = length(input.normal) > 0.001f ? normalize(input.normal) : float3(0.0f, 1.0f, 0.0f);
    float3 directionalToLight = normalize(-directionalDirection.xyz);
    float directionalAmount = saturate((dot(normal, directionalToLight) + 0.5f) / 1.5f);
    float3 illumination = directionalColor.rgb * directionalAmount;

    [unroll]
    for (int pointIndex = 0; pointIndex < 8; ++pointIndex)
    {
        float3 toPoint = pointPositionRange[pointIndex].xyz - input.worldPosition;
        float pointDistance = length(toPoint);
        float pointAttenuation = pow(saturate(
            1.0f - pointDistance / max(0.001f, pointPositionRange[pointIndex].w)), 2.0f);
        illumination += pointColorEnabled[pointIndex].rgb * pointColorEnabled[pointIndex].w * pointAttenuation *
            saturate((dot(normal, normalize(toPoint)) + 0.5f) / 1.5f);
    }

    float3 fromSpot = input.worldPosition - spotPositionRange.xyz;
    float spotDistance = length(fromSpot);
    float spotCone = smoothstep(spotOuterCos.x, spotDirectionInnerCos.w,
        dot(normalize(fromSpot), normalize(spotDirectionInnerCos.xyz)));
    float spotAttenuation = pow(saturate(1.0f - spotDistance / max(0.001f, spotPositionRange.w)), 2.0f);
    float spotNdotL = saturate((dot(normal, normalize(-fromSpot)) + 0.5f) / 1.5f);
    illumination += spotColorEnabled.rgb * spotColorEnabled.w * spotCone * spotAttenuation * spotNdotL;

    illumination = saturate(illumination);
    color.rgb *= max(illumination, 0.12f);
    float atmosphereDistance = length(input.worldPosition - atmosphereOriginStart.xyz);
    float atmosphereAmount = saturate(
        (atmosphereDistance - atmosphereOriginStart.w) / max(0.001f, atmosphereRange.x));
    color.rgb = lerp(color.rgb, atmosphereColorStrength.rgb,
        atmosphereAmount * atmosphereColorStrength.w);
    return color;
})HLSL";

    // 地形 床 VSを更新する。
    m_terrainFloorVS = new VertexShader();

    if (FAILED(m_terrainFloorVS->Compile(vertexShaderCode)))
    {
        SAFE_DELETE(m_terrainFloorVS);
    }

    // 地形 床 PSを更新する。
    m_terrainFloorPS = new PixelShader();

    if (FAILED(m_terrainFloorPS->Compile(pixelShaderCode)))
    {
        SAFE_DELETE(m_terrainFloorPS);
    }

    // * texturePaths[TerrainTextureCount]を用意する。
    // texturePaths は テクスチャ Pathsを保持し、条件を満たすか判定するために使う。
    const char* texturePaths[TerrainTextureCount] =
    {
        "Assets/Texture/Tile/grass.png",
        "Assets/Texture/Tile/dirt.png",
        "Assets/Texture/Tile/cobble.png",
        "Assets/Texture/Tile/wetland.png"
    };

    // indexがTerrainTextureCount未満の範囲を順に処理する。各回で m_terrainFloorTextures[index]を更新する。SAFE_DELETEを処理する。
    for (std::size_t index = 0; index < TerrainTextureCount; ++index)
    {
        m_terrainFloorTextures[index] = new Texture();

        if (FAILED(m_terrainFloorTextures[index]->Create(texturePaths[index])))
        {
            SAFE_DELETE(m_terrainFloorTextures[index]);
        }
    }

    // whitePixel は whitePixelを保持し、条件を満たすか判定するために使う。
    const unsigned int whitePixel = 0xffffffff;
    m_terrainFloorTextures[TerrainTextureCount] = new Texture();

    if (FAILED(m_terrainFloorTextures[TerrainTextureCount]->Create(
            DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1, &whitePixel)))
    {
        SAFE_DELETE(m_terrainFloorTextures[TerrainTextureCount]);
    }
}

// 地形 床 バッチのリソースを解放する。
void SceneNaraku::ReleaseTerrainFloorBatch()
{
    // 地形 床 Meshesの要素数分を順に処理する。各回で SAFE_DELETEを処理する。
    for (MeshBuffer*& mesh : m_terrainFloorMeshes) SAFE_DELETE(mesh);
    // 地形 床 Texturesの要素数分を順に処理する。各回で SAFE_DELETEを処理する。
    for (Texture*& texture : m_terrainFloorTextures) SAFE_DELETE(texture);
    SAFE_DELETE(m_terrainFloorPS);
    SAFE_DELETE(m_terrainFloorVS);

    // 地形 床 頂点一覧の要素数分を順に処理する。各回で clearを処理する。
    for (std::vector<TerrainFloorVertex>& vertices : m_terrainFloorVertices) vertices.clear();
    m_terrainFloorVertexCounts.fill(0);
}

// 地形 床 バッチを再構築する。
void SceneNaraku::RebuildTerrainFloorBatch()
{
    // quadCapacity は quadCapacityを保持し、条件を満たすか判定するために使う。
    std::size_t quadCapacity = m_ropePoints.size() * 2u + m_layerGates.size();

    // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で quadCapacityを更新する。
    for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
    {
        if (layer.gridWidth < 2 || layer.gridHeight < 2)
        {
            continue;
        }

        quadCapacity += static_cast<std::size_t>(layer.gridWidth - 1) *
            static_cast<std::size_t>(layer.gridHeight - 1) * 2u;
    }

    // 地形 床 Meshesの要素数分を順に処理する。各回で SAFE_DELETEを処理する。
    for (MeshBuffer*& mesh : m_terrainFloorMeshes) SAFE_DELETE(mesh);
    // 地形 床 頂点一覧の要素数分を順に処理する。各回で clearを処理する。
    for (std::vector<TerrainFloorVertex>& vertices : m_terrainFloorVertices) vertices.clear();
    m_terrainFloorVertexCounts.fill(0);

    if (quadCapacity == 0 || m_terrainFloorVS == nullptr || m_terrainFloorPS == nullptr)
    {
        return;
    }

    // batchIndexがTerrainBatchCount未満の範囲を順に処理する。各回で resizeを処理する。desc.pVtxを更新する。
    // batchIndex は batch インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t batchIndex = 0; batchIndex < TerrainBatchCount; ++batchIndex)
    {
        std::vector<TerrainFloorVertex>& vertices = m_terrainFloorVertices[batchIndex];
        vertices.resize(quadCapacity * 6u);
        // desc は descを保持し、条件を満たすか判定するために使う。
        MeshBuffer::Description desc = {};
        desc.pVtx = vertices.data();
        desc.vtxSize = sizeof(TerrainFloorVertex);
        desc.vtxCount = static_cast<UINT>(vertices.size());
        desc.isWrite = true;
        desc.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
        m_terrainFloorMeshes[batchIndex] = new MeshBuffer();

        if (FAILED(m_terrainFloorMeshes[batchIndex]->Create(desc)))
        {
            SAFE_DELETE(m_terrainFloorMeshes[batchIndex]);
            vertices.clear();
        }
    }
}

// 地形 床 Quadを末尾に追加する。
void SceneNaraku::AppendTerrainFloorQuad(
    const DirectX::XMFLOAT3& center,
    const DirectX::XMFLOAT2& size,
    const DirectX::XMFLOAT4& color)
{
    // batchIndex は batch インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t batchIndex = TerrainTextureCount;
    unsigned int& vertexCount = m_terrainFloorVertexCounts[batchIndex];
    std::vector<TerrainFloorVertex>& vertices = m_terrainFloorVertices[batchIndex];

    if (vertexCount + 6u > vertices.size())
    {
        return;
    }

    // half 幅を用意する。
    // halfWidth は half 幅を保持し、関連する処理で状態や値を参照するために使う。
    const float halfWidth = size.x * 0.5f;
    // halfDepth は half 深度を保持し、関連する処理で状態や値を参照するために使う。
    const float halfDepth = size.y * 0.5f;
    const DirectX::XMFLOAT3 up = { 0.0f, 1.0f, 0.0f };
    const TerrainFloorVertex topLeft = { { center.x - halfWidth, center.y, center.z + halfDepth }, up, { 0.0f, 0.0f }, color };
    const TerrainFloorVertex topRight = { { center.x + halfWidth, center.y, center.z + halfDepth }, up, { 1.0f, 0.0f }, color };
    const TerrainFloorVertex bottomLeft = { { center.x - halfWidth, center.y, center.z - halfDepth }, up, { 0.0f, 1.0f }, color };
    const TerrainFloorVertex bottomRight = { { center.x + halfWidth, center.y, center.z - halfDepth }, up, { 1.0f, 1.0f }, color };

    // * destinationを用意する。
    // destination は 移動先を作業値として保持し、処理中に更新する。
    TerrainFloorVertex* destination = vertices.data() + vertexCount;
    destination[0] = topLeft;
    destination[1] = topRight;
    destination[2] = bottomLeft;
    destination[3] = bottomLeft;
    destination[4] = topRight;
    destination[5] = bottomRight;
    vertexCount += 6u;
}

// 地形 床 セルを末尾に追加する。
void SceneNaraku::AppendTerrainFloorCell(
    const DirectX::XMFLOAT3& topLeft,
    const DirectX::XMFLOAT3& topRight,
    const DirectX::XMFLOAT3& bottomLeft,
    const DirectX::XMFLOAT3& bottomRight,
    const DirectX::XMFLOAT3& topLeftNormal,
    const DirectX::XMFLOAT3& topRightNormal,
    const DirectX::XMFLOAT3& bottomLeftNormal,
    const DirectX::XMFLOAT3& bottomRightNormal,
    const DirectX::XMFLOAT4& color,
    int textureId)
{
    // batchIndex は batch インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t batchIndex = static_cast<std::size_t>(std::max(0, std::min(textureId, 3)));
    unsigned int& vertexCount = m_terrainFloorVertexCounts[batchIndex];
    std::vector<TerrainFloorVertex>& vertices = m_terrainFloorVertices[batchIndex];

    if (vertexCount + 6u > vertices.size()) return;

    // aを用意する。
    const TerrainFloorVertex a = { topLeft, topLeftNormal, { 0.0f, 0.0f }, color };
    const TerrainFloorVertex b = { topRight, topRightNormal, { 1.0f, 0.0f }, color };
    const TerrainFloorVertex c = { bottomLeft, bottomLeftNormal, { 0.0f, 1.0f }, color };
    const TerrainFloorVertex d = { bottomRight, bottomRightNormal, { 1.0f, 1.0f }, color };
    // destination は 移動先を作業値として保持し、処理中に更新する。
    TerrainFloorVertex* destination = vertices.data() + vertexCount;
    destination[0] = a;
    destination[1] = b;
    destination[2] = c;
    destination[3] = c;
    destination[4] = b;
    destination[5] = d;
    vertexCount += 6u;
}

// 地形 床 Overlay セルを末尾に追加する。
void SceneNaraku::AppendTerrainFloorOverlayCell(
    const DirectX::XMFLOAT3& topLeft,
    const DirectX::XMFLOAT3& topRight,
    const DirectX::XMFLOAT3& bottomLeft,
    const DirectX::XMFLOAT3& bottomRight,
    const DirectX::XMFLOAT4& color)
{
    // batchIndex は batch インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t batchIndex = TerrainTextureCount;
    unsigned int& vertexCount = m_terrainFloorVertexCounts[batchIndex];
    std::vector<TerrainFloorVertex>& vertices = m_terrainFloorVertices[batchIndex];

    if (vertexCount + 6u > vertices.size()) return;

    // upを用意する。
    const DirectX::XMFLOAT3 up = { 0.0f, 1.0f, 0.0f };
    const TerrainFloorVertex a = { topLeft, up, { 0.0f, 0.0f }, color };
    const TerrainFloorVertex b = { topRight, up, { 1.0f, 0.0f }, color };
    const TerrainFloorVertex c = { bottomLeft, up, { 0.0f, 1.0f }, color };
    const TerrainFloorVertex d = { bottomRight, up, { 1.0f, 1.0f }, color };
    // destination は 移動先を作業値として保持し、処理中に更新する。
    TerrainFloorVertex* destination = vertices.data() + vertexCount;
    destination[0] = a;
    destination[1] = b;
    destination[2] = c;
    destination[3] = c;
    destination[4] = b;
    destination[5] = d;
    vertexCount += 6u;
}

// 地形 床 バッチを描画する。
void SceneNaraku::DrawTerrainFloorBatch(
    const DirectX::XMFLOAT4X4& view,
    const DirectX::XMFLOAT4X4& projection)
{
    if (m_terrainFloorVS == nullptr || m_terrainFloorPS == nullptr)
    {
        return;
    }

    // matrices[2]を用意する。
    // matrices は matricesを保持し、WriteBuffer に渡すときに使う。
    DirectX::XMFLOAT4X4 matrices[2] = { view, projection };
    m_terrainFloorVS->WriteBuffer(0, matrices);
    m_terrainFloorVS->Bind();
    // light は BuildSceneLight から取得した 光。WriteBuffer に渡すときに使う。
    ShaderList::ExtendedLight light = BuildSceneLight();
    m_terrainFloorPS->WriteBuffer(0, &light);
    m_terrainFloorPS->Bind();

    // batchIndexがTerrainBatchCount未満の範囲を順に処理する。各回で Blend モードを設定する。テクスチャを設定する。
    for (std::size_t batchIndex = 0; batchIndex < TerrainBatchCount; ++batchIndex)
    {
        // mesh は メッシュを保持し、条件を満たすか判定するために使う。
        MeshBuffer* mesh = m_terrainFloorMeshes[batchIndex];
        // vertexCount は 頂点 件数を保持し、条件を満たすか判定するために使う。
        const unsigned int vertexCount = m_terrainFloorVertexCounts[batchIndex];

        if (mesh == nullptr || vertexCount == 0 || m_terrainFloorTextures[batchIndex] == nullptr) continue;
        SetBlendMode(batchIndex < TerrainTextureCount ? BLEND_NONE : BLEND_ALPHA);
        m_terrainFloorPS->SetTexture(0, m_terrainFloorTextures[batchIndex]);
        mesh->Write(m_terrainFloorVertices[batchIndex].data());
        mesh->Draw(static_cast<int>(vertexCount));
    }
}

// 敵 Billboard バッチを初期化する。
void SceneNaraku::InitializeEnemyBillboardBatch()
{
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

    // * pixelShaderCodeを用意する。
    // pixelShaderCode は pixel シェーダー Codeを保持し、条件を満たすか判定するために使う。
    const char* pixelShaderCode = R"HLSL(
struct PS_IN {
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
};
Texture2D enemyTexture : register(t0);
SamplerState enemySampler : register(s0);
float4 main(PS_IN input) : SV_TARGET {
    float4 color = enemyTexture.Sample(enemySampler, input.uv) * input.color;
    clip(color.a - 0.01f);
    return color;
})HLSL";

    // 敵 Billboard VSを更新する。
    m_enemyBillboardVS = new VertexShader();

    if (FAILED(m_enemyBillboardVS->Compile(vertexShaderCode)))
    {
        SAFE_DELETE(m_enemyBillboardVS);
    }

    // 敵 Billboard PSを更新する。
    m_enemyBillboardPS = new PixelShader();

    if (FAILED(m_enemyBillboardPS->Compile(pixelShaderCode)))
    {
        SAFE_DELETE(m_enemyBillboardPS);
    }

    // * texturePaths[]を用意する。
    // texturePaths は テクスチャ Pathsを保持し、条件を満たすか判定するために使う。
    const char* texturePaths[] =
    {
        "Assets/Enemy/skeleton.png",
        "Assets/Enemy/monster.png",
    };

    // m_enemyTexturesの要素数分を順に処理する。各回で m_enemyTextures[index]を更新する。SAFE_DELETEを処理する。
    for (std::size_t index = 0; index < m_enemyTextures.size(); ++index)
    {
        m_enemyTextures[index] = new Texture();

        if (FAILED(m_enemyTextures[index]->Create(texturePaths[index])))
        {
            SAFE_DELETE(m_enemyTextures[index]);
        }
    }
}

// 敵 Billboard バッチのリソースを解放する。
void SceneNaraku::ReleaseEnemyBillboardBatch()
{
    SAFE_DELETE(m_enemyBillboardMesh);
    SAFE_DELETE(m_enemyBillboardPS);
    SAFE_DELETE(m_enemyBillboardVS);

    // 敵 Texturesの要素数分を順に処理する。各回で SAFE_DELETEを処理する。
    for (Texture*& texture : m_enemyTextures)
    {
        SAFE_DELETE(texture);
    }

    m_enemyBillboardVertices.clear();
    m_enemyBillboardVertexCount = 0;
}

// 敵 Billboard バッチを再構築する。
void SceneNaraku::RebuildEnemyBillboardBatch()
{
    SAFE_DELETE(m_enemyBillboardMesh);
    m_enemyBillboardVertices.clear();
    m_enemyBillboardVertexCount = 0;

    if (m_enemies.empty() || m_enemyBillboardVS == nullptr ||
        m_enemyBillboardPS == nullptr ||
        (m_enemyTextures[0] == nullptr && m_enemyTextures[1] == nullptr))
    {
        return;
    }

    // resizeを処理する。
    m_enemyBillboardVertices.resize(m_enemies.size() * 6u);
    // desc は descを保持し、条件を満たすか判定するために使う。
    MeshBuffer::Description desc = {};
    desc.pVtx = m_enemyBillboardVertices.data();
    desc.vtxSize = sizeof(EnemyBillboardVertex);
    desc.vtxCount = static_cast<UINT>(m_enemyBillboardVertices.size());
    desc.isWrite = true;
    desc.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;

    // 敵 Billboard メッシュを更新する。
    m_enemyBillboardMesh = new MeshBuffer();

    if (FAILED(m_enemyBillboardMesh->Create(desc)))
    {
        SAFE_DELETE(m_enemyBillboardMesh);
        m_enemyBillboardVertices.clear();
    }
}

// 敵 Billboard バッチを描画する。
void SceneNaraku::DrawEnemyBillboardBatch(
    const DirectX::XMFLOAT4X4& view,
    const DirectX::XMFLOAT4X4& projection,
    EnemyType enemyType,
    Texture* texture)
{
    using namespace DirectX;

    // 条件 (m_enemyBillboardMesh == nullptr || m_enemyBillboardVS == nullptr || m_enemyBillbo など を確認する。
    if (m_enemyBillboardMesh == nullptr || m_enemyBillboardVS == nullptr ||
        m_enemyBillboardPS == nullptr || texture == nullptr)
    {
        return;
    }

    // billboard 幅を用意する。
    // billboardWidth は billboard 幅を保持し、XMMatrixScaling に渡すときに使う。
    constexpr float billboardWidth = 2.4f;
    // billboardHeight は billboard 高さを保持し、ToWorld3D に渡すときに使う。
    constexpr float billboardHeight = 2.4f;
    // viewMatrix は XMMatrixTranspose から取得した ビュー Matrix。XMMatrixInverse に渡すときに使う。
    const XMMATRIX viewMatrix = XMMatrixTranspose(XMLoadFloat4x4(&view));
    // billboard は XMMatrixInverse から取得した billboard。処理に合わせて更新する。
    XMMATRIX billboard = XMMatrixInverse(nullptr, viewMatrix);
    billboard.r[3] = XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f);
    // cameraForward は GetCameraForward から取得した カメラ Forward。Dot に渡すときに使う。
    const Vec2 cameraForward = GetCameraForward();
    // cameraRight は GetCameraRight から取得した カメラ Right。Dot に渡すときに使う。
    const Vec2 cameraRight = GetCameraRight();

    // 敵 Billboard 頂点 件数を更新する。
    m_enemyBillboardVertexCount = 0;

    // 敵一覧の要素数分を順に処理する。各回で XMStoreFloat3を処理する。destination[0]を更新する。
    for (const EnemyState& enemy : m_enemies)
    {
        if (!enemy.alive || enemy.type != enemyType || HasCombatVisual(enemy.visualAttackId, enemy.visualAttackFrame) ||
            m_enemyBillboardVertexCount + 6u > m_enemyBillboardVertices.size())
        {
            continue;
        }

        // 中心を用意する。
        // center は ToWorld3D から取得した 中心。XMMatrixTranslation に渡すときに使う。
        const XMFLOAT3 center = ToWorld3D(
            enemy.pos,
            enemy.depth,
            billboardHeight * 0.5f);
        // world は worldを保持し、XMVector3TransformCoord に渡すときに使う。
        const XMMATRIX world =
            XMMatrixScaling(billboardWidth, billboardHeight, 1.0f) *
            billboard *
            XMMatrixTranslation(center.x, center.y, center.z);

        // attackingを用意する。
        // attacking は attackingのフラグ。GetCharacterFrameSequence に渡す判定値として使う。
        const bool attacking = enemy.telegraphTimer > 0.0f || enemy.chargeTimer > 0.0f;
        const float animationFps = attacking ? kEnemyAttackAnimationFps : kEnemyMoveAnimationFps;
        // sequence は GetCharacterFrameSequence から取得した sequence。後続の計算や参照に使う。
        const CharacterFrameSequence sequence = GetCharacterFrameSequence(
            Dot(enemy.facing, cameraRight),
            Dot(enemy.facing, cameraForward),
            enemy.moving || attacking);
        // sequenceFrame は sequence フレームを保持し、配列や一覧の参照位置を指定する。
        const int sequenceFrame =
            static_cast<int>(m_characterAnimationTime * animationFps) % sequence.count;
        // frame は フレームを保持し、関連する処理で状態や値を参照するために使う。
        const int frame = sequence.frames[sequenceFrame];
        // frameX は フレーム X座標を保持し、関連する処理で状態や値を参照するために使う。
        const int frameX = frame % kCharacterSpriteColumns;
        // frameY は フレーム Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const int frameY = frame / kCharacterSpriteColumns;
        const float uvLeft = static_cast<float>(
            sequence.mirror ? frameX + 1 : frameX) / static_cast<float>(kCharacterSpriteColumns);
        const float uvRight = static_cast<float>(
            sequence.mirror ? frameX : frameX + 1) / static_cast<float>(kCharacterSpriteColumns);
        const float uvTop = static_cast<float>(frameY) / static_cast<float>(kCharacterSpriteRows);
        const float uvBottom = static_cast<float>(frameY + 1) / static_cast<float>(kCharacterSpriteRows);
        // sceneLight は CalculateSceneLightColor から取得した シーン 光。後続の計算や参照に使う。
        const XMFLOAT3 sceneLight = CalculateSceneLightColor(enemy.pos, enemy.depth, center.y);
        // lightColor は 光 色を保持し、関連する処理で状態や値を参照するために使う。
        const XMFLOAT4 lightColor = { sceneLight.x, sceneLight.y, sceneLight.z, 1.0f };

        // topLeftを用意する。
        // topLeft は topLeftを保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 topLeft = {};
        // topRight は topRightを保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 topRight = {};
        // bottomLeft は bottomLeftを保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 bottomLeft = {};
        // bottomRight は bottomRightを保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 bottomRight = {};
        XMStoreFloat3(&topLeft, XMVector3TransformCoord(XMVectorSet(-0.5f, 0.5f, 0.0f, 1.0f), world));
        XMStoreFloat3(&topRight, XMVector3TransformCoord(XMVectorSet(0.5f, 0.5f, 0.0f, 1.0f), world));
        XMStoreFloat3(&bottomLeft, XMVector3TransformCoord(XMVectorSet(-0.5f, -0.5f, 0.0f, 1.0f), world));
        XMStoreFloat3(&bottomRight, XMVector3TransformCoord(XMVectorSet(0.5f, -0.5f, 0.0f, 1.0f), world));

        // * destinationを用意する。
        // destination は 移動先を作業値として保持し、処理中に更新する。
        EnemyBillboardVertex* destination =
            m_enemyBillboardVertices.data() + m_enemyBillboardVertexCount;
        destination[0] = { topLeft, { uvLeft, uvTop }, lightColor };
        destination[1] = { topRight, { uvRight, uvTop }, lightColor };
        destination[2] = { bottomLeft, { uvLeft, uvBottom }, lightColor };
        destination[3] = { bottomLeft, { uvLeft, uvBottom }, lightColor };
        destination[4] = { topRight, { uvRight, uvTop }, lightColor };
        destination[5] = { bottomRight, { uvRight, uvBottom }, lightColor };
        m_enemyBillboardVertexCount += 6u;
    }

    // 条件 (m_enemyBillboardVertexCount == 0) を確認する。
    if (m_enemyBillboardVertexCount == 0)
    {
        return;
    }

    // matrices[2]を用意する。
    // matrices は matricesを保持し、WriteBuffer に渡すときに使う。
    XMFLOAT4X4 matrices[2] = { view, projection };
    m_enemyBillboardVS->WriteBuffer(0, matrices);
    m_enemyBillboardVS->Bind();
    m_enemyBillboardPS->SetTexture(0, texture);
    m_enemyBillboardPS->Bind();
    m_enemyBillboardMesh->Write(m_enemyBillboardVertices.data());

    // Culling モードを設定する。
    SetCullingMode(D3D11_CULL_NONE);
    SetBlendMode(BLEND_ALPHA);
    SetSamplerState(SAMPLER_POINT);
    m_enemyBillboardMesh->Draw(static_cast<int>(m_enemyBillboardVertexCount));
    SetSamplerState(SAMPLER_LINEAR);
}
