#ifndef __DIRECTX_H__
#define __DIRECTX_H__

#include <d3d11.h>

#pragma comment(lib, "d3d11.lib")

#define SAFE_DELETE(p)			do{if(p){delete p; p = nullptr;}}while(0)
#define SAFE_DELETE_ARRAY(p)	do{if(p){delete[] p; p = nullptr;}}while(0)
#define SAFE_RELEASE(p)			do{if(p){p->Release(); p = nullptr;}}while(0)

class RenderTarget;
class DepthStencil;

enum BlendMode
{
	BLEND_NONE,
	BLEND_ALPHA,
	BLEND_ADD,
	BLEND_ADDALPHA,
	BLEND_SUB,
	BLEND_SCREEN,
	BLEND_MAX
};

enum SamplerState
{
	SAMPLER_LINEAR,
	SAMPLER_POINT,
	SAMPLER_MAX
};

ID3D11Device* GetDevice();
ID3D11DeviceContext* GetContext();
IDXGISwapChain* GetSwapChain();
RenderTarget* GetDefaultRTV();
DepthStencil* GetDefaultDSV();

/// @brief Direct_Xを初期化する。
HRESULT InitDirectX(HWND hWnd, UINT width, UINT height, bool fullscreen);
/// @brief Direct_Xを終了処理で解放する。
void UninitDirectX();
/// @brief 描画 Direct Xを開始する。
void BeginDrawDirectX();
/// @brief 描画 Direct Xを終える。
void EndDrawDirectX();

/// @brief 描画 Targetsを設定する。
void SetRenderTargets(UINT num, RenderTarget** ppViews, DepthStencil* pView);
/// @brief Culling モードを設定する。
void SetCullingMode(D3D11_CULL_MODE cull);
/// @brief 深度 Testを設定する。
void SetDepthTest(bool enable);
/// @brief Blend モードを設定する。
void SetBlendMode(BlendMode blend);
/// @brief Sampler 状態を設定する。
void SetSamplerState(SamplerState state);

// リサイズ用
void OnResizeDirectX(UINT width, UINT height);

// ImGui関連
void InitImGui(HWND hWnd);
/// @brief Im_Guiを終了する。
void ShutdownImGui();
/// @brief Im Gui フレームを開始する。
void BeginImGuiFrame();
/// @brief Im Gui 描画 データを描画する。
void RenderImGuiDrawData();

#endif