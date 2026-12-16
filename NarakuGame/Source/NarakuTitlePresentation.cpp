#include "NarakuTitlePresentation.h"
#include "Texture.h"
#include <DirectXMath.h>
#include "GameShaderBytecode.h"
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <vector>
#include <cstdlib>
#include <xaudio2.h>
#include "DirectXTex/DirectXTex.h"
#pragma comment(lib, "xaudio2.lib")

#pragma comment(lib, "d3dcompiler.lib")

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace
{
    struct TitleVertex { /* position は 位置を保持し、ImVec2 に渡すときに使う。 normal は 法線を保持し、条件を満たすか判定するために使う。 */ XMFLOAT3 position, normal; /* color は 色を保持し、条件を満たすか判定するために使う。 */ XMFLOAT4 color; };
    struct FrameConstants { /* viewProjection は ビュー Projectionを保持し、XMStoreFloat4x4 に渡すときに使う。 */ XMFLOAT4X4 viewProjection; /* camera は カメラを保持し、XMStoreFloat4 に渡すときに使う。 */ XMFLOAT4 camera; /* lightProjection は 光 Projectionを保持し、XMStoreFloat4x4 に渡すときに使う。 */ XMFLOAT4X4 lightProjection; /* effect は effectを作業値として保持し、処理中に更新する。 viewport は viewportを保持し、RSSetViewports に渡すときに使う。 */ XMFLOAT4 effect, viewport; };
    static_assert(sizeof(TitleVertex) == 40, "Title mesh vertex layout");
    struct TitleLighting { XMFLOAT4 impact, lantern; };
    constexpr double TitleLoopSeconds = 60.0;
    constexpr float TitleRevealSeconds = 2.5f;

    // カメラ 地点を処理する。
    XMVECTOR CameraPoint(double seconds)
    {
        // points は 地点一覧を保持し、XMLoadFloat3 に渡すときに使う。
        static const XMFLOAT3 points[] = {
            {62, 48.8f, 81.2f}, {92, 44, 24}, {72, 38, -62}, {0, 36, -94},
            {-76, 30, -62}, {-98, 32, 8}, {-58, 40, 76}, {4, 46, 102}
        };
        // segment は segmentを保持し、処理結果として呼び出し元へ返す。
        const double segment = std::fmod(seconds, 35.0) * 8.0 / 35.0;
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const int index = static_cast<int>(segment);
        return XMVectorCatmullRom(XMLoadFloat3(&points[(index + 7) % 8]),
            XMLoadFloat3(&points[index]), XMLoadFloat3(&points[(index + 1) % 8]),
            XMLoadFloat3(&points[(index + 2) % 8]), static_cast<float>(segment - index));
    }
}

struct NarakuTitlePresentation::Impl
{
    /// frame は フレームを保持し、FAILED に渡すときに使う。 letters は lettersを保持し、FAILED に渡すときに使う。
    Texture frame, letters[3];
    /// time は 時間を保持し、CameraPoint に渡すときに使う。
    double time = 0;
    /// effectsTime は effects 時間を保持し、float に渡すときに使う。
    double effectsTime = 0;
    /// shadowReady は shadowReadyのフラグ。対象の状態を表すために使う。
    bool shadowReady = false;
    /// entranceTime は entrance 時間を作業値として保持し、処理中に更新する。
    float entranceTime = 0;
    bool introComplete = false;
    /// ready は readyのフラグ。条件分岐の切り替えに使う。
    bool ready = false;
    /// indexCount は インデックス 件数を保持し、DrawIndexed に渡すときに使う。 targetWidth は 対象 幅を保持し、条件を満たすか判定するために使う。 targetHeight は 対象 高さを保持し、条件を満たすか判定するために使う。
    UINT indexCount = 0, targetWidth = 0, targetHeight = 0;
    /// context は コンテキストを保持し、条件を満たすか判定するために使う。
    ComPtr<ID3D11DeviceContext> context;
    /// vertices は 頂点一覧を保持し、条件を満たすか判定するために使う。 indices は indicesを保持し、条件を満たすか判定するために使う。 constants は constantsを保持し、条件を満たすか判定するために使う。
    ComPtr<ID3D11Buffer> vertices, indices, constants;
    /// vertexShader は 頂点 シェーダーを保持し、CreateVertexShader に渡すときに使う。
    ComPtr<ID3D11VertexShader> vertexShader;
    /// pixelShader は pixel シェーダーを保持し、CreatePixelShader に渡すときに使う。
    ComPtr<ID3D11PixelShader> pixelShader;
    /// layout は レイアウトを保持し、条件を満たすか判定するために使う。
    ComPtr<ID3D11InputLayout> layout;
    /// rasterizer は rasterizerを保持し、条件を満たすか判定するために使う。
    ComPtr<ID3D11RasterizerState> rasterizer;
    /// depthState は 深度 Stateを保持し、CreateDepthStencilState に渡すときに使う。
    ComPtr<ID3D11DepthStencilState> depthState;
    /// target は 対象を保持し、CreateTexture2D に渡すときに使う。 depth は 深度を保持し、CreateTexture2D に渡すときに使う。
    ComPtr<ID3D11Texture2D> target, depth;
    /// targetView は 対象 ビューを保持し、CreateRenderTargetView に渡すときに使う。
    ComPtr<ID3D11RenderTargetView> targetView;
    /// image は imageを保持し、CreateShaderResourceView に渡すときに使う。
    ComPtr<ID3D11ShaderResourceView> image;
    /// depthView は 深度 ビューを保持し、CreateDepthStencilView に渡すときに使う。
    ComPtr<ID3D11DepthStencilView> depthView;

    #include "NarakuTitleEffects.inl"
    #include "NarakuTitleCampSequence.inl"

    // Initialize の条件を判定して結果を返す。
    bool Initialize()
    {
        if (FAILED(frame.Create("Assets/Texture/Title/title_frame.png")) ||
            FAILED(letters[0].Create("Assets/Texture/Title/title_na_shadow.png")) ||
            FAILED(letters[1].Create("Assets/Texture/Title/title_raku_shadow.png")) ||
            FAILED(letters[2].Create("Assets/Texture/Title/title_tou_shadow.png"))) return false;
        // file は ファイルを保持し、条件を満たすか判定するために使う。
        std::ifstream file("Assets/Title/terrain.nmesh", std::ios::binary | std::ios::ate);

        if (!file) return false;
        // length は tellg から取得した 長さ。後続処理を続けられるか判定するために使う。
        const auto length = file.tellg();
        file.seekg(0);
        // header は headerを保持し、条件を満たすか判定するために使う。
        uint32_t header[4] = {};

        if (!file.read(reinterpret_cast<char*>(header), sizeof(header)) ||
            std::memcmp(header, "NTTL", 4) != 0 || header[1] != 1 ||
            header[2] == 0 || header[3] == 0 || header[3] % 3 != 0) return false;
        // vertexBytes は 頂点 Bytesを保持し、条件を満たすか判定するために使う。
        uint64_t vertexBytes = uint64_t(header[2]) * sizeof(TitleVertex);
        // indexBytes は インデックス Bytesを保持し、条件を満たすか判定するために使う。
        uint64_t indexBytes = uint64_t(header[3]) * sizeof(uint32_t);

        if (vertexBytes > UINT32_MAX || indexBytes > UINT32_MAX ||
            uint64_t(length) != sizeof(header) + vertexBytes + indexBytes) return false;
        std::vector<TitleVertex> mesh(header[2]);
        std::vector<uint32_t> meshIndices(header[3]);

        if (!file.read(reinterpret_cast<char*>(mesh.data()), vertexBytes) ||
            !file.read(reinterpret_cast<char*>(meshIndices.data()), indexBytes)) return false;
        // メッシュの要素数分を順に処理する。
        for (const auto& vertex : mesh)
        {
            const float values[] = { vertex.position.x, vertex.position.y, vertex.position.z,
                vertex.normal.x, vertex.normal.y, vertex.normal.z,
                vertex.color.x, vertex.color.y, vertex.color.z, vertex.color.w };
            // valuesの要素数分を順に処理する。
            for (float value : values) if (!std::isfinite(value)) return false;
        }

        // メッシュ Indicesの要素数分を順に処理する。
        for (uint32_t index : meshIndices) if (index >= mesh.size()) return false;
        if (!AddProps(mesh, meshIndices)) return false;
        vertexBytes = mesh.size()*sizeof(TitleVertex); indexBytes = meshIndices.size()*sizeof(uint32_t);

        // メッシュの要素数分を順に処理する。各回で vertex.color.wを更新する。
        for (auto& vertex : mesh) {
            // r は int から取得した r。後続の計算や参照に使う。 g は int から取得した g。後続の計算や参照に使う。 b は int から取得した b。後続の計算や参照に使う。
            const int r=int(vertex.color.x*255+0.5f),g=int(vertex.color.y*255+0.5f),b=int(vertex.color.z*255+0.5f);
            // color は 色を保持し、条件を満たすか判定するために使う。
            const int color=(r<<16)|(g<<8)|b;
            const int waterColors[]={0x79b3a2,0x408f88,0x337f80,0x66a99a,0x98cbc0,0x578c89,0x497f81,0x73b6bc,0x91cbd0,0x65a7b1,0x1f425e,0x346784,0x51878e};

            // 水場 Colorsの要素数分を順に処理する。各回で vertex.color.wを更新する。
            for(int water:waterColors) if(color==water && vertex.normal.y>0.5f)vertex.color.w=-1;
        }

        // device は GetDevice から取得した デバイス。処理結果として呼び出し元に返す。
        auto* device = GetDevice();

        if (FAILED(device->CreateDeferredContext(0, &context))) return false;
        // buffer は バッファを保持し、条件を満たすか判定するために使う。
        D3D11_BUFFER_DESC buffer = {};
        buffer.Usage = D3D11_USAGE_IMMUTABLE;
        buffer.ByteWidth = static_cast<UINT>(vertexBytes);
        buffer.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        // data は データを保持し、条件を満たすか判定するために使う。
        D3D11_SUBRESOURCE_DATA data = {};
        data.pSysMem = mesh.data();

        if (FAILED(device->CreateBuffer(&buffer, &data, &vertices))) return false;
        buffer.ByteWidth = static_cast<UINT>(indexBytes);
        buffer.BindFlags = D3D11_BIND_INDEX_BUFFER;
        data.pSysMem = meshIndices.data();

        if (FAILED(device->CreateBuffer(&buffer, &data, &indices))) return false;
        buffer.Usage = D3D11_USAGE_DEFAULT;
        buffer.ByteWidth = sizeof(FrameConstants);
        buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

        if (FAILED(device->CreateBuffer(&buffer, nullptr, &constants))) return false;
        indexCount = static_cast<UINT>(meshIndices.size());

        // vsを用意する。
        // vs は vsを保持し、ReadGameShaderBytecode に渡すときに使う。 ps は psを保持し、ReadGameShaderBytecode に渡すときに使う。
        ComPtr<ID3DBlob> vs, ps;

        if (FAILED(ReadGameShaderBytecode(L"Title.vs.cso", &vs)) ||
            FAILED(ReadGameShaderBytecode(L"Title.ps.cso", &ps))) return false;
        if (FAILED(device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &vertexShader)) ||
            FAILED(device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &pixelShader))) return false;
        // elements は elementsを保持し、条件を満たすか判定するために使う。
        const D3D11_INPUT_ELEMENT_DESC elements[] = {
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0}
        };

        if (FAILED(device->CreateInputLayout(elements, 3, vs->GetBufferPointer(), vs->GetBufferSize(), &layout))) return false;
        // raster は rasterを保持し、条件を満たすか判定するために使う。
        D3D11_RASTERIZER_DESC raster = {};
        raster.FillMode = D3D11_FILL_SOLID;
        raster.CullMode = D3D11_CULL_NONE;
        raster.DepthClipEnable = TRUE;

        if (FAILED(device->CreateRasterizerState(&raster, &rasterizer))) return false;
        // depthDesc は 深度 Descを保持し、CreateDepthStencilState に渡すときに使う。
        D3D11_DEPTH_STENCIL_DESC depthDesc = {};
        depthDesc.DepthEnable = TRUE;
        depthDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
        depthDesc.DepthFunc = D3D11_COMPARISON_LESS;
        return SUCCEEDED(device->CreateDepthStencilState(&depthDesc, &depthState)) && InitializeEffects();
    }

    // Resize の条件を判定して結果を返す。
    bool Resize(UINT width, UINT height)
    {
        if (width == targetWidth && height == targetHeight) return true;
        target.Reset(); depth.Reset(); targetView.Reset(); depthView.Reset(); image.Reset(); depthCopy.Reset(); depthImage.Reset();
        targetWidth = targetHeight = 0;
        // desc は descを保持し、CreateTexture2D に渡すときに使う。
        D3D11_TEXTURE2D_DESC desc = {};
        desc.Width = width; desc.Height = height;
        desc.MipLevels = desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        // device は GetDevice から取得した デバイス。後続処理を続けられるか判定するために使う。
        auto* device = GetDevice();

        if (FAILED(device->CreateTexture2D(&desc, nullptr, &target)) ||
            FAILED(device->CreateRenderTargetView(target.Get(), nullptr, &targetView)) ||
            FAILED(device->CreateShaderResourceView(target.Get(), nullptr, &image))) return false;
        desc.Format = DXGI_FORMAT_R24G8_TYPELESS;
        desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
        // depthDesc は 深度 Descを保持し、CreateDepthStencilView に渡すときに使う。
        D3D11_DEPTH_STENCIL_VIEW_DESC depthDesc={}; depthDesc.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;depthDesc.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;

        if (FAILED(device->CreateTexture2D(&desc, nullptr, &depth)) ||
            FAILED(device->CreateDepthStencilView(depth.Get(), &depthDesc, &depthView))) return false;
        desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        // viewDesc は ビュー Descを保持し、CreateShaderResourceView に渡すときに使う。
        D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc={};viewDesc.Format=DXGI_FORMAT_R24_UNORM_X8_TYPELESS;viewDesc.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;viewDesc.Texture2D.MipLevels=1;

        if(FAILED(device->CreateTexture2D(&desc,nullptr,&depthCopy))||FAILED(device->CreateShaderResourceView(depthCopy.Get(),&viewDesc,&depthImage)))return false;
        targetWidth = width; targetHeight = height;
        return true;
    }

    // Render の条件を判定して結果を返す。
    bool Render(UINT width, UINT height)
    {
        if (!Resize(width, height)) return false;
        // eye は CameraPoint から取得した eye。後続処理を続けられるか判定するために使う。
        const auto shot = TitleCamera();
        const auto eye = XMLoadFloat3(&shot.eye);
        const auto focus = XMLoadFloat3(&shot.focus);
        const float close = CampEase(3, 11, time) * (1.0f - CampEase(24, 29, time));
        const auto view = XMMatrixLookAtLH(eye, focus, XMVectorSet(0, 1, 0, 0));
        // projection は XMMatrixPerspectiveFovLH から取得した projection。XMStoreFloat4x4 に渡すときに使う。
        const auto projection = XMMatrixPerspectiveFovLH(XMConvertToRadians(52), float(width) / height, 0.2f, 600.0f);
        // frameData は フレーム データを保持し、条件を満たすか判定するために使う。
        FrameConstants frameData;
        XMStoreFloat4x4(&frameData.viewProjection, view * projection);
        XMStoreFloat4(&frameData.camera, eye);
        XMStoreFloat4x4(&frameData.lightProjection,XMMatrixLookAtLH(XMVectorSet(-100,180,-100,1),XMVectorSet(0,-30,0,1),XMVectorSet(0,1,0,0))*XMMatrixOrthographicLH(320,320,1,600));
        frameData.effect={float(effectsTime),0,fogStrength,shadows?1.0f:0.0f};
        frameData.viewport={float(width),float(height),waveStrength,0};
        context->ClearState();
        context->UpdateSubresource(constants.Get(), 0, nullptr, &frameData, 0, 0);
        const auto lantern = rope.back().position;
        const TitleLighting lighting{{camp.x + 3.2f, camp.z + campSplashZ, CampSplashAge(), 0},
            {lantern.x, lantern.y - 0.15f, lantern.z, close}};
        context->UpdateSubresource(campLighting.Get(), 0, nullptr, &lighting, 0, 0);
        context->VSSetConstantBuffers(1, 1, campLighting.GetAddressOf());
        context->PSSetConstantBuffers(1, 1, campLighting.GetAddressOf());
        // clear は clearを保持し、ClearRenderTargetView に渡すときに使う。
        const float clear[] = {0.39f, 0.55f, 0.56f, 1};
        context->ClearRenderTargetView(targetView.Get(), clear);
        context->ClearDepthStencilView(depthView.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1, 0);
        context->OMSetRenderTargets(1, targetView.GetAddressOf(), depthView.Get());
        context->OMSetDepthStencilState(depthState.Get(), 0);
        context->RSSetState(rasterizer.Get());
        // viewport は viewportを保持し、RSSetViewports に渡すときに使う。
        D3D11_VIEWPORT viewport = {0, 0, float(width), float(height), 0, 1};
        context->RSSetViewports(1, &viewport);
        // stride は strideを保持し、IASetVertexBuffers に渡すときに使う。 offset は オフセットを保持し、IASetVertexBuffers に渡すときに使う。
        UINT stride = sizeof(TitleVertex), offset = 0;
        context->IASetVertexBuffers(0, 1, vertices.GetAddressOf(), &stride, &offset);
        context->IASetIndexBuffer(indices.Get(), DXGI_FORMAT_R32_UINT, 0);
        context->IASetInputLayout(layout.Get());
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->VSSetShader(vertexShader.Get(), nullptr, 0);
        context->PSSetShader(pixelShader.Get(), nullptr, 0);
        context->VSSetConstantBuffers(0, 1, constants.GetAddressOf());
        context->PSSetConstantBuffers(0, 1, constants.GetAddressOf());
        // renderShadow は renderShadowのフラグ。条件分岐の切り替えに使う。
        const bool renderShadow = shadows && !shadowReady;

        if(renderShadow){
            context->OMSetRenderTargets(0,nullptr,shadowView.Get());
            context->ClearDepthStencilView(shadowView.Get(),D3D11_CLEAR_DEPTH,1,0);
            // shadowViewport は shadowViewportを保持し、RSSetViewports に渡すときに使う。
            D3D11_VIEWPORT shadowViewport={0,0,2048,2048,0,1};context->RSSetViewports(1,&shadowViewport);
            context->RSSetState(shadowRaster.Get());context->VSSetShader(shadowShader.Get(),nullptr,0);context->PSSetShader(nullptr,nullptr,0);
            context->DrawIndexed(indexCount,0,0);
            context->OMSetRenderTargets(1,targetView.GetAddressOf(),depthView.Get());
            context->RSSetViewports(1,&viewport);context->RSSetState(rasterizer.Get());
            context->VSSetShader(vertexShader.Get(),nullptr,0);context->PSSetShader(pixelShader.Get(),nullptr,0);
        }

        context->PSSetShaderResources(0,1,shadowImage.GetAddressOf());
        context->PSSetShaderResources(1,1,environmentImage.GetAddressOf());
        context->PSSetSamplers(0,1,comparisonSampler.GetAddressOf());context->PSSetSamplers(1,1,environmentSampler.GetAddressOf());
        context->DrawIndexed(indexCount, 0, 0);

        if(!DrawEffects(frameData,eye,focus))return false;
        // commands は commandsを保持し、条件を満たすか判定するために使う。
        ComPtr<ID3D11CommandList> commands;

        if (FAILED(context->FinishCommandList(FALSE, &commands))) return false;
        // 専用コンテキストで記録し、本編側の描画状態を復元する。
        GetContext()->ExecuteCommandList(commands.Get(), TRUE);

        if (renderShadow) shadowReady = true;
        return true;
    }
};

// NarakuTitlePresentation のインスタンスを初期化する。
NarakuTitlePresentation::NarakuTitlePresentation(bool enableAudio) : m_impl(new Impl)
{
    m_impl->LoadSettings();
    m_impl->ready = m_impl->Initialize();

    if(enableAudio)m_impl->InitializeAudio();
}
// NarakuTitlePresentation が破棄されるときに保持している状態を終了する。
NarakuTitlePresentation::~NarakuTitlePresentation() = default;

// m_impl->timeを更新する。m_impl->effectsTimeを更新する。
void NarakuTitlePresentation::Update(float deltaSeconds)
{
    // カメラ速度は周回だけに適用し、メニューのフェードは実時間で進める。
    const double next = m_impl->time + deltaSeconds * m_impl->cameraSpeed;
    if (m_impl->introComplete)
        m_impl->entranceTime = (std::min)(TitleRevealSeconds, m_impl->entranceTime + deltaSeconds);
    else if (next >= TitleLoopSeconds)
    {
        m_impl->introComplete = true;
        // 周回の境界をまたいだフレームでは、境界を越えた分だけフェードを進める。
        m_impl->entranceTime = (std::min)(TitleRevealSeconds,
            static_cast<float>((next - TitleLoopSeconds) / m_impl->cameraSpeed));
    }
    m_impl->time = std::fmod(next, TitleLoopSeconds);
    if (next >= TitleLoopSeconds) m_impl->ResetCampSequence();
    m_impl->UpdateCampSequence();
    m_impl->effectsTime += deltaSeconds;

    if(m_impl->ready)m_impl->UpdatePhysics(deltaSeconds);
}

bool NarakuTitlePresentation::SkipIntro()
{
    if (m_impl->entranceTime >= TitleRevealSeconds) return false;
    if (!m_impl->introComplete)
    {
        m_impl->time = 0;
        m_impl->ResetCampSequence();
    }
    m_impl->introComplete = true;
    m_impl->entranceTime = TitleRevealSeconds;
    return true;
}

float NarakuTitlePresentation::OverlayProgress() const
{
    return m_impl->entranceTime / TitleRevealSeconds;
}

// Rect_Filledを加える。m_impl->readyを更新する。
ImVec4 NarakuTitlePresentation::Draw(ImDrawList* draw, const ImVec2& origin, const ImVec2& size, bool flagInput)
{
    // width は 幅を保持し、処理結果として呼び出し元へ返す。
    const float width = (std::min)(size.x, size.y * 16.0f / 9.0f);
    // height は 高さを保持し、処理結果として呼び出し元へ返す。
    const float height = width * 9.0f / 16.0f;
    // art は artを保持し、処理結果として呼び出し元へ返す。
    const ImVec2 art(origin.x + (size.x - width) * 0.5f, origin.y + (size.y - height) * 0.5f);
    // end は 終了を保持し、AddImage に渡すときに使う。
    const ImVec2 end(art.x + width, art.y + height);
    draw->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), IM_COL32(10, 10, 14, 255));

    if (width < 1 || height < 1) return ImVec4(art.x, art.y, width, height);
    if (m_impl->ready) m_impl->ready = m_impl->Render(static_cast<UINT>(width), static_cast<UINT>(height));
    if (m_impl->ready)
        draw->AddImage(reinterpret_cast<ImTextureID>(m_impl->image.Get()), art, end);
    else
        draw->AddText(ImVec2(art.x + 20, art.y + 20), IM_COL32(255, 173, 134, 255),
            u8"タイトルの3D描画を初期化できませんでした。Assets/Title の配置を確認してください。");
    const float p = OverlayProgress();
    if (p <= 0.0f) return ImVec4(art.x, art.y, width, height);
    draw->PushClipRect(art, end, true);
    draw->AddRectFilledMultiColor(art, end, IM_COL32(7,8,14,20), IM_COL32(7,8,14,20),
        IM_COL32(12,6,9,125), IM_COL32(12,6,9,125));
    const auto drawImage = [&](const Texture& texture, float x, float y, float w, float h, float alpha)
    {
        if (!texture.GetResource() || alpha <= 0) return;
        draw->AddImage(reinterpret_cast<ImTextureID>(texture.GetResource()),
            ImVec2(x-w*0.5f,y-h*0.5f), ImVec2(x+w*0.5f,y+h*0.5f), ImVec2(0,0), ImVec2(1,1),
            IM_COL32(255,255,255,static_cast<int>(alpha*255)));
    };
    // 残り距離を3乗し、ロゴが定位置に近づくほどゆっくり降りるようにする。
    const float remaining = 1.0f - p;
    const float drop = height * 0.14f * remaining * remaining * remaining;
    // floatY は float Y座標を保持し、drawImage に渡すときに使う。
    const float floatY = height * 0.003f * std::sin(static_cast<float>(m_impl->time / TitleLoopSeconds) * XM_2PI * 10) - drop;

    if (p > 0.0f)
    {
        const ImVec2 frameSize(width * 0.72f, width * 0.24f);
        const ImVec2 frameOrigin(art.x + width * 0.5f - frameSize.x * 0.5f,
            art.y + height * 0.31f + floatY - frameSize.y * 0.5f);
        m_impl->UpdateLogoPointer(frameOrigin, frameSize, flagInput && p >= 1.0f);
        m_impl->DrawTitleFrame(draw, frameOrigin, frameSize,
            IM_COL32(255, 255, 255, static_cast<int>(p * 255)));
    }

    // iが3未満の範囲を順に処理する。各回で 描画 Imageを処理する。
    for (int i=0;i<3;++i)
    {
        // progress は 進捗を保持し、sin に渡すときに使う。
        // letterSize は letter サイズを保持し、drawImage に渡すときに使う。
        const float letterSize = width*0.145f;
        drawImage(m_impl->letters[i], art.x+width*(0.5f+(i-1)*0.153f),
            art.y+height*0.34f+floatY, letterSize,letterSize,p);
    }

    if (p > 0.0f)
    {
        // tagline は taglineを保持し、CalcTextSizeA に渡すときに使う。
        const char* tagline = u8"帰ってくるまでが遠足";
        // font は GetFont から取得した font。AddText に渡すときに使う。
        ImFont* font = ImGui::GetFont();
        // fontSize は font サイズを保持し、CalcTextSizeA に渡すときに使う。
        const float fontSize = (std::min)(22.0f, height * 0.024f);
        // textWidth は テキスト 幅を保持し、関連する処理で状態や値を参照するために使う。
        const float textWidth = font->CalcTextSizeA(fontSize, width, 0, tagline).x;
        // position は 位置を保持し、ImVec2 に渡すときに使う。
        const ImVec2 position(art.x + (width - textWidth) * 0.5f, art.y + height * 0.528f - drop);
        draw->AddText(font, fontSize, ImVec2(position.x + 1, position.y + 1), IM_COL32(15, 11, 10, int(245 * p)), tagline);
        draw->AddText(font, fontSize, position, IM_COL32(245, 229, 201, int(255 * p)), tagline);
    }

    draw->PopClipRect();
    return ImVec4(art.x,art.y,width,height);
}

// Confirmを処理する。
void NarakuTitlePresentation::PlayConfirm(){m_impl->Confirm();}
// 設定を描画する。
bool NarakuTitlePresentation::DrawConfig(){
    auto& p=*m_impl;
    // viewport は GetMainViewport から取得した viewport。ImVec2 に渡すときに使う。
    const auto* viewport=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x+viewport->Size.x*0.5f,viewport->Pos.y+viewport->Size.y*0.5f),ImGuiCond_Always,ImVec2(0.5f,0.5f));
    ImGui::SetNextWindowSize(ImVec2((std::max)(1.0f,(std::min)(520.0f,viewport->Size.x-24)),
        (std::max)(1.0f,(std::min)(460.0f,viewport->Size.y-24))),ImGuiCond_Always);
    // closed は closedのフラグ。条件分岐の切り替えに使う。
    bool closed=false;
    ImGui::Begin("Config",nullptr,ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoSavedSettings);
    ImGui::SliderFloat(u8"タイトル全体音量",&p.masterVolume,0,1,"%.2f");
    ImGui::SliderFloat(u8"環境音",&p.ambientVolume,0,1,"%.2f");
    ImGui::SliderFloat(u8"決定音",&p.effectVolume,0,1,"%.2f");p.ApplyVolume();
    ImGui::Separator();
    ImGui::SliderFloat(u8"カメラ速度",&p.cameraSpeed,0.25f,2,"%.2fx");
    ImGui::SliderFloat(u8"霧の濃さ",&p.fogStrength,0,2,"%.2f");
    ImGui::SliderFloat(u8"波の強さ",&p.waveStrength,0,2,"%.2f");
    ImGui::SliderFloat(u8"粒子の量",&p.particleAmount,0,1,"%.2f");
    ImGui::Checkbox(u8"影を描画",&p.shadows);

    if(!p.audioAvailable)ImGui::TextUnformatted(u8"音声を開始できませんでした。音声デバイスと素材を確認してください。");
    if(ImGui::Button(u8"保存して戻る")||ImGui::IsKeyPressed(ImGuiKey_Escape,false)){
        closed=p.SaveSettings(); if(!closed)ImGui::OpenPopup("SaveError");else p.Confirm();
    }

    if(ImGui::BeginPopup("SaveError")){ImGui::TextUnformatted(u8"設定を保存できません。保存先の書き込み権限を確認してください。");ImGui::EndPopup();}
    ImGui::End();return closed;
}
