/**
 * @file SceneNaraku.Rendering.cpp
 * @brief フィールド、モデル、HUD、およびデバッグ表示を実装します。
 *
 * SceneNarakuImplementation.h の内部定数と乱数状態を共有して実装します。
 */

#include "SceneNarakuImplementation.h"
#include "WebTerrainLoadingIndicator.h"

using namespace SceneNarakuImplementation;

namespace
{
    // Web 地形 Fog 色を取得する。
    DirectX::XMFLOAT4 GetWebTerrainFogColor(float height, float firstLayerBoundary)
    {
        using namespace DirectX;
        // forestTint は forestTintを保持し、XMLoadFloat4 に渡すときに使う。
        const XMFLOAT4 forestTint{0.07f, 0.12f, 0.08f, 1.0f};

        if (height >= firstLayerBoundary)
        {
            // skyTint は skyTintを保持し、XMLoadFloat4 に渡すときに使う。
            const XMFLOAT4 skyTint{0.50f, 0.72f, 0.89f, 1.0f};
            // t は tを保持し、XMVectorLerp に渡すときに使う。
            const float t = std::min(1.0f, (height - firstLayerBoundary) / 4.0f);
            // color は 色を保持し、処理結果として呼び出し元へ返す。
            XMFLOAT4 color;
            XMStoreFloat4(&color, XMVectorLerp(XMLoadFloat4(&forestTint), XMLoadFloat4(&skyTint),
                t * t * (3.0f - 2.0f * t)));
            return color;
        }

        struct EnvironmentTint
        {
            /// height は 高さを保持し、条件を満たすか判定するために使う。
            float height;
            /// color は 色を保持し、処理結果として呼び出し元へ返す。
            DirectX::XMFLOAT4 color;
        };
        // tints は tintsを保持し、配列や一覧の参照位置を指定する。
        static const EnvironmentTint tints[] = {
            {   0.0f, forestTint }, // 第二層の森
            {-120.0f, {0.08f, 0.10f, 0.12f, 1.0f} }, // 第三層の岩壁
            {-290.0f, {0.08f, 0.13f, 0.11f, 1.0f} }, // 第四層の段丘
            {-385.0f, {0.06f, 0.10f, 0.15f, 1.0f} }, // 第五層の湖
        };

        // 条件 (height >= tints[0].height) を確認する。
        if (height >= tints[0].height) return tints[0].color;
        // tintsの要素数分を順に処理する。各回で XMStoreFloat4を処理する。
        for (std::size_t i = 1; i < _countof(tints); ++i)
        {
            if (height < tints[i].height) continue;
            const auto& upper = tints[i - 1];
            const auto& lower = tints[i];
            // t は tを保持し、XMVectorLerp に渡すときに使う。
            const float t = (upper.height - height) / (upper.height - lower.height);
            // color は 色を保持し、処理結果として呼び出し元へ返す。
            DirectX::XMFLOAT4 color;
            DirectX::XMStoreFloat4(&color, DirectX::XMVectorLerp(
                DirectX::XMLoadFloat4(&upper.color), DirectX::XMLoadFloat4(&lower.color), t));
            return color;
        }

        return tints[_countof(tints) - 1].color;
    }
}

// Screen_Fadeを描画する。
void SceneNaraku::DrawScreenFade() const
{
    if (m_screenFadeAlpha <= 0.0f) return;
    // viewport は GetMainViewport から取得した viewport。GetForegroundDrawList に渡すときに使う。
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    // maximum は 最大を保持し、AddRectFilled に渡すときに使う。
    const ImVec2 maximum(
        viewport->Pos.x + viewport->Size.x,
        viewport->Pos.y + viewport->Size.y);
    // normalizedAlpha は normalizedAlphaを保持し、round に渡すときに使う。
    const float normalizedAlpha = std::max(0.0f, std::min(1.0f, m_screenFadeAlpha));
    // alpha は alphaを保持し、IM_COL32 に渡すときに使う。
    const int alpha = static_cast<int>(std::round(normalizedAlpha * 255.0f));
    ImGui::GetForegroundDrawList(viewport)->AddRectFilled(
        viewport->Pos,
        maximum,
        IM_COL32(0, 0, 0, alpha));
}

// フィールド Guideを描画する。
void SceneNaraku::DrawFieldGuide()
{
    // now は GetTime から取得した now。後続処理を続けられるか判定するために使う。
    const double now = ImGui::GetTime();

    if (m_mode != Mode::Explore && m_mode != Mode::Surface)
    {
        m_lastUpperLoad = m_player.upperLoad;
        return;
    }

    // 条件 (m_mode == Mode::Explore && m_player.upperLoad > m_lastUpperLoad && now - m_upperL など を確認する。
    if (m_mode == Mode::Explore && m_player.upperLoad > m_lastUpperLoad && now - m_upperLoadChangedAt > 0.5)
        m_upperLoadChangedAt = now;
    m_lastUpperLoad = m_player.upperLoad;
    // viewport は GetMainViewport から取得した viewport。AddRect に渡すときに使う。
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    // pulse は pulseを保持し、条件を満たすか判定するために使う。
    const float pulse = static_cast<float>(1.0 - (now - m_upperLoadChangedAt) / 0.35);

    if (m_mode == Mode::Explore && pulse > 0.0f)
    {
        // end は 終了を保持し、AddRect に渡すときに使う。
        const ImVec2 end(viewport->WorkPos.x + viewport->WorkSize.x, viewport->WorkPos.y + viewport->WorkSize.y);
        ImGui::GetBackgroundDrawList()->AddRect(viewport->WorkPos, end,
            IM_COL32(210, 66, 55, static_cast<int>(90 * pulse)), 0.0f, 0, 8.0f);
    }

    const char* interaction = nullptr;

    if (m_mode == Mode::Explore && CanInteractInField())
    {
        DirectX::XMFLOAT3 marker{};
        const auto ropeGrab = FindRopeGrabTarget(marker);

        if (m_webClimbing)
            interaction = u8"壁から手を離す";
        else if (const auto* facility = FindNearbyWebTerrainFacility())
            interaction = facility->Label();
        else if (ropeGrab == RopeGrabKind::Web)
            interaction = u8"固定ロープにつかまる";
        else if (ropeGrab == RopeGrabKind::Falling)
            interaction = u8"落下中にロープをつかむ";
        else if (ropeGrab == RopeGrabKind::Nearby)
            interaction = u8"ロープにつかまる";
        else if (!(m_webTerrainTrial && m_player.onRope) && !FindNearbyInteractableBase())
        {
            const int gateIndex = FindNearbyLayerGateIndex();

            if (gateIndex >= 0)
            {
                const auto& gate = m_layerGates[static_cast<std::size_t>(gateIndex)];
                const int destination = gate.destinationAreaIndex;

                if (!gate.disabled && destination >= 0)
                {
                    const bool ready = gate.previewReady ||
                        (destination < static_cast<int>(m_areas.size()) && m_areas[destination].generated);
                    interaction = ready ? u8"層間口から進む" : u8"層間口を調べる";
                }
            }
            else if (CanOpenReturnConfirmation())
                interaction = u8"帰還門を使う";
            else if (m_webCampaign && !m_webDiveActive && IsNearWebReturnGate())
                interaction = u8"潜行準備を開く";
            else
            {
                NarakuTerrain::ClimbWall wall;

                if (FindWebClimbGrip(wall)) interaction = u8"壁につかまる";
            }
        }
    }

    // ステップを用意する。
    // step は ステップを保持し、条件を満たすか判定するために使う。
    int step = -1;
#if !defined(NARAKU_EDITOR_BUILD)
    if (!m_firstReturnComplete && !m_webTerrainTrial)
    {
        if (m_mode == Mode::Surface) step = 0;
        else if (m_pendingDiveDepth == 1)
        {
            // foundRelic は foundRelicのフラグ。対象の状態を表すために使う。
            const bool foundRelic = std::any_of(m_inventory.begin(), m_inventory.end(),
                [](const RelicItem& item) { return !item.stabilized; });
            // 帰還門までの距離に関係なく、今のエリアで帰還できるかで案内を選ぶ。
            const bool canReturnFromArea = m_hookTrial || (m_currentAreaIndex >= 0 &&
                m_currentAreaIndex < static_cast<int>(m_areas.size()) && m_areas[m_currentAreaIndex].canReturn);
            step = foundRelic ? (canReturnFromArea ? 2 : 3) : 1;
        }
    }
#endif
    if (step != m_lastGuideStep)
    {
        m_lastGuideStep = step;
        m_guideChangedAt = now;
    }

    // showWebRoute は show Web 経路のフラグ。条件分岐の切り替えに使う。
    const bool showWebRoute = m_webTerrainTrial && m_mode == Mode::Explore && !m_webTerrainLandings.empty();

    if (step < 0 && !interaction && !showWebRoute) return;

    // promptを用意する。
    // prompt は promptを保持し、TextWrapped に渡すときに使う。
    const auto prompt = [](GameAction action)
    {
        return InputConfig::GetInstance().GetActionPromptText(action, GetLastActiveDevice(), IsUsingDirectInput());
    };
    // width は 幅を保持し、ImVec2 に渡すときに使う。
    constexpr float width = 308.0f;
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - 18.0f,
        viewport->WorkPos.y + 108.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(width, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.92f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.057f, 0.06f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.70f, 0.47f, 0.28f, 0.80f));

    if (ImGui::Begin("##FieldGuide", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize))
    {
        if (showWebRoute)
        {
            if (IsWebTerrainSurface(m_player.feetWorldY)) ImGui::TextUnformatted(u8"地上");
            else ImGui::Text(m_webCampaign ? u8"第%d層 / 5層" : u8"Web地形試作  第%d層 / 5層", GetCurrentDepth());
            // nearest は min_element から取得した nearest。Sub に渡すときに使う。
            const auto nearest = std::min_element(m_webTerrainLandings.begin(), m_webTerrainLandings.end(),
                [&](const auto& a, const auto& b) {
                    return Distance(m_player.pos, {a.x, a.z}) + std::fabs(m_player.feetWorldY - a.y) <
                        Distance(m_player.pos, {b.x, b.z}) + std::fabs(m_player.feetWorldY - b.y);
                });
            // offset は Sub から取得した オフセット。Dot に渡すときに使う。
            const Vec2 offset = Sub({nearest->x, nearest->z}, m_player.pos);
            // forward は Dot から取得した forward。fabs に渡すときに使う。
            const float forward = Dot(offset, GetCameraForward());
            // right は Dot から取得した right。fabs に渡すときに使う。
            const float right = Dot(offset, GetCameraRight());
            // direction は 方向を保持し、Text に渡すときに使う。
            const char* direction = std::fabs(forward) >= std::fabs(right)
                ? (forward >= 0 ? u8"前" : u8"後ろ") : (right >= 0 ? u8"右" : u8"左");
            if (m_player.onRope) ImGui::TextUnformatted(u8"上・下の移動入力でロープを昇降");
            else if (!interaction)
            {
                ImGui::Text(u8"固定ロープまで %s %.0f m", direction, Distance({}, offset));
                // vertical は verticalを保持し、条件を満たすか判定するために使う。
                const float vertical = nearest->y - m_player.feetWorldY;

                if (std::fabs(vertical) > 2.0f)
                    ImGui::Text(u8"高さは %s %.0f m", vertical > 0 ? u8"上" : u8"下", std::fabs(vertical));
            }
        }

        if (step >= 0)
        {
            // accent は accentを保持し、ImVec4 に渡すときに使う。
            const float accent = std::max(0.0f, 1.0f - static_cast<float>(now - m_guideChangedAt) * 2.0f);
            ImGui::TextColored(ImVec4(0.79f + accent * 0.20f, 0.62f + accent * 0.18f, 0.44f, 1.0f),
                u8"初めての探窟");
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.94f, 0.90f, 0.81f, 1.0f));

            if (step == 0) ImGui::TextWrapped(u8"奈落塔入口へ行き、%s で潜行先を選ぶ。", prompt(GameAction::Interact).c_str());
            if (step == 1) ImGui::TextWrapped(u8"採掘地点を見つけ、%s で採掘して遺物を拾う。", prompt(GameAction::Interact).c_str());
            if (step == 2) ImGui::TextWrapped(u8"%s で地図を開き、青白い帰還門へ戻る。", prompt(GameAction::MenuMap).c_str());
            if (step == 3) ImGui::TextWrapped(u8"帰還門は潜行開始エリアにある。地図で接続を確認して戻る。");
            ImGui::PopStyleColor();
        }

        if (interaction)
        {
            if (step >= 0) ImGui::Separator();
            ImGui::TextColored(ImVec4(1.0f, 0.77f, 0.47f, 1.0f), "%s %s",
                prompt(GameAction::Interact).c_str(), interaction);
        }
    }

    ImGui::End();
    ImGui::PopStyleColor(2);
}

// Web 地形 Meshesを描画する。
void SceneNaraku::DrawWebTerrainMeshes(const DirectX::XMFLOAT4X4& view, const DirectX::XMFLOAT4X4& projection)
{
    if (!m_webTerrainTrial) return;
    using namespace DirectX;
    // closest は closestを保持し、条件を満たすか判定するために使う。
    const auto closest = [](float value, float low, float high) { return std::max(low, std::min(high, value)); };
    const auto origin = GetWebTerrainViewOrigin();
    // matrices は matricesを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 matrices[3];
    XMStoreFloat4x4(&matrices[0], XMMatrixIdentity());
    matrices[1] = view;
    matrices[2] = projection;
    ShaderList::SetWVP(matrices);
    // clip は XMMatrixTranspose から取得した clip。後続の計算や参照に使う。
    const XMMATRIX clip = XMMatrixTranspose(
        XMMatrixTranspose(XMLoadFloat4x4(&view)) * XMMatrixTranspose(XMLoadFloat4x4(&projection)));
    // sidePlanes は sidePlanesを保持し、条件を満たすか判定するために使う。
    const XMVECTOR sidePlanes[] = {
        clip.r[3] + clip.r[0], clip.r[3] - clip.r[0], clip.r[3] + clip.r[1],
        clip.r[3] - clip.r[1], clip.r[2], clip.r[3] - clip.r[2]
    };
    ApplySceneLighting();
    // terrain は 地形を保持し、SetMaterial に渡すときに使う。
    Model::Material terrain{};
    terrain.diffuse = {1, 1, 1, 1};
    ShaderList::SetMaterial(terrain, true);
    ShaderList::GetVS(ShaderList::VS_WORLD)->Bind();
    ShaderList::GetPS(ShaderList::PS_LAMBERT)->Bind();
    SetCullingMode(D3D11_CULL_NONE);

    // web 地形 Meshesの要素数分を順に処理する。各回で 描画を処理する。
    for (const auto& chunk : m_webTerrainMeshes)
    {
        if (!chunk.buffer) continue;
        if (!IsInWebTerrainRange(closest(origin.x, chunk.min.x, chunk.max.x),
            closest(origin.y, chunk.min.y, chunk.max.y),
            closest(origin.z, chunk.min.z, chunk.max.z)))
            continue;

        // outsideを用意する。
        // outside は outsideを保持し、条件を満たすか判定するために使う。
        const auto outside = [&](FXMVECTOR plane) {
            // farthest は XMVectorSet から取得した farthest。処理結果として呼び出し元に返す。
            const auto farthest = XMVectorSet(
                XMVectorGetX(plane) >= 0.0f ? chunk.max.x : chunk.min.x,
                XMVectorGetY(plane) >= 0.0f ? chunk.max.y : chunk.min.y,
                XMVectorGetZ(plane) >= 0.0f ? chunk.max.z : chunk.min.z, 1.0f);
            return XMVectorGetX(XMVector4Dot(plane, farthest)) < 0.0f;
        };

        if (!std::any_of(std::begin(sidePlanes), std::end(sidePlanes), outside))
            chunk.buffer->Draw();
    }

    SetCullingMode(D3D11_CULL_BACK);
}

// Web 地形 Ropesを描画する。
void SceneNaraku::DrawWebTerrainRopes() const
{
    if (!m_webTerrainTrial) return;
    const auto origin = GetWebTerrainViewOrigin();
    using namespace DirectX;
    // identity は identityを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 identity;
    XMStoreFloat4x4(&identity, XMMatrixIdentity());
    Geometory::SetWorld(identity);
    // ropeColor は ロープ 色を保持し、AddLine に渡すときに使う。
    const XMFLOAT4 ropeColor{0.87f, 0.61f, 0.24f, 1.0f};

    // web 地形 Ropesの要素数分を順に処理する。各回で 線を加える。
    for (const auto& rope : m_webTerrainRopes)
    {
        // rope.pointsの要素数分を順に処理する。各回で 線を加える。
        for (std::size_t i = 1; i < rope.points.size(); ++i)
        {
            // a は aを保持し、条件を満たすか判定するために使う。 b は bを保持し、AddLine に渡すときに使う。
            const auto a = rope.points[i - 1], b = rope.points[i];
            // dx は dxを保持し、条件を満たすか判定するために使う。 dy は dyを保持し、条件を満たすか判定するために使う。 dz は dzを保持し、条件を満たすか判定するために使う。
            const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
            const float length2 = dx * dx + dy * dy + dz * dz;
            // t は tを保持し、条件を満たすか判定するために使う。
            const float t = std::max(0.0f, std::min(1.0f, ((origin.x - a.x) * dx +
                (origin.y - a.y) * dy + (origin.z - a.z) * dz) / length2));
            if (!IsInWebTerrainRange(a.x + t * dx, a.y + t * dy, a.z + t * dz)) continue;
            // {-0.04f, 0.0f, 0.04f}の要素数分を順に処理する。各回で 線を加える。
            for (float offset : {-0.04f, 0.0f, 0.04f})
                Geometory::AddLine({a.x + offset, a.y + 1.25f, a.z}, {b.x + offset, b.y + 1.25f, b.z}, ropeColor);
        }
    }

    // web 地形 Landingsの要素数分を順に処理する。各回で 線を加える。
    for (const auto& landing : m_webTerrainLandings)
        if (IsInWebTerrainRange(landing.x, landing.y, landing.z))
            Geometory::AddLine({landing.x, landing.y, landing.z}, {landing.x, landing.y + 1.25f, landing.z}, ropeColor);
    Geometory::DrawLines();
}

// Web 地形 Facilitiesを描画する。
void SceneNaraku::DrawWebTerrainFacilities(const DirectX::XMFLOAT4X4& view,
    const DirectX::XMFLOAT4X4& projection) const
{
    const auto origin = GetWebTerrainViewOrigin();
    if (m_mode != Mode::Explore || !IsWebTerrainSurface(origin.y)) return;

    using namespace DirectX;
    // viewProjection は ビュー Projectionを保持し、XMVector4Transform に渡すときに使う。
    const auto viewProjection = XMMatrixTranspose(XMLoadFloat4x4(&view)) *
        XMMatrixTranspose(XMLoadFloat4x4(&projection));
    // viewport は GetMainViewport から取得した viewport。GetBackgroundDrawList に渡すときに使う。
    auto* viewport = ImGui::GetMainViewport();
    // draw は GetBackgroundDrawList から取得した draw。後続の計算や参照に使う。
    auto* draw = ImGui::GetBackgroundDrawList(viewport);

    // web 地形 Facilitiesの要素数分を順に処理する。各回で Rect_Filledを加える。Textを加える。
    for (const auto& facility : m_webTerrainFacilities)
    {
        const auto& point = facility.entrance;

        if (Distance({origin.x, origin.z}, {point.x, point.z}) > 40.0f) continue;
        // clip は XMVector4Transform から取得した clip。後続処理を続けられるか判定するために使う。
        const auto clip = XMVector4Transform(XMVectorSet(point.x, point.y + 2.4f, point.z, 1), viewProjection);
        // w は XMVectorGetW から取得した w。後続処理を続けられるか判定するために使う。
        const float w = XMVectorGetW(clip);

        if (w <= 0.1f || XMVectorGetZ(clip) > w) continue;
        // x は X座標を保持し、条件を満たすか判定するために使う。 y は Y座標を保持し、条件を満たすか判定するために使う。
        const float x = XMVectorGetX(clip) / w, y = XMVectorGetY(clip) / w;

        if (std::fabs(x) > 1.0f || std::fabs(y) > 1.0f) continue;
        // label は Label から取得した label。CalcTextSize に渡すときに使う。
        const char* label = facility.Label();
        // size は CalcTextSize から取得した サイズ。ImVec2 に渡すときに使う。
        const ImVec2 size = ImGui::CalcTextSize(label);
        // pos は 位置を保持し、条件を満たすか判定するために使う。
        const ImVec2 pos(viewport->Pos.x + (x * 0.5f + 0.5f) * viewport->Size.x - size.x * 0.5f,
            viewport->Pos.y + (0.5f - y * 0.5f) * viewport->Size.y);
        draw->AddRectFilled(ImVec2(pos.x - 8, pos.y - 3),
            ImVec2(pos.x + size.x + 8, pos.y + size.y + 3), IM_COL32(8, 17, 28, 235), 4.0f);
        draw->AddText(pos, IM_COL32(255, 234, 185, 255), label);
    }
}

// Exploration_Helpを描画する。
void SceneNaraku::DrawExplorationHelp()
{
    // actionRow は 操作 行を保持し、関連する処理で状態や値を参照するために使う。
    const auto actionRow = [](const char* label, GameAction action)
    {
        // prompt は GetActionPromptText から取得した prompt。Text に渡すときに使う。
        const auto prompt = InputConfig::GetInstance().GetActionPromptText(action, GetLastActiveDevice(), IsUsingDirectInput());
        ImGui::Text("%s  %s", prompt.c_str(), label);
    };
    ImGui::SetNextWindowPos(ImVec2(160.0f, 80.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(660.0f, 520.0f), ImGuiCond_FirstUseEver);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.07f, 0.064f, 0.065f, 0.98f));

    if (NarakuUi::Begin(u8"探窟手帳##ExplorationHelp", nullptr, ImGuiWindowFlags_NoCollapse))
    {
        if (ImGui::Button(u8"← 設定"))
        {
            m_activeMenuTab = MenuTab::Settings;
            m_inputSettings.OnOpen();
        }

        ImGui::SameLine();

        if (ImGui::Button(u8"地図 →"))
        {
            m_activeMenuTab = MenuTab::Map;
            m_inventoryMapShowingMap = true;
        }

        // accent は accentを保持し、ImVec4 に渡すときに使う。
        const float accent = std::max(0.0f, 1.0f - static_cast<float>(ImGui::GetTime() - m_guideOpenedAt) * 2.0f);
        ImGui::TextColored(ImVec4(0.82f + 0.16f * accent, 0.63f + 0.14f * accent, 0.44f, 1.0f),
            u8"操作と奈落の状態");
        ImGui::Separator();

        if (ImGui::CollapsingHeader(u8"基本操作", ImGuiTreeNodeFlags_DefaultOpen))
        {
            actionRow(u8"前進", GameAction::MoveUp);
            actionRow(u8"後退", GameAction::MoveDown);
            actionRow(u8"左移動", GameAction::MoveLeft);
            actionRow(u8"右移動", GameAction::MoveRight);
            actionRow(u8"調べる・採掘する・施設を利用する", GameAction::Interact);
            actionRow(u8"ジャンプ", GameAction::Jump);
            actionRow(u8"短押しで回避、長押しで走行", GameAction::DashStep);
            actionRow(u8"攻撃", GameAction::Attack);
            actionRow(u8"地図", GameAction::MenuMap);
            actionRow(u8"所持品", GameAction::MenuInventory);
            actionRow(u8"携帯ライトの点灯・消灯（所持品からも操作可能）", GameAction::ToggleLight);
        }

        if (ImGui::CollapsingHeader(u8"帰還と層間移動", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::TextWrapped(u8"青白い帰還門から地上へ戻れる。琥珀色の層間口は上り口・下り口を示す。未調査の層間口は近くで調べてから進む。");
            ImGui::TextWrapped(u8"死亡時に荷物を回収できる深度は階級で決まる。深層へ進む前に保険の警告を確認する。");
        }

        if (ImGui::CollapsingHeader(u8"状態と対処", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::TextWrapped(u8"満腹度が低いとスタミナの消費が増え、最大値も低下する。携帯食料を食べるか、拠点で食事をとる。水分が尽きると視界が狭くなる。水筒や給水所で補給する。");
            ImGui::TextWrapped(u8"奈落活性度が上がると敵の索敵や攻撃が強まる。拾った遺物を手放すと活性度が下がる。");
            ImGui::TextWrapped(u8"上昇負荷は上ると蓄積する。上昇を止めると徐々に減り、発症する効果は深度で異なる。");

            if (!m_webTerrainTrial) actionRow(u8"Lv30以上で短押しは採掘地点感知、長押しは上昇負荷無効化", GameAction::Skill);
        }
    }

    ImGui::End();
    ImGui::PopStyleColor();
}

// web 地形 フレーム Msを更新する。show Web 地形 Timingを更新する。
void SceneNaraku::Draw()
{
    // drawTimer は draw タイマーを保持し、更新時の経過や発動の可否を判定するために使う。
    WebTerrainCpuTimer drawTimer(m_webTerrainTrial ? &m_webTerrainDrawMs : nullptr);
    // drawWebTerrainRange は draw Web 地形 範囲を保持し、関連する処理で状態や値を参照するために使う。
    const auto drawWebTerrainRange = [this] {
        ImGui::SliderFloat(u8"描画・更新距離 (m)", &m_webTerrainRange, 45.0f, 550.0f,
            "%.0f", ImGuiSliderFlags_AlwaysClamp);
    };

    if (m_webTerrainTrial)
    {
        m_webTerrainFrameMs = ImGui::GetIO().DeltaTime * 1000.0f;

        if (ImGui::IsKeyPressed(ImGuiKey_F8,false)) m_showWebTerrainTiming = !m_showWebTerrainTiming;
        if (m_showWebTerrainTiming)
        {
            ImGui::SetNextWindowBgAlpha(.92f);

            if (ImGui::Begin(u8"Web地形 処理時間", &m_showWebTerrainTiming,
                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
            {
                drawWebTerrainRange();
                ImGui::Text(u8"フレーム間隔 %.2f ms", m_webTerrainFrameMs);
                ImGui::Text(u8"探索更新 %.3f ms", m_webTerrainUpdateMs);
                ImGui::Text(u8"  プレイヤー衝突 %.3f ms  敵（衝突込み） %.3f ms",
                    m_webTerrainCollisionMs, m_webTerrainEnemyMs);
                ImGui::Text(u8"描画コマンド準備（CPU） %.3f ms", m_webTerrainDrawMs);
                ImGui::Text(u8"地形の初期ロード %.2f ms", m_webTerrainLoadMs);
            }

            ImGui::End();
        }
    }

    if (m_webTerrainWaiting) DrawWebTerrainLoadingIndicator(m_webTerrainStreamFailed);
#if defined(_DEBUG)
    if (m_webDebugFlight)
    {
        const auto origin = ImGui::GetMainViewport()->WorkPos;
        char label[256];
        std::snprintf(label, sizeof(label), u8"飛行カメラ  X %.2f / Y %.2f / Z %.2f (m)\n"
            u8"F6で解除 / 右クリック中: WASD 移動・Q/E 下降/上昇・Shift 加速",
            m_webDebugFlightEye.x, m_webDebugFlightEye.y, m_webDebugFlightEye.z);
        ImGui::GetForegroundDrawList()->AddText({origin.x + 20.0f, origin.y + 20.0f}, IM_COL32_WHITE, label);
    }
#endif
    NarakuUi::BeginFrame(static_cast<int>(m_mode));

    if (m_mode == Mode::Loading)
    {
        DrawLoadingScreen();
        DrawScreenFade();
        DrawDepthDirectionAnimation();
        return;
    }

    // fade 有効を用意する。
    // fadeActive は fade 有効のフラグ。条件分岐の切り替えに使う。
    const bool fadeActive = m_screenFadePhase != ScreenFadePhase::None;

    if (fadeActive) ImGui::BeginDisabled();

    // デバッグ用3Dフィールドを最初に描画します。
    Draw3DField();

    // 条件 (m_mode == Mode::Explore && m_fullness <= kFullnessCritical) を確認する。
    if (m_mode == Mode::Explore && m_fullness <= kFullnessCritical)
    {
        // viewport は GetMainViewport から取得した viewport。後続の計算や参照に使う。
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        // minimum は 最小を保持し、AddRectFilled に渡すときに使う。
        const ImVec2 minimum = viewport->WorkPos;
        // maximum は 最大を保持し、AddRectFilled に渡すときに使う。
        const ImVec2 maximum(viewport->WorkPos.x + viewport->WorkSize.x, viewport->WorkPos.y + viewport->WorkSize.y);
        // effect は GetBackgroundDrawList から取得した effect。後続の計算や参照に使う。
        ImDrawList* effect = ImGui::GetBackgroundDrawList();
        effect->AddRectFilled(minimum, maximum, IM_COL32(90, 28, 8, 26));
        effect->AddRect(minimum, maximum, IM_COL32(180, 55, 18, 120), 0.0f, 0, 18.0f);
    }

    // 条件 (m_mode == Mode::Explore || m_mode == Mode::LayerTransition) を確認する。
    if (m_mode == Mode::Explore || m_mode == Mode::LayerTransition)
    {
        DrawDehydrationVisionEffect();
        DrawUpperLoadVisionEffect();
    }

    // Compassを描画する。
    DrawCompass();

    // 常時確認するステータスHUDを描画します。
    DrawHud();

    if (m_mode == Mode::Explore) DrawRouteInfo();
    if (m_mode == Mode::Surface) DrawSurfaceFacilityMarkers();
    if (m_mode == Mode::Explore) DrawBaseInteractionMarker();
    DrawFieldGuide();

#if defined(_DEBUG) || defined(NARAKU_EDITOR_BUILD)
    // Debug版とEditor歩行確認でのみ調整・位置情報を表示します。
    DrawDebugPlayerTuning();
    DrawPlayerPositionDebug();
#else
    if (m_webTerrainTrial)
    {
        DrawDebugPlayerTuning();
        DrawPlayerPositionDebug();
    }
#endif
    // モード切り替えやメニュータブ切り替え時にUIウィンドウへ初期フォーカスを要求
    static Mode s_lastModeForFocus = Mode::Explore;
    // s_lastMenuTabForFocus は 末尾 Menu Tab For Focusを保持し、条件を満たすか判定するために使う。
    static MenuTab s_lastMenuTabForFocus = MenuTab::Inventory;

    if (m_mode != s_lastModeForFocus || (m_mode == Mode::Inventory && m_activeMenuTab != s_lastMenuTabForFocus))
    {
        m_menuFocusPending = true;
        s_lastModeForFocus = m_mode;
        s_lastMenuTabForFocus = m_activeMenuTab;

        if (m_mode == Mode::Inventory && m_activeMenuTab == MenuTab::Map) m_mapOpenedAt = ImGui::GetTime();
        if (m_mode == Mode::Inventory && m_activeMenuTab == MenuTab::Guide) m_guideOpenedAt = ImGui::GetTime();
        if (m_mode == Mode::ReturnResult) m_returnShownAt = ImGui::GetTime();
    }

    // 条件 (m_menuFocusPending && m_mode != Mode::Explore && m_mode != Mode::Surface && m_mod など を確認する。
    if (m_menuFocusPending && m_mode != Mode::Explore && m_mode != Mode::Surface && m_mode != Mode::Loading)
    {
        ImGui::SetNextWindowFocus();
        m_menuFocusPending = false;
    }

    // 所持品モードでは所持品と地図ピンUIを重ねます。
    if (m_mode == Mode::Inventory)
    {
        if (m_activeMenuTab == MenuTab::Map) DrawMapControls();
        else if (m_activeMenuTab == MenuTab::Guide) DrawExplorationHelp();
        else if (m_activeMenuTab == MenuTab::Settings)
        {
            ImGui::SetNextWindowPos(ImVec2(160.0f, 80.0f), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(720.0f, 600.0f), ImGuiCond_FirstUseEver);

            if (NarakuUi::Begin(u8"統合メニュー##SettingsWindow", nullptr, ImGuiWindowFlags_NoCollapse))
            {
                if (ImGui::Button(u8"地図", ImVec2(140.0f, 28.0f))) { m_activeMenuTab = MenuTab::Map; m_inventoryMapShowingMap = true; }
                ImGui::SameLine();

                if (ImGui::Button(u8"所持品", ImVec2(140.0f, 28.0f))) { m_activeMenuTab = MenuTab::Inventory; m_inventoryMapShowingMap = false; }
                ImGui::SameLine();

                if (ImGui::Button(u8"探窟手帳 →")) m_activeMenuTab = MenuTab::Guide;
                ImGui::SameLine();
                ImGui::TextDisabled(u8" (LB / RB でタブ切替, [B/Esc] 閉じる)");
                ImGui::Separator();
                ImGui::Spacing();

                // 条件 (m_webTerrainTrial) を確認する。
                if (m_webTerrainTrial)
                {
                    drawWebTerrainRange();
                    ImGui::Separator();
                }

                m_inputSettings.DrawSettingsTab();
            }

            ImGui::End();
        }
        else DrawInventory();
    }

    // 旧器発見中は拾う/置く確認を重ねます。
    else if (m_mode == Mode::RelicPrompt) DrawRelicPrompt();
    else if (m_mode == Mode::WaterPrompt) DrawWaterPrompt();
    else if (m_mode == Mode::FishingConfirm) DrawFishingConfirm();

    else if (m_mode == Mode::ReturnConfirm) DrawReturnConfirm();

    else if (m_mode == Mode::AbandonConfirm) DrawAbandonConfirm();

    else if (m_mode == Mode::UninsuredDescentConfirm) DrawUninsuredDescentConfirm();

    // 帰還または死亡後はリザルトを重ねます。
    else if (m_mode == Mode::ReturnResult || m_mode == Mode::DeathResult) DrawResult();
    else if (m_mode == Mode::SaveError) DrawTransitionSaveError();

    else if (m_mode == Mode::Home) DrawHome();

    else if (m_mode == Mode::GeneralShop) DrawGeneralShop();

    else if (m_mode == Mode::Armory) DrawArmory();

    else if (m_mode == Mode::Restaurant) DrawRestaurant();

    else if (m_mode == Mode::QuestDesk) DrawQuestDesk();

    else if (m_mode == Mode::AbyssEntrance) DrawAbyssEntrance();

    else if (m_mode == Mode::SecondBase) DrawSecondBase();

    else if (m_mode == Mode::ForwardBase) DrawForwardBase();

    // 中心 Notificationを描画する。
    DrawCenterNotification();
    DrawGenerationFailurePopup();

    // 採掘（探窟）進行度バーを画面中央にオーバーレイ表示します。
    DrawMiningProgressBar();
    DrawFishingProgress();

    if (fadeActive) ImGui::EndDisabled();
    DrawScreenFade();
    DrawDepthDirectionAnimation();
}

// 深度 Direction アニメーションを描画する。
void SceneNaraku::DrawDepthDirectionAnimation() const
{
    if (!m_depthDirectionActive ||
        m_depthDirectionTextures[0] == nullptr ||
        m_depthDirectionTextures[1] == nullptr) return;

    // フレームを用意する。
    // frame は フレームを保持し、関連する処理で状態や値を参照するために使う。
    const int frame = std::max(0, std::min(
        kDepthDirectionFrameCount - 1,
        static_cast<int>(m_depthDirectionElapsed * kDepthDirectionFramesPerSecond)));
    // column は 列を保持し、関連する処理で状態や値を参照するために使う。
    const int column = frame % kDepthDirectionColumns;
    // row は 行を保持し、関連する処理で状態や値を参照するために使う。
    const int row = frame / kDepthDirectionColumns;
    // useSecondTexture は use Second テクスチャのフラグ。対象の状態を表すために使う。
    const bool useSecondTexture = column >= kDepthDirectionFirstTextureColumns;
    // textureIndex は テクスチャ インデックスを保持し、配列や一覧の参照位置を指定する。
    const int textureIndex = useSecondTexture ? 1 : 0;
    // textureColumns は テクスチャ Columnsを保持し、関連する処理で状態や値を参照するために使う。
    const int textureColumns = useSecondTexture
        ? kDepthDirectionColumns - kDepthDirectionFirstTextureColumns
        : kDepthDirectionFirstTextureColumns;
    // localColumn は local 列を保持し、関連する処理で状態や値を参照するために使う。
    const int localColumn = useSecondTexture
        ? column - kDepthDirectionFirstTextureColumns
        : column;
    // texture は テクスチャを保持し、関連する処理で状態や値を参照するために使う。
    const Texture* texture = m_depthDirectionTextures[textureIndex];
    const float halfTexelU = 0.5f / static_cast<float>(texture->GetWidth());
    const float halfTexelV = 0.5f / static_cast<float>(texture->GetHeight());
    // uvMinimum は uv 最小を保持し、AddImage に渡すときに使う。
    const ImVec2 uvMinimum(
        static_cast<float>(localColumn) / static_cast<float>(textureColumns) + halfTexelU,
        static_cast<float>(row) / static_cast<float>(kDepthDirectionRows) + halfTexelV);
    // uvMaximum は uv 最大を保持し、AddImage に渡すときに使う。
    const ImVec2 uvMaximum(
        static_cast<float>(localColumn + 1) / static_cast<float>(textureColumns) - halfTexelU,
        static_cast<float>(row + 1) / static_cast<float>(kDepthDirectionRows) - halfTexelV);

    // * viewportを用意する。
    // viewport は GetMainViewport から取得した viewport。GetForegroundDrawList に渡すときに使う。
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    // frameWidth は フレーム 幅を保持し、関連する処理で状態や値を参照するために使う。
    const float frameWidth = static_cast<float>(texture->GetWidth()) /
        static_cast<float>(textureColumns);
    // frameHeight は フレーム 高さを保持し、関連する処理で状態や値を参照するために使う。
    const float frameHeight = static_cast<float>(texture->GetHeight()) /
        static_cast<float>(kDepthDirectionRows);
    // frameAspect は フレーム Aspectを保持し、関連する処理で状態や値を参照するために使う。
    const float frameAspect = frameWidth / frameHeight;
    // drawWidth は draw 幅を保持し、関連する処理で状態や値を参照するために使う。
    const float drawWidth = viewport->Size.x;
    // drawHeight は draw 高さを保持し、関連する処理で状態や値を参照するために使う。
    const float drawHeight = drawWidth / frameAspect;
    // minimum は 最小を保持し、AddImage に渡すときに使う。
    const ImVec2 minimum(
        viewport->Pos.x,
        viewport->Pos.y + (viewport->Size.y - drawHeight) * 0.5f);
    // maximum は 最大を保持し、AddImage に渡すときに使う。
    const ImVec2 maximum(minimum.x + drawWidth, minimum.y + drawHeight);
    // imageTexture は image テクスチャを保持し、AddImage に渡すときに使う。
    const ImTextureRef imageTexture(
        static_cast<ImTextureID>(reinterpret_cast<std::intptr_t>(texture->GetResource())));
    ImGui::GetForegroundDrawList(viewport)->AddImage(imageTexture, minimum, maximum, uvMinimum, uvMaximum);
}

// Uninsured_Descent_Confirmを描画する。
void SceneNaraku::DrawUninsuredDescentConfirm()
{
    ImGui::SetNextWindowPos(ImVec2(390.0f, 220.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(560.0f, 220.0f), ImGuiCond_Always);
    NarakuUi::Begin(u8"保険対象外の深度", nullptr,
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    ImGui::TextWrapped(u8"階級適正より下の保険の対象外となり、死亡時に持ち物が保持される保険が適用されません。よろしいですか？");
    ImGui::Separator();

    if (ImGui::Button(u8"進入する", ImVec2(150.0f, 0.0f)))
    {
        // gateIndex は gate インデックスを保持し、一覧から対象を特定するために使う。
        const int gateIndex = m_pendingUninsuredGateIndex;
        m_pendingUninsuredGateIndex = -1;
        m_uninsuredDescentAcceptedThisDive = true;
        m_mode = Mode::Explore;
        TryUseLayerGate(gateIndex);
    }

    ImGui::SameLine();

    if (NarakuUi::BackButton(u8"キャンセル", ImVec2(150.0f, 0.0f)))
    {
        m_pendingUninsuredGateIndex = -1;
        m_mode = Mode::Explore;
    }

    ImGui::End();
}

// Loading_Screenを描画する。
void SceneNaraku::DrawLoadingScreen()
{
    // viewport は GetMainViewport から取得した viewport。SetNextWindowPos に渡すときに使う。
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowBgAlpha(1.0f);
    // flags は フラグを保持し、条件を満たすか判定するために使う。
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
#if !defined(NARAKU_EDITOR_BUILD)
    flags |= ImGuiWindowFlags_NoInputs;
#endif
    if (ImGui::Begin("LayerLoading##Naraku", nullptr, flags))
    {
        // windowPos は GetWindowPos から取得した ウィンドウ 位置。ImVec2 に渡すときに使う。
        const ImVec2 windowPos = ImGui::GetWindowPos();
        // windowSize は GetWindowSize から取得した ウィンドウ サイズ。ImVec2 に渡すときに使う。
        const ImVec2 windowSize = ImGui::GetWindowSize();
        // loadingText は loading テキストを保持し、CalcTextSize に渡すときに使う。
        const char* loadingText = u8"ロード中...";
        // textSize は CalcTextSize から取得した テキスト サイズ。後続の計算や参照に使う。
        const ImVec2 textSize = ImGui::CalcTextSize(loadingText);
        ImGui::SetCursorScreenPos(ImVec2(
            windowPos.x + (windowSize.x - textSize.x) * 0.5f,
            windowPos.y + (windowSize.y - textSize.y) * 0.5f));
        ImGui::TextUnformatted(loadingText);

        // 条件 (!m_loadingStatus.empty()) を確認する。
        if (!m_loadingStatus.empty())
        {
            // statusSize は CalcTextSize から取得した status サイズ。後続の計算や参照に使う。
            const ImVec2 statusSize = ImGui::CalcTextSize(m_loadingStatus.c_str());
            ImGui::SetCursorScreenPos(ImVec2(
                windowPos.x + std::max(20.0f, (windowSize.x - statusSize.x) * 0.5f),
                windowPos.y + (windowSize.y - textSize.y) * 0.5f + 34.0f));
            ImGui::TextUnformatted(m_loadingStatus.c_str());
        }

        // bar 幅を用意する。
        // barWidth は bar 幅を保持し、ImVec2 に渡すときに使う。
        constexpr float barWidth = 260.0f;
        // margin は marginを保持し、ImVec2 に渡すときに使う。
        constexpr float margin = 28.0f;
        ImGui::SetCursorScreenPos(ImVec2(
            windowPos.x + windowSize.x - barWidth - margin,
            windowPos.y + windowSize.y - 24.0f - margin));
        // progressLabel は 進捗 Labelを保持し、snprintf に渡すときに使う。
        char progressLabel[32] = {};
        std::snprintf(progressLabel, sizeof(progressLabel), "%.0f%%", m_loadingProgress * 100.0f);
        ImGui::ProgressBar(std::max(0.0f, std::min(1.0f, m_loadingProgress)), ImVec2(barWidth, 18.0f), progressLabel);

#if defined(NARAKU_EDITOR_BUILD)
        if (m_editorPreviewGenerationFailed)
        {
            // panelWidth は panel 幅を保持し、ImVec2 に渡すときに使う。
            const float panelWidth = std::min(760.0f, windowSize.x - 60.0f);
            ImGui::SetCursorScreenPos(ImVec2(windowPos.x + (windowSize.x - panelWidth) * 0.5f, windowPos.y + 80.0f));
            ImGui::BeginChild("PreviewGenerationFailure", ImVec2(panelWidth, windowSize.y - 180.0f), true);
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.30f, 1.0f), u8"生成に失敗しました");
            ImGui::TextWrapped("%s", m_generationFailureSummary.c_str());
            ImGui::Separator();
            ImGui::TextWrapped("%s", m_generationFailureDetail.c_str());
            ImGui::Spacing();
            ImGui::TextWrapped(u8"詳細ログ: Assets/Logs/naraku_generation_failure.log");

            if (ImGui::Button(u8"Editorへ戻る", ImVec2(160.0f, 0.0f)))
            {
                SceneManager::ChangeScene(SceneManager::SCENE_NARAKU_EDITOR);
            }

            ImGui::EndChild();
        }
#endif
    }

    ImGui::End();
}

// Generation_Failure_Popupを描画する。
void SceneNaraku::DrawGenerationFailurePopup()
{
    if (m_openGenerationFailurePopup)
    {
        ImGui::OpenPopup(u8"生成失敗##Naraku");
        m_openGenerationFailurePopup = false;
    }

    if (!NarakuUi::BeginPopupModal(u8"生成失敗##Naraku", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        return;
    }

    // TextColoredを処理する。
    ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.30f, 1.0f), "%s", m_generationFailureSummary.c_str());
    ImGui::Separator();
    ImGui::BeginChild("GenerationFailureDetail", ImVec2(700.0f, 280.0f), true);
    ImGui::TextUnformatted(m_generationFailureDetail.c_str());
    ImGui::EndChild();
    ImGui::TextUnformatted(u8"詳細ログ: Assets/Logs/naraku_generation_failure.log");

    if (ImGui::Button(u8"閉じる", ImVec2(120.0f, 0.0f)))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

// カメラ Controlsの状態を進める。
void SceneNaraku::UpdateCameraControls()
{
    // zoomDelta は GetActionCameraZoomDelta から取得した zoom 差分。後続処理を続けられるか判定するために使う。
    const float zoomDelta = GetActionCameraZoomDelta();

    if (zoomDelta != 0.0f)
    {
        m_cameraDistance -= zoomDelta;
    }

    // yawDeltaを用意する。
    // yawDelta は 水平角 差分を保持し、GetActionCameraRotation に渡すときに使う。
    float yawDelta = 0.0f;
    // pitchDelta は 上下角 差分を保持し、GetActionCameraRotation に渡すときに使う。
    float pitchDelta = 0.0f;
    GetActionCameraRotation(yawDelta, pitchDelta);
    m_cameraYaw += yawDelta;
    m_cameraPitch += pitchDelta;

    // カメラ 設定を正規化する。
    NormalizeCameraSettings();

    // twoPiを用意する。
    // twoPi は twoPiを保持し、条件を満たすか判定するために使う。
    constexpr float twoPi = DirectX::XM_2PI;

    if (m_cameraYaw > twoPi || m_cameraYaw < -twoPi)
    {
        m_cameraYaw = std::fmod(m_cameraYaw, twoPi);
    }
}

// カメラ 設定を正規化する。
void SceneNaraku::NormalizeCameraSettings()
{
    m_cameraDistance = std::max(kCameraMinDistance, std::min(m_cameraDistance, kCameraMaxDistance));
    m_cameraMinPitchDegrees = std::max(kCameraMinPitchDegrees, std::min(m_cameraMinPitchDegrees, kCameraMaxPitchDegrees));
    m_cameraMaxPitchDegrees = std::max(kCameraMinPitchDegrees, std::min(m_cameraMaxPitchDegrees, kCameraMaxPitchDegrees));
    m_cameraMinPitchDegrees = std::min(m_cameraMinPitchDegrees, m_cameraMaxPitchDegrees);
    m_cameraMaxPitchDegrees = std::max(m_cameraMaxPitchDegrees, m_cameraMinPitchDegrees);
    // minPitch は XMConvertToRadians から取得した 最小 上下角。後続の計算や参照に使う。
    const float minPitch = DirectX::XMConvertToRadians(m_cameraMinPitchDegrees);
    // maxPitch は XMConvertToRadians から取得した 最大 上下角。後続の計算や参照に使う。
    const float maxPitch = DirectX::XMConvertToRadians(m_cameraMaxPitchDegrees);
    m_cameraPitch = std::max(minPitch, std::min(m_cameraPitch, maxPitch));
}

// カメラ Forwardを取得する。
SceneNaraku::Vec2 SceneNaraku::GetCameraForward() const
{
    return Normalize({ -std::sin(m_cameraYaw), -std::cos(m_cameraYaw) });
}

// カメラ Rightを取得する。
SceneNaraku::Vec2 SceneNaraku::GetCameraRight() const
{
    // forward は GetCameraForward から取得した forward。処理結果として呼び出し元に返す。
    const Vec2 forward = GetCameraForward();
    return Normalize({ -forward.y, forward.x });
}

// Environment_Modelsのリソースを解放する。
void SceneNaraku::ReleaseEnvironmentModels()
{
    m_environmentModels.clear();
}

// Environment_Modelsを読み込む。
void SceneNaraku::LoadEnvironmentModels()
{
    ReleaseEnvironmentModels();
    // catalogPath は ResolveRuntimeAssetPath から取得した catalog パス。後続の計算や参照に使う。
    const std::wstring catalogPath = ResolveRuntimeAssetPath(kEnvironmentModelCatalogRelativePath);
    std::ifstream input(catalogPath, std::ios::binary);

    if (!input) return;

    // models By パスを用意する。
    // modelsByPath は models By パスを保持し、条件を満たすか判定するために使う。
    std::map<std::wstring, std::shared_ptr<Model>> modelsByPath;
    // line は lineを保持し、条件を満たすか判定するために使う。
    std::string line;

    // 条件 (std::getline(input, line)) を満たす間繰り返す。各回で footprintXを更新する。footprintZを更新する。
    while (std::getline(input, line))
    {
        if (line.empty() || line[0] == '#') continue;

        // rowを用意する。
        std::istringstream row(line);
        // id は IDを保持し、quoted に渡すときに使う。
        std::string id;
        // name は 名前を保持し、quoted に渡すときに使う。
        std::string name;
        // modelPath は モデル パスを保持し、quoted に渡すときに使う。
        std::string modelPath;
        // scaleX は 倍率 X座標を保持し、条件を満たすか判定するために使う。
        float scaleX = 1.0f;
        // scaleY は 倍率 Y座標を保持し、条件を満たすか判定するために使う。
        float scaleY = 1.0f;
        // scaleZ は 倍率 Z座標を保持し、条件を満たすか判定するために使う。
        float scaleZ = 1.0f;

        if (!(row >> std::quoted(id) >> std::quoted(name) >> std::quoted(modelPath)
            >> scaleX >> scaleY >> scaleZ))
        {
            continue;
        }

        // footprintX は footprint X座標を作業値として保持し、処理中に更新する。
        int footprintX = 1;
        // footprintZ は footprint Z座標を作業値として保持し、処理中に更新する。
        int footprintZ = 1;
        // colliderEnabled は collider 有効を作業値として保持し、処理中に更新する。
        int colliderEnabled = 0;
        // colliderCenter は collider 中心を作業値として保持し、処理中に更新する。
        DirectX::XMFLOAT3 colliderCenter = {};
        // colliderSize は collider サイズを保持し、条件を満たすか判定するために使う。
        DirectX::XMFLOAT3 colliderSize = { 1.0f, 1.0f, 1.0f };

        if (!(row >> footprintX >> footprintZ >> colliderEnabled
            >> colliderCenter.x >> colliderCenter.y >> colliderCenter.z
            >> colliderSize.x >> colliderSize.y >> colliderSize.z))
        {
            footprintX = 1;
            footprintZ = 1;
            colliderEnabled = 0;
            colliderCenter = {};
            colliderSize = { 1.0f, 1.0f, 1.0f };
        }

        // resolved モデル パスを用意する。
        // resolvedModelPath は ResolveRuntimeAssetPath から取得した resolved モデル パス。GetFullPathNameW に渡すときに使う。
        const auto resolvedModelPath = ResolveRuntimeAssetPath(Utf8ToWide(modelPath));
        // fullPath は full パスを保持し、GetFullPathNameW に渡すときに使う。
        wchar_t fullPath[MAX_PATH]{};
        // length は GetFullPathNameW から取得した 長さ。wstring に渡すときに使う。
        const DWORD length = GetFullPathNameW(resolvedModelPath.c_str(), MAX_PATH, fullPath, nullptr);
        // key は キーを保持し、find に渡すときに使う。
        const std::wstring key = length > 0 && length < MAX_PATH
            ? std::wstring(fullPath, length) : resolvedModelPath;
        // found は find から取得した found。後続処理を続けられるか判定するために使う。
        auto found = modelsByPath.find(key);

        if (found == modelsByPath.end())
        {
            // loaded は loadedを保持し、条件を満たすか判定するために使う。
            auto loaded = std::make_shared<Model>();

            if (!loaded->LoadStatic(WideToUtf8(key).c_str(), 1.0f, Model::ZFlip)) loaded.reset();
            found = modelsByPath.emplace(key, std::move(loaded)).first;
        }

        const auto& model = found->second;

        // 最小 値を用意する。
        // minValue は 最小 値を作業値として保持し、処理中に更新する。
        DirectX::XMFLOAT3 minValue = {
            std::numeric_limits<float>::max(),
            std::numeric_limits<float>::max(),
            std::numeric_limits<float>::max() };
        // maxValue は 最大 値を作業値として保持し、処理中に更新する。
        DirectX::XMFLOAT3 maxValue = {
            std::numeric_limits<float>::lowest(),
            std::numeric_limits<float>::lowest(),
            std::numeric_limits<float>::lowest() };
        // hasVertex は has 頂点のフラグ。条件分岐の切り替えに使う。
        bool hasVertex = false;

        // 継続条件 model != nullptr && meshIndex < model->GetMeshNum() を満たす間繰り返す。各回で minValue.xを更新する。minValue.yを更新する。
        // meshIndex は メッシュ インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (unsigned int meshIndex = 0; model != nullptr && meshIndex < model->GetMeshNum(); ++meshIndex)
        {
            // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
            const Model::Mesh* mesh = model->GetMesh(meshIndex);

            if (mesh == nullptr) continue;
            // mesh->verticesの要素数分を順に処理する。各回で minValue.xを更新する。minValue.yを更新する。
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

        // resourceを用意する。
        // resource は resourceを作業値として保持し、処理中に更新する。
        EnvironmentModelResource resource;
        resource.id = id;
        resource.model = model;
        resource.defaultScale = { scaleX, scaleY, scaleZ };
        resource.footprintX = std::max(1, footprintX);
        resource.footprintZ = std::max(1, footprintZ);
        resource.colliderEnabled = colliderEnabled != 0;
        resource.colliderCenter = colliderCenter;
        resource.colliderSize = colliderSize;
        // treeSource は tree 元を保持し、transform に渡すときに使う。
        std::string treeSource = name + ' ' + modelPath;
        std::transform(treeSource.begin(), treeSource.end(), treeSource.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        resource.isTree = treeSource.find("tree") != std::string::npos;

        if (model != nullptr && hasVertex)
        {
            resource.placementAnchor = {
                (minValue.x + maxValue.x) * 0.5f,
                minValue.y,
                (minValue.z + maxValue.z) * 0.5f };
            resource.horizontalSize = std::max(
                0.001f,
                std::max(maxValue.x - minValue.x, maxValue.z - minValue.z));
        }

        m_environmentModels.push_back(resource);
    }
}

// Base_Modelsを読み込む。
void SceneNaraku::LoadBaseModels()
{
    using namespace DirectX;
    ReleaseBaseModels();
    // modelPaths は モデル Pathsを保持し、条件を満たすか判定するために使う。
    const char* modelPaths[] =
    {
        "Assets/Base/second_base.fbx",
        "Assets/Base/frontline_base.fbx",
    };

    // m_baseModelsの要素数分を順に処理する。各回で SAFE_DELETEを処理する。モデルを更新する。
    // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t index = 0; index < m_baseModels.size(); ++index)
    {
        // model は モデルを保持し、条件を満たすか判定するために使う。
        Model* model = new Model();

        if (!model->Load(modelPaths[index], 1.0f, Model::ZFlip))
        {
            SAFE_DELETE(model);
            model = new Model();
            // resolvedPath は WideToUtf8 から取得した resolved パス。後続処理を続けられるか判定するために使う。
            const std::string resolvedPath = WideToUtf8(ResolveProjectPath(Utf8ToWide(modelPaths[index])));

            if (!model->Load(resolvedPath.c_str(), 1.0f, Model::ZFlip))
            {
                SAFE_DELETE(model);
                continue;
            }
        }

        // minimumを用意する。
        // minimum は 最小を作業値として保持し、処理中に更新する。
        XMFLOAT3 minimum = {
            std::numeric_limits<float>::max(),
            std::numeric_limits<float>::max(),
            std::numeric_limits<float>::max() };
        // maximum は 最大を作業値として保持し、処理中に更新する。
        XMFLOAT3 maximum = {
            std::numeric_limits<float>::lowest(),
            std::numeric_limits<float>::lowest(),
            std::numeric_limits<float>::lowest() };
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
        BaseModelResource& resource = m_baseModels[index];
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

// Base_Modelsのリソースを解放する。
void SceneNaraku::ReleaseBaseModels()
{
    // m_baseModelsの要素数分を順に処理する。各回で SAFE_DELETEを処理する。resource.placementAnchorを更新する。
    for (BaseModelResource& resource : m_baseModels)
    {
        SAFE_DELETE(resource.model);
        resource.placementAnchor = {};
        resource.horizontalSize = 1.0f;
    }
}

// Accessible_Lights()を取得する。
std::vector<SceneNaraku::PortableLight>& SceneNaraku::GetAccessibleLights()
{
    return (m_mode == Mode::Surface || (m_mode == Mode::Inventory && m_overlayReturnMode == Mode::Surface))
        ? m_storedPortableLights : m_portableLights;
}

// Accessible_Lights()_constを取得する。
const std::vector<SceneNaraku::PortableLight>& SceneNaraku::GetAccessibleLights() const
{
    return (m_mode == Mode::Surface || (m_mode == Mode::Inventory && m_overlayReturnMode == Mode::Surface))
        ? m_storedPortableLights : m_portableLights;
}

// Portable 照明 Availableに該当するか判定する。
bool SceneNaraku::IsPortableLightAvailable() const
{
    if (m_webTerrainTrial) return true;
    const auto& lights = GetAccessibleLights();
    return std::any_of(lights.begin(), lights.end(), [](const PortableLight& light)
    {
        return !light.broken && light.remainingSeconds > 0.0f;
    });
}

// Portable 照明を切り替える。
void SceneNaraku::TogglePortableLight()
{
    if (m_portableLightOn)
    {
        m_portableLightOn = false;
        ShowCenterNotification(u8"ライトを消灯しました。");
        return;
    }

    if (!IsPortableLightAvailable())
    {
        ShowCenterNotification(u8"使用できるライトを所持していません。");
        return;
    }

    m_portableLightOn = true;
    ShowCenterNotification(u8"ライトを点灯しました。");
}

// Portable 照明の状態を進める。
void SceneNaraku::UpdatePortableLight(float dt)
{
    if (m_webTerrainTrial) return;
    if (!m_portableLightOn) return;
    auto& lights = GetAccessibleLights();
    // current は min_element から取得した 現在。後続処理を続けられるか判定するために使う。
    auto current = std::min_element(lights.begin(), lights.end(), [](const PortableLight& left, const PortableLight& right)
    {
        // leftTime は left 時間を保持し、処理結果として呼び出し元へ返す。
        const float leftTime = (!left.broken && left.remainingSeconds > 0.0f) ? left.remainingSeconds : FLT_MAX;
        // rightTime は right 時間を保持し、処理結果として呼び出し元へ返す。
        const float rightTime = (!right.broken && right.remainingSeconds > 0.0f) ? right.remainingSeconds : FLT_MAX;
        return leftTime < rightTime;
    });

    if (current == lights.end() || current->broken || current->remainingSeconds <= 0.0f)
    {
        m_portableLightOn = false;
        return;
    }

    current->remainingSeconds = std::max(0.0f, current->remainingSeconds - dt);

    if (current->remainingSeconds > 0.0f) return;
    current->broken = true;

    if (IsPortableLightAvailable())
        ShowCenterNotification(u8"ライトが破損したため、次のライトへ自動で切り替えました。");
    else
    {
        m_portableLightOn = false;
        ShowCenterNotification(u8"ライトが破損しました。");
    }
}

// portable 照明 Onを更新する。insertを処理する。
void SceneNaraku::ReturnCarriedLightsToStorage()
{
    m_portableLightOn = false;
    m_storedPortableLights.insert(
        m_storedPortableLights.end(), m_portableLights.begin(), m_portableLights.end());
    m_portableLights.clear();
}

// シーン 照明を組み立てる。
ShaderList::ExtendedLight SceneNaraku::BuildSceneLight() const
{
    using namespace DirectX;
    // light は 光を保持し、処理結果として呼び出し元へ返す。
    ShaderList::ExtendedLight light;
    // pointLightCount は 地点 光 件数を保持し、配列や一覧の参照位置を指定する。
    int pointLightCount = 0;
    // addPointLight は add 地点 光を保持し、関連する処理で状態や値を参照するために使う。
    const auto addPointLight = [&](const XMFLOAT4& color, const XMFLOAT4& positionRange)
    {
        if (pointLightCount >= ShaderList::ExtendedLight::MaxPointLights) return;
        light.pointColorEnabled[pointLightCount] = color;
        light.pointPositionRange[pointLightCount] = positionRange;
        ++pointLightCount;
    };
    // depth は 深度を保持し、配列や一覧の参照位置を指定する。
    const int depth = std::max(1, std::min(5, GetCurrentDepth()));
    // depthIntensities は 深度 Intensitiesを保持し、関連する処理で状態や値を参照するために使う。
    const float depthIntensities[] = { 1.0f, 0.10f, 0.85f, 0.60f };

    if (depth <= 4 || m_webTerrainTrial)
    {
        if (depth == 1 && !m_webTerrainTrial)
        {
            light.directionalColor = { 0.42f, 0.50f, 0.68f, 1.0f };
            addPointLight(
                { 1.0f, 0.12f, 0.035f, 0.72f },
                {
                0.0f,
                m_player.feetWorldY - 32.0f,
                0.0f,
                std::max(50.0f, m_worldHalfSize * 3.5f) });
            light.atmosphereColorStrength = { 0.025f, 0.040f, 0.075f, 0.78f };
            light.atmosphereOriginStart = {
                m_player.pos.x,
                m_player.feetWorldY + 1.0f,
                m_player.pos.y,
                20.0f };
            light.atmosphereRange = { 50.0f, 0.0f, 0.0f, 0.0f };
        }
        else
        {
            const float intensity = m_webTerrainTrial
                ? kWebTerrainTrialLightIntensity : depthIntensities[depth - 1];
            light.directionalColor = { intensity, intensity, intensity, 1.0f };

            if (m_webTerrainTrial)
            {
                // fogStart は fog 開始を保持し、関連する処理で状態や値を参照するために使う。
                const float fogStart = m_webTerrainRange * 0.65f;
                const auto origin = GetWebTerrainViewOrigin();
                light.atmosphereColorStrength = GetWebTerrainFogColor(origin.y, m_webTerrainBoundaryY + 0.5f);
                light.atmosphereOriginStart = {origin.x, origin.y, origin.z, fogStart};
                light.atmosphereRange = {m_webTerrainRange - fogStart, m_webTerrainRange, 0.0f, 0.0f};
            }
        }

        light.directionalDirection = { 0.0f, -1.0f, 0.0f, 0.0f };
    }
    else
    {
        // base は find_if から取得した base。後続処理を続けられるか判定するために使う。
        const auto base = std::find_if(m_runtimeMap.bases.begin(), m_runtimeMap.bases.end(),
            [](const NarakuMap::BasePoint& point) { return point.type == NarakuMap::BaseType::ForwardBase; });
        if (base != m_runtimeMap.bases.end())
        {
            // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, base->layerId);
            // layerDepth は レイヤー 深度を保持し、GetGroundWorldY に渡すときに使う。
            const float layerDepth = layerIndex >= 0
                ? m_runtimeMap.terrainLayers[static_cast<std::size_t>(layerIndex)].layerDepth
                : m_player.depth;
            // groundY は GetGroundWorldY から取得した ground Y座標。addPointLight に渡すときに使う。
            const float groundY = GetGroundWorldY({ base->xz.x, base->xz.z }, layerDepth);
            light.directionalColor = {};
            addPointLight(
                { 1.0f, 0.92f, 0.78f, 1.25f },
                { base->xz.x, groundY + 5.0f, base->xz.z,
                    std::max(1.0f, m_worldHalfSize * 3.0f) });
        }
        else
        {
            // sideHeight は side 高さを保持し、addPointLight に渡すときに使う。
            const float sideHeight = m_player.feetWorldY + 8.0f;
            light.directionalColor = {};
            addPointLight(
                { 1.0f, 1.0f, 1.0f, 1.60f },
                {
                -m_worldHalfSize * 1.25f,
                sideHeight,
                -m_worldHalfSize * 1.25f,
                std::max(1.0f, m_worldHalfSize * 8.0f) });
        }
    }

    // fixedLights は fixedLightsを保持し、sort に渡すときに使う。
    std::vector<const NarakuMap::EnvironmentObject*> fixedLights;

    // m_runtimeMap.environmentObjectsの要素数分を順に処理する。各回で push_backを処理する。
    for (const NarakuMap::EnvironmentObject& object : m_runtimeMap.environmentObjects)
    {
        if (object.pointLightEnabled && object.pointLightIntensity > 0.0f && object.pointLightRange > 0.0f)
            fixedLights.push_back(&object);
    }

    std::sort(fixedLights.begin(), fixedLights.end(), [&](const auto* left, const auto* right)
    {
        // leftX は left X座標を保持し、処理結果として呼び出し元へ返す。
        const float leftX = left->xz.x - m_player.pos.x;
        // leftZ は left Z座標を保持し、処理結果として呼び出し元へ返す。
        const float leftZ = left->xz.z - m_player.pos.y;
        // rightX は right X座標を保持し、処理結果として呼び出し元へ返す。
        const float rightX = right->xz.x - m_player.pos.x;
        // rightZ は right Z座標を保持し、処理結果として呼び出し元へ返す。
        const float rightZ = right->xz.z - m_player.pos.y;
        return leftX * leftX + leftZ * leftZ < rightX * rightX + rightZ * rightZ;
    });

    // fixedLightsの要素数分を順に処理する。各回で add 地点 照明を処理する。
    for (const NarakuMap::EnvironmentObject* object : fixedLights)
    {
        if (pointLightCount >= ShaderList::ExtendedLight::MaxPointLights) break;
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, object->layerId);

        if (layerIndex < 0) continue;
        // layerDepth は レイヤー 深度を保持し、GetGroundWorldY に渡すときに使う。
        const float layerDepth = m_runtimeMap.terrainLayers[static_cast<std::size_t>(layerIndex)].layerDepth;
        // groundY は ground Y座標を保持し、addPointLight に渡すときに使う。
        const float groundY = object->followTerrain
            ? GetGroundWorldY({ object->xz.x, object->xz.z }, layerDepth) : object->worldY;
        addPointLight(
            { object->pointLightColorR, object->pointLightColorG, object->pointLightColorB,
                object->pointLightIntensity },
            { object->xz.x, groundY + object->offsetY + object->pointLightOffsetY,
                object->xz.z, object->pointLightRange });
    }

    if (m_portableLightOn && IsPortableLightAvailable())
    {
        // downwardAngle は XMConvertToRadians から取得した downward 角度。cos に渡すときに使う。
        const float downwardAngle = XMConvertToRadians(5.0f);
        // horizontalScale は cos から取得した horizontal 倍率。後続の計算や参照に使う。
        const float horizontalScale = std::cos(downwardAngle);
        // cameraDirection は カメラ 方向を保持し、関連する処理で状態や値を参照するために使う。
        const DirectX::XMFLOAT3 cameraDirection = {
            -std::sin(m_cameraYaw) * horizontalScale,
            -std::sin(downwardAngle),
            -std::cos(m_cameraYaw) * horizontalScale };
        light.spotColorEnabled = { 1.0f, 0.88f, 0.70f, 1.50f };
        light.spotPositionRange = { m_player.pos.x, m_player.feetWorldY + 1.5f, m_player.pos.y, 45.0f };
        light.spotDirectionInnerCos = {
            cameraDirection.x,
            cameraDirection.y,
            cameraDirection.z,
            std::cos(XMConvertToRadians(15.0f)) };
        light.spotOuterCos = { std::cos(XMConvertToRadians(30.0f)), 0.0f, 0.0f, 0.0f };
    }

    return light;
}

// シーン 照明を反映する。
void SceneNaraku::ApplySceneLighting() const
{
    // light は BuildSceneLight から取得した 光。SetExtendedLight に渡すときに使う。
    ShaderList::ExtendedLight light = BuildSceneLight();
    ShaderList::SetExtendedLight(light);
}

// シーン 照明 色を算出する。
DirectX::XMFLOAT3 SceneNaraku::CalculateSceneLightColor(
    const Vec2& position, float layerDepth, float worldY) const
{
    (void)layerDepth;
    // depth は 深度を保持し、配列や一覧の参照位置を指定する。
    const int depth = std::max(1, std::min(5, GetCurrentDepth()));
    // intensity は intensityを作業値として保持し、処理中に更新する。
    float intensity = depth <= 4 ? std::array<float, 4>{ 1.0f, 0.10f, 0.85f, 0.60f }[depth - 1] : 0.0f;

    if (m_webTerrainTrial) intensity = kWebTerrainTrialLightIntensity;
    // color は 色を保持し、処理結果として呼び出し元へ返す。
    DirectX::XMFLOAT3 color = depth == 1 && !m_webTerrainTrial
        ? DirectX::XMFLOAT3{ 0.42f, 0.50f, 0.68f }
        : DirectX::XMFLOAT3{ intensity, intensity, intensity };
    if (depth == 1 && !m_webTerrainTrial)
    {
        // dx は dxを保持し、sqrt に渡すときに使う。
        const float dx = position.x;
        // dy は dyを保持し、sqrt に渡すときに使う。
        const float dy = worldY - (m_player.feetWorldY - 32.0f);
        // dz は dzを保持し、sqrt に渡すときに使う。
        const float dz = position.y;
        // range は 範囲を保持し、関連する処理で状態や値を参照するために使う。
        const float range = std::max(50.0f, m_worldHalfSize * 3.5f);
        const float attenuation = std::max(0.0f,
            1.0f - std::sqrt(dx * dx + dy * dy + dz * dz) / range);
        const float glow = 0.72f * attenuation * attenuation;
        color.x += glow;
        color.y += glow * 0.12f;
        color.z += glow * 0.035f;
    }

    if (depth == 5)
    {
        // base は find_if から取得した base。後続処理を続けられるか判定するために使う。
        const auto base = std::find_if(m_runtimeMap.bases.begin(), m_runtimeMap.bases.end(),
            [](const NarakuMap::BasePoint& point) { return point.type == NarakuMap::BaseType::ForwardBase; });
        if (base != m_runtimeMap.bases.end())
        {
            // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, base->layerId);
            // baseDepth は base 深度を保持し、GetGroundWorldY に渡すときに使う。
            const float baseDepth = layerIndex >= 0
                ? m_runtimeMap.terrainLayers[static_cast<std::size_t>(layerIndex)].layerDepth : m_player.depth;
            // baseY は base Y座標を保持し、関連する処理で状態や値を参照するために使う。
            const float baseY = GetGroundWorldY({ base->xz.x, base->xz.z }, baseDepth) + 5.0f;
            // dx は dxを保持し、sqrt に渡すときに使う。
            const float dx = position.x - base->xz.x;
            // dz は dzを保持し、sqrt に渡すときに使う。
            const float dz = position.y - base->xz.z;
            // dy は dyを保持し、sqrt に渡すときに使う。
            const float dy = worldY - baseY;
            // range は 範囲を保持し、関連する処理で状態や値を参照するために使う。
            const float range = std::max(1.0f, m_worldHalfSize * 3.0f);
            const float attenuation = std::max(0.0f, 1.0f - std::sqrt(dx * dx + dy * dy + dz * dz) / range);
            // point は 地点を保持し、処理結果として呼び出し元へ返す。
            const float point = 1.25f * attenuation * attenuation;
            color = { point, point * 0.92f, point * 0.78f };
        }
        else
        {
            // lightX は 光 X座標を保持し、関連する処理で状態や値を参照するために使う。
            const float lightX = -m_worldHalfSize * 1.25f;
            // lightY は 光 Y座標を保持し、関連する処理で状態や値を参照するために使う。
            const float lightY = m_player.feetWorldY + 8.0f;
            // lightZ は 光 Z座標を保持し、関連する処理で状態や値を参照するために使う。
            const float lightZ = -m_worldHalfSize * 1.25f;
            // dx は dxを保持し、sqrt に渡すときに使う。
            const float dx = position.x - lightX;
            // dy は dyを保持し、sqrt に渡すときに使う。
            const float dy = worldY - lightY;
            // dz は dzを保持し、sqrt に渡すときに使う。
            const float dz = position.y - lightZ;
            // range は 範囲を保持し、関連する処理で状態や値を参照するために使う。
            const float range = std::max(1.0f, m_worldHalfSize * 8.0f);
            const float attenuation = std::max(0.0f,
                1.0f - std::sqrt(dx * dx + dy * dy + dz * dz) / range);
            const float side = 1.60f * attenuation * attenuation;
            color = { side, side, side };
        }
    }

    // fixedLights は fixedLightsを保持し、sort に渡すときに使う。
    std::vector<const NarakuMap::EnvironmentObject*> fixedLights;

    // m_runtimeMap.environmentObjectsの要素数分を順に処理する。各回で push_backを処理する。
    for (const NarakuMap::EnvironmentObject& object : m_runtimeMap.environmentObjects)
    {
        if (object.pointLightEnabled && object.pointLightIntensity > 0.0f && object.pointLightRange > 0.0f)
            fixedLights.push_back(&object);
    }

    std::sort(fixedLights.begin(), fixedLights.end(), [&](const auto* left, const auto* right)
    {
        // leftX は left X座標を保持し、処理結果として呼び出し元へ返す。
        const float leftX = left->xz.x - position.x;
        // leftZ は left Z座標を保持し、処理結果として呼び出し元へ返す。
        const float leftZ = left->xz.z - position.y;
        // rightX は right X座標を保持し、処理結果として呼び出し元へ返す。
        const float rightX = right->xz.x - position.x;
        // rightZ は right Z座標を保持し、処理結果として呼び出し元へ返す。
        const float rightZ = right->xz.z - position.y;
        return leftX * leftX + leftZ * leftZ < rightX * rightX + rightZ * rightZ;
    });
    // lightCount は 光 件数を保持し、処理対象の数や範囲を決めるために使う。
    const std::size_t lightCount = std::min<std::size_t>(
        fixedLights.size(), ShaderList::ExtendedLight::MaxPointLights);
    // lightIndexがlightCount未満の範囲を順に処理する。各回で color.xを更新する。color.yを更新する。
    // lightIndex は 光 インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t lightIndex = 0; lightIndex < lightCount; ++lightIndex)
    {
        const NarakuMap::EnvironmentObject& object = *fixedLights[lightIndex];
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, object.layerId);

        if (layerIndex < 0) continue;
        // objectDepth は オブジェクト 深度を保持し、GetGroundWorldY に渡すときに使う。
        const float objectDepth = m_runtimeMap.terrainLayers[static_cast<std::size_t>(layerIndex)].layerDepth;
        // lightY は 光 Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float lightY = (object.followTerrain
            ? GetGroundWorldY({ object.xz.x, object.xz.z }, objectDepth) : object.worldY) +
            object.offsetY + object.pointLightOffsetY;
        // dx は dxを保持し、sqrt に渡すときに使う。
        const float dx = position.x - object.xz.x;
        // dy は dyを保持し、sqrt に渡すときに使う。
        const float dy = worldY - lightY;
        // dz は dzを保持し、sqrt に渡すときに使う。
        const float dz = position.y - object.xz.z;
        // distance は sqrt から取得した 距離。後続処理を続けられるか判定するために使う。
        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        const float attenuation = std::max(0.0f, 1.0f - distance / object.pointLightRange);
        const float amount = object.pointLightIntensity * attenuation * attenuation;
        color.x += object.pointLightColorR * amount;
        color.y += object.pointLightColorG * amount;
        color.z += object.pointLightColorB * amount;
    }

    if (m_portableLightOn && IsPortableLightAvailable())
    {
        // downwardAngle は XMConvertToRadians から取得した downward 角度。cos に渡すときに使う。
        const float downwardAngle = DirectX::XMConvertToRadians(5.0f);
        // horizontalScale は cos から取得した horizontal 倍率。後続の計算や参照に使う。
        const float horizontalScale = std::cos(downwardAngle);
        // cameraDirection は カメラ 方向を保持し、関連する処理で状態や値を参照するために使う。
        const DirectX::XMFLOAT3 cameraDirection = {
            -std::sin(m_cameraYaw) * horizontalScale,
            -std::sin(downwardAngle),
            -std::cos(m_cameraYaw) * horizontalScale };
        // offsetX は オフセット X座標を保持し、sqrt に渡すときに使う。
        const float offsetX = position.x - m_player.pos.x;
        // offsetY は オフセット Y座標を保持し、sqrt に渡すときに使う。
        const float offsetY = worldY - (m_player.feetWorldY + 1.5f);
        // offsetZ は オフセット Z座標を保持し、sqrt に渡すときに使う。
        const float offsetZ = position.y - m_player.pos.y;
        // distance は sqrt から取得した 距離。後続処理を続けられるか判定するために使う。
        const float distance = std::sqrt(offsetX * offsetX + offsetY * offsetY + offsetZ * offsetZ);

        if (distance > 0.001f && distance < 45.0f)
        {
            // inverseDistance は inverse 距離を保持し、関連する処理で状態や値を参照するために使う。
            const float inverseDistance = 1.0f / distance;
            // directionDot は 方向 Dotを保持し、関連する処理で状態や値を参照するために使う。
            const float directionDot =
                offsetX * inverseDistance * cameraDirection.x +
                offsetY * inverseDistance * cameraDirection.y +
                offsetZ * inverseDistance * cameraDirection.z;
            const float cone = (directionDot - std::cos(DirectX::XMConvertToRadians(30.0f))) /
                std::max(0.001f, std::cos(DirectX::XMConvertToRadians(15.0f)) - std::cos(DirectX::XMConvertToRadians(30.0f)));
            const float attenuation = 1.0f - distance / 45.0f;
            const float spot = 1.5f * std::max(0.0f, std::min(1.0f, cone)) * attenuation * attenuation;
            color.x += spot;
            color.y += spot * 0.88f;
            color.z += spot * 0.70f;
        }
    }

    color.x = std::max(0.015f, std::min(1.5f, color.x));
    color.y = std::max(0.015f, std::min(1.5f, color.y));
    color.z = std::max(0.015f, std::min(1.5f, color.z));
    return color;
}

// シーン 照明 Intensityを算出する。
float SceneNaraku::CalculateSceneLightIntensity(const Vec2& position, float layerDepth, float worldY) const
{
    // color は CalculateSceneLightColor から取得した 色。処理結果として呼び出し元に返す。
    const DirectX::XMFLOAT3 color = CalculateSceneLightColor(position, layerDepth, worldY);
    return std::max(color.x, std::max(color.y, color.z));
}

// ロープ モデルを読み込む。
void SceneNaraku::LoadRopeModel()
{
    using namespace DirectX;
    ReleaseRopeModel();

    // モデル パスを用意する。
    // modelPath は WideToUtf8 から取得した モデル パス。後続処理を続けられるか判定するために使う。
    const std::string modelPath = WideToUtf8(ResolveRuntimeAssetPath(kRopeModelRelativePath));
    m_ropeModel = new Model();

    if (!m_ropeModel->LoadStatic(modelPath.c_str(), 1.0f, Model::ZFlip))
    {
        SAFE_DELETE(m_ropeModel);
        return;
    }

    // minimumを用意する。
    // minimum は 最小を作業値として保持し、処理中に更新する。
    XMFLOAT3 minimum = {
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max() };
    // maximum は 最大を作業値として保持し、処理中に更新する。
    XMFLOAT3 maximum = {
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest() };
    // hasVertex は has 頂点のフラグ。条件分岐の切り替えに使う。
    bool hasVertex = false;

    // meshIndexがm_ropeModel->GetMeshNum()未満の範囲を順に処理する。各回で minimum.xを更新する。minimum.yを更新する。
    // meshIndex は メッシュ インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (unsigned int meshIndex = 0; meshIndex < m_ropeModel->GetMeshNum(); ++meshIndex)
    {
        // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
        const Model::Mesh* mesh = m_ropeModel->GetMesh(meshIndex);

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
        SAFE_DELETE(m_ropeModel);
        return;
    }

    // ロープ モデル 中心を更新する。
    m_ropeModelCenter = {
        (minimum.x + maximum.x) * 0.5f,
        (minimum.y + maximum.y) * 0.5f,
        (minimum.z + maximum.z) * 0.5f };
    m_ropeModelSize = {
        std::max(0.001f, maximum.x - minimum.x),
        std::max(0.001f, maximum.y - minimum.y),
        std::max(0.001f, maximum.z - minimum.z) };
    m_ropeModelLengthAxis = 0;

    if (m_ropeModelSize.y > m_ropeModelSize.x) m_ropeModelLengthAxis = 1;
    // longestSize は longest サイズを保持し、条件を満たすか判定するために使う。
    const float longestSize = m_ropeModelLengthAxis == 0 ? m_ropeModelSize.x : m_ropeModelSize.y;

    if (m_ropeModelSize.z > longestSize) m_ropeModelLengthAxis = 2;

    // テクスチャ パスを用意する。
    // texturePath は WideToUtf8 から取得した テクスチャ パス。Create に渡すときに使う。
    const std::string texturePath = WideToUtf8(ResolveRuntimeAssetPath(kRopeTextureRelativePath));
    m_ropeTexture = new Texture();

    if (FAILED(m_ropeTexture->Create(texturePath.c_str())))
    {
        SAFE_DELETE(m_ropeTexture);
    }

    // support モデル パスを用意する。
    // supportModelPath は WideToUtf8 から取得した 支持 モデル パス。後続処理を続けられるか判定するために使う。
    const std::string supportModelPath = WideToUtf8(ResolveRuntimeAssetPath(kRopeSupportModelRelativePath));
    m_ropeSupportModel = new Model();

    if (!m_ropeSupportModel->LoadStatic(supportModelPath.c_str(), 1.0f, Model::ZFlip))
    {
        SAFE_DELETE(m_ropeSupportModel);
        return;
    }

    // minimumを更新する。
    minimum = {
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max() };
    maximum = {
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest() };
    hasVertex = false;

    // meshIndexがm_ropeSupportModel->GetMeshNum()未満の範囲を順に処理する。各回で minimum.xを更新する。minimum.yを更新する。
    // meshIndex は メッシュ インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (unsigned int meshIndex = 0; meshIndex < m_ropeSupportModel->GetMeshNum(); ++meshIndex)
    {
        // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
        const Model::Mesh* mesh = m_ropeSupportModel->GetMesh(meshIndex);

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
        SAFE_DELETE(m_ropeSupportModel);
        return;
    }

    // ロープ Support アンカーを更新する。
    m_ropeSupportAnchor = {
        (minimum.x + maximum.x) * 0.5f,
        minimum.y,
        (minimum.z + maximum.z) * 0.5f };
    m_ropeSupportSize = {
        std::max(0.001f, maximum.x - minimum.x),
        std::max(0.001f, maximum.y - minimum.y),
        std::max(0.001f, maximum.z - minimum.z) };
    m_ropeSupportForwardAxis = m_ropeSupportSize.x >= m_ropeSupportSize.z ? 0 : 2;

    // support テクスチャ パスを用意する。
    // supportTexturePath は WideToUtf8 から取得した 支持 テクスチャ パス。Create に渡すときに使う。
    const std::string supportTexturePath = WideToUtf8(ResolveRuntimeAssetPath(kRopeSupportTextureRelativePath));
    m_ropeSupportTexture = new Texture();

    if (FAILED(m_ropeSupportTexture->Create(supportTexturePath.c_str())))
    {
        SAFE_DELETE(m_ropeSupportTexture);
    }
}

// ロープ モデルのリソースを解放する。
void SceneNaraku::ReleaseRopeModel()
{
    SAFE_DELETE(m_ropeModel);
    SAFE_DELETE(m_ropeTexture);
    SAFE_DELETE(m_ropeSupportModel);
    SAFE_DELETE(m_ropeSupportTexture);
    m_ropeModelCenter = {};
    m_ropeModelSize = { 1.0f, 1.0f, 1.0f };
    m_ropeModelLengthAxis = 1;
    m_ropeSupportAnchor = {};
    m_ropeSupportSize = { 1.0f, 1.0f, 1.0f };
    m_ropeSupportForwardAxis = 2;
}

// 採掘 地点 モデルを読み込む。
void SceneNaraku::LoadMiningPointModel()
{
    using namespace DirectX;
    ReleaseMiningPointModel();

    // モデル パスを用意する。
    // modelPath は WideToUtf8 から取得した モデル パス。後続処理を続けられるか判定するために使う。
    const std::string modelPath = WideToUtf8(ResolveRuntimeAssetPath(kMiningPointModelRelativePath));
    m_miningPointModel = new Model();

    if (!m_miningPointModel->LoadStatic(modelPath.c_str(), 1.0f, Model::ZFlip))
    {
        SAFE_DELETE(m_miningPointModel);
        return;
    }

    // minimumを用意する。
    // minimum は 最小を作業値として保持し、処理中に更新する。
    XMFLOAT3 minimum = {
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max() };
    // maximum は 最大を作業値として保持し、処理中に更新する。
    XMFLOAT3 maximum = {
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest() };
    // hasVertex は has 頂点のフラグ。条件分岐の切り替えに使う。
    bool hasVertex = false;

    // meshIndexがm_miningPointModel->GetMeshNum()未満の範囲を順に処理する。各回で minimum.xを更新する。minimum.yを更新する。
    // meshIndex は メッシュ インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (unsigned int meshIndex = 0; meshIndex < m_miningPointModel->GetMeshNum(); ++meshIndex)
    {
        // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
        const Model::Mesh* mesh = m_miningPointModel->GetMesh(meshIndex);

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
        SAFE_DELETE(m_miningPointModel);
        return;
    }

    // 採掘 地点 モデル アンカーを更新する。
    m_miningPointModelAnchor = {
        (minimum.x + maximum.x) * 0.5f,
        minimum.y,
        (minimum.z + maximum.z) * 0.5f };
    m_miningPointModelHorizontalSize = std::max(
        0.001f,
        std::max(maximum.x - minimum.x, maximum.z - minimum.z));
}

// 採掘 地点 モデルのリソースを解放する。
void SceneNaraku::ReleaseMiningPointModel()
{
    SAFE_DELETE(m_miningPointModel);
    m_miningPointModelAnchor = {};
    m_miningPointModelHorizontalSize = 1.0f;
}

// Pickaxe モデルを読み込む。
void SceneNaraku::LoadPickaxeModel()
{
    using namespace DirectX;
    ReleasePickaxeModel();

    // * modelDefinitionを用意する。
    // modelDefinition は FindModel から取得した モデル Definition。後続処理を続けられるか判定するために使う。
    const NarakuCombat::ModelDefinition* modelDefinition =
        NarakuCombat::FindModel(m_combatCatalog, "model.weapon.pickaxe");
    if (modelDefinition == nullptr) return;
    // modelPath は WideToUtf8 から取得した モデル パス。後続処理を続けられるか判定するために使う。
    const std::string modelPath = WideToUtf8(ResolveRuntimeAssetPath(Utf8ToWide(modelDefinition->filePath)));
    m_pickaxeModel = new Model();

    if (!m_pickaxeModel->LoadStatic(modelPath.c_str(), 1.0f,
        modelDefinition->zFlip ? Model::ZFlip : Model::None))
    {
        SAFE_DELETE(m_pickaxeModel);
        return;
    }

    // minimumを用意する。
    // minimum は 最小を作業値として保持し、処理中に更新する。
    XMFLOAT3 minimum = {
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max() };
    // maximum は 最大を作業値として保持し、処理中に更新する。
    XMFLOAT3 maximum = {
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest() };
    // hasVertex は has 頂点のフラグ。条件分岐の切り替えに使う。
    bool hasVertex = false;

    // meshIndexがm_pickaxeModel->GetMeshNum()未満の範囲を順に処理する。各回で minimum.xを更新する。minimum.yを更新する。
    // meshIndex は メッシュ インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (unsigned int meshIndex = 0; meshIndex < m_pickaxeModel->GetMeshNum(); ++meshIndex)
    {
        // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
        const Model::Mesh* mesh = m_pickaxeModel->GetMesh(meshIndex);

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
        SAFE_DELETE(m_pickaxeModel);
        return;
    }

    // pickaxe モデル 中心を更新する。
    m_pickaxeModelCenter = {
        (minimum.x + maximum.x) * 0.5f,
        (minimum.y + maximum.y) * 0.5f,
        (minimum.z + maximum.z) * 0.5f };
    m_pickaxeModelLongestSize = std::max(
        0.001f,
        std::max(maximum.x - minimum.x, std::max(maximum.y - minimum.y, maximum.z - minimum.z)));
}

// Pickaxe モデルのリソースを解放する。
void SceneNaraku::ReleasePickaxeModel()
{
    // 戦闘 Visualsの要素数分を順に処理する。各回で SAFE_DELETEを処理する。
    for (auto& visual : m_combatVisuals) { SAFE_DELETE(visual.model); }
    m_combatVisuals.clear();
    SAFE_DELETE(m_pickaxeModel);
    m_pickaxeModelCenter = {};
    m_pickaxeModelLongestSize = 1.0f;
}

// Pickaxe モデルを描画する。
void SceneNaraku::DrawPickaxeModel(
    const DirectX::XMFLOAT4X4& view,
    const DirectX::XMFLOAT4X4& projection,
    const DirectX::XMFLOAT3& playerCenter)
{
    using namespace DirectX;

    if (m_pickaxeModel == nullptr || m_player.attackTimer <= 0.0f ||
        m_equippedWeapon == WeaponTier::Unknown)
    {
        return;
    }

    // * attackを用意する。
    // attack は FindAttack から取得した 攻撃。後続処理を続けられるか判定するために使う。
    const NarakuCombat::AttackDefinition* attack = NarakuCombat::FindAttack(m_combatCatalog, m_player.activeAttackId);

    if (attack == nullptr || attack->presentation != NarakuCombat::PresentationKind::WeaponTransform ||
        attack->transformKeys.empty()) return;
    // transform は EvaluateTransform から取得した transform。XMMatrixScaling に渡すときに使う。
    const NarakuCombat::TransformKey transform = NarakuCombat::EvaluateTransform(*attack, m_player.attackFrame);

    // facingを用意する。
    // facing は Normalize から取得した facing。後続処理を続けられるか判定するために使う。
    Vec2 facing = Normalize(m_player.attackFacing);

    if (Dot(facing, facing) <= 0.0001f) facing = { 0.0f, 1.0f };
    // facingYaw は atan2 から取得した facing 水平角。XMMatrixRotationY に渡すときに使う。
    const float facingYaw = std::atan2(facing.x, facing.y);
    // modelDefinition は FindModel から取得した モデル Definition。後続処理を続けられるか判定するために使う。
    const NarakuCombat::ModelDefinition* modelDefinition = NarakuCombat::FindModel(m_combatCatalog, attack->modelId);

    if (modelDefinition == nullptr) return;
    // modelScale は モデル 倍率を保持し、XMMatrixScaling に渡すときに使う。
    const float modelScale = kPickaxeVisualLength / m_pickaxeModelLongestSize * modelDefinition->scale;
    // modelBase は モデル Baseを保持し、関連する処理で状態や値を参照するために使う。
    const XMMATRIX modelBase =
        XMMatrixTranslation(
            -m_pickaxeModelCenter.x,
            -m_pickaxeModelCenter.y,
            -m_pickaxeModelCenter.z) *
        XMMatrixScaling(modelScale * transform.scale.x, modelScale * transform.scale.y,
            modelScale * transform.scale.z);
    // world は worldを保持し、XMMatrixTranspose に渡すときに使う。
    const XMMATRIX world =
        modelBase *
        XMMatrixRotationRollPitchYaw(XMConvertToRadians(transform.rotationDegrees.x),
            XMConvertToRadians(transform.rotationDegrees.y), XMConvertToRadians(transform.rotationDegrees.z)) *
        XMMatrixTranslation(transform.position.x, transform.position.y, transform.position.z) *
        XMMatrixRotationY(facingYaw) *
        XMMatrixTranslation(playerCenter.x, playerCenter.y, playerCenter.z);

    // wvp[3]を用意する。
    // wvp は wvpを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 wvp[3] = {};
    XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(world));
    wvp[1] = view;
    wvp[2] = projection;
    ShaderList::SetWVP(wvp);
    ApplySceneLighting();
    SetBlendMode(BLEND_NONE);
    SetCullingMode(D3D11_CULL_BACK);
    m_pickaxeModel->SetVertexShader(ShaderList::GetVS(ShaderList::VS_WORLD));
    m_pickaxeModel->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

    // meshIndexがm_pickaxeModel->GetMeshNum()未満の範囲を順に処理する。各回で マテリアルを設定する。描画を処理する。
    for (unsigned int meshIndex = 0; meshIndex < m_pickaxeModel->GetMeshNum(); ++meshIndex)
    {
        // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
        const Model::Mesh* mesh = m_pickaxeModel->GetMesh(meshIndex);

        if (mesh == nullptr) continue;
        // sourceMaterial は GetMaterial から取得した 元 マテリアル。後続処理を続けられるか判定するために使う。
        const Model::Material* sourceMaterial = m_pickaxeModel->GetMaterial(mesh->materialID);

        if (sourceMaterial != nullptr)
        {
            // material は マテリアルを保持し、SetMaterial に渡すときに使う。
            Model::Material material = *sourceMaterial;
            ShaderList::SetMaterial(material);
        }

        m_pickaxeModel->Draw(static_cast<int>(meshIndex));
    }
}

// 戦闘 デバッグ Geometry3 Dを描画する。
void SceneNaraku::DrawCombatDebugGeometry3D(const DirectX::XMFLOAT3& playerCenter) const
{
#if defined(_DEBUG) || defined(NARAKU_EDITOR_BUILD)
    using namespace DirectX;
    // drawCharacters は drawCharactersのフラグ。条件分岐の切り替えに使う。
    const bool drawCharacters = m_debugPlayerParams.showCharacterCollision >= 0.5f;
    // drawAttack は draw 攻撃のフラグ。条件分岐の切り替えに使う。
    const bool drawAttack = m_debugPlayerParams.showAttackCollision >= 0.5f;

    if (!drawCharacters && !drawAttack) return;

    // identity は identityを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 identity = {};
    XMStoreFloat4x4(&identity, XMMatrixIdentity());
    Geometory::SetWorld(identity);
    SetBlendMode(BLEND_ALPHA);
    SetCullingMode(D3D11_CULL_NONE);

    constexpr int circleSegments = 24;
    const auto addCylinder = [](const Vec2& position, float bottomY, float radius, float height,
        const XMFLOAT4& color)
    {
        // segmentがcircleSegments未満の範囲を順に処理する。各回で 線を加える。
        for (int segment = 0; segment < circleSegments; ++segment)
        {
            // angle0 は angle0を保持し、cos に渡すときに使う。
            const float angle0 = XM_2PI * static_cast<float>(segment) / static_cast<float>(circleSegments);
            // angle1 は angle1を保持し、cos に渡すときに使う。
            const float angle1 = XM_2PI * static_cast<float>(segment + 1) / static_cast<float>(circleSegments);
            // bottom0 は bottom0を保持し、AddLine に渡すときに使う。
            const XMFLOAT3 bottom0 = { position.x + std::cos(angle0) * radius, bottomY,
                position.y + std::sin(angle0) * radius };
            // bottom1 は bottom1を保持し、AddLine に渡すときに使う。
            const XMFLOAT3 bottom1 = { position.x + std::cos(angle1) * radius, bottomY,
                position.y + std::sin(angle1) * radius };
            // top0 は top0を保持し、AddLine に渡すときに使う。
            const XMFLOAT3 top0 = { bottom0.x, bottomY + height, bottom0.z };
            // top1 は top1を保持し、AddLine に渡すときに使う。
            const XMFLOAT3 top1 = { bottom1.x, bottomY + height, bottom1.z };
            Geometory::AddLine(bottom0, bottom1, color);
            Geometory::AddLine(top0, top1, color);

            if ((segment % 6) == 0) Geometory::AddLine(bottom0, top0, color);
        }
    };

    if (drawCharacters)
    {
        // playerFeetY は プレイヤー Feet Y座標を保持し、addCylinder に渡すときに使う。
        const float playerFeetY = playerCenter.y - 0.70f;
        addCylinder(m_player.pos, playerFeetY, 0.30f, 1.40f,
            m_debugPlayerParams.characterCollisionColor);
        // 敵一覧の要素数分を順に処理する。各回で addCylinderを処理する。
        for (const EnemyState& enemy : m_enemies)
        {
            if (!enemy.alive) continue;
            // radius は 半径を保持し、addCylinder に渡すときに使う。
            const float radius = enemy.type == EnemyType::Charger ? 0.40f : 0.50f;
            // height は 高さを保持し、addCylinder に渡すときに使う。
            const float height = enemy.type == EnemyType::Charger ? 1.20f : 1.40f;
            // feetY は feet Y座標を保持し、addCylinder に渡すときに使う。
            const float feetY = enemy.grounded && !m_webTerrainTrial
                ? GetGroundWorldY(enemy.pos, enemy.depth)
                : enemy.feetWorldY;
            addCylinder(enemy.pos, feetY, radius, height,
                m_debugPlayerParams.characterCollisionColor);
        }
    }

    if (drawAttack)
    {
        constexpr int arcSegments = 24;
        // facing は Normalize から取得した facing。Normalize に渡すときに使う。
        const Vec2 facing = Normalize(m_player.attackTimer > 0.0f
            ? m_player.attackFacing
            : m_player.facing);
        // centerAngle は atan2 から取得した 中心 角度。cos に渡すときに使う。
        const float centerAngle = std::atan2(facing.y, facing.x);
        // halfAngle は XMConvertToRadians から取得した half 角度。cos に渡すときに使う。
        const float halfAngle = XMConvertToRadians(m_debugPlayerParams.attackHalfAngleDegrees);
        // y は Y座標を保持し、atan2 に渡すときに使う。
        const float y = playerCenter.y;
        // origin は 原点を保持し、AddLine に渡すときに使う。
        const XMFLOAT3 origin = { m_player.pos.x, y, m_player.pos.y };
        // previous は 直前を保持し、AddLine に渡すときに使う。
        XMFLOAT3 previous = {
            m_player.pos.x + std::cos(centerAngle - halfAngle) * m_debugPlayerParams.attackRange,
            y,
            m_player.pos.y + std::sin(centerAngle - halfAngle) * m_debugPlayerParams.attackRange };
        Geometory::AddLine(origin, previous, m_debugPlayerParams.attackCollisionColor);

        // segmentがarcSegments以下の範囲を順に処理する。各回で 線を加える。previousを更新する。
        // segment は segmentを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int segment = 1; segment <= arcSegments; ++segment)
        {
            const float rate = static_cast<float>(segment) / static_cast<float>(arcSegments);
            // angle は 角度を保持し、cos に渡すときに使う。
            const float angle = centerAngle - halfAngle + halfAngle * 2.0f * rate;
            // current は 現在を保持し、AddLine に渡すときに使う。
            const XMFLOAT3 current = {
                m_player.pos.x + std::cos(angle) * m_debugPlayerParams.attackRange,
                y,
                m_player.pos.y + std::sin(angle) * m_debugPlayerParams.attackRange };
            Geometory::AddLine(previous, current, m_debugPlayerParams.attackCollisionColor);
            previous = current;
        }

        Geometory::AddLine(previous, origin, m_debugPlayerParams.attackCollisionColor);
    }

    Geometory::DrawLines();
#else
    (void)playerCenter;
#endif
}

// 採掘 地点 Modelsを描画する。
void SceneNaraku::DrawMiningPointModels(
    const DirectX::XMFLOAT4X4& view,
    const DirectX::XMFLOAT4X4& projection,
    const DirectX::XMFLOAT3& cameraPosition)
{
    using namespace DirectX;

    if (m_miningPointModel == nullptr) return;

    // カメラ Posを設定する。
    ShaderList::SetCameraPos(cameraPosition);
    ApplySceneLighting();

    // 採掘 Pointsの要素数分を順に処理する。各回で XMStoreFloat4x4を処理する。wvp[1]を更新する。
    for (const MiningPoint& point : m_miningPoints)
    {
        // visibleInField は 表示 In Fieldのフラグ。条件分岐の切り替えに使う。
        const bool visibleInField = point.discovered || point.sensed ||
            IsNear(m_player.pos, point.pos, kNearbyMiningVisibleRange);
        if (!visibleInField) continue;

        // レイヤー インデックスを用意する。
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = FindLayerIndexAt(point.pos, point.depth);
        // cellSize は セル サイズを保持し、処理対象の数や範囲を決めるために使う。
        const float cellSize = layerIndex >= 0
            ? m_runtimeMap.terrainLayers[static_cast<std::size_t>(layerIndex)].cellSize
            : 2.0f;
        // modelScale は モデル 倍率を保持し、XMMatrixScaling に渡すときに使う。
        const float modelScale = cellSize * 0.9f / m_miningPointModelHorizontalSize;
        // groundY は ground Y座標を保持し、条件を満たすか判定するために使う。
        const float groundY = m_webTerrainTrial ? point.webFloorY : GetGroundWorldY(point.pos, point.depth);

        if (!IsInWebTerrainRange(point.pos.x, groundY, point.pos.y)) continue;

        // wvp[3]を用意する。
        // wvp は wvpを保持し、XMStoreFloat4x4 に渡すときに使う。
        XMFLOAT4X4 wvp[3] = {};
        XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(
            XMMatrixTranslation(
                -m_miningPointModelAnchor.x,
                -m_miningPointModelAnchor.y,
                -m_miningPointModelAnchor.z) *
            XMMatrixScaling(modelScale, modelScale, modelScale) *
            XMMatrixTranslation(point.pos.x, groundY, point.pos.y)));
        wvp[1] = view;
        wvp[2] = projection;
        ShaderList::SetWVP(wvp);
        m_miningPointModel->SetVertexShader(ShaderList::GetVS(ShaderList::VS_WORLD));
        m_miningPointModel->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

        // meshIndexがm_miningPointModel->GetMeshNum()未満の範囲を順に処理する。各回で マテリアルを設定する。描画を処理する。
        for (unsigned int meshIndex = 0; meshIndex < m_miningPointModel->GetMeshNum(); ++meshIndex)
        {
            // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
            const Model::Mesh* mesh = m_miningPointModel->GetMesh(meshIndex);

            if (mesh == nullptr) continue;
            // sourceMaterial は GetMaterial から取得した 元 マテリアル。後続処理を続けられるか判定するために使う。
            const Model::Material* sourceMaterial = m_miningPointModel->GetMaterial(mesh->materialID);

            if (sourceMaterial != nullptr)
            {
                // material は マテリアルを保持し、SetMaterial に渡すときに使う。
                Model::Material material = *sourceMaterial;
                ShaderList::SetMaterial(material);
            }

            m_miningPointModel->Draw(static_cast<int>(meshIndex));
        }
    }
}

// Environment_Objectsを描画する。
void SceneNaraku::DrawEnvironmentObjects(
    const DirectX::XMFLOAT4X4& view,
    const DirectX::XMFLOAT4X4& projection,
    const DirectX::XMFLOAT3& cameraPosition)
{
    using namespace DirectX;
    ShaderList::SetCameraPos(cameraPosition);
    ApplySceneLighting();

    // 描画 オブジェクトを用意する。
    // drawObject は draw オブジェクトを保持し、関連する処理で状態や値を参照するために使う。
    const auto drawObject = [&](const NarakuMap::EnvironmentObject& object)
    {
        if (!IsInWebTerrainRange(object.xz.x, object.worldY, object.xz.z)) return;
        // resourceIt は find_if から取得した resourceIt。後続処理を続けられるか判定するために使う。
        const auto resourceIt = std::find_if(
            m_environmentModels.begin(),
            m_environmentModels.end(),
            [&](const EnvironmentModelResource& resource) { return resource.id == object.modelId; });
        if (resourceIt == m_environmentModels.end() || resourceIt->model == nullptr) return;

        // レイヤー インデックスを用意する。
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, object.layerId);

        if (layerIndex < 0) return;
        const NarakuMap::TerrainLayer& layer = m_runtimeMap.terrainLayers[layerIndex];
        // footprintX は footprint X座標を保持し、swap に渡すときに使う。
        int footprintX = resourceIt->footprintX;
        // footprintZ は footprint Z座標を保持し、swap に渡すときに使う。
        int footprintZ = resourceIt->footprintZ;

        if ((object.rotationQuarterTurns & 1) != 0) std::swap(footprintX, footprintZ);
        // position は 位置を保持し、GetGroundWorldY に渡すときに使う。
        Vec2 position = { object.xz.x, object.xz.z };

        if (object.footprintAnchored)
        {
            position.x += static_cast<float>(footprintX - 1) * layer.cellSize * 0.5f;
            position.y += static_cast<float>(footprintZ - 1) * layer.cellSize * 0.5f;
        }

        // groundY は ground Y座標を保持し、XMMatrixTranslation に渡すときに使う。
        const float groundY = object.followTerrain
            ? GetGroundWorldY(position, layer.layerDepth) : object.worldY;

        // wvp[3]を用意する。
        // wvp は wvpを保持し、XMStoreFloat4x4 に渡すときに使う。
        XMFLOAT4X4 wvp[3] = {};
        XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(
            XMMatrixTranslation(
                -resourceIt->placementAnchor.x,
                -resourceIt->placementAnchor.y,
                -resourceIt->placementAnchor.z) *
            XMMatrixScaling(object.scaleX, object.scaleY, object.scaleZ) *
            XMMatrixRotationY(XM_PIDIV2 * static_cast<float>(object.rotationQuarterTurns)) *
            XMMatrixTranslation(position.x, groundY + object.offsetY, position.y)));
        wvp[1] = view;
        wvp[2] = projection;
        ShaderList::SetWVP(wvp);
        resourceIt->model->SetVertexShader(ShaderList::GetVS(ShaderList::VS_WORLD));
        resourceIt->model->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

        // meshIndexがresourceIt->model->GetMeshNum()未満の範囲を順に処理する。各回で マテリアルを設定する。描画を処理する。
        for (unsigned int meshIndex = 0; meshIndex < resourceIt->model->GetMeshNum(); ++meshIndex)
        {
            // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
            const Model::Mesh* mesh = resourceIt->model->GetMesh(meshIndex);

            if (mesh == nullptr) continue;
            // sourceMaterial は GetMaterial から取得した 元 マテリアル。後続処理を続けられるか判定するために使う。
            const Model::Material* sourceMaterial = resourceIt->model->GetMaterial(mesh->materialID);

            if (sourceMaterial != nullptr)
            {
                // material は マテリアルを保持し、SetMaterial に渡すときに使う。
                Model::Material material = *sourceMaterial;
                ShaderList::SetMaterial(material);
            }

            resourceIt->model->Draw(static_cast<int>(meshIndex));
        }
    };

    // m_runtimeMap.environmentObjectsの要素数分を順に処理する。各回で 描画 オブジェクトを処理する。
    for (const NarakuMap::EnvironmentObject& object : m_runtimeMap.environmentObjects)
    {
        drawObject(object);
    }

    // can 帰還 Hereを用意する。
    // canReturnHere は canReturnHereのフラグ。条件分岐の切り替えに使う。
    const bool canReturnHere = m_hookTrial || m_webTerrainTrial || (m_currentAreaIndex >= 0 &&
        m_currentAreaIndex < static_cast<int>(m_areas.size()) &&
        m_areas[static_cast<std::size_t>(m_currentAreaIndex)].canReturn);
    if (canReturnHere)
    {
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = FindLayerIndexAt(m_returnPoint, m_returnDepth);

        if (layerIndex >= 0)
        {
            // resourceIt は find_if から取得した resourceIt。後続処理を続けられるか判定するために使う。
            const auto resourceIt = std::find_if(
                m_environmentModels.begin(),
                m_environmentModels.end(),
                [](const EnvironmentModelResource& resource)
                {
                    return resource.id == "surface_facility_abyss_entrance";
                });
            if (resourceIt == m_environmentModels.end() || resourceIt->model == nullptr) return;

            // & layerを用意する。
            const NarakuMap::TerrainLayer& layer =
                m_runtimeMap.terrainLayers[static_cast<std::size_t>(layerIndex)];
            // modelScale は モデル 倍率を保持し、関連する処理で状態や値を参照するために使う。
            const float modelScale = layer.cellSize * 0.9f / resourceIt->horizontalSize;
            // returnGate は returnGateを保持し、drawObject に渡すときに使う。
            NarakuMap::EnvironmentObject returnGate;
            returnGate.modelId = "surface_facility_abyss_entrance";
            returnGate.xz = { m_returnPoint.x, m_returnPoint.y };
            returnGate.layerId = layer.id;

            if (m_webTerrainTrial)
            {
                returnGate.followTerrain = false;
                returnGate.worldY = m_webTerrainReturnY;
            }

            returnGate.scaleX = modelScale;
            returnGate.scaleY = modelScale;
            returnGate.scaleZ = modelScale;
            drawObject(returnGate);
        }
    }
}

// Base_Modelsを描画する。
void SceneNaraku::DrawBaseModels(
    const DirectX::XMFLOAT4X4& view,
    const DirectX::XMFLOAT4X4& projection,
    const DirectX::XMFLOAT3& cameraPosition)
{
    using namespace DirectX;
    ShaderList::SetCameraPos(cameraPosition);
    ApplySceneLighting();

    // m_runtimeMap.basesの要素数分を順に処理する。各回で XMStoreFloat4x4を処理する。wvp[1]を更新する。
    for (const NarakuMap::BasePoint& basePoint : m_runtimeMap.bases)
    {
        // resourceIndex は resource インデックスを保持し、配列や一覧の参照位置を指定する。
        const std::size_t resourceIndex = basePoint.type == NarakuMap::BaseType::SecondBase ? 0u : 1u;
        const BaseModelResource& resource = m_baseModels[resourceIndex];

        if (resource.model == nullptr) continue;

        // レイヤー インデックスを用意する。
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, basePoint.layerId);

        if (layerIndex < 0) continue;
        const NarakuMap::TerrainLayer& layer = m_runtimeMap.terrainLayers[static_cast<std::size_t>(layerIndex)];
        // position は 位置を保持し、GetGroundWorldY に渡すときに使う。
        const Vec2 position = {
            basePoint.xz.x + basePoint.modelOffsetX,
            basePoint.xz.z + basePoint.modelOffsetZ };
        // groundY は GetGroundWorldY から取得した ground Y座標。XMMatrixTranslation に渡すときに使う。
        const float groundY = GetGroundWorldY(position, layer.layerDepth);
        // targetSize は 対象 サイズを保持し、処理対象の数や範囲を決めるために使う。
        const float targetSize = layer.cellSize * static_cast<float>(basePoint.footprintCells);
        // modelScale は モデル 倍率を保持し、XMMatrixScaling に渡すときに使う。
        const float modelScale = targetSize / resource.horizontalSize;

        // wvp[3]を用意する。
        // wvp は wvpを保持し、XMStoreFloat4x4 に渡すときに使う。
        XMFLOAT4X4 wvp[3] = {};
        XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(
            XMMatrixTranslation(
                -resource.placementAnchor.x,
                -resource.placementAnchor.y,
                -resource.placementAnchor.z) *
            XMMatrixScaling(modelScale, modelScale, modelScale) *
            XMMatrixTranslation(position.x, groundY + basePoint.modelOffsetY, position.y)));
        wvp[1] = view;
        wvp[2] = projection;
        ShaderList::SetWVP(wvp);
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
}

// ロープ Modelsを描画する。
void SceneNaraku::DrawRopeModels(
    const DirectX::XMFLOAT4X4& view,
    const DirectX::XMFLOAT4X4& projection,
    const DirectX::XMFLOAT3& cameraPosition)
{
    using namespace DirectX;

    if (m_ropeModel == nullptr) return;

    // カメラ Posを設定する。
    ShaderList::SetCameraPos(cameraPosition);
    ApplySceneLighting();

    // 元 軸を用意する。
    // sourceAxis は 元 軸を保持し、XMVector3Dot に渡すときに使う。
    const XMVECTOR sourceAxis = m_ropeModelLengthAxis == 0
        ? XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f)
        : (m_ropeModelLengthAxis == 1
            ? XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f)
            : XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f));

    // ロープ Pointsの要素数分を順に処理する。各回で descentDirectionを更新する。XMStoreFloat4x4を処理する。
    for (const RopePoint& rope : m_ropePoints)
    {
        // traversal は GetRopeTraversalEndpoints から取得した traversal。Distance に渡すときに使う。
        const RopeTraversalEndpoints traversal = GetRopeTraversalEndpoints(rope);

        // descentDirectionを用意する。
        // descentDirection は Normalize から取得した descent 方向。後続処理を続けられるか判定するために使う。
        Vec2 descentDirection = Normalize(Sub(rope.bottomPos, rope.topPos));

        if (Distance({}, descentDirection) <= 0.001f)
        {
            descentDirection = { 0.0f, 1.0f };
        }

        // 条件 (m_ropeSupportModel != nullptr) を確認する。
        if (m_ropeSupportModel != nullptr)
        {
            // supportScale は 支持 倍率を保持し、XMMatrixScaling に渡すときに使う。
            const float supportScale = kRopeSupportHeight / m_ropeSupportSize.y;
            // supportForwardSize は 支持 Forward サイズを保持し、処理対象の数や範囲を決めるために使う。
            const float supportForwardSize = m_ropeSupportForwardAxis == 0
                ? m_ropeSupportSize.x
                : m_ropeSupportSize.z;
            // outsideDistance は Distance から取得した outside 距離。後続の計算や参照に使う。
            const float outsideDistance = Distance(traversal.supportPosition, traversal.topPosition);
            // sourceDirection は 元 方向を保持し、atan2 に渡すときに使う。
            const Vec2 sourceDirection = m_ropeSupportForwardAxis == 0
                ? Vec2{ 1.0f, 0.0f }
                : Vec2{ 0.0f, 1.0f };
            // supportYaw は 支持 水平角を保持し、XMMatrixRotationY に渡すときに使う。
            const float supportYaw = std::atan2(
                sourceDirection.y * descentDirection.x - sourceDirection.x * descentDirection.y,
                sourceDirection.x * descentDirection.x + sourceDirection.y * descentDirection.y) + XM_PI;
            // supportForwardScale は 支持 Forward 倍率を保持し、関連する処理で状態や値を参照するために使う。
            const float supportForwardScale = outsideDistance > 0.0f
                ? outsideDistance / std::max(0.001f, supportForwardSize * 0.5f)
                : supportScale;
            // supportScaleX は 支持 倍率 X座標を保持し、XMMatrixScaling に渡すときに使う。
            const float supportScaleX = m_ropeSupportForwardAxis == 0 ? supportForwardScale : supportScale;
            // supportScaleZ は 支持 倍率 Z座標を保持し、XMMatrixScaling に渡すときに使う。
            const float supportScaleZ = m_ropeSupportForwardAxis == 2 ? supportForwardScale : supportScale;

            // supportWvp[3]を用意する。
            // supportWvp は 支持 Wvpを保持し、XMStoreFloat4x4 に渡すときに使う。
            XMFLOAT4X4 supportWvp[3] = {};
            XMStoreFloat4x4(&supportWvp[0], XMMatrixTranspose(
                XMMatrixTranslation(
                    -m_ropeSupportAnchor.x,
                    -m_ropeSupportAnchor.y,
                    -m_ropeSupportAnchor.z) *
                XMMatrixScaling(supportScaleX, supportScale, supportScaleZ) *
                XMMatrixRotationY(supportYaw) *
                XMMatrixTranslation(
                    traversal.supportPosition.x,
                    traversal.supportGroundWorldY,
                    traversal.supportPosition.y)));
            supportWvp[1] = view;
            supportWvp[2] = projection;
            ShaderList::SetWVP(supportWvp);
            m_ropeSupportModel->SetVertexShader(ShaderList::GetVS(ShaderList::VS_WORLD));
            m_ropeSupportModel->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

            // meshIndexがm_ropeSupportModel->GetMeshNum()未満の範囲を順に処理する。各回で material.pTextureを更新する。マテリアルを設定する。
            for (unsigned int meshIndex = 0; meshIndex < m_ropeSupportModel->GetMeshNum(); ++meshIndex)
            {
                // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
                const Model::Mesh* mesh = m_ropeSupportModel->GetMesh(meshIndex);

                if (mesh == nullptr) continue;
                // sourceMaterial は GetMaterial から取得した 元 マテリアル。後続処理を続けられるか判定するために使う。
                const Model::Material* sourceMaterial = m_ropeSupportModel->GetMaterial(mesh->materialID);

                if (sourceMaterial == nullptr) continue;
                // material は マテリアルを保持し、SetMaterial に渡すときに使う。
                Model::Material material = *sourceMaterial;

                if (m_ropeSupportTexture != nullptr) material.pTexture = m_ropeSupportTexture;
                ShaderList::SetMaterial(material);
                m_ropeSupportModel->Draw(static_cast<int>(meshIndex));
            }
        }

        // topを用意する。
        // top は XMVectorSet から取得した top。XMVectorSubtract に渡すときに使う。
        const XMVECTOR top = XMVectorSet(
            traversal.topPosition.x, traversal.topWorldY, traversal.topPosition.y, 0.0f);
        // bottom は XMVectorSet から取得した bottom。XMVectorSubtract に渡すときに使う。
        const XMVECTOR bottom = XMVectorSet(
            traversal.bottomPosition.x, traversal.bottomWorldY, traversal.bottomPosition.y, 0.0f);
        // segment は XMVectorSubtract から取得した segment。XMVector3Length に渡すときに使う。
        const XMVECTOR segment = XMVectorSubtract(bottom, top);
        // segmentLength は XMVectorGetX から取得した segment 長さ。後続処理を続けられるか判定するために使う。
        const float segmentLength = XMVectorGetX(XMVector3Length(segment));

        if (segmentLength <= 0.001f) continue;

        // 対象 軸を用意する。
        // targetAxis は XMVectorScale から取得した 対象 軸。XMVector3Dot に渡すときに使う。
        const XMVECTOR targetAxis = XMVectorScale(segment, 1.0f / segmentLength);
        // axisDot は 軸 Dotを保持し、条件を満たすか判定するために使う。
        const float axisDot = std::max(-1.0f, std::min(1.0f,
            XMVectorGetX(XMVector3Dot(sourceAxis, targetAxis))));
        // rotation は XMMatrixIdentity から取得した rotation。XMMatrixTranspose に渡すときに使う。
        XMMATRIX rotation = XMMatrixIdentity();

        if (axisDot < 0.9999f)
        {
            // rotationAxis は XMVector3Cross から取得した rotation 軸。XMVector3Normalize に渡すときに使う。
            XMVECTOR rotationAxis = XMVector3Cross(sourceAxis, targetAxis);

            if (axisDot <= -0.9999f)
            {
                // perpendicular は perpendicularを保持し、XMVector3Cross に渡すときに使う。
                const XMVECTOR perpendicular = m_ropeModelLengthAxis == 0
                    ? XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f)
                    : XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f);
                rotationAxis = XMVector3Normalize(XMVector3Cross(sourceAxis, perpendicular));
            }
            else
            {
                rotationAxis = XMVector3Normalize(rotationAxis);
            }

            rotation = XMMatrixRotationAxis(rotationAxis, std::acos(axisDot));
        }

        // scaleXを用意する。
        // scaleX は 倍率 X座標を保持し、XMMatrixScaling に渡すときに使う。
        float scaleX = kRopeVisualDiameter / m_ropeModelSize.x;
        // scaleY は 倍率 Y座標を保持し、XMMatrixScaling に渡すときに使う。
        float scaleY = kRopeVisualDiameter / m_ropeModelSize.y;
        // scaleZ は 倍率 Z座標を保持し、XMMatrixScaling に渡すときに使う。
        float scaleZ = kRopeVisualDiameter / m_ropeModelSize.z;

        if (m_ropeModelLengthAxis == 0) scaleX = segmentLength / m_ropeModelSize.x;
        else if (m_ropeModelLengthAxis == 1) scaleY = segmentLength / m_ropeModelSize.y;
        else scaleZ = segmentLength / m_ropeModelSize.z;

        // middleを用意する。
        // middle は middleを保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 middle = {};
        XMStoreFloat3(&middle, XMVectorScale(XMVectorAdd(top, bottom), 0.5f));
        // wvp は wvpを保持し、XMStoreFloat4x4 に渡すときに使う。
        XMFLOAT4X4 wvp[3] = {};
        XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(
            XMMatrixTranslation(-m_ropeModelCenter.x, -m_ropeModelCenter.y, -m_ropeModelCenter.z) *
            XMMatrixScaling(scaleX, scaleY, scaleZ) *
            rotation *
            XMMatrixTranslation(middle.x, middle.y, middle.z)));
        wvp[1] = view;
        wvp[2] = projection;
        ShaderList::SetWVP(wvp);
        m_ropeModel->SetVertexShader(ShaderList::GetVS(ShaderList::VS_WORLD));
        m_ropeModel->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

        // meshIndexがm_ropeModel->GetMeshNum()未満の範囲を順に処理する。各回で material.pTextureを更新する。マテリアルを設定する。
        for (unsigned int meshIndex = 0; meshIndex < m_ropeModel->GetMeshNum(); ++meshIndex)
        {
            // mesh は GetMesh から取得した メッシュ。後続処理を続けられるか判定するために使う。
            const Model::Mesh* mesh = m_ropeModel->GetMesh(meshIndex);

            if (mesh == nullptr) continue;
            // sourceMaterial は GetMaterial から取得した 元 マテリアル。後続処理を続けられるか判定するために使う。
            const Model::Material* sourceMaterial = m_ropeModel->GetMaterial(mesh->materialID);

            if (sourceMaterial == nullptr) continue;
            // material は マテリアルを保持し、SetMaterial に渡すときに使う。
            Model::Material material = *sourceMaterial;

            if (m_ropeTexture != nullptr) material.pTexture = m_ropeTexture;
            ShaderList::SetMaterial(material);
            m_ropeModel->Draw(static_cast<int>(meshIndex));
        }
    }
}

// プレイヤー 中心を更新する。playerCenter.yを更新する。
void SceneNaraku::SetupFieldCamera3D(
    DirectX::XMFLOAT4X4& view,
    DirectX::XMFLOAT4X4& projection,
    DirectX::XMFLOAT3& cameraPosition,
    DirectX::XMFLOAT3& playerCenter)
{
    using namespace DirectX;

    // プレイヤー位置を3D描画用の注視点に変換します。
    const float playerHeightOffset = (m_player.onRope && m_activeRope >= 0
        ? (m_player.feetWorldY - GetGroundWorldY(
            m_player.pos, m_player.depth, m_player.floorLayerId))
        : GetPlayerAirborneOffset()) + m_layerTransitionVisualOffset;
    playerCenter = ToWorld3D(m_player.pos, m_player.depth, 0.7f + playerHeightOffset);

    if (m_webTerrainTrial || (m_hookTrial && !m_player.grounded && !m_player.onRope))
        playerCenter.y = m_player.feetWorldY + 0.7f;

    // 初期状態でも同じ制約を適用し、最初の右ドラッグ前にカメラが高くなりすぎないようにします。
    NormalizeCameraSettings();
    // verticalOffset は vertical オフセットを保持し、sqrt に渡すときに使う。
    const float verticalOffset = std::sin(m_cameraPitch) * m_cameraDistance;

    // 斜め見下ろしになるように、プレイヤーの右後ろ上方へカメラを置きます。
    // プレイヤーを注視点に固定し、yaw/pitchから一定距離の軌道位置を算出します。
    const float horizontalDistance = std::sqrt(std::max(
        0.0f,
        m_cameraDistance * m_cameraDistance - verticalOffset * verticalOffset));
    // eye は XMVectorSet から取得した eye。XMVectorSubtract に渡すときに使う。
    XMVECTOR eye = XMVectorSet(
        playerCenter.x + std::sin(m_cameraYaw) * horizontalDistance,
        playerCenter.y + verticalOffset,
        playerCenter.z + std::cos(m_cameraYaw) * horizontalDistance,
        0.0f);

    // カメラは常にプレイヤー付近を向くようにします。
    XMVECTOR target = XMVectorSet(playerCenter.x, playerCenter.y, playerCenter.z, 0.0f);

    // 対象 To Desired Eyeを用意する。
    // targetToDesiredEye は XMVectorSubtract から取得した 対象 To Desired Eye。XMVector3Length に渡すときに使う。
    const XMVECTOR targetToDesiredEye = XMVectorSubtract(eye, target);
    // desiredCameraDistance は XMVectorGetX から取得した desired カメラ 距離。XMVectorScale に渡すときに使う。
    const float desiredCameraDistance = XMVectorGetX(XMVector3Length(targetToDesiredEye));
    // cameraDirection は カメラ 方向を保持し、XMVector3Cross に渡すときに使う。
    const XMVECTOR cameraDirection = desiredCameraDistance > 0.0001f
        ? XMVectorScale(targetToDesiredEye, 1.0f / desiredCameraDistance)
        : XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f);
    // nearestTerrainDistance は nearest 地形 距離を保持し、条件を満たすか判定するために使う。
    float nearestTerrainDistance = desiredCameraDistance;

    if (m_webTerrainTrial)
    {
        // desiredEye は desiredEyeを保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 desiredEye;
        XMStoreFloat3(&desiredEye, eye);
        nearestTerrainDistance = m_webTerrainCollision.Raycast(
            {playerCenter.x, playerCenter.y, playerCenter.z},
            {desiredEye.x, desiredEye.y, desiredEye.z}, 0.75f);
    }

    // 記録 地形 Intersectionを用意する。
    // recordTerrainIntersection は record 地形 Intersectionを保持し、関連する処理で状態や値を参照するために使う。
    const auto recordTerrainIntersection = [&](const XMFLOAT3& a, const XMFLOAT3& b, const XMFLOAT3& c)
    {
        // epsilon は epsilonを保持し、条件を満たすか判定するために使う。
        constexpr float epsilon = 0.00001f;
        // vertexA は XMLoadFloat3 から取得した 頂点 A。XMVectorSubtract に渡すときに使う。
        const XMVECTOR vertexA = XMLoadFloat3(&a);
        // edgeAB は XMVectorSubtract から取得した edgeAB。XMVector3Dot に渡すときに使う。
        const XMVECTOR edgeAB = XMVectorSubtract(XMLoadFloat3(&b), vertexA);
        // edgeAC は XMVectorSubtract から取得した edgeAC。XMVector3Cross に渡すときに使う。
        const XMVECTOR edgeAC = XMVectorSubtract(XMLoadFloat3(&c), vertexA);
        // perpendicular は XMVector3Cross から取得した perpendicular。XMVector3Dot に渡すときに使う。
        const XMVECTOR perpendicular = XMVector3Cross(cameraDirection, edgeAC);
        // determinant は XMVectorGetX から取得した determinant。後続処理を続けられるか判定するために使う。
        const float determinant = XMVectorGetX(XMVector3Dot(edgeAB, perpendicular));

        if (std::fabs(determinant) < epsilon) return;

        // inverseDeterminantを用意する。
        const float inverseDeterminant = 1.0f / determinant;
        // originOffset は XMVectorSubtract から取得した 原点 オフセット。XMVector3Dot に渡すときに使う。
        const XMVECTOR originOffset = XMVectorSubtract(target, vertexA);
        // triangleU は triangleUを保持し、条件を満たすか判定するために使う。
        const float triangleU = XMVectorGetX(XMVector3Dot(originOffset, perpendicular)) * inverseDeterminant;

        if (triangleU < 0.0f || triangleU > 1.0f) return;

        // crossを用意する。
        // cross は XMVector3Cross から取得した cross。XMVector3Dot に渡すときに使う。
        const XMVECTOR cross = XMVector3Cross(originOffset, edgeAB);
        // triangleV は triangleVを保持し、条件を満たすか判定するために使う。
        const float triangleV = XMVectorGetX(XMVector3Dot(cameraDirection, cross)) * inverseDeterminant;

        if (triangleV < 0.0f || triangleU + triangleV > 1.0f) return;

        // 距離を用意する。
        // distance は 距離を保持し、条件を満たすか判定するために使う。
        const float distance = XMVectorGetX(XMVector3Dot(edgeAC, cross)) * inverseDeterminant;

        if (distance > 0.75f && distance < nearestTerrainDistance)
            nearestTerrainDistance = distance;
    };

    // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で 記録 地形 Intersectionを処理する。
    for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
    {
        if (layer.previewOnly) continue;
        // cellZがlayer.gridHeight - 1未満の範囲を順に処理する。各回で 記録 地形 Intersectionを処理する。
        for (int cellZ = 0; cellZ < layer.gridHeight - 1; ++cellZ)
        {
            // cellXがlayer.gridWidth - 1未満の範囲を順に処理する。各回で 記録 地形 Intersectionを処理する。
            for (int cellX = 0; cellX < layer.gridWidth - 1; ++cellX)
            {
                // flags は GetCellAttributeFlags から取得した フラグ。後続処理を続けられるか判定するために使う。
                const std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, cellX, cellZ);

                if ((flags & (NarakuMap::CellAttributeRemoved | NarakuMap::CellAttributeHole)) != 0u) continue;
                if (!NarakuMap::IsVertexEnabled(layer, cellX, cellZ) ||
                    !NarakuMap::IsVertexEnabled(layer, cellX + 1, cellZ) ||
                    !NarakuMap::IsVertexEnabled(layer, cellX, cellZ + 1) ||
                    !NarakuMap::IsVertexEnabled(layer, cellX + 1, cellZ + 1)) continue;
                // a は GetTerrainVertexWorld3D から取得した a。XMLoadFloat3 に渡すときに使う。
                const XMFLOAT3 a = GetTerrainVertexWorld3D(layer, cellX, cellZ);
                // b は GetTerrainVertexWorld3D から取得した b。XMLoadFloat3 に渡すときに使う。
                const XMFLOAT3 b = GetTerrainVertexWorld3D(layer, cellX + 1, cellZ);
                // c は GetTerrainVertexWorld3D から取得した c。XMLoadFloat3 に渡すときに使う。
                const XMFLOAT3 c = GetTerrainVertexWorld3D(layer, cellX, cellZ + 1);
                // d は GetTerrainVertexWorld3D から取得した d。recordTerrainIntersection に渡すときに使う。
                const XMFLOAT3 d = GetTerrainVertexWorld3D(layer, cellX + 1, cellZ + 1);
                recordTerrainIntersection(a, b, c);
                recordTerrainIntersection(b, d, c);
            }
        }
    }

    // 衝突判定 対象 距離を用意する。
    // collisionTargetDistance は 衝突判定 対象 距離を保持し、条件を満たすか判定するために使う。
    const float collisionTargetDistance = std::max(
        1.25f, std::min(desiredCameraDistance, nearestTerrainDistance - 0.30f));
    if (m_cameraCollisionDistance < 0.0f || collisionTargetDistance < m_cameraCollisionDistance)
        m_cameraCollisionDistance = collisionTargetDistance;
    else
        m_cameraCollisionDistance = std::min(
            collisionTargetDistance, m_cameraCollisionDistance + 8.0f * kDt);
    eye = XMVectorAdd(target, XMVectorScale(cameraDirection, m_cameraCollisionDistance));

    // 条件 (m_cameraShakeTimer > 0.0f) を確認する。
    if (m_cameraShakeTimer > 0.0f)
    {
        // elapsed は 処理開始からの経過時間。進み具合や終了条件の判定に使う。
        const float elapsed = kCameraShakeDuration - m_cameraShakeTimer;
        const float attenuation = m_cameraShakeTimer / kCameraShakeDuration;
        // shakeX は shake X座標を保持し、XMVectorSet に渡すときに使う。
        const float shakeX = std::sin(elapsed * 92.0f) * kCameraShakeAmplitude * attenuation;
        // shakeY は shake Y座標を保持し、XMVectorSet に渡すときに使う。
        const float shakeY = std::cos(elapsed * 117.0f) * kCameraShakeAmplitude * attenuation;
        eye = XMVectorAdd(eye, XMVectorSet(shakeX, shakeY, 0.0f, 0.0f));
        target = XMVectorAdd(target, XMVectorSet(-shakeX * 0.25f, -shakeY * 0.15f, 0.0f, 0.0f));
    }

#if defined(_DEBUG)
    if (m_webDebugFlight)
    {
        eye = XMVectorSet(m_webDebugFlightEye.x, m_webDebugFlightEye.y, m_webDebugFlightEye.z, 0.0f);
        const auto forward = GetWebDebugFlightForward();
        target = XMVectorAdd(eye, XMLoadFloat3(&forward));
    }
#endif
    // DirectXの標準的な上方向を使ってビュー行列を作ります。
    const XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);

    // 既存Geometoryはビュー/射影を転置して渡す設計なので、Main.cpp側の使い方に合わせます。
    XMStoreFloat4x4(&view, XMMatrixTranspose(XMMatrixLookAtLH(eye, target, up)));
    Geometory::SetView(view);
    Sprite::SetView(view);

    // 画面比率を使って、デバッグ用の遠近投影を設定します。
    const float aspect = static_cast<float>(SCREEN_WIDTH) / static_cast<float>(SCREEN_HEIGHT);
    // farPlane は farPlaneを保持し、XMMatrixPerspectiveFovLH に渡すときに使う。
    const float farPlane = m_webTerrainTrial
        ? std::max(500.0f, m_webTerrainRange + m_cameraCollisionDistance + 1.0f)
        : 500.0f;
    XMStoreFloat4x4(&projection, XMMatrixTranspose(XMMatrixPerspectiveFovLH(XMConvertToRadians(55.0f), aspect, 0.1f, farPlane)));
    Geometory::SetProjection(projection);
    Sprite::SetProjection(projection);
    XMStoreFloat3(&cameraPosition, eye);
}

// フィールド Sky3 Dを描画する。
void SceneNaraku::DrawFieldSky3D(
    const DirectX::XMFLOAT4X4& view,
    const DirectX::XMFLOAT4X4& projection,
    const DirectX::XMFLOAT3& cameraPosition)
{
    (void)view;
    (void)projection;
    (void)cameraPosition;

    if (m_webTerrainTrial)
    {
        // tint は GetWebTerrainFogColor から取得した tint。後続の計算や参照に使う。
        const auto tint = GetWebTerrainFogColor(m_player.feetWorldY, m_webTerrainBoundaryY + 0.5f);
        // background は backgroundを保持し、Clear に渡すときに使う。
        const float background[] = {tint.x, tint.y, tint.z, tint.w};
        GetDefaultRTV()->Clear(background);
    }
}

// フィールド ワールド Geometry3 Dを描画する。
void SceneNaraku::DrawFieldWorldGeometry3D(
    const DirectX::XMFLOAT4X4& view,
    const DirectX::XMFLOAT4X4& projection,
    const DirectX::XMFLOAT3& cameraPosition)
{
    using namespace DirectX;

    // 3Dデバッグ描画は深度テストを有効にして、前後関係を分かりやすくします。
    SetDepthTest(true);

    // Culling モードを設定する。
    SetCullingMode(D3D11_CULL_BACK);
    SetBlendMode(BLEND_NONE);
    DrawWebTerrainMeshes(view, projection);
    DrawEnvironmentObjects(view, projection, cameraPosition);
    DrawBaseModels(view, projection, cameraPosition);
    DrawRopeModels(view, projection, cameraPosition);
    DrawMiningPointModels(view, projection, cameraPosition);

    // 半透明床は両面から見える方がデバッグしやすいので、カリングを切ります。
    SetCullingMode(D3D11_CULL_NONE);

    // 既存の半透明床と同じ合成結果になるよう、バッチ描画でもアルファブレンドを有効にします。
    SetBlendMode(BLEND_ALPHA);
    m_terrainFloorVertexCounts.fill(0);

    // get レイヤー 床 色を用意する。
    // getLayerFloorColor は get レイヤー 床 色を保持し、applyGameplayLayerAlpha に渡すときに使う。
    auto getLayerFloorColor = [](int textureId) -> DirectX::XMFLOAT4
    {
        // (textureId) に応じて 1 と 2 と 3 と 既定値 などの処理を振り分ける。
        switch (textureId)
        {
        case 1: return { 0.42f, 0.33f, 0.20f, 1.0f };
        case 2: return { 0.25f, 0.36f, 0.55f, 1.0f };
        case 3: return { 0.25f, 0.45f, 0.36f, 1.0f };
        default: return { 0.18f, 0.45f, 0.30f, 1.0f };
        }
    };

    // 現在は地形を常に不透明で描画します。
    auto applyGameplayLayerAlpha = [](const NarakuMap::TerrainLayer& layer, XMFLOAT4 color) -> XMFLOAT4
    {
        if (layer.previewOnly)
        {
            color.x *= 0.45f;
            color.y *= 0.45f;
            color.z *= 0.55f;
        }

        color.w = 1.0f;
        return color;
    };

    // 実際の有効セルだけを不透明な地形として描画し、削除セルは穴として残します。
    for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
    {
        // cellZがlayer.gridHeight - 1未満の範囲を順に処理する。各回で 地形 床 セルを末尾に追加する。水場 色を更新する。
        // cellZ は セル Z座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int cellZ = 0; cellZ < layer.gridHeight - 1; ++cellZ)
        {
            // cellXがlayer.gridWidth - 1未満の範囲を順に処理する。各回で 地形 床 セルを末尾に追加する。水場 色を更新する。
            // cellX は セル X座標を現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int cellX = 0; cellX < layer.gridWidth - 1; ++cellX)
            {
                // flags は GetCellAttributeFlags から取得した フラグ。後続処理を続けられるか判定するために使う。
                const std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, cellX, cellZ);

                if ((flags & (NarakuMap::CellAttributeRemoved | NarakuMap::CellAttributeHole)) != 0u)
                {
                    continue;
                }

                // 条件 (!NarakuMap::IsVertexEnabled(layer, cellX, cellZ) || !NarakuMap::IsVertexEnabled(l など を確認する。
                if (!NarakuMap::IsVertexEnabled(layer, cellX, cellZ) ||
                    !NarakuMap::IsVertexEnabled(layer, cellX + 1, cellZ) ||
                    !NarakuMap::IsVertexEnabled(layer, cellX, cellZ + 1) ||
                    !NarakuMap::IsVertexEnabled(layer, cellX + 1, cellZ + 1))
                {
                    continue;
                }

                // aを用意する。
                // a は GetTerrainVertexWorld3D から取得した a。AppendTerrainFloorCell に渡すときに使う。
                const XMFLOAT3 a = GetTerrainVertexWorld3D(layer, cellX, cellZ, -0.05f);
                // b は GetTerrainVertexWorld3D から取得した b。AppendTerrainFloorCell に渡すときに使う。
                const XMFLOAT3 b = GetTerrainVertexWorld3D(layer, cellX + 1, cellZ, -0.05f);
                // c は GetTerrainVertexWorld3D から取得した c。AppendTerrainFloorCell に渡すときに使う。
                const XMFLOAT3 c = GetTerrainVertexWorld3D(layer, cellX, cellZ + 1, -0.05f);
                // d は GetTerrainVertexWorld3D から取得した d。AppendTerrainFloorCell に渡すときに使う。
                const XMFLOAT3 d = GetTerrainVertexWorld3D(layer, cellX + 1, cellZ + 1, -0.05f);
                // groundTextureId は GetCellGroundTextureId から取得した ground テクスチャ ID。getLayerFloorColor に渡すときに使う。
                const int groundTextureId = NarakuMap::GetCellGroundTextureId(layer, cellX, cellZ);
                // cellColor は applyGameplayLayerAlpha から取得した セル 色。AppendTerrainFloorCell に渡すときに使う。
                const XMFLOAT4 cellColor = applyGameplayLayerAlpha(layer, getLayerFloorColor(groundTextureId));
                AppendTerrainFloorCell(
                    a, b, c, d,
                    GetTerrainVertexNormal(layer, cellX, cellZ),
                    GetTerrainVertexNormal(layer, cellX + 1, cellZ),
                    GetTerrainVertexNormal(layer, cellX, cellZ + 1),
                    GetTerrainVertexNormal(layer, cellX + 1, cellZ + 1),
                    cellColor,
                    groundTextureId);

                // 水場 色を用意する。
                // waterColor は water 色を保持し、条件を満たすか判定するために使う。
                XMFLOAT4 waterColor = {};

                if ((flags & NarakuMap::CellAttributeWaterLake) != 0u)
                    waterColor = { 0.06f, 0.40f, 0.78f, 0.64f };
                else if ((flags & NarakuMap::CellAttributeWaterPond) != 0u)
                    waterColor = { 0.12f, 0.58f, 0.90f, 0.54f };
                else if ((flags & NarakuMap::CellAttributeWaterPuddle) != 0u)
                    waterColor = { 0.22f, 0.72f, 0.96f, 0.44f };
                if (waterColor.w > 0.0f)
                {
                    // raiseWater は raiseWaterを保持し、AppendTerrainFloorOverlayCell に渡すときに使う。
                    auto raiseWater = [](XMFLOAT3 position)
                    {
                        position.y += 0.025f;
                        return position;
                    };
                    AppendTerrainFloorOverlayCell(
                        raiseWater(a), raiseWater(b), raiseWater(c), raiseWater(d), waterColor);
                }
            }
        }
    }

    // 条件 (GetCurrentDepth() == 1 && !m_webTerrainTrial) を確認する。
    if (GetCurrentDepth() == 1 && !m_webTerrainTrial)
    {
        // lowestTerrainY は lowest 地形 Y座標を保持し、AppendTerrainFloorQuad に渡すときに使う。
        float lowestTerrainY = m_player.feetWorldY;

        // m_runtimeMap.terrainLayersの要素数分を順に処理する。各回で lowest 地形 Yを更新する。
        for (const NarakuMap::TerrainLayer& layer : m_runtimeMap.terrainLayers)
        {
            // layer.heightsの要素数分を順に処理する。各回で lowest 地形 Yを更新する。
            for (float height : layer.heights)
            {
                lowestTerrainY = std::min(lowestTerrainY, layer.baseWorldY + height);
            }
        }

        // abyssPlaneSize は abyss Plane サイズを保持し、AppendTerrainFloorQuad に渡すときに使う。
        const float abyssPlaneSize = std::max(120.0f, m_worldHalfSize * 5.0f);
        AppendTerrainFloorQuad(
            { 0.0f, lowestTerrainY - 42.0f, 0.0f },
            { abyssPlaneSize, abyssPlaneSize },
            { 0.95f, 0.035f, 0.012f, 0.92f });
    }

    // ロープ穴の目印として、地上側に暗い半透明板を重ねます。
    for (const RopePoint& rope : m_ropePoints)
    {
        AppendTerrainFloorQuad(ToWorld3D(rope.topPos, rope.topDepth, -0.04f), { 3.0f, 3.0f }, { 0.02f, 0.03f, 0.04f, 0.35f });
        AppendTerrainFloorQuad(ToWorld3D(rope.bottomPos, rope.bottomDepth, -0.04f), { 3.0f, 3.0f }, { 0.02f, 0.03f, 0.04f, 0.35f });
    }

    // レイヤー Gatesの要素数分を順に処理する。各回で 地形 床 Quadを末尾に追加する。
    for (const LayerGateState& gate : m_layerGates)
    {
        // point は 地点を保持し、ToWorld3D に渡すときに使う。
        const Vec2 point = gate.isEntry ? gate.ropePos : gate.loadPos;
        // color は 色を保持し、処理結果として呼び出し元へ返す。
        const DirectX::XMFLOAT4 color = gate.disabled
            ? DirectX::XMFLOAT4{ 0.45f, 0.12f, 0.12f, 0.55f }
            : (gate.isEntry
                ? DirectX::XMFLOAT4{ 0.20f, 0.55f, 1.0f, 0.55f }
                : DirectX::XMFLOAT4{ 0.82f, 0.50f, 0.12f, 0.55f });
        AppendTerrainFloorQuad(ToWorld3D(point, gate.depth, -0.03f), { 2.0f, 2.0f }, color);
    }

    DrawTerrainFloorBatch(view, projection);

    // 拠点モデルの占有範囲をEditorとゲームで共通のライン表示にします。
    XMFLOAT4X4 identity;
    XMStoreFloat4x4(&identity, XMMatrixIdentity());
    Geometory::SetWorld(identity);

    // m_runtimeMap.basesの要素数分を順に処理する。各回で 線を加える。
    for (const NarakuMap::BasePoint& basePoint : m_runtimeMap.bases)
    {
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, basePoint.layerId);

        if (layerIndex < 0) continue;
        const NarakuMap::TerrainLayer& layer = m_runtimeMap.terrainLayers[static_cast<std::size_t>(layerIndex)];
        // halfSize は half サイズを保持し、処理対象の数や範囲を決めるために使う。
        const float halfSize = layer.cellSize * static_cast<float>(basePoint.footprintCells) * 0.5f;
        // y は Y座標を作業値として保持し、処理中に更新する。
        const float y = GetGroundWorldY({ basePoint.xz.x, basePoint.xz.z }, layer.layerDepth) + 0.08f;
        // color は 色を保持し、処理結果として呼び出し元へ返す。
        const XMFLOAT4 color = basePoint.type == NarakuMap::BaseType::SecondBase
            ? XMFLOAT4{ 0.25f, 0.90f, 1.0f, 1.0f }
            : XMFLOAT4{ 1.0f, 0.72f, 0.20f, 1.0f };
        // nw は nwを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 nw = { basePoint.xz.x - halfSize, y, basePoint.xz.z - halfSize };
        // ne は neを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 ne = { basePoint.xz.x + halfSize, y, basePoint.xz.z - halfSize };
        // se は seを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 se = { basePoint.xz.x + halfSize, y, basePoint.xz.z + halfSize };
        // sw は swを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 sw = { basePoint.xz.x - halfSize, y, basePoint.xz.z + halfSize };
        Geometory::AddLine(nw, ne, color);
        Geometory::AddLine(ne, se, color);
        Geometory::AddLine(se, sw, color);
        Geometory::AddLine(sw, nw, color);
        Geometory::AddLine(nw, se, color);
        Geometory::AddLine(ne, sw, color);
    }

    // 地表 Facilitiesの要素数分を順に処理する。各回で 線を加える。
    for (const SurfaceFacilityState& facility : m_surfaceFacilities)
    {
        // halfSize は half サイズを保持し、処理対象の数や範囲を決めるために使う。
        const float halfSize = 2.0f;
        // y は Y座標を作業値として保持し、処理中に更新する。
        const float y = GetGroundWorldY(facility.center, facility.depth) + 0.08f;
        // color は 色を保持し、処理結果として呼び出し元へ返す。
        const XMFLOAT4 color = facility.type == NarakuPiece::SurfaceFacilityType::AbyssEntrance
            ? XMFLOAT4{ 0.75f, 0.20f, 0.90f, 1.0f } : XMFLOAT4{ 0.25f, 0.95f, 0.55f, 1.0f };
        // nw は nwを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 nw = { facility.center.x - halfSize, y, facility.center.y - halfSize };
        // ne は neを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 ne = { facility.center.x + halfSize, y, facility.center.y - halfSize };
        // se は seを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 se = { facility.center.x + halfSize, y, facility.center.y + halfSize };
        // sw は swを保持し、AddLine に渡すときに使う。
        const XMFLOAT3 sw = { facility.center.x - halfSize, y, facility.center.y + halfSize };
        Geometory::AddLine(nw, ne, color); Geometory::AddLine(ne, se, color);
        Geometory::AddLine(se, sw, color); Geometory::AddLine(sw, nw, color);
        Geometory::AddLine(nw, se, color); Geometory::AddLine(ne, sw, color);
    }

    Geometory::DrawLines();

}

// フィールド Actors3 Dを描画する。
void SceneNaraku::DrawFieldActors3D(
    const DirectX::XMFLOAT4X4& view,
    const DirectX::XMFLOAT4X4& projection,
    const DirectX::XMFLOAT3& playerCenter)
{
    using namespace DirectX;

    // モデルを読み込めない場合だけ、従来の上下端表示を残します。
    if (m_ropeModel == nullptr)
    {
        // ロープ Pointsの要素数分を順に処理する。各回で デバッグ Box3 Dを描画する。
        for (const RopePoint& rope : m_ropePoints)
        {
            // top は ToWorld3D から取得した top。DrawDebugBox3D に渡すときに使う。
            const XMFLOAT3 top = ToWorld3D(rope.topPos, rope.topDepth, 1.2f);
            // bottom は ToWorld3D から取得した bottom。DrawDebugBox3D に渡すときに使う。
            const XMFLOAT3 bottom = ToWorld3D(rope.bottomPos, rope.bottomDepth, 0.0f);
            DrawDebugBox3D({ top.x, top.y, top.z }, { 0.35f, 0.35f, 0.35f });
            DrawDebugBox3D({ bottom.x, bottom.y, bottom.z }, { 0.30f, 0.30f, 0.30f });
        }
    }

    // モデルを読み込めない場合だけ、採掘ポイントを従来の箱で描画します。
    if (m_miningPointModel == nullptr)
    {
        // 採掘 Pointsの要素数分を順に処理する。各回で デバッグ Box3 Dを描画する。
        for (const MiningPoint& point : m_miningPoints)
        {
            // visibleInField は 表示 In Fieldのフラグ。条件分岐の切り替えに使う。
            const bool visibleInField = point.discovered || point.sensed || IsNear(m_player.pos, point.pos, kNearbyMiningVisibleRange);

            if (!visibleInField) continue;

            // baseを用意する。
            // base は baseを保持し、DrawDebugBox3D に渡すときに使う。
            const XMFLOAT3 base = m_webTerrainTrial ? XMFLOAT3(point.pos.x, point.webFloorY + .15f, point.pos.y)
                : ToWorld3D(point.pos, point.depth, 0.15f);
            // width は 幅を保持し、DrawDebugBox3D に渡すときに使う。
            const float width = 0.45f + 0.08f * static_cast<float>(point.visualType);
            DrawDebugBox3D({ base.x, base.y + 0.2f, base.z }, { width, 0.4f, width });
        }
    }

    // m_fishingPointsの要素数分を順に処理する。各回で デバッグ Box3 Dを描画する。
    for (const FishingPoint& point : m_fishingPoints)
    {
        // base は ToWorld3D から取得した base。DrawDebugBox3D に渡すときに使う。
        const XMFLOAT3 base = ToWorld3D(point.pos, point.depth, 0.12f);
        // height は 高さを保持し、DrawDebugBox3D に渡すときに使う。
        const float height = point.remainingUses > 0 ? 0.9f : 0.35f;
        DrawDebugBox3D({ base.x, base.y + height * 0.5f, base.z }, { 0.12f, height, 0.12f });
    }

    // 地面に落ちている旧器を小さい箱で示します。
    for (const GroundRelic& relic : m_groundRelics)
    {
        // 回収不能になった旧器は描画しません。
        if (!relic.active)
        {
            continue;
        }

        // 旧器の位置を3D座標へ変換します。
        if (!IsInWebTerrainRange(relic.pos.x, relic.depth, relic.pos.y)) continue;
        // base は baseを保持し、DrawDebugBox3D に渡すときに使う。
        const XMFLOAT3 base = m_webTerrainTrial ? XMFLOAT3(relic.pos.x, relic.depth + 0.12f, relic.pos.y)
            : ToWorld3D(relic.pos, relic.depth, 0.12f);

        // 小さな箱で旧器の本体を描きます。
        DrawDebugBox3D({ base.x, base.y + 0.12f, base.z }, { 0.35f, 0.25f, 0.35f });

    }

    // 敵が落とした食料を箱で描画します。
    for (const GroundFood& food : m_groundFoods)
    {
        if (!food.active) continue;
        if (!IsInWebTerrainRange(food.pos.x, food.depth, food.pos.y)) continue;
        // base は baseを保持し、DrawDebugBox3D に渡すときに使う。
        const XMFLOAT3 base = m_webTerrainTrial ? XMFLOAT3(food.pos.x, food.depth + 0.12f, food.pos.y)
            : ToWorld3D(food.pos, food.depth, 0.12f);
        DrawDebugBox3D({ base.x, base.y + 0.12f, base.z }, { 0.30f, 0.22f, 0.30f });
    }

    // 依頼 Targets3 Dを描画する。
    DrawQuestTargets3D();

    // 敵 Billboard バッチを描画する。
    DrawEnemyBillboardBatch(view, projection, EnemyType::Charger, m_enemyTextures[0]);
    DrawEnemyBillboardBatch(view, projection, EnemyType::Territory, m_enemyTextures[1]);

    // character ビュー Matrixを用意する。
    // characterViewMatrix は XMMatrixTranspose から取得した character ビュー Matrix。XMMatrixInverse に渡すときに使う。
    const XMMATRIX characterViewMatrix = XMMatrixTranspose(XMLoadFloat4x4(&view));
    // characterBillboardFloat は characterBillboardFloatを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 characterBillboardFloat = {};
    XMStoreFloat4x4(&characterBillboardFloat, XMMatrixInverse(nullptr, characterViewMatrix));
    characterBillboardFloat._41 = 0.0f;
    characterBillboardFloat._42 = 0.0f;
    characterBillboardFloat._43 = 0.0f;
    // characterBillboard は XMLoadFloat4x4 から取得した characterBillboard。XMMatrixTranspose に渡すときに使う。
    const XMMATRIX characterBillboard = XMLoadFloat4x4(&characterBillboardFloat);

    // 条件 (m_jumpEffectTexture != nullptr && !m_jumpEffects.empty()) を確認する。
    if (m_jumpEffectTexture != nullptr && !m_jumpEffects.empty())
    {
        SetBlendMode(BLEND_ALPHA);
        SetCullingMode(D3D11_CULL_NONE);
        SetSamplerState(SAMPLER_POINT);
        Sprite::SetVertexShader(nullptr);
        Sprite::SetPixelShader(nullptr);
        Sprite::SetTexture(m_jumpEffectTexture);
        Sprite::SetSize({ 2.4f, 2.4f });
        Sprite::SetOffset({ 0.0f, 0.0f });
        Sprite::SetUVScale({
            1.0f / static_cast<float>(kJumpEffectColumns),
            1.0f / static_cast<float>(kJumpEffectRows) });
        Sprite::SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });

        // m_jumpEffectsの要素数分を順に処理する。各回で XMStoreFloat4x4を処理する。ワールドを設定する。
        for (const JumpEffect& effect : m_jumpEffects)
        {
            // elapsed は 処理開始からの経過時間。進み具合や終了条件の判定に使う。
            const float elapsed = kJumpEffectDuration - effect.remainingTime;
            // frame は フレームを保持し、関連する処理で状態や値を参照するために使う。
            const int frame = std::max(
                0,
                std::min(
                    kJumpEffectFrameCount - 1,
                    static_cast<int>(elapsed / kJumpEffectFrameTime)));
            // frameX は フレーム X座標を保持し、SetUVPos に渡すときに使う。
            const int frameX = frame % kJumpEffectColumns;
            // frameY は フレーム Y座標を保持し、SetUVPos に渡すときに使う。
            const int frameY = frame / kJumpEffectColumns;
            // effectPosition は ToWorld3D から取得した effect 位置。XMMatrixTranslation に渡すときに使う。
            const XMFLOAT3 effectPosition = ToWorld3D(effect.pos, effect.depth, 0.9f);
            // effectWorld は effectWorldを保持し、XMStoreFloat4x4 に渡すときに使う。
            XMFLOAT4X4 effectWorld = {};
            XMStoreFloat4x4(
                &effectWorld,
                XMMatrixTranspose(
                    characterBillboard *
                    XMMatrixTranslation(effectPosition.x, effectPosition.y, effectPosition.z)));
            Sprite::SetWorld(effectWorld);
            Sprite::SetUVPos({
                static_cast<float>(frameX) / static_cast<float>(kJumpEffectColumns),
                static_cast<float>(frameY) / static_cast<float>(kJumpEffectRows) });
            Sprite::Draw();
        }

        SetSamplerState(SAMPLER_LINEAR);
    }

    // 条件 (m_playerTexture != nullptr && !HasCombatVisual(m_player.visualAttackId, m_player. など を確認する。
    if (m_playerTexture != nullptr && !HasCombatVisual(m_player.visualAttackId, m_player.visualAttackFrame))
    {
        // moving は movingのフラグ。GetCharacterFrameSequence に渡す判定値として使う。
        const bool moving =
            m_lastFrameMovementDistance > 0.001f || m_lastFrameRopeMoving;
        // cameraForward は GetCameraForward から取得した カメラ Forward。Dot に渡すときに使う。
        const Vec2 cameraForward = GetCameraForward();
        // cameraRight は GetCameraRight から取得した カメラ Right。Dot に渡すときに使う。
        const Vec2 cameraRight = GetCameraRight();
        // sequence は GetCharacterFrameSequence から取得した sequence。後続の計算や参照に使う。
        const CharacterFrameSequence sequence = GetCharacterFrameSequence(
            Dot(m_player.facing, cameraRight),
            Dot(m_player.facing, cameraForward),
            moving);
        // sequenceFrame は sequence フレームを保持し、配列や一覧の参照位置を指定する。
        const int sequenceFrame =
            static_cast<int>(m_characterAnimationTime * kPlayerMoveAnimationFps) % sequence.count;
        // frame は フレームを保持し、関連する処理で状態や値を参照するために使う。
        const int frame = sequence.frames[sequenceFrame];
        // frameX は フレーム X座標を保持し、SetUVPos に渡すときに使う。
        const int frameX = frame % kCharacterSpriteColumns;
        // frameY は フレーム Y座標を保持し、SetUVPos に渡すときに使う。
        const int frameY = frame / kCharacterSpriteColumns;
        // playerWorld は プレイヤー Worldを保持し、XMStoreFloat4x4 に渡すときに使う。
        XMFLOAT4X4 playerWorld = {};
        XMStoreFloat4x4(
            &playerWorld,
            XMMatrixTranspose(
                characterBillboard *
                XMMatrixTranslation(playerCenter.x, playerCenter.y, playerCenter.z)));

        // Blend モードを設定する。
        SetBlendMode(BLEND_ALPHA);
        SetCullingMode(D3D11_CULL_NONE);
        SetSamplerState(SAMPLER_POINT);
        Sprite::SetVertexShader(nullptr);
        Sprite::SetPixelShader(nullptr);
        Sprite::SetTexture(m_playerTexture);
        Sprite::SetSize({ 2.4f, 2.4f });
        Sprite::SetOffset({ 0.0f, 0.0f });
        Sprite::SetUVScale({
            (sequence.mirror ? -1.0f : 1.0f) / static_cast<float>(kCharacterSpriteColumns),
            1.0f / static_cast<float>(kCharacterSpriteRows) });
        Sprite::SetUVPos({
            static_cast<float>(sequence.mirror ? frameX + 1 : frameX) /
                static_cast<float>(kCharacterSpriteColumns),
            static_cast<float>(frameY) / static_cast<float>(kCharacterSpriteRows) });
        // playerLight は CalculateSceneLightColor から取得した プレイヤー 光。SetColor に渡すときに使う。
        XMFLOAT3 playerLight = CalculateSceneLightColor(m_player.pos, m_player.depth, playerCenter.y);

        if (m_portableLightOn)
        {
            playerLight.x = std::max(playerLight.x, 1.0f);
            playerLight.y = std::max(playerLight.y, 0.88f);
            playerLight.z = std::max(playerLight.z, 0.70f);
        }

        Sprite::SetColor({ playerLight.x, playerLight.y, playerLight.z, 1.0f });
        Sprite::SetWorld(playerWorld);
        Sprite::Draw();
        SetSamplerState(SAMPLER_LINEAR);
    }

    // Pickaxe モデルを描画する。
    DrawPickaxeModel(view, projection, playerCenter);
    DrawCombatVisual(m_player.visualAttackId, m_player.visualAttackFrame, m_player.attackFacing,
        { playerCenter.x, playerCenter.y - 0.7f, playerCenter.z }, view, projection);
    // 敵一覧の要素数分を順に処理する。各回で 戦闘 Visualを描画する。
    for (const auto& enemy : m_enemies)
    {
        if (!enemy.alive) continue;
        if (!IsInWebTerrainRange(enemy.pos.x, enemy.feetWorldY, enemy.pos.y)) continue;
        // position は 位置を保持し、DrawCombatVisual に渡すときに使う。
        const auto position = m_webTerrainTrial ? XMFLOAT3(enemy.pos.x, enemy.feetWorldY, enemy.pos.y)
            : ToWorld3D(enemy.pos, enemy.depth, enemy.grounded ? 0.0f :
            enemy.feetWorldY - GetGroundWorldY(enemy.pos, enemy.depth));
        DrawCombatVisual(enemy.visualAttackId, enemy.visualAttackFrame, enemy.facing, position, view, projection);
    }

#if defined(_DEBUG) || defined(NARAKU_EDITOR_BUILD)
    DrawCombatDebugGeometry3D(playerCenter);

    if (m_showCollisionDebug)
    {
        // 帰還範囲のデバッグ表示を追加
        if (m_currentAreaIndex >= 0)
        {
            // returnDebugBase は ToWorld3D から取得した return デバッグ Base。DrawDebugSphere3D に渡すときに使う。
            const XMFLOAT3 returnDebugBase = ToWorld3D(m_returnPoint, m_returnDepth, 0.05f);
            DrawDebugSphere3D({ returnDebugBase.x, returnDebugBase.y + 0.05f, returnDebugBase.z }, kReturnRange);
        }

        // 未採掘の採掘ポイントのインタラクト範囲のデバッグ表示を追加
        for (const MiningPoint& point : m_miningPoints)
        {
            if (!point.mined)
            {
                // base は ToWorld3D から取得した base。DrawDebugBox3D に渡すときに使う。
                const XMFLOAT3 base = ToWorld3D(point.pos, point.depth, 0.15f);
                DrawDebugSphere3D({ base.x, base.y + 0.05f, base.z }, kInteractRange);
            }
        }

    }
#endif

}

// 攻撃 命中 Effects3 Dを描画する。
void SceneNaraku::DrawAttackHitEffects3D(const DirectX::XMFLOAT4X4& view)
{
    using namespace DirectX;

    // 条件 (m_attackHitTexture != nullptr && !m_attackHitEffects.empty()) を確認する。
    if (m_attackHitTexture != nullptr && !m_attackHitEffects.empty())
    {
        // viewMatrix は XMMatrixTranspose から取得した ビュー Matrix。XMMatrixInverse に渡すときに使う。
        const XMMATRIX viewMatrix = XMMatrixTranspose(XMLoadFloat4x4(&view));
        // billboardFloat は billboardFloatを保持し、XMStoreFloat4x4 に渡すときに使う。
        XMFLOAT4X4 billboardFloat = {};
        XMStoreFloat4x4(&billboardFloat, XMMatrixInverse(nullptr, viewMatrix));
        billboardFloat._41 = 0.0f;
        billboardFloat._42 = 0.0f;
        billboardFloat._43 = 0.0f;
        // billboard は XMLoadFloat4x4 から取得した billboard。XMMatrixTranspose に渡すときに使う。
        const XMMATRIX billboard = XMLoadFloat4x4(&billboardFloat);

        // Blend モードを設定する。
        SetBlendMode(BLEND_ADDALPHA);
        SetCullingMode(D3D11_CULL_NONE);
        Sprite::SetVertexShader(nullptr);
        Sprite::SetPixelShader(nullptr);
        Sprite::SetTexture(m_attackHitTexture);
        Sprite::SetSize({ 1.5f, 1.5f });
        Sprite::SetOffset({ 0.0f, 0.0f });
        Sprite::SetUVScale({ 1.0f / static_cast<float>(kAttackHitEffectFrameCount), 1.0f });
        Sprite::SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });

        // 攻撃 命中 Effectsの要素数分を順に処理する。各回で XMStoreFloat4x4を処理する。ワールドを設定する。
        for (const AttackHitEffect& effect : m_attackHitEffects)
        {
            // elapsed は 処理開始からの経過時間。進み具合や終了条件の判定に使う。
            const float elapsed = kAttackHitEffectDuration - effect.remainingTime;
            // frame は フレームを保持し、SetUVPos に渡すときに使う。
            const int frame = std::max(
                0,
                std::min(
                    kAttackHitEffectFrameCount - 1,
                    static_cast<int>(elapsed / kAttackHitEffectFrameTime)));
            // effectPosition は ToWorld3D から取得した effect 位置。XMMatrixTranslation に渡すときに使う。
            const XMFLOAT3 effectPosition = ToWorld3D(effect.pos, effect.depth, 0.65f);
            // effectWorld は effectWorldを保持し、XMStoreFloat4x4 に渡すときに使う。
            XMFLOAT4X4 effectWorld = {};
            XMStoreFloat4x4(
                &effectWorld,
                XMMatrixTranspose(
                    billboard * XMMatrixTranslation(effectPosition.x, effectPosition.y, effectPosition.z)));
            Sprite::SetWorld(effectWorld);
            Sprite::SetUVPos({ static_cast<float>(frame) / static_cast<float>(kAttackHitEffectFrameCount), 0.0f });
            Sprite::Draw();
        }

        SetBlendMode(BLEND_ALPHA);
    }
}

// Setup フィールド Camera3 Dを処理する。フィールド Sky3 Dを描画する。
void SceneNaraku::Draw3DField()
{
    // view は ビューを保持し、SetupFieldCamera3D に渡すときに使う。
    DirectX::XMFLOAT4X4 view = {};
    // projection は projectionを保持し、SetupFieldCamera3D に渡すときに使う。
    DirectX::XMFLOAT4X4 projection = {};
    // cameraPosition は カメラ 位置を保持し、SetupFieldCamera3D に渡すときに使う。
    DirectX::XMFLOAT3 cameraPosition = {};
    // playerCenter は プレイヤー 中心を保持し、SetupFieldCamera3D に渡すときに使う。
    DirectX::XMFLOAT3 playerCenter = {};
    SetupFieldCamera3D(view, projection, cameraPosition, playerCenter);
    DrawFieldSky3D(view, projection, cameraPosition);
    DrawFieldWorldGeometry3D(view, projection, cameraPosition);
    DrawWebTerrainRopes();
    DirectX::XMFLOAT3 grabPoint{};

    if (FindRopeGrabTarget(grabPoint) != RopeGrabKind::None)
    {
        // 掴まり位置を示す小さな菱形。遮蔽物の奥では描画しない。
        DirectX::XMFLOAT4X4 identity;
        DirectX::XMStoreFloat4x4(&identity, DirectX::XMMatrixIdentity());
        Geometory::SetWorld(identity);
        SetDepthTest(true);
        const Vec2 facingRight = GetCameraRight();
        constexpr float radius = 0.20f;
        const DirectX::XMFLOAT3 top{grabPoint.x, grabPoint.y + radius, grabPoint.z};
        const DirectX::XMFLOAT3 bottom{grabPoint.x, grabPoint.y - radius, grabPoint.z};
        const DirectX::XMFLOAT3 left{grabPoint.x - facingRight.x * radius, grabPoint.y, grabPoint.z - facingRight.y * radius};
        const DirectX::XMFLOAT3 right{grabPoint.x + facingRight.x * radius, grabPoint.y, grabPoint.z + facingRight.y * radius};
        const DirectX::XMFLOAT4 color{1.0f, 0.85f, 0.48f, 1.0f};
        Geometory::AddLine(top, left, color);
        Geometory::AddLine(left, bottom, color);
        Geometory::AddLine(bottom, right, color);
        Geometory::AddLine(right, top, color);
        Geometory::DrawLines();
    }

    DrawWebTerrainFacilities(view, projection);
    DrawFieldActors3D(view, projection, playerCenter);
    DrawAttackHitEffects3D(view);
    DrawCombatFeedback3D(view, projection);

    if (m_hookTrial && m_mode == Mode::Explore) DrawHookTrialAim(view, projection);
}

// 戦闘 Feedback3 Dを描画する。
void SceneNaraku::DrawCombatFeedback3D(
    const DirectX::XMFLOAT4X4& view,
    const DirectX::XMFLOAT4X4& projection) const
{
    using namespace DirectX;

    // * viewportを用意する。
    // viewport は GetMainViewport から取得した viewport。後続処理を続けられるか判定するために使う。
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    // viewportWidth は viewport 幅を保持し、条件を満たすか判定するために使う。
    const float viewportWidth = viewport->WorkSize.x;
    // viewportHeight は viewport 高さを保持し、条件を満たすか判定するために使う。
    const float viewportHeight = viewport->WorkSize.y;

    if (viewportWidth <= 0.0f || viewportHeight <= 0.0f) return;

    // ビュー Matrixを用意する。
    // viewMatrix は XMMatrixTranspose から取得した ビュー Matrix。XMVector3TransformCoord に渡すときに使う。
    const XMMATRIX viewMatrix = XMMatrixTranspose(XMLoadFloat4x4(&view));
    // projectionMatrix は XMMatrixTranspose から取得した projectionMatrix。XMVector3Project に渡すときに使う。
    const XMMATRIX projectionMatrix = XMMatrixTranspose(XMLoadFloat4x4(&projection));
    // worldMatrix は XMMatrixIdentity から取得した worldMatrix。XMVector3Project に渡すときに使う。
    const XMMATRIX worldMatrix = XMMatrixIdentity();
    // project は projectを保持し、条件を満たすか判定するために使う。
    const auto project = [&](const XMFLOAT3& worldPosition, ImVec2& screenPosition)
    {
        // worldVector は XMLoadFloat3 から取得した worldVector。XMVector3TransformCoord に渡すときに使う。
        const XMVECTOR worldVector = XMLoadFloat3(&worldPosition);
        // viewPosition は XMVector3TransformCoord から取得した ビュー 位置。後続処理を続けられるか判定するために使う。
        const XMVECTOR viewPosition = XMVector3TransformCoord(worldVector, viewMatrix);

        if (XMVectorGetZ(viewPosition) <= 0.1f) return false;

        // projectedを用意する。
        // projected は XMVector3Project から取得した projected。XMStoreFloat3 に渡すときに使う。
        const XMVECTOR projected = XMVector3Project(
            worldVector,
            viewport->WorkPos.x,
            viewport->WorkPos.y,
            viewportWidth,
            viewportHeight,
            0.0f,
            1.0f,
            projectionMatrix,
            viewMatrix,
            worldMatrix);
        // projectedPosition は projected 位置を保持し、条件を満たすか判定するために使う。
        XMFLOAT3 projectedPosition = {};
        XMStoreFloat3(&projectedPosition, projected);

        if (projectedPosition.x < viewport->WorkPos.x ||
            projectedPosition.x > viewport->WorkPos.x + viewportWidth ||
            projectedPosition.y < viewport->WorkPos.y ||
            projectedPosition.y > viewport->WorkPos.y + viewportHeight) return false;
        screenPosition = { projectedPosition.x, projectedPosition.y };
        return true;
    };

    // * drawを用意する。
    // draw は GetForegroundDrawList から取得した draw。後続の計算や参照に使う。
    ImDrawList* draw = ImGui::GetForegroundDrawList(viewport);
    draw->PushClipRect(
        viewport->WorkPos,
        ImVec2(viewport->WorkPos.x + viewportWidth, viewport->WorkPos.y + viewportHeight),
        true);

    // bar 幅を用意する。
    // barWidth は bar 幅を保持し、ImVec2 に渡すときに使う。
    constexpr float barWidth = 54.0f;
    // barHeight は bar 高さを保持し、関連する処理で状態や値を参照するために使う。
    constexpr float barHeight = 7.0f;

    // m_enemiesの要素数分を順に処理する。各回で Rect_Filledを加える。Rectを加える。
    for (std::size_t enemyIndex = 0; enemyIndex < m_enemies.size(); ++enemyIndex)
    {
        const EnemyState& enemy = m_enemies[enemyIndex];
        // hpBarTimer は HP Bar タイマーを保持し、更新時の経過や発動の可否を判定するために使う。
        const float hpBarTimer = enemyIndex < m_enemyHpBarTimers.size()
            ? m_enemyHpBarTimers[enemyIndex]
            : 0.0f;
        if (!enemy.alive || hpBarTimer <= 0.0f || enemy.maxHp <= 0.0f ||
            !IsInWebTerrainRange(enemy.pos.x, enemy.feetWorldY, enemy.pos.y)) continue;
        // enemyHeight は 敵 高さを保持し、XMFLOAT3 に渡すときに使う。
        const float enemyHeight = enemy.type == EnemyType::Territory ? 1.75f : 1.55f;
        // airborneOffset は airborne オフセットを保持し、ToWorld3D に渡すときに使う。
        const float airborneOffset = enemy.grounded
            ? 0.0f
            : enemy.feetWorldY - GetGroundWorldY(enemy.pos, enemy.depth);
        // screenPosition は screen 位置を保持し、条件を満たすか判定するために使う。
        ImVec2 screenPosition;
        // position は 位置を保持し、条件を満たすか判定するために使う。
        const XMFLOAT3 position = m_webTerrainTrial ? XMFLOAT3(enemy.pos.x, enemy.feetWorldY + enemyHeight, enemy.pos.y)
            : ToWorld3D(enemy.pos, enemy.depth, enemyHeight + airborneOffset);
        if (!project(position, screenPosition)) continue;

        // ratioを用意する。
        // ratio は 比率を保持し、条件を満たすか判定するために使う。
        const float ratio = std::max(0.0f, std::min(1.0f, enemy.hp / enemy.maxHp));
        // minimum は 最小を保持し、AddRectFilled に渡すときに使う。
        const ImVec2 minimum(screenPosition.x - barWidth * 0.5f, screenPosition.y - barHeight * 0.5f);
        // maximum は 最大を保持し、AddRectFilled に渡すときに使う。
        const ImVec2 maximum(minimum.x + barWidth, minimum.y + barHeight);
        draw->AddRectFilled(minimum, maximum, IM_COL32(16, 18, 20, 225), 1.0f);

        if (ratio > 0.0f)
        {
            draw->AddRectFilled(
                ImVec2(minimum.x + 1.0f, minimum.y + 1.0f),
                ImVec2(minimum.x + 1.0f + (barWidth - 2.0f) * ratio, maximum.y - 1.0f),
                IM_COL32(205, 48, 48, 245));
        }

        draw->AddRect(minimum, maximum, IM_COL32(235, 238, 242, 245), 1.0f, 0, 1.5f);
    }

    // m_damageNumbersの要素数分を順に処理する。各回で Textを加える。
    for (const DamageNumber& number : m_damageNumbers)
    {
        // screenPosition は screen 位置を保持し、条件を満たすか判定するために使う。
        ImVec2 screenPosition;

        if (!project(ToWorld3D(number.pos, number.depth, number.heightOffset), screenPosition)) continue;

        // normalized 時間を用意する。
        // normalizedTime は normalized 時間を保持し、round に渡すときに使う。
        const float normalizedTime = std::max(0.0f, std::min(1.0f, number.remainingTime / kDamageNumberDuration));
        // elapsed は 処理開始からの経過時間。進み具合や終了条件の判定に使う。
        const float elapsed = 1.0f - normalizedTime;
        // alpha は alphaを保持し、IM_COL32 に渡すときに使う。
        const int alpha = static_cast<int>(std::round(255.0f * normalizedTime));
        // color は 色を保持し、AddText に渡すときに使う。
        const ImU32 color = number.playerDamage
            ? IM_COL32(255, 72, 72, alpha)
            : IM_COL32(255, 255, 255, alpha);
        // shadow は IM_COL32 から取得した shadow。AddText に渡すときに使う。
        const ImU32 shadow = IM_COL32(0, 0, 0, alpha);
        // text は to_string から取得した テキスト。CalcTextSize に渡すときに使う。
        const std::string text = std::to_string(number.value);
        // textSize は CalcTextSize から取得した テキスト サイズ。後続の計算や参照に使う。
        const ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
        // textPosition は テキスト 位置を保持し、ImVec2 に渡すときに使う。
        const ImVec2 textPosition(
            screenPosition.x + number.horizontalOffset - textSize.x * 0.5f,
            screenPosition.y - elapsed * 42.0f - textSize.y * 0.5f);
        draw->AddText(ImVec2(textPosition.x + 1.0f, textPosition.y + 1.0f), shadow, text.c_str());
        draw->AddText(textPosition, color, text.c_str());
    }

    // Clip_Rectを取り出す。
    draw->PopClipRect();
}
// Upper Load Vision 演出を描画する。
void SceneNaraku::DrawUpperLoadVisionEffect() const
{
    if (m_upperLoadFifthTimer <= 0.0f &&
        (m_upperLoadVisionTimer <= 0.0f || m_upperLoadVisionOcclusion <= 0.0f))
    {
        return;
    }

    // * viewportを用意する。
    // viewport は GetMainViewport から取得した viewport。後続の計算や参照に使う。
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    // minimum は 最小を保持し、条件を満たすか判定するために使う。
    const ImVec2 minimum = viewport->WorkPos;
    // maximum は 最大を保持し、条件を満たすか判定するために使う。
    const ImVec2 maximum(
        viewport->WorkPos.x + viewport->WorkSize.x,
        viewport->WorkPos.y + viewport->WorkSize.y);
    // draw は GetBackgroundDrawList から取得した draw。後続の計算や参照に使う。
    ImDrawList* draw = ImGui::GetBackgroundDrawList();

    // 条件 (m_upperLoadFifthTimer > 0.0f) を確認する。
    if (m_upperLoadFifthTimer > 0.0f)
    {
        // fullDuration は fullDurationを保持し、更新時の経過や発動の可否を判定するために使う。
        const float fullDuration = std::max(0.01f,
            GetFifthUpperLoadDuration());
        // alpha は alphaを保持し、IM_COL32 に渡すときに使う。
        const int alpha = static_cast<int>(255.0f * std::min(1.0f, m_upperLoadFifthTimer / fullDuration));
        draw->AddRectFilled(minimum, maximum, IM_COL32(0, 0, 0, alpha));
        return;
    }

    // occlusionを用意する。
    // occlusion は occlusionを保持し、条件を満たすか判定するために使う。
    const float occlusion = std::max(0.0f, std::min(1.0f, m_upperLoadVisionOcclusion));

    if (occlusion <= 0.0f) return;
    if (occlusion >= 1.0f)
    {
        draw->AddRectFilled(minimum, maximum, IM_COL32(0, 0, 0, 255));
        return;
    }

    // slice 件数を用意する。
    // sliceCount は slice 件数を保持し、処理対象の数や範囲を決めるために使う。
    constexpr int sliceCount = 128;
    // pi は piを保持し、sqrt に渡すときに使う。
    constexpr float pi = 3.14159265358979323846f;
    // center は 中心を保持し、関連する処理で状態や値を参照するために使う。
    const ImVec2 center((minimum.x + maximum.x) * 0.5f, (minimum.y + maximum.y) * 0.5f);
    // visibleScale は sqrt から取得した 表示 倍率。後続の計算や参照に使う。
    const float visibleScale = std::sqrt((1.0f - occlusion) * 4.0f / pi);
    // radiusX は 半径 X座標を保持し、関連する処理で状態や値を参照するために使う。
    const float radiusX = (maximum.x - minimum.x) * 0.5f * visibleScale;
    // radiusY は 半径 Y座標を保持し、関連する処理で状態や値を参照するために使う。
    const float radiusY = (maximum.y - minimum.y) * 0.5f * visibleScale;
    // sliceHeight は slice 高さを保持し、関連する処理で状態や値を参照するために使う。
    const float sliceHeight = (maximum.y - minimum.y) / static_cast<float>(sliceCount);
    // black は IM_COL32 から取得した black。AddRectFilled に渡すときに使う。
    const ImU32 black = IM_COL32(0, 0, 0, 255);

    // sliceがsliceCount未満の範囲を順に処理する。各回で half 可視 幅を更新する。Rect_Filledを加える。
    for (int slice = 0; slice < sliceCount; ++slice)
    {
        // top は topを保持し、ImVec2 に渡すときに使う。
        const float top = minimum.y + sliceHeight * static_cast<float>(slice);
        // bottom は bottomを保持し、ImVec2 に渡すときに使う。
        const float bottom = slice == sliceCount - 1 ? maximum.y : top + sliceHeight + 1.0f;
        const float middle = (top + bottom) * 0.5f;
        // normalizedY は normalized Y座標を保持し、条件を満たすか判定するために使う。
        const float normalizedY = radiusY > 0.0f ? (middle - center.y) / radiusY : 2.0f;
        // halfVisibleWidth は half 表示 幅を作業値として保持し、処理中に更新する。
        float halfVisibleWidth = 0.0f;

        if (std::fabs(normalizedY) < 1.0f)
        {
            halfVisibleWidth = radiusX * std::sqrt(std::max(0.0f, 1.0f - normalizedY * normalizedY));
        }

        // visibleLeft は 表示 Leftを保持し、条件を満たすか判定するために使う。
        const float visibleLeft = std::max(minimum.x, center.x - halfVisibleWidth);
        // visibleRight は 表示 Rightを保持し、条件を満たすか判定するために使う。
        const float visibleRight = std::min(maximum.x, center.x + halfVisibleWidth);

        if (visibleLeft > minimum.x)
            draw->AddRectFilled(ImVec2(minimum.x, top), ImVec2(visibleLeft, bottom), black);
        if (visibleRight < maximum.x)
            draw->AddRectFilled(ImVec2(visibleRight, top), ImVec2(maximum.x, bottom), black);
    }
}

// Dehydration Vision 演出を描画する。
void SceneNaraku::DrawDehydrationVisionEffect() const
{
    // occlusion は occlusionを保持し、条件を満たすか判定するために使う。
    const float occlusion = std::max(0.0f, std::min(kDehydrationMaxOcclusion,
        m_dehydrationVisionStrength * kDehydrationMaxOcclusion));
    if (occlusion <= 0.0f) return;

    // * viewportを用意する。
    // viewport は GetMainViewport から取得した viewport。後続の計算や参照に使う。
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    // minimum は 最小を保持し、条件を満たすか判定するために使う。
    const ImVec2 minimum = viewport->WorkPos;
    // maximum は 最大を保持し、条件を満たすか判定するために使う。
    const ImVec2 maximum(
        viewport->WorkPos.x + viewport->WorkSize.x,
        viewport->WorkPos.y + viewport->WorkSize.y);
    // draw は GetBackgroundDrawList から取得した draw。後続の計算や参照に使う。
    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    // sliceCount は slice 件数を保持し、処理対象の数や範囲を決めるために使う。
    constexpr int sliceCount = 128;
    // pi は piを保持し、sqrt に渡すときに使う。
    constexpr float pi = 3.14159265358979323846f;
    // center は 中心を保持し、関連する処理で状態や値を参照するために使う。
    const ImVec2 center((minimum.x + maximum.x) * 0.5f, (minimum.y + maximum.y) * 0.5f);
    // visibleScale は sqrt から取得した 表示 倍率。後続の計算や参照に使う。
    const float visibleScale = std::sqrt((1.0f - occlusion) * 4.0f / pi);
    // radiusX は 半径 X座標を保持し、関連する処理で状態や値を参照するために使う。
    const float radiusX = (maximum.x - minimum.x) * 0.5f * visibleScale;
    // radiusY は 半径 Y座標を保持し、関連する処理で状態や値を参照するために使う。
    const float radiusY = (maximum.y - minimum.y) * 0.5f * visibleScale;
    // sliceHeight は slice 高さを保持し、関連する処理で状態や値を参照するために使う。
    const float sliceHeight = (maximum.y - minimum.y) / static_cast<float>(sliceCount);
    // black は IM_COL32 から取得した black。AddRectFilled に渡すときに使う。
    const ImU32 black = IM_COL32(0, 0, 0, 255);

    // sliceがsliceCount未満の範囲を順に処理する。各回で half 可視 幅を更新する。Rect_Filledを加える。
    for (int slice = 0; slice < sliceCount; ++slice)
    {
        // top は topを保持し、ImVec2 に渡すときに使う。
        const float top = minimum.y + sliceHeight * static_cast<float>(slice);
        // bottom は bottomを保持し、ImVec2 に渡すときに使う。
        const float bottom = slice == sliceCount - 1 ? maximum.y : top + sliceHeight + 1.0f;
        const float middle = (top + bottom) * 0.5f;
        // normalizedY は normalized Y座標を保持し、条件を満たすか判定するために使う。
        const float normalizedY = radiusY > 0.0f ? (middle - center.y) / radiusY : 2.0f;
        // halfVisibleWidth は half 表示 幅を作業値として保持し、処理中に更新する。
        float halfVisibleWidth = 0.0f;

        if (std::fabs(normalizedY) < 1.0f)
            halfVisibleWidth = radiusX * std::sqrt(std::max(0.0f, 1.0f - normalizedY * normalizedY));
        // visibleLeft は 表示 Leftを保持し、条件を満たすか判定するために使う。
        const float visibleLeft = std::max(minimum.x, center.x - halfVisibleWidth);
        // visibleRight は 表示 Rightを保持し、条件を満たすか判定するために使う。
        const float visibleRight = std::min(maximum.x, center.x + halfVisibleWidth);

        if (visibleLeft > minimum.x)
            draw->AddRectFilled(ImVec2(minimum.x, top), ImVec2(visibleLeft, bottom), black);
        if (visibleRight < maximum.x)
            draw->AddRectFilled(ImVec2(visibleRight, top), ImVec2(maximum.x, bottom), black);
    }
}

// Compassを描画する。
void SceneNaraku::DrawCompass() const
{
    using namespace DirectX;

    // * viewportを用意する。
    // viewport は GetMainViewport から取得した viewport。後続の計算や参照に使う。
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    // viewportMin は viewport 最小を保持し、PushClipRect に渡すときに使う。
    const ImVec2 viewportMin = viewport->WorkPos;
    // viewportMax は viewport 最大を保持し、PushClipRect に渡すときに使う。
    const ImVec2 viewportMax(
        viewport->WorkPos.x + viewport->WorkSize.x,
        viewport->WorkPos.y + viewport->WorkSize.y);
    // center は 中心を保持し、AddCircle に渡すときに使う。
    const ImVec2 center(
        viewportMax.x - kCompassMargin - kCompassRadius,
        viewportMin.y + kCompassMargin + kCompassRadius);

    // * drawListを用意する。
    // drawList は GetForegroundDrawList から取得した draw 一覧。後続の計算や参照に使う。
    ImDrawList* drawList = ImGui::GetForegroundDrawList();
    drawList->PushClipRect(viewportMin, viewportMax, true);
    drawList->AddCircle(center, kCompassRadius, IM_COL32(220, 230, 240, 220), 32, kCompassLineThickness);
    drawList->AddCircleFilled(center, 2.5f, IM_COL32(220, 230, 240, 230));

    // cosPitchを用意する。
    // cosPitch は cos から取得した cos 上下角。XMVectorSet に渡すときに使う。
    const float cosPitch = std::cos(m_cameraPitch);
    // cameraForward は XMVectorSet から取得した カメラ Forward。XMMatrixLookToLH に渡すときに使う。
    const XMVECTOR cameraForward = XMVectorSet(
        -std::sin(m_cameraYaw) * cosPitch,
        -std::sin(m_cameraPitch),
        -std::cos(m_cameraYaw) * cosPitch,
        0.0f);
    // view は XMMatrixLookToLH から取得した ビュー。XMVector3TransformNormal に渡すときに使う。
    const XMMATRIX view = XMMatrixLookToLH(
        XMVectorZero(),
        cameraForward,
        XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
    // worldDirections は worldDirectionsを保持し、XMLoadFloat3 に渡すときに使う。
    const XMFLOAT3 worldDirections[] =
    {
        { 0.0f, 0.0f, -1.0f },
        { 0.0f, 0.0f, 1.0f },
        { 1.0f, 0.0f, 0.0f },
        { -1.0f, 0.0f, 0.0f },
    };

    // indexが4未満の範囲を順に処理する。各回で XMStoreFloat3を処理する。線を加える。
    for (int index = 0; index < 4; ++index)
    {
        // viewDirection は ビュー 方向を保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 viewDirection = {};
        XMStoreFloat3(&viewDirection, XMVector3TransformNormal(XMLoadFloat3(&worldDirections[index]), view));
        // length は sqrt から取得した 長さ。後続処理を続けられるか判定するために使う。
        const float length = std::sqrt(
            viewDirection.x * viewDirection.x +
            viewDirection.y * viewDirection.y);
        if (length <= 0.0001f)
        {
            continue;
        }

        // directionを用意する。
        // direction は 方向を保持し、関連する処理で状態や値を参照するために使う。
        const ImVec2 direction(viewDirection.x / length, -viewDirection.y / length);
        // endpoint は endpointを保持し、AddLine に渡すときに使う。
        const ImVec2 endpoint(
            center.x + direction.x * (kCompassRadius - kCompassLinePadding),
            center.y + direction.y * (kCompassRadius - kCompassLinePadding));
        // color は 色を保持し、AddLine に渡すときに使う。
        const ImU32 color = index == 0
            ? IM_COL32(245, 95, 95, 230)
            : IM_COL32(220, 230, 240, 220);
        drawList->AddLine(center, endpoint, color, kCompassLineThickness);

        // text サイズを用意する。
        // textSize は CalcTextSize から取得した テキスト サイズ。後続の計算や参照に使う。
        const ImVec2 textSize = ImGui::CalcTextSize(kCompassDirectionLabels[index]);
        // labelCenter は label 中心を保持し、関連する処理で状態や値を参照するために使う。
        const ImVec2 labelCenter(
            center.x + direction.x * (kCompassRadius + kCompassLabelDistance),
            center.y + direction.y * (kCompassRadius + kCompassLabelDistance));
        // textPosition は テキスト 位置を保持し、AddText に渡すときに使う。
        ImVec2 textPosition(
            labelCenter.x - textSize.x * 0.5f,
            labelCenter.y - textSize.y * 0.5f);
        textPosition.x = std::max(viewportMin.x, std::min(textPosition.x, viewportMax.x - textSize.x));
        textPosition.y = std::max(viewportMin.y, std::min(textPosition.y, viewportMax.y - textSize.y));
        drawList->AddText(textPosition, color, kCompassDirectionLabels[index]);
    }

    // Clip_Rectを取り出す。
    drawList->PopClipRect();
}

// フィールドを描画する。
void SceneNaraku::DrawField()
{
    // フィールドウィンドウの初期位置を指定します。
    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_FirstUseEver);

    // フィールドウィンドウの初期サイズを指定します。
    ImGui::SetNextWindowSize(ImVec2(760.0f, 620.0f), ImGuiCond_FirstUseEver);

    // フィールド描画用ウィンドウを開始します。
    ImGui::Begin(u8"奈落塔 フィールド");

    // フィールドキャンバス左上のスクリーン座標を取得します。
    Vec2 canvasPos = { ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y };

    // フィールドキャンバスの表示サイズを決めます。
    Vec2 canvasSize = { ImGui::GetContentRegionAvail().x, 520.0f };

    // ImGuiの直接描画リストを取得します。
    ImDrawList* draw = ImGui::GetWindowDrawList();

    // フィールド背景を塗ります。
    draw->AddRectFilled(ImVec2(canvasPos.x, canvasPos.y), ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y), IM_COL32(30, 36, 34, 255));

    // フィールド外枠を描きます。
    draw->AddRect(ImVec2(canvasPos.x, canvasPos.y), ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y), IM_COL32(130, 150, 140, 255));

    // 帰還地点のワールド座標を斜め見下ろし座標に変換します。
    Vec2 ret = WorldToObliqueCanvas(canvasPos, canvasSize, m_returnPoint, m_returnDepth);

    // 帰還地点を青い円で描きます。
    draw->AddCircleFilled(ImVec2(ret.x, ret.y), 9.0f, IM_COL32(80, 180, 255, 255));

    // すべてのロープを描画します。
    for (const RopePoint& rope : m_ropePoints)
    {
        // top は WorldToObliqueCanvas から取得した top。ImVec2 に渡すときに使う。
        const Vec2 top = WorldToObliqueCanvas(canvasPos, canvasSize, rope.topPos, rope.topDepth);
        // bottom は WorldToObliqueCanvas から取得した bottom。ImVec2 に渡すときに使う。
        const Vec2 bottom = WorldToObliqueCanvas(canvasPos, canvasSize, rope.bottomPos, rope.bottomDepth);
        draw->AddLine(ImVec2(top.x, top.y), ImVec2(bottom.x, bottom.y), IM_COL32(170, 120, 70, 255), 4.0f);
    }

    // 発見済み、または近くまで来た採掘ポイントを描画します。
    for (const MiningPoint& point : m_miningPoints)
    {
        // 未記録でも近くまで来たポイントは、初期記録済みと同じ色で見せます。
        const bool visibleInField = point.discovered || point.sensed || IsNear(m_player.pos, point.pos, kNearbyMiningVisibleRange);

        if (!visibleInField) continue;

        // 採掘ポイント座標を斜め見下ろし座標へ変換します。
        Vec2 p = WorldToObliqueCanvas(canvasPos, canvasSize, point.pos, point.depth);

        // 採掘済みは暗色、未採掘は黄色系にします。
        ImU32 color = point.mined ? IM_COL32(70, 70, 70, 255) : IM_COL32(185, 155, 90, 255);

        // 見た目4種類は半径差だけで表現します。
        draw->AddCircleFilled(ImVec2(p.x, p.y), 5.0f + static_cast<float>(point.visualType), color);
    }

    // 地面に置かれた旧器を描画します。
    for (const GroundRelic& relic : m_groundRelics)
    {
        // 非アクティブな旧器は描画しません。
        if (!relic.active) continue;

        // 旧器位置を斜め見下ろし座標へ変換します。
        Vec2 p = WorldToObliqueCanvas(canvasPos, canvasSize, relic.pos, relic.depth);

        // 旧器を小さな四角で描きます。
        draw->AddRectFilled(ImVec2(p.x - 4.0f, p.y - 4.0f), ImVec2(p.x + 4.0f, p.y + 4.0f), IM_COL32(240, 220, 130, 255));
    }

    // プレイヤーが置いたピンを描画します。
    for (const Vec2& pin : m_pins)
    {
        // ピン位置を斜め見下ろし座標へ変換します。
        Vec2 p = WorldToObliqueCanvas(canvasPos, canvasSize, pin);

        // ピンを赤い三角形で描きます。
        draw->AddTriangleFilled(ImVec2(p.x, p.y - 10.0f), ImVec2(p.x - 6.0f, p.y + 5.0f), ImVec2(p.x + 6.0f, p.y + 5.0f), IM_COL32(230, 80, 90, 255));
    }

    // 敵を描画します。
    for (const EnemyState& enemy : m_enemies)
    {
        // 死んだ敵は描画しません。
        if (!enemy.alive) continue;

        // 敵位置を斜め見下ろし座標へ変換します。
        Vec2 p = WorldToObliqueCanvas(canvasPos, canvasSize, enemy.pos);

        // 通常時の敵色を赤にします。
        ImU32 color = enemy.telegraphTimer > 0.0f ? IM_COL32(255, 200, 60, 255) : IM_COL32(210, 70, 70, 255);

        // 体当たり中はより強い赤で表示します。
        if (enemy.chargeTimer > 0.0f) color = IM_COL32(255, 80, 40, 255);

        // 敵を円で描きます。
        draw->AddCircleFilled(ImVec2(p.x, p.y), 7.0f, color);
    }

    // プレイヤー位置を斜め見下ろし座標へ変換します。
    Vec2 player = WorldToObliqueCanvas(canvasPos, canvasSize, m_player.pos, m_player.depth);

    // プレイヤー本体を緑の円で描きます。
    draw->AddCircleFilled(ImVec2(player.x, player.y), 7.5f, IM_COL32(90, 220, 150, 255));

    // 向き表示の終点を計算します。
    Vec2 faceEnd = WorldToObliqueCanvas(canvasPos, canvasSize, Add(m_player.pos, Mul(m_player.facing, 1.2f)), m_player.depth);

    // プレイヤーの向きを短い線で描きます。
    draw->AddLine(ImVec2(player.x, player.y), ImVec2(faceEnd.x, faceEnd.y), IM_COL32(230, 250, 230, 255), 2.0f);

    // キャンバスぶんのImGuiレイアウト領域を確保します。
    ImGui::Dummy(ImVec2(canvasSize.x, canvasSize.y));

    // 操作確認用の短い説明を表示します。
    ImGui::Text(u8"WASD 移動 / Shift短押し ステップ / Shift長押し 走り / Space ジャンプ / 左クリック 攻撃 / F 調べる / T 所持品 / ロープ中A/D 離脱");

    // 採掘中ならメインウィンドウ（フィールド）の中央に進行度バーを描画します。
    if (m_miningIndex >= 0)
    {
        // centerX は 中心 X座標を保持し、関連する処理で状態や値を参照するために使う。
        float centerX = canvasPos.x + canvasSize.x * 0.5f;
        // centerY は 中心 Y座標を保持し、関連する処理で状態や値を参照するために使う。
        float centerY = canvasPos.y + canvasSize.y * 0.5f;

        // bar 幅を用意する。
        // barWidth は bar 幅を保持し、関連する処理で状態や値を参照するために使う。
        float barWidth = 240.0f;
        // barHeight は bar 高さを保持し、関連する処理で状態や値を参照するために使う。
        float barHeight = 18.0f;
        // progress は 進捗を保持し、条件を満たすか判定するために使う。
        float progress = std::max(0.0f, std::min(1.0f, 1.0f - (m_miningTimer / m_miningDuration)));

        // textを用意する。
        // text は テキストを保持し、CalcTextSize に渡すときに使う。
        std::string text = u8"採掘中...";
        // textSize は CalcTextSize から取得した テキスト サイズ。後続の計算や参照に使う。
        ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
        // textPos は テキスト 位置を保持し、AddText に渡すときに使う。
        ImVec2 textPos = { centerX - textSize.x * 0.5f, centerY - 25.0f };
        draw->AddText(textPos, IM_COL32(255, 220, 60, 255), text.c_str());

        // bg 最小を用意する。
        // bgMin は bg 最小を保持し、AddRectFilled に渡すときに使う。
        ImVec2 bgMin = { centerX - barWidth * 0.5f, centerY };
        // bgMax は bg 最大を保持し、AddRectFilled に渡すときに使う。
        ImVec2 bgMax = { centerX + barWidth * 0.5f, centerY + barHeight };
        draw->AddRectFilled(bgMin, bgMax, IM_COL32(10, 15, 15, 200), 4.0f);
        draw->AddRect(bgMin, bgMax, IM_COL32(130, 150, 140, 255), 4.0f, 0, 1.5f);

        // 条件 (progress > 0.0f) を確認する。
        if (progress > 0.0f)
        {
            // fgMax は fg 最大を保持し、AddRectFilled に渡すときに使う。
            ImVec2 fgMax = { bgMin.x + barWidth * progress, bgMax.y };
            draw->AddRectFilled(bgMin, fgMax, IM_COL32(240, 200, 50, 255), 4.0f);
        }
    }

    // フィールドウィンドウを閉じます。
    ImGui::End();
}

// Hudを描画する。
void SceneNaraku::DrawHud()
{
    // fixedGaugeWindowWidth は fixed Gauge ウィンドウ 幅を保持し、関連する処理で状態や値を参照するために使う。
    constexpr float fixedGaugeWindowWidth = 280.0f;
    // overlayHeight は overlay 高さを保持し、ImVec2 に渡すときに使う。
    constexpr float overlayHeight = 305.0f;
    // viewport は GetMainViewport から取得した viewport。後続の計算や参照に使う。
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    // overlayWidth は overlay 幅を保持し、ImVec2 に渡すときに使う。
    const float overlayWidth = std::max(fixedGaugeWindowWidth, viewport->WorkSize.x - 32.0f);
    // overlayPos は overlay 位置を保持し、SetNextWindowPos に渡すときに使う。
    const ImVec2 overlayPos(viewport->WorkPos.x + 16.0f, viewport->WorkPos.y + 16.0f);
    ImGui::SetNextWindowPos(overlayPos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(overlayWidth, overlayHeight), ImGuiCond_Always);

    // フラグを用意する。
    // flags は フラグを保持し、条件を満たすか判定するために使う。
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs;

    // 条件 (ImGui::Begin("PlayerStatusOverlay##Overlay", nullptr, flags)) を確認する。
    if (ImGui::Begin("PlayerStatusOverlay##Overlay", nullptr, flags))
    {
        const auto drawGauge = [](float ratio, const char* label, const ImVec4& color, float width)
        {
            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.04f, 0.05f, 0.05f, 0.88f));
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, color);
            ImGui::ProgressBar(std::max(0.0f, std::min(1.0f, ratio)), ImVec2(width, 18.0f), label);
            ImGui::PopStyleColor(2);
        };

        // level100 最大 HPを用意する。
        // level100MaxHp は level100 最大 HPを保持し、関連する処理で状態や値を参照するために使う。
        constexpr float level100MaxHp = 1200.0f;
        // maximumHpWindowRatio は 最大 HP ウィンドウ 比率を保持し、関連する処理で状態や値を参照するために使う。
        constexpr float maximumHpWindowRatio = 0.75f;
        // gaugeWidthPerHp は gauge 幅 Per HPを保持し、関連する処理で状態や値を参照するために使う。
        const float gaugeWidthPerHp = viewport->WorkSize.x * maximumHpWindowRatio / level100MaxHp;
        // fixedGaugeWidth は fixed Gauge 幅を保持し、drawGauge に渡すときに使う。
        const float fixedGaugeWidth = fixedGaugeWindowWidth - ImGui::GetStyle().WindowPadding.x * 2.0f;
        // hpGaugeWidth は HP Gauge 幅を保持し、drawGauge に渡すときに使う。
        const float hpGaugeWidth = GetMaxHp() * gaugeWidthPerHp;
        // staminaGaugeWidth は スタミナ Gauge 幅を保持し、drawGauge に渡すときに使う。
        const float staminaGaugeWidth = GetMaxStamina() * gaugeWidthPerHp;
        // mentalGaugeWidth は 精神力 Gauge 幅を保持し、drawGauge に渡すときに使う。
        const float mentalGaugeWidth = GetMaxMental() * gaugeWidthPerHp;

        // 描画 Gaugeを処理する。
        drawGauge(m_player.hp / GetMaxHp(), "HP", ImVec4(0.78f, 0.18f, 0.16f, 1.0f), hpGaugeWidth);
        drawGauge(m_player.stamina / GetMaxStamina(), u8"スタミナ", ImVec4(0.18f, 0.68f, 0.36f, 1.0f), staminaGaugeWidth);
        drawGauge(m_player.mental / GetMaxMental(), u8"精神力", ImVec4(0.22f, 0.48f, 0.82f, 1.0f), mentalGaugeWidth);
        drawGauge(m_fullness / kFullnessMaximum, u8"満腹度", ImVec4(0.78f, 0.56f, 0.20f, 1.0f), fixedGaugeWidth);
        drawGauge(m_hydration / kHydrationMaximum, u8"水分", ImVec4(0.15f, 0.62f, 0.86f, 1.0f), fixedGaugeWidth);

        if (m_mode == Mode::Explore)
        {
            const float weight = GetCurrentWeight();
            const float limit = GetMaxWeight();
            const float pulse = m_weightWarningTimer > 0.0f ?
                0.45f + 0.55f * std::fabs(std::cos(m_weightWarningTimer * 16.0f)) : 0.0f;
            ImGui::TextColored(ImVec4(0.86f + 0.14f * pulse, 0.83f - 0.38f * pulse,
                0.80f - 0.60f * pulse, 1.0f), u8"重量 %.0f / %.0f", weight, limit);
        }

        // activityLabel は activityLabelを保持し、snprintf に渡すときに使う。
        char activityLabel[64];
        std::snprintf(activityLabel, sizeof(activityLabel), u8"奈落活性度 %d", GetCurrentActivity());
        // activity は GetCurrentActivity から取得した activity。後続の計算や参照に使う。
        const int activity = GetCurrentActivity();
        // activityTier は activityTierを保持し、配列や一覧の参照位置を指定する。
        const int activityTier = activity >= 100 ? 3 : activity >= 65 ? 2 : activity >= 40 ? 1 : 0;
        // now は GetTime から取得した now。後続の計算や参照に使う。
        const double now = ImGui::GetTime();

        if (m_mode == Mode::Explore && m_lastActivityTier >= 0 && activityTier != m_lastActivityTier)
            m_activityChangedAt = now;
        m_lastActivityTier = activityTier;
        drawGauge(std::min(1.0f, GetCurrentActivity() / 100.0f), activityLabel, ImVec4(0.70f, 0.20f, 0.72f, 1.0f), fixedGaugeWidth);
        // flash は flashを保持し、条件を満たすか判定するために使う。
        const float flash = std::max(0.0f, 1.0f - static_cast<float>((now - m_activityChangedAt) / 0.6));

        if (flash > 0.0f)
            ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                IM_COL32(255, 171, 100, static_cast<int>(flash * 255.0f)), 2.0f, 0, 2.0f);
        drawGauge(m_player.upperLoad / kUpperLoadLimit, u8"上昇負荷", ImVec4(0.88f, 0.58f, 0.18f, 1.0f), fixedGaugeWidth);

        if (m_webTerrainTrial) ImGui::Text(u8"階級: %s", GetRankName(m_adventurerRank));
        else if (m_level < 100)
            ImGui::Text(u8"Lv%d  EXP %s / %s", m_level, FormatExp(m_currentExp).c_str(), FormatExp(GetRequiredExp(m_level)).c_str());
        else
            ImGui::Text(u8"Lv100  保護:%d  余剰:%s", m_levelProtection, FormatExp(m_level100OverflowExp).c_str());
        if (m_fullness <= kFullnessWarning)
        {
            // cost は costを保持し、TextColored に渡すときに使う。
            const int cost = m_fullness <= kFullnessCritical ? 50 : 25;
            // capacity は capacityを保持し、TextColored に渡すときに使う。
            const int capacity = m_fullness <= kFullnessCritical ? 30 : m_fullness <= 25.0f ? 10 : 0;
            ImGui::TextColored(ImVec4(1.0f, 0.67f, 0.31f, 1.0f), u8"! 空腹  消費 +%d%% / 最大スタミナ -%d%%", cost, capacity);
        }

        // activityDescriptions は activityDescriptionsを保持し、Text に渡すときに使う。
        const char* activityDescriptions[] = { u8"低活性", u8"中活性：索敵範囲が拡大",
            u8"高活性：索敵範囲拡大・攻撃間隔短縮", u8"危険活性：敵の強化が最大" };
        ImGui::Text(u8"活性段階: %s", activityDescriptions[activityTier]);

        if (!m_webTerrainTrial && m_level >= 30)
        {
            // skill は GetActionPromptText から取得した skill。Text に渡すときに使う。
            const auto skill = InputConfig::GetInstance().GetActionPromptText(
                GameAction::Skill, GetLastActiveDevice(), IsUsingDirectInput());
            ImGui::Text(u8"精神力能力 %s 短押し／長押し", skill.c_str());
        }
        else if (!m_webTerrainTrial) ImGui::TextUnformatted(u8"精神力能力はLv30で解放");

        if (m_miningSenseTimer > 0.0f) ImGui::Text(u8"採掘感知: %.0f秒", std::ceil(m_miningSenseTimer));
        if (m_upperLoadWardTimer > 0.0f) ImGui::Text(u8"上昇負荷無効: %.0f秒", std::ceil(m_upperLoadWardTimer));
        if (m_upperLoadVisionTimer > 0.0f) ImGui::Text(u8"上昇負荷・視界不良: %.0f秒", std::ceil(m_upperLoadVisionTimer));
        if (m_upperLoadFifthTimer > 0.0f) ImGui::Text(u8"上昇負荷・盲目: %.0f秒", std::ceil(m_upperLoadFifthTimer));
        if (m_mode == Mode::Explore && m_hydration <= 0.0f)
            ImGui::TextColored(ImVec4(1.0f, 0.67f, 0.31f, 1.0f), u8"! 水分切れ  水筒や給水所で補給");
        if (m_dehydrationVisionStrength > 0.0f)
            ImGui::Text(u8"脱水視界不良: %.0f%%", m_dehydrationVisionStrength * 100.0f);
        if (m_portableLightOn)
        {
            if (m_webTerrainTrial) ImGui::TextUnformatted(u8"ライト点灯中: 使用時間無制限");
            const auto& lights = GetAccessibleLights();
            // active は min_element から取得した 有効。後続処理を続けられるか判定するために使う。
            const auto active = std::min_element(lights.begin(), lights.end(), [](const PortableLight& left, const PortableLight& right)
            {
                // leftTime は left 時間を保持し、処理結果として呼び出し元へ返す。
                const float leftTime = (!left.broken && left.remainingSeconds > 0.0f) ? left.remainingSeconds : FLT_MAX;
                // rightTime は right 時間を保持し、処理結果として呼び出し元へ返す。
                const float rightTime = (!right.broken && right.remainingSeconds > 0.0f) ? right.remainingSeconds : FLT_MAX;
                return leftTime < rightTime;
            });

            if (active != lights.end() && !active->broken)
                ImGui::Text(u8"ライト点灯中: %.0f:%02.0f", std::floor(active->remainingSeconds / 60.0f),
                    std::fmod(active->remainingSeconds, 60.0f));
        }

        if (m_cookingTarget != CookingTarget::None)
            ImGui::Text(u8"%s: %.0f秒", m_cookingTarget == CookingTarget::BoilBottle ? u8"煮沸中" : u8"加熱中", std::ceil(m_cookingTimer));
    }

    ImGui::End();
}

// デバッグ プレイヤー Tuningを描画する。
void SceneNaraku::DrawDebugPlayerTuning()
{
    // 調整ウィンドウの初期位置をHUDの右側へ置きます。
    ImGui::SetNextWindowPos(ImVec2(1240.0f, 20.0f), ImGuiCond_FirstUseEver);

    if (m_webTerrainTrial)
    {
        // viewport は GetMainViewport から取得した viewport。ImVec2 に渡すときに使う。
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + std::max(0.0f, viewport->WorkSize.x - 400.0f),
            viewport->WorkPos.y + 20.0f), ImGuiCond_Appearing);
    }

    // 調整項目が見切れない程度の初期サイズを指定します。
    ImGui::SetNextWindowSize(ImVec2(380.0f, 430.0f), ImGuiCond_FirstUseEver);

    // プレイテスト専用の調整ウィンドウを開始します。
    ImGui::Begin(u8"プレイテスト調整", nullptr, ImGuiWindowFlags_NoNavInputs);

    // 現在の重量補正を確認しながら調整できるよう、実効状態を先頭に表示します。
    ImGui::Text(u8"実効歩行速度: %.2f", GetMoveSpeed());
    ImGui::Text(u8"重量補正: %.0f%%", GetWeightRate() * 100.0f);
    ImGui::Separator();

    // 条件 (ImGui::CollapsingHeader(u8"進行デバッグ", ImGuiTreeNodeFlags_DefaultOpen)) を確認する。
    if (ImGui::CollapsingHeader(u8"進行デバッグ", ImGuiTreeNodeFlags_DefaultOpen))
    {
        if (ImGui::InputInt(u8"所持金", &m_money, 100, 1000))
        {
            m_money = std::max(0, m_money);
            SaveProgress();
        }

        // requestedLevelを用意する。
        // requestedLevel は requestedLevelを保持し、条件を満たすか判定するために使う。
        int requestedLevel = m_level;

        if (!m_webTerrainTrial && ImGui::InputInt(u8"レベル", &requestedLevel, 1, 10))
        {
            requestedLevel = std::max(1, std::min(100, requestedLevel));

            if (requestedLevel != m_level)
            {
                // oldMaxHp は GetMaxHp から取得した old 最大 HP。PreserveResourceRatios に渡すときに使う。
                const float oldMaxHp = GetMaxHp();
                // oldMaxStamina は GetMaxStamina から取得した old 最大 スタミナ。PreserveResourceRatios に渡すときに使う。
                const float oldMaxStamina = GetMaxStamina();
                // oldMaxMental は GetMaxMental から取得した old 最大 精神力。PreserveResourceRatios に渡すときに使う。
                const float oldMaxMental = GetMaxMental();
                m_level = requestedLevel;
                m_currentExp = 0;
                PreserveResourceRatios(oldMaxHp, oldMaxStamina, oldMaxMental);
                SaveProgress();
            }
        }

#if defined(_DEBUG) && !defined(NARAKU_EDITOR_BUILD)
        ImGui::SeparatorText(u8"ゲーム内日時");
        // dateControlInitialized は dateControlInitializedのフラグ。条件分岐の切り替えに使う。
        static bool dateControlInitialized = false;
        // debugWeekday は デバッグ Weekdayを保持し、Combo に渡すときに使う。
        static int debugWeekday = 0;
        // debugHour は デバッグ Hourを保持し、SliderInt に渡すときに使う。
        static int debugHour = 0;
        // debugMinute は デバッグ Minuteを保持し、SliderInt に渡すときに使う。
        static int debugMinute = 0;
        // currentDebugSecond は 現在 デバッグ Secondを保持し、配列や一覧の参照位置を指定する。
        const int currentDebugSecond = static_cast<int>(std::fmod(
            std::max(0.0, m_gameWeekSeconds), kGameWeekSeconds));
        if (!dateControlInitialized)
        {
            debugWeekday = currentDebugSecond / static_cast<int>(kGameDaySeconds);
            const int daySecond = currentDebugSecond % static_cast<int>(kGameDaySeconds);
            debugHour = daySecond / 3600;
            debugMinute = (daySecond % 3600) / 60;
            dateControlInitialized = true;
        }

        // weekdayNames は weekdayNamesを保持し、Text に渡すときに使う。
        const char* weekdayNames[] = { u8"月曜日", u8"火曜日", u8"水曜日", u8"木曜日", u8"金曜日", u8"土曜日", u8"日曜日" };
        // currentDebugDaySecond は 現在 デバッグ Day Secondを保持し、Text に渡すときに使う。
        const int currentDebugDaySecond = currentDebugSecond % static_cast<int>(kGameDaySeconds);
        ImGui::Text(u8"現在: %s %02d:%02d",
            weekdayNames[currentDebugSecond / static_cast<int>(kGameDaySeconds)],
            currentDebugDaySecond / 3600, (currentDebugDaySecond % 3600) / 60);
        // requestedTotalDay は requestedTotalDayを保持し、条件を満たすか判定するために使う。
        int requestedTotalDay = m_totalGameDay;

        if (ImGui::InputInt(u8"通算日数", &requestedTotalDay, 1, 7))
        {
            requestedTotalDay = std::max(1, std::min(9999, requestedTotalDay));
            m_totalGameDay = requestedTotalDay;
            m_elapsedGameDays = static_cast<std::uint64_t>(requestedTotalDay - 1);
            // timeOfDay は fmod から取得した 時間 Of Day。後続の計算や参照に使う。
            const double timeOfDay = std::fmod(std::max(0.0, m_gameWeekSeconds), kGameDaySeconds);
            m_gameWeekSeconds = static_cast<double>((requestedTotalDay - 1) % 7) * kGameDaySeconds + timeOfDay;
            dateControlInitialized = false;
            SaveProgress();
        }

        ImGui::Combo(u8"変更先の曜日", &debugWeekday, weekdayNames, 7);
        ImGui::SliderInt(u8"変更先の時", &debugHour, 0, 23);
        ImGui::SliderInt(u8"変更先の分", &debugMinute, 0, 59);
        ImGui::TextDisabled(u8"現在時刻以前を指定すると、次週の指定日時へ進みます。");
        ImGui::TextDisabled(u8"敵・採掘復活と依頼期限の実時間タイマーは進みません。");

        if (ImGui::Button(u8"指定日時へ進める"))
            DebugAdvanceGameDate(debugWeekday, debugHour, debugMinute);
#endif

        // SeparatorTextを処理する。
        ImGui::SeparatorText(u8"エリアワープ");
        // warpDepth は warp 深度を保持し、条件を満たすか判定するために使う。
        static int warpDepth = 1;
        // warpSublayer は warpSublayerを保持し、条件を満たすか判定するために使う。
        static int warpSublayer = 0;
        // warpAreaNumber は warp エリア Numberを保持し、SliderInt に渡すときに使う。
        static int warpAreaNumber = 1;
        // sublayerNames は sublayerNamesを保持し、条件を満たすか判定するために使う。
        const char* sublayerNames[] = { u8"上層", u8"中層", u8"下層" };

        if (ImGui::SliderInt(u8"ワープ先の層", &warpDepth, 1, 5)) warpAreaNumber = 1;
        if (ImGui::Combo(u8"ワープ先の区分", &warpSublayer, sublayerNames, 3)) warpAreaNumber = 1;

        // maximum エリア Numberを用意する。
        // maximumAreaNumber は 最大 エリア Numberを保持し、条件を満たすか判定するために使う。
        int maximumAreaNumber = 0;

        // m_areasの要素数分を順に処理する。各回で maximum エリア Numberを更新する。
        for (const AreaState& area : m_areas)
        {
            if (area.depth == warpDepth && area.sublayer == warpSublayer)
                maximumAreaNumber = std::max(maximumAreaNumber, area.areaNumber);
        }

        warpAreaNumber = std::max(1, std::min(std::max(1, maximumAreaNumber), warpAreaNumber));
        ImGui::SliderInt(u8"ワープ先のエリア番号", &warpAreaNumber, 1, std::max(1, maximumAreaNumber));

        if (maximumAreaNumber <= 0) ImGui::TextDisabled(u8"該当するエリアがありません。");
        if (maximumAreaNumber > 0 && ImGui::Button(u8"指定エリアへワープ"))
            DebugWarpToArea(warpDepth, warpSublayer, warpAreaNumber);
    }

    ImGui::Separator();

    // 条件 (ImGui::Button(u8"調整値を保存")) を確認する。
    if (ImGui::Button(u8"調整値を保存"))
    {
        ClampDebugPlayerParams();
        NormalizeCameraSettings();
        ShowCenterNotification(SaveDebugPlayerParams()
            ? u8"プレイテスト調整を保存しました。"
            : u8"プレイテスト調整を保存できませんでした。");
    }

    ImGui::SameLine();

    if (ImGui::Button(u8"初期値に戻す"))
    {
        ResetDebugPlayerParams();
    }

    ImGui::Separator();

    // 調整値は毎フレームクランプされますが、UI操作直後にも即座に丸めます。
    if (ImGui::CollapsingHeader(u8"移動", ImGuiTreeNodeFlags_DefaultOpen))
    {
        // 通常移動、走り、ロープ昇降の速度を調整します。
        ImGui::SliderFloat(u8"通常移動速度", &m_debugPlayerParams.walkSpeed, 0.0f, 10.0f, "%.2f");
        ImGui::SliderFloat(u8"走り速度", &m_debugPlayerParams.runSpeed, 0.0f, 15.0f, "%.2f");
        ImGui::SliderFloat(u8"ロープ昇降速度", &m_debugPlayerParams.ropeSpeed, 0.0f, 10.0f, "%.2f");
    }

    // 条件 (ImGui::CollapsingHeader(u8"戦闘", ImGuiTreeNodeFlags_DefaultOpen)) を確認する。
    if (ImGui::CollapsingHeader(u8"戦闘", ImGuiTreeNodeFlags_DefaultOpen))
    {
        // 攻撃1回あたりのダメージと消費スタミナを調整します。
        ImGui::Text(u8"基礎攻撃力: %.0f  実効攻撃力: %.0f", kPlayerBaseAttack, GetAttackPower());
        ImGui::SliderFloat(u8"攻撃スタミナ消費", &m_debugPlayerParams.attackCost, 0.0f, 100.0f, "%.2f");
        ImGui::SliderFloat(u8"攻撃発生前", &m_debugPlayerParams.attackStartup, 0.0f, 2.0f, "%.2f秒");
        ImGui::SliderFloat(u8"攻撃判定時間", &m_debugPlayerParams.attackActive, 0.01f, 2.0f, "%.2f秒");
        ImGui::SliderFloat(u8"攻撃後硬直", &m_debugPlayerParams.attackRecovery, 0.0f, 2.0f, "%.2f秒");
        ImGui::SliderFloat(u8"攻撃範囲", &m_debugPlayerParams.attackRange, 0.05f, 10.0f, "%.2fm");
        ImGui::SliderFloat(u8"攻撃判定半角", &m_debugPlayerParams.attackHalfAngleDegrees, 1.0f, 180.0f, "%.1f度");
        ImGui::SliderFloat(u8"つるはし振り角度", &m_debugPlayerParams.attackSwingAngleDegrees, 0.0f, 180.0f, "%.1f度");
        ImGui::Text(u8"1段目 %.2f秒 / 2段目 %.2f秒 / 3段目 %.2f秒",
            GetAttackTotalForStep(0), GetAttackTotalForStep(1), GetAttackTotalForStep(2));
        ImGui::Text(u8"攻撃段階: %d / 次段: %d / 入力予約: %s",
            m_player.activeAttackStep + 1,
            m_player.nextAttackStep + 1,
            m_player.attackInputBuffered ? u8"あり" : u8"なし");
    }

    // 条件 (ImGui::CollapsingHeader(u8"スタミナ", ImGuiTreeNodeFlags_DefaultOpen)) を確認する。
    if (ImGui::CollapsingHeader(u8"スタミナ", ImGuiTreeNodeFlags_DefaultOpen))
    {
        // 各行動のスタミナ消費量と自然回復速度を調整します。
        ImGui::SliderFloat(u8"走り秒間消費", &m_debugPlayerParams.runCostPerSecond, 0.0f, 30.0f, "%.2f");
        ImGui::SliderFloat(u8"ロープ秒間消費", &m_debugPlayerParams.ropeCostPerSecond, 0.0f, 30.0f, "%.2f");
        ImGui::SliderFloat(u8"採掘消費", &m_debugPlayerParams.miningCost, 0.0f, 100.0f, "%.2f");
        ImGui::SliderFloat(u8"回避消費", &m_debugPlayerParams.stepCost, 0.0f, 100.0f, "%.2f");
        ImGui::SliderFloat(u8"ジャンプ消費", &m_debugPlayerParams.jumpCost, 0.0f, 100.0f, "%.2f");
        ImGui::SliderFloat(u8"回復速度", &m_debugPlayerParams.staminaRecoverPerSecond, 0.0f, 30.0f, "%.2f");
    }

    // 条件 (ImGui::CollapsingHeader(u8"描画", ImGuiTreeNodeFlags_DefaultOpen)) を確認する。
    if (ImGui::CollapsingHeader(u8"描画", ImGuiTreeNodeFlags_DefaultOpen))
    {
        // 現在深度より上にあるレイヤーの透明度を調整します。0に近いほど見えなくなります。
        ImGui::SliderFloat(u8"上層レイヤー透明度", &m_debugPlayerParams.upperLayerAlpha, 0.0f, 0.30f, "%.2f");
        // showCharacterCollision は show Character 衝突判定のフラグ。条件分岐の切り替えに使う。
        bool showCharacterCollision = m_debugPlayerParams.showCharacterCollision >= 0.5f;

        if (ImGui::Checkbox(u8"プレイヤー・敵の当たり判定", &showCharacterCollision))
            m_debugPlayerParams.showCharacterCollision = showCharacterCollision ? 1.0f : 0.0f;
        ImGui::ColorEdit4(u8"当たり判定色", &m_debugPlayerParams.characterCollisionColor.x,
            ImGuiColorEditFlags_AlphaBar);
        // showAttackCollision は show 攻撃 衝突判定のフラグ。条件分岐の切り替えに使う。
        bool showAttackCollision = m_debugPlayerParams.showAttackCollision >= 0.5f;

        if (ImGui::Checkbox(u8"攻撃判定", &showAttackCollision))
            m_debugPlayerParams.showAttackCollision = showAttackCollision ? 1.0f : 0.0f;
        ImGui::ColorEdit4(u8"攻撃判定色", &m_debugPlayerParams.attackCollisionColor.x,
            ImGuiColorEditFlags_AlphaBar);
    }

    // 条件 (ImGui::CollapsingHeader(u8"カメラ", ImGuiTreeNodeFlags_DefaultOpen)) を確認する。
    if (ImGui::CollapsingHeader(u8"カメラ", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::SliderFloat(u8"仰角下限（真横=0度）", &m_cameraMinPitchDegrees, kCameraMinPitchDegrees, kCameraMaxPitchDegrees, "%.1f度");
        ImGui::SliderFloat(u8"仰角上限（真上=90度）", &m_cameraMaxPitchDegrees, kCameraMinPitchDegrees, kCameraMaxPitchDegrees, "%.1f度");
        ImGui::SliderFloat(u8"プレイヤーとの距離", &m_cameraDistance,
            kCameraMinDistance, kCameraMaxDistance, "%.2f");
        NormalizeCameraSettings();
    }

    // デバッグ プレイヤー Paramsを許容範囲へ収める。
    ClampDebugPlayerParams();

    // プレイテスト専用の調整ウィンドウを閉じます。
    ImGui::End();
}

#if defined(_DEBUG) && !defined(NARAKU_EDITOR_BUILD)
// weekdayを更新する。hourを更新する。
void SceneNaraku::DebugAdvanceGameDate(int weekday, int hour, int minute)
{
    weekday = std::max(0, std::min(6, weekday));
    hour = std::max(0, std::min(23, hour));
    minute = std::max(0, std::min(59, minute));
    // targetSeconds は 対象 Secondsを保持し、関連する処理で状態や値を参照するために使う。
    const double targetSeconds = static_cast<double>(weekday) * kGameDaySeconds +
        static_cast<double>(hour * 3600 + minute * 60);
    // currentSeconds は fmod から取得した 現在 Seconds。後続の計算や参照に使う。
    const double currentSeconds = std::fmod(std::max(0.0, m_gameWeekSeconds), kGameWeekSeconds);
    // entersNextWeek は enters 次 Weekのフラグ。条件分岐の切り替えに使う。
    const bool entersNextWeek = targetSeconds <= currentSeconds;
    m_gameWeekSeconds = targetSeconds;

    if (entersNextWeek) BeginNewGameWeek();
    else ShowCenterNotification(u8"ゲーム内日時を変更しました。");
    SaveProgress();
}
#endif

// DebugWarpToArea の条件を判定して結果を返す。
bool SceneNaraku::DebugWarpToArea(int depth, int sublayer, int areaNumber)
{
    // destination は find_if から取得した 移動先。後続処理を続けられるか判定するために使う。
    const auto destination = std::find_if(
        m_areas.begin(), m_areas.end(),
        [depth, sublayer, areaNumber](const AreaState& area)
        {
            return area.depth == depth && area.sublayer == sublayer && area.areaNumber == areaNumber;
        });
    if (destination == m_areas.end())
    {
        ShowCenterNotification(u8"指定したワープ先がありません。");
        return false;
    }

    // destination エリア インデックスを用意する。
    // destinationAreaIndex は 移動先 エリア インデックスを保持し、配列や一覧の参照位置を指定する。
    const int destinationAreaIndex = static_cast<int>(std::distance(m_areas.begin(), destination));
    // sourceAreaIndex は 元 エリア インデックスを保持し、配列や一覧の参照位置を指定する。
    const int sourceAreaIndex = m_currentAreaIndex;

    if (m_cookingTarget != CookingTarget::None)
        CancelCooking(u8"デバッグワープを実行したため調理を中断しました。料理セットの使用回数は戻りません。");
    SaveCurrentAreaState();

    // 条件 (!m_areas[static_cast<std::size_t>(destinationAreaIndex)].generated) を確認する。
    if (!m_areas[static_cast<std::size_t>(destinationAreaIndex)].generated)
    {
        // error は エラーを保持し、条件を満たすか判定するために使う。
        std::string error;

        if (!GeneratePlannedArea(destinationAreaIndex, error))
        {
            if (sourceAreaIndex >= 0 && sourceAreaIndex < static_cast<int>(m_areas.size()) &&
                m_areas[static_cast<std::size_t>(sourceAreaIndex)].generated)
            {
                ActivateArea(sourceAreaIndex, false);
            }

            ReportGenerationFailure(u8"デバッグワープ先を生成できませんでした。", error);
            ShowCenterNotification(u8"デバッグワープに失敗しました。詳細を表示します。");
            return false;
        }
    }
    else
    {
        ActivateArea(destinationAreaIndex, false);
    }

    // m_player.posを更新する。
    m_player.pos = m_startPoint;
    m_player.depth = m_startDepth;
    m_player.floorLayerId = m_startLayerId;

    // レイヤー Gatesの要素数分を順に処理する。各回で m_player.posを更新する。m_player.depthを更新する。
    for (const LayerGateState& gate : m_layerGates)
    {
        if (!gate.isEntry) continue;
        m_player.pos = gate.ropePos;
        m_player.depth = gate.depth;
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = FindLayerIndexAt(m_player.pos, m_player.depth);

        if (layerIndex >= 0)
        {
            m_player.floorLayerId = m_runtimeMap.terrainLayers[static_cast<std::size_t>(layerIndex)].id;
        }

        break;
    }

    m_player.previousDepth = m_player.depth;
    m_player.feetWorldY = GetGroundWorldY(
        m_player.pos, m_player.depth, m_player.floorLayerId);
    m_player.peakFeetWorldY = m_player.feetWorldY;
    m_player.previousWorldY = m_player.feetWorldY;
    m_player.grounded = true;
    m_player.verticalSpeed = 0.0f;
    m_player.airTime = 0.0f;
    ResetAttackCombo();
    m_player.stepTimer = 0.0f;
    m_player.knockbackTimer = 0.0f;
    m_player.knockbackVelocity = {};
    m_player.landingRecoveryTimer = 0.0f;
    m_player.lastSafeGroundPos = m_player.pos;
    m_player.lastSafeGroundDepth = m_player.depth;
    m_player.lastSafeGroundLayerId = m_player.floorLayerId;
    m_player.hasSafeGroundPos = true;
    m_player.blockedCellAirTime = 0.0f;
    m_player.blockedCellVelocity = {};
    m_player.onRope = false;
    m_activeRope = -1;
    m_miningIndex = -1;
    m_mode = Mode::Explore;

    // messageを用意する。
    // message は messageを保持し、ShowCenterNotification に渡すときに使う。
    std::ostringstream message;
    message << u8"第" << depth << u8"層（" << GetSublayerName(sublayer)
        << u8"）エリア" << areaNumber << u8"へワープしました。";
    ShowCenterNotification(message.str());
    return true;
}
