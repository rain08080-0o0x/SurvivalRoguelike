/**
 * @file SceneNaraku.World.cpp
 * @brief 潜行構造の生成、地上・エリア構築、および画面遷移を実装します。
 *
 * SceneNarakuImplementation.h の内部定数と乱数状態を共有して実装します。
 */

#include "SceneNarakuImplementation.h"
using namespace SceneNarakuImplementation;

// Dive 実行時 状態を初期状態に戻す。
void SceneNaraku::ResetDiveRuntimeState(int preservedMoney)
{
    m_player = PlayerState();
    m_webClimbing = m_webWallMoved = false;
    m_player.hp = GetMaxHp();
    m_player.stamina = GetMaxStamina();
    m_player.mental = GetMaxMental();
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
    m_groundRelics.clear();
    m_runRelicAcquisitionDepths.clear();
    m_groundFoods.clear();
    m_miningPoints.clear();
    m_fishingPoints.clear();
    m_enemies.clear();
    m_enemyHpBarTimers.clear();
    m_attackHitEffects.clear();
    m_damageNumbers.clear();
    m_damageNumberSequence = 0;
    m_jumpEffects.clear();
    m_characterAnimationTime = 0.0f;
    m_floorRegions.clear();
    m_ropePoints.clear();
    m_layerGates.clear();
    m_areas.clear();
    m_currentAreaIndex = -1;
    m_discoveredGateIndex = -1;
    m_activeRope = -1;
    m_ropeProgress = 0.0f;
    m_pins.clear();
    m_surfaceFacilities.clear();
    m_messages.clear();
    m_centerNotification.clear();
    m_centerNotificationTimer = 0.0f;
    m_loadingSourceGateIndex = -1;
    m_loadingHorizontalDestinationAreaIndex = -1;
    m_loadingHorizontalDirection = -1;
    m_loadingHorizontalLateralPosition = 0.0f;
    m_horizontalTransitionLocked = false;
    m_pendingUninsuredGateIndex = -1;
    m_uninsuredDescentAcceptedThisDive = false;
    m_loadingStep = 0;
    m_loadingProgress = 0.0f;
    m_loadingStatus.clear();
    m_generationFailureSummary.clear();
    m_generationFailureDetail.clear();
    m_openGenerationFailurePopup = false;
    m_transitionSourceGateIndex = -1;
    m_transitionDestinationAreaIndex = -1;
    m_transitionDestinationGateIndex = -1;
    m_layerTransitionProgress = 0.0f;
    m_layerTransitionVisualOffset = 0.0f;
    m_layerTransitionAscending = false;
    m_heavyRunNotificationShown = false;
    m_weightWarningTimer = 0.0f;
    m_shiftHold = 0.0f;
    m_shiftPendingStep = false;
    m_shiftWasPressed = false;
    m_shiftRunCommitted = false;
    m_qHoldTime = 0.0f;
    m_qWasPressed = false;
    m_qLongTriggered = false;
    m_upperLoadWardTimer = 0.0f;
    m_upperLoadVisionTimer = 0.0f;
    m_upperLoadVisionOcclusion = 0.0f;
    m_upperLoadFifthTimer = 0.0f;
    m_upperLoadFifthDamageRatio = 0.0f;
    m_upperLoadFifthDamageCooldown = 0.0f;
    m_miningSenseTimer = 0.0f;
    m_movementExpByDepth.fill(0.0f);
    m_cameraShakeTimer = 0.0f;
    m_miningTimer = 0.0f;
    m_miningDuration = kMiningTime;
    m_miningIndex = -1;
    m_fishingPhase = FishingPhase::None;
    m_fishingPointIndex = -1;
    m_fishingTimer = 0.0f;
    m_foodUseTimer = 0.0f;
    m_usingHeatedFood = false;
    m_unknownWeaponChargeTimer = 0.0f;
    m_unknownWeaponFiredThisHold = false;
    m_cookingTimer = 0.0f;
    m_cookingPreviousHp = 0.0f;
    m_cookingTarget = CookingTarget::None;
    m_cookingBottleIndex = -1;
    m_pendingWaterFlags = NarakuMap::CellAttributeNone;
    m_selectedInventory = -1;
    m_mapScrollOffset = { 0.0f, 0.0f };
    m_mode = Mode::Explore;
    m_result = RunResult();
    m_pendingDeathCause = DeathCause::Other;
    m_pendingRelicDepth = 0.0f;
    m_pendingRelicMiningIndex = -1;
    m_money = preservedMoney;

}
// RestoreWeeklyRun の条件を判定して結果を返す。
bool SceneNaraku::RestoreWeeklyRun()
{
#if !defined(NARAKU_EDITOR_BUILD)
    if (!m_weeklyAreas.empty())
    {
        m_areas = m_weeklyAreas;
        // start は find_if から取得した 開始。後続処理を続けられるか判定するために使う。
        const auto start = std::find_if(m_areas.begin(), m_areas.end(),
            [](const AreaState& area) { return area.canReturn && area.generated; });
        if (start != m_areas.end())
        {
            // startAreaIndex は 開始 エリア インデックスを保持し、一覧から対象を特定するために使う。
            const int startAreaIndex = static_cast<int>(std::distance(m_areas.begin(), start));
            ActivateArea(startAreaIndex, false);
            m_player.pos = m_startPoint;
            m_player.depth = m_startDepth;
            m_player.floorLayerId = m_startLayerId;
            m_player.previousDepth = m_player.depth;
            m_player.feetWorldY = GetGroundWorldY(
                m_player.pos, m_player.depth, m_player.floorLayerId);
            m_player.previousWorldY = m_player.feetWorldY;
            m_player.peakFeetWorldY = m_player.feetWorldY;
            m_player.lastSafeGroundPos = m_player.pos;
            m_player.lastSafeGroundDepth = m_player.depth;
            m_player.lastSafeGroundLayerId = m_player.floorLayerId;
            m_player.hasSafeGroundPos = true;
            EnsureQuestBoard();
            return true;
        }

        m_weeklyAreas.clear();
        m_areas.clear();
    }
#endif
    return false;
}
// Runを初期状態に戻す。
bool SceneNaraku::ResetRun(bool generateCompleteEditorPreview)
{
#if !defined(NARAKU_EDITOR_BUILD)
    (void)generateCompleteEditorPreview;
#endif
    // keepMoney は keep 所持金を保持し、ResetDiveRuntimeState に渡すときに使う。
    int keepMoney = m_money;
    // generated は generatedのフラグ。条件分岐の切り替えに使う。
    bool generated = false;
    // mapError は マップ エラーを保持し、条件を満たすか判定するために使う。
    std::string mapError;

    // Environment_Modelsを読み込む。
    LoadEnvironmentModels();

#if !defined(NARAKU_EDITOR_BUILD)
    CaptureWeeklyWorld();

    if (m_weekResetPending)
    {
        m_weeklyAreas.clear();
        m_weekResetPending = false;
    }

    m_diveWorldSeed = m_weekSeed;
#endif

    // Dive 実行時 状態を初期状態に戻す。
    ResetDiveRuntimeState(keepMoney);

#if defined(NARAKU_EDITOR_BUILD)
    // preview は LoadEditorPreviewConfiguration から取得した preview。後続処理を続けられるか判定するために使う。
    const EditorPreviewConfiguration preview = LoadEditorPreviewConfiguration();
    SeedRuntimeRandom(preview.seed);
#else
    SeedRuntimeRandom(m_weekSeed);
#endif

    // 条件 (RestoreWeeklyRun()) を確認する。
    if (RestoreWeeklyRun())
    {
        return true;
    }


    // 条件 (!BuildDiveStructure()) を確認する。
    if (!BuildDiveStructure())
    {
        ReportGenerationFailure(
            u8"15段階の接続構成を生成できませんでした。",
            u8"各段階のエリア数と層間出入口数を満たす接続構成が、最大試行回数内に作成できませんでした。");
        m_mode = Mode::Home;
        return false;
    }

    // initial エリア インデックスを用意する。
    // initialAreaIndex は initial エリア インデックスを保持し、一覧から対象を特定するために使う。
    int initialAreaIndex = -1;

    // areaIndexがstatic_cast<int>(m_areas.size())未満の範囲を順に処理する。各回で initial エリア インデックスを更新する。
    // areaIndex は エリア インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int areaIndex = 0; areaIndex < static_cast<int>(m_areas.size()); ++areaIndex)
    {
        if (m_areas[areaIndex].canReturn) initialAreaIndex = areaIndex;
#if defined(NARAKU_EDITOR_BUILD)
        if (!preview.spawnAtReturnArea &&
            m_areas[areaIndex].depth == preview.depth &&
            m_areas[areaIndex].sublayer == preview.sublayer &&
            m_areas[areaIndex].areaNumber == preview.area)
        {
            initialAreaIndex = areaIndex;
            break;
        }
#endif
    }

    // areaIndexがstatic_cast<int>(m_areas.size())未満の範囲を順に処理する。各回で 現在 エリア インデックスを更新する。generatedを更新する。
    // areaIndex は エリア インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int areaIndex = 0; areaIndex < static_cast<int>(m_areas.size()); ++areaIndex)
    {
        if (areaIndex != initialAreaIndex) continue;
        m_currentAreaIndex = areaIndex;
        // entryCount は entry 件数を保持し、条件を満たすか判定するために使う。
        int entryCount = 0;
        // exitCount は exit 件数を保持し、条件を満たすか判定するために使う。
        int exitCount = 0;

        // m_areas[areaIndex].plannedGatesの要素数分を順に処理する。
        for (const PlannedLayerGate& gate : m_areas[areaIndex].plannedGates)
            gate.isEntry ? ++entryCount : ++exitCount;
        // generationContext は generation コンテキストを保持し、条件を満たすか判定するために使う。
        const NarakuStageGenerator::AreaGenerationContext generationContext = {
            m_areas[areaIndex].depth, m_areas[areaIndex].sublayer, m_areas[areaIndex].areaNumber };
#if !defined(NARAKU_EDITOR_BUILD)
        // generated4x4MapPath は generated4x4 マップ パスを保持し、条件を満たすか判定するために使う。
        constexpr const wchar_t* generated4x4MapPath = L"Assets/Maps/generated_naraku_map_4x4.json";
#endif
        // attemptがkMapGenerationMaxAttempts未満の範囲を順に処理する。各回で generatedを更新する。現在 マップ パスを設定する。
        for (int attempt = 0; attempt < kMapGenerationMaxAttempts; ++attempt)
        {
#if defined(NARAKU_EDITOR_BUILD)
            if (NarakuStageGenerator::GenerateFixed4x4AreaMapData(
                    m_runtimeMap, entryCount, exitCount, m_areas[areaIndex].canReturn, &generationContext, &mapError))
#else
            if (NarakuStageGenerator::GenerateFixed4x4AreaMap(
                    generated4x4MapPath, entryCount, exitCount, m_areas[areaIndex].canReturn, &generationContext, &mapError) &&
                NarakuMap::LoadMap(generated4x4MapPath, m_runtimeMap, &mapError))
#endif
            {
                generated = true;
#if !defined(NARAKU_EDITOR_BUILD)
                NarakuMap::SetCurrentMapPath(generated4x4MapPath);
#endif
                break;
            }
        }

        break;
    }

    // 条件 (!generated) を確認する。
    if (!generated)
    {
        // summary は summaryを保持し、ReportGenerationFailure に渡すときに使う。
        std::ostringstream summary;

        if (m_currentAreaIndex >= 0 && m_currentAreaIndex < static_cast<int>(m_areas.size()))
        {
            const AreaState& failedArea = m_areas[static_cast<std::size_t>(m_currentAreaIndex)];
            summary << u8"初期エリアの生成に失敗しました: 第" << failedArea.depth << u8"層 "
                << GetSublayerName(failedArea.sublayer) << u8" エリア" << failedArea.areaNumber;
        }
        else
        {
            summary << u8"開始エリアを特定できませんでした。";
        }

        ReportGenerationFailure(summary.str(), mapError);
        m_mode = Mode::Home;
        return false;
    }

    // auto Fall 開始 高さを更新する。
    m_autoFallStartHeight = m_runtimeMap.autoFallStartHeight;
    m_worldHalfSize = 1.0f;

    // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で ワールド Half サイズを更新する。
    for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
    {
        if (layer.previewOnly) continue;
        // halfWidth は half 幅を保持し、関連する処理で状態や値を参照するために使う。
        const float halfWidth = static_cast<float>(layer.gridWidth - 1) * layer.cellSize * 0.5f;
        // halfHeight は half 高さを保持し、関連する処理で状態や値を参照するために使う。
        const float halfHeight = static_cast<float>(layer.gridHeight - 1) * layer.cellSize * 0.5f;
        m_worldHalfSize = std::max(m_worldHalfSize, std::fabs(layer.center.x) + halfWidth);
        m_worldHalfSize = std::max(m_worldHalfSize, std::fabs(layer.center.z) + halfHeight);
    }

    // get レイヤー 深度 By IDを用意する。
    // getLayerDepthById は get レイヤー 深度 By IDを保持し、関連する処理で状態や値を参照するために使う。
    auto getLayerDepthById = [this](int layerId) -> float
    {
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, layerId);
        return (layerIndex >= 0) ? m_runtimeMap.terrainLayers[layerIndex].layerDepth : 0.0f;
    };

    // get 床 色を用意する。
    // getFloorColor は get 床 色を保持し、関連する処理で状態や値を参照するために使う。
    auto getFloorColor = [](int textureId) -> DirectX::XMFLOAT4
    {
        // (textureId) に応じて 1 と 2 と 3 と 既定値 などの処理を振り分ける。
        switch (textureId)
        {
        case 1: return { 0.42f, 0.33f, 0.20f, 0.20f };
        case 2: return { 0.25f, 0.36f, 0.55f, 0.28f };
        case 3: return { 0.25f, 0.45f, 0.36f, 0.24f };
        default: return { 0.18f, 0.45f, 0.30f, 0.18f };
        }
    };

    // 開始 地点を更新する。
    m_startPoint = { m_runtimeMap.playerStartPoint.xz.x, m_runtimeMap.playerStartPoint.xz.z };
    m_startDepth = getLayerDepthById(m_runtimeMap.playerStartPoint.layerId);
    m_startLayerId = m_runtimeMap.playerStartPoint.layerId;
    m_returnPoint = m_startPoint;
    m_returnDepth = m_startDepth;
    m_returnLayerId = m_startLayerId;

    // m_player.posを更新する。
    m_player.pos = m_startPoint;
    m_player.depth = m_startDepth;
    m_player.floorLayerId = m_startLayerId;
    m_player.previousDepth = m_startDepth;
    m_player.facing = { 0.0f, 1.0f };
    m_player.feetWorldY = GetGroundWorldY(
        m_player.pos, m_player.depth, m_player.floorLayerId);
    m_player.peakFeetWorldY = m_player.feetWorldY;

    // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で push_backを処理する。
    for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
    {
        if (layer.previewOnly) continue;
        if (layer.gridWidth < 2 || layer.gridHeight < 2)
        {
            continue;
        }

        // 幅を用意する。
        // width は 幅を保持し、関連する処理で状態や値を参照するために使う。
        const float width = static_cast<float>(layer.gridWidth - 1) * layer.cellSize;
        // height は 高さを保持し、関連する処理で状態や値を参照するために使う。
        const float height = static_cast<float>(layer.gridHeight - 1) * layer.cellSize;
        m_floorRegions.push_back({
            { layer.center.x, layer.center.z },
            { width * 0.5f, height * 0.5f },
            layer.layerDepth,
            getFloorColor(layer.groundTextureId),
            layer.id });
    }

    // m_runtimeMap.ropesの要素数分を順に処理する。各回で push_backを処理する。
    for (const NarakuMap::RopePoint& rope : m_runtimeMap.ropes)
    {
        // topIndex は top インデックスを保持し、配列や一覧の参照位置を指定する。
        const int topIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, rope.topLayerId);
        // bottomIndex は bottom インデックスを保持し、配列や一覧の参照位置を指定する。
        const int bottomIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, rope.bottomLayerId);

        if (topIndex < 0 || bottomIndex < 0)
        {
            continue;
        }

        // push_backを処理する。
        m_ropePoints.push_back({
            { rope.topXZ.x, rope.topXZ.z },
            { rope.bottomXZ.x, rope.bottomXZ.z },
            m_runtimeMap.terrainLayers[topIndex].layerDepth,
            m_runtimeMap.terrainLayers[bottomIndex].layerDepth,
            rope.topLayerId,
            rope.bottomLayerId });
    }

    // m_runtimeMap.layerGatesの要素数分を順に処理する。各回で runtimeGate.isEntryを更新する。runtimeGate.ropePosを更新する。
    for (const NarakuMap::LayerGatePoint& gate : m_runtimeMap.layerGates)
    {
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, gate.layerId);

        if (layerIndex < 0)
        {
            continue;
        }

        // runtimeGate は runtimeGateを作業値として保持し、処理中に更新する。
        LayerGateState runtimeGate;
        runtimeGate.isEntry = gate.isEntry;
        runtimeGate.ropePos = { gate.ropeXZ.x, gate.ropeXZ.z };
        runtimeGate.loadPos = { gate.loadXZ.x, gate.loadXZ.z };
        runtimeGate.depth = m_runtimeMap.terrainLayers[layerIndex].layerDepth;
        m_layerGates.push_back(runtimeGate);
    }

    // 条件 (!AssignPlannedGates(m_currentAreaIndex)) を確認する。
    if (!AssignPlannedGates(m_currentAreaIndex))
    {
        const AreaState& failedArea = m_areas[static_cast<std::size_t>(m_currentAreaIndex)];
        // summary は summaryを保持し、ReportGenerationFailure に渡すときに使う。
        std::ostringstream summary;
        summary << u8"層間出入口の割り当てに失敗しました: 第" << failedArea.depth << u8"層 "
            << GetSublayerName(failedArea.sublayer) << u8" エリア" << failedArea.areaNumber;
        ReportGenerationFailure(summary.str(), u8"生成された層間出入口の数または入口・出口の種別が、接続計画と一致しません。");
        m_mode = Mode::Home;
        return false;
    }

    // fallback Relic インデックスを用意する。
    // fallbackRelicIndex は fallback Relic インデックスを保持し、配列や一覧の参照位置を指定する。
    int fallbackRelicIndex = 0;

    // m_runtimeMap.miningPointsの要素数分を順に処理する。各回で runtimePoint.posを更新する。runtimePoint.visualTypeを更新する。
    for (const NarakuMap::MiningPoint& point : m_runtimeMap.miningPoints)
    {
        if (!point.enabled)
        {
            continue;
        }

        // 実行時 地点を用意する。
        // runtimePoint は runtime 地点を作業値として保持し、処理中に更新する。
        MiningPoint runtimePoint;
        runtimePoint.pos = { point.xz.x, point.xz.z };
        runtimePoint.visualType = point.visualType;
        runtimePoint.discovered = point.discovered;
        /** 再潜行ごとに採掘状態を初期化し、今回の潜行中だけ更新します。 */
        runtimePoint.mined = false;
        runtimePoint.depth = getLayerDepthById(point.layerId);
        runtimePoint.relicName = point.relicName.empty() ? kRelicNames[fallbackRelicIndex % 8] : point.relicName;

        ++fallbackRelicIndex;
        m_miningPoints.push_back(runtimePoint);
    }

    // 出現 敵一覧 For 現在 エリアを処理する。
    SpawnEnemiesForCurrentArea();
    RebuildTerrainFloorBatch();
    RebuildEnemyBillboardBatch();
    AddMessage(u8"奈落塔を開始しました。");

    if (generated)
    {
        AreaState& startArea = m_areas[m_currentAreaIndex];
        startArea.generated = true;
        startArea.firstAreaExpAwarded = true;
        startArea.firstAreaRewardAwarded = true;
        m_result.firstAreaCount = 1;
        AwardExp(static_cast<int>(100.0f * GetDepthExpMultiplier(1)));
        SaveCurrentAreaState();
#if defined(NARAKU_EDITOR_BUILD)
        if (generateCompleteEditorPreview)
        {
            // previewStartArea は preview 開始 エリアを保持し、条件を満たすか判定するために使う。
            const int previewStartArea = m_currentAreaIndex;

            // previewAreaがstatic_cast<int>(m_areas.size())未満の範囲を順に処理する。各回で モードを更新する。ReportGenerationFailureを処理する。
            for (int previewArea = 0; previewArea < static_cast<int>(m_areas.size()); ++previewArea)
            {
                if (previewArea == previewStartArea) continue;
                // previewError は preview エラーを保持し、条件を満たすか判定するために使う。
                std::string previewError;

                if (!GeneratePlannedArea(previewArea, previewError))
                {
                    m_mode = Mode::Home;
                    const AreaState& failedArea = m_areas[static_cast<std::size_t>(previewArea)];
                    // failure は failureを保持し、ReportGenerationFailure に渡すときに使う。
                    std::ostringstream failure;
                    failure << u8"生成プレビュー失敗: 第" << failedArea.depth << u8"層 "
                        << GetSublayerName(failedArea.sublayer) << u8" エリア" << failedArea.areaNumber
                        << " / seed=" << preview.seed;
                    ReportGenerationFailure(failure.str(), previewError);
                    return false;
                }
            }

            ActivateArea(previewStartArea, false);
            m_player.pos = m_startPoint;
            m_player.depth = m_startDepth;
            m_player.floorLayerId = m_startLayerId;
            m_player.feetWorldY = GetGroundWorldY(
                m_player.pos, m_player.depth, m_player.floorLayerId);
        }
#endif
    }

    EnsureQuestBoard();

    if (!generated)
    {
        m_mode = Mode::Home;
    }

    return generated;
}

// Dive_Structureを組み立てる。
bool SceneNaraku::BuildDiveStructure()
{
    // stageCount は ステージ 件数を保持し、条件を満たすか判定するために使う。
    constexpr int stageCount = 15;
    // maximumGatesPerArea は 最大 Gates Per エリアを保持し、関連する処理で状態や値を参照するために使う。
    constexpr int maximumGatesPerArea = 4;
    // maximumGatesPerBaseArea は 最大 Gates Per Base エリアを保持し、関連する処理で状態や値を参照するために使う。
    constexpr int maximumGatesPerBaseArea = 3;
    // maximumAttempts は 最大 Attemptsを保持し、関連する処理で状態や値を参照するために使う。
    constexpr int maximumAttempts = 2000;

    // プレビューを用意する。
    // preview は LoadEditorPreviewConfiguration から取得した preview。後続の計算や参照に使う。
    const EditorPreviewConfiguration preview = LoadEditorPreviewConfiguration();

    // attemptがmaximumAttempts未満の範囲を順に処理する。各回で clearを処理する。emplace_backを処理する。
    for (int attempt = 0; attempt < maximumAttempts; ++attempt)
    {
        m_areas.clear();
        // stageAreas は ステージ Areasを保持し、find に渡すときに使う。
        std::array<std::vector<int>, stageCount> stageAreas;

        // stageがstageCount未満の範囲を順に処理する。各回で emplace_backを処理する。area.depthを更新する。
        // stage は ステージを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int stage = 0; stage < stageCount; ++stage)
        {
            // configuredAreaCount は configured エリア 件数を保持し、処理対象の数や範囲を決めるために使う。
            const int configuredAreaCount = preview.areaCounts[static_cast<std::size_t>(stage)];
            // areaCount は エリア 件数を保持し、処理対象の数や範囲を決めるために使う。
            const int areaCount = configuredAreaCount == 2 || configuredAreaCount == 4
                ? configuredAreaCount : (RandomInt(0, 1) == 0 ? 2 : 4);
            // numberがareaCount未満の範囲を順に処理する。各回で emplace_backを処理する。area.depthを更新する。
            // number は numberを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int number = 0; number < areaCount; ++number)
            {
                // areaIndex はこの時点での m_areas の要素数。要素の選択や反復の上限を決めるために保持する。
                const int areaIndex = static_cast<int>(m_areas.size());
                m_areas.emplace_back();
                AreaState& area = m_areas.back();
                area.depth = stage / 3 + 1;
                area.sublayer = stage % 3;
                area.areaNumber = number + 1;
                area.horizontalGridX = areaCount == 2 ? number : number % 2;
                area.horizontalGridZ = areaCount == 2 ? 0 : number / 2;
                stageAreas[stage].push_back(areaIndex);
            }

            // stageAreas[stage]の要素数分を順に処理する。各回で source.horizontalNeighbors[1]を更新する。source.horizontalNeighbors[3]を更新する。
            for (int first : stageAreas[stage])
            {
                // stageAreas[stage]の要素数分を順に処理する。各回で source.horizontalNeighbors[1]を更新する。source.horizontalNeighbors[3]を更新する。
                for (int second : stageAreas[stage])
                {
                    if (first == second) continue;
                    AreaState& source = m_areas[static_cast<size_t>(first)];
                    const AreaState& destination = m_areas[static_cast<size_t>(second)];
                    // dx は dxを保持し、条件を満たすか判定するために使う。
                    const int dx = destination.horizontalGridX - source.horizontalGridX;
                    // dz は dzを保持し、条件を満たすか判定するために使う。
                    const int dz = destination.horizontalGridZ - source.horizontalGridZ;

                    if (dx == 1 && dz == 0) source.horizontalNeighbors[1] = second;
                    else if (dx == -1 && dz == 0) source.horizontalNeighbors[3] = second;
                    else if (dx == 0 && dz == 1) source.horizontalNeighbors[2] = second;
                    else if (dx == 0 && dz == -1) source.horizontalNeighbors[0] = second;
                }
            }
        }

        // 開始 エリア インデックスを用意する。
        // startAreaIndex は 開始 エリア インデックスを保持し、配列や一覧の参照位置を指定する。
        const int startAreaIndex = stageAreas[0][RandomInt(0, static_cast<int>(stageAreas[0].size()) - 1)];
        m_areas[startAreaIndex].canReturn = true;
        // nextConnectionId は 次 Connection IDを作業値として保持し、処理中に更新する。
        int nextConnectionId = 1;
        // failed は failedのフラグ。条件分岐の切り替えに使う。
        bool failed = false;

        // shuffledIndicesを用意する。
        const auto shuffledIndices = [](int count)
        {
            std::vector<int> result(static_cast<std::size_t>(count));

            // indexがcount未満の範囲を順に処理する。各回で result[static_cast<std::size_t>(index)]を更新する。
            // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int index = 0; index < count; ++index) result[static_cast<std::size_t>(index)] = index;
            // 継続条件 index > 0 を満たす間繰り返す。各回で swapを処理する。
            for (int index = count - 1; index > 0; --index)
            {
                // swapIndex は swap インデックスを保持し、配列や一覧の参照位置を指定する。
                const int swapIndex = RandomInt(0, index);
                std::swap(result[static_cast<std::size_t>(index)], result[static_cast<std::size_t>(swapIndex)]);
            }

            return result;
        };

        // 継続条件 stage < stageCount - 1 && !failed を満たす間繰り返す。各回で clearを処理する。push_backを処理する。
        for (int stage = 0; stage < stageCount - 1 && !failed; ++stage)
        {
            // upperCount は upper 件数を保持し、配列や一覧の参照位置を指定する。
            const int upperCount = static_cast<int>(stageAreas[stage].size());
            // lowerCount は lower 件数を保持し、配列や一覧の参照位置を指定する。
            const int lowerCount = static_cast<int>(stageAreas[stage + 1].size());
            // edges は edgesの一覧。対応する要素を取り出すときや順番に処理するときに使う。
            std::vector<std::pair<int, int>> edges;

            // 条件 (stage == 0) を確認する。
            if (stage == 0)
            {
                // edgeCount は edge 件数を保持し、処理対象の数や範囲を決めるために使う。
                const int edgeCount = upperCount + lowerCount - 1 + RandomInt(0, 1);
                // connected は connectedのフラグ。条件分岐の切り替えに使う。
                bool connected = false;

                // 継続条件 edgeAttempt < 1000 && !connected を満たす間繰り返す。各回で clearを処理する。push_backを処理する。
                for (int edgeAttempt = 0; edgeAttempt < 1000 && !connected; ++edgeAttempt)
                {
                    edges.clear();
                    // upperDegree は upperDegreeを保持し、条件を満たすか判定するために使う。
                    std::vector<int> upperDegree(static_cast<std::size_t>(upperCount), 0);
                    // lowerDegree は lowerDegreeを保持し、条件を満たすか判定するために使う。
                    std::vector<int> lowerDegree(static_cast<std::size_t>(lowerCount), 0);

                    // edgeがedgeCount未満の範囲を順に処理する。各回で push_backを処理する。
                    for (int edge = 0; edge < edgeCount; ++edge)
                    {
                        // upper は upperを保持し、配列や一覧の参照位置を指定する。
                        const int upper = RandomInt(0, upperCount - 1);
                        // lower は lowerを保持し、配列や一覧の参照位置を指定する。
                        const int lower = RandomInt(0, lowerCount - 1);
                        edges.push_back({ upper, lower });
                        ++upperDegree[static_cast<std::size_t>(upper)];
                        ++lowerDegree[static_cast<std::size_t>(lower)];
                    }

                    if (std::find(upperDegree.begin(), upperDegree.end(), 0) != upperDegree.end() ||
                        std::find(lowerDegree.begin(), lowerDegree.end(), 0) != lowerDegree.end()) continue;

                    // reachedUpperを用意する。
                    std::vector<bool> reachedUpper(static_cast<std::size_t>(upperCount), false);
                    std::vector<bool> reachedLower(static_cast<std::size_t>(lowerCount), false);
                    reachedUpper[static_cast<std::size_t>(
                        std::find(stageAreas[0].begin(), stageAreas[0].end(), startAreaIndex) - stageAreas[0].begin())] = true;
                    // changed は changedのフラグ。条件分岐の切り替えに使う。
                    bool changed = true;

                    // 条件 (changed) を満たす間繰り返す。各回で changedを更新する。reachedLower[static_cast<std::size_t>(edge.second)]を更新する。
                    while (changed)
                    {
                        changed = false;

                        // edgesの要素数分を順に処理する。各回で reachedLower[static_cast<std::size_t>(edge.second)]を更新する。changedを更新する。
                        for (const auto& edge : edges)
                        {
                            if (reachedUpper[static_cast<std::size_t>(edge.first)] && !reachedLower[static_cast<std::size_t>(edge.second)])
                            { reachedLower[static_cast<std::size_t>(edge.second)] = true; changed = true; }
                            if (reachedLower[static_cast<std::size_t>(edge.second)] && !reachedUpper[static_cast<std::size_t>(edge.first)])
                            { reachedUpper[static_cast<std::size_t>(edge.first)] = true; changed = true; }
                        }
                    }

                    connected = std::find(reachedUpper.begin(), reachedUpper.end(), false) == reachedUpper.end() &&
                        std::find(reachedLower.begin(), reachedLower.end(), false) == reachedLower.end();
                }

                if (!connected) failed = true;
            }
            else
            {
                // upperOrder は shuffledIndices から取得した upperOrder。後続の計算や参照に使う。
                const std::vector<int> upperOrder = shuffledIndices(upperCount);
                // lowerOrder は shuffledIndices から取得した lowerOrder。後続の計算や参照に使う。
                const std::vector<int> lowerOrder = shuffledIndices(lowerCount);

                if (upperCount >= lowerCount)
                {
                    // indexがupperCount未満の範囲を順に処理する。各回で push_backを処理する。
                    for (int index = 0; index < upperCount; ++index)
                        edges.push_back({ upperOrder[static_cast<std::size_t>(index)],
                            lowerOrder[static_cast<std::size_t>(index % lowerCount)] });
                }
                else
                {
                    // indexがlowerCount未満の範囲を順に処理する。各回で push_backを処理する。
                    for (int index = 0; index < lowerCount; ++index)
                        edges.push_back({ upperOrder[static_cast<std::size_t>(index % upperCount)],
                            lowerOrder[static_cast<std::size_t>(index)] });
                }

                if (RandomInt(0, 1) != 0)
                    edges.push_back({ RandomInt(0, upperCount - 1), RandomInt(0, lowerCount - 1) });
            }

            // edgesの要素数分を順に処理する。各回で push_backを処理する。
            for (const auto& edge : edges)
            {
                // upperArea は upper エリアを保持し、配列や一覧の参照位置を指定する。
                const int upperArea = stageAreas[stage][static_cast<std::size_t>(edge.first)];
                // lowerArea は lower エリアを保持し、配列や一覧の参照位置を指定する。
                const int lowerArea = stageAreas[stage + 1][static_cast<std::size_t>(edge.second)];
                // connectionId は connection IDを保持し、関連する処理で状態や値を参照するために使う。
                const int connectionId = nextConnectionId++;
                m_areas[upperArea].plannedGates.push_back({ false, lowerArea, connectionId });
                m_areas[lowerArea].plannedGates.push_back({ true, upperArea, connectionId });
            }
        }

        // 条件 (failed) を確認する。
        if (failed) continue;
        // areaIndexがstatic_cast<int>(m_areas.size())未満の範囲を順に処理する。各回で failedを更新する。
        // areaIndex は エリア インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int areaIndex = 0; areaIndex < static_cast<int>(m_areas.size()); ++areaIndex)
        {
            const AreaState& area = m_areas[areaIndex];
            // isSecondBaseArea は is Second Base エリアのフラグ。対象の状態を表すために使う。
            const bool isSecondBaseArea = area.depth == 2 && area.sublayer == 1 && area.areaNumber == 2;
            // isForwardBaseArea は is Forward Base エリアのフラグ。対象の状態を表すために使う。
            const bool isForwardBaseArea = area.depth == 5 && area.sublayer == 2 && area.areaNumber == 2;
            // maximumGates は 最大 Gatesを保持し、条件を満たすか判定するために使う。
            const int maximumGates = isSecondBaseArea || isForwardBaseArea
                ? maximumGatesPerBaseArea : maximumGatesPerArea;
            if (area.plannedGates.empty() || static_cast<int>(area.plannedGates.size()) > maximumGates)
            { failed = true; break; }
            // hasEntry は hasEntryのフラグ。条件分岐の切り替えに使う。
            const bool hasEntry = std::any_of(area.plannedGates.begin(), area.plannedGates.end(),
                [](const PlannedLayerGate& gate) { return gate.isEntry; });
            // hasExit は hasExitのフラグ。条件分岐の切り替えに使う。
            const bool hasExit = std::any_of(area.plannedGates.begin(), area.plannedGates.end(),
                [](const PlannedLayerGate& gate) { return !gate.isEntry; });
            if (area.sublayer + (area.depth - 1) * 3 > 0 && !hasEntry) { failed = true; break; }
            if (area.sublayer + (area.depth - 1) * 3 < stageCount - 1 && !hasExit) { failed = true; break; }
        }

        if (failed) continue;

        // reachedを用意する。
        // reached は reachedを保持し、条件を満たすか判定するために使う。
        std::vector<bool> reached(m_areas.size(), false);
        // queue は queueを保持し、配列や一覧の参照位置を指定する。
        std::vector<int> queue = { startAreaIndex };
        reached[static_cast<std::size_t>(startAreaIndex)] = true;

        // queueの要素数分を順に処理する。各回で reached[static_cast<std::size_t>(gate.destinationAreaIndex)]を更新する。push_backを処理する。
        for (std::size_t cursor = 0; cursor < queue.size(); ++cursor)
        {
            // m_areas[queue[cursor]].plannedGatesの要素数分を順に処理する。各回で reached[static_cast<std::size_t>(gate.destinationAreaIndex)]を更新する。push_backを処理する。
            for (const PlannedLayerGate& gate : m_areas[queue[cursor]].plannedGates)
            {
                if (gate.destinationAreaIndex < 0 || reached[static_cast<std::size_t>(gate.destinationAreaIndex)]) continue;
                reached[static_cast<std::size_t>(gate.destinationAreaIndex)] = true;
                queue.push_back(gate.destinationAreaIndex);
            }
        }

        if (std::find(reached.begin(), reached.end(), false) != reached.end()) continue;
        return true;
    }

    m_areas.clear();
    return false;
}

// AssignPlannedGates の条件を判定して結果を返す。
bool SceneNaraku::AssignPlannedGates(int areaIndex)
{
    if (areaIndex < 0 || areaIndex >= static_cast<int>(m_areas.size())) return false;
    const std::vector<PlannedLayerGate>& planned = m_areas[areaIndex].plannedGates;
    // assigned は assignedを保持し、処理結果として呼び出し元へ返す。
    std::vector<bool> assigned(planned.size(), false);

    // レイヤー Gatesの要素数分を順に処理する。各回で gate.destinationAreaIndexを更新する。gate.connectionIdを更新する。
    for (LayerGateState& gate : m_layerGates)
    {
        // found は foundのフラグ。条件分岐の切り替えに使う。
        bool found = false;

        // plannedの要素数分を順に処理する。各回で gate.destinationAreaIndexを更新する。gate.connectionIdを更新する。
        // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t index = 0; index < planned.size(); ++index)
        {
            if (assigned[index] || planned[index].isEntry != gate.isEntry) continue;
            gate.destinationAreaIndex = planned[index].destinationAreaIndex;
            gate.connectionId = planned[index].connectionId;
            assigned[index] = true;
            found = true;
            break;
        }

        if (!found) return false;
    }

    return m_layerGates.size() == planned.size() &&
        std::find(assigned.begin(), assigned.end(), false) == assigned.end();
}

// Planned エリアを生成する。
bool SceneNaraku::GeneratePlannedArea(int areaIndex, std::string& outError)
{
    if (areaIndex < 0 || areaIndex >= static_cast<int>(m_areas.size()))
    {
        outError = u8"生成対象のエリア番号が範囲外です。";
        return false;
    }

    AreaState& area = m_areas[areaIndex];
    // entryCount は entry 件数を保持し、条件を満たすか判定するために使う。
    int entryCount = 0;
    // exitCount は exit 件数を保持し、条件を満たすか判定するために使う。
    int exitCount = 0;

    // area.plannedGatesの要素数分を順に処理する。
    for (const PlannedLayerGate& gate : area.plannedGates) gate.isEntry ? ++entryCount : ++exitCount;
    // generationContext は generation コンテキストを保持し、条件を満たすか判定するために使う。
    const NarakuStageGenerator::AreaGenerationContext generationContext = {
        area.depth, area.sublayer, area.areaNumber };

    // generatedPath[128]を用意する。
    // generatedPath は generated パスを保持し、条件を満たすか判定するために使う。
    wchar_t generatedPath[128] = {};
#if !defined(NARAKU_EDITOR_BUILD)
    std::swprintf(generatedPath, 128, L"Assets/Maps/generated_area_%03d.json", areaIndex);
#endif
    // generatedMap は generated マップを保持し、条件を満たすか判定するために使う。
    NarakuMap::MapData generatedMap;
    // generated は generatedのフラグ。条件分岐の切り替えに使う。
    bool generated = false;

    // attemptがkMapGenerationMaxAttempts未満の範囲を順に処理する。各回で generatedを更新する。
    // attempt は attemptを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int attempt = 0; attempt < kMapGenerationMaxAttempts; ++attempt)
    {
#if defined(NARAKU_EDITOR_BUILD)
        if (NarakuStageGenerator::GenerateFixed4x4AreaMapData(
                generatedMap, entryCount, exitCount, area.canReturn, &generationContext, &outError))
#else
        if (NarakuStageGenerator::GenerateFixed4x4AreaMap(
                generatedPath, entryCount, exitCount, area.canReturn, &generationContext, &outError) &&
            NarakuMap::LoadMap(generatedPath, generatedMap, &outError))
#endif
        { generated = true; break; }
    }

    if (!generated) return false;

    // configureHorizontalBoundaryを用意する。
    const auto configureHorizontalBoundary = [&](int direction, bool connected)
    {
        if (generatedMap.terrainLayers.empty()) return;
        // extreme は extremeを保持し、条件を満たすか判定するために使う。
        float extreme = direction == 0 || direction == 3
            ? std::numeric_limits<float>::max() : std::numeric_limits<float>::lowest();
        // generatedMap.terrainLayersの要素数分を順に処理する。各回で extremeを更新する。
        for (const NarakuMap::TerrainLayer& layer : generatedMap.terrainLayers)
        {
            // value は 値を保持し、条件を満たすか判定するために使う。
            const float value = direction == 0 || direction == 2 ? layer.center.z : layer.center.x;

            if (direction == 0 || direction == 3) extreme = std::min(extreme, value);
            else extreme = std::max(extreme, value);
        }

        // generatedMap.terrainLayersの要素数分を順に処理する。各回で フラグを更新する。セル Attribute フラグを設定する。
        for (NarakuMap::TerrainLayer& layer : generatedMap.terrainLayers)
        {
            // value は 値を保持し、条件を満たすか判定するために使う。
            const float value = direction == 0 || direction == 2 ? layer.center.z : layer.center.x;

            if (std::fabs(value - extreme) > 0.01f) continue;
            // cellWidth は セル 幅を保持し、関連する処理で状態や値を参照するために使う。
            const int cellWidth = layer.gridWidth - 1;
            // cellHeight は セル 高さを保持し、関連する処理で状態や値を参照するために使う。
            const int cellHeight = layer.gridHeight - 1;

            // 継続条件 index < (direction == 0 || direction == 2 ? cellWidth : cellHeight) を満たす間繰り返す。各回で フラグを更新する。セル Attribute フラグを設定する。
            for (int index = 0; index < (direction == 0 || direction == 2 ? cellWidth : cellHeight); ++index)
            {
                // cellX は セル X座標を保持し、GetCellAttributeFlags に渡すときに使う。
                const int cellX = direction == 3 ? 0 : (direction == 1 ? cellWidth - 1 : index);
                // cellZ は セル Z座標を保持し、GetCellAttributeFlags に渡すときに使う。
                const int cellZ = direction == 0 ? 0 : (direction == 2 ? cellHeight - 1 : index);
                // minX は 最小 X座標を保持し、関連する処理で状態や値を参照するために使う。
                const float minX = layer.center.x - static_cast<float>(cellWidth) * layer.cellSize * 0.5f;
                // minZ は 最小 Z座標を保持し、関連する処理で状態や値を参照するために使う。
                const float minZ = layer.center.z - static_cast<float>(cellHeight) * layer.cellSize * 0.5f;
                const float perpendicular = direction == 0 || direction == 2
                    ? minX + (static_cast<float>(cellX) + 0.5f) * layer.cellSize
                    : minZ + (static_cast<float>(cellZ) + 0.5f) * layer.cellSize;
                if (connected)
                {
                    // flags は GetCellAttributeFlags から取得した フラグ。SetCellAttributeFlags に渡すときに使う。
                    std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, cellX, cellZ);
                    // hasVisibleFloor は has 表示 床のフラグ。条件分岐の切り替えに使う。
                    const bool hasVisibleFloor =
                        (flags & (NarakuMap::CellAttributeRemoved | NarakuMap::CellAttributeHole)) == 0u &&
                        NarakuMap::IsVertexEnabled(layer, cellX, cellZ) &&
                        NarakuMap::IsVertexEnabled(layer, cellX + 1, cellZ) &&
                        NarakuMap::IsVertexEnabled(layer, cellX, cellZ + 1) &&
                        NarakuMap::IsVertexEnabled(layer, cellX + 1, cellZ + 1);
                    if (!hasVisibleFloor) continue;
                    flags &= ~(NarakuMap::CellAttributeBlocked | NarakuMap::CellAttributeWaterLake);
                    NarakuMap::SetCellAttributeFlags(layer, cellX, cellZ, flags);
                }
                else if (!connected && index % 3 == 1 && area.depth == 1 && layer.baseWorldY == 0.0f)
                {
                    // wall は wallを作業値として保持し、処理中に更新する。
                    NarakuMap::EnvironmentObject wall;
                    wall.modelId = "l1_dungeon_corner";
                    wall.xz = direction == 0 || direction == 2
                        ? NarakuMap::Vec2{ perpendicular, minZ + (static_cast<float>(cellZ) + 0.5f) * layer.cellSize }
                        : NarakuMap::Vec2{ minX + (static_cast<float>(cellX) + 0.5f) * layer.cellSize, perpendicular };
                    wall.layerId = layer.id;
                    wall.scaleX = 1.25f;
                    wall.scaleY = 2.0f;
                    wall.scaleZ = 1.25f;
                    wall.rotationQuarterTurns = direction == 0 || direction == 2 ? 0 : 1;
                    wall.footprintAnchored = true;
                    generatedMap.environmentObjects.push_back(wall);
                }
            }
        }
    };

    // directionが4未満の範囲を順に処理する。各回で configureHorizontalBoundaryを処理する。
    for (int direction = 0; direction < 4; ++direction)
        configureHorizontalBoundary(direction, area.horizontalNeighbors[static_cast<size_t>(direction)] >= 0);

    // minimumXを用意する。
    // minimumX は 最小 X座標を保持し、round に渡すときに使う。
    float minimumX = std::numeric_limits<float>::max();
    // maximumX は lowest から取得した 最大 X座標。round に渡すときに使う。
    float maximumX = std::numeric_limits<float>::lowest();
    // minimumZ は 最小 Z座標を保持し、round に渡すときに使う。
    float minimumZ = std::numeric_limits<float>::max();
    // maximumZ は lowest から取得した 最大 Z座標。round に渡すときに使う。
    float maximumZ = std::numeric_limits<float>::lowest();
    // previewCellSize は preview セル サイズを保持し、round に渡すときに使う。
    float previewCellSize = 2.0f;

    // generatedMap.terrainLayersの要素数分を順に処理する。各回で プレビュー セル サイズを更新する。minimumXを更新する。
    for (const NarakuMap::TerrainLayer& layer : generatedMap.terrainLayers)
    {
        if (layer.baseWorldY != 0.0f) continue;
        previewCellSize = layer.cellSize;
        // halfWidth は half 幅を保持し、関連する処理で状態や値を参照するために使う。
        const float halfWidth = static_cast<float>(layer.gridWidth - 1) * layer.cellSize * 0.5f;
        // halfHeight は half 高さを保持し、関連する処理で状態や値を参照するために使う。
        const float halfHeight = static_cast<float>(layer.gridHeight - 1) * layer.cellSize * 0.5f;
        minimumX = std::min(minimumX, layer.center.x - halfWidth);
        maximumX = std::max(maximumX, layer.center.x + halfWidth);
        minimumZ = std::min(minimumZ, layer.center.z - halfHeight);
        maximumZ = std::max(maximumZ, layer.center.z + halfHeight);
    }

    // directionが4未満の範囲を順に処理する。各回で previewLayer.idを更新する。previewLayer.previewOnlyを更新する。
    // direction は 方向を現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int direction = 0; direction < 4; ++direction)
    {
        if (area.horizontalNeighbors[static_cast<size_t>(direction)] < 0) continue;
        // previewLayer は preview レイヤーを作業値として保持し、処理中に更新する。
        NarakuMap::TerrainLayer previewLayer;
        previewLayer.id = static_cast<int>(generatedMap.terrainLayers.size());
        previewLayer.previewOnly = true;
        // horizontalVertexCount は horizontal 頂点 件数を保持し、処理対象の数や範囲を決めるために使う。
        const int horizontalVertexCount = std::max(2,
            static_cast<int>(std::round((maximumX - minimumX) / previewCellSize)) + 1);
        // verticalVertexCount は vertical 頂点 件数を保持し、処理対象の数や範囲を決めるために使う。
        const int verticalVertexCount = std::max(2,
            static_cast<int>(std::round((maximumZ - minimumZ) / previewCellSize)) + 1);
        previewLayer.gridWidth = direction == 0 || direction == 2 ? horizontalVertexCount : 4;
        previewLayer.gridHeight = direction == 1 || direction == 3 ? verticalVertexCount : 4;
        previewLayer.cellSize = previewCellSize;
        previewLayer.groundTextureId = 2;
        // offset は オフセットを保持し、関連する処理で状態や値を参照するために使う。
        const float offset = previewCellSize * 1.5f;

        if (direction == 0) previewLayer.center = { 0.0f, minimumZ - offset };
        else if (direction == 1) previewLayer.center = { maximumX + offset, 0.0f };
        else if (direction == 2) previewLayer.center = { 0.0f, maximumZ + offset };
        else previewLayer.center = { minimumX - offset, 0.0f };
        // previewVertexCount は preview 頂点 件数を保持し、assign に渡すときに使う。
        const size_t previewVertexCount = static_cast<size_t>(previewLayer.gridWidth) *
            static_cast<size_t>(previewLayer.gridHeight);
        // previewCellCount は preview セル 件数を保持し、assign に渡すときに使う。
        const size_t previewCellCount = static_cast<size_t>(previewLayer.gridWidth - 1) *
            static_cast<size_t>(previewLayer.gridHeight - 1);
        previewLayer.heights.assign(previewVertexCount, 0.0f);
        previewLayer.vertexEnabled.assign(previewVertexCount, 1u);
        previewLayer.cellAttributeFlags.assign(previewCellCount,
            NarakuMap::CellAttributeBlocked | NarakuMap::CellAttributeEnemySpawnBlocked);
        previewLayer.cellGroundTextureIds.assign(previewCellCount, 2);
        generatedMap.terrainLayers.push_back(std::move(previewLayer));
    }

    // 実行時 マップを更新する。
    m_runtimeMap = std::move(generatedMap);
    m_currentAreaIndex = areaIndex;
    BuildCurrentAreaRuntime(false);

    if (!AssignPlannedGates(areaIndex))
    {
        outError = u8"生成された層間出入口の数または入口・出口の種別が、接続計画と一致しません。";
        return false;
    }

    area.generated = true;
    SaveCurrentAreaState();
    return true;
}

// Sublayer_Nameを取得する。
const char* SceneNaraku::GetSublayerName(int sublayer) const
{
    // (sublayer) に応じて 0 と 1 と 2 と 既定値 などの処理を振り分ける。
    switch (sublayer)
    {
    case 0: return u8"上層";
    case 1: return u8"中層";
    case 2: return u8"下層";
    default: return u8"不明";
    }
}

// 現在 エリア 状態を保存する。
void SceneNaraku::SaveCurrentAreaState()
{
    if (m_currentAreaIndex < 0 || m_currentAreaIndex >= static_cast<int>(m_areas.size()))
    {
        return;
    }

    // & areaを用意する。
    AreaState& area = m_areas[m_currentAreaIndex];
    area.map = m_runtimeMap;
    area.groundRelics = m_groundRelics;
    area.groundFoods = m_groundFoods;
    area.miningPoints = m_miningPoints;
    area.fishingPoints = m_fishingPoints;
    area.enemies = m_enemies;
    area.floorRegions = m_floorRegions;
    area.ropePoints = m_ropePoints;
    area.layerGates = m_layerGates;
    area.pins = m_pins;
    area.startPoint = m_startPoint;
    area.startDepth = m_startDepth;
    area.returnPoint = m_returnPoint;
    area.returnDepth = m_returnDepth;
    area.worldHalfSize = m_worldHalfSize;
}

// 現在 エリア 状態を保存する。m_weeklyAreasを更新する。
void SceneNaraku::CaptureWeeklyWorld()
{
#if defined(NARAKU_EDITOR_BUILD)
    return;
#else
    SaveCurrentAreaState();

    if (!m_areas.empty() && !m_weekResetPending) m_weeklyAreas = m_areas;
#endif
}

// Weekly ワールドを保存する。
bool SceneNaraku::SaveWeeklyWorld() const
{
#if defined(NARAKU_EDITOR_BUILD)
    return true;
#else
    _wmkdir(kWeeklyWorldDirectory);
    // stream は streamを保持し、条件を満たすか判定するために使う。
    std::ofstream stream(kWeeklyWorldTempPath, std::ios::binary | std::ios::trunc);

    if (!stream) return false;
    const auto write = [&stream](const auto& value)
    { stream.write(reinterpret_cast<const char*>(&value), sizeof(value)); };
    const auto writeString = [&stream, &write](const std::string& value)
    {
        // size は サイズを保持し、write に渡すときに使う。
        const std::uint64_t size = value.size();
        write(size);
        stream.write(value.data(), static_cast<std::streamsize>(size));
    };
    const auto writePodVector = [&stream, &write](const auto& values)
    {
        // size は サイズを保持し、条件を満たすか判定するために使う。
        const std::uint64_t size = values.size();
        write(size);

        if (size > 0) stream.write(reinterpret_cast<const char*>(values.data()),
            static_cast<std::streamsize>(sizeof(values.front()) * size));
    };
    // writeEnemy は write 敵を保持し、関連する処理で状態や値を参照するために使う。
    const auto writeEnemy = [&write, &writeString](const EnemyState& enemy)
    {
        write(enemy.pos); write(enemy.chargeDir); write(enemy.facing); write(enemy.moving);
        write(enemy.type); write(enemy.territoryRank); write(enemy.spawnPos); write(enemy.territoryCenter);
        write(enemy.patrolPoints); write(enemy.patrolIndex); write(enemy.depth);
        write(enemy.hp); write(enemy.maxHp); write(enemy.attackDamage); write(enemy.searchRange);
        write(enemy.territoryRadius); write(enemy.moveSpeed); write(enemy.attackInterval);
        write(enemy.telegraphDuration); write(enemy.respawnTimer); write(enemy.verticalSpeed);
        write(enemy.airTime); write(enemy.feetWorldY); write(enemy.peakFeetWorldY);
        write(enemy.attackCooldown); write(enemy.telegraphTimer); write(enemy.chargeTimer);
        write(enemy.alive); write(enemy.discovered); write(enemy.grounded); write(enemy.hasHitThisCharge);
        write(enemy.hitByPlayerAttack); write(enemy.hitByRelicAttack);
        writeString(enemy.activeAttackId); write(enemy.attackFrame); write(enemy.attackRunning);
        write(enemy.retainedHurtbox); write(enemy.hasRetainedHurtbox);
        writeString(enemy.visualAttackId); write(enemy.visualAttackFrame);
        write(enemy.landingRecoveryTimer);
    };
    // magic は magicを保持し、write に渡すときに使う。
    const std::uint32_t magic = 0x39574E4E;
    write(magic);
    write(m_diveWorldSeed);
    // areaCount は エリア 件数を保持し、write に渡すときに使う。
    const std::uint64_t areaCount = m_weeklyAreas.size();
    write(areaCount);

    // m_weeklyAreasの要素数分を順に処理する。各回で writeを処理する。writePodVectorを処理する。
    for (std::size_t areaIndex = 0; areaIndex < m_weeklyAreas.size(); ++areaIndex)
    {
        const AreaState& area = m_weeklyAreas[areaIndex];
        write(area.depth); write(area.sublayer); write(area.areaNumber); write(area.generated); write(area.canReturn);
        write(area.horizontalGridX); write(area.horizontalGridZ); write(area.horizontalNeighbors);
        writePodVector(area.plannedGates);
        write(area.sensingTimer); write(area.respawnClock);
        write(area.discoveredEnemyCount); write(area.discoveredMiningCount); write(area.discoveredCliffCount);
        write(area.totalCliffCount); write(area.firstAreaExpAwarded); write(area.firstAreaRewardAwarded);
        writePodVector(area.discoveredCells); writePodVector(area.discoveredCliffs); write(area.cellExpThresholds);

        if (!area.generated) continue;
        // mapPath は マップ パスを保持し、条件を満たすか判定するために使う。
        wchar_t mapPath[160] = {};
        std::swprintf(mapPath, 160, L"Assets/Save/WeeklyWorld/area_%03zu.json", areaIndex);
        // mapError は マップ エラーを保持し、条件を満たすか判定するために使う。
        std::string mapError;

        if (!NarakuMap::SaveMap(mapPath, area.map, &mapError)) return false;
        // relicCount は relic 件数を保持し、write に渡すときに使う。
        const std::uint64_t relicCount = area.groundRelics.size(); write(relicCount);

        // area.groundRelicsの要素数分を順に処理する。各回で writeStringを処理する。writeを処理する。
        for (const GroundRelic& relic : area.groundRelics)
        {
            writeString(relic.item.name); write(relic.item.type); write(relic.item.weight); write(relic.item.value);
            write(relic.item.maxUses); write(relic.item.remainingUses); write(relic.item.acquisitionOrder);
            write(relic.item.broken); write(relic.item.stabilized); write(relic.item.autoTrigger);
            write(relic.pos); write(relic.depth); write(relic.active); write(relic.sourceMiningIndex);
        }

        writePodVector(area.groundFoods);
        // miningCount は mining 件数を保持し、write に渡すときに使う。
        const std::uint64_t miningCount = area.miningPoints.size(); write(miningCount);

        // area.miningPointsの要素数分を順に処理する。各回で writeを処理する。writeStringを処理する。
        for (const MiningPoint& point : area.miningPoints)
        {
            write(point.pos); write(point.depth); write(point.visualType); write(point.discovered); write(point.mined);
            write(point.respawnTimer); write(point.extractionCount); write(point.outputPending); write(point.sensed);
            writeString(point.relicName);
        }

        // fishingCount は fishing 件数を保持し、write に渡すときに使う。
        const std::uint64_t fishingCount = area.fishingPoints.size(); write(fishingCount);

        // area.fishingPointsの要素数分を順に処理する。各回で writeを処理する。writeStringを処理する。
        for (const FishingPoint& point : area.fishingPoints)
        {
            write(point.pos); write(point.depth); write(point.lake); write(point.discovered);
            write(point.remainingUses); write(point.rechargeGameSeconds); writeString(point.id);
        }

        // enemyCount は 敵 件数を保持し、write に渡すときに使う。
        const std::uint64_t enemyCount = area.enemies.size();
        write(enemyCount);

        // area.enemiesの要素数分を順に処理する。各回で write 敵を処理する。
        for (const EnemyState& enemy : area.enemies)
        {
            writeEnemy(enemy);
        }

        writePodVector(area.layerGates); writePodVector(area.pins);
    }

    stream.close();

    if (!stream.good()) return false;
    return MoveFileExW(kWeeklyWorldTempPath, kWeeklyWorldPath,
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
#endif
}

// Weekly ワールドを読み込む。
bool SceneNaraku::LoadWeeklyWorld()
{
#if defined(NARAKU_EDITOR_BUILD)
    return false;
#else
    std::ifstream stream(kWeeklyWorldPath, std::ios::binary);

    if (!stream) return false;
    const auto read = [&stream](auto& value)
    { stream.read(reinterpret_cast<char*>(&value), sizeof(value)); };
    const auto readString = [&stream, &read](std::string& value)
    {
        // size は サイズを保持し、条件を満たすか判定するために使う。
        std::uint64_t size = 0; read(size);

        if (size > 1024 * 1024) { stream.setstate(std::ios::failbit); return; }
        value.resize(static_cast<std::size_t>(size));

        if (size > 0) stream.read(&value[0], static_cast<std::streamsize>(size));
    };
    const auto readPodVector = [&stream, &read](auto& values)
    {
        // size は サイズを保持し、条件を満たすか判定するために使う。
        std::uint64_t size = 0; read(size);

        if (size > 1000000) { stream.setstate(std::ios::failbit); return; }
        values.resize(static_cast<std::size_t>(size));

        if (size > 0) stream.read(reinterpret_cast<char*>(values.data()),
            static_cast<std::streamsize>(sizeof(values.front()) * size));
    };
    // readEnemy は read 敵を保持し、関連する処理で状態や値を参照するために使う。
    const auto readEnemy = [&read, &readString](EnemyState& enemy)
    {
        read(enemy.pos); read(enemy.chargeDir); read(enemy.facing); read(enemy.moving);
        read(enemy.type); read(enemy.territoryRank); read(enemy.spawnPos); read(enemy.territoryCenter);
        read(enemy.patrolPoints); read(enemy.patrolIndex); read(enemy.depth);
        read(enemy.hp); read(enemy.maxHp); read(enemy.attackDamage); read(enemy.searchRange);
        read(enemy.territoryRadius); read(enemy.moveSpeed); read(enemy.attackInterval);
        read(enemy.telegraphDuration); read(enemy.respawnTimer); read(enemy.verticalSpeed);
        read(enemy.airTime); read(enemy.feetWorldY); read(enemy.peakFeetWorldY);
        read(enemy.attackCooldown); read(enemy.telegraphTimer); read(enemy.chargeTimer);
        read(enemy.alive); read(enemy.discovered); read(enemy.grounded); read(enemy.hasHitThisCharge);
        read(enemy.hitByPlayerAttack); read(enemy.hitByRelicAttack);
        readString(enemy.activeAttackId); read(enemy.attackFrame); read(enemy.attackRunning);
        read(enemy.retainedHurtbox); read(enemy.hasRetainedHurtbox);
        readString(enemy.visualAttackId); read(enemy.visualAttackFrame);
        read(enemy.landingRecoveryTimer);
    };
    // magic は magicを保持し、条件を満たすか判定するために使う。
    std::uint32_t magic = 0; read(magic);
    // savedSeed は savedSeedを保持し、条件を満たすか判定するために使う。
    std::uint64_t savedSeed = 0; read(savedSeed);

    if (magic != 0x39574E4E || savedSeed != m_weekSeed || m_weekResetPending) return false;
    // areaCount は エリア 件数を保持し、条件を満たすか判定するために使う。
    std::uint64_t areaCount = 0; read(areaCount);

    if (areaCount == 0 || areaCount > 1000) return false;
    m_weeklyAreas.clear(); m_weeklyAreas.resize(static_cast<std::size_t>(areaCount));

    // m_weeklyAreasの要素数分を順に処理する。各回で readを処理する。readPodVectorを処理する。
    for (std::size_t areaIndex = 0; areaIndex < m_weeklyAreas.size(); ++areaIndex)
    {
        AreaState& area = m_weeklyAreas[areaIndex];
        read(area.depth); read(area.sublayer); read(area.areaNumber); read(area.generated); read(area.canReturn);
        read(area.horizontalGridX); read(area.horizontalGridZ); read(area.horizontalNeighbors);
        readPodVector(area.plannedGates);
        read(area.sensingTimer); read(area.respawnClock);
        read(area.discoveredEnemyCount); read(area.discoveredMiningCount); read(area.discoveredCliffCount);
        read(area.totalCliffCount); read(area.firstAreaExpAwarded); read(area.firstAreaRewardAwarded);
        readPodVector(area.discoveredCells); readPodVector(area.discoveredCliffs); read(area.cellExpThresholds);

        if (!area.generated) continue;
        // mapPath は マップ パスを保持し、条件を満たすか判定するために使う。
        wchar_t mapPath[160] = {};
        std::swprintf(mapPath, 160, L"Assets/Save/WeeklyWorld/area_%03zu.json", areaIndex);
        // mapError は マップ エラーを保持し、条件を満たすか判定するために使う。
        std::string mapError;

        if (!NarakuMap::LoadMap(mapPath, area.map, &mapError)) { m_weeklyAreas.clear(); return false; }
        // relicCount は relic 件数を保持し、条件を満たすか判定するために使う。
        std::uint64_t relicCount = 0; read(relicCount);

        if (relicCount > 100000) return false;
        area.groundRelics.resize(static_cast<std::size_t>(relicCount));

        // area.groundRelicsの要素数分を順に処理する。各回で readStringを処理する。readを処理する。
        for (GroundRelic& relic : area.groundRelics)
        {
            readString(relic.item.name); read(relic.item.type); read(relic.item.weight); read(relic.item.value);
            read(relic.item.maxUses); read(relic.item.remainingUses); read(relic.item.acquisitionOrder);
            read(relic.item.broken); read(relic.item.stabilized); read(relic.item.autoTrigger);
            read(relic.pos); read(relic.depth); read(relic.active); read(relic.sourceMiningIndex);
        }

        readPodVector(area.groundFoods);
        // miningCount は mining 件数を保持し、条件を満たすか判定するために使う。
        std::uint64_t miningCount = 0; read(miningCount);

        if (miningCount > 100000) return false;
        area.miningPoints.resize(static_cast<std::size_t>(miningCount));

        // area.miningPointsの要素数分を順に処理する。各回で readを処理する。readStringを処理する。
        for (MiningPoint& point : area.miningPoints)
        {
            read(point.pos); read(point.depth); read(point.visualType); read(point.discovered); read(point.mined);
            read(point.respawnTimer); read(point.extractionCount); read(point.outputPending); read(point.sensed);
            readString(point.relicName);
        }

        // fishingCount は fishing 件数を保持し、条件を満たすか判定するために使う。
        std::uint64_t fishingCount = 0; read(fishingCount);

        if (fishingCount > 100000) return false;
        area.fishingPoints.resize(static_cast<std::size_t>(fishingCount));

        // area.fishingPointsの要素数分を順に処理する。各回で readを処理する。readStringを処理する。
        for (FishingPoint& point : area.fishingPoints)
        {
            read(point.pos); read(point.depth); read(point.lake); read(point.discovered);
            read(point.remainingUses); read(point.rechargeGameSeconds); readString(point.id);
        }

        // enemyCount は 敵 件数を保持し、条件を満たすか判定するために使う。
        std::uint64_t enemyCount = 0; read(enemyCount);

        if (enemyCount > 100000) return false;
        area.enemies.resize(static_cast<std::size_t>(enemyCount));

        // area.enemiesの要素数分を順に処理する。各回で read 敵を処理する。
        for (EnemyState& enemy : area.enemies)
        {
            readEnemy(enemy);
        }

        readPodVector(area.layerGates); readPodVector(area.pins);
    }

    if (!stream.good()) { m_weeklyAreas.clear(); return false; }
    m_diveWorldSeed = savedSeed;
    return RestoreWeeklyAreaRuntimes();
#endif
}

// RestoreWeeklyAreaRuntimes の条件を判定して結果を返す。
bool SceneNaraku::RestoreWeeklyAreaRuntimes()
{
#if defined(NARAKU_EDITOR_BUILD)
    return false;
#else
    m_areas = m_weeklyAreas;

    // areaIndexがstatic_cast<int>(m_areas.size())未満の範囲を順に処理する。各回で 現在 エリア インデックスを更新する。実行時 マップを更新する。
    // areaIndex は エリア インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int areaIndex = 0; areaIndex < static_cast<int>(m_areas.size()); ++areaIndex)
    {
        AreaState& area = m_areas[static_cast<std::size_t>(areaIndex)];

        if (!area.generated) continue;
        // groundRelics は groundRelicsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        const std::vector<GroundRelic> groundRelics = area.groundRelics;
        // groundFoods は groundFoodsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        const std::vector<GroundFood> groundFoods = area.groundFoods;
        // miningPoints は mining 地点一覧の一覧。対応する要素を取り出すときや順番に処理するときに使う。
        const std::vector<MiningPoint> miningPoints = area.miningPoints;
        // fishingPoints は fishing 地点一覧の一覧。対応する要素を取り出すときや順番に処理するときに使う。
        const std::vector<FishingPoint> fishingPoints = area.fishingPoints;
        // enemies は 敵一覧の一覧。対応する要素を取り出すときや順番に処理するときに使う。
        const std::vector<EnemyState> enemies = area.enemies;
        // layerGates は レイヤー Gatesの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        const std::vector<LayerGateState> layerGates = area.layerGates;
        // pins は pinsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        const std::vector<Vec2> pins = area.pins;
        // discoveredEnemyCount は discovered 敵 件数を保持し、処理対象の数や範囲を決めるために使う。
        const int discoveredEnemyCount = area.discoveredEnemyCount;
        // discoveredMiningCount は discovered Mining 件数を保持し、処理対象の数や範囲を決めるために使う。
        const int discoveredMiningCount = area.discoveredMiningCount;
        // discoveredCliffCount は discovered Cliff 件数を保持し、処理対象の数や範囲を決めるために使う。
        const int discoveredCliffCount = area.discoveredCliffCount;
        // totalCliffCount は total Cliff 件数を保持し、処理対象の数や範囲を決めるために使う。
        const int totalCliffCount = area.totalCliffCount;
        // firstAreaExpAwarded は 先頭 エリア Exp Awardedのフラグ。対象の状態を表すために使う。
        const bool firstAreaExpAwarded = area.firstAreaExpAwarded;
        // firstAreaRewardAwarded は 先頭 エリア 報酬 Awardedのフラグ。対象の状態を表すために使う。
        const bool firstAreaRewardAwarded = area.firstAreaRewardAwarded;
        // discoveredCells は discoveredCellsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        const std::vector<std::uint8_t> discoveredCells = area.discoveredCells;
        // discoveredCliffs は discoveredCliffsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        const std::vector<std::uint8_t> discoveredCliffs = area.discoveredCliffs;
        // cellExpThresholds は セル Exp Thresholdsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        const std::array<bool, 4> cellExpThresholds = area.cellExpThresholds;
        m_currentAreaIndex = areaIndex;
        m_runtimeMap = area.map;
        BuildCurrentAreaRuntime(false);

        if (!AssignPlannedGates(areaIndex)) return false;
        m_groundRelics = groundRelics; m_groundFoods = groundFoods; m_miningPoints = miningPoints;
        m_fishingPoints = fishingPoints;
        m_enemies = enemies; m_layerGates = layerGates; m_pins = pins;
        area.discoveredEnemyCount = discoveredEnemyCount;
        area.discoveredMiningCount = discoveredMiningCount;
        area.discoveredCliffCount = discoveredCliffCount;
        area.totalCliffCount = totalCliffCount;
        area.firstAreaExpAwarded = firstAreaExpAwarded;
        area.firstAreaRewardAwarded = firstAreaRewardAwarded;
        area.discoveredCells = discoveredCells;
        area.discoveredCliffs = discoveredCliffs;
        area.cellExpThresholds = cellExpThresholds;
        SaveCurrentAreaState();
    }

    m_weeklyAreas = m_areas;
    m_currentAreaIndex = -1;
    return true;
#endif
}

// 現在 エリア インデックスを更新する。実行時 マップを更新する。
void SceneNaraku::ActivateArea(int areaIndex, bool placeAtEntry)
{
    if (areaIndex < 0 || areaIndex >= static_cast<int>(m_areas.size()))
    {
        return;
    }

    // & areaを用意する。
    const AreaState& area = m_areas[areaIndex];
    m_currentAreaIndex = areaIndex;
    m_runtimeMap = area.map;
    m_groundRelics = area.groundRelics;
    m_groundFoods = area.groundFoods;
    m_miningPoints = area.miningPoints;
    m_fishingPoints = area.fishingPoints;
    m_enemies = area.enemies;
    m_floorRegions = area.floorRegions;
    m_ropePoints = area.ropePoints;
    m_layerGates = area.layerGates;
    m_pins = area.pins;
    m_startPoint = area.startPoint;
    m_startDepth = area.startDepth;
    m_startLayerId = m_runtimeMap.playerStartPoint.layerId;
    m_returnPoint = area.returnPoint;
    m_returnDepth = area.returnDepth;
    m_returnLayerId = m_startLayerId;
    m_worldHalfSize = area.worldHalfSize;
    m_cameraCollisionDistance = -1.0f;
    m_autoFallStartHeight = m_runtimeMap.autoFallStartHeight;
    m_activeRope = -1;
    m_player.onRope = false;

    // 条件 (placeAtEntry) を確認する。
    if (placeAtEntry)
    {
        // レイヤー Gatesの要素数分を順に処理する。各回で m_player.posを更新する。m_player.depthを更新する。
        for (const LayerGateState& gate : m_layerGates)
        {
            if (!gate.isEntry)
            {
                continue;
            }

            m_player.pos = gate.ropePos;
            m_player.depth = gate.depth;
            // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            const int layerIndex = FindLayerIndexAt(m_player.pos, m_player.depth);
            m_player.floorLayerId = layerIndex >= 0
                ? m_runtimeMap.terrainLayers[static_cast<std::size_t>(layerIndex)].id
                : m_startLayerId;
            break;
        }
    }

    m_player.previousDepth = m_player.depth;
    m_player.feetWorldY = GetGroundWorldY(
        m_player.pos, m_player.depth, m_player.floorLayerId);
    m_player.peakFeetWorldY = m_player.feetWorldY;
    m_player.grounded = true;
    m_player.verticalSpeed = 0.0f;

    // 敵一覧の要素数分を順に処理する。各回で Respawn 敵を処理する。
    for (EnemyState& enemy : m_enemies)
        if (!enemy.alive && enemy.respawnTimer <= 0.0f) RespawnEnemy(enemy);
    RebuildTerrainFloorBatch();
    RebuildEnemyBillboardBatch();
#if defined(NARAKU_EDITOR_BUILD)
    if (m_editorOverviewMode) FocusEditorOverviewOnCurrentArea();
#endif
}

// Horizontal_Boundaryを取得する。
float SceneNaraku::GetHorizontalBoundary(int direction) const
{
    // alongZ は along Z座標のフラグ。対象の状態を表すために使う。
    const bool alongZ = direction == 0 || direction == 2;
    // positive は positiveのフラグ。判定結果として呼び出し元に返す。
    const bool positive = direction == 1 || direction == 2;
    // boundary は boundaryを保持し、処理結果として呼び出し元へ返す。
    float boundary = positive ? std::numeric_limits<float>::lowest() : std::numeric_limits<float>::max();
    // found は foundのフラグ。判定結果として呼び出し元に返す。
    bool found = false;

    // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で boundaryを更新する。foundを更新する。
    for (const auto& layer : m_runtimeMap.terrainLayers)
    {
        if (layer.previewOnly || layer.baseWorldY != 0.0f || layer.gridWidth < 2 || layer.gridHeight < 2) continue;
        // center は 中心を保持し、関連する処理で状態や値を参照するために使う。
        const float center = alongZ ? layer.center.z : layer.center.x;
        // vertices は 頂点一覧を保持し、関連する処理で状態や値を参照するために使う。
        const int vertices = alongZ ? layer.gridHeight : layer.gridWidth;
        const float half = (vertices - 1) * layer.cellSize * 0.5f;
        boundary = positive ? std::max(boundary, center + half) : std::min(boundary, center - half);
        found = true;
    }

    return found ? boundary : (positive ? m_worldHalfSize : -m_worldHalfSize);
}

// 現在 エリア 実行時を組み立てる。
void SceneNaraku::BuildCurrentAreaRuntime(bool placeAtStart)
{
    m_groundRelics.clear();
    m_groundFoods.clear();
    m_miningPoints.clear();
    m_fishingPoints.clear();
    m_enemies.clear();
    m_enemyHpBarTimers.clear();
    m_attackHitEffects.clear();
    m_damageNumbers.clear();
    m_damageNumberSequence = 0;
    m_jumpEffects.clear();
    m_floorRegions.clear();
    m_ropePoints.clear();
    m_layerGates.clear();
    m_pins.clear();
    m_activeRope = -1;
    m_miningIndex = -1;
    m_autoFallStartHeight = m_runtimeMap.autoFallStartHeight;
    m_worldHalfSize = 1.0f;

    // get レイヤー 深度 By IDを用意する。
    // getLayerDepthById は get レイヤー 深度 By IDを保持し、関連する処理で状態や値を参照するために使う。
    auto getLayerDepthById = [this](int layerId) -> float
    {
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const int index = NarakuMap::FindLayerIndexById(m_runtimeMap, layerId);
        return index >= 0 ? m_runtimeMap.terrainLayers[index].layerDepth : 0.0f;
    };
    // getFloorColor は get 床 色を保持し、関連する処理で状態や値を参照するために使う。
    auto getFloorColor = [](int textureId) -> DirectX::XMFLOAT4
    {
        // (textureId) に応じて 1 と 2 と 3 と 既定値 などの処理を振り分ける。
        switch (textureId)
        {
        case 1: return { 0.42f, 0.33f, 0.20f, 0.20f };
        case 2: return { 0.25f, 0.36f, 0.55f, 0.28f };
        case 3: return { 0.25f, 0.45f, 0.36f, 0.24f };
        default: return { 0.18f, 0.45f, 0.30f, 0.18f };
        }
    };

    // 開始 地点を更新する。
    m_startPoint = { m_runtimeMap.playerStartPoint.xz.x, m_runtimeMap.playerStartPoint.xz.z };
    m_startDepth = getLayerDepthById(m_runtimeMap.playerStartPoint.layerId);
    m_startLayerId = m_runtimeMap.playerStartPoint.layerId;
    m_returnPoint = m_startPoint;
    m_returnDepth = m_startDepth;
    m_returnLayerId = m_startLayerId;

    // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で ワールド Half サイズを更新する。push_backを処理する。
    for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
    {
        if (layer.previewOnly) continue;
        if (layer.gridWidth < 2 || layer.gridHeight < 2)
        {
            continue;
        }

        // width は 幅を保持し、関連する処理で状態や値を参照するために使う。
        const float width = static_cast<float>(layer.gridWidth - 1) * layer.cellSize;
        // height は 高さを保持し、関連する処理で状態や値を参照するために使う。
        const float height = static_cast<float>(layer.gridHeight - 1) * layer.cellSize;
        m_worldHalfSize = std::max(m_worldHalfSize, std::fabs(layer.center.x) + width * 0.5f);
        m_worldHalfSize = std::max(m_worldHalfSize, std::fabs(layer.center.z) + height * 0.5f);
        m_floorRegions.push_back({ { layer.center.x, layer.center.z }, { width * 0.5f, height * 0.5f },
            layer.layerDepth, getFloorColor(layer.groundTextureId), layer.id });
    }

    // m_runtimeMap.ropesの要素数分を順に処理する。各回で push_backを処理する。
    for (const NarakuMap::RopePoint& rope : m_runtimeMap.ropes)
    {
        // top は topを保持し、配列や一覧の参照位置を指定する。
        const int top = NarakuMap::FindLayerIndexById(m_runtimeMap, rope.topLayerId);
        // bottom は bottomを保持し、配列や一覧の参照位置を指定する。
        const int bottom = NarakuMap::FindLayerIndexById(m_runtimeMap, rope.bottomLayerId);

        if (top >= 0 && bottom >= 0)
        {
            m_ropePoints.push_back({ { rope.topXZ.x, rope.topXZ.z }, { rope.bottomXZ.x, rope.bottomXZ.z },
                m_runtimeMap.terrainLayers[top].layerDepth, m_runtimeMap.terrainLayers[bottom].layerDepth,
                rope.topLayerId, rope.bottomLayerId });
        }
    }

    // m_runtimeMap.layerGatesの要素数分を順に処理する。各回で runtimeGate.isEntryを更新する。runtimeGate.ropePosを更新する。
    for (const NarakuMap::LayerGatePoint& gate : m_runtimeMap.layerGates)
    {
        // layer は レイヤーを保持し、配列や一覧の参照位置を指定する。
        const int layer = NarakuMap::FindLayerIndexById(m_runtimeMap, gate.layerId);

        if (layer < 0)
        {
            continue;
        }

        // runtimeGate は runtimeGateを作業値として保持し、処理中に更新する。
        LayerGateState runtimeGate;
        runtimeGate.isEntry = gate.isEntry;
        runtimeGate.ropePos = { gate.ropeXZ.x, gate.ropeXZ.z };
        runtimeGate.loadPos = { gate.loadXZ.x, gate.loadXZ.z };
        runtimeGate.depth = m_runtimeMap.terrainLayers[layer].layerDepth;
        m_layerGates.push_back(runtimeGate);
    }

    // relic インデックスを用意する。
    // relicIndex は relic インデックスを保持し、配列や一覧の参照位置を指定する。
    int relicIndex = 0;

    // m_runtimeMap.miningPointsの要素数分を順に処理する。各回で runtimePoint.posを更新する。runtimePoint.visualTypeを更新する。
    for (const NarakuMap::MiningPoint& point : m_runtimeMap.miningPoints)
    {
        if (!point.enabled)
        {
            continue;
        }

        // runtimePoint は runtime 地点を作業値として保持し、処理中に更新する。
        MiningPoint runtimePoint;
        runtimePoint.pos = { point.xz.x, point.xz.z };
        runtimePoint.visualType = point.visualType;
        runtimePoint.discovered = point.discovered;
        runtimePoint.mined = false;
        runtimePoint.depth = getLayerDepthById(point.layerId);
        runtimePoint.relicName = point.relicName.empty() ? kRelicNames[relicIndex % 8] : point.relicName;
        ++relicIndex;
        m_miningPoints.push_back(runtimePoint);
    }

    // m_runtimeMap.fishingPointsの要素数分を順に処理する。各回で runtimePoint.posを更新する。runtimePoint.depthを更新する。
    for (const NarakuMap::FishingPoint& point : m_runtimeMap.fishingPoints)
    {
        // runtimePoint は runtime 地点を作業値として保持し、処理中に更新する。
        FishingPoint runtimePoint;
        runtimePoint.pos = { point.xz.x, point.xz.z };
        runtimePoint.depth = getLayerDepthById(point.layerId);
        runtimePoint.lake = point.lake;
        runtimePoint.id = point.id;
        m_fishingPoints.push_back(runtimePoint);
    }

    // 出現 敵一覧 For 現在 エリアを処理する。
    SpawnEnemiesForCurrentArea();

    // 条件 (placeAtStart) を確認する。
    if (placeAtStart)
    {
        m_player.pos = m_startPoint;
        m_player.depth = m_startDepth;
        m_player.floorLayerId = m_startLayerId;

        // レイヤー Gatesの要素数分を順に処理する。各回で m_player.posを更新する。m_player.depthを更新する。
        for (const LayerGateState& gate : m_layerGates)
        {
            if (gate.isEntry)
            {
                m_player.pos = gate.ropePos;
                m_player.depth = gate.depth;
                break;
            }
        }

        // playerLayerIndex は プレイヤー レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int playerLayerIndex = FindLayerIndexAt(m_player.pos, m_player.depth);

        if (playerLayerIndex >= 0)
        {
            m_player.floorLayerId =
                m_runtimeMap.terrainLayers[static_cast<std::size_t>(playerLayerIndex)].id;
        }

        m_player.previousDepth = m_player.depth;
        m_player.feetWorldY = GetGroundWorldY(
            m_player.pos, m_player.depth, m_player.floorLayerId);
        m_player.peakFeetWorldY = m_player.feetWorldY;
    }

    RebuildTerrainFloorBatch();
    RebuildEnemyBillboardBatch();
}

// 地表 実行時を組み立てる。
bool SceneNaraku::BuildSurfaceRuntime(bool spawnAtAbyssEntrance)
{
    // surfacePieces は surfacePiecesの一覧。対応する要素を取り出すときや順番に処理するときに使う。
    std::array<NarakuPiece::PieceData, kSurfaceFacilityOrder.size()> surfacePieces;
    // foundSurfacePieces は foundSurfacePiecesを保持し、条件を満たすか判定するために使う。
    std::array<bool, kSurfaceFacilityOrder.size()> foundSurfacePieces = {};
    // completedDirectory は GetSurfaceCompletedDirectoryRelativePath から取得した completedDirectory。後続の計算や参照に使う。
    const std::wstring completedDirectory = NarakuPiece::GetSurfaceCompletedDirectoryRelativePath();
    // searchPattern は searchPatternを保持し、FindFirstFileW に渡すときに使う。
    const std::wstring searchPattern = completedDirectory + L"\\*.json";
    // findData は find データを保持し、条件を満たすか判定するために使う。
    WIN32_FIND_DATAW findData = {};
    // findHandle は FindFirstFileW から取得した findHandle。後続処理を続けられるか判定するために使う。
    HANDLE findHandle = FindFirstFileW(searchPattern.c_str(), &findData);

    if (findHandle == INVALID_HANDLE_VALUE)
    {
        m_generationFailureSummary = u8"地上マップを読み込めませんでした。";
        m_generationFailureDetail = "completed surface piece directory is missing or empty";
        m_openGenerationFailurePopup = true;
        return false;
    }

    // 条件 (FindNextFileW(findHandle, &findData)) を満たす間繰り返す。各回で Closeを検索する。m_generationFailureSummaryを更新する。
    do
    {
        if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
        // piece は 小ステージを保持し、条件を満たすか判定するために使う。
        NarakuPiece::PieceData piece;
        // error は エラーを保持し、条件を満たすか判定するために使う。
        std::string error;
        // path は パスを保持し、条件を満たすか判定するために使う。
        const std::wstring path = completedDirectory + L"\\" + findData.cFileName;

        if (!NarakuPiece::LoadPieceData(path, piece, &error) || !piece.isSurface)
        {
            FindClose(findHandle);
            m_generationFailureSummary = u8"地上マップを読み込めませんでした。";
            m_generationFailureDetail = WideToUtf8(findData.cFileName) + ": " +
                (error.empty() ? "piece is not tagged as surface" : error);
            m_openGenerationFailurePopup = true;
            return false;
        }

        // typeIt は find から取得した typeIt。後続処理を続けられるか判定するために使う。
        const auto typeIt = std::find(kSurfaceFacilityOrder.begin(), kSurfaceFacilityOrder.end(), piece.surfaceFacility.type);

        if (typeIt == kSurfaceFacilityOrder.end())
        {
            FindClose(findHandle);
            m_generationFailureSummary = u8"地上マップを読み込めませんでした。";
            m_generationFailureDetail = WideToUtf8(findData.cFileName) + ": required surface facility type is not set";
            m_openGenerationFailurePopup = true;
            return false;
        }

        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const std::size_t index = static_cast<std::size_t>(std::distance(kSurfaceFacilityOrder.begin(), typeIt));

        if (foundSurfacePieces[index])
        {
            FindClose(findHandle);
            m_generationFailureSummary = u8"地上マップを読み込めませんでした。";
            m_generationFailureDetail = std::string("duplicate surface facility type: ") + NarakuPiece::ToString(piece.surfaceFacility.type);
            m_openGenerationFailurePopup = true;
            return false;
        }

        surfacePieces[index] = std::move(piece);
        foundSurfacePieces[index] = true;
    } while (FindNextFileW(findHandle, &findData));
    FindClose(findHandle);

    // missingTypeを用意する。
    // missingType は find から取得した missingType。後続処理を続けられるか判定するために使う。
    const auto missingType = std::find(foundSurfacePieces.begin(), foundSurfacePieces.end(), false);

    if (missingType != foundSurfacePieces.end())
    {
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const std::size_t index = static_cast<std::size_t>(std::distance(foundSurfacePieces.begin(), missingType));
        m_generationFailureSummary = u8"地上マップを読み込めませんでした。";
        m_generationFailureDetail = std::string("missing surface facility type: ") + NarakuPiece::ToString(kSurfaceFacilityOrder[index]);
        m_openGenerationFailurePopup = true;
        return false;
    }

    // 地表 マップを用意する。
    // surfaceMap は surface マップを作業値として保持し、処理中に更新する。
    NarakuMap::MapData surfaceMap;
    // layer は レイヤーを保持し、条件を満たすか判定するために使う。
    NarakuMap::TerrainLayer layer;
    layer.id = 1;
    layer.center = { 0.0f, 0.0f };
    layer.layerDepth = 0.0f;
    layer.gridWidth = 33;
    layer.gridHeight = 17;
    layer.cellSize = 2.0f;
    layer.groundTextureId = 0;
    layer.heights.assign(static_cast<std::size_t>(layer.gridWidth * layer.gridHeight), 0.0f);
    layer.vertexEnabled.assign(layer.heights.size(), 0);
    layer.cellAttributeFlags.assign(static_cast<std::size_t>((layer.gridWidth - 1) * (layer.gridHeight - 1)),
        NarakuMap::CellAttributeRemoved);
    layer.cellGroundTextureIds.assign(static_cast<std::size_t>((layer.gridWidth - 1) * (layer.gridHeight - 1)),
        layer.groundTextureId);

    // offsetsを用意する。
    // offsets は offsetsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
    const std::array<NarakuPiece::GridPoint, 5> offsets = {
        NarakuPiece::GridPoint{ 0, 0 }, NarakuPiece::GridPoint{ 8, 0 },
        NarakuPiece::GridPoint{ 16, 0 }, NarakuPiece::GridPoint{ 24, 0 },
        NarakuPiece::GridPoint{ 12, 8 } };
    // originX は 原点 X座標を保持し、関連する処理で状態や値を参照するために使う。
    const float originX = -32.0f;
    // originZ は 原点 Z座標を保持し、関連する処理で状態や値を参照するために使う。
    const float originZ = -16.0f;
    m_surfaceFacilities.clear();

    // surfacePiecesの要素数分を順に処理する。各回で layer.vertexEnabled[globalVertex]を更新する。layer.heights[globalVertex]を更新する。
    // pieceIndex は 小ステージ インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t pieceIndex = 0; pieceIndex < surfacePieces.size(); ++pieceIndex)
    {
        const NarakuPiece::PieceData& piece = surfacePieces[pieceIndex];
        // offsetX は オフセット X座標を保持し、関連する処理で状態や値を参照するために使う。
        const int offsetX = offsets[pieceIndex].x;
        // offsetZ は オフセット Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const int offsetZ = offsets[pieceIndex].z;

        // zが8以下の範囲を順に処理する。各回で layer.vertexEnabled[globalVertex]を更新する。layer.heights[globalVertex]を更新する。
        // z は Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int z = 0; z <= 8; ++z)
        {
            // xが8以下の範囲を順に処理する。各回で layer.vertexEnabled[globalVertex]を更新する。layer.heights[globalVertex]を更新する。
            // x は X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int x = 0; x <= 8; ++x)
            {
                // globalX は global X座標を保持し、関連する処理で状態や値を参照するために使う。
                const int globalX = offsetX + x;
                // globalZ は global Z座標を保持し、関連する処理で状態や値を参照するために使う。
                const int globalZ = offsetZ + z;
                // sourceX は 元 X座標を保持し、関連する処理で状態や値を参照するために使う。
                const int sourceX = std::min(7, x);
                // sourceZ は 元 Z座標を保持し、関連する処理で状態や値を参照するために使う。
                const int sourceZ = std::min(7, z);
                // globalVertex は global 頂点を保持し、配列や一覧の参照位置を指定する。
                const std::size_t globalVertex = static_cast<std::size_t>(globalZ * layer.gridWidth + globalX);
                // sourceVertex は 元 頂点を保持し、配列や一覧の参照位置を指定する。
                const std::size_t sourceVertex = static_cast<std::size_t>(sourceZ * piece.gridWidth + sourceX);
                layer.vertexEnabled[globalVertex] = 1;

                if (sourceVertex < piece.heights.size()) layer.heights[globalVertex] = piece.heights[sourceVertex];
            }
        }

        // zが8未満の範囲を順に処理する。各回で ground テクスチャ IDを更新する。フラグを更新する。
        // z は Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int z = 0; z < 8; ++z)
        {
            // xが8未満の範囲を順に処理する。各回で ground テクスチャ IDを更新する。フラグを更新する。
            // x は X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int x = 0; x < 8; ++x)
            {
                // globalX は global X座標を保持し、関連する処理で状態や値を参照するために使う。
                const int globalX = offsetX + x;
                // globalZ は global Z座標を保持し、関連する処理で状態や値を参照するために使う。
                const int globalZ = offsetZ + z;
                // sourceX は 元 X座標を保持し、関連する処理で状態や値を参照するために使う。
                const int sourceX = std::min(6, x);
                // sourceZ は 元 Z座標を保持し、関連する処理で状態や値を参照するために使う。
                const int sourceZ = std::min(6, z);
                // globalCell は global セルを保持し、配列や一覧の参照位置を指定する。
                const std::size_t globalCell = static_cast<std::size_t>(globalZ * (layer.gridWidth - 1) + globalX);
                // sourceCell は 元 セルを保持し、配列や一覧の参照位置を指定する。
                const std::size_t sourceCell = static_cast<std::size_t>(sourceZ * std::max(1, piece.gridWidth - 1) + sourceX);
                // flags は フラグを作業値として保持し、処理中に更新する。
                std::uint32_t flags = NarakuMap::CellAttributeNone;
                // groundTextureId は ground テクスチャ IDを保持し、assign に渡すときに使う。
                int groundTextureId = layer.groundTextureId;

                if (sourceCell < piece.cells.size())
                {
                    const NarakuPiece::CellData& cell = piece.cells[sourceCell];
                    groundTextureId = cell.groundTextureId;

                    if (cell.deleted) flags |= NarakuMap::CellAttributeRemoved;
                    if (!cell.walkable) flags |= NarakuMap::CellAttributeBlocked;
                    if (!cell.enemySpawnAllowed) flags |= NarakuMap::CellAttributeEnemySpawnBlocked;
                    if (cell.waterDepth == NarakuPiece::WaterDepth::Puddle) flags |= NarakuMap::CellAttributeWaterPuddle;
                    if (cell.waterDepth == NarakuPiece::WaterDepth::Pond) flags |= NarakuMap::CellAttributeWaterPond;
                    if (cell.waterDepth == NarakuPiece::WaterDepth::Lake) flags |= NarakuMap::CellAttributeWaterLake | NarakuMap::CellAttributeBlocked;
                }

                layer.cellAttributeFlags[globalCell] = flags;
                layer.cellGroundTextureIds[globalCell] = groundTextureId;
            }
        }

        // piece.environmentObjectsの要素数分を順に処理する。各回で object.modelIdを更新する。object.xzを更新する。
        for (const NarakuPiece::EnvironmentObjectData& pieceObject : piece.environmentObjects)
        {
            // object は オブジェクトを作業値として保持し、処理中に更新する。
            NarakuMap::EnvironmentObject object;
            object.modelId = pieceObject.modelId;
            object.xz = {
                originX + (static_cast<float>(offsetX + pieceObject.cell.x) + 0.5f) * layer.cellSize,
                originZ + (static_cast<float>(offsetZ + pieceObject.cell.z) + 0.5f) * layer.cellSize };
            object.layerId = layer.id;
            object.scaleX = pieceObject.scaleX;
            object.scaleY = pieceObject.scaleY;
            object.scaleZ = pieceObject.scaleZ;
            object.rotationQuarterTurns = pieceObject.rotationQuarterTurns;
            object.footprintAnchored = true;
            surfaceMap.environmentObjects.push_back(object);
        }

        // 条件 (piece.surfaceFacility.type != NarakuPiece::SurfaceFacilityType::None) を確認する。
        if (piece.surfaceFacility.type != NarakuPiece::SurfaceFacilityType::None)
        {
            // facility は facilityを作業値として保持し、処理中に更新する。
            SurfaceFacilityState facility;
            facility.type = piece.surfaceFacility.type;
            facility.center = {
                originX + static_cast<float>(offsetX + piece.surfaceFacility.cell.x + 1) * layer.cellSize,
                originZ + static_cast<float>(offsetZ + piece.surfaceFacility.cell.z + 1) * layer.cellSize };
            facility.interactionPoint = facility.center;
            // frontOffset は front オフセットを保持し、関連する処理で状態や値を参照するために使う。
            const float frontOffset = 3.0f;

            if (piece.surfaceFacility.facing == NarakuPiece::Direction::North) facility.interactionPoint.y -= frontOffset;
            else if (piece.surfaceFacility.facing == NarakuPiece::Direction::South) facility.interactionPoint.y += frontOffset;
            else if (piece.surfaceFacility.facing == NarakuPiece::Direction::East) facility.interactionPoint.x += frontOffset;
            else facility.interactionPoint.x -= frontOffset;
            facility.modelPath = piece.surfaceFacility.modelPath;
            m_surfaceFacilities.push_back(facility);

            // zが2未満の範囲を順に処理する。各回で layer.cellAttributeFlags[static_cast<std::size_t>(gz * (layer.gridWidth - 1) + gx)]を更新する。
            // z は Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int z = 0; z < 2; ++z)
                // xが2未満の範囲を順に処理する。各回で layer.cellAttributeFlags[static_cast<std::size_t>(gz * (layer.gridWidth - 1) + gx)]を更新する。
                // x は X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
                for (int x = 0; x < 2; ++x)
                {
                    // gx は gxを保持し、配列や一覧の参照位置を指定する。
                    const int gx = offsetX + piece.surfaceFacility.cell.x + x;
                    // gz は gzを保持し、配列や一覧の参照位置を指定する。
                    const int gz = offsetZ + piece.surfaceFacility.cell.z + z;

                    if (gx >= 0 && gx < layer.gridWidth - 1 && gz >= 0 && gz < layer.gridHeight - 1)
                        layer.cellAttributeFlags[static_cast<std::size_t>(gz * (layer.gridWidth - 1) + gx)] |= NarakuMap::CellAttributeBlocked;
                }

            // 条件 (!piece.surfaceFacility.modelPath.empty()) を確認する。
            if (!piece.surfaceFacility.modelPath.empty())
            {
                // object は オブジェクトを作業値として保持し、処理中に更新する。
                NarakuMap::EnvironmentObject object;
                object.modelId = GetSurfaceFacilityModelId(piece.surfaceFacility.type);
                object.xz = { facility.center.x + piece.surfaceFacility.offsetX, facility.center.y + piece.surfaceFacility.offsetZ };
                object.layerId = layer.id;
                object.scaleX = piece.surfaceFacility.scaleX;
                object.scaleY = piece.surfaceFacility.scaleY;
                object.scaleZ = piece.surfaceFacility.scaleZ;
                object.offsetY = piece.surfaceFacility.offsetY;
                object.rotationQuarterTurns = piece.surfaceFacility.rotationQuarterTurns;
                surfaceMap.environmentObjects.push_back(object);
            }
        }
    }

    // push_backを処理する。
    surfaceMap.terrainLayers.push_back(std::move(layer));
    // spawnType は spawnTypeを保持し、処理結果として呼び出し元へ返す。
    const NarakuPiece::SurfaceFacilityType spawnType = spawnAtAbyssEntrance
        ? NarakuPiece::SurfaceFacilityType::AbyssEntrance : NarakuPiece::SurfaceFacilityType::Home;
    // spawn は find_if から取得した spawn。後続処理を続けられるか判定するために使う。
    auto spawn = std::find_if(m_surfaceFacilities.begin(), m_surfaceFacilities.end(),
        [spawnType](const SurfaceFacilityState& value) { return value.type == spawnType; });
    if (spawn == m_surfaceFacilities.end()) return false;
    surfaceMap.playerStartPoint = { { spawn->interactionPoint.x, spawn->interactionPoint.y }, 1 };
    surfaceMap.returnPoint = surfaceMap.playerStartPoint;
    m_runtimeMap = std::move(surfaceMap);
    m_currentAreaIndex = -1;
    BuildCurrentAreaRuntime(true);
    m_enemies.clear();
    m_miningPoints.clear();
    m_fishingPoints.clear();
    m_groundRelics.clear();
    m_groundFoods.clear();
    m_pins = m_surfacePins;
    return true;
}

// モードを更新する。
void SceneNaraku::EnterSurface(bool spawnAtAbyssEntrance)
{
    if (m_webCampaign)
    {
        PlaceWebCampaignAtGate(!spawnAtAbyssEntrance);
        m_mode = Mode::Explore;
        return;
    }
    if (!BuildSurfaceRuntime(spawnAtAbyssEntrance)) return;
    m_mode = Mode::Surface;
}

// Interact 地表の条件を満たす場合に処理する。
void SceneNaraku::TryInteractSurface()
{
    // facility は min_element から取得した facility。後続処理を続けられるか判定するために使う。
    const auto facility = std::min_element(m_surfaceFacilities.begin(), m_surfaceFacilities.end(),
        [this](const SurfaceFacilityState& lhs, const SurfaceFacilityState& rhs)
        { return Distance(lhs.interactionPoint, m_player.pos) < Distance(rhs.interactionPoint, m_player.pos); });
    if (facility == m_surfaceFacilities.end() || Distance(facility->interactionPoint, m_player.pos) > 2.5f) return;
    // (facility->type) に応じて NarakuPiece::SurfaceFacilityType::Home と NarakuPiece::SurfaceFacilityType::Shop と NarakuPiece::SurfaceFacilityType::Armory と NarakuPiece::SurfaceFacilityType::RestaurantQuestDesk と NarakuPiece::SurfaceFacilityType::AbyssEntrance などの処理を振り分ける。
    switch (facility->type)
    {
    case NarakuPiece::SurfaceFacilityType::Home: m_mode = Mode::Home; break;
    case NarakuPiece::SurfaceFacilityType::Shop: m_mode = Mode::GeneralShop; break;
    case NarakuPiece::SurfaceFacilityType::Armory: m_mode = Mode::Armory; break;
    case NarakuPiece::SurfaceFacilityType::RestaurantQuestDesk: m_mode = Mode::Restaurant; break;
    case NarakuPiece::SurfaceFacilityType::AbyssEntrance: m_mode = Mode::AbyssEntrance; break;
    default: break;
    }
}

// 地表の状態を進める。
void SceneNaraku::UpdateSurface(float dt)
{
    // previousPosition は 直前 位置を保持し、Distance に渡すときに使う。
    const Vec2 previousPosition = m_player.pos;
    UpdateCameraControls();
    ClampDebugPlayerParams();
    m_player.previousDepth = m_player.depth;
    m_player.previousWorldY = m_player.feetWorldY;
    UpdateMovement(dt);
    m_surfaceWasMoving = Distance(previousPosition, m_player.pos) > 0.0001f;

    if (m_player.stamina < GetMaxStamina())
        m_player.stamina = std::min(GetMaxStamina(), m_player.stamina +
            m_debugPlayerParams.staminaRecoverPerSecond * GetStaminaRecoveryMultiplier() * dt);
    if (IsActionInteractTrigger()) TryInteractSurface();
}

// Use レイヤー 出入口の条件を満たす場合に処理する。
void SceneNaraku::TryUseLayerGate(int gateIndex)
{
    if (gateIndex < 0 || gateIndex >= static_cast<int>(m_layerGates.size()))
    {
        return;
    }

    // & gateを用意する。
    LayerGateState& gate = m_layerGates[gateIndex];

    if (gate.disabled)
    {
        ShowCenterNotification(u8"この層間口は使用できない！");
        return;
    }

    if (gate.destinationAreaIndex >= 0)
    {
        if (gate.destinationAreaIndex < static_cast<int>(m_areas.size()) && m_areas[gate.destinationAreaIndex].generated)
        {
#if !defined(NARAKU_EDITOR_BUILD)
            // destinationDepth は 移動先 深度を保持し、条件を満たすか判定するために使う。
            const int destinationDepth = m_areas[static_cast<std::size_t>(gate.destinationAreaIndex)].depth;

            if (destinationDepth > GetCurrentDepth() &&
                destinationDepth > GetRankMaximumDepth(m_adventurerRank) &&
                !m_uninsuredDescentAcceptedThisDive)
            {
                m_pendingUninsuredGateIndex = gateIndex;
                m_mode = Mode::UninsuredDescentConfirm;
                return;
            }
#endif
            BeginLayerTransition(gateIndex, gate.destinationAreaIndex);
            return;
        }

        SaveCurrentAreaState();
        m_loadingSourceGateIndex = gateIndex;
        m_loadingStep = 0;
        m_loadingProgress = 0.05f;
        const AreaState& destinationArea = m_areas[static_cast<std::size_t>(gate.destinationAreaIndex)];
        std::ostringstream loadingStatus;
        loadingStatus << u8"準備中: 第" << destinationArea.depth << u8"層 "
            << GetSublayerName(destinationArea.sublayer) << u8" エリア" << destinationArea.areaNumber;
        m_loadingStatus = loadingStatus.str();
        m_mode = Mode::Loading;
        return;
    }

    ShowCenterNotification(u8"接続先がありません。");
}

// レイヤー Transitionを開始する。
void SceneNaraku::BeginLayerTransition(int sourceGateIndex, int destinationAreaIndex)
{
    if (sourceGateIndex < 0 || sourceGateIndex >= static_cast<int>(m_layerGates.size()) ||
        destinationAreaIndex < 0 || destinationAreaIndex >= static_cast<int>(m_areas.size()))
    {
        return;
    }

    // destination 出入口 インデックスを用意する。
    // destinationGateIndex は 移動先 Gate インデックスを保持し、一覧から対象を特定するために使う。
    int destinationGateIndex = -1;
    const std::vector<LayerGateState>& destinationGates = m_areas[destinationAreaIndex].layerGates;

    // iがstatic_cast<int>(destinationGates.size())未満の範囲を順に処理する。各回で destination 出入口 インデックスを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int i = 0; i < static_cast<int>(destinationGates.size()); ++i)
    {
        if (destinationGates[i].connectionId == m_layerGates[sourceGateIndex].connectionId)
        {
            destinationGateIndex = i;
            break;
        }
    }

    if (destinationGateIndex < 0)
    {
        ShowCenterNotification(u8"層間口の接続情報が不正です。");
        return;
    }

    if (m_cookingTarget != CookingTarget::None)
    {
        CancelCooking(u8"層間移動を開始したため調理を中断しました。料理セットの使用回数は戻りません。");
    }

    // 元 深度を用意する。
    // sourceDepth は GetCurrentDepth から取得した 元 深度。後続処理を続けられるか判定するために使う。
    const int sourceDepth = GetCurrentDepth();
    // destinationDepth は 移動先 深度を保持し、条件を満たすか判定するために使う。
    const int destinationDepth = m_areas[static_cast<std::size_t>(destinationAreaIndex)].depth;

    if (sourceDepth != destinationDepth)
    {
        BeginDepthDirectionAnimation(destinationDepth);
    }

    // transition 元 出入口 インデックスを更新する。
    m_transitionSourceGateIndex = sourceGateIndex;
    m_transitionDestinationAreaIndex = destinationAreaIndex;
    m_transitionDestinationGateIndex = destinationGateIndex;
    m_layerTransitionProgress = 0.0f;
    m_layerTransitionVisualOffset = 0.0f;
    m_layerTransitionAscending = m_layerGates[sourceGateIndex].isEntry;
    const LayerGateState& sourceGate = m_layerGates[sourceGateIndex];
    // sourceFloor は FindFloorAt から取得した 元 床。後続処理を続けられるか判定するために使う。
    const FloorRegion* sourceFloor = FindFloorAt(sourceGate.ropePos, sourceGate.depth);

    if (sourceFloor != nullptr)
    {
        // feetY は GetGroundWorldY から取得した feet Y座標。後続処理を続けられるか判定するために使う。
        const float feetY = GetGroundWorldY(sourceGate.ropePos, sourceGate.depth, sourceFloor->layerId);

        if (!IntersectsEnvironmentCollider(sourceGate.ropePos, feetY, 0.30f, 1.40f))
        {
            m_player.pos = sourceGate.ropePos;
            m_player.depth = sourceGate.depth;
            m_player.floorLayerId = sourceFloor->layerId;
            m_player.feetWorldY = m_player.previousWorldY = m_player.peakFeetWorldY = feetY;
        }
    }

    m_player.onRope = false;
    SaveCurrentAreaState();
    m_mode = Mode::LayerTransition;
}

// 深度 Direction アニメーションを開始する。
void SceneNaraku::BeginDepthDirectionAnimation(int destinationDepth)
{
    EndDepthDirectionAnimation();

    if (destinationDepth < 1 || destinationDepth > 5) return;

    // m_depthDirectionTexturesの要素数分を順に処理する。各回で SAFE_DELETEを処理する。深度 Direction アニメーションを終える。
    for (std::size_t textureIndex = 0; textureIndex < m_depthDirectionTextures.size(); ++textureIndex)
    {
        // path は パスを保持し、Create に渡すときに使う。
        std::ostringstream path;
        path << "Assets/Texture/Direction/depth_" << destinationDepth
            << "_ss_" << textureIndex << ".dds";
        // texture は テクスチャを保持し、条件を満たすか判定するために使う。
        Texture* texture = new Texture();

        if (FAILED(texture->Create(path.str().c_str())))
        {
            SAFE_DELETE(texture);
            EndDepthDirectionAnimation();
            return;
        }

        m_depthDirectionTextures[textureIndex] = texture;
    }

    // 深度 Direction 経過を更新する。
    m_depthDirectionElapsed = 0.0f;
    m_depthDirectionAccelerated = false;
    m_depthDirectionActive = true;
}

// 深度 Direction アニメーションを終える。
void SceneNaraku::EndDepthDirectionAnimation()
{
    // 深度 Direction Texturesの要素数分を順に処理する。各回で SAFE_DELETEを処理する。
    for (Texture*& texture : m_depthDirectionTextures)
    {
        SAFE_DELETE(texture);
    }

    m_depthDirectionElapsed = 0.0f;
    m_depthDirectionAccelerated = false;
    m_depthDirectionActive = false;
}

// 深度 Direction アニメーションの状態を進める。
void SceneNaraku::UpdateDepthDirectionAnimation(float dt)
{
    if (!m_depthDirectionActive) return;
    if (IsActionUIConfirmTrigger()) m_depthDirectionAccelerated = true;

    // playbackScaleを用意する。
    // playbackScale は playback 倍率を保持し、関連する処理で状態や値を参照するために使う。
    const float playbackScale = m_depthDirectionAccelerated
        ? kDepthDirectionAcceleratedScale
        : 1.0f;
    m_depthDirectionElapsed += dt * playbackScale;
    // duration は durationを保持し、更新時の経過や発動の可否を判定するために使う。
    const float duration = static_cast<float>(kDepthDirectionFrameCount) /
        kDepthDirectionFramesPerSecond;
    if (m_depthDirectionElapsed >= duration)
    {
        EndDepthDirectionAnimation();
    }
}

// m_generationFailureSummaryを更新する。m_generationFailureDetailを更新する。
void SceneNaraku::ReportGenerationFailure(const std::string& summary, const std::string& detail)
{
    m_generationFailureSummary = summary;
    m_generationFailureDetail = detail.empty() ? u8"生成器から詳細理由が返されませんでした。" : detail;
    m_openGenerationFailurePopup = true;

    // _mkdirを処理する。
    _mkdir("Assets");
    _mkdir("Assets/Logs");
    // log は ログを保持し、条件を満たすか判定するために使う。
    std::ofstream log("Assets/Logs/naraku_generation_failure.log", std::ios::app);

    if (log)
    {
        log << "=== Generation failure ===\n" << m_generationFailureSummary << '\n'
            << m_generationFailureDetail << "\n\n";
    }
}

#if defined(NARAKU_EDITOR_BUILD)
// エディタ プレビュー Generationの状態を進める。
void SceneNaraku::UpdateEditorPreviewGeneration()
{
    if (m_editorPreviewGenerationFailed) return;

    // 条件 (m_loadingStep == 0) を確認する。
    if (m_loadingStep == 0)
    {
        m_loadingStep = 1;
        m_loadingProgress = 0.01f;
        m_loadingStatus = u8"15段階の接続構成を生成しています...";
        return;
    }

    // 条件 (m_loadingStep == 1) を確認する。
    if (m_loadingStep == 1)
    {
        m_generationFailureSummary.clear();
        m_generationFailureDetail.clear();
        m_openGenerationFailurePopup = false;

        if (!ResetRun(false))
        {
            m_editorPreviewGenerationFailed = true;
            m_mode = Mode::Loading;
            m_loadingStatus = u8"生成に失敗しました。";
            return;
        }

        // エディタ プレビュー 開始 エリアを更新する。
        m_editorPreviewStartArea = m_currentAreaIndex;
        m_editorPreviewGenerationCursor = 0;
        m_editorPreviewGenerationCompleted = 1;
        m_editorPreviewGenerationTotal = static_cast<int>(m_areas.size());
        m_loadingProgress = m_editorPreviewGenerationTotal > 0
            ? static_cast<float>(m_editorPreviewGenerationCompleted) /
                static_cast<float>(m_editorPreviewGenerationTotal)
            : 0.0f;
        m_loadingStep = 2;
        m_mode = Mode::Loading;
        return;
    }

    // 条件 (m_editorPreviewGenerationCursor < static_cast<int>(m_areas.size()) && m_areas[sta など を満たす間繰り返す。
    while (m_editorPreviewGenerationCursor < static_cast<int>(m_areas.size()) &&
        m_areas[static_cast<std::size_t>(m_editorPreviewGenerationCursor)].generated)
    {
        ++m_editorPreviewGenerationCursor;
    }

    // 条件 (m_editorPreviewGenerationCursor >= static_cast<int>(m_areas.size())) を確認する。
    if (m_editorPreviewGenerationCursor >= static_cast<int>(m_areas.size()))
    {
        ActivateArea(m_editorPreviewStartArea, false);
        m_player.pos = m_startPoint;
        m_player.depth = m_startDepth;
        m_player.floorLayerId = m_startLayerId;
        m_player.feetWorldY = GetGroundWorldY(
            m_player.pos, m_player.depth, m_player.floorLayerId);
        m_player.peakFeetWorldY = m_player.feetWorldY;
        m_loadingProgress = 1.0f;
        m_loadingStatus = u8"生成完了";
        m_editorPreviewGenerationActive = false;
        m_mode = Mode::Explore;
        return;
    }

    // エリア インデックスを用意する。
    // areaIndex は エリア インデックスを保持し、配列や一覧の参照位置を指定する。
    const int areaIndex = m_editorPreviewGenerationCursor;
    const AreaState& area = m_areas[static_cast<std::size_t>(areaIndex)];
    std::ostringstream status;
    status << u8"生成中: 第" << area.depth << u8"層 " << GetSublayerName(area.sublayer)
        << u8" エリア" << area.areaNumber << "  ("
        << m_editorPreviewGenerationCompleted << '/' << m_editorPreviewGenerationTotal << ')';
    m_loadingStatus = status.str();

    // errorを用意する。
    // error は エラーを保持し、条件を満たすか判定するために使う。
    std::string error;

    if (!GeneratePlannedArea(areaIndex, error))
    {
        // summary は summaryを保持し、ReportGenerationFailure に渡すときに使う。
        std::ostringstream summary;
        summary << u8"15段階生成プレビューに失敗しました: 第" << area.depth << u8"層 "
            << GetSublayerName(area.sublayer) << u8" エリア" << area.areaNumber
            << " / seed=" << m_editorPreviewGenerationSeed;
        ReportGenerationFailure(summary.str(), error);
        m_editorPreviewGenerationFailed = true;
        m_loadingStatus = u8"生成に失敗しました。";
        return;
    }

    ++m_editorPreviewGenerationCompleted;
    ++m_editorPreviewGenerationCursor;
    m_loadingProgress = m_editorPreviewGenerationTotal > 0
        ? static_cast<float>(m_editorPreviewGenerationCompleted) /
            static_cast<float>(m_editorPreviewGenerationTotal)
        : 1.0f;
}
#endif

// ロード画面のフレームごとに、行き先の生成と到着位置の確定を進める。
// 横移動では移動元の状態を退避し、行き先が利用できない場合は探索状態へ戻す。
void SceneNaraku::UpdateLoading()
{
#if defined(NARAKU_EDITOR_BUILD)
    if (m_editorPreviewGenerationActive)
    {
        UpdateEditorPreviewGeneration();
        return;
    }
#endif
    if (m_loadingStep == 0)
    {
        m_loadingStep = 1;
        m_loadingProgress = 0.15f;
        return;
    }

    if (m_loadingHorizontalDestinationAreaIndex >= 0)
    {
        // destination は 移動先を保持し、配列や一覧の参照位置を指定する。
        const int destination = m_loadingHorizontalDestinationAreaIndex;

        if (destination >= static_cast<int>(m_areas.size()))
        {
            m_loadingHorizontalDestinationAreaIndex = -1;
            m_mode = Mode::Explore;
            return;
        }

        // source は 元を保持し、条件を満たすか判定するために使う。
        const int source = m_currentAreaIndex;
        // 行き先で着地点が確定しなければ移動元へ戻せるよう、移動開始時のプレイヤー状態を退避する。
        const PlayerState sourcePlayer = m_player;
        // sourceActiveRope は 元 有効 ロープを保持し、関連する処理で状態や値を参照するために使う。
        const int sourceActiveRope = m_activeRope;
        // error は エラーを保持し、条件を満たすか判定するために使う。
        std::string error;

        if (!m_areas[static_cast<size_t>(destination)].generated && !GeneratePlannedArea(destination, error))
        {
            if (m_currentAreaIndex != source) ActivateArea(source, false);
            m_player = sourcePlayer;
            m_activeRope = sourceActiveRope;
            ReportGenerationFailure(u8"横接続先の生成に失敗しました。", error);
            m_loadingHorizontalDestinationAreaIndex = -1;
            m_loadingHorizontalDirection = -1;
            m_loadingStep = 0;
            m_loadingProgress = 0.0f;
            m_mode = Mode::Explore;
            return;
        }

        ActivateArea(destination, false);
        constexpr float arrivalInset = 5.0f;
        // reverseDirection は reverse 方向を保持し、GetHorizontalBoundary に渡すときに使う。
        const int reverseDirection = (m_loadingHorizontalDirection + 2) % 4;
        // alongZ は along Z座標のフラグ。条件分岐の切り替えに使う。
        const bool alongZ = reverseDirection == 0 || reverseDirection == 2;
        const float inward = reverseDirection == 0 || reverseDirection == 3 ? 1.0f : -1.0f;
        // boundary は GetHorizontalBoundary から取得した boundary。後続の計算や参照に使う。
        const float boundary = GetHorizontalBoundary(reverseDirection);
        // arrivalAxis は arrival 軸を保持し、関連する処理で状態や値を参照するために使う。
        const float arrivalAxis = boundary + inward * arrivalInset;
        // desired は desiredを保持し、Distance に渡すときに使う。
        const Vec2 desired = alongZ ? Vec2{ m_loadingHorizontalLateralPosition, arrivalAxis }
            : Vec2{ arrivalAxis, m_loadingHorizontalLateralPosition };

        // * arrivalLayerを用意する。
        // arrivalLayer は arrival レイヤーを保持し、条件を満たすか判定するために使う。
        const NarakuMap::TerrainLayer* arrivalLayer = nullptr;
        // arrival は arrivalを作業値として保持し、処理中に更新する。
        Vec2 arrival = {};
        // bestDistance は best 距離を保持し、条件を満たすか判定するために使う。
        float bestDistance = std::numeric_limits<float>::max();
        const auto considerArrival = [&](const NarakuMap::TerrainLayer& layer, const Vec2& position)
        {
            // distance は Distance から取得した 距離。後続処理を続けられるか判定するために使う。
            const float distance = Distance(position, desired);
            const float inset = ((alongZ ? position.y : position.x) - boundary) * inward;

            if (inset <= kHorizontalTransitionInset || distance > arrivalInset || distance >= bestDistance ||
                !CanStandAt(position, layer.layerDepth, layer.id) ||
                (GetCellAttributeFlagsAt(position, layer.layerDepth, layer.id) & NarakuMap::CellAttributeWaterLake) != 0u ||
                IntersectsEnvironmentCollider(position, GetGroundWorldY(position, layer.layerDepth, layer.id), 0.30f, 1.40f))
            {
                return;
            }

            // exit は exitを保持し、条件を満たすか判定するために使う。
            Vec2 exit = position;
            // exitAxis は exit 軸を保持し、関連する処理で状態や値を参照するために使う。
            const float exitAxis = boundary + inward * (kHorizontalTransitionInset - 0.1f);

            if (alongZ) exit.y = exitAxis;
            else exit.x = exitAxis;

            if (Distance(ResolveFloorMove(position, exit, layer.layerDepth, 0.30f, 1.40f,
                    nullptr, layer.id), exit) > 0.01f)
                return;
            arrivalLayer = &layer;
            arrival = position;
            bestDistance = distance;
        };

        // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で considerArrivalを処理する。
        for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
        {
            if (layer.previewOnly) continue;
            considerArrival(layer, desired);
            // minX は 最小 X座標を保持し、considerArrival に渡すときに使う。
            const float minX = layer.center.x - (layer.gridWidth - 1) * layer.cellSize * 0.5f;
            // minZ は 最小 Z座標を保持し、considerArrival に渡すときに使う。
            const float minZ = layer.center.z - (layer.gridHeight - 1) * layer.cellSize * 0.5f;
            // nearEdge は nearEdgeを保持し、considerArrival に渡すときに使う。
            const float nearEdge = boundary + inward * (kHorizontalTransitionInset + 0.5f);
            const int lateralCells = (alongZ ? layer.gridWidth : layer.gridHeight) - 1;

            // cellがlateralCells未満の範囲を順に処理する。各回で considerArrivalを処理する。
            for (int cell = 0; cell < lateralCells; ++cell)
            {
                // lateral は lateralを保持し、considerArrival に渡すときに使う。
                const float lateral = (alongZ ? minX : minZ) + (cell + 0.5f) * layer.cellSize;
                considerArrival(layer, alongZ ? Vec2{ lateral, nearEdge } : Vec2{ nearEdge, lateral });
            }

            // zがlayer.gridHeight - 1未満の範囲を順に処理する。各回で considerArrivalを処理する。
            for (int z = 0; z < layer.gridHeight - 1; ++z)
                // xがlayer.gridWidth - 1未満の範囲を順に処理する。各回で considerArrivalを処理する。
                for (int x = 0; x < layer.gridWidth - 1; ++x)
                    considerArrival(layer, { minX + (x + 0.5f) * layer.cellSize, minZ + (z + 0.5f) * layer.cellSize });
        }

        if (arrivalLayer == nullptr)
        {
            ActivateArea(source, false);
            m_player = sourcePlayer;
            m_activeRope = sourceActiveRope;
            m_loadingHorizontalDestinationAreaIndex = -1;
            m_loadingHorizontalDirection = -1;
            m_loadingStep = 0;
            m_loadingProgress = 0.0f;
            m_mode = Mode::Explore;
            ShowCenterNotification(u8"横接続先に安全な足場がありません。");
            return;
        }

        m_player.pos = arrival;
        m_player.depth = arrivalLayer->layerDepth;
        m_player.floorLayerId = arrivalLayer->id;
        m_player.previousDepth = m_player.depth;
        m_player.grounded = true;
        m_player.verticalSpeed = 0.0f;
        m_player.feetWorldY = GetGroundWorldY(
            m_player.pos, m_player.depth, m_player.floorLayerId);
        m_player.previousWorldY = m_player.feetWorldY;
        m_player.peakFeetWorldY = m_player.feetWorldY;
        m_player.airTime = 0.0f;
        m_player.lastSafeGroundPos = m_player.pos;
        m_player.lastSafeGroundDepth = m_player.depth;
        m_player.lastSafeGroundLayerId = m_player.floorLayerId;
        m_player.hasSafeGroundPos = true;
        AreaState& arrivedArea = m_areas[static_cast<size_t>(destination)];

        if (!arrivedArea.firstAreaExpAwarded)
        {
            arrivedArea.firstAreaExpAwarded = true;
            arrivedArea.firstAreaRewardAwarded = true;
            ++m_result.firstAreaCount;
            AwardExp(static_cast<int>(std::round(100.0f * GetDepthExpMultiplier(arrivedArea.depth))));
        }

        m_loadingHorizontalDestinationAreaIndex = -1;
        m_loadingHorizontalDirection = -1;
        m_horizontalTransitionLocked = false;
        m_loadingStep = 0;
        m_loadingProgress = 1.0f;
        m_mode = Mode::Explore;
        UpdateImportantQuestArrival();
        SaveProgress();
        return;
    }

    if (m_loadingStep != 1 || m_currentAreaIndex < 0 ||
        m_loadingSourceGateIndex < 0 || m_loadingSourceGateIndex >= static_cast<int>(m_layerGates.size()))
    {
        m_mode = Mode::Explore;
        return;
    }

    // parent エリア インデックスを用意する。
    // parentAreaIndex は parent エリア インデックスを保持し、一覧から対象を特定するために使う。
    const int parentAreaIndex = m_currentAreaIndex;
    // sourceGateIndex は 元 Gate インデックスを保持し、配列や一覧の参照位置を指定する。
    const int sourceGateIndex = m_loadingSourceGateIndex;
    // destinationAreaIndex は 移動先 エリア インデックスを保持し、配列や一覧の参照位置を指定する。
    const int destinationAreaIndex = m_layerGates[sourceGateIndex].destinationAreaIndex;

    if (destinationAreaIndex < 0 || destinationAreaIndex >= static_cast<int>(m_areas.size()))
    {
        m_mode = Mode::Explore;
        ReportGenerationFailure(u8"接続先エリアを生成できませんでした。", u8"層間出入口に有効な接続先エリアが設定されていません。" );
        ShowCenterNotification(u8"接続先がありません。詳細を表示します。");
        return;
    }

    // error は エラーを保持し、条件を満たすか判定するために使う。
    std::string error;
    m_loadingProgress = 0.45f;
    const AreaState& destinationArea = m_areas[static_cast<std::size_t>(destinationAreaIndex)];
    std::ostringstream loadingStatus;
    loadingStatus << u8"生成中: 第" << destinationArea.depth << u8"層 "
        << GetSublayerName(destinationArea.sublayer) << u8" エリア" << destinationArea.areaNumber;
    m_loadingStatus = loadingStatus.str();

    if (!GeneratePlannedArea(destinationAreaIndex, error))
    {
        ActivateArea(parentAreaIndex, false);
        ++m_layerGates[sourceGateIndex].generationFailures;
        SaveCurrentAreaState();
        m_mode = Mode::Explore;
        m_loadingProgress = 0.0f;
        m_loadingStep = 0;
        // summary は summaryを保持し、ReportGenerationFailure に渡すときに使う。
        std::ostringstream summary;
        summary << u8"接続先の生成に失敗しました: 第" << destinationArea.depth << u8"層 "
            << GetSublayerName(destinationArea.sublayer) << u8" エリア" << destinationArea.areaNumber;
        ReportGenerationFailure(summary.str(), error);
        ShowCenterNotification(u8"接続先の生成に失敗しました。詳細を表示します。");
        return;
    }

    ActivateArea(parentAreaIndex, false);
    m_layerGates[sourceGateIndex].previewReady = true;
    m_discoveredGateArea = parentAreaIndex;
    m_discoveredGateIndex = sourceGateIndex;
    m_discoveredGatePulseAt = -1.0;
    SaveCurrentAreaState();
    m_loadingProgress = 1.0f;
    m_loadingStep = 0;
    m_mode = Mode::Explore;
    ShowCenterNotification(u8"ルート情報を取得しました。もう一度Fで進入します。");
}

// レイヤー Transitionの状態を進める。
void SceneNaraku::UpdateLayerTransition(float dt)
{
    m_layerTransitionProgress = std::min(1.0f, m_layerTransitionProgress + dt / kLayerTransitionDuration);
    // direction は 方向を保持し、関連する処理で状態や値を参照するために使う。
    const float direction = m_layerTransitionAscending ? 1.0f : -1.0f;
    m_layerTransitionVisualOffset = direction * kLayerTransitionHeight * m_layerTransitionProgress;

    // 条件 (m_layerTransitionAscending) を確認する。
    if (m_layerTransitionAscending)
    {
        m_player.upperLoad += kLayerTransitionHeight * dt / kLayerTransitionDuration;

        if (m_player.upperLoad >= kUpperLoadLimit)
        {
            TriggerUpperLoad();
            m_player.upperLoad = 0.0f;

            if (m_mode != Mode::LayerTransition) return;
        }
    }

    // fade 開始 進行状況を用意する。
    // fadeStartProgress は fade 開始 進捗を保持し、条件を満たすか判定するために使う。
    const float fadeStartProgress = 1.0f - kScreenFadeDuration / kLayerTransitionDuration;

    if (m_screenFadePhase == ScreenFadePhase::None && m_layerTransitionProgress >= fadeStartProgress)
    {
        BeginScreenFade(ScreenFadeAction::LayerTransition);
    }

    if (m_screenFadePhase != ScreenFadePhase::None) UpdateScreenFade(dt);
}

// Screen_Fadeを開始する。
void SceneNaraku::BeginScreenFade(ScreenFadeAction action)
{
    if (action == ScreenFadeAction::None || m_screenFadePhase != ScreenFadePhase::None) return;
    m_screenFadeAction = action;
    m_screenFadePhase = ScreenFadePhase::FadeOut;
    m_screenFadeAlpha = 0.0f;
}

// Screen_Fadeの状態を進める。
void SceneNaraku::UpdateScreenFade(float dt)
{
    if (m_screenFadePhase == ScreenFadePhase::None) return;
    // delta は 差分を保持し、関連する処理で状態や値を参照するために使う。
    const float delta = dt / kScreenFadeDuration;

    if (m_screenFadePhase == ScreenFadePhase::FadeOut)
    {
        m_screenFadeAlpha = std::min(1.0f, m_screenFadeAlpha + delta);

        if (m_screenFadeAlpha < 1.0f) return;

        // 操作を用意する。
        // action は 操作を保持し、条件を満たすか判定するために使う。
        const ScreenFadeAction action = m_screenFadeAction;

        if (action == ScreenFadeAction::StartDive) CompleteStartDive();
        else if (action == ScreenFadeAction::LayerTransition) CompleteLayerTransition();
        m_screenFadeAction = ScreenFadeAction::None;
        m_screenFadePhase = ScreenFadePhase::FadeIn;
        return;
    }

    // m_screenFadeAlphaを更新する。
    m_screenFadeAlpha = std::max(0.0f, m_screenFadeAlpha - delta);

    if (m_screenFadeAlpha <= 0.0f)
    {
        m_screenFadeAlpha = 0.0f;
        m_screenFadePhase = ScreenFadePhase::None;
    }
}

// 現在 エリア 状態を保存する。Activate エリアを処理する。
void SceneNaraku::CompleteLayerTransition()
{
    SaveCurrentAreaState();
    // sourceArea は 元 エリアを保持し、配列や一覧の参照位置を指定する。
    const int sourceArea = m_currentAreaIndex;
    // sourcePlayer は 元 プレイヤーを保持し、関連する処理で状態や値を参照するために使う。
    const PlayerState sourcePlayer = m_player;
    // sourceGate は 元 Gateを保持し、配列や一覧の参照位置を指定する。
    const int sourceGate = m_transitionSourceGateIndex;
    // destinationArea は 移動先 エリアを保持し、配列や一覧の参照位置を指定する。
    const int destinationArea = m_transitionDestinationAreaIndex;
    // destinationGate は 移動先 Gateを保持し、配列や一覧の参照位置を指定する。
    const int destinationGate = m_transitionDestinationGateIndex;
    // validArea は 有効 エリアのフラグ。条件分岐の切り替えに使う。
    const bool validArea = destinationArea >= 0 && destinationArea < static_cast<int>(m_areas.size()) &&
        m_areas[static_cast<std::size_t>(destinationArea)].generated;
    if (validArea) ActivateArea(destinationArea, false);

    // arrivedを用意する。
    // arrived は arrivedのフラグ。条件分岐の切り替えに使う。
    bool arrived = false;

    if (validArea && destinationGate >= 0 && destinationGate < static_cast<int>(m_layerGates.size()))
    {
        const LayerGateState& gate = m_layerGates[destinationGate];
        // gateLayerId は gate レイヤー IDを保持し、条件を満たすか判定するために使う。
        int gateLayerId = -1;

        // m_runtimeMap.layerGatesの要素数分を順に処理する。各回で 出入口 レイヤー IDを更新する。
        for (const auto& mapGate : m_runtimeMap.layerGates)
        {
            if (mapGate.isEntry == gate.isEntry &&
                Distance({ mapGate.ropeXZ.x, mapGate.ropeXZ.z }, gate.ropePos) <= 0.001f)
            {
                // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
                const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, mapGate.layerId);

                if (layerIndex < 0 || m_runtimeMap.terrainLayers[layerIndex].layerDepth != gate.depth) continue;
                gateLayerId = mapGate.layerId;
                break;
            }
        }

        // { gate.ropePos, gate.loadPos }の要素数分を順に処理する。各回で m_player.posを更新する。m_player.depthを更新する。
        for (const Vec2& position : { gate.ropePos, gate.loadPos })
        {
            if (gateLayerId < 0 || !CanStandAt(position, gate.depth, gateLayerId)) continue;
            // feetY は GetGroundWorldY から取得した feet Y座標。後続処理を続けられるか判定するために使う。
            const float feetY = GetGroundWorldY(position, gate.depth, gateLayerId);

            if (IntersectsEnvironmentCollider(position, feetY, 0.30f, 1.40f)) continue;
            m_player.pos = position;
            m_player.depth = m_player.previousDepth = gate.depth;
            m_player.floorLayerId = gateLayerId;
            m_player.feetWorldY = m_player.previousWorldY = m_player.peakFeetWorldY = feetY;
            m_player.airTime = 0.0f;
            m_player.lastSafeGroundPos = position;
            m_player.lastSafeGroundDepth = gate.depth;
            m_player.lastSafeGroundLayerId = gateLayerId;
            m_player.hasSafeGroundPos = true;
            arrived = true;
            break;
        }
    }

    if (!arrived)
    {
        if (validArea) ActivateArea(sourceArea, false);
        m_player = sourcePlayer;
        EndDepthDirectionAnimation();
        ShowCenterNotification(u8"層間出口に安全な足場がありません。");
    }

    m_layerTransitionVisualOffset = 0.0f;
    m_transitionSourceGateIndex = -1;
    m_transitionDestinationAreaIndex = -1;
    m_transitionDestinationGateIndex = -1;
    m_mode = Mode::Explore;

    if (!arrived) return;

    // & arrivedAreaを用意する。
    AreaState& arrivedArea = m_areas[destinationArea];

    if (sourceArea >= 0 && sourceArea < static_cast<int>(m_areas.size()) &&
        sourceGate >= 0 && sourceGate < static_cast<int>(m_areas[sourceArea].layerGates.size()))
    {
        LayerGateState& departure = m_areas[sourceArea].layerGates[sourceGate];
        LayerGateState& arrival = m_layerGates[destinationGate];
        // firstRoute は 先頭 経路のフラグ。条件分岐の切り替えに使う。
        const bool firstRoute = !departure.routeDiscovered && !arrival.routeDiscovered;
        departure.routeDiscovered = true;
        arrival.routeDiscovered = true;

        if (firstRoute)
        {
            m_discoveredGateArea = destinationArea;
            m_discoveredGateIndex = destinationGate;
            m_discoveredGatePulseAt = -1.0;
            AwardExp(static_cast<int>(std::round(100.0f * GetDepthExpMultiplier(arrivedArea.depth))));
        }
    }

    if (!arrivedArea.firstAreaExpAwarded)
    {
        arrivedArea.firstAreaExpAwarded = true;
        arrivedArea.firstAreaRewardAwarded = true;
        ++m_result.firstAreaCount;
        AwardExp(static_cast<int>(std::round(100.0f * GetDepthExpMultiplier(arrivedArea.depth))));
    }

    UpdateImportantQuestArrival();
    SaveProgress();
}
