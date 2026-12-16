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

    struct CameraShot { double seconds; XMFLOAT3 eye, focus; };
    static constexpr double ReturnStart = 56.0;

    static XMVECTOR OpeningVelocity()
    {
        return (CameraPoint(0.001) - CameraPoint(34.999)) * 500.0f;
    }

    struct ReturnPath
    {
        static constexpr int SamplesPerSegment = 128;
        static constexpr int Segments = 3;
        XMFLOAT3 waypoints[Segments + 1]{{-6,-196,16}, {0,-104,7}, {6,18,8}, {62,48.8f,81.2f}};
        XMFLOAT3 tangents[Segments + 1]{{5,90,-12}, {6,106,-5}, {28,86,26}, {}};
        float distances[Segments * SamplesPerSegment + 1]{};
        float exitSpeed = 0;

        XMVECTOR Sample(float progress) const
        {
            const int segment = (std::min)(static_cast<int>(progress), Segments - 1);
            return XMVectorHermite(XMLoadFloat3(&waypoints[segment]), XMLoadFloat3(&tangents[segment]),
                XMLoadFloat3(&waypoints[segment + 1]), XMLoadFloat3(&tangents[segment + 1]), progress - segment);
        }

        ReturnPath()
        {
            // 帰還の終点で、次の周回の冒頭へ進行方向と速度をつなぐ。
            const auto exitVelocity = OpeningVelocity();
            exitSpeed = XMVectorGetX(XMVector3Length(exitVelocity));
            XMStoreFloat3(&tangents[Segments], XMVector3Normalize(exitVelocity) * 42.0f);
            auto previous = Sample(0);
            for (int i = 1; i <= Segments * SamplesPerSegment; ++i)
            {
                const auto point = Sample(static_cast<float>(i) / SamplesPerSegment);
                distances[i] = distances[i - 1] + XMVectorGetX(XMVector3Length(point - previous));
                previous = point;
            }
        }

        XMVECTOR AtTime(float elapsed) const
        {
            constexpr float duration = static_cast<float>(TitleLoopSeconds - ReturnStart);
            constexpr float acceleration = 0.65f, braking = 0.95f;
            constexpr float brakeStart = duration - braking;
            const float length = distances[Segments * SamplesPerSegment];
            const float cruise = (length - exitSpeed * braking / 2) / (duration - (acceleration + braking) / 2);
            // 加速・巡航・減速で進む距離を積算し、弧長表を引いてカーブの位置に戻す。
            float distance;
            if (elapsed < acceleration)
                distance = cruise * elapsed * elapsed / (2 * acceleration);
            else if (elapsed < brakeStart)
                distance = cruise * (elapsed - acceleration / 2);
            else
            {
                const float t = elapsed - brakeStart;
                distance = cruise * (elapsed - acceleration / 2) + (exitSpeed - cruise) * t * t / (2 * braking);
            }
            const auto end = distances + Segments * SamplesPerSegment + 1;
            const auto next = std::lower_bound(distances, end, distance);
            if (next == distances) return Sample(0);
            if (next == end) return Sample(static_cast<float>(Segments));
            const auto index = next - distances;
            const float fraction = (distance - next[-1]) / (*next - next[-1]);
            return Sample((static_cast<float>(index - 1) + fraction) / SamplesPerSegment);
        }
    };

    CameraShot TitleCamera() const
    {
        return TitleCameraAt(time);
    }

    XMVECTOR CampApproachEye(double seconds) const
    {
        const auto entering = XMVectorSet(camp.x + 2, camp.y + 28, camp.z + 28, 0);
        const auto cruise = XMVectorSet(-3, -5, -5, 0);
        const auto overlook = XMVectorSet(camp.x - 6, camp.y + 10, camp.z + 5, 0);
        if (seconds < 6.5)
            return XMVectorHermite(CameraPoint(0), OpeningVelocity() * 6.5f,
                entering, cruise * 6.5f, static_cast<float>(seconds / 6.5));
        if (seconds < 10.5)
            return XMVectorHermite(entering, cruise * 4.0f, overlook, XMVectorZero(),
                static_cast<float>((seconds - 6.5) / 4.0));
        return overlook;
    }

    CameraShot TitleCameraAt(double seconds) const
    {
        const XMFLOAT3 emblemEye{camp.x - 1, camp.y + 4.2f, camp.z + 2.5f};
        const XMFLOAT3 emblemFocus{camp.x + 0.6f, camp.y + 1.38f, camp.z - 2.1f};
        if (seconds < 24.0)
        {
            const float close = CampEase(0, 10.5, seconds);
            CameraShot shot{};
            XMStoreFloat3(&shot.eye, CampApproachEye(seconds));
            XMStoreFloat3(&shot.focus, XMVectorLerp(XMVectorSet(0, -5, 0, 0),
                XMVectorSet(camp.x + 1.6f * CampEase(11, 15, seconds), camp.y + 1, camp.z - 0.7f, 0), close));
            const float waterShot = CampEase(10.5, 12.5, seconds);
            XMStoreFloat3(&shot.eye, XMVectorLerp(XMLoadFloat3(&shot.eye),
                XMVectorSet(camp.x, camp.y + 5.45f, camp.z + 3.5f, 0), waterShot));
            XMStoreFloat3(&shot.focus, XMVectorLerp(XMLoadFloat3(&shot.focus),
                XMVectorSet(camp.x + 3.2f, camp.y + 0.07f, camp.z - 1.2f, 0), waterShot));
            const float emblemShot = CampEase(15.3, 18.3, seconds);
            XMStoreFloat3(&shot.eye, XMVectorLerp(XMLoadFloat3(&shot.eye), XMLoadFloat3(&emblemEye), emblemShot));
            XMStoreFloat3(&shot.focus, XMVectorLerp(XMLoadFloat3(&shot.focus), XMLoadFloat3(&emblemFocus), emblemShot));
            return shot;
        }
        if (seconds >= ReturnStart)
        {
            static const ReturnPath returnPath;
            const float elapsed = static_cast<float>(seconds - ReturnStart);
            CameraShot shot{};
            XMStoreFloat3(&shot.eye, returnPath.AtTime(elapsed));
            const auto upward = XMVectorSet(0, shot.eye.y + 22.0f, shot.eye.z - 4.0f, 0);
            XMStoreFloat3(&shot.focus, XMVectorLerp(upward, XMVectorSet(0, -5, 0, 0),
                CampEase(2.4, 3.65, elapsed)));
            return shot;
        }
        const CameraShot shots[] = {
            {24, emblemEye, emblemFocus},
            {27, {10, 13, 4}, {0, -1, 0}},
            {30, {0.6f, 8, 1.2f}, {0, -104, -7}},
            {32, {0.4f, 5, 1.1f}, {0, -140, -7}},
            {37, {2, -76, 2}, {0, -157, -1}},
            // 地形ソースの worldCoordinate 適用後に、タイトル出力と同じ 0.04 倍にした座標。
            {39.45, {2, -124, 2}, {22, -141, 20}},
            {40.20, {4, -136, 12}, {47, -153, 48}},
            {40.48, {5, -140, 16}, {48, -155, 50}},
            {40.63, {6, -142, 17}, {49, -157, 51}},
            {41, {5, -148, 19.5f}, {51.75f, -158.68f, 54.30f}},
            {41.32, {4, -152, 21.5f}, {52, -159, 54}},
            {42.15, {3, -161, 21}, {50, -166, 47}},
            {43, {-3, -170, 21}, {46, -176, 31}},
            {43.75, {-6, -176, 20}, {40.9f, -181.45f, 12}},
            {43.98, {-6, -178, 18}, {39, -183, 3}},
            {44.22, {-6, -180, 16}, {36, -186, -5}},
            {44.45, {-6, -182, 16}, {34, -188, -4}},
            {46, {-6, -196, 16}, {0, -219, 0}},
            {48, {15, -203.2f, 12}, {0, -222.5f, 0}},
            {52, {4, -206.2f, 28}, {0, -222.5f, 0}},
            {55, {-19, -204, 21}, {0, -222.5f, 0}},
            {ReturnStart, {-6, -196, 16}, {0, -174, 12}}
        };
        constexpr int last = _countof(shots) - 1;
        int segment = 0;
        while (segment + 1 < last && seconds > shots[segment + 1].seconds) ++segment;
        const auto duration = static_cast<float>(shots[segment + 1].seconds - shots[segment].seconds);
        const auto fraction = static_cast<float>((seconds - shots[segment].seconds) / duration);
        const auto tangent = [&](int index, bool look) -> XMVECTOR {
            if (index == 0 || index == last) return XMVectorZero();
            const auto& a = shots[index - 1];
            const auto& b = shots[index + 1];
            return (XMLoadFloat3(look ? &b.focus : &b.eye) - XMLoadFloat3(look ? &a.focus : &a.eye)) /
                static_cast<float>(b.seconds - a.seconds);
        };
        CameraShot shot{};
        XMStoreFloat3(&shot.eye, XMVectorHermite(XMLoadFloat3(&shots[segment].eye), tangent(segment, false) * duration,
            XMLoadFloat3(&shots[segment + 1].eye), tangent(segment + 1, false) * duration, fraction));
        XMStoreFloat3(&shot.focus, XMVectorHermite(XMLoadFloat3(&shots[segment].focus), tangent(segment, true) * duration,
            XMLoadFloat3(&shots[segment + 1].focus), tangent(segment + 1, true) * duration, fraction));
        if (seconds > 27.0 && seconds < 40.20)
        {
            // 真下付近では注視点の補間で方位が突然反転するため、方位だけ時間で補間する。
            const float heading = std::atan2(-10.0f, -4.0f) +
                (std::atan2(43.0f, 36.0f) - std::atan2(-10.0f, -4.0f)) * CampEase(27, 40.20, seconds);
            const float dx = shot.focus.x - shot.eye.x, dz = shot.focus.z - shot.eye.z;
            const float horizontal = (std::max)(2.0f, std::sqrt(dx * dx + dz * dz));
            shot.focus.x = shot.eye.x + std::sin(heading) * horizontal;
            shot.focus.z = shot.eye.z + std::cos(heading) * horizontal;
        }
        return shot;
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
        // 両方の石に逆向きの力積を与えて運動量を保存し、反発係数で跳ね返りを抑える。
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
        // カメラの時刻まで固定刻みで進め、衝突と着水の時刻をフレーム間隔に依存させない。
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
        // 深度テストで隠れた影の体積の表裏を逆向きに数え、ステンシル値が0の床だけに光を足す。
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
