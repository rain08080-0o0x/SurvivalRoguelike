#include "../../NarakuGame/Source/NarakuTitlePresentation.cpp"
#include "imgui_internal.h"
#include <iostream>
#include <filesystem>
#include <string>
#include <stdexcept>

namespace
{
    ComPtr<ID3D11Device> testDevice;
    ComPtr<ID3D11DeviceContext> testContext;
    void Require(bool condition, const char* message)
    {
        if (!condition) throw std::runtime_error(message);
    }
    std::vector<unsigned char> Render(NarakuTitlePresentation& title, int width, int height)
    {
        ImGui::GetIO().DisplaySize = ImVec2(float(width),float(height));
        ImGui::GetIO().DeltaTime = 1.0f/60;
        ImGui::NewFrame();
        auto* draw = ImGui::GetBackgroundDrawList();
        testContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
        const auto bounds = title.Draw(draw, ImVec2(0,0), ImVec2(float(width),float(height)));
        D3D11_PRIMITIVE_TOPOLOGY topology;
        testContext->IAGetPrimitiveTopology(&topology);
        Require(topology == D3D11_PRIMITIVE_TOPOLOGY_LINELIST, "Immediate context state was changed");
        ComPtr<ID3D11Texture2D> terrain;
        for (const auto& command : draw->CmdBuffer)
        {
            const auto id = command.GetTexID();
            if (!id) continue;
            ComPtr<ID3D11Resource> resource;
            reinterpret_cast<ID3D11ShaderResourceView*>(id)->GetResource(&resource);
            ComPtr<ID3D11Texture2D> texture;
            if (FAILED(resource.As(&texture))) continue;
            D3D11_TEXTURE2D_DESC desc;
            texture->GetDesc(&desc);
            if ((desc.BindFlags & D3D11_BIND_RENDER_TARGET) != 0) { terrain = texture; break; }
        }
        Require(terrain != nullptr, "Title did not produce a 3D texture");
        D3D11_TEXTURE2D_DESC desc;
        terrain->GetDesc(&desc);
        Require(desc.Width == UINT(bounds.z) && desc.Height == UINT(bounds.w), "Incorrect render size");
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = desc.MiscFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> staging;
        Require(SUCCEEDED(testDevice->CreateTexture2D(&desc,nullptr,&staging)), "Readback creation failed");
        testContext->CopyResource(staging.Get(),terrain.Get());
        D3D11_MAPPED_SUBRESOURCE mapped;
        Require(SUCCEEDED(testContext->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped)), "Readback failed");
        std::vector<unsigned char> pixels(desc.Width*desc.Height*4);
        for (UINT row=0; row<desc.Height; ++row)
            std::memcpy(pixels.data()+row*desc.Width*4, static_cast<unsigned char*>(mapped.pData)+row*mapped.RowPitch,desc.Width*4);
        testContext->Unmap(staging.Get(),0);
        ImGui::EndFrame();
        return pixels;
    }
}

ID3D11Device* GetDevice() { return testDevice.Get(); }
ID3D11DeviceContext* GetContext() { return testContext.Get(); }
IDXGISwapChain* GetSwapChain() { return nullptr; }

struct TitlePresentationTestAccess
{
    static void CheckPhysics(NarakuTitlePresentation& title)
    {
        auto& state = *title.m_impl;
        for (const auto* points : {&state.cloth, &state.rope})
        {
            Require(!points->empty(), "Physics was not initialized");
            bool moved = false;
            for (const auto& point : *points)
            {
                const float distance = XMVectorGetX(XMVector3Length(
                    XMLoadFloat3(&point.position) - XMLoadFloat3(&point.rest)));
                Require(std::isfinite(distance) && distance < 8, "Physics diverged");
                if (point.fixed) Require(distance == 0, "A fixed point moved");
                else if (distance > 0.01f) moved = true;
            }
            Require(moved, "Physics did not move");
        }
        Require(state.cloth.size() == state.FlagColumns * state.FlagRows, "Unexpected flag grid size");
        for (size_t i = 0; i < state.cloth.size(); ++i)
            Require(state.cloth[i].fixed == (i % state.FlagColumns == 0), "Flag is not pinned along its pole edge");

        const auto& freeEdge = state.cloth[state.FlagRows / 2 * state.FlagColumns + state.FlagColumns - 1];
        const auto position = freeEdge.position;
        const auto sampleLogoFlags = [&]() {
            ImGui::NewFrame();
            auto* draw = ImGui::GetBackgroundDrawList();
            const int first = draw->VtxBuffer.Size;
            state.DrawTitleFrame(draw, ImVec2(0, 0), ImVec2(2172, 724), IM_COL32_WHITE);
            float movement[2]{};
            for (int i = first; i < draw->VtxBuffer.Size; ++i)
            {
                const auto& vertex = draw->VtxBuffer[i];
                const float x = vertex.uv.x * 2172.0f, y = vertex.uv.y * 724.0f;
                const float dx = vertex.pos.x - x, dy = vertex.pos.y - y;
                if (y > 480.5f && y < 709.5f && x > 241.5f && x < 357.5f)
                    movement[0] += dx;
                else if (y > 480.5f && y < 709.5f && x > 1824.5f && x < 1941.5f)
                    movement[1] += dx;
                else
                    Require(std::fabs(dx) < 0.001f && std::fabs(dy) < 0.001f,
                        "The title frame moved outside the banners");
            }
            ImGui::EndFrame();
            return std::pair<float, float>{movement[0], movement[1]};
        };
        const auto before = sampleLogoFlags();
        for (int frame = 0; frame < 30; ++frame) title.Update(1.0f / 60.0f);
        Require(std::fabs(freeEdge.position.z - position.z) > 0.001f, "Flag stopped fluttering");
        const auto after = sampleLogoFlags();
        Require(std::fabs(before.first - after.first) > 0.01f && std::fabs(before.second - after.second) > 0.01f,
            "One of the title banners stopped fluttering");

        const auto checkClick = [&](float imageX, int clickedFlag) {
            const auto leftBefore = state.logoFlags[0];
            const auto rightBefore = state.logoFlags[1];
            const ImVec2 mouse(10 + imageX * 0.5f, 20 + 515 * 0.5f);
            state.BeginLogoGrab(state.FindLogoFlag(mouse, ImVec2(10, 20), ImVec2(1086, 362)), mouse);
            state.EndLogoGrab(true);
            for (int flag = 0; flag < 2; ++flag)
            {
                const auto& previous = flag == 0 ? leftBefore : rightBefore;
                bool receivedGust = false;
                for (size_t i = 0; i < previous.size(); ++i)
                {
                    const float impulse = previous[i].velocity.z - state.logoFlags[flag][i].velocity.z;
                    if (previous[i].fixed || flag != clickedFlag)
                        Require(impulse == 0.0f, "Click moved a pinned point or the other banner");
                    else if (impulse > 1.0f)
                        receivedGust = true;
                }
                Require(receivedGust == (flag == clickedFlag), "Click did not produce a local gust");
            }
        };
        checkClick(1086.0f, -1);
        checkClick(297.0f, 0);
        checkClick(1881.0f, 1);

        const ImVec2 size(2172, 724);
        const ImVec2 press(1881, 530);
        state.BeginLogoGrab(state.FindLogoFlag(press, ImVec2(0,0), size), press);
        Require(state.logoGrab.hit.flag == 1, "Right banner did not capture press");
        state.MoveLogoGrab(press, size, false);
        Require(!state.logoGrab.pulling, "Click was immediately treated as drag");
        state.MoveLogoGrab(press, size, true);
        Require(state.logoGrab.pulling, "Long press did not hold the banner");
        const int held = state.logoGrab.point;
        const auto initial = state.logoFlags[1][held].position;
        const auto fixed = state.logoFlags[1][held / state.FlagColumns * state.FlagColumns].position;
        state.MoveLogoGrab(ImVec2(press.x - 55, press.y + 20), size, false);
        for (int frame = 0; frame < 14; ++frame) title.Update(1.0f / 60.0f);
        const auto pulled = state.logoFlags[1][held].position;
        Require(pulled.z < initial.z - 0.3f && pulled.y > initial.y, "Held cloth did not follow the pointer");
        const auto anchor = state.logoFlags[1][held / state.FlagColumns * state.FlagColumns].position;
        Require(anchor.y == fixed.y && anchor.z == fixed.z, "Dragging moved the flag attachment");
        state.EndLogoGrab(true);
        Require(!state.logoGrab.pulling && state.logoGrab.hit.flag < 0, "Release did not clear the flag grip");
        for (int frame = 0; frame < 60; ++frame) title.Update(1.0f / 60.0f);
        Require(std::fabs(state.logoFlags[1][held].position.z - pulled.z) > 0.2f,
            "Released banner did not spring back");
    }

    static void CheckIntro(NarakuTitlePresentation& title)
    {
        auto& state = *title.m_impl;
        const auto checkOverlay = [&](bool expected) {
            ImGui::NewFrame();
            auto* draw = ImGui::GetBackgroundDrawList();
            title.Draw(draw, ImVec2(0, 0), ImVec2(640, 360));
            const auto logo = reinterpret_cast<ImTextureID>(state.frame.GetResource());
            bool visible = false;
            for (const auto& command : draw->CmdBuffer)
                visible |= command.GetTexID() == logo && command.ElemCount > 0;
            ImGui::EndFrame();
            Require(visible == expected, "Drawn title overlay did not match the intro state");
        };
        state.cameraSpeed = 1.0f;
        Require(title.OverlayProgress() == 0, "Title overlay was visible at launch");
        checkOverlay(false);
        title.Update(59.75f);
        Require(title.OverlayProgress() == 0, "Title overlay was visible during the first circuit");
        checkOverlay(false);
        title.Update(0.5f);
        Require(std::fabs(title.OverlayProgress() - 0.1f) < 0.0001f, "Title reveal did not start at the loop seam");
        checkOverlay(true);
        title.Update(2.25f);
        Require(title.OverlayProgress() == 1, "Title overlay did not finish the reveal");
        title.Update(60);
        Require(title.OverlayProgress() == 1, "Title overlay hid on a later circuit");

        const auto checkHeading = [&](double start, double end) {
            const auto headingAt = [&](double t) {
                const auto shot = state.TitleCameraAt(t);
                return std::atan2(shot.focus.x - shot.eye.x, shot.focus.z - shot.eye.z);
            };
            constexpr double step = 1.0 / 60.0;
            for (double t = start; t + step <= end; t += step)
            {
                const float turn = std::remainder(headingAt(t + step) - headingAt(t), XM_2PI);
                Require(std::fabs(turn) < XMConvertToRadians(45.0f) * step,
                    "Camp or lower shaft camera heading changed too quickly");
            }
        };
        checkHeading(0, 18.3);
        checkHeading(27, 41);

        state.time = 41;
        // 第四層の葉と第五層の屋上は、書き出し済みタイトル地形でそれぞれ約 -159 と -221。
        const auto basin = state.TitleCamera();
        Require(basin.eye.y < -140.0f && basin.focus.y < -155.0f && basin.focus.x > 45.0f,
            "Camera did not frame the fourth-layer basin in the exported mesh coordinates");
        const auto fourth = Render(title, 640, 360);
        state.time = 52;
        const auto fifth = state.TitleCamera();
        Require(fifth.eye.y < -200.0f && fifth.eye.y > -220.0f &&
            std::fabs(fifth.focus.y + 221.2f) < 2.0f && std::fabs(fifth.focus.x) < 0.1f,
            "Camera did not frame Ido Front in the exported mesh coordinates");
        Require(Render(title, 640, 360) != fourth, "The fourth and fifth layers did not render distinct shots");
        const auto speedAt = [&](double seconds) {
            const auto a = state.TitleCameraAt(seconds - 0.01);
            const auto b = state.TitleCameraAt(seconds + 0.01);
            return XMVectorGetX(XMVector3Length(XMLoadFloat3(&b.eye) - XMLoadFloat3(&a.eye))) / 0.02f;
        };
        const float cruise = speedAt(57.0);
        Require(std::fabs(speedAt(58.5) - cruise) < cruise * 0.03f, "Return did not cruise at a steady speed");
        Require(speedAt(56.2) < cruise && speedAt(59.7) < cruise, "Return did not accelerate and brake");
        state.time = 60 - 0.001;
        const auto beforeSeam = state.TitleCamera();
        state.time = 0;
        const auto opening = state.TitleCamera();
        state.time = 0.001;
        const auto afterSeam = state.TitleCamera();
        const auto velocityBefore = (XMLoadFloat3(&opening.eye) - XMLoadFloat3(&beforeSeam.eye)) / 0.001f;
        const auto velocityAfter = (XMLoadFloat3(&afterSeam.eye) - XMLoadFloat3(&opening.eye)) / 0.001f;
        Require(XMVectorGetX(XMVector3Length(velocityAfter - velocityBefore)) < 0.35f, "Deep circuit velocity seam");

        state.introComplete = false;
        state.entranceTime = 0;
        state.time = 52;
        Require(title.SkipIntro() && title.OverlayProgress() == 1 && state.time == 0,
            "Skipping the first circuit did not return to the opening and reveal the title");
        checkOverlay(true);
        Require(!title.SkipIntro(), "The visible title consumed a later confirm");

        state.entranceTime = 0.5f;
        state.time = 0.5;
        Require(title.SkipIntro() && title.OverlayProgress() == 1 && state.time == 0.5,
            "Skipping the title fade restarted the camera");
        state.time = 2.5;
    }

    static void CheckCampSequence(NarakuTitlePresentation& title)
    {
        auto& state = *title.m_impl;
        auto seek = [&](double time) {
            state.time = time;
            state.UpdateCampSequence();
        };
        seek(0);
        seek(12.1);
        auto rear = state.campStones[0], front = state.campStones[1];
        rear.z = front.z + rear.radius + front.radius - 0.01f;
        const float before = rear.mass * rear.speed + front.mass * front.speed;
        Require(state.CollideCampStones(rear, front), "Stones did not collide while approaching");
        const float after = rear.mass * rear.speed + front.mass * front.speed;
        Require(std::fabs(before - after) < 0.0001f && front.speed < rear.speed, "Collision lost momentum");

        seek(14);
        Require(state.campContact && state.campSplashTime > 12 && state.campSplashZ > -3 && state.campSplashZ < -0.44f,
            "Collision did not send the stone into the pool");
        seek(state.campSplashTime + 0.25);
        std::vector<TitleVertex> drops;
        state.particleAmount = 1;
        state.AddCampSplash(drops, XMVectorSet(1,0,0,0), XMVectorSet(0,1,0,0));
        Require(!drops.empty() && state.CampSplashAge() > 0, "Splash and ripple did not start at impact");
        const double impact = state.campSplashTime;
        seek(impact + 0.6);
        const auto waterShot = state.TitleCamera();
        Require(std::fabs(waterShot.focus.x - (state.camp.x + 3.2f)) < 0.05f &&
                std::fabs(waterShot.focus.z - (state.camp.z + state.campSplashZ)) < 0.5f,
            "The water shot missed the point of impact");
        state.particleAmount = 0;
        const auto rippling = Render(title, 640, 360);
        state.campSplashTime = state.time - 3.0;
        const auto still = Render(title, 640, 360);
        Require(still.size() == rippling.size(), "Ripple test render changed size");
        int ripplePixels = 0;
        for (size_t i = 0; i < still.size(); i += 4)
            if (std::abs(int(rippling[i + 1]) - int(still[i + 1])) > 10) ++ripplePixels;
        Require(ripplePixels > 120, "The ripple was too small or faint in the water shot");
        state.campSplashTime = impact;
        state.particleAmount = 1;

        seek(17);
        std::vector<TitleVertex> flat, raised;
        state.AddCampGeometry(flat);
        seek(22);
        const auto emblem = state.TitleCamera();
        Require(std::fabs(emblem.focus.x - (state.camp.x + 0.6f)) < 0.05f &&
                std::fabs(emblem.focus.z - (state.camp.z - 2.1f)) < 0.05f,
            "The emblem shot did not center the stone slab");
        state.AddCampGeometry(raised);
        Require(flat.size() == raised.size(), "Relief changed mesh topology");
        bool morphed = false;
        for (size_t i = 0; i < flat.size(); ++i)
            morphed |= raised[i].position.z - flat[i].position.z > 0.2f;
        Require(morphed, "Tower relief did not rise from the slab");

        seek(10.5);
        state.shadows = true;
        Render(title, 640, 360);
        D3D11_TEXTURE2D_DESC desc{};
        state.depth->GetDesc(&desc);
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> stencilReadback;
        Require(SUCCEEDED(testDevice->CreateTexture2D(&desc, nullptr, &stencilReadback)), "Stencil readback creation failed");
        const auto countStencil = [&]() {
            testContext->CopyResource(stencilReadback.Get(), state.depth.Get());
            D3D11_MAPPED_SUBRESOURCE mapped{};
            Require(SUCCEEDED(testContext->Map(stencilReadback.Get(), 0, D3D11_MAP_READ, 0, &mapped)),
                "Stencil readback failed");
            int count = 0;
            for (UINT y = 0; y < desc.Height; ++y)
            {
                const auto* row = static_cast<const uint32_t*>(static_cast<const void*>(
                    static_cast<const unsigned char*>(mapped.pData) + y * mapped.RowPitch));
                for (UINT x = 0; x < desc.Width; ++x) if ((row[x] >> 24) != 0) ++count;
            }
            testContext->Unmap(stencilReadback.Get(), 0);
            return count;
        };
        Require(countStencil() > 0, "Lantern shadow volume did not write stencil pixels");
        state.shadows = false;
        Render(title, 640, 360);
        Require(countStencil() == 0, "Stencil shadow persisted with shadows disabled");
        state.shadows = true;
        seek(0);
        Require(!state.campContact && state.CampSplashAge() < 0 && state.CampRelief() == 0,
            "Camp sequence did not reset at the loop boundary");
    }

    static void CheckSettings(NarakuTitlePresentation& title)
    {
        auto& state = *title.m_impl;
        const auto root = std::filesystem::current_path();
        const auto sandbox = root / "Temp" / "TitlePresentationTests" /
            ("settings-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64()));
        std::filesystem::create_directories(sandbox / "Assets");
        std::filesystem::current_path(sandbox);
        state.masterVolume = 0.35f;
        state.cameraSpeed = 1.25f;
        state.shadows = false;
        const bool saved = state.SaveSettings();
        state.masterVolume = 1;
        state.cameraSpeed = 1;
        state.shadows = true;
        state.LoadSettings();
        std::filesystem::current_path(root);
        Require(saved && state.masterVolume == 0.35f && state.cameraSpeed == 1.25f && !state.shadows,
            "Settings did not round trip");
    }
};

int main()
{
    try
    {
        Require(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)),"COM initialization failed");
        Require(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,
            D3D11_SDK_VERSION,&testDevice,nullptr,&testContext)),"WARP initialization failed");
        ImGui::CreateContext();
        ImGui::GetIO().IniFilename = nullptr;
        unsigned char* fontPixels; int fontWidth,fontHeight;
        ImGui::GetIO().Fonts->GetTexDataAsRGBA32(&fontPixels,&fontWidth,&fontHeight);
        Texture fontTexture;
        Require(SUCCEEDED(fontTexture.Create(DXGI_FORMAT_R8G8B8A8_UNORM,fontWidth,fontHeight,fontPixels)),
            "Font texture creation failed");
        ImGui::GetIO().Fonts->SetTexID(reinterpret_cast<ImTextureID>(fontTexture.GetResource()));
        {
            NarakuTitlePresentation title(false);
            const auto first = Render(title,320,180);
            size_t varied = 0;
            for (size_t i=4;i<first.size();i+=4)
                if (first[i]!=first[0] || first[i+1]!=first[1] || first[i+2]!=first[2]) ++varied;
            Require(varied > 1000,"Terrain image is effectively empty");
            TitlePresentationTestAccess::CheckIntro(title);
            title.Update(17.5f);
            Require(first != Render(title,320,180),"Camera did not move");
            title.Update(17.5f);
            Require(!Render(title,320,180).empty(),"Effects did not render after first loop");
            title.Update(35);
            Require(!Render(title,320,180).empty(),"Effects did not render after second loop");
            for(int i=0;i<6300;i++)title.Update(1.0f/60);
            Require(!Render(title,320,180).empty(),"Effects failed after 105 seconds");
            TitlePresentationTestAccess::CheckPhysics(title);
            TitlePresentationTestAccess::CheckCampSequence(title);
            Render(title,480,270);
            Render(title,240,320);
            TitlePresentationTestAccess::CheckSettings(title);
        }
        const float epsilon = 0.001f;
        const auto seam = CameraPoint(0);
        const auto before = (seam-CameraPoint(35-epsilon))/epsilon;
        const auto after = (CameraPoint(epsilon)-seam)/epsilon;
        Require(XMVectorGetX(XMVector3Length(before-after))<0.04f,"Camera velocity seam");
        for (int frame=0;frame<3500;++frame)
            Require(XMVectorGetY(CameraPoint(frame*0.01))>16.16f,"Camera intersects terrain height envelope");
        ImGui::DestroyContext();
        testContext.Reset(); testDevice.Reset();
        CoUninitialize();
        std::cout << "PASS: intro reveal, deep camera, flag click and grab, momentum, splash, relief morph, GPU stencil, settings and context restoration\n";
        return 0;
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
