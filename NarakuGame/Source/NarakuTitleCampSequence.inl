    struct CampStone
    {
        float z, height, speed, fallSpeed, radius, mass;
    };
    CampStone campStones[2]{};
    static constexpr double CampStart = 12.0;
    static constexpr double CampStep = 1.0 / 120.0;
    int campTicks = 0;
    bool campContact = false;
    double campSplashTime = -1.0;
    float campSplashZ = 0;
    ComPtr<ID3D11Buffer> campLighting;
    ComPtr<ID3D11DepthStencilState> campVolumeDepth, campLightDepth;

    static float CampEase(double begin, double end, double value)
    {
        const float t = (std::max)(0.0f, (std::min)(1.0f, static_cast<float>((value - begin) / (end - begin))));
        return t * t * (3.0f - 2.0f * t);
    }

    void ResetCampSequence()
    {
        campTicks = 0;
        campContact = false;
        campSplashTime = -1;
    }

    static bool CollideCampStones(CampStone& rear, CampStone& front)
    {
        const float penetration = rear.radius + front.radius - (rear.z - front.z);
        const float closingSpeed = front.speed - rear.speed;
        if (penetration < 0 || closingSpeed <= 0) return false;
        constexpr float restitution = 0.65f;
        const float inverseRear = 1.0f / rear.mass, inverseFront = 1.0f / front.mass;
        const float impulse = (1.0f + restitution) * closingSpeed / (inverseRear + inverseFront);
        rear.speed += impulse * inverseRear;
        front.speed -= impulse * inverseFront;
        rear.z += penetration * inverseRear / (inverseRear + inverseFront);
        front.z -= penetration * inverseFront / (inverseRear + inverseFront);
        return true;
    }

    void UpdateCampSequence()
    {
        const int target = static_cast<int>((std::max)(0.0, (std::min)(time - CampStart, 4.0)) / CampStep);
        if (target == 0 || target < campTicks)
            ResetCampSequence();
        if (target == 0 || target == campTicks) return;
        if (campTicks == 0)
        {
            campStones[0] = {2.5f, 0.48f, -2.6f, 0, 0.32f, 2.0f};
            campStones[1] = {0.35f, 0.48f, 0, 0, 0.25f, 1.0f};
        }
        for (; campTicks < target; ++campTicks)
        {
            const auto dt = static_cast<float>(CampStep);
            for (auto& stone : campStones) stone.z += stone.speed * dt;
            if (!campContact) campContact = CollideCampStones(campStones[0], campStones[1]);
            auto& falling = campStones[1];
            if (falling.z < -0.60f && campSplashTime < 0)
            {
                falling.fallSpeed -= 9.81f * dt;
                falling.height += falling.fallSpeed * dt;
                if (falling.height - falling.radius <= 0.07f)
                {
                    campSplashTime = CampStart + (campTicks + 1) * CampStep;
                    campSplashZ = falling.z;
                }
            }
        }
    }

    float CampSplashAge() const
    {
        return campSplashTime < 0 ? -1.0f : static_cast<float>(time - campSplashTime);
    }

    float CampRelief() const
    {
        return CampEase(18, 22, time) * (1.0f - CampEase(24, 28, time));
    }

    void AddCampGeometry(std::vector<TitleVertex>& data) const
    {
        if (time >= CampStart && time < 16.0 && campTicks > 0)
            for (int i = 0; i < 2; ++i)
            {
                if (i == 1 && campSplashTime >= 0) continue;
                const auto& stone = campStones[i];
                const XMFLOAT3 center{camp.x + 3.2f, camp.y + stone.height, camp.z + stone.z};
                const float turn = stone.z / stone.radius;
                const float y = std::cos(turn) * stone.radius, z = std::sin(turn) * stone.radius;
                const XMFLOAT3 rim[] = {{center.x + stone.radius, center.y, center.z},
                    {center.x, center.y - z, center.z + y}, {center.x - stone.radius, center.y, center.z},
                    {center.x, center.y + z, center.z - y}};
                const XMFLOAT3 top{center.x, center.y + y, center.z + z};
                const XMFLOAT3 bottom{center.x, center.y - y, center.z - z};
                for (int side = 0; side < 4; ++side)
                {
                    Triangle(data, rim[side], top, rim[(side + 1) % 4], {0.58f, 0.52f, 0.41f, 1});
                    Triangle(data, rim[side], rim[(side + 1) % 4], bottom, {0.43f, 0.38f, 0.32f, 1});
                }
            }

        const float morph = CampRelief();
        const auto point = [&](int column, int row) {
            const float x = (column - 8) / 8.0f, y = row / 16.0f;
            const float halfWidth = y < 0.25f ? 0.68f : y < 0.50f ? 0.48f : y < 0.75f ? 0.32f : 0.18f;
            const float edge = (std::max)(0.0f, (std::min)(1.0f, (halfWidth - std::fabs(x)) * 10));
            const bool doorway = y < 0.31f && std::fabs(x) < 0.16f;
            const float relief = !doorway && y > 0.12f && y < 0.96f ? edge : 0.0f;
            return XMFLOAT3{camp.x + 0.6f + x * 1.1f, camp.y + 0.15f + y * 2.45f,
                camp.z - 2.1f + relief * 0.36f * morph};
        };
        Box(data, {camp.x - 0.53f, camp.y, camp.z - 2.46f},
            {camp.x + 1.73f, camp.y + 2.64f, camp.z - 2.105f}, {0.28f, 0.25f, 0.22f, 1});
        for (int row = 0; row < 16; ++row)
            for (int column = 0; column < 16; ++column)
            {
                const auto a = point(column, row), b = point(column + 1, row);
                const auto c = point(column + 1, row + 1), d = point(column, row + 1);
                const float rise = (a.z + b.z + c.z + d.z) * 0.25f - (camp.z - 2.1f);
                Quad(data, a, b, c, d, {0.39f + rise * 1.35f, 0.35f + rise * 0.75f, 0.30f + rise * 0.15f, 1});
            }
    }

    void AddCampSplash(std::vector<TitleVertex>& data, XMVECTOR right, XMVECTOR up) const
    {
        const float age = CampSplashAge();
        if (age < 0 || age >= 0.9f) return;
        const int count = static_cast<int>(28 * particleAmount);
        for (int i = 0; i < count; ++i)
        {
            const float angle = i * 2.399963f;
            const float speed = 0.45f + (i % 6) * 0.17f;
            const float height = (1.8f + (i % 7) * 0.23f) * age - 4.905f * age * age;
            if (height < 0) continue;
            const auto center = XMVectorSet(camp.x + 3.2f + std::cos(angle) * speed * age,
                camp.y + 0.09f + height, camp.z + campSplashZ + std::sin(angle) * speed * age * 0.55f, 1);
            const float size = 0.065f + (i % 3) * 0.025f;
            const XMFLOAT3 uv[] = {{-1,-1,0},{1,-1,0},{1,1,0},{-1,1,0}};
            for (const int corner : {0,1,2,0,2,3})
            {
                XMFLOAT3 vertex;
                XMStoreFloat3(&vertex, center + right * (uv[corner].x * size) + up * (uv[corner].y * size));
                data.push_back({vertex, uv[corner], {0.7f, 0.88f, 0.96f, 0.85f * (1.0f - age / 0.9f)}});
            }
        }
    }

    bool InitializeCampLighting()
    {
        auto* device = GetDevice();
        D3D11_BUFFER_DESC buffer{};
        buffer.ByteWidth = sizeof(TitleLighting);
        buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (FAILED(device->CreateBuffer(&buffer, nullptr, &campLighting))) return false;

        D3D11_DEPTH_STENCIL_DESC depth{};
        depth.DepthEnable = TRUE;
        depth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
        depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        depth.StencilEnable = TRUE;
        depth.StencilReadMask = depth.StencilWriteMask = D3D11_DEFAULT_STENCIL_READ_MASK;
        depth.FrontFace = {D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_DECR, D3D11_STENCIL_OP_KEEP, D3D11_COMPARISON_ALWAYS};
        depth.BackFace = {D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_INCR, D3D11_STENCIL_OP_KEEP, D3D11_COMPARISON_ALWAYS};
        if (FAILED(device->CreateDepthStencilState(&depth, &campVolumeDepth))) return false;
        depth.StencilWriteMask = 0;
        depth.FrontFace = depth.BackFace = {D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP,
            D3D11_STENCIL_OP_KEEP, D3D11_COMPARISON_EQUAL};
        return SUCCEEDED(device->CreateDepthStencilState(&depth, &campLightDepth));
    }

    bool DrawCampLantern(FrameConstants& frameData, XMFLOAT3 lantern)
    {
        std::vector<TitleVertex> data;
        if (shadows)
        {
            const float x = camp.x - 4.0f, z = camp.z;
            const XMFLOAT3 pole[] = {{x - 0.085f, camp.y, z}, {x + 0.085f, camp.y, z},
                {x + 0.085f, camp.y + 5.2f, z}, {x - 0.085f, camp.y + 5.2f, z}};
            const auto source = XMVectorSet(lantern.x, lantern.y - 0.15f, lantern.z, 0);
            XMFLOAT3 extruded[4];
            for (int i = 0; i < 4; ++i)
                XMStoreFloat3(&extruded[i], source + (XMLoadFloat3(&pole[i]) - source) * 7.0f);
            const XMFLOAT4 color{1, 1, 1, 1};
            Quad(data, pole[0], pole[1], pole[2], pole[3], color);
            Quad(data, extruded[3], extruded[2], extruded[1], extruded[0], color);
            for (int i = 0; i < 4; ++i)
            {
                const int next = (i + 1) % 4;
                Quad(data, pole[next], pole[i], extruded[i], extruded[next], color);
            }
            context->OMSetDepthStencilState(campVolumeDepth.Get(), 0);
            context->PSSetShader(nullptr, nullptr, 0);
            if (!DrawDynamic(data, frameData, 6)) return false;
            context->PSSetShader(pixelShader.Get(), nullptr, 0);
            data.clear();
        }
        const float floor = camp.y + 0.008f;
        Quad(data, {camp.x - 5, floor, camp.z - 4}, {camp.x - 5, floor, camp.z + 4},
            {camp.x + 5, floor, camp.z + 4}, {camp.x + 5, floor, camp.z - 4}, {1, 0.58f, 0.25f, 1});
        context->OMSetDepthStencilState(campLightDepth.Get(), 0);
        context->OMSetBlendState(addBlend.Get(), nullptr, 0xffffffff);
        return DrawDynamic(data, frameData, 9);
    }
