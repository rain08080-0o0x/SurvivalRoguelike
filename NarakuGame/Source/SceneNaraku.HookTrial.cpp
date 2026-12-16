#include "SceneNarakuImplementation.h"

using namespace SceneNarakuImplementation;

namespace
{
    // HookRange は Hook 範囲を保持し、条件を満たすか判定するために使う。
    constexpr float HookRange = 12.0f;
    // HookSpeed は Hook 速度を保持し、関連する処理で状態や値を参照するために使う。
    constexpr float HookSpeed = 11.0f;
    // PlayerRadius は プレイヤー 半径を保持し、条件を満たすか判定するために使う。
    constexpr float PlayerRadius = 0.30f;
    // PlayerHeight は プレイヤー 高さを保持し、条件を満たすか判定するために使う。
    constexpr float PlayerHeight = 1.40f;
}

// フック Trialを開始する。
void SceneNaraku::StartHookTrial()
{
    m_hookTrial = true;
    m_mode = Mode::Explore;
    m_runtimeMap = {};
    m_currentAreaIndex = -1;
    m_player.hp = GetMaxHp();
    m_player.stamina = GetMaxStamina();
    m_player.mental = GetMaxMental();

    // make 床を用意する。
    // makeFloor は make 床を保持し、関連する処理で状態や値を参照するために使う。
    auto makeFloor = [](int id, float depth, float height, float centerZ, int rows)
    {
        // layer は レイヤーを保持し、処理結果として呼び出し元へ返す。
        NarakuMap::TerrainLayer layer;
        layer.id = id;
        layer.layerDepth = depth;
        layer.baseWorldY = height;
        layer.center = { 0.0f, centerZ };
        layer.gridWidth = 19;
        layer.gridHeight = rows;
        layer.groundTextureId = id;
        layer.heights.resize(19 * rows);
        layer.vertexEnabled.resize(19 * rows, 1);
        layer.cellAttributeFlags.resize(18 * (rows - 1));
        return layer;
    };
    // upper は makeFloor から取得した upper。後続処理を続けられるか判定するために使う。
    auto upper = makeFloor(1, 0.0f, 0.0f, 0.5f, 14);

    // zが14未満の範囲を順に処理する。各回で upper.heights[z * 19 + x]を更新する。upper.cellAttributeFlags[z * 18 + x]を更新する。
    // z は Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int z = 0; z < 14; ++z)
    {
        // rampY は ramp Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float rampY = -0.5f * std::min(8, std::max(0, z - 4));

        // xが3以下の範囲を順に処理する。各回で upper.heights[z * 19 + x]を更新する。
        // x は X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int x = 0; x <= 3; ++x) upper.heights[z * 19 + x] = rampY;
        if (z >= 4 && z < upper.gridHeight - 1)
            // xが18未満の範囲を順に処理する。各回で upper.cellAttributeFlags[z * 18 + x]を更新する。
            // x は X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int x = 3; x < 18; ++x)
                upper.cellAttributeFlags[z * 18 + x] = NarakuMap::CellAttributeRemoved;
    }

    // lower は makeFloor から取得した lower。後続の計算や参照に使う。
    auto lower = makeFloor(2, 4.0f, -4.0f, 1.0f, 15);
    m_runtimeMap.terrainLayers = { std::move(upper), std::move(lower) };
    m_runtimeMap.playerStartPoint = { { 0.0f, -4.0f }, 1 };
    m_runtimeMap.returnPoint = m_runtimeMap.playerStartPoint;
    m_runtimeMap.floorWalkConnections.push_back({ { -7.5f, 6.5f }, { -7.5f, 7.5f }, 1, 2 });
    // 下段の手前は上段が天井になり、奥は上空が開けています。
    m_runtimeMap.ropes.push_back({ { 2.0f, -2.5f }, { 2.0f, -2.5f }, 1, 2 });
    // mine は mineを作業値として保持し、処理中に更新する。
    NarakuMap::MiningPoint mine;
    mine.xz = { 2.0f, 3.0f };
    mine.layerId = 2;
    mine.discovered = true;
    m_runtimeMap.miningPoints.push_back(mine);
    BuildCurrentAreaRuntime(true);
    m_player.previousWorldY = m_player.feetWorldY;
    m_hookTrialAnchors = {{ { { 0.0f, 0.0f, -2.6f }, 1 }, { { 0.0f, -4.0f, 0.5f }, 2 } }};

    // push_backを処理する。
    m_groundRelics.push_back({ CreateRelic(RelicType::CashLow, u8"光る小型遺物（仮）"), { -1.5f, 2.0f }, 4.0f });
    m_groundRelics.push_back({ CreateRelic(RelicType::Unique, u8"大型遺物（仮）"), { 2.0f, 4.0f }, 4.0f });
    m_enemies.clear();

    // { Vec2{ 4.0f, 3.0f }, Vec2{ -1.5f, 4.5f } }の要素数分を順に処理する。各回で enemy.posを更新する。enemy.depthを更新する。
    for (const Vec2 position : { Vec2{ 4.0f, 3.0f }, Vec2{ -1.5f, 4.5f } })
    {
        // enemy は 敵を作業値として保持し、処理中に更新する。
        EnemyState enemy;
        enemy.pos = enemy.spawnPos = position;
        enemy.depth = 4.0f;
        enemy.feetWorldY = enemy.peakFeetWorldY = -4.0f;
        enemy.hp = enemy.maxHp = position.x > 0.0f ? 30.0f : 90.0f;
        m_enemies.push_back(enemy);
    }

    RebuildEnemyBillboardBatch();
}

// フック Trial Segment Clearに該当するか判定する。
bool SceneNaraku::IsHookTrialSegmentClear(
    const DirectX::XMFLOAT3& from, const DirectX::XMFLOAT3& to) const
{
    // dx は dxを保持し、sqrt に渡すときに使う。
    const float dx = to.x - from.x;
    // dy は dyを保持し、sqrt に渡すときに使う。
    const float dy = to.y - from.y;
    // dz は dzを保持し、sqrt に渡すときに使う。
    const float dz = to.z - from.z;
    const int steps = std::max(1, static_cast<int>(std::ceil(std::sqrt(dx * dx + dy * dy + dz * dz) / 0.12f)));
    const Vec2 offsets[] = { {}, { PlayerRadius, 0 }, { -PlayerRadius, 0 },
        { 0, PlayerRadius }, { 0, -PlayerRadius } };
    // iがsteps以下の範囲を順に処理する。
    for (int i = 1; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / steps;
        // pos は 位置を保持し、条件を満たすか判定するために使う。
        const Vec2 pos{ from.x + dx * t, from.z + dz * t };
        // feet は 足元のワールド座標。床への着地と移動先の判定に使う。
        const float feet = from.y + dy * t;

        if (IntersectsEnvironmentCollider(pos, feet, PlayerRadius, PlayerHeight)) return false;
        // m_runtimeMap.terrainLayersの要素数分を順に処理する。
        for (const auto& layer : m_runtimeMap.terrainLayers)
        {
            if (layer.previewOnly) continue;
            // offsetsの要素数分を順に処理する。
            for (const auto& offset : offsets)
            {
                // sample は Add から取得した sample。後続処理を続けられるか判定するために使う。
                const Vec2 sample = Add(pos, offset);
                // x は X座標を保持し、条件を満たすか判定するために使う。 z は Z座標を保持し、条件を満たすか判定するために使う。
                int x, z;
                // fx は fxを保持し、条件を満たすか判定するために使う。 fz は fzを保持し、条件を満たすか判定するために使う。
                float fx, fz;

                if (!TryGetLayerCellAt(layer, sample, x, z, fx, fz)) continue;
                // flags は GetCellAttributeFlags から取得した フラグ。後続処理を続けられるか判定するために使う。
                const auto flags = NarakuMap::GetCellAttributeFlags(layer, x, z);

                if ((flags & (NarakuMap::CellAttributeHole | NarakuMap::CellAttributeRemoved)) != 0) continue;
                // y は GetGroundWorldY から取得した Y座標。後続処理を続けられるか判定するために使う。
                const float y = GetGroundWorldY(sample, layer.layerDepth, layer.id);

                if (y > feet + 0.04f && y < feet + PlayerHeight) return false;
                if ((flags & NarakuMap::CellAttributeBlocked) != 0 && std::fabs(y - feet) < PlayerHeight) return false;
            }
        }
    }

    return true;
}

// フック Trial 移動の状態を進める。
bool SceneNaraku::UpdateHookTrialMovement(float dt)
{
    // trigger は triggerのフラグ。条件分岐の切り替えに使う。
    const bool trigger = IsActionHookTrialTrigger();

    if (m_hookPulling && (trigger || IsActionJumpTrigger() || m_player.knockbackTimer > 0.0f))
    {
        m_hookPulling = false;
        m_hookAim = -1;
        return false;
    }

    // fromを用意する。
    // from は fromを保持し、条件を満たすか判定するために使う。
    const DirectX::XMFLOAT3 from{ m_player.pos.x, m_player.feetWorldY, m_player.pos.y };

    if (!m_hookPulling)
    {
        m_hookAim = -1;

        if (m_player.attackTimer > 0.0f || m_player.stepTimer > 0.0f ||
            m_player.knockbackTimer > 0.0f || m_miningIndex >= 0) return false;
        // right は rightを保持し、GetActionMoveVector に渡すときに使う。 forward は forwardを保持し、GetActionMoveVector に渡すときに使う。
        float right = 0.0f, forward = 0.0f;
        GetActionMoveVector(right, forward);
        // directed は directedのフラグ。条件分岐の切り替えに使う。
        const bool directed = right * right + forward * forward > 0.01f;
        const Vec2 heading = directed
            ? Normalize(Add(Mul(GetCameraRight(), right), Mul(GetCameraForward(), forward)))
            : Vec2{};
        // pitch は 上下角を保持し、cos に渡すときに使う。
        const float pitch = DirectX::XMConvertToRadians(35.264f) - m_cameraPitch;
        // best は bestを保持し、条件を満たすか判定するために使う。
        float best = -HookRange;

        // iがstatic_cast<int>(m_hookTrialAnchors.size())未満の範囲を順に処理する。各回で フック Aimを更新する。bestを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int i = 0; i < static_cast<int>(m_hookTrialAnchors.size()); ++i)
        {
            const auto& target = m_hookTrialAnchors[i].landing;
            // x は X座標を保持し、sqrt に渡すときに使う。 y は Y座標を保持し、条件を満たすか判定するために使う。 z は Z座標を保持し、sqrt に渡すときに使う。
            const float x = target.x - from.x, y = target.y - from.y, z = target.z - from.z;
            // distance は sqrt から取得した 距離。後続処理を続けられるか判定するために使う。
            const float distance = std::sqrt(x * x + y * y + z * z);

            if (distance < 0.7f || distance > HookRange || (!directed && y < 0.5f)) continue;
            // score は スコアを保持し、条件を満たすか判定するために使う。
            const float score = directed
                ? ((x * heading.x + z * heading.y) * std::cos(pitch) + y * std::sin(pitch)) / distance
                : -distance;
            if ((directed && score < 0.55f) || score <= best) continue;
            // 上りは床の縁より高く引き上げ、下りは足場の外へ出てから降ろします。
            const float clearance = target.y > from.y ? target.y + 0.35f : from.y;
            // rise は riseを保持し、条件を満たすか判定するために使う。
            const DirectX::XMFLOAT3 rise{ from.x, clearance, from.z };
            // cross は crossを保持し、条件を満たすか判定するために使う。
            const DirectX::XMFLOAT3 cross{ target.x, clearance, target.z };

            if (!IsHookTrialSegmentClear(from, rise) || !IsHookTrialSegmentClear(rise, cross) ||
                !IsHookTrialSegmentClear(cross, target)) continue;
            m_hookAim = i;
            best = score;
            m_hookPath = { rise, cross, target };
        }

        if (!trigger) return false;
        if (m_hookAim < 0)
        {
            ShowCenterNotification(u8"掛けられる足場がありません。");
            return false;
        }

        m_hookPulling = true;
        m_hookDestination = m_hookAim;
        m_hookPathIndex = 0;
        m_activeRope = -1;
        m_player.onRope = false;
        m_player.grounded = false;
        m_player.verticalSpeed = 0.0f;
        m_player.airTime = 0.0f;
        m_player.blockedCellAirTime = 0.0f;
        m_player.blockedCellVelocity = {};
    }

    // & waypointを用意する。
    const auto& waypoint = m_hookPath[m_hookPathIndex];
    // x は X座標を保持し、sqrt に渡すときに使う。 y は Y座標を保持し、条件を満たすか判定するために使う。 z は Z座標を保持し、sqrt に渡すときに使う。
    const float x = waypoint.x - from.x, y = waypoint.y - from.y, z = waypoint.z - from.z;
    // distance は sqrt から取得した 距離。後続処理を続けられるか判定するために使う。
    const float distance = std::sqrt(x * x + y * y + z * z);
    // portion は portionを保持し、条件を満たすか判定するために使う。
    const float portion = distance <= HookSpeed * dt ? 1.0f : HookSpeed * dt / distance;
    // next は 次を保持し、条件を満たすか判定するために使う。
    const DirectX::XMFLOAT3 next{ from.x + x * portion, from.y + y * portion, from.z + z * portion };

    if (!IsHookTrialSegmentClear(from, next))
    {
        m_hookPulling = false;
        m_hookAim = -1;
        return false;
    }

    m_player.pos = { next.x, next.z };
    m_player.feetWorldY = next.y;
    m_player.peakFeetWorldY = std::max(m_player.peakFeetWorldY, next.y);
    m_lastFrameRunning = false;
    m_lastFrameRopeMoving = false;
    m_lastFrameMovementDistance = Distance({ from.x, from.z }, m_player.pos);

    if (portion == 1.0f && ++m_hookPathIndex == static_cast<int>(m_hookPath.size()))
    {
        // layerId は レイヤー IDを保持し、FindLayerIndexById に渡すときに使う。
        const int layerId = m_hookTrialAnchors[m_hookDestination].layerId;
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const int index = NarakuMap::FindLayerIndexById(m_runtimeMap, layerId);
        m_player.floorLayerId = layerId;
        m_player.depth = m_runtimeMap.terrainLayers[index].layerDepth;
        m_player.grounded = true;
        m_player.peakFeetWorldY = next.y;
        m_hookPulling = false;
        m_hookAim = -1;
    }

    return true;
}

// フック Trial Aimを描画する。
void SceneNaraku::DrawHookTrialAim(
    const DirectX::XMFLOAT4X4& view, const DirectX::XMFLOAT4X4& projection) const
{
    using namespace DirectX;
    // viewport は GetMainViewport から取得した viewport。AddText に渡すときに使う。
    const auto* viewport = ImGui::GetMainViewport();
    // draw は GetForegroundDrawList から取得した draw。後続の計算や参照に使う。
    auto* draw = ImGui::GetForegroundDrawList();
    // prompt は GetActionPromptText から取得した prompt。後続の計算や参照に使う。
    const auto prompt = InputConfig::GetInstance().GetActionPromptText(
        GameAction::HookTrial, GetLastActiveDevice(), IsUsingDirectInput());
    // hint は hintを保持し、AddText に渡すときに使う。
    const std::string hint = prompt + u8" フック（方向入力で狙う／再入力で解除）";
    draw->AddText({ viewport->WorkPos.x + 24, viewport->WorkPos.y + viewport->WorkSize.y - 34 },
        IM_COL32_WHITE, hint.c_str());
    // targetIndex は 対象 インデックスを保持し、配列や一覧の参照位置を指定する。
    const int targetIndex = m_hookPulling ? m_hookDestination : m_hookAim;

    if (targetIndex < 0) return;
    // viewMatrix は XMMatrixTranspose から取得した ビュー Matrix。後続処理を続けられるか判定するために使う。
    const auto viewMatrix = XMMatrixTranspose(XMLoadFloat4x4(&view));
    // projectionMatrix は XMMatrixTranspose から取得した projectionMatrix。XMVector3Project に渡すときに使う。
    const auto projectionMatrix = XMMatrixTranspose(XMLoadFloat4x4(&projection));
    // project は projectを保持し、条件を満たすか判定するために使う。
    const auto project = [&](const XMFLOAT3& world, ImVec2& out)
    {
        // point は XMLoadFloat3 から取得した 地点。後続処理を続けられるか判定するために使う。
        const auto point = XMLoadFloat3(&world);

        if (XMVectorGetZ(XMVector3TransformCoord(point, viewMatrix)) <= 0.1f) return false;
        // screen は screenを保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 screen;
        XMStoreFloat3(&screen, XMVector3Project(point, viewport->WorkPos.x, viewport->WorkPos.y,
            viewport->WorkSize.x, viewport->WorkSize.y, 0.0f, 1.0f,
            projectionMatrix, viewMatrix, XMMatrixIdentity()));
        out = { screen.x, screen.y };
        return true;
    };
    // target は 対象を保持し、条件を満たすか判定するために使う。
    ImVec2 target;

    if (!project(m_hookTrialAnchors[targetIndex].landing, target)) return;
    // color は IM_COL32 から取得した 色。AddCircle に渡すときに使う。
    const auto color = IM_COL32(120, 235, 250, 255);
    draw->AddCircle(target, 9.0f, color, 16, 2.0f);
    // player は プレイヤーを保持し、条件を満たすか判定するために使う。
    ImVec2 player;

    if (m_hookPulling && project({ m_player.pos.x, m_player.feetWorldY + 1.0f, m_player.pos.y }, player))
        draw->AddLine(player, target, color, 2.0f);
}
