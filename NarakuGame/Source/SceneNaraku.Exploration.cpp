/**
 * @file SceneNaraku.Exploration.cpp
 * @brief 探索更新、移動、戦闘、生存、死亡、および帰還処理を実装します。
 *
 * SceneNarakuImplementation.h の内部定数と乱数状態を共有して実装します。
 */

#include "SceneNarakuImplementation.h"

using namespace SceneNarakuImplementation;

// フレーム Effectsの状態を進める。
void SceneNaraku::UpdateFrameEffects()
{
    m_centerNotificationTimer = std::max(0.0f, m_centerNotificationTimer - kDt);
    m_weightWarningTimer = std::max(0.0f, m_weightWarningTimer - kDt);
    m_characterAnimationTime += kDt;

    // m_jumpEffectsの要素数分を順に処理する。各回で effect.remainingTimeを更新する。
    for (JumpEffect& effect : m_jumpEffects)
    {
        effect.remainingTime -= kDt;
    }

    m_jumpEffects.erase(
        std::remove_if(
            m_jumpEffects.begin(),
            m_jumpEffects.end(),
            [](const JumpEffect& effect) { return effect.remainingTime <= 0.0f; }),
        m_jumpEffects.end());
}
// 衝突判定 デバッグ Toggleの状態を進める。
void SceneNaraku::UpdateCollisionDebugToggle()
{
#if defined(_DEBUG) || defined(NARAKU_EDITOR_BUILD)
    if (IsKeyTrigger('C'))
    {
        m_showCollisionDebug = !m_showCollisionDebug;
        AddMessage(m_showCollisionDebug ? "Collision Debug: ON" : "Collision Debug: OFF");
    }
#endif
}

// Overlay メニューの状態を進める。
void SceneNaraku::UpdateOverlayMenu()
{
    if (m_mode == Mode::Explore || m_mode == Mode::Surface)
    {
        if (IsActionMenuMapTrigger())
        {
            m_overlayReturnMode = m_mode;
            m_activeMenuTab = MenuTab::Map;
            m_inventoryMapShowingMap = true;
            m_mode = Mode::Inventory;
        }
        else if (IsActionMenuInventoryTrigger())
        {
            m_overlayReturnMode = m_mode;
            m_activeMenuTab = MenuTab::Inventory;
            m_inventoryMapShowingMap = false;
            m_mode = Mode::Inventory;
        }
        else if (IsActionMenuSettingsTrigger())
        {
            m_overlayReturnMode = m_mode;
            m_activeMenuTab = MenuTab::Settings;
            m_inputSettings.OnOpen();
            m_mode = Mode::Inventory;
        }

        return;
    }

    // 条件 (m_mode != Mode::Inventory || m_inputSettings.IsRebinding()) を確認する。
    if (m_mode != Mode::Inventory || m_inputSettings.IsRebinding())
    {
        return;
    }

    // 条件 (IsActionUITabPrevTrigger() && !IsActionMenuMapTrigger() && !IsActionMenuSettingsT など を確認する。
    if (IsActionUITabPrevTrigger() && !IsActionMenuMapTrigger() && !IsActionMenuSettingsTrigger())
    {
        // count は 件数を保持し、関連する処理で状態や値を参照するために使う。
        const int count = static_cast<int>(MenuTab::Count);
        m_activeMenuTab = static_cast<MenuTab>((static_cast<int>(m_activeMenuTab) + count - 1) % count);
        m_inventoryMapShowingMap = (m_activeMenuTab == MenuTab::Map);

        if (m_activeMenuTab == MenuTab::Settings) m_inputSettings.OnOpen();
    }
    else if (IsActionUITabNextTrigger() && !IsActionMenuMapTrigger() && !IsActionMenuSettingsTrigger())
    {
        // count は 件数を保持し、関連する処理で状態や値を参照するために使う。
        const int count = static_cast<int>(MenuTab::Count);
        m_activeMenuTab = static_cast<MenuTab>((static_cast<int>(m_activeMenuTab) + 1) % count);
        m_inventoryMapShowingMap = (m_activeMenuTab == MenuTab::Map);

        if (m_activeMenuTab == MenuTab::Settings) m_inputSettings.OnOpen();
    }
    else if (IsActionMenuMapTrigger())
    {
        if (m_activeMenuTab == MenuTab::Map) { m_mode = m_overlayReturnMode; SetInputGuardActive(true); }
        else { m_activeMenuTab = MenuTab::Map; m_inventoryMapShowingMap = true; }
    }
    else if (IsActionMenuInventoryTrigger())
    {
        if (m_activeMenuTab == MenuTab::Inventory) { m_mode = m_overlayReturnMode; SetInputGuardActive(true); }
        else { m_activeMenuTab = MenuTab::Inventory; m_inventoryMapShowingMap = false; }
    }
    else if (IsActionMenuSettingsTrigger())
    {
        if (IsActionUIBackTrigger() || m_activeMenuTab == MenuTab::Settings) { m_mode = m_overlayReturnMode; SetInputGuardActive(true); }
        else { m_activeMenuTab = MenuTab::Settings; m_inputSettings.OnOpen(); }
    }
    else if (IsActionUIBackTrigger())
    {
        m_mode = m_overlayReturnMode;
        SetInputGuardActive(true);
    }
}

// Portable 照明 For 有効 モードの状態を進める。
void SceneNaraku::UpdatePortableLightForActiveMode()
{
    if ((m_mode == Mode::Explore || m_mode == Mode::Surface) && IsActionToggleLightTrigger())
    {
        TogglePortableLight();
    }

    if (m_mode == Mode::Explore || m_mode == Mode::Surface)
    {
        UpdatePortableLight(kDt);
    }
}

// 深度 Direction アニメーションの状態を進める。レイヤー Transitionの状態を進める。
void SceneNaraku::Update()
{
#if defined(_DEBUG)
    const bool pauseForFlight = m_webTerrainTrial && m_mode == Mode::Explore &&
        m_screenFadePhase == ScreenFadePhase::None && UpdateWebDebugFlight(kDt);
#endif
    if (m_webTerrainTrial)
    {
        // status は UpdateWebTerrainStreaming から取得した status。後続処理を続けられるか判定するために使う。
        const auto status = UpdateWebTerrainStreaming();

        if (status != WebTerrainLoadStatus::Ready)
        {
            if (status == WebTerrainLoadStatus::Failed && IsActionUIBackTrigger())
                SceneManager::ChangeScene(SceneManager::SCENE_TITLE);
            return;
        }
    }

#if defined(_DEBUG)
    if (pauseForFlight) return;
#endif
    UpdateDepthDirectionAnimation(kDt);

    // 条件 (m_screenFadePhase != ScreenFadePhase::None) を確認する。
    if (m_screenFadePhase != ScreenFadePhase::None)
    {
        if (m_screenFadeAction == ScreenFadeAction::LayerTransition && m_mode == Mode::LayerTransition)
            UpdateLayerTransition(kDt);
        else
            UpdateScreenFade(kDt);
        return;
    }

    // フレーム Effectsの状態を進める。
    UpdateFrameEffects();

    // 条件 (m_mode == Mode::Loading) を確認する。
    if (m_mode == Mode::Loading)
    {
        UpdateLoading();
        return;
    }

    if (m_mode == Mode::LayerTransition)
    {
        UpdateLayerTransition(kDt);
        return;
    }

    // ワールド Clock And Questsの状態を進める。
    UpdateWorldClockAndQuests(kDt);

    // 衝突判定 デバッグ Toggleの状態を進める。
    UpdateCollisionDebugToggle();
    UpdateOverlayMenu();
    UpdatePortableLightForActiveMode();

    // 探索モード中だけプレイヤーや敵などのゲーム更新を進めます。
    if (m_mode == Mode::Explore)
    {
        UpdateExplore(kDt);
    }
    else if (m_mode == Mode::Surface) UpdateSurface(kDt);
}

// 探索の一フレームを進める。移動と行動を確定してから、採掘・生存状態・敵・上昇負荷の順に更新する。
// 移動直後の足元を参照する処理があるため、上昇量の記録は移動前に行う。
void SceneNaraku::UpdateExplore(float dt)
{
    // timer は タイマーを保持し、更新時の経過や発動の可否を判定するために使う。
    WebTerrainCpuTimer timer(m_webTerrainTrial ? &m_webTerrainUpdateMs : nullptr);
#if defined(NARAKU_EDITOR_BUILD)
    UpdateCameraControls();

    if (m_editorOverviewMode)
    {
        m_player.hp = GetMaxHp();
        m_player.stamina = GetMaxStamina();
        m_player.mental = GetMaxMental();
        m_fullness = kFullnessMaximum;
        m_hydration = kHydrationMaximum;
        return;
    }

    ClampDebugPlayerParams();
    m_player.previousDepth = m_player.depth;
    m_player.previousWorldY = m_player.feetWorldY;
    UpdateMovement(dt);
    UpdateAction(dt);
    DiscoverNearbyMiningPoints();
    UpdateExplorationDiscovery();
    m_player.hp = GetMaxHp();
    m_player.stamina = GetMaxStamina();
    m_player.mental = GetMaxMental();
    m_fullness = kFullnessMaximum;
    m_hydration = kHydrationMaximum;

    if (IsActionInteractTrigger()) TryInteract();
    return;
#endif
    // 探索モード中だけ右ドラッグによるカメラ回転を受け付けます。
    UpdateCameraControls();

    // ImGui からの変更値が不正でもゲーム進行が壊れないよう毎フレーム丸めます。
    ClampDebugPlayerParams();

    // 今フレームの上昇量を後で計算できるよう、更新前の深度を保存します。
    m_player.previousDepth = m_player.depth;
    m_player.previousWorldY = m_player.onRope && m_activeRope >= 0
        ? GetRopeWorldY(m_activeRope, m_ropeProgress)
        : m_player.feetWorldY;

    // 入力に応じてプレイヤーの移動と行動制限を更新します。
    UpdateMovement(dt);
    // 門で準備せず下り道を歩いた場合も、地上のチェックポイントを確定してから出撃する。
    if (m_webCampaign && !m_webDiveActive && !IsWebTerrainSurface(m_player.feetWorldY))
    {
        StartDive(1);
        if (!m_webDiveActive) { PlaceWebCampaignAtGate(false); return; }
    }
    UpdateMentalAbilities(dt);

    // 攻撃タイマーとスタミナ回復を更新します。
    UpdateAction(dt);

    // 採掘中なら採掘タイマーを進めます。
    UpdateMining(dt);
    if (!m_webCampaign || m_webDiveActive)
    {
        UpdateHunger(dt);
        UpdateHydration(dt);
    }
    UpdateCooking(dt);
    UpdateFishing(dt);

    if (m_mode != Mode::Explore) return;

    // 敵の追跡と体当たりを更新します。
    {
        // enemyTimer は 敵 タイマーを保持し、更新時の経過や発動の可否を判定するために使う。
        WebTerrainCpuTimer enemyTimer(m_webTerrainTrial ? &m_webTerrainEnemyMs : nullptr);
        UpdateEnemies(dt);
    }

    // 現在 Equipment Bonusを用意する。
    // currentEquipmentBonus は GetEquipmentBonus から取得した 現在 Equipment Bonus。後続の計算や参照に使う。
    const EquipmentBonus currentEquipmentBonus = GetEquipmentBonus();
    // hpRecoveryPerSecond は HP Recovery Per Secondを保持し、条件を満たすか判定するために使う。
    const float hpRecoveryPerSecond = currentEquipmentBonus.hpRecoveryPerSecond +
        GetMaxHp() * currentEquipmentBonus.hpRecoveryMaxRatioPerSecond;
    if (hpRecoveryPerSecond > 0.0f && m_player.hp > 0.0f)
    {
        m_player.hp = std::min(GetMaxHp(), m_player.hp + hpRecoveryPerSecond * dt);
    }

    // 近くの未発見採掘ポイントを発見済みにします。
    DiscoverNearbyMiningPoints();
    UpdateExplorationDiscovery();

    // 深度変化から上昇負荷を更新します。
    UpdateUpperLoad(dt);

    if (m_mode != Mode::Explore) return;
    UpdateUpperLoadEffects(dt);

    if (m_mode != Mode::Explore) return;

    // リザルト用に今回の最大深度を記録します。
    m_result.maxDepth = std::max(m_result.maxDepth, GetCurrentDepth());
    // currentDepth は 現在 深度を保持し、配列や一覧の参照位置を指定する。
    const int currentDepth = GetCurrentDepth();

    if (currentDepth > m_maxReachedDepth)
    {
        m_maxReachedDepth = currentDepth;
        RefreshPromotionQuestAvailability();
        SaveProgress();
    }

    if (!m_webCampaign || !IsWebTerrainSurface(m_player.feetWorldY))
        m_result.staySecondsByDepth[static_cast<std::size_t>(currentDepth - 1)] += dt;

    // Fキーで帰還、ロープ、拾う、採掘のいずれかを試します。
    if (IsActionInteractTrigger() && m_fishingPhase == FishingPhase::None) TryInteract();

    // 体力が0以下になったら死亡リザルトへ移行します。
    if (m_player.hp <= 0.0f && m_mode == Mode::Explore) StartDeath(u8"体力が0になりました。", DeathCause::Other);
}

// Presentation シーンを取得する。
SceneNaraku::PresentationScene SceneNaraku::GetPresentationScene() const
{
    if (m_mode == Mode::SaveError)
    {
        return m_saveErrorPresentation;
    }

    if (m_mode == Mode::Surface || m_mode == Mode::Home || m_mode == Mode::GeneralShop ||
        m_mode == Mode::Armory || m_mode == Mode::Restaurant || m_mode == Mode::QuestDesk ||
        m_mode == Mode::AbyssEntrance)
    {
        return PresentationScene::Town;
    }

    if (m_mode == Mode::ReturnResult || m_mode == Mode::DeathResult)
    {
        return PresentationScene::Result;
    }

    return PresentationScene::Dive;
}

// Run 入力の状態を進める。
SceneNaraku::RunInputState SceneNaraku::UpdateRunInput(
    float dt,
    bool isMining,
    bool inLandingRecovery)
{
    // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
    RunInputState result;
    result.shiftPressed = !isMining && IsShiftPress();
    // shiftStarted は shiftStartedのフラグ。条件分岐の切り替えに使う。
    const bool shiftStarted = result.shiftPressed && !m_shiftWasPressed;
    // shiftReleased は shiftReleasedのフラグ。条件分岐の切り替えに使う。
    const bool shiftReleased = !result.shiftPressed && m_shiftWasPressed;

    // 条件 (shiftStarted) を確認する。
    if (shiftStarted)
    {
        m_shiftPendingStep = true;
        m_shiftHold = 0.0f;
        m_shiftRunCommitted = false;
    }

    // 条件 (m_shiftPendingStep) を確認する。
    if (m_shiftPendingStep)
    {
        m_shiftHold += dt;

        if (shiftReleased)
        {
            if (!m_shiftRunCommitted && !inLandingRecovery)
            {
                TryStartStep();
            }

            m_shiftPendingStep = false;
            m_shiftRunCommitted = false;
        }
        else if (m_shiftHold >= kShiftRunThreshold)
        {
            result.wantsRun = true;
            m_shiftRunCommitted = true;
        }
    }
    else if (result.shiftPressed)
    {
        result.wantsRun = true;
    }

    // 条件 (!result.shiftPressed) を確認する。
    if (!result.shiftPressed)
    {
        m_shiftPendingStep = false;
        m_shiftHold = 0.0f;
        m_shiftRunCommitted = false;
    }

    return result;
}
// ロープ 移動の状態を進める。
bool SceneNaraku::UpdateRopeMovement(
    float dt,
    float inputY,
    bool isMining,
    const Vec2& cameraRight,
    const Vec2& frameStartPos)
{
    // ロープに掴まっている時はW/Sを深度操作として扱います。
    if (m_player.onRope)
    {
        // ロープ番号が無効なら、操作不能にならないよう即座にロープ状態を解除します。
        if (m_activeRope < 0 || m_activeRope >= static_cast<int>(m_ropePoints.size()))
        {
            m_player.onRope = false;
            m_activeRope = -1;
            m_lastFrameMovementDistance = Distance(frameStartPos, m_player.pos);
            return true;
        }

        // 現在つかまっているロープの上端/下端深度を参照します。
        const RopePoint& rope = m_ropePoints[m_activeRope];

        // 深度入力を一時的に保持します。
        float depthInput = 0.0f;

        // 昇降入力（W/Sキー、およびパッドの左スティック・十字キー）
        if (!isMining && inputY > 0.1f) depthInput -= 1.0f;
        if (!isMining && inputY < -0.1f) depthInput += 1.0f;

        // A/Dが押された瞬間はスタミナがなくてもロープから横へ離脱できるようにします。
        bool leaveLeft = false, leaveRight = false;
        GetActionMoveTriggers(leaveLeft, leaveRight);
        // wantsLeaveRope は wants Leave ロープのフラグ。条件分岐の切り替えに使う。
        const bool wantsLeaveRope = !isMining && (leaveLeft || leaveRight);

        // ロープから離れる時は、掴まり状態を解除して少しだけ横へずらします。
        if (wantsLeaveRope)
        {
            // Aなら左、Dなら右へ離れる方向を決めます。
            const float leaveSign = leaveLeft ? -1.0f : 1.0f;

            // 現在深度に横へ降りられる床がある時だけロープを離します。
            if (!TryLeaveRopeSide(m_activeRope, leaveSign, cameraRight))
            {
                AddMessage(u8"足場がないためロープを離せません。");
            }
        }

        // 深度入力があり、スタミナを払える時だけ昇降します。
        if (m_player.onRope && depthInput != 0.0f && CanSpendStamina(m_debugPlayerParams.ropeCostPerSecond * dt))
        {
            m_lastFrameRopeMoving = true;
            // ロープ昇降のスタミナを消費します。
            SpendStamina(m_debugPlayerParams.ropeCostPerSecond * dt);

            // traversalを用意する。
            // traversal は GetRopeTraversalEndpoints から取得した traversal。Distance に渡すときに使う。
            const RopeTraversalEndpoints traversal = GetRopeTraversalEndpoints(rope);
            // horizontalLength は Distance から取得した horizontal 長さ。sqrt に渡すときに使う。
            const float horizontalLength = Distance(traversal.topPosition, traversal.bottomPosition);
            // verticalLength は vertical 長さを保持し、sqrt に渡すときに使う。
            const float verticalLength = traversal.bottomWorldY - traversal.topWorldY;
            // ropeLength は ロープ 長さを保持し、処理対象の数や範囲を決めるために使う。
            const float ropeLength = std::max(0.001f, std::sqrt(horizontalLength * horizontalLength + verticalLength * verticalLength));
            // newProgress は new 進捗を保持し、条件を満たすか判定するために使う。
            const float newProgress = m_ropeProgress + depthInput * GetRopeSpeed(depthInput < 0.0f) * dt / ropeLength;

            // 条件 (newProgress <= 0.0f && depthInput < 0.0f) を確認する。
            if (newProgress <= 0.0f && depthInput < 0.0f)
            {
                m_ropeProgress = 0.0f;
                m_player.depth = rope.topDepth;
                m_player.floorLayerId = rope.topLayerId;
                m_player.pos = rope.topPos;
                m_player.onRope = false;
                m_activeRope = -1;
                m_player.grounded = true;
                m_player.verticalSpeed = 0.0f;
                m_player.airTime = 0.0f;
                m_player.feetWorldY = GetGroundWorldY(
                    m_player.pos, m_player.depth, m_player.floorLayerId);
                m_player.peakFeetWorldY = m_player.feetWorldY;
                m_player.landingRecoveryTimer = 0.0f;
                AddMessage(u8"ロープの上端に到達し、足場へ降りました。");
            }
            else
            {
                // targetProgress は 対象 進捗を保持し、GetRopePosition に渡すときに使う。
                const float targetProgress = std::max(0.0f, std::min(1.0f, newProgress));
                // targetPosition は GetRopePosition から取得した 対象 位置。後続処理を続けられるか判定するために使う。
                const Vec2 targetPosition = GetRopePosition(m_activeRope, targetProgress);
                // targetFeetWorldY は GetRopePlayerFeetWorldY から取得した 対象 Feet World Y座標。後続の計算や参照に使う。
                const float targetFeetWorldY = GetRopePlayerFeetWorldY(m_activeRope, targetProgress);
                // bottomLayerIndex は bottom レイヤー インデックスを保持し、一覧から対象を特定するために使う。
                const int bottomLayerIndex = FindLayerIndexAt(
                    targetPosition, rope.bottomDepth, 0.20f, rope.bottomLayerId);
                // touchesBottomGround は touchesBottomGroundのフラグ。条件分岐の切り替えに使う。
                const bool touchesBottomGround = depthInput > 0.0f && bottomLayerIndex >= 0 &&
                    targetFeetWorldY <= GetGroundWorldY(
                        targetPosition, rope.bottomDepth, rope.bottomLayerId) + kSlopeHeightTolerance;

                // 条件 (touchesBottomGround && CanStandAt( targetPosition, rope.bottomDepth, rope.bottomL など を確認する。
                if (touchesBottomGround && CanStandAt(
                    targetPosition, rope.bottomDepth, rope.bottomLayerId))
                {
                    m_ropeProgress = targetProgress;
                    m_player.depth = rope.bottomDepth;
                    m_player.floorLayerId = rope.bottomLayerId;
                    m_player.pos = targetPosition;
                    m_player.onRope = false;
                    m_activeRope = -1;
                    m_player.grounded = true;
                    m_player.verticalSpeed = 0.0f;
                    m_player.airTime = 0.0f;
                    m_player.feetWorldY = GetGroundWorldY(
                        m_player.pos, m_player.depth, m_player.floorLayerId);
                    m_player.peakFeetWorldY = m_player.feetWorldY;
                    m_player.landingRecoveryTimer = 0.0f;
                    AddMessage(u8"足が地面に着いたため、ロープから降りました。");
                }
                else if (!touchesBottomGround)
                {
                    m_ropeProgress = targetProgress;
                    m_player.pos = targetPosition;
                    m_player.depth = rope.topDepth + (rope.bottomDepth - rope.topDepth) * m_ropeProgress;
                    m_player.floorLayerId = m_ropeProgress >= 0.5f
                        ? rope.bottomLayerId
                        : rope.topLayerId;
                    m_player.feetWorldY = targetFeetWorldY;
                }
            }
        }
    }

    // falseを返す。
    return false;
}

// Blocked 地形 Fallの状態を進める。
void SceneNaraku::UpdateBlockedTerrainFall(
    float dt,
    const Vec2& groundedMoveStartPos,
    bool startedOverBlockedCell,
    bool& suppressMovementDistance)
{
    // 歩行不可セルへ飛び込んだ時の横移動速度を保存します。
    const Vec2 airborneMoveDelta = Sub(m_player.pos, groundedMoveStartPos);

    if (!m_player.grounded && !startedOverBlockedCell && dt > 0.0f &&
        Distance(groundedMoveStartPos, m_player.pos) > 0.001f)
    {
        m_player.blockedCellVelocity = Mul(airborneMoveDelta, 1.0f / dt);
    }

    // airborne セル フラグを用意する。
    // airborneCellFlags は GetCellAttributeFlagsAt から取得した airborne セル フラグ。処理に合わせて更新する。
    std::uint32_t airborneCellFlags = GetCellAttributeFlagsAt(
        m_player.pos, m_player.depth, m_player.floorLayerId);
    // overStageHole は over ステージ Holeのフラグ。条件分岐の切り替えに使う。
    const bool overStageHole = (airborneCellFlags & NarakuMap::CellAttributeHole) != 0u;

    if (!m_player.grounded && !m_player.onRope &&
        ((airborneCellFlags & NarakuMap::CellAttributeBlocked) != 0u || overStageHole))
    {
        m_player.blockedCellAirTime += dt;

        // overLakeを用意する。
        // overLake は overLakeのフラグ。条件分岐の切り替えに使う。
        const bool overLake = (airborneCellFlags & NarakuMap::CellAttributeWaterLake) != 0u;

        if (!overLake && !overStageHole)
        {
            // downhill は GetTerrainDownhillDirection から取得した downhill。後続処理を続けられるか判定するために使う。
            const Vec2 downhill = GetTerrainDownhillDirection(
                m_player.pos, m_player.depth, m_player.floorLayerId);
            if (Distance({}, downhill) > 0.001f)
            {
                m_player.blockedCellVelocity = Mul(downhill, GetMoveSpeed());
            }
            else if (Distance({}, m_player.blockedCellVelocity) <= 0.001f)
            {
                m_player.blockedCellVelocity = Mul(m_player.facing, GetMoveSpeed());
            }

            // slide 開始を用意する。
            // slideStart は slide 開始を保持し、条件を満たすか判定するために使う。
            const Vec2 slideStart = m_player.pos;
            // slideTarget は Add から取得した slide 対象。ResolveAirMove に渡すときに使う。
            const Vec2 slideTarget = Add(slideStart, Mul(m_player.blockedCellVelocity, dt));
            m_player.pos = ResolveAirMove(
                slideStart, slideTarget, m_player.depth, m_player.floorLayerId);
            if (Distance(slideStart, m_player.pos) <= 0.001f)
            {
                m_player.blockedCellVelocity = Mul(m_player.blockedCellVelocity, -1.0f);
                m_player.pos = ResolveAirMove(
                    slideStart,
                    Add(slideStart, Mul(m_player.blockedCellVelocity, dt)),
                    m_player.depth,
                    m_player.floorLayerId);
            }
        }

        // airborne セル フラグを更新する。
        airborneCellFlags = GetCellAttributeFlagsAt(
            m_player.pos, m_player.depth, m_player.floorLayerId);
        // stillBlocked は stillBlockedのフラグ。対象の状態を表すために使う。
        const bool stillBlocked = (airborneCellFlags & NarakuMap::CellAttributeBlocked) != 0u;
        // stillOverLake は stillOverLakeのフラグ。対象の状態を表すために使う。
        const bool stillOverLake = (airborneCellFlags & NarakuMap::CellAttributeWaterLake) != 0u;
        // stillOverHole は stillOverHoleのフラグ。対象の状態を表すために使う。
        const bool stillOverHole = (airborneCellFlags & NarakuMap::CellAttributeHole) != 0u;
        // groundWorldY は GetGroundWorldY から取得した ground World Y座標。後続の計算や参照に使う。
        float groundWorldY = GetGroundWorldY(
            m_player.pos, m_player.depth, m_player.floorLayerId);
        // submergedInLake は submergedInLakeのフラグ。条件分岐の切り替えに使う。
        const bool submergedInLake = stillOverLake && m_player.feetWorldY <= groundWorldY - kLakeFallDepth;
        // timedOut は timedOutのフラグ。条件分岐の切り替えに使う。
        const bool timedOut = stillBlocked && m_player.blockedCellAirTime >= kBlockedCellReturnTime;
        // completedHoleFall は completedHoleFallのフラグ。条件分岐の切り替えに使う。
        const bool completedHoleFall = stillOverHole && m_player.blockedCellAirTime >= 0.85f;

        // 条件 (submergedInLake || timedOut || completedHoleFall) を確認する。
        if (submergedInLake || timedOut || completedHoleFall)
        {
            if (RestorePlayerToSafeGround())
            {
                suppressMovementDistance = true;

                if (completedHoleFall)
                {
                    // damage は ダメージを保持し、関連する処理で状態や値を参照するために使う。
                    const float damage = std::max(1.0f, m_player.hp * 0.30f);
                    // hpBeforeDamage は HP 変更前 ダメージを保持し、AddDamageNumber に渡すときに使う。
                    const float hpBeforeDamage = m_player.hp;
                    m_player.hp = std::max(1.0f, m_player.hp - damage);
                    AddDamageNumber(
                        m_player.pos,
                        m_player.depth,
                        1.45f,
                        hpBeforeDamage - m_player.hp,
                        true);
                    AddMessage(u8"穴へ落下し、安全な場所へ戻りました。現在HPの30%を失いました。");
                }
                else if (submergedInLake)
                {
                    // damage は ダメージを保持し、関連する処理で状態や値を参照するために使う。
                    const float damage = GetMaxHp() * kLakeFallDamageRatio;
                    // preventedByRelic は preventedByRelicのフラグ。条件分岐の切り替えに使う。
                    const bool preventedByRelic =
                        m_player.hp - damage <= 0.0f && TryConsumeSurvivalRelic(true, false);
                    if (!preventedByRelic)
                    {
                        // hpBeforeDamage は HP 変更前 ダメージを保持し、AddDamageNumber に渡すときに使う。
                        const float hpBeforeDamage = m_player.hp;
                        m_player.hp = std::max(0.0f, m_player.hp - damage);
                        AddDamageNumber(
                            m_player.pos,
                            m_player.depth,
                            1.45f,
                            hpBeforeDamage - m_player.hp,
                            true);
                        if (m_player.hp <= 0.0f)
                        {
                            StartDeath(u8"湖への落下で死亡しました。", DeathCause::Other);
                        }
                    }

                    AddMessage(preventedByRelic
                        ? u8"湖へ落下しましたが、生存的遺物が致命傷を防ぎました。"
                        : u8"湖へ落下し、安全な場所へ戻されました。最大HPの15%のダメージを受けました。");
                }
                else
                {
                    AddMessage(u8"歩行可能な場所へ戻れなかったため、安全な場所へ復帰しました。");
                }
            }
        }
    }
    else if (!m_player.grounded)
    {
        m_player.blockedCellAirTime = 0.0f;
    }

}

// Airborne_Motionの状態を進める。
void SceneNaraku::UpdateAirborneMotion(
    float dt,
    const Vec2& groundedMoveStartPos,
    float groundedMoveStartGroundY,
    bool suppressMovementDistance)
{
    // 地面を歩いてより低い地形へ出た時は、一定以上の落差で落下状態へ移ります。
    if (m_player.grounded && !m_player.onRope && !suppressMovementDistance)
    {
        // currentGroundWorldY は GetGroundWorldY から取得した 現在 Ground World Y座標。後続の計算や参照に使う。
        const float currentGroundWorldY = GetGroundWorldY(
            m_player.pos, m_player.depth, m_player.floorLayerId);
        // walkedDropHeight は walked Drop 高さを保持し、条件を満たすか判定するために使う。
        const float walkedDropHeight = groundedMoveStartGroundY - currentGroundWorldY;
        // movedHorizontally は movedHorizontallyのフラグ。条件分岐の切り替えに使う。
        const bool movedHorizontally = Distance(groundedMoveStartPos, m_player.pos) > 0.01f;

        // 条件 (movedHorizontally && walkedDropHeight >= m_autoFallStartHeight) を確認する。
        if (movedHorizontally && walkedDropHeight >= m_autoFallStartHeight)
        {
            m_player.grounded = false;
            m_player.airTime = 0.0f;
            m_player.verticalSpeed = 0.0f;
            m_player.feetWorldY = groundedMoveStartGroundY;
            m_player.peakFeetWorldY = groundedMoveStartGroundY;
            m_player.landingRecoveryTimer = 0.0f;
        }
    }

    // ジャンプ中なら実地形の高さを使って空中時間と着地を更新します。
    if (!m_player.grounded && !m_player.onRope)
    {
        // 空中にいる時間を加算します。
        m_player.airTime += dt;

        // previous Feet ワールド Yを用意する。
        // previousFeetWorldY は 直前 Feet World Y座標を保持し、条件を満たすか判定するために使う。
        const float previousFeetWorldY = m_player.feetWorldY;
        // 足元の絶対ワールド高さを縦速度ぶん進めます。
        m_player.feetWorldY += m_player.verticalSpeed * dt;

        // Environment Vertical 衝突判定を解決する。
        ResolveEnvironmentVerticalCollision(
            m_player.pos,
            previousFeetWorldY,
            m_player.feetWorldY,
            m_player.verticalSpeed,
            0.30f,
            1.40f);
        if (m_player.verticalSpeed > 0.0f)
        {
            // playerHeight は プレイヤー 高さを保持し、関連する処理で状態や値を参照するために使う。
            constexpr float playerHeight = 1.40f;
            // previousHeadY は 直前 Head Y座標を保持し、条件を満たすか判定するために使う。
            const float previousHeadY = previousFeetWorldY + playerHeight;
            // nextHeadY は 次 Head Y座標を保持し、条件を満たすか判定するために使う。
            const float nextHeadY = m_player.feetWorldY + playerHeight;
            // lowestCeiling は lowestCeilingを保持し、条件を満たすか判定するために使う。
            float lowestCeiling = std::numeric_limits<float>::max();

            // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で lowestCeilingを更新する。
            for (const NarakuMap::TerrainLayer& ceilingLayer : m_runtimeMap.terrainLayers)
            {
                if (ceilingLayer.previewOnly || ceilingLayer.id == m_player.floorLayerId) continue;
                // ceilingCellX は ceiling セル X座標を保持し、条件を満たすか判定するために使う。
                int ceilingCellX = -1;
                // ceilingCellZ は ceiling セル Z座標を保持し、条件を満たすか判定するために使う。
                int ceilingCellZ = -1;
                // ceilingFracX は ceiling Frac X座標を保持し、条件を満たすか判定するために使う。
                float ceilingFracX = 0.0f;
                // ceilingFracZ は ceiling Frac Z座標を保持し、条件を満たすか判定するために使う。
                float ceilingFracZ = 0.0f;

                if (!TryGetLayerCellAt(ceilingLayer, m_player.pos,
                    ceilingCellX, ceilingCellZ, ceilingFracX, ceilingFracZ)) continue;
                // ceilingFlags は GetCellAttributeFlags から取得した ceiling フラグ。後続処理を続けられるか判定するために使う。
                const std::uint32_t ceilingFlags = NarakuMap::GetCellAttributeFlags(
                    ceilingLayer, ceilingCellX, ceilingCellZ);
                if ((ceilingFlags & (NarakuMap::CellAttributeRemoved | NarakuMap::CellAttributeHole)) != 0u) continue;
                if (!NarakuMap::IsVertexEnabled(ceilingLayer, ceilingCellX, ceilingCellZ) ||
                    !NarakuMap::IsVertexEnabled(ceilingLayer, ceilingCellX + 1, ceilingCellZ) ||
                    !NarakuMap::IsVertexEnabled(ceilingLayer, ceilingCellX, ceilingCellZ + 1) ||
                    !NarakuMap::IsVertexEnabled(ceilingLayer, ceilingCellX + 1, ceilingCellZ + 1)) continue;
                // ceilingY は GetGroundWorldY から取得した ceiling Y座標。後続処理を続けられるか判定するために使う。
                const float ceilingY = GetGroundWorldY(
                    m_player.pos, ceilingLayer.layerDepth, ceilingLayer.id);
                if (previousHeadY <= ceilingY && nextHeadY >= ceilingY)
                {
                    lowestCeiling = std::min(lowestCeiling, ceilingY);
                }
            }

            if (lowestCeiling < std::numeric_limits<float>::max())
            {
                m_player.feetWorldY = lowestCeiling - playerHeight;
                m_player.verticalSpeed = 0.0f;
            }
        }

        // 重力で縦速度を減らします。
        m_player.verticalSpeed -= 9.8f * dt;

        // 最高到達点を更新して、着地時の落下距離計算に使います。
        m_player.peakFeetWorldY = std::max(m_player.peakFeetWorldY, m_player.feetWorldY);

        // canLandを用意する。
        // canLand は canLandのフラグ。条件分岐の切り替えに使う。
        bool canLand = false;
        // landingGroundWorldY は landing Ground World Y座標を保持し、条件を満たすか判定するために使う。
        float landingGroundWorldY = 0.0f;
        // landingDepth は landing 深度を保持し、AddDamageNumber に渡すときに使う。
        float landingDepth = m_player.depth;
        // landingLayerId は landing レイヤー IDを作業値として保持し、処理中に更新する。
        int landingLayerId = m_player.floorLayerId;

        if (m_player.verticalSpeed <= 0.0f)
        {
            // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で canLandを更新する。landing Ground ワールド Yを更新する。
            for (const NarakuMap::TerrainLayer& landingLayer : m_runtimeMap.terrainLayers)
            {
                if (landingLayer.previewOnly) continue;

                // landing セル Xを用意する。
                // landingCellX は landing セル X座標を保持し、条件を満たすか判定するために使う。
                int landingCellX = -1;
                // landingCellZ は landing セル Z座標を保持し、条件を満たすか判定するために使う。
                int landingCellZ = -1;
                // landingFracX は landing Frac X座標を保持し、条件を満たすか判定するために使う。
                float landingFracX = 0.0f;
                // landingFracZ は landing Frac Z座標を保持し、条件を満たすか判定するために使う。
                float landingFracZ = 0.0f;

                if (!TryGetLayerCellAt(landingLayer, m_player.pos,
                    landingCellX, landingCellZ, landingFracX, landingFracZ)) continue;
                if (!NarakuMap::IsCellWalkable(landingLayer, landingCellX, landingCellZ)) continue;

                // candidate Ground ワールド Yを用意する。
                // candidateGroundWorldY は GetGroundWorldY から取得した candidate Ground World Y座標。後続処理を続けられるか判定するために使う。
                const float candidateGroundWorldY = GetGroundWorldY(
                    m_player.pos, landingLayer.layerDepth, landingLayer.id);
                if (previousFeetWorldY + 0.001f < candidateGroundWorldY ||
                    m_player.feetWorldY > candidateGroundWorldY + 0.001f) continue;
                if (canLand && candidateGroundWorldY <= landingGroundWorldY) continue;

                // canLandを更新する。
                canLand = true;
                landingGroundWorldY = candidateGroundWorldY;
                landingDepth = landingLayer.layerDepth;
                landingLayerId = landingLayer.id;
            }
        }

        // 降下中に最初に横切った歩行可能な床へ着地します。
        if (canLand)
        {
            // fallDistance は fall 距離を保持し、条件を満たすか判定するために使う。
            const float fallDistance = std::max(0.0f, m_player.peakFeetWorldY - landingGroundWorldY);
            // landingRecovery は landingRecoveryを作業値として保持し、処理中に更新する。
            float landingRecovery = 0.0f;

            if (fallDistance >= 6.0f) landingRecovery = kLandingRecoveryHeavy;
            else if (fallDistance >= 4.0f) landingRecovery = kLandingRecoveryMedium;
            else if (fallDistance >= 2.0f) landingRecovery = kLandingRecoveryLight;

            // safe Fall 距離を用意する。
            // safeFallDistance は safe Fall 距離を保持し、条件を満たすか判定するために使う。
            constexpr float safeFallDistance = 2.0f;
            // lethalFallDistance は lethal Fall 距離を保持し、条件を満たすか判定するために使う。
            constexpr float lethalFallDistance = 20.0f;

            if (fallDistance >= lethalFallDistance)
            {
                StartDeath(u8"落下死しました。", DeathCause::Fall);
            }
            else if (fallDistance > safeFallDistance)
            {
                // damageRatio は ダメージ 比率を保持し、関連する処理で状態や値を参照するために使う。
                const float damageRatio = (fallDistance - safeFallDistance) /
                    (lethalFallDistance - safeFallDistance);
                // fallDamage は fall ダメージを保持し、関連する処理で状態や値を参照するために使う。
                const float fallDamage = GetMaxHp() * damageRatio;
                // hpBeforeDamage は HP 変更前 ダメージを保持し、AddDamageNumber に渡すときに使う。
                const float hpBeforeDamage = m_player.hp;
                m_player.hp = std::max(0.0f, m_player.hp - fallDamage);
                AddDamageNumber(
                    m_player.pos,
                    landingDepth,
                    1.45f,
                    hpBeforeDamage - m_player.hp,
                    true);
                if (m_player.hp <= 0.0f)
                {
                    StartDeath(u8"落下ダメージで死亡しました。", DeathCause::Fall);
                }
            }

            // m_player.groundedを更新する。
            m_player.grounded = true;
            m_player.depth = landingDepth;
            m_player.floorLayerId = landingLayerId;
            m_player.airTime = 0.0f;
            m_player.verticalSpeed = 0.0f;
            m_player.feetWorldY = landingGroundWorldY;
            m_player.peakFeetWorldY = landingGroundWorldY;
            m_player.landingRecoveryTimer = landingRecovery;
        }
    }
    else if (!m_player.onRope)
    {
        // groundWorldY は GetGroundWorldY から取得した ground World Y座標。後続の計算や参照に使う。
        const float groundWorldY = GetGroundWorldY(
            m_player.pos, m_player.depth, m_player.floorLayerId);
        m_player.feetWorldY = groundWorldY;
        m_player.peakFeetWorldY = groundWorldY;
    }

}

// 移動 境界 And Hazardの状態を進める。
void SceneNaraku::UpdateMovementBoundsAndHazard(float dt, const Vec2& movementStartPosition)
{
    if (m_currentAreaIndex >= 0 && m_currentAreaIndex < static_cast<int>(m_areas.size()))
    {
        // transitionRearmInset は transitionRearmInsetを保持し、条件を満たすか判定するために使う。
        constexpr float transitionRearmInset = 4.0f;
        // minZ は GetHorizontalBoundary から取得した 最小 Z座標。後続処理を続けられるか判定するために使う。
        const float minZ = GetHorizontalBoundary(0);
        // maxX は GetHorizontalBoundary から取得した 最大 X座標。後続処理を続けられるか判定するために使う。
        const float maxX = GetHorizontalBoundary(1);
        // maxZ は GetHorizontalBoundary から取得した 最大 Z座標。後続処理を続けられるか判定するために使う。
        const float maxZ = GetHorizontalBoundary(2);
        // minX は GetHorizontalBoundary から取得した 最小 X座標。後続処理を続けられるか判定するために使う。
        const float minX = GetHorizontalBoundary(3);

        // 条件 (m_horizontalTransitionLocked && m_player.pos.x > minX + transitionRearmInset && m など を確認する。
        if (m_horizontalTransitionLocked &&
            m_player.pos.x > minX + transitionRearmInset &&
            m_player.pos.x < maxX - transitionRearmInset &&
            m_player.pos.y > minZ + transitionRearmInset &&
            m_player.pos.y < maxZ - transitionRearmInset)
        {
            m_horizontalTransitionLocked = false;
        }

        // & areaを用意する。
        const AreaState& area = m_areas[static_cast<size_t>(m_currentAreaIndex)];
        // direction は 方向を保持し、配列や一覧の参照位置を指定する。
        int direction = -1;

        if (!m_horizontalTransitionLocked)
        {
            if (area.horizontalNeighbors[0] >= 0 &&
                m_player.pos.y < movementStartPosition.y && m_player.pos.y <= minZ + kHorizontalTransitionInset)
                direction = 0;
            else if (area.horizontalNeighbors[1] >= 0 &&
                m_player.pos.x > movementStartPosition.x && m_player.pos.x >= maxX - kHorizontalTransitionInset)
                direction = 1;
            else if (area.horizontalNeighbors[2] >= 0 &&
                m_player.pos.y > movementStartPosition.y && m_player.pos.y >= maxZ - kHorizontalTransitionInset)
                direction = 2;
            else if (area.horizontalNeighbors[3] >= 0 &&
                m_player.pos.x < movementStartPosition.x && m_player.pos.x <= minX + kHorizontalTransitionInset)
                direction = 3;
        }

        if (direction >= 0)
        {
            SaveCurrentAreaState();
            m_loadingHorizontalDestinationAreaIndex = area.horizontalNeighbors[static_cast<size_t>(direction)];
            m_loadingHorizontalDirection = direction;
            m_loadingHorizontalLateralPosition = direction == 0 || direction == 2 ? m_player.pos.x : m_player.pos.y;
            m_loadingStep = 0;
            m_loadingProgress = 0.0f;
            m_loadingStatus = u8"横層の接続先を読み込んでいます...";
            m_horizontalTransitionLocked = true;
            m_mode = Mode::Loading;
            return;
        }
    }

    // デバッグフィールド外へ出ないようX座標を制限します。
    m_player.pos.x = std::max(-m_worldHalfSize, std::min(m_player.pos.x, m_worldHalfSize));

    // デバッグフィールド外へ出ないようY座標を制限します。
    m_player.pos.y = std::max(-m_worldHalfSize, std::min(m_player.pos.y, m_worldHalfSize));

    // 危険地形に乗っている間は一定間隔でダメージを受けます。
    if (!m_player.onRope &&
        (GetCellAttributeFlagsAt(m_player.pos, m_player.depth, m_player.floorLayerId) &
            NarakuMap::CellAttributeHazard) != 0u)
    {
        m_hazardTickTimer -= dt;

        if (m_hazardTickTimer <= 0.0f)
        {
            m_hazardTickTimer += kHazardTickInterval;
            ApplyPlayerDamage(kHazardDamage, DeathCause::Other, u8"危険地形で死亡しました。");
            AddMessage(u8"危険地形でダメージを受けました。");
        }
    }
    else
    {
        m_hazardTickTimer = kHazardTickInterval;
    }

}

// 移動の状態を進める。
void SceneNaraku::UpdateMovement(float dt)
{
    if (m_webTerrainTrial) { UpdateWebTerrainMovement(dt); return; }
    if (m_hookTrial && m_mode == Mode::Explore && UpdateHookTrialMovement(dt)) return;
    // frameStartPos は フレーム 開始 位置を保持し、条件を満たすか判定するために使う。
    const Vec2 frameStartPos = m_player.pos;
    // suppressMovementDistance は suppress Movement 距離のフラグ。UpdateBlockedTerrainFall に渡す判定値として使う。
    bool suppressMovementDistance = false;
    m_lastFrameRunning = false;
    m_lastFrameRopeMoving = false;

    // 通常の床に立っている位置だけを、歩行不可セルからの復帰先として保存します。
    const std::uint32_t startingCellFlags = GetCellAttributeFlagsAt(
        m_player.pos, m_player.depth, m_player.floorLayerId);
    if (m_player.grounded && !m_player.onRope &&
        (startingCellFlags & NarakuMap::CellAttributeHole) != 0u)
    {
        m_player.grounded = false;
        m_player.verticalSpeed = -7.0f;
        m_player.airTime = 0.0f;
        m_player.blockedCellAirTime = 0.0f;
    }

    // 条件 (m_player.grounded && !m_player.onRope && HasFloorAt(m_player.pos, m_player.depth, など を確認する。
    if (m_player.grounded && !m_player.onRope &&
        HasFloorAt(m_player.pos, m_player.depth, m_player.floorLayerId) &&
        (startingCellFlags & NarakuMap::CellAttributeHole) == 0u)
    {
        m_player.lastSafeGroundPos = m_player.pos;
        m_player.lastSafeGroundDepth = m_player.depth;
        m_player.lastSafeGroundLayerId = m_player.floorLayerId;
        m_player.hasSafeGroundPos = true;
        m_player.blockedCellAirTime = 0.0f;
        m_player.blockedCellVelocity = {};
    }

    // started Over Blocked セルを用意する。
    // startedOverBlockedCell は started Over Blocked セルのフラグ。条件分岐の切り替えに使う。
    const bool startedOverBlockedCell =
        (GetCellAttributeFlagsAt(m_player.pos, m_player.depth, m_player.floorLayerId) &
            NarakuMap::CellAttributeBlocked) != 0u;
    // WASD入力を集めるための移動ベクトルです。
    Vec2 input;

    // 採掘中は移動やジャンプ、ステップ入力を受け付けません。
    const bool isMining = m_miningIndex >= 0;

    // 着地直後の硬直を更新します。
    m_player.landingRecoveryTimer = std::max(0.0f, m_player.landingRecoveryTimer - dt);
    // inLandingRecovery は inLandingRecoveryのフラグ。条件分岐の切り替えに使う。
    const bool inLandingRecovery = m_player.landingRecoveryTimer > 0.0f;

    // Wキーでカメラから見た前方向へ進みます。
    if (!isMining) { GetActionMoveVector(input.x, input.y); }

    // Sキーでカメラから見た後ろ方向へ進みます。


    // Aキーでカメラから見た左方向へ進みます。


    // Dキーでカメラから見た右方向へ進みます。


    // カメラから見た前方向を、斜め投影で画面上方向に見えるワールド方向へ対応させます。
    const Vec2 cameraForward = GetCameraForward();

    // カメラから見た右方向を、現在の3Dカメラで画面右方向に見えるワールド方向へ対応させます。
    const Vec2 cameraRight = GetCameraRight();

    // 入力をカメラ基準方向からワールド移動方向へ変換します。
    Vec2 move = Add(Mul(cameraRight, input.x), Mul(cameraForward, input.y));

    // 斜め移動が速くならないように正規化します。
    move = Normalize(move);

    // 攻撃 移動 Allowedを用意する。
    // attackMovementAllowed は 攻撃 Movement Allowedのフラグ。条件分岐の切り替えに使う。
    bool attackMovementAllowed = true;
    // attackTurnAllowed は 攻撃 Turn Allowedのフラグ。条件分岐の切り替えに使う。
    bool attackTurnAllowed = true;

    if (m_player.attackTimer > 0.0f)
    {
        // attack は FindAttack から取得した 攻撃。後続処理を続けられるか判定するために使う。
        const NarakuCombat::AttackDefinition* attack =
            NarakuCombat::FindAttack(m_combatCatalog, m_player.activeAttackId);
        if (attack != nullptr)
        {
            attackMovementAllowed = NarakuCombat::EvaluateFrame(*attack, m_player.attackFrame).phaseIndex < 0 || (attack->movementStartFrame >= 0 &&
                m_player.attackFrame >= attack->movementStartFrame &&
                m_player.attackFrame < attack->movementEndFrame + 1);
            attackTurnAllowed = NarakuCombat::EvaluateFrame(*attack, m_player.attackFrame).phaseIndex < 0 || (attack->turnStartFrame >= 0 &&
                m_player.attackFrame >= attack->turnStartFrame &&
                m_player.attackFrame < attack->turnEndFrame + 1);
        }
    }

    // 入力がある時だけ向きを更新して、停止中の攻撃方向を維持します。
    if (attackTurnAllowed && (move.x != 0.0f || move.y != 0.0f)) m_player.facing = move;
    if (!attackMovementAllowed) move = {};

    // Spaceが押された瞬間にジャンプ開始を試します。
    if (!isMining && !inLandingRecovery && IsActionJumpTrigger()) TryStartJump();

    // run 入力を用意する。
    // runInput は UpdateRunInput から取得した run 入力。後続の計算や参照に使う。
    const RunInputState runInput = UpdateRunInput(dt, isMining, inLandingRecovery);
    // shiftPressed は shiftPressedのフラグ。対象の状態を表すために使う。
    const bool shiftPressed = runInput.shiftPressed;
    // wantsRun は wantsRunのフラグ。条件分岐の切り替えに使う。
    const bool wantsRun = runInput.wantsRun;

    // 地面歩行開始時点の位置と高さを覚えて、段差踏み外し時の落下開始判定に使います。
    const Vec2 groundedMoveStartPos = m_player.pos;
    // groundedMoveStartGroundY は GetGroundWorldY から取得した grounded 移動 開始 Ground Y座標。UpdateAirborneMotion に渡すときに使う。
    const float groundedMoveStartGroundY = GetGroundWorldY(
        m_player.pos, m_player.depth, m_player.floorLayerId);

    // ノックバック中は敵から押し出される移動を先に適用します。
    if (m_player.knockbackTimer > 0.0f)
    {
        // ノックバック速度ぶんプレイヤー座標をずらします。
        const Vec2 knockbackTarget = Add(m_player.pos, Mul(m_player.knockbackVelocity, dt));
        m_player.pos = m_player.grounded
            ? ResolveFloorMove(
                m_player.pos,
                knockbackTarget,
                m_player.depth,
                0.30f,
                1.40f,
                &m_player.depth,
                m_player.floorLayerId,
                &m_player.floorLayerId)
            : ResolveAirMove(
                m_player.pos, knockbackTarget, m_player.depth, m_player.floorLayerId);

        // ノックバック残り時間を減らします。
        m_player.knockbackTimer = std::max(0.0f, m_player.knockbackTimer - dt);
    }

    // ステップ中は通常移動よりステップ移動を優先します。
    if (m_player.stepTimer > 0.0f)
    {
        // このフレーム開始時点の残り時間を保存します。
        float previous = m_player.stepTimer;

        // ステップ残り時間を減らします。
        m_player.stepTimer = std::max(0.0f, m_player.stepTimer - dt);

        // 無敵時間中だけ高速移動し、後硬直中は移動しません。
        if (previous > kStepRecoveryTime)
        {
            // 0.5秒で指定距離を進むようにステップ速度を計算します。
            const Vec2 stepTarget = Add(m_player.pos, Mul(m_player.facing, (kStepDistance / kStepInvincibleTime) * dt));
            m_player.pos = m_player.grounded
                ? ResolveFloorMove(
                    m_player.pos,
                    stepTarget,
                    m_player.depth,
                    0.30f,
                    1.40f,
                    &m_player.depth,
                    m_player.floorLayerId,
                    &m_player.floorLayerId)
                : ResolveAirMove(
                    m_player.pos, stepTarget, m_player.depth, m_player.floorLayerId);
        }
    }

    // ロープに掴まっていない時だけ平面移動を行います。
    else if (!m_player.onRope && !inLandingRecovery)
    {
        // 通常歩行速度に重量70%以上の低下を反映します。
        float speed = GetMoveSpeed();

        // 100%以上の重量では走れないため、ここで走行可否を判定します。
        const bool tooHeavyToRun = GetCurrentWeight() >= GetMaxWeight();
        // currentCellFlags は GetCellAttributeFlagsAt から取得した 現在 セル フラグ。後続の計算や参照に使う。
        const std::uint32_t currentCellFlags = GetCellAttributeFlagsAt(
            m_player.pos, m_player.depth, m_player.floorLayerId);
        // inPond は inPondのフラグ。条件分岐の切り替えに使う。
        const bool inPond = (currentCellFlags & NarakuMap::CellAttributeWaterPond) != 0u;
        // canRun は canRunのフラグ。条件分岐の切り替えに使う。
        bool canRun = !tooHeavyToRun && !inPond && m_player.stamina > 0.0f;

        // 条件 (wantsRun && tooHeavyToRun && (move.x != 0.0f || move.y != 0.0f)) を確認する。
        if (wantsRun && tooHeavyToRun && (move.x != 0.0f || move.y != 0.0f))
        {
            if (!m_heavyRunNotificationShown)
            {
                ShowWeightActionBlocked(u8"重量超過で走れません。");
                m_heavyRunNotificationShown = true;
            }
        }
        else
        {
            m_heavyRunNotificationShown = false;
        }

        // 走り入力、移動入力、重量、スタミナをすべて満たした時だけ走ります。
        if (wantsRun && canRun && (move.x != 0.0f || move.y != 0.0f))
        {
            // 走り速度へ切り替えます。
            speed = GetRunSpeed();
            m_lastFrameRunning = true;

            // 1フレームぶんの走りスタミナを消費します。
            SpendStamina(m_debugPlayerParams.runCostPerSecond * dt);
        }
        else if (inPond && (move.x != 0.0f || move.y != 0.0f))
        {
            SpendStamina(m_debugPlayerParams.runCostPerSecond * dt);
        }

        // 決まった速度で平面座標を進めます。
        if (m_player.grounded || !startedOverBlockedCell)
        {
            // moveTarget は Add から取得した 移動 対象。ResolveFloorMove に渡すときに使う。
            const Vec2 moveTarget = Add(m_player.pos, Mul(move, speed * dt));
            m_player.pos = m_player.grounded
                ? ResolveFloorMove(
                    m_player.pos,
                    moveTarget,
                    m_player.depth,
                    0.30f,
                    1.40f,
                    &m_player.depth,
                    m_player.floorLayerId,
                    &m_player.floorLayerId)
                : ResolveAirMove(
                    m_player.pos, moveTarget, m_player.depth, m_player.floorLayerId);
        }
    }

    // 条件 (UpdateRopeMovement(dt, input.y, isMining, cameraRight, frameStartPos)) を確認する。
    if (UpdateRopeMovement(dt, input.y, isMining, cameraRight, frameStartPos))
    {
        return;
    }

    // Blocked 地形 Fallの状態を進める。
    UpdateBlockedTerrainFall(dt, groundedMoveStartPos, startedOverBlockedCell, suppressMovementDistance);
    UpdateAirborneMotion(dt, groundedMoveStartPos, groundedMoveStartGroundY, suppressMovementDistance);
    UpdateMovementBoundsAndHazard(dt, groundedMoveStartPos);

    // last フレーム 移動 距離を更新する。
    m_lastFrameMovementDistance = suppressMovementDistance ? 0.0f : Distance(frameStartPos, m_player.pos);

    // 次フレームで押下/離上を判定できるよう、現在のShift状態を保存します。
    m_shiftWasPressed = shiftPressed;
}

// Food_Useの状態を進める。
void SceneNaraku::UpdateFoodUse(float dt)
{
    if (m_foodUseTimer <= 0.0f)
    {
        return;
    }

    // food Use タイマーを更新する。
    m_foodUseTimer = std::max(0.0f, m_foodUseTimer - dt);

    if (m_foodUseTimer > 0.0f ||
        !((m_usingHeatedFood && m_heatedFoodCount > 0) || (!m_usingHeatedFood && m_foodCount > 0)))
    {
        return;
    }

    // 条件 (m_usingHeatedFood && m_heatedFoodCount > 0) を確認する。
    if (m_usingHeatedFood && m_heatedFoodCount > 0)
    {
        --m_heatedFoodCount;
        m_player.hp = std::min(GetMaxHp(), m_player.hp + kHeatedFoodHpRecovery);
        m_fullness = std::min(kFullnessMaximum, m_fullness + kHeatedFoodFullnessRecovery);
        m_hydration = std::min(kHydrationMaximum, m_hydration + kFoodHydrationRecovery);
        m_player.mental = std::min(GetMaxMental(), m_player.mental + kHeatedFoodMentalRecovery);
        AddMessage(u8"加熱食料でHP40、満腹度25、水分75、精神力5を回復しました。");
    }
    else if (!m_usingHeatedFood)
    {
        --m_foodCount;
        m_player.hp = std::min(GetMaxHp(), m_player.hp + kFoodHpRecovery);
        m_fullness = std::min(kFullnessMaximum, m_fullness + kFoodFullnessRecovery);
        m_hydration = std::min(kHydrationMaximum, m_hydration + kFoodHydrationRecovery);
        AddMessage(u8"食料でHP20、満腹度10、水分75を回復しました。");
    }

    m_usingHeatedFood = false;
}

// 攻撃 Effectsの状態を進める。
void SceneNaraku::UpdateAttackEffects(float dt)
{
    m_cameraShakeTimer = std::max(0.0f, m_cameraShakeTimer - dt);
    m_enemyHpBarTimers.resize(m_enemies.size(), 0.0f);

    // 敵 HP Bar Timersの要素数分を順に処理する。各回で タイマーを更新する。
    for (float& timer : m_enemyHpBarTimers)
    {
        timer = std::max(0.0f, timer - dt);
    }

    // 攻撃 命中 Effectsの要素数分を順に処理する。各回で effect.remainingTimeを更新する。
    for (AttackHitEffect& effect : m_attackHitEffects)
    {
        effect.remainingTime -= dt;
    }

    m_attackHitEffects.erase(
        std::remove_if(
            m_attackHitEffects.begin(),
            m_attackHitEffects.end(),
            [](const AttackHitEffect& effect) { return effect.remainingTime <= 0.0f; }),
        m_attackHitEffects.end());

    // m_damageNumbersの要素数分を順に処理する。各回で number.remainingTimeを更新する。
    for (DamageNumber& number : m_damageNumbers)
    {
        number.remainingTime -= dt;
    }

    m_damageNumbers.erase(
        std::remove_if(
            m_damageNumbers.begin(),
            m_damageNumbers.end(),
            [](const DamageNumber& number) { return number.remainingTime <= 0.0f; }),
        m_damageNumbers.end());

}

// Damage_Numberを加える。
void SceneNaraku::AddDamageNumber(
    const Vec2& pos,
    float depth,
    float heightOffset,
    float damage,
    bool playerDamage)
{
    if (damage <= 0.0f) return;
    static constexpr float horizontalOffsets[] = { 0.0f, -18.0f, 18.0f, -34.0f, 34.0f };
    // offsetIndex は オフセット インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t offsetIndex = m_damageNumberSequence % std::size(horizontalOffsets);
    ++m_damageNumberSequence;

    // numberを用意する。
    // number は numberを作業値として保持し、処理中に更新する。
    DamageNumber number;
    number.pos = pos;
    number.depth = depth;
    number.heightOffset = heightOffset;
    number.remainingTime = kDamageNumberDuration;
    number.horizontalOffset = horizontalOffsets[offsetIndex];
    number.value = std::max(0, static_cast<int>(std::round(damage)));
    number.playerDamage = playerDamage;
    m_damageNumbers.push_back(number);
}

// 敵 Damageを反映する。
void SceneNaraku::ApplyEnemyDamage(EnemyState& enemy, float damage)
{
    // applied は appliedを保持し、条件を満たすか判定するために使う。
    const float applied = std::max(0.0f, damage);

    if (!enemy.alive || applied <= 0.0f) return;

    // enemy.hpを更新する。
    enemy.hp = std::max(0.0f, enemy.hp - applied);
    // enemyIndex は 敵 インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::ptrdiff_t enemyIndex = &enemy - m_enemies.data();

    if (enemyIndex >= 0 && enemyIndex < static_cast<std::ptrdiff_t>(m_enemies.size()))
    {
        m_enemyHpBarTimers.resize(m_enemies.size(), 0.0f);
        m_enemyHpBarTimers[static_cast<std::size_t>(enemyIndex)] = kEnemyHpBarDuration;
    }

    // height は 高さを保持し、AddDamageNumber に渡すときに使う。
    const float height = enemy.type == EnemyType::Territory ? 1.65f : 1.45f;
    AddDamageNumber(enemy.pos, enemy.depth, height, applied, false);
}

// 攻撃 Startup For ステップを取得する。
float SceneNaraku::GetAttackStartupForStep(int attackStep) const
{
    // ids は idsを保持し、FindAttack に渡すときに使う。
    static const char* ids[] = {"player.pickaxe.1", "player.pickaxe.2", "player.pickaxe.3"};
    // step は ステップを保持し、配列や一覧の参照位置を指定する。
    const int step = std::max(0, std::min(2, attackStep));
    // attack は FindAttack から取得した 攻撃。処理結果として呼び出し元に返す。
    const NarakuCombat::AttackDefinition* attack = NarakuCombat::FindAttack(m_combatCatalog, ids[step]);
    // frames は framesを保持し、処理結果として呼び出し元へ返す。
    int frames = 0;

    if (attack) for (const auto& phase : attack->phases)
        if (phase.type == NarakuCombat::PhaseType::Startup) frames += phase.frames;
    return attack == nullptr ? 0.0f : static_cast<float>(frames) / attack->framesPerSecond;
}

// 攻撃 有効 For ステップを取得する。
float SceneNaraku::GetAttackActiveForStep(int attackStep) const
{
    // ids は idsを保持し、FindAttack に渡すときに使う。
    static const char* ids[] = {"player.pickaxe.1", "player.pickaxe.2", "player.pickaxe.3"};
    // step は ステップを保持し、配列や一覧の参照位置を指定する。
    const int step = std::max(0, std::min(2, attackStep));
    // attack は FindAttack から取得した 攻撃。処理結果として呼び出し元に返す。
    const NarakuCombat::AttackDefinition* attack = NarakuCombat::FindAttack(m_combatCatalog, ids[step]);
    // frames は framesを保持し、処理結果として呼び出し元へ返す。
    int frames = 0;

    if (attack) for (const auto& phase : attack->phases)
        if (phase.type == NarakuCombat::PhaseType::Attack) frames += phase.frames;
    return attack == nullptr ? 0.0f : static_cast<float>(frames) / attack->framesPerSecond;
}

// 攻撃 Recovery For ステップを取得する。
float SceneNaraku::GetAttackRecoveryForStep(int attackStep) const
{
    // ids は idsを保持し、FindAttack に渡すときに使う。
    static const char* ids[] = {"player.pickaxe.1", "player.pickaxe.2", "player.pickaxe.3"};
    // step は ステップを保持し、配列や一覧の参照位置を指定する。
    const int step = std::max(0, std::min(2, attackStep));
    // attack は FindAttack から取得した 攻撃。処理結果として呼び出し元に返す。
    const NarakuCombat::AttackDefinition* attack = NarakuCombat::FindAttack(m_combatCatalog, ids[step]);
    // frames は framesを保持し、処理結果として呼び出し元へ返す。
    int frames = 0;

    if (attack) for (const auto& phase : attack->phases)
        if (phase.type == NarakuCombat::PhaseType::Recovery || phase.type == NarakuCombat::PhaseType::Gap) frames += phase.frames;
    return attack == nullptr ? 0.0f : static_cast<float>(frames) / attack->framesPerSecond;
}

// 攻撃 Total For ステップを取得する。
float SceneNaraku::GetAttackTotalForStep(int attackStep) const
{
    return GetAttackStartupForStep(attackStep) + GetAttackActiveForStep(attackStep) +
        GetAttackRecoveryForStep(attackStep);
}

// 攻撃 Comboを初期状態に戻す。
void SceneNaraku::ResetAttackCombo()
{
    m_player.attackTimer = 0.0f;
    m_player.activeAttackStep = 0;
    m_player.nextAttackStep = 0;
    m_player.attackComboWindowTimer = 0.0f;
    m_player.attackInputBuffered = false;
    m_player.activeAttackId.clear();
    m_player.attackFrame = 0.0f;
    m_player.attackConnected = false;
    m_player.visualAttackId.clear();
    // facing は Normalize から取得した facing。後続処理を続けられるか判定するために使う。
    Vec2 facing = Normalize(m_player.facing);

    if (Dot(facing, facing) <= 0.0001f) facing = { 0.0f, 1.0f };
    m_player.attackFacing = facing;
    m_player.bufferedAttackFacing = facing;
}

// Melee 攻撃の状態を進める。
void SceneNaraku::UpdateMeleeAttack(float dt)
{
    if (m_player.attackTimer <= 0.0f)
    {
        if (m_player.attackComboWindowTimer > 0.0f)
        {
            m_player.attackComboWindowTimer = std::max(
                0.0f, m_player.attackComboWindowTimer - dt);
            if (m_player.attackComboWindowTimer <= 0.0f)
            {
                m_player.nextAttackStep = 0;
            }
        }

        return;
    }

    // * attackを用意する。
    // attack は FindAttack から取得した 攻撃。後続処理を続けられるか判定するために使う。
    const NarakuCombat::AttackDefinition* attack = NarakuCombat::FindAttack(m_combatCatalog, m_player.activeAttackId);

    if (attack == nullptr || attack->framesPerSecond <= 0 || attack->totalFrames <= 0)
    {
        ResetAttackCombo();
        return;
    }

    // previous は 直前を保持し、関連する処理で状態や値を参照するために使う。
    const float previous = m_player.attackTimer;
    m_player.attackTimer = std::max(0.0f, m_player.attackTimer - dt);
    // attackTotal は 攻撃 Totalを保持し、関連する処理で状態や値を参照するために使う。
    const float attackTotal = static_cast<float>(NarakuCombat::PhaseFrames(*attack)) / attack->framesPerSecond;
    // previousFrame は 直前 フレームを保持し、関連する処理で状態や値を参照するために使う。
    const float previousFrame = (attackTotal - previous) * attack->framesPerSecond;
    m_player.attackFrame = (attackTotal - m_player.attackTimer) * attack->framesPerSecond;
    // currentState は EvaluateFrame から取得した 現在 State。後続の計算や参照に使う。
    const auto currentState = NarakuCombat::EvaluateFrame(*attack, m_player.attackFrame);
    m_player.retainedHurtbox = currentState.hurtbox; m_player.hasRetainedHurtbox = true;
    // lastFrame は 末尾 フレームを保持し、関連する処理で状態や値を参照するために使う。
    const int lastFrame = std::min(NarakuCombat::PhaseFrames(*attack) - 1, static_cast<int>(m_player.attackFrame));

    // frameがlastFrame以下の範囲を順に処理する。各回で enemy.hitByPlayerAttackを更新する。m_player.attackConnectedを更新する。
    // frame は フレームを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int frame = static_cast<int>(previousFrame); frame <= lastFrame; ++frame)
    {
        // state は EvaluateFrame から取得した state。後続処理を続けられるか判定するために使う。
        const auto state = NarakuCombat::EvaluateFrame(*attack, static_cast<float>(frame));

        if (!state.hasAttackBox) continue;
        // attackFacing は Normalize から取得した 攻撃 Facing。Normalize に渡すときに使う。
        const Vec2 attackFacing = Normalize(m_player.attackFacing);
        // relicCenter は Add から取得した relic 中心。後続処理を続けられるか判定するために使う。
        Vec2 relicCenter = Add(m_player.pos, Mul(attackFacing, m_debugPlayerParams.attackRange));
        // relicDepth は relic 深度を保持し、fabs に渡すときに使う。
        float relicDepth = m_player.depth;
        // relicWorldY は relic World Y座標を保持し、fabs に渡すときに使う。
        float relicWorldY = m_player.feetWorldY;
        // foundPrimaryHit は found Primary 命中のフラグ。条件分岐の切り替えに使う。
        bool foundPrimaryHit = false;
        // hitbox は hitboxを保持し、条件を満たすか判定するために使う。
        const NarakuCombat::HitboxKey hitbox = state.attackBox;

        // 敵一覧の要素数分を順に処理する。各回で enemy.hitByPlayerAttackを更新する。m_player.attackConnectedを更新する。
        for (EnemyState& enemy : m_enemies)
        {
            if (!enemy.alive || !IsInWebTerrainRange(enemy.pos.x, enemy.feetWorldY, enemy.pos.y) ||
                (enemy.hitByPlayerAttack && attack->singleHitPerTarget)) continue;
            // target は EnemyCombatState から取得した 対象。後続処理を続けられるか判定するために使う。
            const auto target = EnemyCombatState(enemy);

            if (!target.invincible && NarakuCombat::BoxesOverlap(hitbox,
                {m_player.pos.x, m_player.feetWorldY, m_player.pos.y}, std::atan2(attackFacing.x, attackFacing.y),
                target.hurtbox, {enemy.pos.x, enemy.feetWorldY, enemy.pos.y}, std::atan2(enemy.facing.x, enemy.facing.y)))
            {
                enemy.hitByPlayerAttack = true;
                m_player.attackConnected = true;
                m_attackHitEffects.push_back({ enemy.pos, enemy.depth, kAttackHitEffectDuration });
                ApplyEnemyDamage(enemy, GetAttackPower() * attack->damageMultiplier);

                if (!foundPrimaryHit)
                {
                    relicCenter = enemy.pos;
                    relicDepth = enemy.depth;
                    relicWorldY = enemy.feetWorldY;
                    foundPrimaryHit = true;
                }
            }
        }

        // 条件 (m_attackRelicTriggered) を確認する。
        if (m_attackRelicTriggered)
        {
            m_attackHitEffects.push_back({ relicCenter, relicDepth, kAttackHitEffectDuration });

            // 敵一覧の要素数分を順に処理する。各回で enemy.hitByRelicAttackを更新する。敵 Damageを反映する。
            for (EnemyState& enemy : m_enemies)
            {
                if (!enemy.alive || enemy.hitByRelicAttack ||
                    (m_webTerrainTrial ? std::fabs(enemy.feetWorldY - relicWorldY) > kRelicAttackRadius
                        : std::fabs(enemy.depth - relicDepth) > 0.35f) ||
                    Distance(enemy.pos, relicCenter) > kRelicAttackRadius) continue;
                enemy.hitByRelicAttack = true;
                ApplyEnemyDamage(enemy, GetAttackPower() * kRelicAttackDamageScale);
            }
        }

        // 敵一覧の要素数分を順に処理する。各回で enemy.aliveを更新する。enemy.respawnTimerを更新する。
        for (EnemyState& enemy : m_enemies)
        {
            if (!enemy.alive || enemy.hp > 0.0f) continue;
            enemy.alive = false;
            const DepthRules& rules = GetRulesForDepth(GetCurrentDepth());
            enemy.respawnTimer = kEnemyRespawnTime * rules.enemyRespawn;

            // dropがrules.enemyDropRolls未満の範囲を順に処理する。各回で push_backを処理する。
            for (int drop = 0; drop < rules.enemyDropRolls; ++drop)
                m_groundFoods.push_back({ enemy.pos, m_webTerrainTrial ? enemy.feetWorldY : enemy.depth, true });
            AwardEnemyDefeat(enemy);
            AddMessage(u8"敵を倒しました。深度に応じた数の食料を落としました。");
        }
    }

    // 条件 (m_player.attackTimer <= 0.0f) を確認する。
    if (m_player.attackTimer <= 0.0f)
    {
        if (m_player.attackInputBuffered && m_player.attackConnected)
        {
            // bufferedFacing は bufferedFacingを保持し、条件を満たすか判定するために使う。
            const Vec2 bufferedFacing = m_player.bufferedAttackFacing;
            m_player.attackInputBuffered = false;

            if (!StartAttackStep(bufferedFacing))
            {
                m_player.attackComboWindowTimer = kAttackComboWindow;
            }
        }
        else
        {
            m_player.nextAttackStep = 0;
            m_player.attackComboWindowTimer = 0.0f;
            m_player.attackFrame = static_cast<float>(NarakuCombat::PhaseFrames(*attack));
        }
    }
}

// 現在の行動と深度の回復倍率を使い、回復可能なフレームだけスタミナを増やす。
// 壁昇降から着地した直後も、消費したフレーム内での回復を防ぐ。
void SceneNaraku::UpdateStaminaRecovery(float dt)
{
    if (m_webClimbing || m_webWallMoved || m_player.stamina >= GetMaxStamina() ||
        m_player.attackTimer > 0.0f || m_miningIndex >= 0)
    {
        return;
    }

    // ロープにつかまったまま停止している場合と、実際に昇降した場合を区別する。
    const bool ropeClimbing = m_player.onRope && m_lastFrameRopeMoving;
    // ダッシュ入力やロープ昇降による消費中は回復しない。
    const bool spending = IsShiftPress() || ropeClimbing;

    if (!spending)
    {
        m_player.stamina = std::min(GetMaxStamina(), m_player.stamina +
            m_debugPlayerParams.staminaRecoverPerSecond * GetStaminaRecoveryMultiplier() *
            GetDepthLevelStaminaRecoveryMultiplier() * dt);
    }
}

// 操作の状態を進める。
void SceneNaraku::UpdateAction(float dt)
{
    m_rationFullnessWardTimer = std::max(0.0f, m_rationFullnessWardTimer - dt);
    m_rationHydrationPenaltyTimer = std::max(0.0f, m_rationHydrationPenaltyTimer - dt);
    m_unknownWeaponCooldownTimer = std::max(0.0f, m_unknownWeaponCooldownTimer - dt);

    // 壁をつかんでいる間は攻撃入力で向きを変えない。
    if (m_webClimbing || m_webWallMoved) return;

    // 条件 (const auto* visualAttack = NarakuCombat::FindAttack(m_combatCatalog, m_player.vis など を確認する。
    if (const auto* visualAttack = NarakuCombat::FindAttack(m_combatCatalog, m_player.visualAttackId))
        m_player.visualAttackFrame += dt * visualAttack->framesPerSecond;
    UpdateFoodUse(dt);
    UpdateAttackEffects(dt);
    UpdateMeleeAttack(dt);

    // 条件 (m_equippedWeapon == WeaponTier::Unknown) を確認する。
    if (m_equippedWeapon == WeaponTier::Unknown)
    {
        UpdateUnknownWeaponAttack(dt);
    }
    else
    {
        m_unknownWeaponChargeTimer = 0.0f;
        m_unknownWeaponFiredThisHold = false;

        // 左クリックが押された瞬間に攻撃開始を試します。
        if (!m_hookPulling && IsActionAttackTrigger())
        {
            if (GetLastActiveDevice() == ActiveInputDevice::KeyboardMouse)
            {
                UpdateAimDirectionFromMouse();
            }

            TryStartAttack();
        }
    }

    // Stamina_Recoveryの状態を進める。
    UpdateStaminaRecovery(dt);
}

// 採掘の状態を進める。
void SceneNaraku::UpdateMining(float dt)
{
    // 採掘中でなければ何もしません。
    if (m_miningIndex < 0) return;

    // 被弾ノックバック、足場喪失（空中）、またはロープに掴まった場合は採掘を中断します。
    if (m_player.knockbackTimer > 0.0f)
    {
        m_miningIndex = -1;
        m_miningTimer = 0.0f;
        AddMessage(u8"ダメージを受けたため、採掘が中断されました。");
        return;
    }

    if (!m_player.grounded)
    {
        m_miningIndex = -1;
        m_miningTimer = 0.0f;
        AddMessage(u8"足場を失ったため、採掘が中断されました。");
        return;
    }

    if (m_player.onRope)
    {
        m_miningIndex = -1;
        m_miningTimer = 0.0f;
        return;
    }

    // 採掘完了までの残り時間を減らします。
    m_miningTimer -= dt;

    // まだ採掘が終わっていなければ戻ります。
    if (m_miningTimer > 0.0f) return;

    // 採掘中だったポイントを取得します。
    MiningPoint& point = m_miningPoints[m_miningIndex];

    // このポイントを採掘済みにします。
    point.mined = true;
    point.discovered = true;
    point.respawnTimer = kMiningPointRespawnTime;
    ++point.extractionCount;
    point.outputPending = true;

    // リザルト用の採掘数を増やします。
    ++m_result.minedCount;
    // depth は 深度を保持し、配列や一覧の参照位置を指定する。
    const int depth = GetCurrentDepth();
    ++m_result.minedByDepth[static_cast<std::size_t>(depth - 1)];
    AwardExp(static_cast<int>(std::round(20.0f * GetDepthExpMultiplier(depth))));

    // 発見確認に出す旧器を作ります。
    // 種類と重量は採掘した時点で確定し、鑑定状態は表示名だけに反映します。
    const std::uint64_t areaKey = m_currentAreaIndex >= 0 && m_currentAreaIndex < static_cast<int>(m_areas.size())
        ? (static_cast<std::uint64_t>(m_areas[static_cast<std::size_t>(m_currentAreaIndex)].depth) << 48) ^
            (static_cast<std::uint64_t>(m_areas[static_cast<std::size_t>(m_currentAreaIndex)].sublayer) << 40) ^
            (static_cast<std::uint64_t>(m_areas[static_cast<std::size_t>(m_currentAreaIndex)].areaNumber) << 32)
        : 0;
    SeedRuntimeRandom(m_diveWorldSeed ^ areaKey ^
        (static_cast<std::uint64_t>(m_miningIndex + 1) << 16) ^ point.extractionCount);
    m_pendingRelic = CreateRandomRelic(point.relicName);
    m_runRelicAcquisitionDepths[m_pendingRelic.acquisitionOrder] = depth;

    // 拾わず置く場合に戻す位置を採掘ポイント位置にします。
    m_pendingRelicPos = point.pos;
    m_pendingRelicDepth = m_webTerrainTrial ? point.webFloorY : point.depth;
    m_pendingRelicMiningIndex = m_miningIndex;

    // 採掘中番号を解除します。
    m_miningIndex = -1;

    // 採掘タイマーを0に戻します。
    m_miningTimer = 0.0f;

    // 旧器を拾うかどうかの確認画面へ移ります。
    m_mode = Mode::RelicPrompt;

    // HUDログに発見を出します。
    AddMessage(u8"旧器を発見しました。");
}

// 敵一覧の状態を進める。
void SceneNaraku::UpdateEnemies(float dt)
{
    // activity は GetCurrentActivity から取得した activity。後続処理を続けられるか判定するために使う。
    const int activity = GetCurrentActivity();

    // 敵一覧の要素数分を順に処理する。各回で enemy.landingRecoveryTimerを更新する。enemy.movingを更新する。
    for (EnemyState& enemy : m_enemies)
    {
        if (!enemy.alive || !IsInWebTerrainRange(enemy.pos.x, enemy.feetWorldY, enemy.pos.y)) continue;
        enemy.landingRecoveryTimer = std::max(0.0f, enemy.landingRecoveryTimer - dt);
        // moveStartPos は 移動 開始 位置を保持し、Distance に渡すときに使う。
        const Vec2 moveStartPos = enemy.pos;
        enemy.moving = false;
        // moveStartGroundY は 移動 開始 Ground Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float moveStartGroundY = m_webTerrainTrial ? enemy.feetWorldY : GetGroundWorldY(enemy.pos, enemy.depth);

        if (!enemy.grounded)
        {
            // groundWorldY は GetGroundWorldY から取得した ground World Y座標。後続処理を続けられるか判定するために使う。
            float groundWorldY = GetGroundWorldY(enemy.pos, enemy.depth);
            enemy.airTime += dt;
            // previousFeetWorldY は 直前 Feet World Y座標を保持し、ResolveEnvironmentVerticalCollision に渡すときに使う。
            const float previousFeetWorldY = enemy.feetWorldY;
            enemy.feetWorldY += enemy.verticalSpeed * dt;
            // enemyRadius は 敵 半径を保持し、ResolveEnvironmentVerticalCollision に渡すときに使う。
            const float enemyRadius = enemy.type == EnemyType::Charger ? 0.40f : 0.50f;
            // enemyHeight は 敵 高さを保持し、ResolveEnvironmentVerticalCollision に渡すときに使う。
            const float enemyHeight = enemy.type == EnemyType::Charger ? 1.20f : 1.40f;
            ResolveEnvironmentVerticalCollision(
                enemy.pos,
                previousFeetWorldY,
                enemy.feetWorldY,
                enemy.verticalSpeed,
                enemyRadius,
                enemyHeight);
            groundWorldY = GetGroundWorldY(enemy.pos, enemy.depth);
            enemy.verticalSpeed -= 9.8f * dt;
            enemy.peakFeetWorldY = std::max(enemy.peakFeetWorldY, enemy.feetWorldY);

            // 条件 (enemy.verticalSpeed <= 0.0f && enemy.feetWorldY <= groundWorldY) を確認する。
            if (enemy.verticalSpeed <= 0.0f && enemy.feetWorldY <= groundWorldY)
            {
                // fallDistance は fall 距離を保持し、条件を満たすか判定するために使う。
                const float fallDistance = std::max(0.0f, enemy.peakFeetWorldY - groundWorldY);
                // landingRecovery は landingRecoveryを作業値として保持し、処理中に更新する。
                float landingRecovery = 0.0f;

                if (fallDistance >= 6.0f) landingRecovery = kLandingRecoveryHeavy;
                else if (fallDistance >= 4.0f) landingRecovery = kLandingRecoveryMedium;
                else if (fallDistance >= 2.0f) landingRecovery = kLandingRecoveryLight;

                // enemy.groundedを更新する。
                enemy.grounded = true;
                enemy.airTime = 0.0f;
                enemy.verticalSpeed = 0.0f;
                enemy.feetWorldY = groundWorldY;
                enemy.peakFeetWorldY = groundWorldY;
                enemy.landingRecoveryTimer = landingRecovery;
            }

            continue;
        }

        if (enemy.landingRecoveryTimer > 0.0f)
        {
            enemy.feetWorldY = moveStartGroundY;
            enemy.peakFeetWorldY = moveStartGroundY;
            continue;
        }

        if (!enemy.visualAttackId.empty())
        {
            // visualAttack は FindAttack から取得した visual 攻撃。後続処理を続けられるか判定するために使う。
            const auto* visualAttack = NarakuCombat::FindAttack(m_combatCatalog, enemy.visualAttackId);

            if (visualAttack) enemy.visualAttackFrame += dt * visualAttack->framesPerSecond;
        }

        if (enemy.attackRunning)
        {
            UpdateEnemyAttack(enemy, dt);

            if (!m_webTerrainTrial) enemy.feetWorldY = GetGroundWorldY(enemy.pos, enemy.depth);
            continue;
        }

        // sameDepthAsPlayer は same 深度 As プレイヤーのフラグ。対象の状態を表すために使う。
        const bool sameDepthAsPlayer = m_webTerrainTrial
            ? std::fabs(enemy.feetWorldY - m_player.feetWorldY) <= 1.5f
            : std::fabs(enemy.depth - m_player.depth) <= 0.35f;
        // toPlayer は Sub から取得した to プレイヤー。Normalize に渡すときに使う。
        Vec2 toPlayer = Sub(m_player.pos, enemy.pos);
        // dist は Distance から取得した dist。後続処理を続けられるか判定するために使う。
        float dist = Distance(enemy.pos, m_player.pos);

        // 探索 Scaleを用意する。
        // searchScale は search 倍率を作業値として保持し、処理中に更新する。
        float searchScale = 1.0f;

        if (activity >= 100) searchScale = enemy.type == EnemyType::Charger ? 1.50f : 1.25f;
        else if (activity >= 40) searchScale = enemy.type == EnemyType::Charger ? 1.25f : 1.10f;
        // territoryHostile は territoryHostileのフラグ。対象の状態を表すために使う。
        const bool territoryHostile = enemy.type == EnemyType::Territory &&
            Distance(m_player.pos, enemy.territoryCenter) <= enemy.territoryRadius;
        // chargerHostile は chargerHostileのフラグ。対象の状態を表すために使う。
        const bool chargerHostile = enemy.type == EnemyType::Charger && dist <= enemy.searchRange * searchScale;
        // hostile は hostileのフラグ。条件分岐の切り替えに使う。
        const bool hostile = sameDepthAsPlayer && (territoryHostile || chargerHostile);

        // 条件 (hostile && dist > 0.1f) を確認する。
        if (hostile && dist > 0.1f)
        {
            // moveDirection は Normalize から取得した 移動 方向。後続処理を続けられるか判定するために使う。
            const Vec2 moveDirection = Normalize(toPlayer);
            // moveTarget は Add から取得した 移動 対象。MoveEnemyOnTerrain に渡すときに使う。
            const Vec2 moveTarget = Add(enemy.pos, Mul(moveDirection, enemy.moveSpeed * dt));
            enemy.pos = MoveEnemyOnTerrain(enemy, moveTarget, dt);
            enemy.facing = moveDirection;
        }
        else if (enemy.type == EnemyType::Territory)
        {
            // target は 対象を保持し、条件を満たすか判定するために使う。
            Vec2 target = enemy.patrolPoints[enemy.patrolIndex];

            if (Distance(enemy.pos, enemy.territoryCenter) > enemy.territoryRadius) target = enemy.territoryCenter;
            if (Distance(enemy.pos, target) <= 0.3f)
            {
                enemy.patrolIndex = (enemy.patrolIndex + 1) % 3;
                target = enemy.patrolPoints[enemy.patrolIndex];
            }

            // moveDirection は Normalize から取得した 移動 方向。後続処理を続けられるか判定するために使う。
            const Vec2 moveDirection = Normalize(Sub(target, enemy.pos));
            enemy.pos = MoveEnemyOnTerrain(enemy, Add(enemy.pos, Mul(moveDirection, enemy.moveSpeed * dt)), dt);

            if (Distance({}, moveDirection) > 0.001f)
            {
                enemy.facing = moveDirection;
            }
        }

        // enemy.attackCooldownを更新する。
        enemy.attackCooldown -= dt;

        if (hostile && enemy.attackCooldown <= 0.0f && dist <= 3.0f &&
            NarakuCombat::FindAttack(m_combatCatalog,
                enemy.type == EnemyType::Territory ? "enemy.territory.charge" : "enemy.charger.charge") != nullptr)
        {
            enemy.activeAttackId = enemy.type == EnemyType::Territory ? "enemy.territory.charge" : "enemy.charger.charge";
            enemy.attackFrame = 0; enemy.attackRunning = true; enemy.hasHitThisCharge = false;
            enemy.chargeDir = Normalize(Sub(m_player.pos, enemy.pos));
            enemy.visualAttackId = enemy.activeAttackId; enemy.visualAttackFrame = 0;

            if (const auto* attack = NarakuCombat::FindAttack(m_combatCatalog, enemy.activeAttackId)) GetCombatVisual(*attack);
            UpdateEnemyAttack(enemy, 0);
        }

        // currentGroundWorldY は 現在 Ground World Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float currentGroundWorldY = m_webTerrainTrial ? enemy.feetWorldY : GetGroundWorldY(enemy.pos, enemy.depth);
        // walkedDropHeight は walked Drop 高さを保持し、条件を満たすか判定するために使う。
        const float walkedDropHeight = moveStartGroundY - currentGroundWorldY;
        // movedHorizontally は movedHorizontallyのフラグ。条件分岐の切り替えに使う。
        const bool movedHorizontally = Distance(moveStartPos, enemy.pos) > 0.01f;
        enemy.moving = movedHorizontally;

        if (movedHorizontally && walkedDropHeight >= m_autoFallStartHeight)
        {
            enemy.grounded = false;
            enemy.airTime = 0.0f;
            enemy.verticalSpeed = 0.0f;
            enemy.feetWorldY = moveStartGroundY;
            enemy.peakFeetWorldY = moveStartGroundY;
            enemy.landingRecoveryTimer = 0.0f;
            enemy.telegraphTimer = 0.0f;
            enemy.chargeTimer = 0.0f;
            enemy.hasHitThisCharge = false;
            enemy.attackRunning = false;
            continue;
        }

        enemy.feetWorldY = currentGroundWorldY;
        enemy.peakFeetWorldY = currentGroundWorldY;
    }
}

// Upper_Loadの状態を進める。
void SceneNaraku::UpdateUpperLoad(float dt)
{
    // currentWorldY は 現在 World Y座標を保持し、条件を満たすか判定するために使う。
    const float currentWorldY = m_player.onRope && m_activeRope >= 0
        ? GetRopeWorldY(m_activeRope, m_ropeProgress)
        : m_player.feetWorldY;
    if (IsWebTerrainSurface(currentWorldY))
    {
        if (m_webTerrainUnderground && m_player.grounded && m_player.hp > 0.0f)
        {
            m_webTerrainUnderground = false;
            if (!m_webCampaign) UpdatePromotionQuestReturn(m_inventory);
        }

        m_player.upperLoad = 0.0f;
        m_upperLoadAscentRemainder = 0.0f;
        m_upperLoadRecovering = true;
        m_upperLoadVisionTimer = m_upperLoadVisionOcclusion = 0.0f;
        m_upperLoadFifthTimer = m_upperLoadFifthDamageRatio = m_upperLoadFifthDamageCooldown = 0.0f;
        return;
    }

    // ascent は ascentを保持し、条件を満たすか判定するために使う。
    const float ascent = currentWorldY - m_player.previousWorldY;

    if (m_webTerrainTrial) m_webTerrainUnderground = true;

    // m_upperLoadRecoveringを更新する。
    m_upperLoadRecovering = ascent <= 0.0f;

    if (ascent > 0.0f)
    {
        m_upperLoadAscentRemainder += ascent;

        // 条件 (m_upperLoadAscentRemainder >= 1.0f) を満たす間繰り返す。各回で m_upperLoadAscentRemainderを更新する。m_player.upperLoadを更新する。
        while (m_upperLoadAscentRemainder >= 1.0f)
        {
            m_upperLoadAscentRemainder -= 1.0f;

            if (TryPreventUpperLoad()) continue;
            m_player.upperLoad += 1.0f;
            TriggerUpperLoad();
        }
    }

    // 上昇していない場合は停止、平地、下降のすべてで一定速度回復します。
    else
    {
        // 1秒あたり1mぶん内部ゲージを減らします。
        m_player.upperLoad = std::max(0.0f, m_player.upperLoad - kUpperLoadRecoveryPerSecond * dt);
        m_upperLoadAscentRemainder = 0.0f;
    }
}

// Catch ロープ While Fallingの条件を満たす場合に処理する。
bool SceneNaraku::TryCatchRopeWhileFalling()
{
    // 接触したロープ上の位置を受け取り、掴まった直後の足元を決める。
    float ropeProgress = 0.0f;
    const int ropeIndex = FindFallingRopeGrabIndex(ropeProgress);

    if (ropeIndex < 0)
    {
        return false;
    }

    // & ropeを用意する。
    const RopePoint& rope = m_ropePoints[ropeIndex];
    m_activeRope = ropeIndex;
    m_ropeProgress = ropeProgress;
    m_player.onRope = true;
    m_player.pos = GetRopePosition(m_activeRope, m_ropeProgress);
    m_player.depth = rope.topDepth + (rope.bottomDepth - rope.topDepth) * m_ropeProgress;
    m_player.floorLayerId = ropeProgress >= 0.5f ? rope.bottomLayerId : rope.topLayerId;
    m_player.grounded = false;
    m_player.verticalSpeed = 0.0f;
    m_player.airTime = 0.0f;
    m_player.feetWorldY = GetRopePlayerFeetWorldY(m_activeRope, m_ropeProgress);
    m_player.peakFeetWorldY = m_player.feetWorldY;
    m_player.landingRecoveryTimer = 0.0f;
    m_player.blockedCellAirTime = 0.0f;
    m_player.blockedCellVelocity = {};
    AddMessage(u8"落下中にロープをつかみました。");
    return true;
}

// 落下中に手が届くロープだけを探す。描画と入力で同じ条件を使う。
int SceneNaraku::FindFallingRopeGrabIndex(float& progress) const
{
    if (m_player.grounded || m_player.onRope || m_player.verticalSpeed >= 0.0f) return -1;
    return FindFallingRopeIndex(kFallingRopeGrabRadius, progress);
}

// 現在の床と操作範囲に入る最初の拠点を探す。
const NarakuMap::BasePoint* SceneNaraku::FindNearbyInteractableBase() const
{
#if !defined(NARAKU_EDITOR_BUILD)
    for (const auto& base : m_runtimeMap.bases)
    {
        const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, base.layerId);

        if (layerIndex >= 0 &&
            std::fabs(m_runtimeMap.terrainLayers[static_cast<std::size_t>(layerIndex)].layerDepth - m_player.depth) <= 0.35f &&
            IsNear(m_player.pos, {base.xz.x, base.xz.z}, kInteractRange)) return &base;
    }
#endif
    return nullptr;
}

bool SceneNaraku::TryEnterNearbyBase()
{
    const auto* base = FindNearbyInteractableBase();

    if (!base) return false;
    m_mode = base->type == NarakuMap::BaseType::SecondBase ? Mode::SecondBase : Mode::ForwardBase;
    return true;
}

// 層間口の候補を配置順に探す。使用可否の処理は候補を選んだ後に行う。
int SceneNaraku::FindNearbyLayerGateIndex() const
{
    for (int index = 0; index < static_cast<int>(m_layerGates.size()); ++index)
    {
        const auto& gate = m_layerGates[static_cast<std::size_t>(index)];
        const Vec2 point = gate.isEntry ? gate.ropePos : gate.loadPos;

        if (IsNear(m_player.pos, point, kInteractRange) && std::fabs(m_player.depth - gate.depth) <= 0.35f)
            return index;
    }

    return -1;
}

bool SceneNaraku::TryUseNearbyLayerGate()
{
    const int gateIndex = FindNearbyLayerGateIndex();

    if (gateIndex < 0) return false;
    TryUseLayerGate(gateIndex);
    return true;
}

bool SceneNaraku::CanOpenReturnConfirmation() const
{
    if (m_webCampaign) return m_webDiveActive && IsNearWebReturnGate();
    const bool canReturnHere = m_hookTrial || m_webTerrainTrial || (m_currentAreaIndex >= 0 &&
        m_currentAreaIndex < static_cast<int>(m_areas.size()) && m_areas[m_currentAreaIndex].canReturn);
    return canReturnHere && IsNear(m_player.pos, m_returnPoint, kReturnRange) &&
        std::fabs(m_player.depth - m_returnDepth) <= 0.35f &&
        (!m_webTerrainTrial || std::fabs(m_player.feetWorldY - m_webTerrainReturnY) <= 1.0f);
}

bool SceneNaraku::TryOpenReturnConfirmation()
{
    if (!CanOpenReturnConfirmation()) return false;
    m_mode = Mode::ReturnConfirm;
    return true;
}

// 入力と同じ優先順で判定し、実際に掴まる位置を強調表示へ渡す。
SceneNaraku::RopeGrabKind SceneNaraku::FindRopeGrabTarget(DirectX::XMFLOAT3& marker) const
{
    if (m_mode != Mode::Explore || !CanInteractInField() || m_player.onRope || FindNearbyWebTerrainFacility())
        return RopeGrabKind::None;

    const int landingIndex = FindWebTerrainRopeLanding();

    if (landingIndex >= 0)
    {
        const auto& landing = m_webTerrainLandings[static_cast<std::size_t>(landingIndex)];
        marker = {landing.x, landing.y + 1.25f, landing.z};
        return RopeGrabKind::Web;
    }

    float progress = 0.0f;
    int ropeIndex = FindFallingRopeGrabIndex(progress);
    const bool falling = ropeIndex >= 0;

    if (!falling)
    {
        if (FindNearbyInteractableBase() || FindNearbyLayerGateIndex() >= 0 || CanOpenReturnConfirmation())
            return RopeGrabKind::None;
        ropeIndex = FindNearestRopeIndex(kInteractRange);

        if (ropeIndex < 0) return RopeGrabKind::None;

        const auto& rope = m_ropePoints[static_cast<std::size_t>(ropeIndex)];
        const float topDistance = Distance(m_player.pos, rope.topPos) + std::fabs(m_player.depth - rope.topDepth);
        const float bottomDistance = Distance(m_player.pos, rope.bottomPos) + std::fabs(m_player.depth - rope.bottomDepth);
        progress = bottomDistance < topDistance ? GetBottomRopeGrabProgress(ropeIndex) : 0.0f;
    }

    const Vec2 position = GetRopePosition(ropeIndex, progress);
    marker = {position.x, GetRopeWorldY(ropeIndex, progress), position.y};
    return falling ? RopeGrabKind::Falling : RopeGrabKind::Nearby;
}

// Toggle Nearby ロープの条件を満たす場合に処理する。
bool SceneNaraku::TryToggleNearbyRope()
{
    // ropeIndex は ロープ インデックスを保持し、配列や一覧の参照位置を指定する。
    const int ropeIndex = FindNearestRopeIndex(kInteractRange);

    if (ropeIndex < 0)
    {
        return false;
    }

    // & ropeを用意する。
    const RopePoint& rope = m_ropePoints[ropeIndex];

    if (m_player.onRope)
    {
        // useBottom は useBottomのフラグ。対象の状態を表すために使う。
        const bool useBottom = m_ropeProgress >= 0.5f;
        // endpointDepth は endpoint 深度を保持し、条件を満たすか判定するために使う。
        const float endpointDepth = useBottom ? rope.bottomDepth : rope.topDepth;
        // endpointPosition は endpoint 位置を保持し、条件を満たすか判定するために使う。
        const Vec2 endpointPosition = useBottom ? rope.bottomPos : rope.topPos;
        // endpointLayerId は endpoint レイヤー IDを保持し、条件を満たすか判定するために使う。
        const int endpointLayerId = useBottom ? rope.bottomLayerId : rope.topLayerId;

        if (CanStandAt(endpointPosition, endpointDepth, endpointLayerId))
        {
            m_ropeProgress = useBottom ? 1.0f : 0.0f;
            m_player.depth = endpointDepth;
            m_player.floorLayerId = endpointLayerId;
            m_player.pos = endpointPosition;
            m_player.onRope = false;
            m_activeRope = -1;
            m_player.grounded = true;
            m_player.verticalSpeed = 0.0f;
            m_player.airTime = 0.0f;
            m_player.feetWorldY = GetGroundWorldY(
                m_player.pos, m_player.depth, m_player.floorLayerId);
            m_player.peakFeetWorldY = m_player.feetWorldY;
            m_player.landingRecoveryTimer = 0.0f;
            AddMessage(u8"ロープを離しました。");
        }
        else
        {
            AddMessage(u8"歩行できない場所にはロープから降りられません。");
        }

        return true;
    }

    // top 距離を用意する。
    // topDistance は top 距離を保持し、関連する処理で状態や値を参照するために使う。
    const float topDistance = Distance(m_player.pos, rope.topPos) + std::fabs(m_player.depth - rope.topDepth);
    // bottomDistance は bottom 距離を保持し、関連する処理で状態や値を参照するために使う。
    const float bottomDistance = Distance(m_player.pos, rope.bottomPos) + std::fabs(m_player.depth - rope.bottomDepth);
    m_ropeProgress = bottomDistance < topDistance ? GetBottomRopeGrabProgress(ropeIndex) : 0.0f;
    m_player.onRope = true;
    m_activeRope = ropeIndex;
    m_player.pos = GetRopePosition(m_activeRope, m_ropeProgress);
    m_player.depth = rope.topDepth + (rope.bottomDepth - rope.topDepth) * m_ropeProgress;
    m_player.floorLayerId = m_ropeProgress >= 0.5f ? rope.bottomLayerId : rope.topLayerId;
    m_player.grounded = false;
    m_player.verticalSpeed = 0.0f;
    m_player.airTime = 0.0f;
    m_player.feetWorldY = GetRopePlayerFeetWorldY(m_activeRope, m_ropeProgress);
    m_player.peakFeetWorldY = m_player.feetWorldY;
    m_player.landingRecoveryTimer = 0.0f;
    AddMessage(u8"ロープにつかまりました。");
    return true;
}

// 牽引中、着地硬直中、採掘中は調べる操作を受け付けない。
bool SceneNaraku::CanInteractInField() const
{
    return !m_hookPulling && m_player.landingRecoveryTimer <= 0.0f && m_miningIndex < 0;
}

void SceneNaraku::TryInteract()
{
    if (!CanInteractInField()) return;
    if (m_webClimbing)
    {
        ReleaseWebWall();
        return;
    }

    // 条件 (const auto* facility = FindNearbyWebTerrainFacility()) を確認する。
    if (const auto* facility = FindNearbyWebTerrainFacility())
    {
        m_mode = facility->mode;
        return;
    }

    if (m_webTerrainTrial)
    {
        if (m_player.onRope)
        {
            if (m_webRopeSpan < 0)
            {
                m_webRopeLanding = -1;
                m_player.onRope = false;
            }

            return;
        }

        if (TryUseWebTerrainRope()) return;
    }

    if (TryCatchRopeWhileFalling()) return;
    if (TryEnterNearbyBase()) return;
    if (TryUseNearbyLayerGate()) return;
    if (TryOpenReturnConfirmation()) return;
    if (m_webCampaign && !m_webDiveActive && IsNearWebReturnGate())
    {
        m_mode = Mode::Home;
        return;
    }
    if (m_webTerrainTrial && TryGrabWebWall()) return;
    if (TryToggleNearbyRope()) return;

#if defined(NARAKU_EDITOR_BUILD)
    // Editor歩行確認では層間出入口とロープだけを操作対象にします。
    return;
#endif
    if (TryInteractWithQuestTarget()) return;

    // indexがstatic_cast<int>(m_fishingPoints.size())未満の範囲を順に処理する。各回で fishing 地点 インデックスを更新する。モードを更新する。
    // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int index = 0; index < static_cast<int>(m_fishingPoints.size()); ++index)
    {
        FishingPoint& point = m_fishingPoints[static_cast<size_t>(index)];

        if (IsNear(m_player.pos, point.pos, kInteractRange) && std::fabs(m_player.depth - point.depth) <= 0.35f)
        {
            m_fishingPointIndex = index;
            m_mode = Mode::FishingConfirm;
            return;
        }
    }

    // pickup 深度を用意する。
    // pickupDepth は pickup 深度を保持し、条件を満たすか判定するために使う。
    const float pickupDepth = m_webTerrainTrial ? m_player.feetWorldY : m_player.depth;
    // pickupHeightTolerance は pickup 高さ Toleranceを保持し、条件を満たすか判定するために使う。
    const float pickupHeightTolerance = m_webTerrainTrial ? 1.2f : 0.35f;

    // フィールドに置かれた旧器が近くにあれば拾う確認へ移ります。
    for (GroundRelic& relic : m_groundRelics)
    {
        // 無効化済みの旧器は無視します。
        if (!relic.active) continue;

        // 近くにある旧器だけ反応します。
        if (IsNear(m_player.pos, relic.pos, kInteractRange) && std::fabs(pickupDepth - relic.depth) <= pickupHeightTolerance)
        {
            // 拾う確認に表示する旧器を設定します。
            m_pendingRelic = relic.item;

            // 拾わず戻す場合の位置を記録します。
            m_pendingRelicPos = relic.pos;
            m_pendingRelicDepth = relic.depth;
            m_pendingRelicMiningIndex = relic.sourceMiningIndex;

            // 一旦地面側を無効化して二重取得を避けます。
            relic.active = false;

            // 旧器確認モードへ移ります。
            m_mode = Mode::RelicPrompt;

            // 1回のF入力で複数の対象を処理しないよう戻ります。
            return;
        }
    }

    // 敵が落とした食料を拾います。
    for (GroundFood& food : m_groundFoods)
    {
        if (!food.active) continue;
        if (IsNear(m_player.pos, food.pos, kInteractRange) && std::fabs(pickupDepth - food.depth) <= pickupHeightTolerance)
        {
            if (GetCurrentWeight() + 1.0f > GetPickupWeightLimit())
            {
                AddMessage(u8"これ以上は重すぎて食料を拾えません。");
                return;
            }

            food.active = false;
            ++m_foodCount;
            AddMessage(u8"食料を1個拾いました。");
            return;
        }
    }

    // 水場 フラグを用意する。
    // waterFlags は GetNearbyWaterFlags から取得した water フラグ。後続処理を続けられるか判定するために使う。
    const std::uint32_t waterFlags = GetNearbyWaterFlags();

    if (waterFlags != NarakuMap::CellAttributeNone)
    {
        if (GetCurrentDepth() == 5)
        {
            AddMessage(u8"第五層の湖水は飲水・採水には利用できません。");
            return;
        }

        m_pendingWaterFlags = waterFlags;
        m_mode = Mode::WaterPrompt;
        return;
    }

    // 最後に採掘ポイントの開始判定を行います。
    for (int i = 0; i < static_cast<int>(m_miningPoints.size()); ++i)
    {
        // 対象採掘ポイントを取得します。
        MiningPoint& point = m_miningPoints[i];

        // 採掘済み、または遠いポイントは無視します。
        if (point.mined || std::fabs(m_player.depth - point.depth) > 0.35f ||
            (m_webTerrainTrial && std::fabs(m_player.feetWorldY-point.webFloorY)>1.2f) ||
            !IsNear(m_player.pos, point.pos, kInteractRange)) continue;

        if (m_webCampaign && !m_webDiveActive)
        {
            ShowCenterNotification(u8"帰還門で潜行準備を開いて出撃してください。");
            return;
        }
        // スタミナが足りない場合は採掘を開始しません。
        if (!CanSpendStamina(m_debugPlayerParams.miningCost))
        {
            // HUDログにスタミナ不足を出します。
            AddMessage(u8"スタミナが足りないため採掘できません。");

            // 近くの採掘対象を見つけたので処理を終えます。
            return;
        }

        // 採掘開始時にスタミナを消費します。
        SpendStamina(m_debugPlayerParams.miningCost);
        m_fullness = std::max(0.0f, m_fullness -
            GetDepthLevelFullnessConsumptionMultiplier() * kSurvivalConsumptionScale);
        m_hydration = std::max(0.0f, m_hydration -
            GetDepthLevelFullnessConsumptionMultiplier() * kSurvivalConsumptionScale);

        // 採掘中のポイント番号を記録します。
        m_miningIndex = i;

        // 装備中のつるはしによる速度倍率を採掘所要時間へ反映します。
        m_miningDuration = kMiningTime / GetMiningSpeedMultiplier();
        m_miningTimer = m_miningDuration;

        // HUDログに採掘開始を出します。
        AddMessage(u8"採掘を開始しました。");

        // 1回のF入力で複数の対象を処理しないよう戻ります。
        return;
    }
}

// 開始 ステップの条件を満たす場合に処理する。
// 短い間隔の連打で通知とログを積み増さない。
void SceneNaraku::ShowWeightActionBlocked(const char* message)
{
    if (m_weightWarningTimer > 0.0f ||
        (m_centerNotificationTimer > 0.0f && m_centerNotification == message)) return;
    m_weightWarningTimer = 0.55f;
    ShowCenterNotification(message);
    AddMessage(message);
}

// 回避ステップの可否を判定し、可能ならスタミナを消費する。
void SceneNaraku::TryStartStep()
{
    if (m_player.attackTimer > 0.0f)
    {
        // attack は FindAttack から取得した 攻撃。後続処理を続けられるか判定するために使う。
        const NarakuCombat::AttackDefinition* attack = NarakuCombat::FindAttack(m_combatCatalog, m_player.activeAttackId);

        if (attack == nullptr || attack->dodgeCancelStartFrame < 0 ||
            m_player.attackFrame < attack->dodgeCancelStartFrame || m_player.attackFrame > attack->dodgeCancelEndFrame)
            return;
        ResetAttackCombo();
    }

    // 着地直後の硬直中はステップさせません。
    if (m_player.landingRecoveryTimer > 0.0f) return;

    // 重量100%以上ではステップ不可です。
    if (GetCurrentWeight() >= GetMaxWeight())
    {
        ShowWeightActionBlocked(u8"重量超過でステップできません。");
        return;
    }

    // スタミナ不足ならステップ不可です。
    if (!CanSpendStamina(m_debugPlayerParams.stepCost)) { AddMessage(u8"スタミナが足りないためステップできません。"); return; }

    // ステップ1回ぶんのスタミナを消費します。
    SpendStamina(m_debugPlayerParams.stepCost);
    m_fullness = std::max(0.0f, m_fullness -
        0.5f * GetDepthLevelFullnessConsumptionMultiplier() * kSurvivalConsumptionScale);
    m_hydration = std::max(0.0f, m_hydration -
        0.5f * GetDepthLevelFullnessConsumptionMultiplier() * kSurvivalConsumptionScale);

    // 無敵時間と後硬直の合計時間を設定します。
    m_player.stepTimer = kStepInvincibleTime + kStepRecoveryTime;
}

// 開始 Jumpの条件を満たす場合に処理する。
void SceneNaraku::TryStartJump()
{
    // 着地直後の硬直中はジャンプさせません。
    if (m_player.landingRecoveryTimer > 0.0f) return;

    // 地上にいない時は二段ジャンプを許可しません。
    if (!m_player.grounded) return;

    // ロープ中はジャンプさせません。
    if (m_player.onRope) return;

    // 重量100%以上ではジャンプ不可です。
    if (GetCurrentWeight() >= GetMaxWeight())
    {
        ShowWeightActionBlocked(u8"重量超過でジャンプできません。");
        return;
    }

    // スタミナ不足ならジャンプ不可です。
    if (!CanSpendStamina(m_debugPlayerParams.jumpCost)) { AddMessage(u8"スタミナが足りないためジャンプできません。"); return; }

    // ジャンプ1回ぶんのスタミナを消費します。
    SpendStamina(m_debugPlayerParams.jumpCost);
    m_fullness = std::max(0.0f, m_fullness -
        0.5f * GetDepthLevelFullnessConsumptionMultiplier() * kSurvivalConsumptionScale);
    m_hydration = std::max(0.0f, m_hydration -
        0.5f * GetDepthLevelFullnessConsumptionMultiplier() * kSurvivalConsumptionScale);

    // 空中状態へ切り替えます。
    m_player.grounded = false;

    // 高さ1m程度を想定した初速を入れます。
    m_player.verticalSpeed = 4.45f;

    // 現在地面の絶対高さを足元基準として記録します。
    m_player.feetWorldY = GetGroundWorldY(
        m_player.pos, m_player.depth, m_player.floorLayerId);
    m_player.peakFeetWorldY = m_player.feetWorldY;

    // push_backを処理する。
    m_jumpEffects.push_back({ m_player.pos, m_player.depth, kJumpEffectDuration });

    // 空中時間を0から測ります。
    m_player.airTime = 0.0f;
}

// 開始 攻撃の条件を満たす場合に処理する。
void SceneNaraku::TryStartAttack()
{
    // 着地直後の硬直中は攻撃させません。
    if (m_player.landingRecoveryTimer > 0.0f) return;

    // 採掘中は攻撃させません。
    if (m_miningIndex >= 0) return;

    // 攻撃 Facingを用意する。
    // attackFacing は Normalize から取得した 攻撃 Facing。後続処理を続けられるか判定するために使う。
    Vec2 attackFacing = Normalize(m_player.facing);

    if (Dot(attackFacing, attackFacing) <= 0.0001f) attackFacing = { 0.0f, 1.0f };

    // 攻撃中の入力は一回だけ保存し、現在段の終了直後に次段として開始します。
    if (m_player.attackTimer > 0.0f)
    {
        // attack は FindAttack から取得した 攻撃。後続処理を続けられるか判定するために使う。
        const NarakuCombat::AttackDefinition* attack = NarakuCombat::FindAttack(m_combatCatalog, m_player.activeAttackId);

        if (attack != nullptr && m_player.attackConnected &&
            m_player.attackFrame >= attack->comboInputStartFrame &&
            m_player.attackFrame <= attack->comboInputEndFrame && !m_player.attackInputBuffered)
        {
            m_player.attackInputBuffered = true;
            m_player.bufferedAttackFacing = attackFacing;
        }

        return;
    }

    // 条件 (m_player.attackComboWindowTimer <= 0.0f) を確認する。
    if (m_player.attackComboWindowTimer <= 0.0f)
    {
        m_player.nextAttackStep = 0;
    }

    StartAttackStep(attackFacing);
}

// 攻撃 ステップを開始する。
bool SceneNaraku::StartAttackStep(const Vec2& requestedFacing)
{
    if (m_player.landingRecoveryTimer > 0.0f || m_player.knockbackTimer > 0.0f || m_player.attackTimer > 0.0f || m_miningIndex >= 0)
        return false;

    // * ids[]を用意する。
    // ids は idsを保持し、FindAttack に渡すときに使う。
    static const char* ids[] = {"player.pickaxe.1", "player.pickaxe.2", "player.pickaxe.3"};
    // requestedStep は requested ステップを保持し、配列や一覧の参照位置を指定する。
    const int requestedStep = std::max(0, std::min(2, m_player.nextAttackStep));
    // attack は FindAttack から取得した 攻撃。後続処理を続けられるか判定するために使う。
    const NarakuCombat::AttackDefinition* attack = NarakuCombat::FindAttack(m_combatCatalog, ids[requestedStep]);

    if (attack == nullptr || attack->framesPerSecond <= 0 || attack->totalFrames <= 0)
    {
        AddMessage(std::string(u8"攻撃データが無効なため攻撃できません: ") + ids[requestedStep]);
        return false;
    }

    // staminaCost は スタミナ Costを保持し、条件を満たすか判定するために使う。
    const float staminaCost = attack->staminaCost > 0.0f ? attack->staminaCost : m_debugPlayerParams.attackCost;

    if (!CanSpendStamina(staminaCost))
    {
        AddMessage(u8"スタミナが足りないため攻撃できません。");
        return false;
    }

    // 攻撃1回ぶんのスタミナを消費します。
    SpendStamina(staminaCost);
    m_fullness = std::max(0.0f, m_fullness -
        0.75f * GetDepthLevelFullnessConsumptionMultiplier() * kSurvivalConsumptionScale);
    m_hydration = std::max(0.0f, m_hydration -
        0.75f * GetDepthLevelFullnessConsumptionMultiplier() * kSurvivalConsumptionScale);

    // 攻撃 Relic Triggeredを更新する。
    m_attackRelicTriggered = false;
    // relicIndex は relic インデックスを保持し、配列や一覧の参照位置を指定する。
    int relicIndex = -1;
    // fewestUses は fewestUsesを保持し、条件を満たすか判定するために使う。
    int fewestUses = std::numeric_limits<int>::max();

    // iがstatic_cast<int>(m_inventory.size())未満の範囲を順に処理する。各回で relic インデックスを更新する。fewestUsesを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int i = 0; i < static_cast<int>(m_inventory.size()); ++i)
    {
        const RelicItem& item = m_inventory[i];

        if (item.type != RelicType::Offensive || item.broken || item.remainingUses <= 0) continue;
        if (item.remainingUses < fewestUses)
        {
            relicIndex = i;
            fewestUses = item.remainingUses;
        }
    }

    // relicStaminaCost は relic スタミナ Costを保持し、条件を満たすか判定するために使う。
    const float relicStaminaCost = GetMaxStamina() * 0.10f;

    if (relicIndex >= 0 && CanSpendStamina(relicStaminaCost, false))
    {
        SpendStamina(relicStaminaCost, false);
        RelicItem& item = m_inventory[relicIndex];
        --item.remainingUses;

        if (item.remainingUses <= 0)
        {
            item.remainingUses = 0;
            item.broken = true;
            item.value = 5;
        }

        m_attackRelicTriggered = true;
    }

    // 攻撃 Facingを用意する。
    // attackFacing は Normalize から取得した 攻撃 Facing。後続処理を続けられるか判定するために使う。
    Vec2 attackFacing = Normalize(requestedFacing);

    if (Dot(attackFacing, attackFacing) <= 0.0001f) attackFacing = { 0.0f, 1.0f };
    m_player.attackFacing = attackFacing;
    m_player.activeAttackStep = requestedStep;
    m_player.activeAttackId = attack->id;
    m_player.attackFrame = 0.0f;
    m_player.attackConnected = false;
    m_player.nextAttackStep = attack->nextAttackId == "player.pickaxe.2" ? 1 :
        (attack->nextAttackId == "player.pickaxe.3" ? 2 : 0);
    m_player.attackComboWindowTimer = 0.0f;
    m_player.attackInputBuffered = false;
    m_player.attackTimer = static_cast<float>(NarakuCombat::PhaseFrames(*attack)) / attack->framesPerSecond;
    m_player.visualAttackId = attack->id; m_player.visualAttackFrame = 0;
    m_player.retainedHurtbox = NarakuCombat::EvaluateFrame(*attack, 0).hurtbox; m_player.hasRetainedHurtbox = true;
    GetCombatVisual(*attack);

    // 敵一覧の要素数分を順に処理する。各回で enemy.hitByPlayerAttackを更新する。enemy.hitByRelicAttackを更新する。
    for (EnemyState& enemy : m_enemies)
    {
        enemy.hitByPlayerAttack = false;
        enemy.hitByRelicAttack = false;
    }

    return true;
}

// Unknown Weapon 攻撃の状態を進める。
void SceneNaraku::UpdateUnknownWeaponAttack(float dt)
{
    if (!IsActionAttackPress())
    {
        m_unknownWeaponChargeTimer = 0.0f;
        m_unknownWeaponFiredThisHold = false;
        return;
    }

    if (m_unknownWeaponFiredThisHold || m_unknownWeaponCooldownTimer > 0.0f ||
        m_player.attackTimer > 0.0f || m_miningIndex >= 0 || m_player.landingRecoveryTimer > 0.0f)
    {
        return;
    }

    m_unknownWeaponChargeTimer += dt;

    if (m_unknownWeaponChargeTimer < kUnknownWeaponChargeDuration) return;
    m_unknownWeaponFiredThisHold = true;
    m_unknownWeaponChargeTimer = 0.0f;

    if (GetLastActiveDevice() == ActiveInputDevice::KeyboardMouse)
    {
        UpdateAimDirectionFromMouse();
    }

    FireUnknownWeapon();
}

// Messageを加える。SpendStaminaを処理する。
void SceneNaraku::FireUnknownWeapon()
{
    // staminaCost は スタミナ Costを保持し、条件を満たすか判定するために使う。
    const float staminaCost = m_debugPlayerParams.attackCost * 2.0f;

    if (!CanSpendStamina(staminaCost))
    {
        AddMessage(u8"スタミナが足りないため未知の武器を発射できません。");
        return;
    }

    SpendStamina(staminaCost);
    m_fullness = std::max(0.0f, m_fullness -
        0.75f * GetDepthLevelFullnessConsumptionMultiplier() * kSurvivalConsumptionScale);
    m_hydration = std::max(0.0f, m_hydration -
        0.75f * GetDepthLevelFullnessConsumptionMultiplier() * kSurvivalConsumptionScale);
    m_player.attackTimer = m_debugPlayerParams.attackStartup +
        m_debugPlayerParams.attackActive + m_debugPlayerParams.attackRecovery;
    m_attackRelicTriggered = false;
    m_unknownWeaponCooldownTimer = kUnknownWeaponCooldownDuration;

    // defeatedを用意する。
    // defeated は defeatedを保持し、AddMessage に渡すときに使う。
    int defeated = 0;

    // 敵一覧の要素数分を順に処理する。各回で 敵 Damageを反映する。enemy.aliveを更新する。
    for (EnemyState& enemy : m_enemies)
    {
        if (!enemy.alive || std::fabs(enemy.depth - m_player.depth) > 0.35f) continue;
        // relative は Sub から取得した relative。Dot に渡すときに使う。
        const Vec2 relative = Sub(enemy.pos, m_player.pos);
        // forward は Dot から取得した forward。後続処理を続けられるか判定するために使う。
        const float forward = Dot(relative, m_player.facing);
        // side は fabs から取得した side。後続処理を続けられるか判定するために使う。
        const float side = std::fabs(relative.x * m_player.facing.y - relative.y * m_player.facing.x);

        if (forward <= 0.0f || side > kUnknownWeaponHalfWidth ||
            !IsInWebTerrainRange(enemy.pos.x, enemy.feetWorldY, enemy.pos.y) ||
            (m_webTerrainTrial && std::fabs(enemy.feetWorldY - m_player.feetWorldY) > 1.6f)) continue;
        ApplyEnemyDamage(enemy, enemy.hp);
        enemy.alive = false;
        const DepthRules& rules = GetRulesForDepth(GetCurrentDepth());
        enemy.respawnTimer = kEnemyRespawnTime * rules.enemyRespawn;
        m_attackHitEffects.push_back({ enemy.pos, enemy.depth, kAttackHitEffectDuration });

        // dropがrules.enemyDropRolls未満の範囲を順に処理する。各回で push_backを処理する。
        for (int drop = 0; drop < rules.enemyDropRolls; ++drop)
            m_groundFoods.push_back({ enemy.pos, m_webTerrainTrial ? enemy.feetWorldY : enemy.depth, true });
        AwardEnemyDefeat(enemy);
        ++defeated;
    }

    AddMessage(defeated > 0
        ? u8"未知の武器が前方の敵を貫きました。"
        : u8"未知の武器を発射しました。");
}

// applyMentalAndVisionを処理する。m_player.hpを更新する。
void SceneNaraku::TriggerUpperLoad()
{
    // depth は GetCurrentDepth から取得した 深度。後続処理を続けられるか判定するために使う。
    const int depth = GetCurrentDepth();
    // applyMentalAndVision は apply 精神力 And Visionを保持し、関連する処理で状態や値を参照するために使う。
    const auto applyMentalAndVision = [this](float mentalLoss, float visionOcclusion)
    {
        if (mentalLoss > 0.0f)
        {
            ApplyMentalDamage(mentalLoss / kUpperLoadLimit, DeathCause::UpperLoad, u8"上昇負荷で精神力が0になりました。");
        }

        m_upperLoadVisionTimer += mentalLoss / kUpperLoadLimit;
        m_upperLoadVisionOcclusion = std::min(1.0f,
            m_upperLoadVisionOcclusion + visionOcclusion / kUpperLoadLimit);

        // 条件 (mentalLoss <= 0.0f) を確認する。
        if (mentalLoss <= 0.0f)
        {
            AddMessage(u8"上昇負荷が発症しましたが、影響を受けませんでした。");
            return;
        }

        // messageを用意する。
        // message は messageを保持し、AddMessage に渡すときに使う。
        std::ostringstream message;
        message << u8"上昇負荷が発症しました。精神力-"
            << std::fixed << std::setprecision(2) << mentalLoss / kUpperLoadLimit << u8"。";
        AddMessage(message.str());
    };

    // 試作では深度別の基準値を防具で軽減する。通常潜行は従来のレベル補間を使う。
    const float exposure = m_webTerrainTrial ? 1.0f - GetWebTerrainProtection() : 1.0f;

    // 発症した深度で効果を切り替える。第一層から第三層は精神力と視界、第四層は割合ダメージ、第五層は盲目と移動時の負荷を扱う。
    switch (depth)
    {
    case 1:
        applyMentalAndVision(
            (m_webTerrainTrial ? 5.0f * exposure : GetLevelInterpolatedValue(kUpperLoadFirstMentalLoss, m_level)),
            (m_webTerrainTrial ? 0.25f * exposure : GetLevelInterpolatedValue(kUpperLoadFirstVisionOcclusion, m_level)));
        break;
    case 2:
        applyMentalAndVision(
            (m_webTerrainTrial ? 18.0f * exposure : GetLevelInterpolatedValue(kUpperLoadSecondMentalLoss, m_level)),
            (m_webTerrainTrial ? 0.50f * exposure : GetLevelInterpolatedValue(kUpperLoadSecondVisionOcclusion, m_level)));
        break;
    case 3:
        applyMentalAndVision(
            (m_webTerrainTrial ? 27.0f * exposure : GetLevelInterpolatedValue(kUpperLoadSecondMentalLoss, m_level) * 1.5f),
            (m_webTerrainTrial ? 0.60f * exposure : GetLevelInterpolatedValue(kUpperLoadSecondVisionOcclusion, m_level)));
        break;
    case 4:
    {
        // damageRatio は GetLevelInterpolatedValue から取得した ダメージ 比率。後続の計算や参照に使う。
        const float damageRatio = (m_webTerrainTrial ? 0.30f * exposure : GetLevelInterpolatedValue(kUpperLoadFourthDamageRatios, m_level));
        // damage は ダメージを保持し、条件を満たすか判定するために使う。
        const float damage = GetMaxHp() * damageRatio / kUpperLoadLimit;

        if (m_player.hp - damage <= 0.0f && TryConsumeSurvivalRelic(true, false))
        {
            return;
        }

        // hpBeforeDamage は HP 変更前 ダメージを保持し、AddDamageNumber に渡すときに使う。
        const float hpBeforeDamage = m_player.hp;
        m_player.hp = std::max(0.0f, m_player.hp - damage);
        AddDamageNumber(
            m_player.pos,
            m_player.depth,
            1.45f + GetPlayerAirborneOffset(),
            hpBeforeDamage - m_player.hp,
            true);
        if (m_player.hp <= 0.0f)
        {
            StartDeath(u8"上昇負荷で体力が0になりました。", DeathCause::UpperLoad);
            return;
        }

        AddMessage(u8"上昇負荷が発症し、最大HP割合ダメージを受けました。");
        break;
    }

    case 5:
    {
        // wasActive は was 有効のフラグ。条件分岐の切り替えに使う。
        const bool wasActive = m_upperLoadFifthTimer > 0.0f;
        m_upperLoadFifthTimer += GetFifthUpperLoadDuration() / kUpperLoadLimit;
        m_upperLoadFifthDamageRatio = (m_webTerrainTrial ? 0.55f * exposure : GetLevelInterpolatedValue(kUpperLoadFifthDamageRatios, m_level));

        if (!wasActive) m_upperLoadFifthDamageCooldown = 0.0f;
        AddMessage(u8"上昇負荷が発症し、盲目と移動負荷が発生しました。");
        break;
    }

    default:
        break;
    }
}

// 第五層の盲目時間は発症と画面の暗転率で同じ基準を使う。
float SceneNaraku::GetFifthUpperLoadDuration() const
{
    return m_webTerrainTrial ? 10.0f * (1.0f - GetWebTerrainProtection())
        : GetLevelInterpolatedValue(kUpperLoadFifthDurations, m_level);
}

// Upper_Load_Effectsの状態を進める。
void SceneNaraku::UpdateUpperLoadEffects(float dt)
{
    if (m_upperLoadVisionTimer > 0.0f)
    {
        if (m_upperLoadRecovering)
            m_upperLoadVisionTimer = std::max(0.0f, m_upperLoadVisionTimer - dt);
        if (m_upperLoadVisionTimer <= 0.0f) m_upperLoadVisionOcclusion = 0.0f;
    }

    // 条件 (m_upperLoadFifthTimer <= 0.0f) を確認する。
    if (m_upperLoadFifthTimer <= 0.0f) return;

    // m_upperLoadFifthDamageCooldownを更新する。
    m_upperLoadFifthDamageCooldown = std::max(0.0f, m_upperLoadFifthDamageCooldown - dt);
    // moveX は 移動 X座標を保持し、GetActionMoveVector に渡すときに使う。 moveY は 移動 Y座標を保持し、GetActionMoveVector に渡すときに使う。
    float moveX = 0.0f, moveY = 0.0f;
    GetActionMoveVector(moveX, moveY);
    // movementInput は movement 入力のフラグ。条件分岐の切り替えに使う。
    const bool movementInput = moveX != 0.0f || moveY != 0.0f;

    if (movementInput && m_upperLoadFifthDamageCooldown <= 0.0f)
    {
        // damage は ダメージを保持し、条件を満たすか判定するために使う。
        const float damage = GetMaxHp() * m_upperLoadFifthDamageRatio * (m_player.upperLoad / kUpperLoadLimit);

        if (!(m_player.hp - damage <= 0.0f && TryConsumeSurvivalRelic(true, false)))
        {
            // hpBeforeDamage は HP 変更前 ダメージを保持し、AddDamageNumber に渡すときに使う。
            const float hpBeforeDamage = m_player.hp;
            m_player.hp = std::max(0.0f, m_player.hp - damage);
            AddDamageNumber(
                m_player.pos,
                m_player.depth,
                1.45f + GetPlayerAirborneOffset(),
                hpBeforeDamage - m_player.hp,
                true);
            if (m_player.hp <= 0.0f)
            {
                StartDeath(u8"上昇負荷の移動ダメージで体力が0になりました。", DeathCause::UpperLoad);
                return;
            }
        }

        m_upperLoadFifthDamageCooldown = kUpperLoadFifthDamageInterval;
    }

    // 条件 (m_upperLoadRecovering) を確認する。
    if (m_upperLoadRecovering)
        m_upperLoadFifthTimer = std::max(0.0f, m_upperLoadFifthTimer - dt);
    if (m_upperLoadFifthTimer <= 0.0f)
    {
        m_upperLoadFifthDamageRatio = 0.0f;
        m_upperLoadFifthDamageCooldown = 0.0f;
    }
}

// Hungerの状態を進める。
void SceneNaraku::UpdateHunger(float dt)
{
    // depth は GetCurrentDepth から取得した 深度。GetRulesForDepth に渡すときに使う。
    const int depth = GetCurrentDepth();
    // perMinute は perMinuteを作業値として保持し、処理中に更新する。
    float perMinute = 0.5f;

    if (m_miningIndex >= 0 || m_player.stepTimer > 0.0f) perMinute = 0.0f;
    else if (m_lastFrameRopeMoving) perMinute = 2.0f;
    else if (m_player.grounded && m_player.landingRecoveryTimer <= 0.0f && m_player.knockbackTimer <= 0.0f &&
        m_lastFrameMovementDistance > 0.001f) perMinute = m_lastFrameRunning ? 1.5f : 1.0f;
    if (m_rationFullnessWardTimer <= 0.0f)
    {
        m_fullness = std::max(0.0f,
            m_fullness - perMinute / 60.0f * GetDepthLevelFullnessConsumptionMultiplier() *
            kSurvivalConsumptionScale * dt);
    }

    m_player.stamina = std::min(m_player.stamina, GetMaxStamina());

    // 条件 (m_player.knockbackTimer <= 0.0f && m_lastFrameMovementDistance > 0.0f) を確認する。
    if (!m_webTerrainTrial && m_player.knockbackTimer <= 0.0f && m_lastFrameMovementDistance > 0.0f)
    {
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const std::size_t index = static_cast<std::size_t>(depth - 1);
        // before は 変更前を保持し、floor に渡すときに使う。
        const float before = m_movementExpByDepth[index];
        const float cap = static_cast<float>(GetRulesForDepth(depth).movementExpCap);
        m_movementExpByDepth[index] = std::min(cap, before + m_lastFrameMovementDistance * GetDepthMovementExpMultiplier(depth));
        // gained は gainedを保持し、条件を満たすか判定するために使う。
        const int gained = static_cast<int>(std::floor(m_movementExpByDepth[index])) - static_cast<int>(std::floor(before));

        if (gained > 0) AwardExp(gained);
    }

    // 条件 (m_fullness <= 0.0f && m_mode == Mode::Explore) を確認する。
    if (m_fullness <= 0.0f && m_mode == Mode::Explore)
    {
        StartDeath(u8"餓死しました。", DeathCause::Starvation);
    }
}

// Hydrationの状態を進める。
void SceneNaraku::UpdateHydration(float dt)
{
    // perMinute は perMinuteを作業値として保持し、処理中に更新する。
    float perMinute = 0.5f;

    if (m_miningIndex >= 0 || m_player.stepTimer > 0.0f) perMinute = 0.0f;
    else if (m_lastFrameRopeMoving) perMinute = 2.0f;
    else if (m_player.grounded && m_player.landingRecoveryTimer <= 0.0f && m_player.knockbackTimer <= 0.0f &&
        m_lastFrameMovementDistance > 0.001f) perMinute = m_lastFrameRunning ? 1.5f : 1.0f;
    const float rationPenalty = m_rationHydrationPenaltyTimer > 0.0f
        ? kRationHydrationPenaltyMultiplier : 1.0f;
    m_hydration = std::max(0.0f, m_hydration -
        perMinute / 60.0f * GetDepthLevelFullnessConsumptionMultiplier() *
        kSurvivalConsumptionScale * rationPenalty * dt);

    // 条件 (m_hydration <= 0.0f) を確認する。
    if (m_hydration <= 0.0f)
    {
        if (!m_hydrationWasZero)
        {
            m_hydrationWasZero = true;
            m_dehydrationZeroTimer = m_dehydrationVisionStrength > 0.0f
                ? kDehydrationDelay + m_dehydrationVisionStrength * kDehydrationTransitionDuration
                : 0.0f;
        }

        m_dehydrationZeroTimer += dt;
        // progress は 進捗を保持し、関連する処理で状態や値を参照するために使う。
        const float progress = std::max(0.0f, std::min(1.0f,
            (m_dehydrationZeroTimer - kDehydrationDelay) / kDehydrationTransitionDuration));
        m_dehydrationVisionStrength = std::max(m_dehydrationVisionStrength, progress);
    }
    else
    {
        m_hydrationWasZero = false;
        m_dehydrationZeroTimer = 0.0f;
        m_dehydrationVisionStrength = std::max(0.0f,
            m_dehydrationVisionStrength - dt / kDehydrationTransitionDuration);
    }
}

// Cookingの状態を進める。
void SceneNaraku::UpdateCooking(float dt)
{
    if (m_cookingTarget == CookingTarget::None) return;

    // interruptedを用意する。
    // interrupted は interruptedのフラグ。条件分岐の切り替えに使う。
    const bool interrupted = m_lastFrameMovementDistance > 0.001f ||
        m_player.attackTimer > 0.0f || m_player.stepTimer > 0.0f ||
        m_player.knockbackTimer > 0.0f || m_player.onRope || !m_player.grounded ||
        m_player.hp < m_cookingPreviousHp;
    if (interrupted)
    {
        CancelCooking(u8"行動または被弾により調理を中断しました。料理セットの使用回数は戻りません。");
        return;
    }

    // cooking Previous HPを更新する。
    m_cookingPreviousHp = m_player.hp;
    m_cookingTimer = std::max(0.0f, m_cookingTimer - dt);

    if (m_cookingTimer > 0.0f) return;

    // 条件 (m_cookingTarget == CookingTarget::BoilBottle && m_cookingBottleIndex >= 0 && m_co など を確認する。
    if (m_cookingTarget == CookingTarget::BoilBottle &&
        m_cookingBottleIndex >= 0 && m_cookingBottleIndex < static_cast<int>(m_waterBottles.size()))
    {
        WaterBottle& bottle = m_waterBottles[static_cast<std::size_t>(m_cookingBottleIndex)];

        if (bottle.quality == WaterQuality::Unboiled && bottle.amount > 0.0f)
        {
            bottle.quality = WaterQuality::Boiled;
            bottle.foodPoisoningChance = 0.0f;
            AddMessage(u8"水筒の水を煮沸しました。");
        }
    }
    else if (m_cookingTarget == CookingTarget::HeatFood && m_foodCount > 0)
    {
        --m_foodCount;
        ++m_heatedFoodCount;
        AddMessage(u8"携帯食料を加熱しました。");
    }
    else if (m_cookingTarget == CookingTarget::CookFish && m_rawFishCount > 0)
    {
        --m_rawFishCount;
        ++m_cookedFishCount;
        AddMessage(u8"見たことない魚を調理しました。");
    }
    else if (m_cookingTarget == CookingTarget::CookSizedFish && m_cookingFishSize >= 0 && m_cookingFishSize < 3 &&
        m_rawSizedFish[static_cast<size_t>(m_cookingFishSize)] > 0)
    {
        --m_rawSizedFish[static_cast<size_t>(m_cookingFishSize)];
        ++m_cookedSizedFish[static_cast<size_t>(m_cookingFishSize)];
        AddMessage(u8"魚を調理しました。");
    }

    m_cookingTarget = CookingTarget::None;
    m_cookingFishSize = -1;
    m_cookingBottleIndex = -1;
}

// Mental_Abilitiesの状態を進める。
void SceneNaraku::UpdateMentalAbilities(float dt)
{
    if (m_webTerrainTrial) return;
    m_upperLoadWardTimer = std::max(0.0f, m_upperLoadWardTimer - dt);
    m_miningSenseTimer = std::max(0.0f, m_miningSenseTimer - dt);

    if (m_miningSenseTimer <= 0.0f)
    {
        // 採掘 Pointsの要素数分を順に処理する。各回で point.sensedを更新する。
        for (MiningPoint& point : m_miningPoints) point.sensed = false;
        // m_areasの要素数分を順に処理する。各回で point.sensedを更新する。
        for (AreaState& area : m_areas)
            // area.miningPointsの要素数分を順に処理する。各回で point.sensedを更新する。
            for (MiningPoint& point : area.miningPoints) point.sensed = false;
    }

    // pressedを用意する。
    // pressed は pressedのフラグ。条件分岐の切り替えに使う。
    const bool pressed = IsActionSkillPress();

    if (pressed)
    {
        m_qHoldTime += dt;

        if (!m_qLongTriggered && m_qHoldTime >= kQHoldThreshold)
        {
            m_qLongTriggered = true;
            ActivateUpperLoadWard();
        }
    }
    else if (m_qWasPressed)
    {
        if (!m_qLongTriggered) ActivateMiningSense();
        m_qHoldTime = 0.0f;
        m_qLongTriggered = false;
    }

    m_qWasPressed = pressed;
}

// Show 中心 Notificationを処理する。m_player.mentalを更新する。
void SceneNaraku::ActivateMiningSense()
{
    if (m_webTerrainTrial) return;
    if (m_level < 30) { ShowCenterNotification(u8"Lv30で解放されます。"); return; }
    // cost は costを保持し、条件を満たすか判定するために使う。
    const float cost = 15.0f * GetMentalAbilityDepthMultiplier(GetCurrentDepth()) *
        GetDepthLevelMentalConsumptionMultiplier();
    if (m_player.mental < cost) { ShowCenterNotification(u8"精神力が足りない！"); return; }
    m_player.mental -= cost;
    m_miningSenseTimer = kMentalSenseDuration;

    // queueを用意する。
    // queue は queueを保持し、配列や一覧の参照位置を指定する。
    std::vector<int> queue;
    // visited は visitedを保持し、条件を満たすか判定するために使う。
    std::vector<int> visited;

    if (m_currentAreaIndex >= 0) { queue.push_back(m_currentAreaIndex); visited.push_back(m_currentAreaIndex); }
    // 継続条件 cursor < queue.size() && visited.size() < 4 を満たす間繰り返す。各回で push_backを処理する。
    for (std::size_t cursor = 0; cursor < queue.size() && visited.size() < 4; ++cursor)
    {
        const AreaState& area = m_areas[queue[cursor]];

        // area.layerGatesの要素数分を順に処理する。各回で push_backを処理する。
        for (const LayerGateState& gate : area.layerGates)
        {
            // next は 次を保持し、配列や一覧の参照位置を指定する。
            const int next = gate.destinationAreaIndex;

            if (next < 0 || next >= static_cast<int>(m_areas.size()) || m_areas[next].depth != GetCurrentDepth() ||
                std::find(visited.begin(), visited.end(), next) != visited.end()) continue;
            visited.push_back(next);
            queue.push_back(next);

            if (visited.size() >= 4) break;
        }
    }

    // visitedの要素数分を順に処理する。各回で point.sensedを更新する。
    for (int areaIndex : visited)
    {
        if (areaIndex == m_currentAreaIndex) for (MiningPoint& point : m_miningPoints) point.sensed = true;
        else for (MiningPoint& point : m_areas[areaIndex].miningPoints) point.sensed = true;
    }

    ShowCenterNotification(u8"採掘地点を15秒間感知します。");
}

// Show 中心 Notificationを処理する。m_player.mentalを更新する。
void SceneNaraku::ActivateUpperLoadWard()
{
    if (m_webTerrainTrial) return;
    if (m_level < 30) { ShowCenterNotification(u8"Lv30で解放されます。"); return; }
    // depth は GetCurrentDepth から取得した 深度。GetMentalAbilityDepthMultiplier に渡すときに使う。
    const int depth = GetCurrentDepth();
    // cost は costを保持し、条件を満たすか判定するために使う。
    const float cost = 30.0f * GetMentalAbilityDepthMultiplier(depth) *
        GetDepthLevelMentalConsumptionMultiplier();
    if (m_player.mental < cost) { ShowCenterNotification(u8"精神力が足りない！"); return; }
    m_player.mental -= cost;
    m_upperLoadWardTimer = static_cast<float>(1 + (std::min(m_level, 100) - 30) / 10);
    ShowCenterNotification(u8"遺物を鎮め、一定時間の上昇負荷を防ぎます。");
}

// Prevent_Upper_Loadの条件を満たす場合に処理する。
bool SceneNaraku::TryPreventUpperLoad()
{
    if (m_webTerrainTrial) return false;
    if (GetCurrentDepth() >= 6 && TryConsumeFatalUpperLoadCartridge()) return true;
    if (m_upperLoadWardTimer <= 0.0f) return false;
    AddMessage(u8"安定化の力が上昇負荷を防ぎました。");
    return true;
}

// Consume_Fatal_Upper_Load_Cartridgeの条件を満たす場合に処理する。
bool SceneNaraku::TryConsumeFatalUpperLoadCartridge()
{
    if (!HasUnknownArmorSetEffect() || m_cartridgeCount <= 0) return false;
    --m_cartridgeCount;
    AddMessage(u8"カートリッジが致命的な上昇負荷を防ぎ、精神力への影響も遮断しました。");
    return true;
}

// Exploration_Discoveryの状態を進める。
void SceneNaraku::UpdateExplorationDiscovery()
{
    if (m_currentAreaIndex < 0 || m_currentAreaIndex >= static_cast<int>(m_areas.size())) return;
    AreaState& area = m_areas[m_currentAreaIndex];
    // enemySeen は 敵 Seenを作業値として保持し、処理中に更新する。
    int enemySeen = 0;

    // 敵一覧の要素数分を順に処理する。各回で enemy.discoveredを更新する。依頼 Discovery 進行状況の状態を進める。
    for (EnemyState& enemy : m_enemies)
    {
        if (!enemy.discovered && Distance(enemy.pos, m_player.pos) <= kDiscoveryRange)
        {
            enemy.discovered = true;
            UpdateQuestDiscoveryProgress(true, false, GetCurrentDepth());
        }

        if (enemy.discovered) ++enemySeen;
    }

    // miningSeen は miningSeenを作業値として保持し、処理中に更新する。
    int miningSeen = 0;

    // 採掘 Pointsの要素数分を順に処理する。各回で point.discoveredを更新する。依頼 Discovery 進行状況の状態を進める。
    for (MiningPoint& point : m_miningPoints)
    {
        if (!point.discovered && Distance(point.pos, m_player.pos) <= kDiscoveryRange)
        {
            point.discovered = true;
            UpdateQuestDiscoveryProgress(false, true, GetCurrentDepth());
        }

        if (point.discovered) ++miningSeen;
    }

    area.discoveredEnemyCount = enemySeen;
    area.discoveredMiningCount = miningSeen;
    UpdateImportantQuestExploration();

    // totalCellsを用意する。
    // totalCells は totalCellsを保持し、条件を満たすか判定するために使う。
    std::size_t totalCells = 0;

    // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で totalCellsを更新する。
    for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
        totalCells += static_cast<std::size_t>(std::max(0, layer.gridWidth - 1) * std::max(0, layer.gridHeight - 1));
    if (area.discoveredCells.size() != totalCells) area.discoveredCells.assign(totalCells, 0);
    if (area.discoveredCliffs.size() != totalCells) area.discoveredCliffs.assign(totalCells, 0);
    // offset は オフセットを作業値として保持し、処理中に更新する。
    std::size_t offset = 0;
    // validCells は 有効 Cellsを保持し、条件を満たすか判定するために使う。
    int validCells = 0;
    // discoveredValid は discovered 有効を作業値として保持し、処理中に更新する。
    int discoveredValid = 0;
    // totalCliffs は totalCliffsを作業値として保持し、処理中に更新する。
    int totalCliffs = 0;
    // discoveredCliffs は discoveredCliffsを保持し、条件を満たすか判定するために使う。
    int discoveredCliffs = 0;

    // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で area.discoveredCells[index]を更新する。area.discoveredCliffs[index]を更新する。
    for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
    {
        // cellWidth は セル 幅を保持し、関連する処理で状態や値を参照するために使う。
        const int cellWidth = std::max(0, layer.gridWidth - 1);
        // cellHeight は セル 高さを保持し、関連する処理で状態や値を参照するために使う。
        const int cellHeight = std::max(0, layer.gridHeight - 1);
        // playerCellX は プレイヤー セル X座標を保持し、条件を満たすか判定するために使う。 playerCellZ は プレイヤー セル Z座標を保持し、条件を満たすか判定するために使う。
        int playerCellX = -1, playerCellZ = -1;
        // fracX は frac X座標を保持し、TryGetLayerCellAt に渡すときに使う。 fracZ は frac Z座標を保持し、TryGetLayerCellAt に渡すときに使う。
        float fracX = 0.0f, fracZ = 0.0f;
        // onLayer は on レイヤーのフラグ。条件分岐の切り替えに使う。
        const bool onLayer = std::fabs(layer.layerDepth - m_player.depth) <= 0.35f &&
            TryGetLayerCellAt(layer, m_player.pos, playerCellX, playerCellZ, fracX, fracZ);
        // zがcellHeight未満の範囲を順に処理する。各回で area.discoveredCells[index]を更新する。area.discoveredCliffs[index]を更新する。
        // z は Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int z = 0; z < cellHeight; ++z)
        {
            // xがcellWidth未満の範囲を順に処理する。各回で area.discoveredCells[index]を更新する。area.discoveredCliffs[index]を更新する。
            // x は X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int x = 0; x < cellWidth; ++x)
            {
                // index は インデックスを保持し、配列や一覧の参照位置を指定する。
                const std::size_t index = offset + static_cast<std::size_t>(z * cellWidth + x);
                // flags は GetCellAttributeFlags から取得した フラグ。後続処理を続けられるか判定するために使う。
                const std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, x, z);

                if ((flags & NarakuMap::CellAttributeRemoved) != 0u) continue;
                ++validCells;

                if (onLayer && x == playerCellX && z == playerCellZ) area.discoveredCells[index] = 1;
                if (area.discoveredCells[index] != 0) ++discoveredValid;
                if ((flags & NarakuMap::CellAttributeCliffEdge) != 0u)
                {
                    ++totalCliffs;
                    // width は 幅を保持し、関連する処理で状態や値を参照するために使う。
                    const float width = static_cast<float>(cellWidth) * layer.cellSize;
                    // height は 高さを保持し、関連する処理で状態や値を参照するために使う。
                    const float height = static_cast<float>(cellHeight) * layer.cellSize;
                    // center は 中心を保持し、条件を満たすか判定するために使う。
                    const Vec2 center = {
                        layer.center.x - width * 0.5f + (static_cast<float>(x) + 0.5f) * layer.cellSize,
                        layer.center.z - height * 0.5f + (static_cast<float>(z) + 0.5f) * layer.cellSize };
                    if (std::fabs(layer.layerDepth - m_player.depth) <= 0.35f && Distance(center, m_player.pos) <= kDiscoveryRange)
                        area.discoveredCliffs[index] = 1;
                    if (area.discoveredCliffs[index] != 0) ++discoveredCliffs;
                }
            }
        }

        offset += static_cast<std::size_t>(cellWidth * cellHeight);
    }

    area.totalCliffCount = totalCliffs;
    area.discoveredCliffCount = discoveredCliffs;

    if (validCells > 0)
    {
        // ratio は 比率を保持し、条件を満たすか判定するために使う。
        const float ratio = static_cast<float>(discoveredValid) / static_cast<float>(validCells);

        // thresholdが4未満の範囲を順に処理する。各回で area.cellExpThresholds[threshold]を更新する。AwardExpを処理する。
        for (int threshold = 0; threshold < 4; ++threshold)
        {
            if (!area.cellExpThresholds[threshold] && ratio >= 0.25f * static_cast<float>(threshold + 1))
            {
                area.cellExpThresholds[threshold] = true;
                AwardExp(static_cast<int>(std::round(20.0f * GetDepthExpMultiplier(GetCurrentDepth()))));
            }
        }
    }
}

// 敵を作成する。
SceneNaraku::EnemyState SceneNaraku::CreateEnemy(EnemyType type, int depth, const Vec2& position) const
{
    const DepthRules& rules = GetRulesForDepth(depth);
    // enemy は 敵を保持し、処理結果として呼び出し元へ返す。
    EnemyState enemy;
    enemy.type = type;
    enemy.pos = position;
    enemy.spawnPos = position;
    enemy.territoryCenter = position;
    enemy.depth = m_startDepth;

    // 床 Regionsの要素数分を順に処理する。各回で enemy.depthを更新する。
    for (const FloorRegion& floor : m_floorRegions)
    {
        if (IsInsideFloor(floor, position)) { enemy.depth = floor.depth; break; }
    }

    enemy.feetWorldY = GetGroundWorldY(enemy.pos, enemy.depth);
    enemy.peakFeetWorldY = enemy.feetWorldY;

    if (type == EnemyType::Charger)
    {
        enemy.maxHp = 30.0f * rules.enemyHp;
        enemy.attackDamage = 10.0f * rules.enemyAttack;
        enemy.searchRange = 8.0f * rules.enemySearch;
        enemy.moveSpeed = kEnemyWalkSpeed * rules.enemyMove;
        enemy.attackInterval = kEnemyAttackInterval * rules.enemyInterval;
    }
    else
    {
        enemy.territoryRank = static_cast<TerritoryRank>(RandomInt(0, 2));
        // rank は rankを保持し、配列や一覧の参照位置を指定する。
        const int rank = static_cast<int>(enemy.territoryRank);
        // minimumAttack は 最小 攻撃を保持し、RandomFloat に渡すときに使う。
        const float minimumAttack[] = { 15.0f, 20.0f, 25.0f };
        // maximumAttack は 最大 攻撃を保持し、RandomFloat に渡すときに使う。
        const float maximumAttack[] = { 20.0f, 25.0f, 30.0f };
        const float search[] = { 3.0f, 4.0f, 5.0f };
        const float divisor[] = { 6.0f, 5.0f, 4.0f };
        // stageSide は ステージ Sideを作業値として保持し、処理中に更新する。
        float stageSide = 24.0f;

        // 床 Regionsの要素数分を順に処理する。各回で ステージ Sideを更新する。
        for (const FloorRegion& floor : m_floorRegions)
        {
            if (!IsInsideFloor(floor, position)) continue;
            stageSide = std::max(4.0f, std::min(floor.halfSize.x * 2.0f, floor.halfSize.y * 2.0f));
            break;
        }

        enemy.maxHp = 120.0f * rules.enemyHp;
        enemy.attackDamage = RandomFloat(minimumAttack[rank], maximumAttack[rank]) * rules.enemyAttack;
        enemy.searchRange = search[rank] * rules.enemySearch;
        enemy.territoryRadius = stageSide / divisor[rank];
        const float level40Growth = (1.0f - std::exp(-0.5f * (39.0f / 99.0f))) / (1.0f - std::exp(-0.5f));
        enemy.moveSpeed = (1.5f * (1.0f + 1.5f * level40Growth) * 0.75f) * rules.enemyMove;
        enemy.attackInterval = 1.0f * rules.enemyInterval;

        // iが3未満の範囲を順に処理する。各回で enemy.patrolPoints[i]を更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int i = 0; i < 3; ++i)
        {
            enemy.patrolPoints[i] = position;

            // attemptが16未満の範囲を順に処理する。各回で enemy.patrolPoints[i]を更新する。
            // attempt は attemptを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int attempt = 0; attempt < 16; ++attempt)
            {
                // angle は 角度を保持し、cos に渡すときに使う。
                const float angle = DirectX::XM_2PI * static_cast<float>(i) / 3.0f + RandomFloat(-0.35f, 0.35f);
                // radius は 半径を保持し、関連する処理で状態や値を参照するために使う。
                const float radius = enemy.territoryRadius * RandomFloat(0.35f, 0.75f);
                // candidate は candidateを保持し、条件を満たすか判定するために使う。
                const Vec2 candidate = {
                    position.x + std::cos(angle) * radius,
                    position.y + std::sin(angle) * radius
                };

                if (!HasFloorAt(candidate, enemy.depth)) continue;
                enemy.patrolPoints[i] = candidate;
                break;
            }
        }
    }

    enemy.hp = enemy.maxHp;
    // enemyAttackId は 敵 攻撃 IDを保持し、FindAttack に渡すときに使う。
    const char* enemyAttackId = type == EnemyType::Territory
        ? "enemy.territory.charge" : "enemy.charger.charge";
    // attack は FindAttack から取得した 攻撃。後続処理を続けられるか判定するために使う。
    const NarakuCombat::AttackDefinition* attack = NarakuCombat::FindAttack(m_combatCatalog, enemyAttackId);

    if (attack != nullptr && attack->framesPerSecond > 0)
    {
        // startupFrames は startupFramesを作業値として保持し、処理中に更新する。
        int startupFrames = 0;

        // attack->phasesの要素数分を順に処理する。各回で startupFramesを更新する。
        for (const auto& phase : attack->phases)
            if (phase.type == NarakuCombat::PhaseType::Startup) startupFrames += phase.frames;
        enemy.telegraphDuration = static_cast<float>(startupFrames) / attack->framesPerSecond;
        enemy.attackInterval = attack->cooldownSeconds * rules.enemyInterval;
    }
    else
    {
        enemy.telegraphDuration = 0.0f;
    }

    enemy.attackCooldown = RandomFloat(0.0f, enemy.attackInterval);
    return enemy;
}

// Territory_Tree_Densityが存在するか判定する。
bool SceneNaraku::HasTerritoryTreeDensity(const Vec2& position) const
{
    // treeCount は tree 件数を保持し、条件を満たすか判定するために使う。
    int treeCount = 0;

    // m_runtimeMap.environmentObjectsの要素数分を順に処理する。
    for (const NarakuMap::EnvironmentObject& object : m_runtimeMap.environmentObjects)
    {
        // resource は find_if から取得した resource。後続処理を続けられるか判定するために使う。
        const auto resource = std::find_if(m_environmentModels.begin(), m_environmentModels.end(),
            [&object](const EnvironmentModelResource& value) { return value.id == object.modelId; });
        if (resource == m_environmentModels.end() || !resource->isTree) continue;
        if (Distance(position, { object.xz.x, object.xz.z }) <= 5.0f && ++treeCount >= 10) return true;
    }

    return false;
}

// 敵 出現 地点を検索する。
SceneNaraku::Vec2 SceneNaraku::FindEnemySpawnPoint(
    float minimumPlayerDistance, bool requireTerritory, bool allowSpawnBlocked, bool* found) const
{
    if (found) *found = false;
    if (m_floorRegions.empty()) return m_startPoint;
    // attemptが96未満の範囲を順に処理する。各回で tooCloseを更新する。*foundを更新する。
    // attempt は attemptを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int attempt = 0; attempt < 96; ++attempt)
    {
        const FloorRegion& floor = m_floorRegions[static_cast<std::size_t>(RandomInt(0, static_cast<int>(m_floorRegions.size()) - 1))];
        // point は 地点を保持し、処理結果として呼び出し元へ返す。
        const Vec2 point = {
            RandomFloat(floor.center.x - floor.halfSize.x * 0.85f, floor.center.x + floor.halfSize.x * 0.85f),
            RandomFloat(floor.center.y - floor.halfSize.y * 0.85f, floor.center.y + floor.halfSize.y * 0.85f) };
        if (!HasFloorAt(point, floor.depth) || Distance(point, m_player.pos) < minimumPlayerDistance) continue;
        // flags は GetCellAttributeFlagsAt から取得した フラグ。後続処理を続けられるか判定するために使う。
        const std::uint32_t flags = GetCellAttributeFlagsAt(point, floor.depth);

        if ((flags & (NarakuMap::CellAttributeBlocked | NarakuMap::CellAttributeRemoved |
            NarakuMap::CellAttributeWaterLake)) != 0u) continue;
        if (!allowSpawnBlocked && (flags & NarakuMap::CellAttributeEnemySpawnBlocked) != 0u) continue;
        if (IntersectsEnvironmentCollider(point, GetGroundWorldY(point, floor.depth), 0.3f, 1.0f)) continue;
        // tooClose は tooCloseのフラグ。条件分岐の切り替えに使う。
        bool tooClose = false;

        // 敵一覧の要素数分を順に処理する。各回で tooCloseを更新する。
        for (const EnemyState& enemy : m_enemies)
        {
            if (Distance(point, enemy.pos) < 2.0f) { tooClose = true; break; }
        }

        if (tooClose) continue;
        if (requireTerritory && !HasTerritoryTreeDensity(point)) continue;
        if (found) *found = true;
        return point;
    }

    return m_startPoint;
}

// clearを処理する。push_backを処理する。
void SceneNaraku::SpawnEnemiesForCurrentArea()
{
    m_enemies.clear();
    // depth は GetCurrentDepth から取得した 深度。GetRulesForDepth に渡すときに使う。
    const int depth = GetCurrentDepth();
    const DepthRules& rules = GetRulesForDepth(depth);
    // chargerCount は RandomInt から取得した charger 件数。後続処理を続けられるか判定するために使う。
    int chargerCount = RandomInt(rules.chargerMin, rules.chargerMax);
    // territoryCount は RandomInt から取得した territory 件数。後続の計算や参照に使う。
    const int territoryCount = RandomInt(rules.territoryMin, rules.territoryMax);
    // placedTerritory は placedTerritoryを保持し、条件を満たすか判定するために使う。
    int placedTerritory = 0;

    // iがterritoryCount未満の範囲を順に処理する。各回で push_backを処理する。
    for (int i = 0; i < territoryCount; ++i)
    {
        // found は foundのフラグ。条件分岐の切り替えに使う。
        bool found = false;
        // point は FindEnemySpawnPoint から取得した 地点。CreateEnemy に渡すときに使う。
        const Vec2 point = FindEnemySpawnPoint(3.0f, true, false, &found);

        if (found)
        {
            m_enemies.push_back(CreateEnemy(EnemyType::Territory, depth, point));
            ++placedTerritory;
        }
        else ++chargerCount;
    }
    // 条件 (placedTerritory < rules.territoryMin) を満たす間繰り返す。各回で push_backを処理する。
    while (placedTerritory < rules.territoryMin)
    {
        // found は foundのフラグ。条件分岐の切り替えに使う。
        bool found = false;
        // point は FindEnemySpawnPoint から取得した 地点。CreateEnemy に渡すときに使う。
        const Vec2 point = FindEnemySpawnPoint(0.0f, false, true, &found);

        if (!found) break;
        m_enemies.push_back(CreateEnemy(EnemyType::Territory, depth, point));
        ++placedTerritory;

        if (chargerCount > rules.chargerMin) --chargerCount;
    }

    // iがchargerCount未満の範囲を順に処理する。各回で push_backを処理する。
    for (int i = 0; i < chargerCount; ++i)
    {
        // found は foundのフラグ。条件分岐の切り替えに使う。
        bool found = false;
        // point は FindEnemySpawnPoint から取得した 地点。CreateEnemy に渡すときに使う。
        const Vec2 point = FindEnemySpawnPoint(3.0f, false, false, &found);

        if (found) m_enemies.push_back(CreateEnemy(EnemyType::Charger, depth, point));
    }
}

// RespawnEnemy の条件を判定して結果を返す。
bool SceneNaraku::RespawnEnemy(EnemyState& enemy)
{
    // found は foundのフラグ。条件分岐の切り替えに使う。
    bool found = false;
    // point は FindEnemySpawnPoint から取得した 地点。CreateEnemy に渡すときに使う。
    Vec2 point = FindEnemySpawnPoint(
        kEnemyRespawnMinPlayerDistance, enemy.type == EnemyType::Territory, false, &found);
    if (!found && enemy.type == EnemyType::Territory)
        point = FindEnemySpawnPoint(kEnemyRespawnMinPlayerDistance, false, true, &found);
    if (!found)
    {
        enemy.respawnTimer = kEnemyRespawnRetry;
        return false;
    }

    enemy = CreateEnemy(enemy.type, GetCurrentDepth(), point);
    return true;
}

// Respawnsの状態を進める。
void SceneNaraku::UpdateRespawns(float dt)
{
    // 敵一覧の要素数分を順に処理する。各回で enemy.respawnTimerを更新する。Respawn 敵を処理する。
    for (EnemyState& enemy : m_enemies)
    {
        if (enemy.alive || !IsInWebTerrainRange(enemy.pos.x, enemy.feetWorldY, enemy.pos.y)) continue;
        enemy.respawnTimer = std::max(0.0f, enemy.respawnTimer - dt);

        if (enemy.respawnTimer <= 0.0f)
        {
            if (m_webCampaign) enemy = m_webEnemySpawns[static_cast<std::size_t>(&enemy - m_enemies.data())];
            else RespawnEnemy(enemy);
        }
    }

    // areaIndexがstatic_cast<int>(m_areas.size())未満の範囲を順に処理する。各回で enemy.respawnTimerを更新する。
    // areaIndex は エリア インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int areaIndex = 0; areaIndex < static_cast<int>(m_areas.size()); ++areaIndex)
    {
        if (areaIndex == m_currentAreaIndex) continue;
        // m_areas[areaIndex].enemiesの要素数分を順に処理する。各回で enemy.respawnTimerを更新する。
        for (EnemyState& enemy : m_areas[areaIndex].enemies)
            if (!enemy.alive) enemy.respawnTimer = std::max(0.0f, enemy.respawnTimer - dt);
    }
}

// 採掘 Respawnsの状態を進める。
void SceneNaraku::UpdateMiningRespawns(float dt)
{
    // updatePoints は update 地点一覧を保持し、関連する処理で状態や値を参照するために使う。
    auto updatePoints = [this, dt](std::vector<MiningPoint>& points)
    {
        // pointsの要素数分を順に処理する。各回で point.respawnTimerを更新する。point.minedを更新する。
        for (MiningPoint& point : points)
        {
            if (!point.mined || !IsInWebTerrainRange(point.pos.x, point.webFloorY, point.pos.y)) continue;
            point.respawnTimer = std::max(0.0f, point.respawnTimer - dt);

            if (point.respawnTimer <= 0.0f && !point.outputPending)
            {
                point.mined = false;
                point.sensed = false;
            }
        }
    };
    updatePoints(m_miningPoints);

    // areaIndexがstatic_cast<int>(m_areas.size())未満の範囲を順に処理する。各回で updatePointsを処理する。
    for (int areaIndex = 0; areaIndex < static_cast<int>(m_areas.size()); ++areaIndex)
    {
        if (areaIndex != m_currentAreaIndex) updatePoints(m_areas[static_cast<std::size_t>(areaIndex)].miningPoints);
    }
}

// AwardExpを処理する。Important 依頼 Defeatの状態を進める。
void SceneNaraku::AwardEnemyDefeat(const EnemyState& enemy)
{
    // depth は GetCurrentDepth から取得した 深度。後続処理を続けられるか判定するために使う。
    const int depth = GetCurrentDepth();
    // baseExp は baseExpを保持し、round に渡すときに使う。
    const int baseExp = enemy.type == EnemyType::Territory ? 250 : 100;
    AwardExp(static_cast<int>(std::round(baseExp * GetDepthExpMultiplier(depth))));
    // index は インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t index = static_cast<std::size_t>(depth - 1);

    if (enemy.type == EnemyType::Territory) ++m_result.territoryKillsByDepth[index];
    else ++m_result.chargerKillsByDepth[index];
    UpdateImportantQuestDefeat(enemy);

    // m_questsの要素数分を順に処理する。各回で quest.progressを更新する。quest.statusを更新する。
    for (QuestRecord& quest : m_quests)
    {
        if (quest.status != QuestStatus::Active || quest.type != QuestType::Hunt || quest.targetDepth != depth) continue;
        if (quest.targetEnemyType >= 0 && quest.targetEnemyType != static_cast<int>(enemy.type)) continue;
        quest.progress = std::min(quest.targetCount, quest.progress + 1);

        if (quest.progress >= quest.targetCount) quest.status = QuestStatus::Complete;
    }
}

// 帰還 報酬を算出する。
int SceneNaraku::CalculateReturnReward() const
{
    // reward は 報酬を保持し、処理結果として呼び出し元へ返す。
    double reward = static_cast<double>(m_result.firstAreaCount * 150 + m_result.newRelicTypeCount * 150 + m_result.uniqueReward);

    // iが5未満の範囲を順に処理する。各回で 報酬を更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int i = 0; i < 5; ++i)
    {
        // depth は 深度を保持し、GetDepthRewardMultiplier に渡すときに使う。
        const int depth = i + 1;
        reward += static_cast<double>(m_result.minedByDepth[i] * 5) * GetDepthRewardMultiplier(depth);
        reward += static_cast<double>(m_result.chargerKillsByDepth[i] * 10) * GetDepthRewardMultiplier(depth);
        reward += static_cast<double>(m_result.territoryKillsByDepth[i] * 20) * GetDepthRewardMultiplier(depth);
        reward += static_cast<double>(std::min(300.0f, m_result.staySecondsByDepth[i])) * GetDepthStayRewardMultiplier(depth);
    }

    return static_cast<int>(std::llround(reward));
}

// Shift_Pressに該当するか判定する。
bool SceneNaraku::IsShiftPress() const
{
    // 左Shiftまたは右Shiftが押されているかを直接確認します。
    if (IsActionDashStepPress()) return true;
    return false;
}

// Deathを開始する。
void SceneNaraku::StartDeath(const char* reason, DeathCause cause)
{
    CancelFishing(nullptr);
#if defined(NARAKU_EDITOR_BUILD)
    m_player.hp = GetMaxHp();
    m_player.mental = GetMaxMental();
    return;
#endif
    // すでに死亡リザルト中なら二重処理を防ぎます。
    if (m_mode == Mode::DeathResult)
    {
        if (m_webTerrainTrial) return;
        // extraLoss は extraLossを保持し、条件を満たすか判定するために使う。
        const int extraLoss = std::max(0, GetDeathLevelLoss(cause) - GetDeathLevelLoss(m_pendingDeathCause));
        // oldHp は GetMaxHp から取得した old HP。PreserveResourceRatios に渡すときに使う。
        const float oldHp = GetMaxHp();
        // oldStamina は GetMaxStamina から取得した old スタミナ。PreserveResourceRatios に渡すときに使う。
        const float oldStamina = GetMaxStamina();
        // oldMental は GetMaxMental から取得した old 精神力。PreserveResourceRatios に渡すときに使う。
        const float oldMental = GetMaxMental();
        // applicable は applicableを作業値として保持し、処理中に更新する。
        int applicable = std::min(extraLoss, std::max(0, m_level - 1));
        const int protectedLevels = std::min(applicable, m_levelProtection);
        m_levelProtection -= protectedLevels;
        m_result.protectionConsumed += protectedLevels;
        applicable -= protectedLevels;
        m_level = std::max(1, m_level - applicable);
        m_result.levelAfterDeath = m_level;
        PreserveResourceRatios(oldHp, oldStamina, oldMental);

        if (extraLoss > 0) { m_pendingDeathCause = cause; m_result.reason = reason; SaveProgress(); }
        return;
    }

    // death 深度を用意する。
    // deathDepth は GetCurrentDepth から取得した death 深度。後続処理を続けられるか判定するために使う。
    const int deathDepth = GetCurrentDepth();
    FailActivePromotionQuest();
    ReturnCarriedLightsToStorage();

    // 死亡理由をリザルトに記録します。
    m_result.reason = reason;
    m_pendingDeathCause = cause;
    m_diedSinceLastDive = true;
    ApplyDeathPenalty(cause);

    // 死亡時に持っていた旧器数を記録します。保険対象なら選択確定まで別領域へ退避します。
    m_result.lostRelics = static_cast<int>(m_inventory.size());

    // Restore Lost Property 依頼 Targets After Deathを処理する。
    RestoreLostPropertyQuestTargetsAfterDeath();

    // clearを処理する。
    m_pendingDeathRecoveryRelics.clear();
    m_pendingDeathRecoveryBottles.clear();
    m_pendingDeathRecoveryCookingKits.clear();
    m_pendingDeathRecoveryFood = 0;
    m_pendingDeathRecoveryHeatedFood = 0;
    m_pendingDeathRecoveryRationOne = 0;
    m_pendingDeathRecoveryRawFish = 0;
    m_pendingDeathRecoveryCookedFish = 0;
    m_pendingDeathRecoveryRawSizedFish.fill(0);
    m_pendingDeathRecoveryCookedSizedFish.fill(0);
    m_pendingDeathRecoveryCartridges = 0;
    m_deathRecoveryPending = false;
    m_deathRecoveryDiscardConfirm = false;
    m_deathRecoveryDepth = deathDepth;
    m_deathRecoveryFee = 0;
    m_pendingDeathReason.clear();
    m_pendingDeathLevelBefore = m_result.levelBeforeDeath;
    m_pendingDeathLevelAfter = m_result.levelAfterDeath;
    m_pendingDeathProtectionConsumed = m_result.protectionConsumed;

    // 条件 (CanRecoverDeathInventory(deathDepth) && (!m_inventory.empty() || m_foodCount > 0  など を確認する。
    if (CanRecoverDeathInventory(deathDepth) &&
        (!m_inventory.empty() || m_foodCount > 0 || m_heatedFoodCount > 0 || m_rationOneCount > 0 ||
            m_rawFishCount > 0 || m_cookedFishCount > 0 || m_cartridgeCount > 0 ||
            std::accumulate(m_rawSizedFish.begin(), m_rawSizedFish.end(), 0) > 0 ||
            std::accumulate(m_cookedSizedFish.begin(), m_cookedSizedFish.end(), 0) > 0 ||
            !m_waterBottles.empty() || !m_cookingKits.empty()))
    {
        m_pendingDeathRecoveryRelics = m_inventory;

        // m_pendingDeathRecoveryRelicsの要素数分を順に処理する。各回で item.stabilizedを更新する。
        for (RelicItem& item : m_pendingDeathRecoveryRelics)
        {
            item.stabilized = true;
        }

        m_pendingDeathRecoveryFood = m_foodCount;
        m_pendingDeathRecoveryHeatedFood = m_heatedFoodCount;
        m_pendingDeathRecoveryRationOne = m_rationOneCount;
        m_pendingDeathRecoveryRawFish = m_rawFishCount;
        m_pendingDeathRecoveryCookedFish = m_cookedFishCount;
        m_pendingDeathRecoveryRawSizedFish = m_rawSizedFish;
        m_pendingDeathRecoveryCookedSizedFish = m_cookedSizedFish;
        m_pendingDeathRecoveryCartridges = m_cartridgeCount;
        m_pendingDeathRecoveryBottles = m_waterBottles;

        // m_pendingDeathRecoveryBottlesの要素数分を順に処理する。各回で bottle.selectedForLoadoutを更新する。
        for (WaterBottle& bottle : m_pendingDeathRecoveryBottles)
        {
            bottle.selectedForLoadout = false;
        }

        m_pendingDeathRecoveryCookingKits = m_cookingKits;

        // m_pendingDeathRecoveryCookingKitsの要素数分を順に処理する。各回で kit.selectedForLoadoutを更新する。
        for (CookingKit& kit : m_pendingDeathRecoveryCookingKits)
        {
            kit.selectedForLoadout = false;
        }

        // feeRatioを用意する。
        // feeRatio は fee 比率を保持し、lround に渡すときに使う。
        const float feeRatio = deathDepth <= 3 ? 0.30f : (deathDepth == 4 ? 0.40f : 0.50f);
        m_deathRecoveryFee = std::max(1, static_cast<int>(std::lround(static_cast<double>(m_money) * feeRatio)));
        m_deathRecoveryPending = true;
        m_pendingDeathReason = reason;
        m_pendingDeathLevelBefore = m_result.levelBeforeDeath;
        m_pendingDeathLevelAfter = m_result.levelAfterDeath;
        m_pendingDeathProtectionConsumed = m_result.protectionConsumed;
    }

    // 死亡結果画面へ移すため、探索中の所持枠は空にします。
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
    m_portableLightOn = false;

    if (cause == DeathCause::Starvation) m_fullness = 50.0f;

    // 死亡精算を確定した後は、続行時も地上または回収結果へ戻る。
    if (m_webCampaign)
    {
        EndWebCampaignDive();
        PlaceWebCampaignAtGate(true);
    }
    CommitModeAfterSave(Mode::DeathResult, PresentationScene::Dive);
}

// Recover Death 所持品が可能か判定する。
bool SceneNaraku::CanRecoverDeathInventory(int deathDepth) const
{
    return deathDepth >= 1 && deathDepth <= GetRankMaximumDepth(m_adventurerRank);
}

// Pending_Death_Recovery_Itemsが存在するか判定する。
bool SceneNaraku::HasPendingDeathRecoveryItems() const
{
    return !m_pendingDeathRecoveryRelics.empty() || m_pendingDeathRecoveryFood > 0 ||
        m_pendingDeathRecoveryHeatedFood > 0 || m_pendingDeathRecoveryRationOne > 0 ||
        m_pendingDeathRecoveryRawFish > 0 || m_pendingDeathRecoveryCookedFish > 0 ||
        std::accumulate(m_pendingDeathRecoveryRawSizedFish.begin(), m_pendingDeathRecoveryRawSizedFish.end(), 0) > 0 ||
        std::accumulate(m_pendingDeathRecoveryCookedSizedFish.begin(), m_pendingDeathRecoveryCookedSizedFish.end(), 0) > 0 ||
        m_pendingDeathRecoveryCartridges > 0 || !m_pendingDeathRecoveryBottles.empty() ||
        !m_pendingDeathRecoveryCookingKits.empty();
}

// quest.statusを更新する。quest.progressを更新する。
void SceneNaraku::RestoreLostPropertyQuestTargetsAfterDeath()
{
    // m_questsの要素数分を順に処理する。各回で quest.statusを更新する。quest.progressを更新する。
    for (QuestRecord& quest : m_quests)
    {
        if (quest.type != QuestType::LostProperty || quest.status != QuestStatus::Complete ||
            !quest.targetInteracted)
        {
            continue;
        }

        // quest.statusを更新する。
        quest.status = QuestStatus::Active;
        quest.progress = 0;
        quest.targetInteracted = false;
    }
}

// Death_Recoveryを解決する。
void SceneNaraku::ResolveDeathRecovery(bool recover)
{
    if (!m_deathRecoveryPending)
    {
        return;
    }

    // 条件 (recover) を確認する。
    if (recover)
    {
        // paid は paidを保持し、ShowCenterNotification に渡すときに使う。
        const int paid = std::min(m_money, m_deathRecoveryFee);
        m_money -= paid;
        m_questDebt += m_deathRecoveryFee - paid;

        // insertを処理する。
        m_storedInventory.insert(m_storedInventory.end(),
            m_pendingDeathRecoveryRelics.begin(), m_pendingDeathRecoveryRelics.end());
        m_storedFoodCount += m_pendingDeathRecoveryFood;
        m_storedHeatedFoodCount += m_pendingDeathRecoveryHeatedFood;
        m_storedRationOneCount += m_pendingDeathRecoveryRationOne;
        m_storedRawFishCount += m_pendingDeathRecoveryRawFish;
        m_storedCookedFishCount += m_pendingDeathRecoveryCookedFish;

        // m_storedRawSizedFishの要素数分を順に処理する。各回で m_storedRawSizedFish[i]を更新する。m_storedCookedSizedFish[i]を更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (size_t i = 0; i < m_storedRawSizedFish.size(); ++i)
        {
            m_storedRawSizedFish[i] += m_pendingDeathRecoveryRawSizedFish[i];
            m_storedCookedSizedFish[i] += m_pendingDeathRecoveryCookedSizedFish[i];
        }

        m_storedCartridgeCount += m_pendingDeathRecoveryCartridges;
        m_storedWaterBottles.insert(m_storedWaterBottles.end(),
            m_pendingDeathRecoveryBottles.begin(), m_pendingDeathRecoveryBottles.end());
        m_storedCookingKits.insert(m_storedCookingKits.end(),
            m_pendingDeathRecoveryCookingKits.begin(), m_pendingDeathRecoveryCookingKits.end());
        ShowCenterNotification(m_deathRecoveryFee > paid
            ? u8"荷物を回収し、不足分を借金へ加算しました。"
            : u8"荷物を回収して自宅へ保管しました。");
        m_result.lostRelics = 0;
    }
    else
    {
        ShowCenterNotification(u8"回収を断り、荷物を破棄しました。");
    }

    // clearを処理する。
    m_pendingDeathRecoveryRelics.clear();
    m_pendingDeathRecoveryBottles.clear();
    m_pendingDeathRecoveryCookingKits.clear();
    m_pendingDeathRecoveryFood = 0;
    m_pendingDeathRecoveryHeatedFood = 0;
    m_pendingDeathRecoveryRationOne = 0;
    m_pendingDeathRecoveryRawFish = 0;
    m_pendingDeathRecoveryCookedFish = 0;
    m_pendingDeathRecoveryRawSizedFish.fill(0);
    m_pendingDeathRecoveryCookedSizedFish.fill(0);
    m_pendingDeathRecoveryCartridges = 0;
    m_deathRecoveryPending = false;
    m_deathRecoveryDiscardConfirm = false;
    m_deathRecoveryDepth = 0;
    m_deathRecoveryFee = 0;
    m_pendingDeathReason.clear();
    CommitModeAfterSave(Mode::DeathResult, PresentationScene::Result);
}

// 帰還を完了する。
void SceneNaraku::FinishReturn()
{
    if (m_webCampaign && (!m_webDiveActive || m_mode != Mode::ReturnConfirm)) return;
    if (m_hookTrial || (m_webTerrainTrial && !m_webCampaign))
    {
        SceneManager::ChangeScene(SceneManager::SCENE_TITLE);
        return;
    }

    // 帰還理由をリザルトに記録します。
    m_result.reason = u8"生還しました。";

    // 持ち帰った旧器数を記録します。
    m_result.carriedRelics = static_cast<int>(m_inventory.size());

    // 商店で全売却した場合の参考額を集計します。
    m_result.saleAmount = 0;
    m_result.identifiedRelics = 0;
    UpdatePromotionQuestReturn(m_inventory);
    UpdateQuestReturnProgress(m_inventory);

    // 採掘時に決まっていた種類を公開し、遺物を自宅保管へ移します。
    for (const RelicItem& item : m_inventory)
    {
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const std::size_t index = static_cast<std::size_t>(item.type);

        if (!m_identifiedRelics[index])
        {
            m_identifiedRelics[index] = true;
            ++m_result.identifiedRelics;
        }

        // stored は storedを保持し、条件を満たすか判定するために使う。
        RelicItem stored = item;
        stored.stabilized = true;
        m_storedInventory.push_back(stored);

        if (IsRelicSellable(stored)) m_result.saleAmount += stored.value;
        if (item.type == RelicType::Unique)
        {
            m_result.uniqueReward += 1000;
            m_uniqueRelicReturned = true;
            m_uniqueRelicCodexUnlocked = true;
            m_uniqueRelicAchievementUnlocked = true;
            m_uniqueRelicStoryUnlocked = true;
            UpdateImportantQuestUniqueReturn();
        }
    }

    m_result.newRelicTypeCount = m_result.identifiedRelics;
    m_result.explorationReward = CalculateReturnReward();
    const int debtPayment = std::min(m_questDebt, m_result.explorationReward);
    m_questDebt -= debtPayment;
    m_money += m_result.explorationReward - debtPayment;

    // clearを処理する。
    m_inventory.clear();

    // 使わずに持ち帰った食料も自宅へ戻します。
    m_storedFoodCount += m_foodCount;
    m_foodCount = 0;
    m_storedHeatedFoodCount += m_heatedFoodCount;
    m_heatedFoodCount = 0;
    m_storedWaterBottles.insert(m_storedWaterBottles.end(), m_waterBottles.begin(), m_waterBottles.end());
    m_waterBottles.clear();
    m_storedCookingKits.insert(m_storedCookingKits.end(), m_cookingKits.begin(), m_cookingKits.end());
    m_cookingKits.clear();
    m_storedRationOneCount += m_rationOneCount;
    m_rationOneCount = 0;
    m_storedRawFishCount += m_rawFishCount;
    m_rawFishCount = 0;
    m_storedCookedFishCount += m_cookedFishCount;
    m_cookedFishCount = 0;

    // m_rawSizedFishの要素数分を順に処理する。各回で m_storedRawSizedFish[i]を更新する。m_storedCookedSizedFish[i]を更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (size_t i = 0; i < m_rawSizedFish.size(); ++i)
    {
        m_storedRawSizedFish[i] += m_rawSizedFish[i];
        m_storedCookedSizedFish[i] += m_cookedSizedFish[i];
    }

    m_rawSizedFish.fill(0);
    m_cookedSizedFish.fill(0);
    m_storedCartridgeCount += m_cartridgeCount;
    m_cartridgeCount = 0;
    ReturnCarriedLightsToStorage();

    // 生還した時は精神力を現在の最大値まで回復します。
    m_player.mental = GetMaxMental();

    // 帰還リザルトモードへ移行します。
    m_firstReturnComplete = true;
    if (m_webCampaign) EndWebCampaignDive();
    CommitModeAfterSave(Mode::ReturnResult, PresentationScene::Dive);
}

// Diveを開始する。
void SceneNaraku::StartDive(int targetDepth)
{
    if (m_screenFadePhase != ScreenFadePhase::None) return;
    targetDepth = std::max(1, std::min(3, targetDepth));

    if (m_loadoutFoodCount > m_storedFoodCount || m_loadoutHeatedFoodCount > m_storedHeatedFoodCount ||
        m_loadoutRationOneCount > m_storedRationOneCount || m_loadoutRawFishCount > m_storedRawFishCount ||
        m_loadoutCookedFishCount > m_storedCookedFishCount ||
        m_loadoutCartridgeCount > m_storedCartridgeCount)
    {
        AddMessage(u8"持ち込み予定数が自宅在庫を超えています。");
        return;
    }

    // m_loadoutRawSizedFishの要素数分を順に処理する。各回で Messageを加える。
    for (size_t i = 0; i < m_loadoutRawSizedFish.size(); ++i)
    {
        if (m_loadoutRawSizedFish[i] > m_storedRawSizedFish[i] ||
            m_loadoutCookedSizedFish[i] > m_storedCookedSizedFish[i])
        { AddMessage(u8"持ち込み予定数が自宅在庫を超えています。"); return; }
    }

    // loadoutWeight は loadoutWeightを保持し、条件を満たすか判定するために使う。
    float loadoutWeight = 10.0f + static_cast<float>(m_loadoutFoodCount + m_loadoutHeatedFoodCount);
    loadoutWeight += static_cast<float>(m_loadoutRationOneCount) * kRationOneWeight;
    loadoutWeight += static_cast<float>(m_loadoutRawFishCount + m_loadoutCookedFishCount) * kUnknownFishWeight;

    // m_loadoutRawSizedFishの要素数分を順に処理する。各回で loadoutWeightを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (size_t i = 0; i < m_loadoutRawSizedFish.size(); ++i)
        loadoutWeight += static_cast<float>(m_loadoutRawSizedFish[i] + m_loadoutCookedSizedFish[i]) * kSizedFishWeights[i];
    loadoutWeight += static_cast<float>(m_loadoutCartridgeCount) * kCartridgeWeight;
    loadoutWeight += static_cast<float>(std::count_if(m_storedWaterBottles.begin(), m_storedWaterBottles.end(),
        [](const WaterBottle& bottle) { return bottle.selectedForLoadout; })) * kWaterBottleWeight;
    loadoutWeight += static_cast<float>(std::count_if(m_storedCookingKits.begin(), m_storedCookingKits.end(),
        [](const CookingKit& kit) { return kit.selectedForLoadout; })) * kCookingKitWeight;
    loadoutWeight += static_cast<float>(std::count_if(m_storedPortableLights.begin(), m_storedPortableLights.end(),
        [](const PortableLight& light) { return light.selectedForLoadout; })) * kPortableLightWeight;
    // m_loadoutRelicsの要素数分を順に処理する。各回で Messageを加える。loadoutWeightを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t i = 0; i < m_loadoutRelics.size(); ++i)
    {
        if (m_loadoutRelics[i] > CountStoredRelics(static_cast<RelicType>(i)))
        {
            AddMessage(u8"持ち込み予定数が自宅在庫を超えています。");
            return;
        }

        loadoutWeight += GetRelicWeight(static_cast<RelicType>(i)) * static_cast<float>(m_loadoutRelics[i]);
    }

    if (loadoutWeight > GetMaxWeight())
    {
        AddMessage(u8"持ち込み重量が最大重量を超えているため潜行できません。");
        return;
    }

    if (m_webCampaign)
    {
        if (m_webDiveActive) return;
        // 持ち込み品を移す前の地上状態を、途中終了時の再開点にする。
        if (!SaveProgress())
        {
            ShowCenterNotification(u8"保存できないため出撃を中止しました。");
            return;
        }
        ApplyWebCampaignWeek();
        m_diveWorldSeed = m_weekSeed;
        m_result = {};
        m_runRelicAcquisitionDepths.clear();
        ApplyDiveLoadout();
        m_webDiveActive = true;
        m_mode = Mode::Explore;
        return;
    }

    // 条件 (targetDepth > 1) を確認する。
    if (targetDepth > 1)
    {
        // directIndex は direct インデックスを保持し、配列や一覧の参照位置を指定する。
        const int directIndex = targetDepth - 2;
        // requiredRank は requiredRankを保持し、条件を満たすか判定するために使う。
        const AdventurerRank requiredRank = targetDepth == 2 ? AdventurerRank::Purple : AdventurerRank::Black;
        // fee は feeを保持し、条件を満たすか判定するために使う。
        const int fee = (targetDepth == 2 ? 500 : 2000) +
            250 * m_directGateWeeklyUses[static_cast<std::size_t>(directIndex)];
        if (static_cast<int>(m_adventurerRank) < static_cast<int>(requiredRank))
        {
            AddMessage(u8"現在の階級ではこの直通門を使用できません。");
            return;
        }

        if (m_money < fee)
        {
            AddMessage(u8"直通門の利用料金が不足しています。");
            return;
        }
    }

    // pending Dive 深度を更新する。
    m_pendingDiveDepth = targetDepth;
    BeginScreenFade(ScreenFadeAction::StartDive);
}

// 地表 実行時を組み立てる。モードを更新する。
void SceneNaraku::CompleteStartDive()
{
    // sourceScene は GetPresentationScene から取得した 元 シーン。後続処理を続けられるか判定するために使う。
    const PresentationScene sourceScene = GetPresentationScene();
    // previousHp は 直前 HPを保持し、関連する処理で状態や値を参照するために使う。
    const float previousHp = m_player.hp;
    // previousStamina は 直前 スタミナを保持し、関連する処理で状態や値を参照するために使う。
    const float previousStamina = m_player.stamina;
    // previousMental は 直前 精神力を保持し、関連する処理で状態や値を参照するために使う。
    const float previousMental = m_player.mental;

    // フィールド側の一時状態を初期化してから、選択済みの持ち込み品を移します。
    if (!ResetRun())
    {
        BuildSurfaceRuntime(true);
        m_mode = Mode::AbyssEntrance;
        return;
    }

    if (m_pendingDiveDepth > 1)
    {
        // directIndex は direct インデックスを保持し、配列や一覧の参照位置を指定する。
        const int directIndex = m_pendingDiveDepth - 2;
        // destinationArea は 移動先 エリアを保持し、配列や一覧の参照位置を指定する。
        int destinationArea = m_directGateTargetAreas[static_cast<std::size_t>(directIndex)];

        if (destinationArea < 0 || destinationArea >= static_cast<int>(m_areas.size()) ||
            m_areas[static_cast<std::size_t>(destinationArea)].depth != m_pendingDiveDepth ||
            m_areas[static_cast<std::size_t>(destinationArea)].sublayer != 0)
        {
            // destination は find_if から取得した 移動先。後続処理を続けられるか判定するために使う。
            const auto destination = std::find_if(m_areas.begin(), m_areas.end(),
                [this](const AreaState& area) { return area.depth == m_pendingDiveDepth && area.sublayer == 0; });
            if (destination == m_areas.end())
            {
                ReportGenerationFailure(u8"直通門の到着先を選べませんでした。", "target upper sublayer is missing");
                BuildSurfaceRuntime(true);
                m_mode = Mode::AbyssEntrance;
                return;
            }

            destinationArea = static_cast<int>(std::distance(m_areas.begin(), destination));
            m_directGateTargetAreas[static_cast<std::size_t>(directIndex)] = destinationArea;
        }

        // generationError は generation エラーを保持し、条件を満たすか判定するために使う。
        std::string generationError;

        if (!m_areas[static_cast<std::size_t>(destinationArea)].generated &&
            !GeneratePlannedArea(destinationArea, generationError))
        {
            ReportGenerationFailure(u8"直通門の到着先を生成できませんでした。", generationError);
            BuildSurfaceRuntime(true);
            m_mode = Mode::AbyssEntrance;
            return;
        }

        ActivateArea(destinationArea, false);
        // foundSafeArrival は foundSafeArrivalのフラグ。条件分岐の切り替えに使う。
        bool foundSafeArrival = false;
        // bestDistanceSquared は best 距離 Squaredを保持し、条件を満たすか判定するために使う。
        float bestDistanceSquared = std::numeric_limits<float>::max();
        // safeArrival は safeArrivalを保持し、GetGroundWorldY に渡すときに使う。
        Vec2 safeArrival = m_startPoint;
        // safeDepth は safe 深度を保持し、GetGroundWorldY に渡すときに使う。
        float safeDepth = m_startDepth;
        // safeLayerId は safe レイヤー IDを保持し、GetGroundWorldY に渡すときに使う。
        int safeLayerId = m_startLayerId;

        // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で validを更新する。minimum 高さを更新する。
        for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
        {
            // minX は 最小 X座標を保持し、関連する処理で状態や値を参照するために使う。
            const float minX = layer.center.x - (layer.gridWidth - 1) * layer.cellSize * 0.5f;
            // minZ は 最小 Z座標を保持し、関連する処理で状態や値を参照するために使う。
            const float minZ = layer.center.z - (layer.gridHeight - 1) * layer.cellSize * 0.5f;

            // zがlayer.gridHeight - 2未満の範囲を順に処理する。各回で validを更新する。minimum 高さを更新する。
            // z は Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int z = 0; z < layer.gridHeight - 2; ++z)
            {
                // xがlayer.gridWidth - 2未満の範囲を順に処理する。各回で validを更新する。minimum 高さを更新する。
                // x は X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
                for (int x = 0; x < layer.gridWidth - 2; ++x)
                {
                    // valid は 有効のフラグ。条件分岐の切り替えに使う。
                    bool valid = true;
                    // minimumHeight は 最小 高さを保持し、条件を満たすか判定するために使う。
                    float minimumHeight = std::numeric_limits<float>::max();
                    // maximumHeight は lowest から取得した 最大 高さ。後続処理を続けられるか判定するために使う。
                    float maximumHeight = std::numeric_limits<float>::lowest();

                    // 継続条件 dz < 2 && valid を満たす間繰り返す。各回で validを更新する。minimum 高さを更新する。
                    // dz は dzを現在の反復位置として保持し、その回で処理する要素の指定に使う。
                    for (int dz = 0; dz < 2 && valid; ++dz)
                        // dxが2未満の範囲を順に処理する。各回で validを更新する。minimum 高さを更新する。
                        // dx は dxを現在の反復位置として保持し、その回で処理する要素の指定に使う。
                        for (int dx = 0; dx < 2; ++dx)
                        {
                            // flags は GetCellAttributeFlags から取得した フラグ。後続処理を続けられるか判定するために使う。
                            const std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, x + dx, z + dz);

                            if ((flags & (NarakuMap::CellAttributeBlocked | NarakuMap::CellAttributeRemoved |
                                NarakuMap::CellAttributeWaterLake)) != 0u) { valid = false; break; }
                            // height は GetVertexHeight から取得した 高さ。後続の計算や参照に使う。
                            const float height = NarakuMap::GetVertexHeight(layer, x + dx, z + dz);
                            minimumHeight = std::min(minimumHeight, height);
                            maximumHeight = std::max(maximumHeight, height);
                        }
                    if (!valid || maximumHeight - minimumHeight > 0.20f) continue;
                    // candidate は candidateを保持し、処理結果として呼び出し元へ返す。
                    const Vec2 candidate = { minX + (x + 1.0f) * layer.cellSize, minZ + (z + 1.0f) * layer.cellSize };
                    // nearGate は nearGateのフラグ。条件分岐の切り替えに使う。
                    const bool nearGate = std::any_of(m_layerGates.begin(), m_layerGates.end(),
                        [&](const LayerGateState& gate) { return Distance(candidate, gate.ropePos) < 3.0f || Distance(candidate, gate.loadPos) < 3.0f; });
                    // nearMining は nearMiningのフラグ。条件分岐の切り替えに使う。
                    const bool nearMining = std::any_of(m_miningPoints.begin(), m_miningPoints.end(),
                        [&](const MiningPoint& point) { return Distance(candidate, point.pos) < 2.5f; });
                    // nearEnemy は near 敵のフラグ。条件分岐の切り替えに使う。
                    const bool nearEnemy = std::any_of(m_enemies.begin(), m_enemies.end(),
                        [&](const EnemyState& enemy) { return Distance(candidate, enemy.pos) < 4.0f; });
                    if (nearGate || nearMining || nearEnemy) continue;
                    // distanceSquared は 距離 Squaredを保持し、条件を満たすか判定するために使う。
                    const float distanceSquared = candidate.x * candidate.x + candidate.y * candidate.y;

                    if (distanceSquared < bestDistanceSquared)
                    {
                        bestDistanceSquared = distanceSquared;
                        safeArrival = candidate;
                        safeDepth = layer.layerDepth;
                        safeLayerId = layer.id;
                        foundSafeArrival = true;
                    }
                }
            }
        }

        if (!foundSafeArrival)
        {
            // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で safeArrivalを更新する。safe 深度を更新する。
            for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
            {
                // minX は 最小 X座標を保持し、関連する処理で状態や値を参照するために使う。
                const float minX = layer.center.x - (layer.gridWidth - 1) * layer.cellSize * 0.5f;
                // minZ は 最小 Z座標を保持し、関連する処理で状態や値を参照するために使う。
                const float minZ = layer.center.z - (layer.gridHeight - 1) * layer.cellSize * 0.5f;

                // 継続条件 z < layer.gridHeight - 1 && !foundSafeArrival を満たす間繰り返す。各回で safeArrivalを更新する。safe 深度を更新する。
                // z は Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
                for (int z = 0; z < layer.gridHeight - 1 && !foundSafeArrival; ++z)
                    // xがlayer.gridWidth - 1未満の範囲を順に処理する。各回で safeArrivalを更新する。safe 深度を更新する。
                    // x は X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
                    for (int x = 0; x < layer.gridWidth - 1; ++x)
                    {
                        // flags は GetCellAttributeFlags から取得した フラグ。後続処理を続けられるか判定するために使う。
                        const std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, x, z);

                        if ((flags & (NarakuMap::CellAttributeBlocked | NarakuMap::CellAttributeRemoved |
                            NarakuMap::CellAttributeWaterLake)) != 0u) continue;
                        // candidate は candidateを保持し、処理結果として呼び出し元へ返す。
                        const Vec2 candidate = { minX + (x + 0.5f) * layer.cellSize, minZ + (z + 0.5f) * layer.cellSize };
                        // occupied は occupiedのフラグ。条件分岐の切り替えに使う。
                        const bool occupied = std::any_of(m_layerGates.begin(), m_layerGates.end(),
                            [&](const LayerGateState& gate) { return Distance(candidate, gate.ropePos) < 2.0f || Distance(candidate, gate.loadPos) < 2.0f; }) ||
                            std::any_of(m_miningPoints.begin(), m_miningPoints.end(),
                                [&](const MiningPoint& point) { return Distance(candidate, point.pos) < 2.0f; }) ||
                            std::any_of(m_enemies.begin(), m_enemies.end(),
                                [&](const EnemyState& enemy) { return Distance(candidate, enemy.pos) < 3.0f; });
                        if (occupied) continue;
                        safeArrival = candidate;
                        safeDepth = layer.layerDepth;
                        safeLayerId = layer.id;
                        foundSafeArrival = true;
                        break;
                    }
                if (foundSafeArrival) break;
            }
        }

        if (!foundSafeArrival)
        {
            ReportGenerationFailure(u8"直通門の安全な到着地点を確保できませんでした。",
                "no flat walkable arrival cell away from enemies, mining points, water and layer gates");
            BuildSurfaceRuntime(true);
            m_mode = Mode::AbyssEntrance;
            return;
        }

        m_player.pos = safeArrival;
        m_player.depth = safeDepth;
        m_player.floorLayerId = safeLayerId;
        m_player.previousDepth = safeDepth;
        m_player.feetWorldY = GetGroundWorldY(safeArrival, safeDepth, safeLayerId);
        m_player.previousWorldY = m_player.feetWorldY;
        m_player.peakFeetWorldY = m_player.feetWorldY;
        m_player.lastSafeGroundPos = safeArrival;
        m_player.lastSafeGroundDepth = safeDepth;
        m_player.lastSafeGroundLayerId = safeLayerId;
        m_player.hasSafeGroundPos = true;
        AreaState& arrivedArea = m_areas[static_cast<std::size_t>(destinationArea)];

        if (!arrivedArea.firstAreaExpAwarded)
        {
            arrivedArea.firstAreaExpAwarded = true;
            arrivedArea.firstAreaRewardAwarded = true;
            ++m_result.firstAreaCount;
            AwardExp(static_cast<int>(std::round(100.0f * GetDepthExpMultiplier(arrivedArea.depth))));
        }

        m_directGateTargetPositions[static_cast<std::size_t>(directIndex)] = m_player.pos;
        const int fee = (m_pendingDiveDepth == 2 ? 500 : 2000) +
            250 * m_directGateWeeklyUses[static_cast<std::size_t>(directIndex)];
        m_money -= fee;
        ++m_directGateWeeklyUses[static_cast<std::size_t>(directIndex)];
    }

    if (!m_diedSinceLastDive)
    {
        m_player.hp = std::min(GetMaxHp(), previousHp);
        m_player.stamina = std::min(GetMaxStamina(), previousStamina);
        m_player.mental = std::min(GetMaxMental(), previousMental);
    }

    m_diedSinceLastDive = false;
    ApplyDiveLoadout();

    if (CommitModeAfterSave(Mode::Explore, sourceScene))
    {
        BeginDepthDirectionAnimation(m_pendingDiveDepth);
        UpdateImportantQuestArrival();
        SaveProgress();
    }
}

// 積み込み指定を地上在庫から今回の所持品へ移す。
void SceneNaraku::ApplyDiveLoadout()
{
    m_foodCount = m_loadoutFoodCount;
    m_storedFoodCount -= m_loadoutFoodCount;
    m_loadoutFoodCount = 0;
    m_heatedFoodCount = m_loadoutHeatedFoodCount;
    m_storedHeatedFoodCount -= m_loadoutHeatedFoodCount;
    m_loadoutHeatedFoodCount = 0;
    m_rationOneCount = m_loadoutRationOneCount;
    m_storedRationOneCount -= m_loadoutRationOneCount;
    m_loadoutRationOneCount = 0;
    m_rawFishCount = m_loadoutRawFishCount;
    m_storedRawFishCount -= m_loadoutRawFishCount;
    m_loadoutRawFishCount = 0;
    m_cookedFishCount = m_loadoutCookedFishCount;
    m_storedCookedFishCount -= m_loadoutCookedFishCount;
    m_loadoutCookedFishCount = 0;

    // m_rawSizedFishの要素数分を順に処理する。各回で m_rawSizedFish[i]を更新する。m_storedRawSizedFish[i]を更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (size_t i = 0; i < m_rawSizedFish.size(); ++i)
    {
        m_rawSizedFish[i] = m_loadoutRawSizedFish[i];
        m_storedRawSizedFish[i] -= m_loadoutRawSizedFish[i];
        m_loadoutRawSizedFish[i] = 0;
        m_cookedSizedFish[i] = m_loadoutCookedSizedFish[i];
        m_storedCookedSizedFish[i] -= m_loadoutCookedSizedFish[i];
        m_loadoutCookedSizedFish[i] = 0;
    }

    m_cartridgeCount = m_loadoutCartridgeCount;
    m_storedCartridgeCount -= m_loadoutCartridgeCount;
    m_loadoutCartridgeCount = 0;

    // 継続条件 it != m_storedWaterBottles.end() を満たす間繰り返す。各回で push_backを処理する。itを更新する。
    // it は itを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (auto it = m_storedWaterBottles.begin(); it != m_storedWaterBottles.end();)
    {
        if (it->selectedForLoadout)
        {
            m_waterBottles.push_back(*it);
            it = m_storedWaterBottles.erase(it);
        }
        else ++it;
    }

    // 継続条件 it != m_storedCookingKits.end() を満たす間繰り返す。各回で push_backを処理する。itを更新する。
    // it は itを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (auto it = m_storedCookingKits.begin(); it != m_storedCookingKits.end();)
    {
        if (it->selectedForLoadout)
        {
            m_cookingKits.push_back(*it);
            it = m_storedCookingKits.erase(it);
        }
        else ++it;
    }

    // 継続条件 it != m_storedPortableLights.end() を満たす間繰り返す。各回で push_backを処理する。itを更新する。
    // it は itを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (auto it = m_storedPortableLights.begin(); it != m_storedPortableLights.end();)
    {
        if (it->selectedForLoadout)
        {
            m_portableLights.push_back(*it);
            it = m_storedPortableLights.erase(it);
        }
        else ++it;
    }

    // m_loadoutRelicsの要素数分を順に処理する。各回で item.stabilizedを更新する。push_backを処理する。
    for (std::size_t i = 0; i < m_loadoutRelics.size(); ++i)
    {
        // type は typeを保持し、条件を満たすか判定するために使う。
        const RelicType type = static_cast<RelicType>(i);
        // count は 件数を保持し、関連する処理で状態や値を参照するために使う。
        const int count = m_loadoutRelics[i];
        // remaining は remainingを作業値として保持し、処理中に更新する。
        int remaining = count;

        // 継続条件 it != m_storedInventory.end() && remaining > 0 を満たす間繰り返す。各回で item.stabilizedを更新する。push_backを処理する。
        for (auto it = m_storedInventory.begin(); it != m_storedInventory.end() && remaining > 0;)
        {
            if (it->type == type)
            {
                // item は アイテムを作業値として保持し、処理中に更新する。
                RelicItem item = *it;
                item.stabilized = true;
                m_inventory.push_back(item);
                it = m_storedInventory.erase(it);
                --remaining;
            }
            else ++it;
        }

        m_loadoutRelics[i] = 0;
    }

}

// Change シーンを処理する。loadout Food 件数を更新する。
void SceneNaraku::RestartAfterDeath()
{
    if (m_webCampaign) { EnterSurface(false); m_mode = Mode::Home; return; }
    if (m_hookTrial || (m_webTerrainTrial && !m_webCampaign))
    {
        SceneManager::ChangeScene(SceneManager::SCENE_TITLE);
        return;
    }

    // 死亡後は持ち込みなしで再挑戦します。
    m_loadoutFoodCount = 0;
    m_loadoutHeatedFoodCount = 0;
    m_loadoutRationOneCount = 0;
    m_loadoutRawFishCount = 0;
    m_loadoutCookedFishCount = 0;
    m_loadoutRawSizedFish.fill(0);
    m_loadoutCookedSizedFish.fill(0);
    m_loadoutCartridgeCount = 0;
    m_loadoutRelics.fill(0);

    // stored 水場 Bottlesの要素数分を順に処理する。各回で bottle.selectedForLoadoutを更新する。
    for (WaterBottle& bottle : m_storedWaterBottles) bottle.selectedForLoadout = false;
    // m_storedCookingKitsの要素数分を順に処理する。各回で kit.selectedForLoadoutを更新する。
    for (CookingKit& kit : m_storedCookingKits) kit.selectedForLoadout = false;
    StartDive();
}

// Change シーンを処理する。Fail 有効 Promotion 依頼を処理する。
void SceneNaraku::AbandonDive()
{
    if (m_hookTrial || (m_webTerrainTrial && !m_webCampaign))
    {
        SceneManager::ChangeScene(SceneManager::SCENE_TITLE);
        return;
    }

    if (m_webCampaign && !m_webDiveActive) { m_mode = Mode::Explore; return; }
    if (m_mode == Mode::Home || m_mode == Mode::GeneralShop || m_mode == Mode::Armory || m_mode == Mode::Restaurant) return;
    FailActivePromotionQuest();
    ApplyAbandonPenalty();

    if (m_mode == Mode::RelicPrompt && m_pendingRelicMiningIndex >= 0)
    {
        m_groundRelics.push_back({ m_pendingRelic, m_pendingRelicPos, m_pendingRelicDepth, true,
            m_pendingRelicMiningIndex });
        m_pendingRelicMiningIndex = -1;
    }

    m_result.reason = u8"探窟を放棄しました。";
    m_result.lostRelics = static_cast<int>(m_inventory.size());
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
    if (m_webCampaign) ReturnCarriedLightsToStorage();
    m_portableLights.clear();
    m_portableLightOn = false;
    if (m_webCampaign)
    {
        EndWebCampaignDive();
        PlaceWebCampaignAtGate(false);
        CommitModeAfterSave(Mode::Home, PresentationScene::Dive);
        return;
    }
    CaptureWeeklyWorld();

    if (BuildSurfaceRuntime(false)) CommitModeAfterSave(Mode::Home, PresentationScene::Dive);
}
