#include "SceneNarakuImplementation.h"
#include "NarakuGameSession.h"
#include "MeshBuffer.h"
#include "WebTerrainLoadingIndicator.h"
#include <chrono>
#include <cstdint>
#include <cstring>
using namespace SceneNarakuImplementation;

namespace
{
    // Lower edge of the town terraces (source elevation -230).
    // kWebSurfaceMinimumY は k Web Surface 最小 Y座標の固定値。分岐する境界の判定に使う。
    constexpr float kWebSurfaceMinimumY = 20.0265f;
    // kWebFacilityRange は k Web Facility 範囲の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kWebFacilityRange = 1.8f;
    // kWebRopeRange は k Web ロープ 範囲の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kWebRopeRange = 1.4f;
    // kWebRopeSpeed は k Web ロープ 速度の固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kWebRopeSpeed = 7.0f;
    constexpr float kWebWallSpeed = 2.0f; // 壁に沿った昇降の鉛直速度。
    constexpr float kWebWallGripHeight = 0.70f; // 足元から手掛かりを探す高さ。
    constexpr float kWebWallGripExtension = 0.60f;
    // kWebTerrainPrefetch は k Web 地形 Prefetchの固定値。対応する処理の既定値や計算の基準にする。
    constexpr float kWebTerrainPrefetch = 40.0f;
    // kWebTerrainRegions は k Web 地形 Regionsの固定値。_countof に渡すときの基準にする。
    constexpr std::pair<const char*, const char*> kWebTerrainRegions[] = {
        {"UpperLayers", "upper-layers"}, {"Layer3", "layer-3"}, {"Layer4", "layer-4"}, {"Layer5", "layer-5"}
    };
    std::string WebTerrainFolder(std::size_t i)
    {
        return std::string("Assets/Models/WebTerrain/") + kWebTerrainRegions[i].first + "/";
    }

    // Web 距離を処理する。
    float WebDistance(NarakuTerrain::Point a, NarakuTerrain::Point b)
    {
        return std::hypot(std::hypot(a.x - b.x, a.z - b.z), a.y - b.y);
    }

    // WebRopeIsClear の条件を判定して結果を返す。
    bool WebRopeIsClear(const NarakuTerrain::Collision& collision, NarakuTerrain::Point a, NarakuTerrain::Point b)
    {
        const NarakuTerrain::Point offsets[] = {{0, .13f, 0}, {0, 1.25f, 0}, {0, .65f, 0},
            {.26f, .65f, 0}, {-.26f, .65f, 0}, {0, .65f, .26f}, {0, .65f, -.26f}};
        // length は WebDistance から取得した 長さ。後続処理を続けられるか判定するために使う。
        const float length = WebDistance(a, b);

        // offsetsの要素数分を順に処理する。
        for (const auto& o : offsets)
            if (collision.Raycast({a.x + o.x, a.y + o.y, a.z + o.z},
                    {b.x + o.x, b.y + o.y, b.z + o.z}) < length - .016f)
                return false;
        return true;
    }

    // Web_Checkpoint_Footingが存在するか判定する。
    bool HasWebCheckpointFooting(const NarakuTerrain::Collision& collision, NarakuTerrain::Point point)
    {
        const float footprint[][2] = {{0, 0}, {0.4f, 0}, {-0.4f, 0}, {0, 0.4f}, {0, -0.4f}};

        // footprintの要素数分を順に処理する。
        for (const auto& offset : footprint)
        {
            // floor は 床を保持し、条件を満たすか判定するために使う。
            float floor;

            if (!collision.FindFloor(point.x + offset[0], point.z + offset[1], point.y + 0.45f, floor) ||
                std::fabs(floor - point.y) > 0.45f) return false;
        }

        return true;
    }

    // SnapWebCheckpoint の条件を判定して結果を返す。
    bool SnapWebCheckpoint(const NarakuTerrain::Collision& collision, NarakuTerrain::Point& point)
    {
        // source は 元を保持し、FindFloor に渡すときに使う。
        const auto source = point;

        // ringが16以下の範囲を順に処理する。各回で 地点を更新する。
        // ring は ringを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int ring = 0; ring <= 16; ++ring)
        {
            const int samples = ring == 0 ? 1 : 16;

            // iがsamples未満の範囲を順に処理する。各回で 地点を更新する。
            // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int i = 0; i < samples; ++i)
            {
                // angle は 角度を保持し、cos に渡すときに使う。
                const float angle = DirectX::XM_2PI * i / samples;
                // candidate は candidateを保持し、条件を満たすか判定するために使う。
                NarakuTerrain::Point candidate{source.x + std::cos(angle) * ring * 0.5f, source.y,
                    source.z + std::sin(angle) * ring * 0.5f};
                if (collision.FindFloor(candidate.x, candidate.z, source.y + 0.25f, candidate.y) &&
                    std::fabs(candidate.y - source.y) <= 2.0f && HasWebCheckpointFooting(collision, candidate))
                {
                    point = candidate;
                    return true;
                }
            }
        }

        return false;
    }
}

// Web地形試作を初期化し描画色とUIと床判定とセーブ隔離を検証する。
bool SceneNaraku::VerifyWebTerrainTrial(std::string& error)
{
    SceneNaraku scene(Initialization::Deferred);

    if (!scene.StartWebTerrainTrial())
    {
        error = "Could not initialize the Web terrain trial with Game assets";
        return false;
    }

    if (!scene.m_player.grounded || !scene.IsWebTerrainSurface(scene.m_player.feetWorldY) ||
        scene.GetCurrentDepth() != 1 ||
        scene.m_progressReady || !scene.TryOpenReturnConfirmation() || !scene.SaveProgress())
    {
        error = "Web terrain spawn, return or save isolation check failed";
        return false;
    }

    if (scene.Dot(scene.GetCameraForward(), scene.m_player.facing) < 0.999f ||
        scene.m_runtimeMap.terrainLayers.front().cellSize != 2.0f)
    {
        error = "Web terrain camera direction or return-gate scale is invalid";
        return false;
    }

    if (scene.m_webTerrainMeshes.empty())
    {
        error = "Web terrain render model is missing";
        return false;
    }

    // finishStreaming は finishStreamingを保持し、条件を満たすか判定するために使う。
    const auto finishStreaming = [&]() {
        // deadline は deadlineを保持し、条件を満たすか判定するために使う。
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);

        for (;;)
        {
            // status は UpdateWebTerrainStreaming から取得した status。後続処理を続けられるか判定するために使う。
            const auto status = scene.UpdateWebTerrainStreaming();

            if (status == WebTerrainLoadStatus::Ready) return true;
            if (status == WebTerrainLoadStatus::Failed || std::chrono::steady_clock::now() >= deadline)
            {
                error = "Terrain streaming did not complete";
                return false;
            }

            Sleep(1);
        }
    };
    // initialResident は count_if から取得した initialResident。後続処理を続けられるか判定するために使う。
    const auto initialResident = std::count_if(scene.m_webTerrainMeshes.begin(), scene.m_webTerrainMeshes.end(),
        [](const WebTerrainMesh& chunk) { return chunk.buffer != nullptr; });
    if (initialResident == 0 || static_cast<std::size_t>(initialResident) == scene.m_webTerrainMeshes.size())
    {
        error = "Initial terrain loading must leave distant chunks unloaded";
        return false;
    }

    // playerAtStart は プレイヤー At 開始を保持し、関連する処理で状態や値を参照するために使う。
    const auto playerAtStart = scene.m_player;
    // farLanding は back から取得した farLanding。後続の計算や参照に使う。
    const std::size_t mainRopeCount = scene.m_webTerrainRopes.size() - 1;
    const auto farLanding = scene.m_webTerrainLandings[scene.m_webTerrainRopes[mainRopeCount - 1].bottomLanding];
    // timeBeforeJump は 時間 変更前 Jumpを保持し、条件を満たすか判定するために使う。
    const auto timeBeforeJump = scene.m_gameWeekSeconds;
    scene.m_mode = Mode::Explore;
    scene.m_player.pos = {farLanding.x, farLanding.z};
    scene.m_player.feetWorldY = farLanding.y;
    scene.Update();

    if (!scene.m_webTerrainWaiting || scene.m_gameWeekSeconds != timeBeforeJump)
    {
        error = "Jumping to layer five did not suspend the world while streaming";
        return false;
    }

    BeginDrawDirectX();
    DrawWebTerrainLoadingIndicator();
    ImGui::Render();

    if (ImGui::GetDrawData()->TotalVtxCount == 0)
    {
        error = "The terrain loading indicator did not submit draw geometry";
        return false;
    }

    if (!finishStreaming()) return false;
    scene.Update();

    if (scene.m_webTerrainWaiting || scene.m_gameWeekSeconds <= timeBeforeJump)
    {
        error = "The world did not resume after streaming layer five";
        return false;
    }

    scene.m_player = playerAtStart;

#if defined(_DEBUG)
    scene.m_webDebugFlight = true;
    scene.m_webDebugFlightEye = farLanding;
    const auto flightStartTime = scene.m_gameWeekSeconds;
    if (!finishStreaming()) return false;
    scene.Update();
    DirectX::XMFLOAT4X4 flightView{}, flightProjection{};
    DirectX::XMFLOAT3 flightPosition{}, playerCenter{};
    scene.SetupFieldCamera3D(flightView, flightProjection, flightPosition, playerCenter);
    if (!scene.IsInWebTerrainRange(farLanding.x, farLanding.y, farLanding.z) ||
        scene.IsInWebTerrainRange(playerAtStart.pos.x, playerAtStart.feetWorldY, playerAtStart.pos.y) ||
        WebDistance({flightPosition.x, flightPosition.y, flightPosition.z}, farLanding) > 0.01f ||
        scene.m_gameWeekSeconds != flightStartTime || scene.m_player.feetWorldY != playerAtStart.feetWorldY ||
        scene.Distance(scene.m_player.pos, playerAtStart.pos) > 0.01f)
    {
        error = "Debug flight did not stream and render from the camera while pausing the player";
        return false;
    }
    scene.m_webDebugFlight = false;
#endif
    if (!finishStreaming()) return false;
    // indexがTerrainTextureCount未満の範囲を順に処理する。各回で Descを取得する。errorを更新する。
    // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t index = 0; index < TerrainTextureCount; ++index)
    {
        // texture は テクスチャを保持し、条件を満たすか判定するために使う。
        auto* texture = scene.m_terrainFloorTextures[index];
        // description は descriptionを保持し、条件を満たすか判定するために使う。
        D3D11_SHADER_RESOURCE_VIEW_DESC description{};

        if (texture && texture->GetResource()) texture->GetResource()->GetDesc(&description);
        if (description.Format != DXGI_FORMAT_BC7_UNORM)
        {
            error = "A terrain tile did not load as BC7 DDS";
            return false;
        }
    }

    // alias は find_if から取得した alias。後続処理を続けられるか判定するために使う。
    const auto alias = std::find_if(scene.m_environmentModels.begin(), scene.m_environmentModels.end(),
        [](const auto& resource) { return resource.id == "__web_test_birch_alias"; });
    if (alias != scene.m_environmentModels.end())
    {
        // original は find_if から取得した original。後続処理を続けられるか判定するために使う。
        const auto original = std::find_if(scene.m_environmentModels.begin(), scene.m_environmentModels.end(),
            [](const auto& resource) { return resource.id == "__web_test_birch"; });
        if (original == scene.m_environmentModels.end() || !original->model || original->model != alias->model ||
            original->defaultScale.x == alias->defaultScale.x)
        {
            error = "Equal environment model paths did not share geometry independently of placement scale";
            return false;
        }
    }

    // queryDescription は queryDescriptionを保持し、条件を満たすか判定するために使う。
    D3D11_QUERY_DESC queryDescription = {};
    queryDescription.Query = D3D11_QUERY_OCCLUSION;
    // query は queryを保持し、条件を満たすか判定するために使う。
    ID3D11Query* query = nullptr;

    if (FAILED(GetDevice()->CreateQuery(&queryDescription, &query)))
    {
        error = "Could not create the terrain rendering query";
        return false;
    }

    BeginDrawDirectX();
    // view は ビューを保持し、XMStoreFloat4x4 に渡すときに使う。 projection は projectionを保持し、XMStoreFloat4x4 に渡すときに使う。
    DirectX::XMFLOAT4X4 view, projection;
    // feet は 足元のワールド座標。床への着地と移動先の判定に使う。
    const auto feet = scene.m_player;
    // camera は カメラを保持し、XMVectorSet に渡すときに使う。
    const DirectX::XMFLOAT3 camera{feet.pos.x, feet.feetWorldY + 1.0f, feet.pos.y};
    DirectX::XMStoreFloat4x4(&view, DirectX::XMMatrixTranspose(DirectX::XMMatrixLookAtLH(
        DirectX::XMVectorSet(camera.x, camera.y, camera.z, 1),
        DirectX::XMVectorSet(feet.pos.x, feet.feetWorldY, feet.pos.y, 1),
        DirectX::XMVectorSet(0, 0, 1, 0))));
    DirectX::XMStoreFloat4x4(&projection, DirectX::XMMatrixTranspose(
        DirectX::XMMatrixOrthographicLH(0.3f, 0.3f, 0.01f, 1.1f)));
    SetDepthTest(true);
    SetBlendMode(BLEND_NONE);
    SetCullingMode(D3D11_CULL_BACK);
#if defined(_DEBUG)
    // 視点とプレイヤーを別の層に置き、視点直下の地形がGPUに届くことを確認する。
    scene.m_webDebugFlight = true;
    scene.m_webDebugFlightEye = {camera.x, camera.y, camera.z};
    scene.m_player.pos = {farLanding.x, farLanding.z};
    scene.m_player.feetWorldY = farLanding.y;
    const auto fog = scene.BuildSceneLight().atmosphereOriginStart;
#endif
    GetContext()->Begin(query);
    scene.DrawWebTerrainMeshes(view, projection);
    GetContext()->End(query);
#if defined(_DEBUG)
    scene.m_player = feet;
    scene.m_webDebugFlight = false;
    if (WebDistance({fog.x, fog.y, fog.z}, {camera.x, camera.y, camera.z}) > 0.01f)
    {
        query->Release();
        error = "Web terrain fog did not follow the flight camera";
        return false;
    }
#endif
    scene.DrawDebugPlayerTuning();
    scene.DrawPlayerPositionDebug();
    ImGui::Render();
    // samples は samplesを保持し、条件を満たすか判定するために使う。
    UINT64 samples = 0;
    // queryResult は query 結果を保持し、条件を満たすか判定するために使う。
    HRESULT queryResult;
    // 条件 (queryResult == S_FALSE) を満たす間繰り返す。各回で query 結果を更新する。
    do { queryResult = GetContext()->GetData(query, &samples, sizeof(samples), 0); }
    while (queryResult == S_FALSE);
    query->Release();

    // queryDescription.Queryを更新する。
    queryDescription.Query = D3D11_QUERY_PIPELINE_STATISTICS;
    // offscreenQuery は offscreenQueryを保持し、条件を満たすか判定するために使う。
    ID3D11Query* offscreenQuery = nullptr;

    if (FAILED(GetDevice()->CreateQuery(&queryDescription, &offscreenQuery)))
    {
        error = "Could not create the offscreen terrain statistics query";
        return false;
    }

    // awayView は away ビューを保持し、XMStoreFloat4x4 に渡すときに使う。
    DirectX::XMFLOAT4X4 awayView;
    DirectX::XMStoreFloat4x4(&awayView, DirectX::XMMatrixTranspose(DirectX::XMMatrixLookToLH(
        DirectX::XMVectorSet(feet.pos.x, 1000.0f, feet.pos.y, 1.0f),
        DirectX::XMVectorSet(0, 1, 0, 0), DirectX::XMVectorSet(0, 0, 1, 0))));
    GetContext()->Begin(offscreenQuery);
    scene.DrawWebTerrainMeshes(awayView, projection);
    GetContext()->End(offscreenQuery);
    // offscreen は offscreenを保持し、条件を満たすか判定するために使う。
    D3D11_QUERY_DATA_PIPELINE_STATISTICS offscreen{};
    // 条件 (queryResult == S_FALSE) を満たす間繰り返す。各回で query 結果を更新する。
    do { queryResult = GetContext()->GetData(offscreenQuery, &offscreen, sizeof(offscreen), 0); }
    while (queryResult == S_FALSE);
    offscreenQuery->Release();

    if (FAILED(queryResult) || offscreen.IAVertices != 0)
    {
        error = "An offscreen terrain chunk was submitted to the GPU";
        return false;
    }

    // sample 床 色を用意する。
    // sampleFloorColor は sample 床 色を保持し、条件を満たすか判定するために使う。
    const auto sampleFloorColor = [&](float x, float z, float maximumY, std::array<int, 3>& color) -> bool
    {
        if (!finishStreaming()) return false;
        // y は Y座標を保持し、条件を満たすか判定するために使う。
        float y;

        if (!scene.m_webTerrainCollision.FindFloor(x, z, maximumY, y))
        {
            error = "Color test point has no supporting floor";
            return false;
        }

        BeginDrawDirectX();
        // eye は eyeを保持し、DrawFieldSky3D に渡すときに使う。
        const DirectX::XMFLOAT3 eye{x, y + 1.0f, z};
        DirectX::XMStoreFloat4x4(&view, DirectX::XMMatrixTranspose(DirectX::XMMatrixLookAtLH(
            DirectX::XMVectorSet(x, y + 1.0f, z, 1), DirectX::XMVectorSet(x, y, z, 1),
            DirectX::XMVectorSet(0, 0, 1, 0))));
        scene.DrawFieldSky3D(view, projection, eye);
        scene.DrawWebTerrainMeshes(view, projection);
        ImGui::Render();
        // backBuffer は back バッファを保持し、GetBuffer に渡すときに使う。
        ID3D11Texture2D* backBuffer = nullptr;

        if (FAILED(GetSwapChain()->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&backBuffer))))
        {
            error = "Could not read the terrain render target";
            return false;
        }

        // description は descriptionを保持し、GetDesc に渡すときに使う。
        D3D11_TEXTURE2D_DESC description;
        backBuffer->GetDesc(&description);
        // centerX は 中心 X座標を保持し、関連する処理で状態や値を参照するために使う。 centerY は 中心 Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const UINT centerX = description.Width / 2, centerY = description.Height / 2;
        description.Width = description.Height = 1;
        description.Usage = D3D11_USAGE_STAGING;
        description.BindFlags = 0;
        description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        description.MiscFlags = 0;
        // pixel は pixelを保持し、CreateTexture2D に渡すときに使う。
        ID3D11Texture2D* pixel = nullptr;
        // created は CreateTexture2D から取得した created。後続処理を続けられるか判定するために使う。
        const HRESULT created = GetDevice()->CreateTexture2D(&description, nullptr, &pixel);

        if (FAILED(created))
        {
            backBuffer->Release();
            error = "Could not create the terrain color test buffer";
            return false;
        }

        // region は regionを保持し、CopySubresourceRegion に渡すときに使う。
        const D3D11_BOX region{centerX, centerY, 0, centerX + 1, centerY + 1, 1};
        GetContext()->CopySubresourceRegion(pixel, 0, 0, 0, 0, backBuffer, 0, &region);
        backBuffer->Release();
        // mapped は mappedを保持し、Map に渡すときに使う。
        D3D11_MAPPED_SUBRESOURCE mapped;
        // read は Map から取得した read。後続処理を続けられるか判定するために使う。
        const HRESULT read = GetContext()->Map(pixel, 0, D3D11_MAP_READ, 0, &mapped);

        if (FAILED(read))
        {
            pixel->Release();
            error = "Could not map the terrain color test buffer";
            return false;
        }

        const auto rgb = static_cast<const unsigned char*>(mapped.pData);
        const int red = rgb[0], green = rgb[1], blue = rgb[2];
        GetContext()->Unmap(pixel, 0);
        pixel->Release();
        color = {red, green, blue};
        return true;
    };
    // verifyFloorColor は verify 床 色を保持し、条件を満たすか判定するために使う。
    const auto verifyFloorColor = [&](float x, float z, float maximumY) {
        // color は 色を保持し、条件を満たすか判定するために使う。
        std::array<int, 3> color{};

        if (!sampleFloorColor(x, z, maximumY, color)) return false;
        // brightness は brightnessを保持し、条件を満たすか判定するために使う。
        const int brightness = *std::max_element(color.begin(), color.end());

        if (brightness >= 24) return true;
        error = "Terrain floor is too dark at " + std::to_string(x) + "," + std::to_string(z) +
            ": brightness=" + std::to_string(brightness);
        return false;
    };

    // {Vec2{0,0}, Vec2{1,0}, Vec2{-1,0}, Vec2{0,1}, Vec2{0,-1}}の要素数分を順に処理する。
    for (const Vec2 offset : {Vec2{0,0}, Vec2{1,0}, Vec2{-1,0}, Vec2{0,1}, Vec2{0,-1}})
        if (!verifyFloorColor(feet.pos.x + offset.x, feet.pos.y + offset.y, feet.feetWorldY + 0.45f)) return false;

    // fogColors[4]を用意する。
    // fogColors は fogColorsを保持し、条件を満たすか判定するために使う。
    std::array<int, 3> fogColors[4]{};
    // distances は distancesを保持し、_countof に渡すときに使う。
    const float distances[] = {0.0f, 0.82f, 0.98f, 1.02f};

    // distancesの要素数分を順に処理する。各回で scene.m_player.pos.xを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t i = 0; i < _countof(distances); ++i)
    {
        scene.m_player.pos.x = feet.pos.x + scene.m_webTerrainRange * distances[i];

        if (!sampleFloorColor(feet.pos.x, feet.pos.y, feet.feetWorldY + 0.45f, fogColors[i])) return false;
    }

    scene.m_player = feet;
    const auto differenceFromBackground = [&](std::size_t i) {
        // difference は differenceを保持し、処理結果として呼び出し元へ返す。
        int difference = 0;

        // fogColors[i]の要素数分を順に処理する。各回で differenceを更新する。
        // channel は channelを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t channel = 0; channel < fogColors[i].size(); ++channel)
            difference += std::abs(fogColors[i][channel] - fogColors[3][channel]);
        return difference;
    };

    if (!(differenceFromBackground(0) > differenceFromBackground(1) &&
        differenceFromBackground(1) > differenceFromBackground(2) &&
        differenceFromBackground(2) <= 6 && fogColors[3][2] >= 200 &&
        fogColors[3][2] > fogColors[3][1] && fogColors[3][1] > fogColors[3][0]))
    {
        error = "Web terrain fog did not fade into the frame background";
        return false;
    }

    // defaultRange は 既定 範囲を保持し、関連する処理で状態や値を参照するために使う。
    const float defaultRange = scene.m_webTerrainRange;
    scene.m_player.pos.x = feet.pos.x + 330.0f;
    scene.m_webTerrainRange = 45.0f;
    // shortRangeColor は short 範囲 色を保持し、条件を満たすか判定するために使う。 longRangeColor は long 範囲 色を保持し、条件を満たすか判定するために使う。
    std::array<int, 3> shortRangeColor{}, longRangeColor{};

    if (!sampleFloorColor(feet.pos.x, feet.pos.y, feet.feetWorldY + 0.45f, shortRangeColor)) return false;
    // outsideShortRange は outside Short 範囲のフラグ。条件分岐の切り替えに使う。
    const bool outsideShortRange = !scene.IsInWebTerrainRange(feet.pos.x, feet.feetWorldY, feet.pos.y);
    scene.m_webTerrainRange = 550.0f;

    if (!sampleFloorColor(feet.pos.x, feet.pos.y, feet.feetWorldY + 0.45f, longRangeColor)) return false;
    // insideLongRange は inside Long 範囲のフラグ。条件分岐の切り替えに使う。
    const bool insideLongRange = scene.IsInWebTerrainRange(feet.pos.x, feet.feetWorldY, feet.pos.y);
    scene.m_webTerrainRange = defaultRange;
    scene.m_player = feet;

    if (!outsideShortRange || !insideLongRange || shortRangeColor != fogColors[3] || longRangeColor != fogColors[0])
    {
        error = "Changing Web terrain range did not update rendering and range checks";
        return false;
    }

    // 初回フレームのウィンドウ配置計算を終えてからUIの描画データを検証する。
    BeginDrawDirectX();
    scene.DrawDebugPlayerTuning();
    scene.DrawPlayerPositionDebug();
    ImGui::Render();

    if (FAILED(queryResult) || samples == 0 || ImGui::GetDrawData()->TotalVtxCount == 0)
    {
        error = "Terrain rendering check failed: samples=" + std::to_string(samples) +
            ", UI vertices=" + std::to_string(ImGui::GetDrawData()->TotalVtxCount) +
            ", HRESULT=" + std::to_string(queryResult);
        return false;
    }

    // startPlayer は 開始 プレイヤーを保持し、条件を満たすか判定するために使う。
    const PlayerState startPlayer = scene.m_player;
    // routeFile は 経路 ファイルを保持し、条件を満たすか判定するために使う。
    std::ifstream routeFile("Assets/Models/WebTerrain/UpperLayers/upper-layers-route.txt");
    // forest は forestを保持し、条件を満たすか判定するために使う。 waypoint は waypointを保持し、条件を満たすか判定するために使う。
    NarakuTerrain::Point forest, waypoint;

    // 条件 (routeFile >> waypoint.x >> waypoint.y >> waypoint.z) を満たす間繰り返す。各回で forestを更新する。
    while (routeFile >> waypoint.x >> waypoint.y >> waypoint.z) forest = waypoint;
    scene.m_player.pos = {forest.x, forest.z};
    scene.m_player.feetWorldY = forest.y;
    scene.m_mode = Mode::Explore;

    if (scene.GetCurrentDepth() != 2 || scene.TryOpenReturnConfirmation())
    {
        error = "Second-layer classification or return-location check failed";
        return false;
    }

    if (!verifyFloorColor(forest.x, forest.z, forest.y + 0.1f)) return false;
    scene.m_player = startPlayer;
    // verifyAscent は verifyAscentを保持し、条件を満たすか判定するために使う。
    const auto verifyAscent = [&]() {
        scene.m_player.upperLoad = 6.0f;
        scene.m_upperLoadAscentRemainder = 0.75f;
        scene.m_upperLoadVisionTimer = 1.0f;
        scene.m_player.previousWorldY = scene.m_player.feetWorldY - 1.2f;
        scene.UpdateUpperLoad(1.0f / 60);

        if (scene.m_player.upperLoad != 0.0f || scene.m_upperLoadAscentRemainder != 0.0f ||
            scene.m_upperLoadVisionTimer != 0.0f)
            return false;
        scene.m_player.feetWorldY = kWebSurfaceMinimumY - 0.25f;
        scene.m_player.previousWorldY = scene.m_player.feetWorldY - 1.2f;
        scene.UpdateUpperLoad(1.0f / 60);
        // caveHasLoad は caveHasLoadのフラグ。判定結果として呼び出し元に返す。
        const bool caveHasLoad = scene.GetCurrentDepth() == 1 && scene.m_player.upperLoad == 1.0f;
        scene.m_upperLoadAscentRemainder = 0.0f;
        scene.m_player = startPlayer;
        return caveHasLoad;
    };

    if (!verifyAscent())
    {
        error = "Ascent load did not distinguish the surface from the first layer";
        return false;
    }

    // verifyObjects は verifyObjectsを保持し、条件を満たすか判定するために使う。
    const auto verifyObjects = [&]() {
        // enemies は 敵一覧を保持し、条件を満たすか判定するために使う。 mining は miningを保持し、条件を満たすか判定するために使う。 models は modelsを保持し、条件を満たすか判定するために使う。 facilities は facilitiesを保持し、条件を満たすか判定するために使う。
        std::size_t enemies = 0, mining = 0, models = 0, facilities = 0;

        // {"UpperLayers", "Layer3", "Layer4", "Layer5"}の要素数分を順に処理する。
        for (const char* region : {"UpperLayers", "Layer3", "Layer4", "Layer5"})
        {
            // data は データを保持し、条件を満たすか判定するために使う。
            std::ifstream data(std::string("Assets/Models/WebTerrain/") + region + "/objects.txt");
            // line は lineを保持し、条件を満たすか判定するために使う。
            std::string line;

            // 条件 (std::getline(data, line)) を満たす間繰り返す。
            while (std::getline(data, line))
            {
                if (line.compare(0, 6, "enemy ") == 0) ++enemies;
                if (line.compare(0, 7, "mining ") == 0) ++mining;
                if (line.compare(0, 6, "model ") == 0) ++models;
                if (line.compare(0, 9, "facility ") == 0) ++facilities;
            }
        }

        if (scene.m_enemies.size() != enemies || scene.m_miningPoints.size() != mining ||
            scene.m_runtimeMap.environmentObjects.size() != models || scene.m_webTerrainFacilities.size() != facilities)
        {
            error = "Unexpected number of loaded Web terrain objects";
            return false;
        }

        // scene.m_enemiesの要素数分を順に処理する。各回で 敵 On 地形を移動する。errorを更新する。
        for (auto enemy : scene.m_enemies)
        {
            scene.MoveEnemyOnTerrain(enemy,enemy.pos,1.0f/60.0f);

            if (!HasWebCheckpointFooting(scene.m_webTerrainCollision,{enemy.pos.x,enemy.feetWorldY,enemy.pos.y}))
            {
                error="Enemy seed did not land on the Web terrain";
                return false;
            }
        }

        // player は プレイヤーを保持し、関連する処理で状態や値を参照するために使う。
        const auto player = scene.m_player;
        // mode は モードを保持し、条件を満たすか判定するために使う。
        const auto mode = scene.m_mode;

        // scene.m_webTerrainFacilitiesの要素数分を順に処理する。各回で scene.m_player.posを更新する。scene.m_player.feetWorldYを更新する。
        for (const auto& facility : scene.m_webTerrainFacilities)
        {
            const auto& entrance = facility.entrance;
            scene.m_player.pos = {entrance.x, entrance.z};
            scene.m_player.feetWorldY = entrance.y;
            scene.TryInteract();

            if (scene.m_mode != facility.mode ||
                !HasWebCheckpointFooting(scene.m_webTerrainCollision, entrance))
            {
                error = "Could not enter the Web terrain surface facility";
                return false;
            }

            scene.m_mode = mode;
            scene.m_player = player;
        }

        // scene.m_miningPointsの要素数分を順に処理する。各回で scene.m_player.posを更新する。scene.m_player.feetWorldYを更新する。
        // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t index = 0; index < scene.m_miningPoints.size(); ++index)
        {
            auto& point = scene.m_miningPoints[index];
            scene.m_player.pos = point.pos;
            scene.m_player.feetWorldY = point.webFloorY;
            scene.TryInteract();

            if (scene.m_miningIndex != static_cast<int>(index))
            {
                error = "Could not start mining at exported point " + std::to_string(index + 1);
                return false;
            }

            // depth は 深度を保持し、配列や一覧の参照位置を指定する。
            const int depth = scene.GetCurrentDepth();
            scene.UpdateMining(scene.m_miningTimer);
            // expectedGrades は 期待 Gradesを保持し、to_string に渡すときに使う。
            const int expectedGrades[] = { 4, 4, 3, 2, 1 };
            // expectedValues は 期待 Valuesを保持し、条件を満たすか判定するために使う。
            const int expectedValues[] = { 5, 15, 30, 60, 90 };
            // expectedName は 期待 名前を保持し、条件を満たすか判定するために使う。
            const std::string expectedName = std::to_string(expectedGrades[depth - 1]) + u8"級旧器・" + point.relicName;

            if (scene.m_mode != Mode::RelicPrompt || scene.m_pendingRelic.name != expectedName ||
                scene.m_pendingRelic.value != expectedValues[depth - 1])
            {
                error = "Unexpected mined relic at depth " + std::to_string(depth);
                return false;
            }

            scene.m_player = player;
            scene.m_mode = mode;
        }

        return true;
    };

    if (!verifyObjects()) return false;
    error.clear();
    // light は BuildSceneLight から取得した 光。fabs に渡すときに使う。
    const auto light = scene.BuildSceneLight();

    if (std::fabs(light.directionalColor.x - kWebTerrainTrialLightIntensity) > 0.001f ||
        scene.CalculateSceneLightColor(scene.m_player.pos, 0, scene.m_player.feetWorldY).x <
            kWebTerrainTrialLightIntensity)
    {
        error = "Web terrain brightness override failed";
        return false;
    }

    scene.m_portableLights.clear();
    scene.m_portableLightOn = false;
    scene.TogglePortableLight();
    scene.UpdatePortableLight(86400.0f);

    if (!scene.m_portableLightOn || !scene.IsPortableLightAvailable() || !scene.m_portableLights.empty())
    {
        error = "Unlimited trial light failed without a carried light";
        return false;
    }

    scene.TogglePortableLight();

    if (scene.m_portableLightOn)
    {
        error = "Unlimited trial light could not be switched off";
        return false;
    }

    // 重量超過でジャンプを止め、連打で別の重量通知に置き換わらないことを確認する。
    const int previousFood = scene.m_foodCount;
    const auto previousPlayer = scene.m_player;
    scene.m_foodCount += static_cast<int>(std::ceil(scene.GetMaxWeight()));
    scene.m_player.grounded = true;
    scene.m_player.onRope = false;
    scene.m_player.landingRecoveryTimer = 0.0f;
    scene.TryStartJump();
    const bool jumpBlocked = scene.m_player.grounded &&
        scene.m_centerNotification == u8"重量超過でジャンプできません。" &&
        scene.m_weightWarningTimer > 0.0f;
    scene.ShowWeightActionBlocked(u8"重量超過でステップできません。");

    if (!jumpBlocked || scene.m_centerNotification != u8"重量超過でジャンプできません。")
    {
        error = "Weight action feedback or repeat suppression failed";
        return false;
    }

    scene.m_foodCount = previousFood;
    scene.m_player = previousPlayer;
    scene.m_weightWarningTimer = 0.0f;

    // 各固定ロープを上下に移動して反対側の足場へ着地することを確認する。
    const auto testRope = [&](int start, int end, float input) {
        const auto& source = scene.m_webTerrainLandings[start];
        scene.m_player.pos = {source.x, source.z};
        scene.m_player.feetWorldY = source.y;
        scene.m_player.grounded = true;
        // 実際に乗れる固定ロープだけを案内し、着地硬直中は案内を隠す。
        DirectX::XMFLOAT3 marker{};
        scene.m_player.landingRecoveryTimer = 0.1f;
        const auto blocked = scene.FindRopeGrabTarget(marker);
        scene.m_player.landingRecoveryTimer = 0.0f;

        if (blocked != RopeGrabKind::None ||
            scene.FindRopeGrabTarget(marker) != RopeGrabKind::Web ||
            !scene.TryUseWebTerrainRope()) return false;
        if (scene.FindRopeGrabTarget(marker) != RopeGrabKind::None) return false;
        // input は 入力を保持し、MoveOnWebTerrainRope に渡すときに使う。
        // 継続条件 frame < 3600 && scene.m_player.onRope を満たす間繰り返す。各回で On Web 地形 ロープを移動する。
        for (int frame = 0; frame < 3600 && scene.m_player.onRope; ++frame)
            scene.MoveOnWebTerrainRope(input, 1.0f / 60.0f);
        // target は 対象を保持し、処理結果として呼び出し元へ返す。
        const auto target = scene.m_webTerrainLandings[end];
        return scene.m_player.grounded && !scene.m_player.onRope &&
            WebDistance(target, {scene.m_player.pos.x, scene.m_player.feetWorldY, scene.m_player.pos.y}) < 0.01f &&
            HasWebCheckpointFooting(scene.m_webTerrainCollision, target);
    };
    // scene.m_webTerrainRopesの要素数分を順に処理する。各回で errorを更新する。
    const auto& campRope = scene.m_webTerrainRopes.back();
    const float hpBeforeCamp = scene.m_player.hp;

    if (!testRope(campRope.topLanding, campRope.bottomLanding, -1.0f) ||
        !testRope(campRope.bottomLanding, campRope.topLanding, 1.0f) ||
        scene.m_player.hp != hpBeforeCamp)
    {
        error = "Could not use the Seeker Camp rope in both directions without damage";
        return false;
    }

    for (std::size_t i = 0; i < mainRopeCount; ++i)
    {
        const auto& rope = scene.m_webTerrainRopes[i];

        if (!testRope(rope.topLanding, rope.bottomLanding, -1.0f))
        {
            error = "Could not descend Web terrain rope " + std::to_string(i + 1);
            return false;
        }
    }

    if (scene.GetCurrentDepth() != 5 ||
        scene.IsInWebTerrainRange(startPlayer.pos.x, startPlayer.feetWorldY, startPlayer.pos.y))
    {
        error = "Web terrain route did not reach layer five or activate the range limit";
        return false;
    }

    if (!scene.m_miningPoints.empty())
    {
        auto& farOre = scene.m_miningPoints.front();
        // time は 時間を保持し、条件を満たすか判定するために使う。
        const float time = farOre.respawnTimer;
        scene.UpdateMiningRespawns(1.0f);

        if (farOre.respawnTimer != time)
        {
            error = "An out-of-range mining point updated its timer";
            return false;
        }
    }

    // 継続条件 i > 0 を満たす間繰り返す。各回で errorを更新する。
    for (std::size_t i = mainRopeCount; i > 0; --i)
    {
        const auto& rope = scene.m_webTerrainRopes[i - 1];

        if (!testRope(rope.bottomLanding, rope.topLanding, 1.0f))
        {
            error = "Could not ascend Web terrain rope " + std::to_string(i);
            return false;
        }
    }

    if (scene.GetCurrentDepth() != 2 || !scene.SaveProgress())
    {
        error = "Web terrain round trip did not return to the forest";
        return false;
    }

    // 試作でレベル値が変動しても、能力値・経験値・Q能力に反映されない。
    const float initialHp = scene.GetMaxHp();
    const float initialAttack = scene.GetAttackPower();
    const float initialMental = scene.m_player.mental;
    scene.m_level = 100;
    scene.AwardExp(1000000);
    scene.ActivateMiningSense();
    scene.ActivateUpperLoadWard();
    scene.ApplyDeathPenalty(DeathCause::UpperLoad);
    scene.ApplyAbandonPenalty();

    if (scene.GetMaxHp() != initialHp || scene.GetAttackPower() != initialAttack ||
        scene.m_player.mental != initialMental || scene.m_miningSenseTimer > 0.0f ||
        scene.m_upperLoadWardTimer > 0.0f || scene.m_currentExp != 0 ||
        scene.m_level100OverflowExp != 0 || scene.m_level != 100)
    {
        error = "Web trial still applies level growth, EXP, level penalties or Q abilities";
        return false;
    }

    // 防具を替えると最大HPが増え、同じ深度の消耗と上昇負荷が小さくなる。
    const float initialStaminaCost = scene.GetDepthLevelStaminaConsumptionMultiplier();
    scene.TriggerUpperLoad();
    const float mentalLoss = initialMental - scene.m_player.mental;
    scene.m_player.mental = initialMental;
    scene.m_equippedHeadArmor = ArmorTier::Iron;
    scene.m_equippedBodyArmor = ArmorTier::Iron;
    scene.m_equippedWeapon = WeaponTier::SharpPickaxe;
    scene.TriggerUpperLoad();

    if (scene.GetMaxHp() <= initialHp || scene.GetAttackPower() <= initialAttack ||
        scene.GetDepthLevelStaminaConsumptionMultiplier() >= initialStaminaCost ||
        mentalLoss <= 0.0f || initialMental - scene.m_player.mental >= mentalLoss)
    {
        error = "Web trial equipment did not alter combat stats, depth costs and ascent load";
        return false;
    }

    // 食事は装備に重ねて適用され、実時間だけ経過すると解除される。
    const float equippedAttack = scene.GetAttackPower();
    MealDefinition meal;
    meal.id = MealId::SpicyCurry;
    meal.attack = 0.10f;
    meal.durationDays = 5;

    if (!scene.TryUseMeal(meal) || scene.GetAttackPower() <= equippedAttack)
    {
        error = "Web trial meal buff did not apply over equipment";
        return false;
    }

    scene.UpdateMealBuff(5.0f * 30.0f * 60.0f);

    if (scene.GetAttackPower() != equippedAttack)
    {
        error = "Web trial meal buff did not expire";
        return false;
    }

    // 低レベルのまま受注し、対象深度で受注後に拾った旧器を地上へ届ける。
    scene.m_level = 1;
    scene.m_maxReachedDepth = 3;

    if (!scene.IsQuestDeskUnlocked() || !scene.AcceptPromotionQuest(0))
    {
        error = "Web trial promotion was not available after reaching layer three";
        return false;
    }

    scene.m_inventory.clear();

    for (int count = 0; count < scene.GetPromotionQuestRequiredCash(0); ++count)
    {
        RelicItem relic;
        relic.type = RelicType::CashLow;
        relic.acquisitionOrder = scene.m_nextRelicAcquisitionOrder++;
        scene.m_runRelicAcquisitionDepths[relic.acquisitionOrder] = 3;
        scene.m_inventory.push_back(relic);
    }

    scene.m_webTerrainUnderground = true;
    scene.m_player.feetWorldY = kWebSurfaceMinimumY;
    scene.m_player.grounded = false;
    scene.UpdateUpperLoad(1.0f / 60.0f);

    if (scene.m_promotionQuests[0].status != PromotionQuestStatus::Active)
    {
        error = "Web trial promotion settled before landing on the surface";
        return false;
    }

    scene.m_player.grounded = true;
    scene.UpdateUpperLoad(1.0f / 60.0f);
    scene.ReportPromotionQuest(0);

    if (scene.m_promotionQuests[0].status != PromotionQuestStatus::Claimed ||
        scene.m_adventurerRank != AdventurerRank::Blue ||
        scene.m_inventory.size() != static_cast<std::size_t>(scene.GetPromotionQuestRequiredCash(0)))
    {
        error = "Web trial promotion did not settle or removed the required relics";
        return false;
    }

    using NarakuTerrain::Point;
    using NarakuTerrain::Face;
    // 第四層最後の棚から第五層の岸へ、既設ロープを使わず往復する。
    const auto beforeShoreClimb = scene.m_player;
    float shoreRim = 0.0f;

    if (!scene.m_webTerrainCollision.FindFloor(103.0f, 98.0f, -365.7f, shoreRim))
    {
        error = "Fourth-layer wall route has no starting floor";
        return false;
    }

    scene.m_player.pos = {103.0f, 98.0f};
    scene.m_player.feetWorldY = shoreRim;
    scene.m_player.facing = {-1.0f, 0.0f};
    scene.m_player.stamina = scene.GetMaxStamina();
    scene.m_player.grounded = true;

    if (!scene.TryGrabWebWall())
    {
        error = "Could not grab the wall from the fourth-layer cliff";
        return false;
    }

    for (int frame = 0; frame < 360 && scene.m_webClimbing; ++frame)
        scene.MoveOnWebWall(-1.0f, 1.0f / 60.0f);
    if (!scene.m_player.grounded || scene.m_webClimbing || scene.GetCurrentDepth() != 5 ||
        scene.m_player.hp != beforeShoreClimb.hp || scene.m_player.onRope)
    {
        error = "Could not descend to the fifth-layer shore without falling";
        return false;
    }

    scene.m_player.stamina = scene.GetMaxStamina();

    if (!scene.TryGrabWebWall())
    {
        error = "Could not grab the wall from the fifth-layer shore";
        return false;
    }

    for (int frame = 0; frame < 360 && scene.m_webClimbing; ++frame)
        scene.MoveOnWebWall(1.0f, 1.0f / 60.0f);
    if (!scene.m_player.grounded || scene.m_webClimbing || scene.GetCurrentDepth() != 4 ||
        scene.m_player.hp != beforeShoreClimb.hp || scene.m_player.onRope)
    {
        error = "Could not climb back onto the fourth-layer shelf";
        return false;
    }

    scene.m_player = beforeShoreClimb;
    const auto wallFaces = [](float topX) -> std::vector<Face>
    {
        const Point bottomA{0.0f, 0.0f, -2.0f}, bottomB{0.0f, 0.0f, 2.0f};
        const Point topA{topX, 2.0f, -2.0f}, topB{topX, 2.0f, 2.0f};
        return {{ {bottomA, bottomB, topA} }, { {bottomB, topB, topA} }};
    };
    // 210度の境界を挟む二つの壁と、真上にある天井を照合する。
    NarakuTerrain::ClimbWall grip;
    scene.m_webTerrainCollision.SetFaces(wallFaces(2.0f * 0.577350269f));

    if (!scene.m_webTerrainCollision.FindClimbWall({0.85f, 0.70f, 0.0f}, {-1, 0, 0}, 0.9f, grip))
    {
        error = "Web wall rejected a 30-degree overhang";
        return false;
    }

    scene.m_webTerrainCollision.SetFaces(wallFaces(1.30f));

    if (scene.m_webTerrainCollision.FindClimbWall({0.85f, 0.70f, 0.0f}, {-1, 0, 0}, 0.9f, grip))
    {
        error = "Web wall accepted a steep overhang";
        return false;
    }

    Face ceiling;
    ceiling.points = {{{-2, 1.5f, -2}, {2, 1.5f, -2}, {0, 1.5f, 2}}};
    scene.m_webTerrainCollision.SetFaces({ceiling});

    if (scene.m_webTerrainCollision.CanMoveClimber({}, {0, 0.2f, 0}) ||
        scene.m_webTerrainCollision.FindClimbWall({0.4f, 1.5f, 0}, {-1, 0, 0}, 0.9f, grip))
    {
        error = "Web wall climbed through a ceiling";
        return false;
    }

    // 垂直壁を下から上り、上の床へ乗り移ってから同じ壁を降りる。
    auto faces = wallFaces(0.0f);
    const auto addFloor = [&faces](float left, float right, float y)
    {
        Face floor;
        floor.floor = true;
        floor.points = {{{left, y, -2}, {right, y, -2}, {left, y, 2}}};
        faces.push_back(floor);
        floor.points = {{{right, y, -2}, {right, y, 2}, {left, y, 2}}};
        faces.push_back(floor);
    };
    addFloor(-3.0f, 0.0f, 2.0f);
    addFloor(0.0f, 3.0f, 0.0f);
    scene.m_webTerrainCollision.SetFaces(std::move(faces));
    scene.m_player.pos = {0.4f, 0.0f};
    scene.m_player.feetWorldY = 0.0f;
    scene.m_player.facing = {-1, 0};
    scene.m_player.stamina = scene.GetMaxStamina();
    const float beforeClimb = scene.m_player.stamina;

    if (!scene.TryGrabWebWall())
    {
        error = "Web wall could not be grabbed from the bottom";
        return false;
    }

    for (int frame = 0; frame < 90 && scene.m_webClimbing; ++frame)
        scene.MoveOnWebWall(1.0f, 1.0f / 60.0f);
    if (!scene.m_player.grounded || scene.m_webClimbing || scene.m_player.feetWorldY != 2.0f ||
        scene.m_player.stamina >= beforeClimb)
    {
        error = "Web wall did not climb onto the upper floor and spend stamina";
        return false;
    }

    scene.m_player.facing = {1, 0};
    const float beforeDescent = scene.m_player.stamina;

    if (!scene.TryGrabWebWall())
    {
        error = "Web wall could not be grabbed from the ledge";
        return false;
    }

    for (int frame = 0; frame < 90 && scene.m_webClimbing; ++frame)
        scene.MoveOnWebWall(-1.0f, 1.0f / 60.0f);
    if (!scene.m_player.grounded || scene.m_webClimbing || scene.m_player.feetWorldY != 0.0f ||
        scene.m_player.stamina >= beforeDescent)
    {
        error = "Web wall did not descend onto the lower floor and spend stamina";
        return false;
    }

    if (!scene.TryGrabWebWall())
    {
        error = "Web wall could not be re-grabbed";
        return false;
    }

    scene.m_player.stamina = 0.0f;
    scene.UpdateStaminaRecovery(1.0f);
    scene.MoveOnWebWall(1.0f, 1.0f / 60.0f);

    if (scene.m_webClimbing || scene.m_player.stamina != 0.0f)
    {
        error = "Web wall did not release the exhausted player";
        return false;
    }

    return true;
}

// 描画と衝突の地形データを開き本編セーブと分けた試作の開始地点を設定する。
bool SceneNaraku::StartWebTerrainTrial()
{
    BeginWebTerrainTrial();
    LoadInitialVisuals();
    LoadInitialModels();
    InitializeProgressAndWorld(false, true);

    for (;;)
    {
        // status は AdvanceWebTerrainTrial から取得した status。処理結果として呼び出し元に返す。
        const auto status = AdvanceWebTerrainTrial();

        if (status != WebTerrainLoadStatus::Pending) return status == WebTerrainLoadStatus::Ready;
        Sleep(1);
    }
}

void SceneNaraku::BeginWebTerrainTrial()
{
    m_webTerrainLoadStarted = std::chrono::steady_clock::now();
    m_webTerrainStartup = std::async(std::launch::async, &SceneNaraku::LoadWebTerrainStartup);
}

// 別スレッドで準備した衝突データと描画索引を受け取る。
// 最初の準備が終わった後は描画データの読み込みを進め、描画できる状態になった時点で読み込み時間を記録する。
SceneNaraku::WebTerrainLoadStatus SceneNaraku::AdvanceWebTerrainTrial()
{
    if (!m_webTerrainTrial)
    {
        if (m_webTerrainStartup.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return WebTerrainLoadStatus::Pending;
        // data は get から取得した データ。後続処理を続けられるか判定するために使う。
        auto data = m_webTerrainStartup.get();

        if (!data || !InitializeWebTerrainTrial(std::move(*data))) return WebTerrainLoadStatus::Failed;
    }

    // status は UpdateWebTerrainStreaming から取得した status。処理結果として呼び出し元に返す。
    const auto status = UpdateWebTerrainStreaming();

    if (status == WebTerrainLoadStatus::Ready)
        m_webTerrainLoadMs = std::chrono::duration<float, std::milli>(
            std::chrono::steady_clock::now() - m_webTerrainLoadStarted).count();
    return status;
}

std::unique_ptr<SceneNaraku::WebTerrainStartup> SceneNaraku::LoadWebTerrainStartup()
{
    // data は データを保持し、処理結果として呼び出し元へ返す。
    auto data = std::make_unique<WebTerrainStartup>();
    // faces は 面一覧を保持し、insert に渡すときに使う。
    std::vector<NarakuTerrain::Face> faces;

    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t i = 0; i < _countof(kWebTerrainRegions); ++i)
    {
        // base は baseを保持し、条件を満たすか判定するために使う。
        const std::string base = WebTerrainFolder(i) + kWebTerrainRegions[i].second;
        // error は エラーを保持し、条件を満たすか判定するために使う。
        std::string error;
        auto& collision = data->regionalCollision[i];

        if (!collision.Load((base + "-collision.gltf").c_str(), error) ||
            !ReadWebTerrainChunkIndex(base, data->meshes))
            return nullptr;
        faces.insert(faces.end(), collision.Faces().begin(), collision.Faces().end());
    }

    for (const auto& face : faces)
    {
        data->minimumY = std::min(data->minimumY, face.low - 10.0f);

        for (const auto& point : face.points)
            data->worldHalfSize = std::max(data->worldHalfSize,
                std::max(std::fabs(point.x), std::fabs(point.z)) + 1.0f);
    }

    data->collision.SetFaces(std::move(faces));
    return data;
}

bool SceneNaraku::InitializeWebTerrainTrial(WebTerrainStartup data)
{
    // enemies は 敵一覧を保持し、条件を満たすか判定するために使う。
    std::vector<EnemyState> enemies;
    // mining は miningを保持し、条件を満たすか判定するために使う。
    std::vector<MiningPoint> mining;
    // models は modelsを保持し、条件を満たすか判定するために使う。
    std::vector<NarakuMap::EnvironmentObject> models;
    // facilities は facilitiesを保持し、条件を満たすか判定するために使う。
    std::vector<WebTerrainFacility> facilities;

    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t i = 0; i < _countof(kWebTerrainRegions); ++i)
    {
        if (!ReadWebTerrainObjects(WebTerrainFolder(i), data.regionalCollision[i],
                i == 0 ? 1 : static_cast<int>(i) + 2, enemies, mining, models, facilities))
            return false;
    }

    m_webTerrainCollision = std::move(data.collision);
    m_webTerrainMeshes = std::move(data.meshes);

    if (!LoadWebTerrainRopes()) return false;
    // routeFile は 経路 ファイルを保持し、条件を満たすか判定するために使う。
    std::ifstream routeFile("Assets/Models/WebTerrain/UpperLayers/upper-layers-route.txt");
    // route は 経路を保持し、条件を満たすか判定するために使う。
    std::vector<NarakuTerrain::Point> route;
    // waypoint は waypointを保持し、条件を満たすか判定するために使う。
    NarakuTerrain::Point waypoint;

    // 条件 (routeFile >> waypoint.x >> waypoint.y >> waypoint.z) を満たす間繰り返す。各回で push_backを処理する。
    while (routeFile >> waypoint.x >> waypoint.y >> waypoint.z)
        route.push_back(waypoint);
    if (route.size() < 2) return false;
    // start は front から取得した 開始。後続処理を続けられるか判定するために使う。
    const auto start = route.front();
    // forest は back から取得した forest。後続の計算や参照に使う。
    const auto forest = route.back();
    m_progressReady = false;
    m_webTerrainTrial = true;
    ResetDiveRuntimeState(m_money);
    m_webTerrainUnderground = false;
    m_webTerrainReturnY = start.y;
    m_webTerrainBoundaryY = forest.y;
    m_player.feetWorldY = start.y;
    m_mode = Mode::Explore;
    m_runtimeMap = {};
    // metadata は metadataを作業値として保持し、処理中に更新する。
    NarakuMap::TerrainLayer metadata;
    metadata.id = 0;
    metadata.gridWidth = metadata.gridHeight = 2;
    metadata.cellSize = 2.0f;
    metadata.center = {start.x, start.z};
    metadata.heights.assign(4, 0);
    metadata.vertexEnabled.assign(4, 1);
    metadata.cellAttributeFlags.assign(1, NarakuMap::CellAttributeRemoved);
    m_runtimeMap.terrainLayers.push_back(metadata);
    m_runtimeMap.playerStartPoint = { {start.x, start.z}, 0 };
    m_runtimeMap.returnPoint = m_runtimeMap.playerStartPoint;
    BuildCurrentAreaRuntime(true);
    m_enemies = std::move(enemies);
    m_miningPoints = std::move(mining);
    if (m_webCampaign)
    {
        m_webEnemySpawns = m_enemies;
        m_webMiningSpawns = m_miningPoints;
    }
    m_webTerrainFacilities = std::move(facilities);
    m_runtimeMap.environmentObjects = std::move(models);
    m_startPoint = m_returnPoint = {start.x, start.z};
    m_startDepth = m_returnDepth = m_player.depth = 0;
    m_player.pos = m_startPoint;
    m_player.floorLayerId = 0;
    // floor は 床を保持し、条件を満たすか判定するために使う。
    float floor = 0;

    if (!m_webTerrainCollision.FindFloor(m_startPoint.x, m_startPoint.y, start.y + 0.1f, floor)) return false;
    m_player.feetWorldY = m_player.previousWorldY = m_player.peakFeetWorldY = floor;
    m_player.grounded = true;
    m_player.verticalSpeed = 0;
    m_player.facing = Normalize(Sub({route[1].x, route[1].z}, m_startPoint));
    m_webGateFacing = m_player.facing;
    RebuildEnemyBillboardBatch();
    m_ropePoints.clear();
    m_layerGates.clear();
    m_cameraYaw = std::atan2(-m_player.facing.x, -m_player.facing.y);
    m_cameraDistance = 7.0f;
    m_webTerrainMinimumY = data.minimumY;
    m_worldHalfSize = std::max(m_worldHalfSize, data.worldHalfSize);
    ShowCenterNotification(u8"下り道から森へ。固定ロープを使うと第五層まで往復できます。");
    return true;
}

void SceneNaraku::EndWebCampaignDive()
{
    m_webDiveActive = false;
    m_miningIndex = m_pendingRelicMiningIndex = -1;
    m_groundRelics.clear();
    m_groundFoods.clear();
    for (auto& point : m_miningPoints) point.outputPending = false;
}

bool SceneNaraku::VerifyWebCampaign(bool resume, std::string& error)
{
    // 検証は実プレイヤーのセーブから分けた作業フォルダでだけ実行する。
    const auto require = [&](bool result, const char* message)
    {
        if (!result) error = message;
        return result;
    };
    if (!require(std::ifstream("Assets/Temp/verify_web_campaign").good(),
        "Campaign verification requires an isolated working directory")) return false;

    auto& session = NarakuGameSession::Instance();
    if (!require(session.HasSave() == resume, "Start/Continue save availability is incorrect")) return false;
    session.BeginLoading(resume);
    NarakuGameSession::LoadingResult result;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    do
    {
        result = session.AdvanceLoading();
        if (result == NarakuGameSession::LoadingResult::Pending) Sleep(1);
    } while (result == NarakuGameSession::LoadingResult::Pending &&
        std::chrono::steady_clock::now() < deadline);
    if (!require(result == NarakuGameSession::LoadingResult::Ready, "Campaign loading failed")) return false;

    auto& scene = session.GetRuntime();
    if (!require(scene.m_webCampaign && scene.m_progressReady && scene.IsNearWebReturnGate() &&
        !scene.m_webDiveActive && !scene.m_miningPoints.empty(),
        "Campaign did not open at the surface gate")) return false;
    auto& point = scene.m_miningPoints.front();

    if (!resume)
    {
        scene.TryInteract();
        if (!require(scene.m_mode == Mode::Home, "Gate did not open preparations")) return false;
        scene.StartDive(1);
        if (!require(scene.m_webDiveActive, "Could not launch expedition")) return false;
        scene.m_player.pos = point.pos;
        scene.m_player.feetWorldY = point.webFloorY;
        scene.TryInteract();
        scene.UpdateMining(scene.m_miningDuration + 0.1f);
        if (!require(scene.m_mode == Mode::RelicPrompt && point.mined, "Could not mine a relic")) return false;
        scene.PickUpPendingRelic();
        scene.PlaceWebCampaignAtGate(false);
        if (!require(scene.TryOpenReturnConfirmation(), "Gate did not open return confirmation")) return false;
        scene.FinishReturn();
        if (!require(scene.m_mode == Mode::ReturnResult && !scene.m_webDiveActive &&
            scene.m_storedInventory.size() == 1 && scene.m_storedInventory.front().stabilized &&
            scene.m_money > 0 && session.HasSave(), "Return did not settle the item and reward")) return false;
        scene.EnterSurface(true);
        if (!require(scene.IsNearWebReturnGate(), "Return result did not reopen the surface")) return false;

        // 探窟中に終了しても、この周回の変更が最後の地上チェックポイントへ混ざらない。
        scene.StartDive(1);
        if (!require(scene.m_webDiveActive, "Could not depart after return")) return false;
        scene.m_storedInventory.clear();
        point.mined = false;
        scene.SaveProgress();
        session.Shutdown();
        return true;
    }

    if (!require(scene.m_storedInventory.size() == 1 && scene.m_money > 0 && point.mined &&
        point.extractionCount == 1, "Continue did not restore the surface checkpoint and mined state")) return false;
    scene.StartDive(1);
    if (!require(scene.m_webDiveActive && point.mined, "Redeployment reset mining before the week changed")) return false;
    scene.m_player.pos = point.pos;
    scene.m_player.feetWorldY = point.webFloorY;
    // 敵の配置がない地形でも、更新を遅らせる処理自体を検証できるようにする。
    if (scene.m_enemies.empty())
    {
        auto enemy = scene.CreateEnemy(EnemyType::Charger, scene.GetCurrentDepth(), point.pos);
        enemy.feetWorldY = point.webFloorY;
        scene.m_enemies.push_back(enemy);
        scene.m_webEnemySpawns.push_back(enemy);
    }
    scene.m_enemies.front().alive = false;
    scene.m_enemies.front().respawnTimer = 100.0f;
    scene.m_promotionQuests[0].status = PromotionQuestStatus::FailedThisWeek;
    scene.m_gameWeekSeconds = kGameWeekSeconds - 0.01;
    scene.UpdateWorldClockAndQuests(0.1f);
    if (!require(scene.m_weekResetPending && point.mined && !scene.m_enemies.front().alive &&
        scene.m_promotionQuests[0].status == PromotionQuestStatus::FailedThisWeek,
        "Weekly rollover changed objects or quest availability during the expedition")) return false;

    scene.m_inventory.push_back(scene.CreateRelic(RelicType::CashLow, "campaign-test"));
    scene.AbandonDive();
    if (!require(scene.m_mode == Mode::Home && !scene.m_webDiveActive && scene.m_inventory.empty() &&
        scene.m_storedInventory.size() == 1 && scene.m_weekResetPending,
        "Abandon did not discard cargo and preserve the queued weekly reset")) return false;
    scene.StartDive(1);
    if (!require(scene.m_webDiveActive && !scene.m_weekResetPending && !scene.m_miningPoints.front().mined &&
        scene.m_enemies.front().alive && scene.m_promotionQuests[0].status != PromotionQuestStatus::FailedThisWeek,
        "Redeployment did not apply the queued weekly reset")) return false;
    scene.m_inventory.push_back(scene.CreateRelic(RelicType::CashLow, "campaign-test"));
    scene.StartDeath(u8"検証用の死亡", DeathCause::Fall);
    if (!require(scene.m_mode == Mode::DeathResult && scene.m_deathRecoveryPending && !scene.m_webDiveActive &&
        scene.m_inventory.empty() && scene.IsNearWebReturnGate(),
        "Death did not save the recovery result and return position")) return false;
    scene.ResolveDeathRecovery(false);
    scene.EnterSurface(false);
    if (!require(!scene.m_deathRecoveryPending && scene.m_storedInventory.size() == 1 && scene.IsNearWebReturnGate(),
        "Death recovery decision did not return to the surface")) return false;
    scene.StartDive(1);
    if (!require(scene.m_webDiveActive && scene.m_inventory.empty(), "Could not redeploy after death")) return false;
    session.Shutdown();
    return true;
}

bool SceneNaraku::FinishWebCampaignLoading(bool loadExisting)
{
    // 地形と配置を先に作り、セーブした周回状態を初期配置に重ねる。
    if (loadExisting ? !LoadProgress() : !SaveProgress()) return false;
    m_progressReady = true;
    m_mode = m_deathRecoveryPending ? Mode::DeathResult : Mode::Explore;
    if (m_deathRecoveryPending)
    {
        m_result.reason = m_pendingDeathReason;
        m_result.lostRelics = static_cast<int>(m_pendingDeathRecoveryRelics.size());
    }
    return true;
}

std::string SceneNaraku::WebSpawnKey(const char* kind, Vec2 position, float y)
{
    return std::string("web.") + kind + '.' + std::to_string(position.x) + '.' +
        std::to_string(y) + '.' + std::to_string(position.y);
}

bool SceneNaraku::IsNearWebReturnGate() const
{
    return m_webTerrainTrial && m_player.grounded &&
        IsNear(m_player.pos, m_returnPoint, kReturnRange) &&
        std::fabs(m_player.feetWorldY - m_webTerrainReturnY) <= 1.0f;
}

void SceneNaraku::PlaceWebCampaignAtGate(bool recover)
{
    // 探窟中に変わった移動状態だけを解除し、読み込み済みの地形と配置を再利用する。
    m_player.pos = m_returnPoint;
    m_player.facing = m_webGateFacing;
    float floor = m_webTerrainReturnY;
    m_webTerrainCollision.FindFloor(m_returnPoint.x, m_returnPoint.y, floor + 0.1f, floor);
    m_player.feetWorldY = m_player.previousWorldY = m_player.peakFeetWorldY = floor;
    m_player.grounded = true;
    m_player.onRope = false;
    m_player.verticalSpeed = m_player.airTime = m_player.landingRecoveryTimer = 0.0f;
    m_player.attackTimer = m_player.stepTimer = m_player.knockbackTimer = 0.0f;
    m_webRopeLanding = m_webRopeSpan = -1;
    m_webClimbing = m_webWallMoved = m_webTerrainUnderground = false;
    if (recover)
    {
        m_player.hp = GetMaxHp();
        m_player.mental = GetMaxMental();
        m_player.stamina = GetMaxStamina();
    }
}

void SceneNaraku::ApplyWebCampaignWeek()
{
    if (!m_weekResetPending) return;
    // 地形と固定ロープは再読込せず、配置から敵・採掘地点の初期状態を復元する。
    m_enemies = m_webEnemySpawns;
    m_miningPoints = m_webMiningSpawns;
    m_groundRelics.clear();
    m_groundFoods.clear();
    ResetAvailableQuestsForNewWeek();
    m_weekResetPending = false;
    RebuildEnemyBillboardBatch();
}

bool SceneNaraku::ReadWebTerrainChunkIndex(const std::string& base, std::vector<WebTerrainMesh>& meshes)
{
    // path は パスを保持し、関連する処理で状態や値を参照するために使う。
    const std::string path = base + ".chunks";
    // file は ファイルを保持し、条件を満たすか判定するために使う。
    std::ifstream file(path, std::ios::binary | std::ios::ate);

    if (!file) return false;
    // packedSize は packed サイズを保持し、処理結果として呼び出し元へ返す。
    const auto packedSize = static_cast<std::uint64_t>(file.tellg());
    file.seekg(0);
    // version は versionを保持し、read に渡すときに使う。
    char version[4]{};
    // header は headerを保持し、条件を満たすか判定するために使う。
    std::uint32_t header[3]{};

    if (!file.read(version, sizeof(version)) || std::memcmp(version, "NWT1", 4) != 0 ||
        !file.read(reinterpret_cast<char*>(header), sizeof(header)) || header[0] == 0 || header[0] > 16000 ||
        16ULL + 32ULL * header[0] > packedSize)
        return false;
    // render は renderを保持し、条件を満たすか判定するために使う。
    std::ifstream render(base + ".bin", std::ios::binary | std::ios::ate);

    if (!render || render.tellg() != std::streamoff(header[1])) return false;
    // payload は payloadを保持し、処理結果として呼び出し元へ返す。
    std::uint64_t payload = 16ULL + 32ULL * header[0];

    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::uint32_t i = 0; i < header[0]; ++i)
    {
        // bounds は 境界を保持し、条件を満たすか判定するために使う。
        float bounds[6]{};
        // entry は entryを保持し、条件を満たすか判定するために使う。
        std::uint32_t entry[2]{};

        if (!file.read(reinterpret_cast<char*>(bounds), sizeof(bounds)) ||
            !file.read(reinterpret_cast<char*>(entry), sizeof(entry)) ||
            entry[0] != payload || entry[1] == 0 || entry[1] % 3 != 0)
            return false;
        payload += static_cast<std::uint64_t>(entry[1]) * 28ULL;

        if (payload > packedSize) return false;
        // axis は 軸を現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int axis = 0; axis < 3; ++axis)
            if (!std::isfinite(bounds[axis]) || !std::isfinite(bounds[axis + 3]) || bounds[axis] > bounds[axis + 3])
                return false;
        // mesh は メッシュを作業値として保持し、処理中に更新する。
        WebTerrainMesh mesh;
        mesh.min = {bounds[0], bounds[1], bounds[2]};
        mesh.max = {bounds[3], bounds[4], bounds[5]};
        mesh.source = {path, entry[0], entry[1]};
        meshes.push_back(std::move(mesh));
    }

    return payload == packedSize;
}

std::vector<SceneNaraku::WebTerrainUpload> SceneNaraku::ReadWebTerrainChunks(
    std::vector<std::pair<std::size_t, WebTerrainChunkSource>> pending)
{
    struct PackedVertex
    {
        /// position は 位置を保持し、関連する処理で状態や値を参照するために使う。 normal は 法線を保持し、関連する処理で状態や値を参照するために使う。
        DirectX::XMFLOAT3 position, normal;
        std::uint8_t rgba[4];
    };
    static_assert(sizeof(PackedVertex) == 28, "Packed terrain vertex layout");
    // uploads は uploadsを保持し、処理結果として呼び出し元へ返す。
    std::vector<WebTerrainUpload> uploads;
    // files は filesを保持し、条件を満たすか判定するために使う。
    std::map<std::string, std::ifstream> files;

    for (const auto& request : pending)
    {
        const auto& source = request.second;
        // file は find から取得した ファイル。後続処理を続けられるか判定するために使う。
        auto file = files.find(source.path);

        if (file == files.end()) file = files.emplace(source.path, std::ifstream(source.path, std::ios::binary)).first;
        // packed は packedを保持し、read に渡すときに使う。
        std::vector<PackedVertex> packed(source.count);

        if (!file->second.seekg(source.offset) ||
            !file->second.read(reinterpret_cast<char*>(packed.data()), packed.size() * sizeof(PackedVertex)))
            return {};
        // upload は uploadを作業値として保持し、処理中に更新する。
        WebTerrainUpload upload;
        upload.index = request.first;
        upload.vertices.reserve(packed.size());

        for (const auto& vertex : packed)
            upload.vertices.push_back({vertex.position, vertex.normal, {},
                {vertex.rgba[0] / 255.0f, vertex.rgba[1] / 255.0f, vertex.rgba[2] / 255.0f, vertex.rgba[3] / 255.0f}});
        uploads.push_back(std::move(upload));
    }

    std::reverse(uploads.begin(), uploads.end());
    return uploads;
}

SceneNaraku::WebTerrainLoadStatus SceneNaraku::UpdateWebTerrainStreaming()
{
    if (m_webTerrainStreamFailed) return WebTerrainLoadStatus::Failed;
    // fail は failを保持し、処理結果として呼び出し元へ返す。
    const auto fail = [&]() {
        m_webTerrainStreamFailed = true;
        m_webTerrainWaiting = true;
        return WebTerrainLoadStatus::Failed;
    };
    // distanceSquared は 距離 Squaredを保持し、条件を満たすか判定するために使う。
    const auto origin = GetWebTerrainViewOrigin();
    const auto distanceSquared = [&](const WebTerrainMesh& chunk) {
        const auto outside = [](float position, float low, float high) {
            return std::max(0.0f, std::max(low - position, position - high));
        };
        // x は outside から取得した X座標。処理結果として呼び出し元に返す。
        const float x = outside(origin.x, chunk.min.x, chunk.max.x);
        // y は outside から取得した Y座標。処理結果として呼び出し元に返す。
        const float y = outside(origin.y, chunk.min.y, chunk.max.y);
        // z は outside から取得した Z座標。処理結果として呼び出し元に返す。
        const float z = outside(origin.z, chunk.min.z, chunk.max.z);
        return x * x + y * y + z * z;
    };
    // loadRadius は load 半径を保持し、関連する処理で状態や値を参照するために使う。
    const float loadRadius = m_webTerrainRange + kWebTerrainPrefetch;
    // unloadRadius は unload 半径を保持し、関連する処理で状態や値を参照するために使う。
    const float unloadRadius = loadRadius + kWebTerrainPrefetch;
    // requiredDistance は required 距離を保持し、条件を満たすか判定するために使う。
    const float requiredDistance = m_webTerrainRange * m_webTerrainRange;
    // loadDistance は load 距離を保持し、条件を満たすか判定するために使う。
    const float loadDistance = loadRadius * loadRadius;
    // unloadDistance は unload 距離を保持し、条件を満たすか判定するために使う。
    const float unloadDistance = unloadRadius * unloadRadius;

    if (m_webTerrainReads.valid() &&
        m_webTerrainReads.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
    {
        m_webTerrainUploads = m_webTerrainReads.get();

        if (m_webTerrainUploads.empty()) return fail();
    }

    // uploadDeadline は uploadDeadlineを保持し、条件を満たすか判定するために使う。
    const auto uploadDeadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(2);

    // count は 件数を現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int count = 0; count < 4 && !m_webTerrainUploads.empty(); ++count)
    {
        // upload は uploadを保持し、配列や一覧の参照位置を指定する。
        auto upload = std::move(m_webTerrainUploads.back());
        m_webTerrainUploads.pop_back();
        auto& chunk = m_webTerrainMeshes[upload.index];

        if (distanceSquared(chunk) <= loadDistance)
        {
            // desc は descを保持し、条件を満たすか判定するために使う。
            MeshBuffer::Description desc{};
            desc.pVtx = upload.vertices.data();
            desc.vtxSize = sizeof(WebTerrainVertex);
            desc.vtxCount = static_cast<UINT>(upload.vertices.size());
            desc.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
            desc.keepCpuCopy = false;
            // buffer は バッファを保持し、条件を満たすか判定するために使う。
            auto buffer = std::make_unique<MeshBuffer>();

            if (FAILED(buffer->Create(desc))) return fail();
            chunk.buffer = std::move(buffer);
        }

        if (std::chrono::steady_clock::now() >= uploadDeadline) break;
    }

    // schedule は scheduleのフラグ。条件分岐の切り替えに使う。
    const bool schedule = !m_webTerrainReads.valid() && m_webTerrainUploads.empty();
    // requiredMissing は requiredMissingのフラグ。判定結果として呼び出し元に返す。
    bool requiredMissing = false;
    // released は releasedを保持し、条件を満たすか判定するために使う。
    int released = 0;
    // candidates は candidatesを保持し、条件を満たすか判定するために使う。
    std::vector<std::pair<float, std::size_t>> candidates;

    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t i = 0; i < m_webTerrainMeshes.size(); ++i)
    {
        auto& chunk = m_webTerrainMeshes[i];
        // d は distanceSquared から取得した d。後続処理を続けられるか判定するために使う。
        const float d = distanceSquared(chunk);

        if (chunk.buffer)
        {
            if (d > unloadDistance && released < 4)
            {
                chunk.buffer.reset();
                ++released;
            }

            continue;
        }

        if (d <= requiredDistance) requiredMissing = true;
        if (schedule && d <= loadDistance) candidates.emplace_back(d, i);
    }

    if (!candidates.empty())
    {
        // count は 件数を保持し、partial_sort に渡すときに使う。
        const auto count = std::min<std::size_t>(8, candidates.size());
        std::partial_sort(candidates.begin(), candidates.begin() + count, candidates.end());
        // pending は pendingを保持し、async に渡すときに使う。
        std::vector<std::pair<std::size_t, WebTerrainChunkSource>> pending;

        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < count; ++i)
        {
            // index は インデックスを保持し、配列や一覧の参照位置を指定する。
            const auto index = candidates[i].second;
            pending.emplace_back(index, m_webTerrainMeshes[index].source);
        }

        m_webTerrainReads = std::async(std::launch::async, &SceneNaraku::ReadWebTerrainChunks, std::move(pending));
    }

    m_webTerrainWaiting = requiredMissing;
    return requiredMissing ? WebTerrainLoadStatus::Pending : WebTerrainLoadStatus::Ready;
}

// Web 地形 Ropesを読み込む。
bool SceneNaraku::LoadWebTerrainRopes()
{
    m_webTerrainRopes.clear();
    m_webTerrainLandings.clear();
    m_webRopeLanding = m_webRopeSpan = -1;

    if (!LoadWebTerrainRopeRoute("Assets/Models/WebTerrain/ropes.txt")) return false;
    const auto mainRopeCount = m_webTerrainRopes.size();
    return LoadWebTerrainRopeRoute("Assets/Models/WebTerrain/SeekerCamp/rope.txt") &&
        m_webTerrainRopes.size() == mainRopeCount + 1;
}

bool SceneNaraku::LoadWebTerrainRopeRoute(const char* path)
{
    std::ifstream file(path);
    // tag は tagを保持し、条件を満たすか判定するために使う。
    std::string tag;
    // version は versionを保持し、条件を満たすか判定するために使う。
    int version = 0;

    if (!(file >> tag >> version) || tag != "NARAKU_WEB_ROPES" || version != 1) return false;
    const auto routeStart = m_webTerrainRopes.size();
    // count は 件数を保持し、条件を満たすか判定するために使う。
    std::size_t count = 0;

    // 条件 (file >> count) を満たす間繰り返す。各回で push_backを処理する。
    while (file >> count)
    {
        if (count < 2 || count > 64 || m_webTerrainRopes.size() >= 64) return false;
        // rope は ロープを保持し、条件を満たすか判定するために使う。
        WebTerrainRope rope;

        // iがcount未満の範囲を順に処理する。各回で push_backを処理する。
        for (std::size_t i = 0; i < count; ++i)
        {
            // point は 地点を保持し、条件を満たすか判定するために使う。
            NarakuTerrain::Point point;

            if (!(file >> point.x >> point.y >> point.z) ||
                !std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) return false;
            if ((i == 0 || i + 1 == count) && !SnapWebCheckpoint(m_webTerrainCollision, point)) return false;
            if (!rope.points.empty())
            {
                if (!WebRopeIsClear(m_webTerrainCollision, rope.points.back(), point)) return false;
                // length は WebDistance から取得した 長さ。後続処理を続けられるか判定するために使う。
                const float length = WebDistance(rope.points.back(), point);

                if (length < 0.05f) return false;
                rope.distances.push_back(rope.distances.back() + length);
            }
            else rope.distances.push_back(0.0f);
            rope.points.push_back(point);
        }

        if (m_webTerrainRopes.size() == routeStart) m_webTerrainLandings.push_back(rope.points.front());
        else if (WebDistance(m_webTerrainLandings.back(), rope.points.front()) > 0.01f) return false;
        rope.topLanding = static_cast<int>(m_webTerrainLandings.size()) - 1;
        rope.bottomLanding = static_cast<int>(m_webTerrainLandings.size());
        m_webTerrainLandings.push_back(rope.points.back());
        m_webTerrainRopes.push_back(std::move(rope));
    }

    return file.eof() && m_webTerrainRopes.size() > routeStart;
}

// Web 地形 Objectsを読み取る。
bool SceneNaraku::ReadWebTerrainObjects(const std::string& folder, const NarakuTerrain::Collision& collision,
    int depth, std::vector<EnemyState>& enemies, std::vector<MiningPoint>& mining,
    std::vector<NarakuMap::EnvironmentObject>& models, std::vector<WebTerrainFacility>& facilities) const
{
    // path は パスを保持し、条件を満たすか判定するために使う。
    const auto path=folder+"objects.txt";
    std::ifstream file(path);

    if (!file)
    {
        if (GetFileAttributesA(path.c_str())!=INVALID_FILE_ATTRIBUTES) return false;
        // error は GetLastError から取得した エラー。処理結果として呼び出し元に返す。
        const auto error=GetLastError();
        return error==ERROR_FILE_NOT_FOUND || error==ERROR_PATH_NOT_FOUND;
    }

    // header は headerを保持し、条件を満たすか判定するために使う。
    std::string header;
    // version は versionを保持し、条件を満たすか判定するために使う。
    int version;

    if (!(file>>header>>version) || header!="NARAKU_WEB_OBJECTS" || version!=1) return false;
    // kind は kindを保持し、条件を満たすか判定するために使う。 id は IDを保持し、処理結果として呼び出し元へ返す。
    std::string kind,id;
    // count は 件数を作業値として保持し、処理中に更新する。
    int count=0;

    // 条件 (file>>kind) を満たす間繰り返す。各回で enemy.depthを更新する。enemy.feetWorldYを更新する。
    while(file>>kind)
    {
        // p は pを保持し、条件を満たすか判定するために使う。
        NarakuTerrain::Point p;
        int turn;

        if (++count>300 || !(file>>id>>p.x>>p.y>>p.z>>turn) || turn<0 || turn>3 ||
            !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
            std::fabs(p.x)>1000 || std::fabs(p.y)>1000 || std::fabs(p.z)>1000 ||
            !SnapWebCheckpoint(collision,p)) return false;
        if (kind=="enemy")
        {
            if (id!="territory" && id!="charger") return false;
            // enemy は CreateEnemy から取得した 敵。処理に合わせて更新する。
            auto enemy=CreateEnemy(id=="charger"?EnemyType::Charger:EnemyType::Territory, depth, {p.x,p.z});
            enemy.depth=0;
            enemy.feetWorldY=enemy.peakFeetWorldY=p.y;
            // angle は 角度を保持し、sin に渡すときに使う。
            const float angle=turn*DirectX::XM_PIDIV2;
            enemy.facing={std::sin(angle),std::cos(angle)};
            enemies.push_back(std::move(enemy));
        }
        else if(kind=="mining")
        {
            if(id!="relic_ore")return false;
            // point は 地点を作業値として保持し、処理中に更新する。
            MiningPoint point;
            point.pos={p.x,p.z};
            point.webFloorY=p.y;
            point.discovered=true;
            point.relicName=kRelicNames[mining.size()%8];
            mining.push_back(std::move(point));
        }
        else if (kind == "facility")
        {
            if (depth != 1 || p.y < kWebSurfaceMinimumY) return false;
            // mode は モードを作業値として保持し、処理中に更新する。
            Mode mode;

            if (id == "surface_shop") mode = Mode::GeneralShop;
            else if (id == "surface_armory") mode = Mode::Armory;
            else if (id == "surface_restaurant") mode = Mode::Restaurant;
            else return false;
            facilities.push_back({p, mode});
        }
        else if(kind=="model")
        {
            // resource は find_if から取得した resource。後続処理を続けられるか判定するために使う。
            const auto resource=std::find_if(m_environmentModels.begin(),m_environmentModels.end(),
                [&](const auto& value){return value.id==id && value.model && id!="web_seeker_camp";});
            if(resource==m_environmentModels.end())return false;
            // model は モデルを保持し、処理結果として呼び出し元へ返す。
            NarakuMap::EnvironmentObject model;
            model.modelId=id;
            model.xz={p.x,p.z};
            model.followTerrain=false;
            model.worldY=p.y;
            model.rotationQuarterTurns=turn;
            model.scaleX=resource->defaultScale.x;model.scaleY=resource->defaultScale.y;model.scaleZ=resource->defaultScale.z;
            models.push_back(std::move(model));
        }
        else return false;
    }

    return file.eof();
}

// Labelを処理する。
const char* SceneNaraku::WebTerrainFacility::Label() const
{
    if (mode == Mode::GeneralShop) return u8"商店";
    if (mode == Mode::Armory) return u8"武具屋";
    return u8"レストラン";
}

// Web 地形 地表に該当するか判定する。
bool SceneNaraku::IsWebTerrainSurface(float worldY) const
{
    return m_webTerrainTrial && worldY >= kWebSurfaceMinimumY;
}

// Nearby Web 地形 Facilityを検索する。
const SceneNaraku::WebTerrainFacility* SceneNaraku::FindNearbyWebTerrainFacility() const
{
    if (m_webDiveActive || !IsWebTerrainSurface(m_player.feetWorldY) || !m_player.grounded) return nullptr;
    // nearest は nearestを保持し、処理結果として呼び出し元へ返す。
    const WebTerrainFacility* nearest = nullptr;
    // closestDistance は closest 距離を保持し、条件を満たすか判定するために使う。
    float closestDistance = kWebFacilityRange;

    // web 地形 Facilitiesの要素数分を順に処理する。各回で nearestを更新する。closest 距離を更新する。
    for (const auto& facility : m_webTerrainFacilities)
    {
        if (std::fabs(facility.entrance.y - m_player.feetWorldY) > 1.2f) continue;
        // distance は Distance から取得した 距離。後続処理を続けられるか判定するために使う。
        const float distance = Distance(m_player.pos, {facility.entrance.x, facility.entrance.z});

        if (distance >= closestDistance) continue;
        nearest = &facility;
        closestDistance = distance;
    }

    return nearest;
}

// 敵 On 地形を移動する。
SceneNaraku::Vec2 SceneNaraku::MoveEnemyOnTerrain(EnemyState& enemy, const Vec2& target, float dt)
{
    if (!m_webTerrainTrial)
        return ResolveFloorMove(enemy.pos,target,enemy.depth,
            enemy.type==EnemyType::Charger?.4f:.5f,enemy.type==EnemyType::Charger?1.2f:1.4f);
    // body は bodyを保持し、処理結果として呼び出し元へ返す。
    NarakuTerrain::Body body{{enemy.pos.x,enemy.feetWorldY,enemy.pos.y},0,true};
    m_webTerrainCollision.Step(body,target.x-enemy.pos.x,target.y-enemy.pos.y,dt);

    if (!body.grounded) return enemy.pos;
    enemy.feetWorldY=body.feet.y;
    return {body.feet.x,body.feet.z};
}

// In Web 地形 範囲に該当するか判定する。
NarakuTerrain::Point SceneNaraku::GetWebTerrainViewOrigin() const
{
#if defined(_DEBUG)
    if (m_webDebugFlight) return m_webDebugFlightEye;
#endif
    return {m_player.pos.x, m_player.feetWorldY, m_player.pos.y};
}

#if defined(_DEBUG)
DirectX::XMFLOAT3 SceneNaraku::GetWebDebugFlightForward() const
{
    const float horizontal = std::cos(m_webDebugFlightPitch);
    return {-std::sin(m_webDebugFlightYaw) * horizontal, -std::sin(m_webDebugFlightPitch),
        -std::cos(m_webDebugFlightYaw) * horizontal};
}

bool SceneNaraku::UpdateWebDebugFlight(float dt)
{
    if (IsKeyTrigger(VK_F6))
    {
        m_webDebugFlight = !m_webDebugFlight;
        if (m_webDebugFlight)
        {
            m_webDebugFlightYaw = m_cameraYaw;
            m_webDebugFlightPitch = std::max(-1.55f, std::min(1.55f, m_cameraPitch));
            const auto forward = GetWebDebugFlightForward();
            const float distance = m_cameraCollisionDistance > 0.0f ? m_cameraCollisionDistance : m_cameraDistance;
            m_webDebugFlightEye = {m_player.pos.x - forward.x * distance,
                m_player.feetWorldY + 0.7f - forward.y * distance, m_player.pos.y - forward.z * distance};
        }
        return true;
    }
    if (!m_webDebugFlight) return false;
    if (!IsMouseRightPress()) return true;

    const POINT delta = GetMouseDelta();
    m_webDebugFlightYaw = std::remainder(m_webDebugFlightYaw + static_cast<float>(delta.x) * 0.008f, DirectX::XM_2PI);
    const float pitch = m_webDebugFlightPitch + static_cast<float>(delta.y) * 0.008f;
    m_webDebugFlightPitch = std::max(-1.55f, std::min(1.55f, pitch));
    const auto forward = GetWebDebugFlightForward();
    const auto axis = [](BYTE positive, BYTE negative) {
        return static_cast<float>(IsKeyPress(positive)) - static_cast<float>(IsKeyPress(negative));
    };
    const float ahead = axis('W', 'S');
    const float sideways = axis('D', 'A');
    const float speed = std::max(3.0f, m_cameraDistance / std::sqrt(3.0f)) * dt *
        (IsKeyPress(VK_SHIFT) ? 3.0f : 0.8f);
    m_webDebugFlightEye.x += speed * (ahead * forward.x - sideways * std::cos(m_webDebugFlightYaw));
    m_webDebugFlightEye.y += speed * (ahead * forward.y + axis('E', 'Q'));
    m_webDebugFlightEye.z += speed * (ahead * forward.z + sideways * std::sin(m_webDebugFlightYaw));
    return true;
}
#endif

bool SceneNaraku::IsInWebTerrainRange(float x, float y, float z) const
{
    return !m_webTerrainTrial || WebDistance({x, y, z}, GetWebTerrainViewOrigin()) <= m_webTerrainRange;
}

// Web 地形 ロープ Landingを検索する。
int SceneNaraku::FindWebTerrainRopeLanding() const
{
    if (!m_webTerrainTrial || !m_player.grounded) return -1;
    // feet は 足元のワールド座標。床への着地と移動先の判定に使う。
    const NarakuTerrain::Point feet{m_player.pos.x, m_player.feetWorldY, m_player.pos.y};
    // nearest は nearestを保持し、条件を満たすか判定するために使う。
    float nearest = kWebRopeRange;

    // 採掘 Pointsの要素数分を順に処理する。各回で nearestを更新する。
    for (const auto& ore : m_miningPoints)
    {
        if (!ore.mined && std::fabs(m_player.feetWorldY - ore.webFloorY) <= 1.2f)
        {
            // distance は Distance から取得した 距離。後続処理を続けられるか判定するために使う。
            const float distance = Distance(m_player.pos, ore.pos);

            if (distance <= kInteractRange) nearest = std::min(nearest, distance);
        }
    }

    // m_groundRelicsの要素数分を順に処理する。各回で nearestを更新する。
    for (const auto& relic : m_groundRelics)
    {
        if (!relic.active || std::fabs(relic.depth - feet.y) > 1.2f) continue;
        // distance は Distance から取得した 距離。後続処理を続けられるか判定するために使う。
        const float distance = Distance(m_player.pos, relic.pos);

        if (distance <= kInteractRange) nearest = std::min(nearest, distance);
    }

    // index は インデックスを保持し、処理結果として呼び出し元へ返す。
    int index = -1;

    // m_webTerrainLandingsの要素数分を順に処理する。各回で インデックスを更新する。nearestを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t i = 0; i < m_webTerrainLandings.size(); ++i)
    {
        // distance は WebDistance から取得した 距離。後続処理を続けられるか判定するために使う。
        const float distance = WebDistance(feet, m_webTerrainLandings[i]);

        if (distance >= nearest) continue;
        index = static_cast<int>(i);
        nearest = distance;
    }

    return index;
}

// Use Web 地形 ロープの条件を満たす場合に処理する。
bool SceneNaraku::TryUseWebTerrainRope()
{
    // landing は FindWebTerrainRopeLanding から取得した landing。後続処理を続けられるか判定するために使う。
    const int landing = FindWebTerrainRopeLanding();

    if (landing < 0) return false;
    m_webRopeLanding = landing;
    m_player.onRope = true;
    return true;
}

// On Web 地形 ロープを移動する。
void SceneNaraku::MoveOnWebTerrainRope(float direction, float dt)
{
    m_lastFrameRopeMoving = false;

    if (std::fabs(direction) < 0.1f) return;
    if (m_webRopeSpan < 0)
    {
        const auto rope = std::find_if(m_webTerrainRopes.begin(), m_webTerrainRopes.end(),
            [&](const WebTerrainRope& candidate) {
                return (direction > 0 ? candidate.bottomLanding : candidate.topLanding) == m_webRopeLanding;
            });
        if (rope == m_webTerrainRopes.end())
        {
            m_webRopeLanding = -1;
            m_player.onRope = false;
            return;
        }

        m_webRopeSpan = static_cast<int>(rope - m_webTerrainRopes.begin());
        m_webRopeDistance = direction > 0 ? rope->distances.back() : 0.0f;
    }

    const auto& rope = m_webTerrainRopes[m_webRopeSpan];
    m_webRopeDistance = std::max(0.0f, std::min(rope.distances.back(),
        m_webRopeDistance - direction * kWebRopeSpeed * dt));
    // next は upper_bound から取得した 次。後続の計算や参照に使う。
    const auto next = std::upper_bound(rope.distances.begin(), rope.distances.end(), m_webRopeDistance);
    // i は iを保持し、配列や一覧の参照位置を指定する。
    const std::size_t i = std::min(static_cast<std::size_t>(next - rope.distances.begin()), rope.points.size() - 1);
    const float t = (m_webRopeDistance - rope.distances[i - 1]) / (rope.distances[i] - rope.distances[i - 1]);
    const auto a = rope.points[i - 1], b = rope.points[i];
    m_player.pos = {a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t};
    m_player.feetWorldY = a.y + (b.y - a.y) * t;
    m_player.peakFeetWorldY = m_player.feetWorldY;
    m_player.verticalSpeed = m_player.airTime = 0.0f;
    m_player.grounded = m_webRopeDistance == 0.0f || m_webRopeDistance == rope.distances.back();
    m_lastFrameRopeMoving = true;

    if (m_player.grounded)
    {
        m_player.onRope = false;
        m_webRopeSpan = m_webRopeLanding = -1;
    }
}

// ロープや攻撃など、別の操作中は壁への移行を受け付けない。
// 正面で壁を探し、つかめる面がなければ、接地中に限り崖の外側から降り口を探す。
bool SceneNaraku::FindWebClimbGrip(NarakuTerrain::ClimbWall& wall) const
{
    if (!m_webTerrainTrial || m_player.onRope || m_player.attackTimer > 0.0f ||
        m_player.stepTimer > 0.0f || m_player.knockbackTimer > 0.0f ||
        m_player.stamina <= 0.0f) return false;

    const NarakuTerrain::Point facing{m_player.facing.x, 0.0f, m_player.facing.y};
    const NarakuTerrain::Point feet{m_player.pos.x, m_player.feetWorldY, m_player.pos.y};

    // 基準の手の高さ、少し上、少し下の順に試す。
    // 高さをずらした候補でも足元をその距離だけ上下させないよう、交点から探索時の差分を引く。
    for (float offset : {0.0f, kWebWallGripExtension, -kWebWallGripExtension})
    {
        if (m_webTerrainCollision.FindClimbWall(
            {feet.x, feet.y + kWebWallGripHeight + offset, feet.z}, facing, 0.95f, wall))
        {
            wall.point.y -= offset;
            return true;
        }
    }

    // 崖側を向いて立っているときは、崖の外から内側を調べて降り始められる面を探す。
    if (!m_player.grounded) return false;
    NarakuTerrain::Point below{feet.x + facing.x * 0.95f, feet.y - 0.18f, feet.z + facing.z * 0.95f};
    float floor = 0.0f;

    if (m_webTerrainCollision.FindFloor(below.x, below.z, feet.y + 0.10f, floor) &&
        floor > feet.y - 0.4f) return false;
    // 崖の縁のすぐ下を優先し、出っ張りや小さな隙間がある場合は、さらに低い位置を候補にする。
    for (float offset : {0.0f, kWebWallGripExtension * 0.5f, kWebWallGripExtension})
    {
        if (m_webTerrainCollision.FindClimbWall({below.x, below.y - offset, below.z},
            {-facing.x, 0.0f, -facing.z}, 0.90f, wall))
            return true;
    }

    return false;
}

bool SceneNaraku::TryGrabWebWall()
{
    NarakuTerrain::ClimbWall wall;

    if (!FindWebClimbGrip(wall)) return false;
    const NarakuTerrain::Point feet{m_player.pos.x, m_player.feetWorldY, m_player.pos.y};
    const NarakuTerrain::Point grip{wall.point.x + wall.outward.x * wall.clearance,
        wall.point.y - kWebWallGripHeight, wall.point.z + wall.outward.z * wall.clearance};

    // 崖上からは空中側へ出てから体を下げ、縁の地面をすり抜けないようにする。
    const NarakuTerrain::Point outside{grip.x, feet.y, grip.z};

    if (!m_webTerrainCollision.CanMoveClimber(feet, outside) ||
        !m_webTerrainCollision.CanMoveClimber(outside, grip)) return false;

    m_webClimbing = true;
    m_player.pos = {grip.x, grip.z};
    m_player.feetWorldY = m_player.peakFeetWorldY = grip.y;
    m_player.facing = {-wall.outward.x, -wall.outward.z};
    m_player.grounded = false;
    m_player.verticalSpeed = m_player.airTime = 0.0f;
    return true;
}

void SceneNaraku::ReleaseWebWall()
{
    m_webClimbing = false;
    m_player.peakFeetWorldY = m_player.feetWorldY;
    m_player.verticalSpeed = m_player.airTime = 0.0f;
}

void SceneNaraku::MoveOnWebWall(float direction, float dt)
{
    if (m_player.knockbackTimer > 0.0f || m_player.stamina <= 0.0f)
    {
        ReleaseWebWall();
        return;
    }

    if (std::fabs(direction) < 0.1f) return;

    // direction の符号は昇るか降りるかを表す。消費量には絶対値を使い、入力の強さと経過時間で調整する。
    // この時点では消費できるかだけを調べ、床や壁の判定で位置が決まった後に差し引く。
    const float cost = m_debugPlayerParams.ropeCostPerSecond * std::fabs(direction) * dt;

    if (!CanSpendStamina(cost))
    {
        m_player.stamina = 0.0f;
        ReleaseWebWall();
        return;
    }

    const NarakuTerrain::Point feet{m_player.pos.x, m_player.feetWorldY, m_player.pos.y};
    const NarakuTerrain::Point toward{m_player.facing.x, 0.0f, m_player.facing.y};
    NarakuTerrain::Point next = feet;
    next.y += direction * kWebWallSpeed * dt;
    NarakuTerrain::ClimbWall wall;
    bool landed = false;

    // 下端で足が支持面を横切るときは、壁から離して歩行へ戻す。
    float floor = 0.0f;

    if (direction < 0.0f && m_webTerrainCollision.FindFloor(next.x, next.z, feet.y + 0.02f, floor) &&
        floor >= next.y)
    {
        next.y = floor;

        if (!m_webTerrainCollision.CanMoveClimber(feet, next)) return;
        landed = true;
    }
    else if (direction > 0.0f &&
        m_webTerrainCollision.FindClimbLanding(feet, {-toward.x, 0.0f, -toward.z}, next))
    {
        landed = true;
    }
    else
    {
        // 縁の上下で手の高さに面がない場合も、少し先の手掛かりまでつかまり続ける。
        bool gripping = false;
        // 移動先の手の高さを先に調べ、接触しないときは移動方向と反対側に探す範囲を広げる。
        // この範囲があるため、手が壁の縁をわずかに越えても、次の床へ移る前につかまり続けられる。
        const float extension = std::copysign(kWebWallGripExtension, -direction);

        for (float offset : {0.0f, extension * 0.5f, extension})
        {
            if (m_webTerrainCollision.FindClimbWall(
                {next.x, next.y + kWebWallGripHeight + offset, next.z}, toward, 1.05f, wall))
            {
                gripping = true;
                break;
            }
        }

        if (!gripping) return;
        next.x = wall.point.x + wall.outward.x * wall.clearance;
        next.z = wall.point.z + wall.outward.z * wall.clearance;

        if (!m_webTerrainCollision.CanMoveClimber(feet, next)) return;
        m_player.facing = {-wall.outward.x, -wall.outward.z};
    }

    SpendStamina(cost);
    // 移動したフレームを記録して、同じフレームで着地して壁から離れたときもスタミナの回復を抑える。
    m_webWallMoved = true;
    m_player.pos = {next.x, next.z};
    m_player.feetWorldY = m_player.peakFeetWorldY = next.y;
    m_player.grounded = landed;

    if (landed || m_player.stamina <= 0.0f) ReleaseWebWall();
}

// 操作から移動量を求めWeb地形の衝突処理で位置と着地を更新する。
void SceneNaraku::UpdateWebTerrainMovement(float dt)
{
    // before は移動前の水平座標。衝突処理で止まった分を除き、実際に動いた距離を求める基準にする。
    const Vec2 before = m_player.pos;
    // previousY は移動前の足元の高さ。衝突処理後の高さと比較して、そのフレームの上昇量を求める。
    const float previousY = m_player.feetWorldY;
    // wasGrounded は移動前の接地状態。着地した瞬間だけ落下距離を計算するために保持する。
    const bool wasGrounded = m_player.grounded;
    m_lastFrameRunning = false;
    m_lastFrameRopeMoving = false;
    m_player.landingRecoveryTimer = std::max(0.0f, m_player.landingRecoveryTimer - dt);
    // input は 入力を保持し、GetActionMoveVector に渡すときに使う。
    Vec2 input;
    GetActionMoveVector(input.x, input.y);
    m_webWallMoved = false;

    if (m_webClimbing)
    {
        MoveOnWebWall(input.y, dt);
        return;
    }

    if (m_player.onRope)
    {
        MoveOnWebTerrainRope(input.y, dt);
        m_lastFrameMovementDistance = Distance(before, m_player.pos);
        return;
    }

    // move は Normalize から取得した 移動。後続処理を続けられるか判定するために使う。
    Vec2 move = Normalize(Add(Mul(GetCameraRight(), input.x), Mul(GetCameraForward(), input.y)));

    if (m_player.landingRecoveryTimer > 0 || m_miningIndex >= 0) move = {};
    if (Distance({}, move) > 0) m_player.facing = move;
    if (IsActionJumpTrigger()) TryStartJump();
    // run は UpdateRunInput から取得した run。後続の計算や参照に使う。
    const RunInputState run = UpdateRunInput(dt, false, m_player.landingRecoveryTimer > 0);
    m_shiftWasPressed = run.shiftPressed;
    // running は runningのフラグ。条件分岐の切り替えに使う。
    const bool running = run.wantsRun && m_player.stamina > 0 && Distance({}, move) > 0;
    // speed は 速度を保持し、Step に渡すときに使う。
    float speed = running ? GetRunSpeed() : GetMoveSpeed();
    // stepping は steppingのフラグ。条件分岐の切り替えに使う。
    const bool stepping = m_player.stepTimer > 0;

    if (stepping)
    {
        // previous は 直前を保持し、関連する処理で状態や値を参照するために使う。
        const float previous = m_player.stepTimer;
        m_player.stepTimer = std::max(0.0f, previous - dt);
        move = m_player.facing;
        speed = previous > kStepRecoveryTime ? kStepDistance / kStepInvincibleTime : 0.0f;
    }

    if (running && !stepping)
    {
        SpendStamina(m_debugPlayerParams.runCostPerSecond * dt);
        m_lastFrameRunning = true;
    }

    // body は bodyを保持し、条件を満たすか判定するために使う。
    NarakuTerrain::Body body{ { m_player.pos.x, m_player.feetWorldY, m_player.pos.y },
        m_player.verticalSpeed, m_player.grounded };
    {
        // timer は タイマーを保持し、更新時の経過や発動の可否を判定するために使う。
        WebTerrainCpuTimer timer(&m_webTerrainCollisionMs);
        m_webTerrainCollision.Step(body, move.x * speed * dt, move.y * speed * dt, dt);
    }

    m_player.pos = {body.feet.x, body.feet.z};
    m_player.previousWorldY = previousY;
    m_player.feetWorldY = body.feet.y;
    m_player.verticalSpeed = body.velocity;
    m_player.grounded = body.grounded;
    m_player.peakFeetWorldY = std::max(m_player.peakFeetWorldY, body.feet.y);
    m_lastFrameMovementDistance = Distance(before, m_player.pos);

    if (!body.grounded) m_player.airTime += dt;
    else
    {
        if (!wasGrounded)
        {
            // fallDistance は fall 距離を保持し、条件を満たすか判定するために使う。
            const float fallDistance = m_player.peakFeetWorldY - body.feet.y;

            if (fallDistance > 2.0f)
            {
                // damage は ダメージを保持し、AddDamageNumber に渡すときに使う。
                const float damage = GetMaxHp() * std::min(1.0f, (fallDistance - 2.0f) / 18.0f);
                m_player.hp = std::max(0.0f, m_player.hp - damage);
                AddDamageNumber(m_player.pos, 0, 1.45f, damage, true);

                if (m_player.hp <= 0) StartDeath(u8"落下死しました。", DeathCause::Fall);
            }
        }

        m_player.peakFeetWorldY = body.feet.y;
        m_player.airTime = 0;
    }

    if (body.feet.y < m_webTerrainMinimumY)
        StartDeath(m_webCampaign ? u8"奈落の足場から落下しました。" : u8"試験区画の外へ落下しました。", DeathCause::Fall);
}
