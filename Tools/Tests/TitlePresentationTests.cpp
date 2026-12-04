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
            state.ApplyLogoGust(ImVec2(10 + imageX * 0.5f, 20 + 515 * 0.5f),
                ImVec2(10, 20), ImVec2(1086, 362));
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
            title.Update(17.5f);
            Require(first != Render(title,320,180),"Camera did not move");
            title.Update(17.5f);
            Require(!Render(title,320,180).empty(),"Effects did not render after first loop");
            title.Update(35);
            Require(!Render(title,320,180).empty(),"Effects did not render after second loop");
            for(int i=0;i<6300;i++)title.Update(1.0f/60);
            Require(!Render(title,320,180).empty(),"Effects failed after 105 seconds");
            TitlePresentationTestAccess::CheckPhysics(title);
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
        std::cout << "PASS: terrain pixels, moving camera, 105 seconds of cloth and rope, settings round trip, resize, camera clearance, velocity seam, context restoration\n";
        return 0;
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
