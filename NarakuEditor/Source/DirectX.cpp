#include "DirectX.h"
#include "Texture.h"
#include "Input.h"
// ImGui
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <string>

//--- グローバル変数
ID3D11Device*				g_pDevice;
// g_pContext は p コンテキストを保持し、処理結果として呼び出し元へ返す。
ID3D11DeviceContext*		g_pContext;
// g_pSwapChain は g_pSwapChainを保持し、処理結果として呼び出し元へ返す。
IDXGISwapChain*				g_pSwapChain;
// g_pRTV は g_pRTVを保持し、処理結果として呼び出し元へ返す。
RenderTarget*				g_pRTV;
// g_pDSV は g_pDSVを保持し、処理結果として呼び出し元へ返す。
DepthStencil*				g_pDSV;
// g_pRasterizerState は g_pRasterizerStateを保持し、CreateRasterizerState に渡すときに使う。
ID3D11RasterizerState*		g_pRasterizerState[3];
// g_pDepthStencilState は p 深度 Stencil Stateを保持し、CreateDepthStencilState に渡すときに使う。
ID3D11DepthStencilState*	g_pDepthStencilState[2];
// g_pBlendState は g_pBlendStateを保持し、CreateBlendState に渡すときに使う。
ID3D11BlendState*			g_pBlendState[BLEND_MAX];
// g_pSamplerState は g_pSamplerStateを保持し、CreateSamplerState に渡すときに使う。
ID3D11SamplerState*			g_pSamplerState[SAMPLER_MAX];
// ImGui初期化フラグ
static bool g_ImGuiInitialized = false;


// デバイスを取得する。
ID3D11Device* GetDevice()
{
	return g_pDevice;
}
// コンテキストを取得する。
ID3D11DeviceContext* GetContext()
{
	return g_pContext;
}
// Swap_Chainを取得する。
IDXGISwapChain* GetSwapChain()
{
	return g_pSwapChain;
}
// 既定 RTVを取得する。
RenderTarget* GetDefaultRTV()
{
	return g_pRTV;
}
// 既定 DSVを取得する。
DepthStencil* GetDefaultDSV()
{
	return g_pDSV;
}

// Direct_Xを初期化する。
HRESULT InitDirectX(HWND hWnd, UINT width, UINT height, bool fullscreen)
{
	// hr は hrを保持し、処理結果として呼び出し元へ返す。
	HRESULT	hr = E_FAIL;
	// sd は sdを保持し、処理結果として呼び出し元へ返す。
	DXGI_SWAP_CHAIN_DESC sd;
	ZeroMemory(&sd, sizeof(sd));						// ゼロクリア
	sd.BufferDesc.Width = width;						// バックバッファの幅
	sd.BufferDesc.Height = height;						// バックバッファの高さ
	sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;	// バックバッファフォーマット(R,G,B,A)
	sd.SampleDesc.Count = 1;							// マルチサンプルの数
	sd.BufferDesc.RefreshRate.Numerator = 1000;
	sd.BufferDesc.RefreshRate.Denominator = 1;
	sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;	// バックバッファの使用方法
	sd.BufferCount = 1;									// バックバッファの数
	sd.OutputWindow = hWnd;								// 関連付けるウインドウ
	sd.Windowed = fullscreen ? FALSE : TRUE;
	sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

	// ドライバの種類
	D3D_DRIVER_TYPE driverTypes[] =
	{
		D3D_DRIVER_TYPE_HARDWARE,	// GPUで描画
		D3D_DRIVER_TYPE_WARP,		// 高精度(低速
		D3D_DRIVER_TYPE_REFERENCE,	// CPUで描画
	};
	// numDriverTypes は ARRAYSIZE から取得した 数 Driver Types。後続の計算や参照に使う。
	UINT numDriverTypes = ARRAYSIZE(driverTypes);

	// create デバイス フラグを用意する。
	// createDeviceFlags は create デバイス フラグを保持し、条件を満たすか判定するために使う。
	UINT createDeviceFlags = 0;
#ifdef _DEBUG
	createDeviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

	// 機能レベル
	D3D_FEATURE_LEVEL featureLevels[] =
	{
		D3D_FEATURE_LEVEL_11_1,		// DirectX11.1対応GPUレベル
		D3D_FEATURE_LEVEL_11_0,		// DirectX11対応GPUレベル
		D3D_FEATURE_LEVEL_10_1,		// DirectX10.1対応GPUレベル
		D3D_FEATURE_LEVEL_10_0,		// DirectX10対応GPUレベル
		D3D_FEATURE_LEVEL_9_3,		// DirectX9.3対応GPUレベル
		D3D_FEATURE_LEVEL_9_2,		// DirectX9.2対応GPUレベル
		D3D_FEATURE_LEVEL_9_1		// Direct9.1対応GPUレベル
	};
	// numFeatureLevels は ARRAYSIZE から取得した 数 Feature Levels。処理結果として呼び出し元に返す。
	UINT numFeatureLevels = ARRAYSIZE(featureLevels);

	// driverTypeを用意する。
	// driverType は driverTypeを保持し、tryCreateDeviceAndSwapChain に渡すときに使う。
	D3D_DRIVER_TYPE driverType;
	// featureLevel は featureLevelを保持し、処理結果として呼び出し元へ返す。
	D3D_FEATURE_LEVEL featureLevel;

	// try Create デバイス And Swap Chainを用意する。
	// tryCreateDeviceAndSwapChain は try Create デバイス And Swap Chainを保持し、関連する処理で状態や値を参照するために使う。
	auto tryCreateDeviceAndSwapChain = [&](UINT flags, D3D_DRIVER_TYPE type) -> HRESULT
	{
		SAFE_RELEASE(g_pContext);
		SAFE_RELEASE(g_pDevice);
		SAFE_RELEASE(g_pSwapChain);
		// NULL は ディスプレイデバイスのアダプタ（NULLの場合最初に見つかったアダプタ）。
		// type は デバイスドライバのタイプ。
		// NULL は ソフトウェアラスタライザを使用する場合に指定する。
		// flags は デバイスフラグ。
		// featureLevels は 機能レベル。
		// numFeatureLevels は 機能レベル数。
		// &sd は スワップチェインの設定。
		// &g_pSwapChain は IDXGISwapChainインタフェース。
		// &g_pDevice は ID3D11Deviceインタフェース。
		// &featureLevel は サポートされている機能レベル。
		return D3D11CreateDeviceAndSwapChain(
			NULL,
			type,
			NULL,
			flags,
			featureLevels,
			numFeatureLevels,
			D3D11_SDK_VERSION,
			&sd,
			&g_pSwapChain,
			&g_pDevice,
			&featureLevel,
			&g_pContext);			// デバイスコンテキスト
	};

	// driverTypeIndexがnumDriverTypes未満の範囲を順に処理する。各回で driverTypeを更新する。hrを更新する。
	// driverTypeIndex は driver Type インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (UINT driverTypeIndex = 0; driverTypeIndex < numDriverTypes; ++driverTypeIndex)
	{
		driverType = driverTypes[driverTypeIndex];
		hr = tryCreateDeviceAndSwapChain(createDeviceFlags, driverType);
#ifdef _DEBUG
		if (FAILED(hr) && (createDeviceFlags & D3D11_CREATE_DEVICE_DEBUG))
		{
			hr = tryCreateDeviceAndSwapChain(createDeviceFlags & ~D3D11_CREATE_DEVICE_DEBUG, driverType);
		}
#endif
		if (SUCCEEDED(hr)) {
			break;
		}
	}

	if (FAILED(hr)) {
		return hr;
	}

	//--- レンダーターゲット設定
	g_pRTV = new RenderTarget();

	if (FAILED(hr = g_pRTV->CreateFromScreen()))
		return hr;
	g_pDSV = new DepthStencil();

	if (FAILED(hr = g_pDSV->Create(g_pRTV->GetWidth(), g_pRTV->GetHeight(), false)))
		return hr;
	SetRenderTargets(1, &g_pRTV, g_pDSV);

	//--- カリング設定
	D3D11_RASTERIZER_DESC rasterizer = {};
	D3D11_CULL_MODE cull[] = {
		D3D11_CULL_NONE,
		D3D11_CULL_FRONT,
		D3D11_CULL_BACK
	};
	rasterizer.FillMode = D3D11_FILL_SOLID;
	rasterizer.FrontCounterClockwise = false;

	// iが3未満の範囲を順に処理する。各回で rasterizer.CullModeを更新する。hrを更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (int i = 0; i < 3; ++i)
	{
		rasterizer.CullMode = cull[i];
		hr = g_pDevice->CreateRasterizerState(&rasterizer, &g_pRasterizerState[i]);

		if (FAILED(hr)) { return hr; }
	}

	SetCullingMode(D3D11_CULL_BACK);

	//--- 深度テスト
	// https://learn.microsoft.com/ja-jp/windows/win32/direct3d11/d3d10-graphics-programming-guide-depth-stencil
	// https://qiita.com/wyt5818956/items/a2a36a1e6c7910512e7a
	// dsDesc は dsDescを保持し、CreateDepthStencilState に渡すときに使う。
	D3D11_DEPTH_STENCIL_DESC dsDesc = {};
	// depth test parameter
	dsDesc.DepthEnable = true;
	dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	dsDesc.DepthFunc = D3D11_COMPARISON_LESS;
	// stencil test parameter
	dsDesc.StencilEnable = true;
	dsDesc.StencilReadMask = 0xFF;
	dsDesc.StencilWriteMask = 0xFF;
	// stencil operations
	dsDesc.FrontFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;
	dsDesc.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_INCR;
	dsDesc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
	dsDesc.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS;
	dsDesc.BackFace = dsDesc.FrontFace;
	dsDesc.BackFace.StencilFailOp = D3D11_STENCIL_OP_DECR;
	// create state
	g_pDevice->CreateDepthStencilState(&dsDesc, &g_pDepthStencilState[0]);
	dsDesc.DepthEnable = false;
	g_pDevice->CreateDepthStencilState(&dsDesc, &g_pDepthStencilState[1]);
	SetDepthTest(false);

	//--- アルファブレンディング
	// https://pgming-ctrl.com/directx11/blend/
	// blendDesc は blendDescを保持し、CreateBlendState に渡すときに使う。
	D3D11_BLEND_DESC blendDesc = {};
	blendDesc.AlphaToCoverageEnable = FALSE;
	blendDesc.IndependentBlendEnable = FALSE;
	blendDesc.RenderTarget[0].BlendEnable = TRUE;
	blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
	blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	D3D11_BLEND blend[BLEND_MAX][2] = {
		{D3D11_BLEND_ONE, D3D11_BLEND_ZERO},
		{D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA},
		{D3D11_BLEND_ONE, D3D11_BLEND_ONE},
		{D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_ONE},
		{D3D11_BLEND_ZERO, D3D11_BLEND_INV_SRC_COLOR},
		{D3D11_BLEND_INV_DEST_COLOR, D3D11_BLEND_ONE},
	};

	// iがBLEND_MAX未満の範囲を順に処理する。各回で blendDesc.RenderTarget[0].SrcBlendを更新する。blendDesc.RenderTarget[0].DestBlendを更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (int i = 0; i < BLEND_MAX; ++i)
	{
		blendDesc.RenderTarget[0].SrcBlend = blend[i][0];
		blendDesc.RenderTarget[0].DestBlend = blend[i][1];
		hr = g_pDevice->CreateBlendState(&blendDesc, &g_pBlendState[i]);

		if (FAILED(hr)) { return hr; }
	}

	SetBlendMode(BLEND_ALPHA);

	// サンプラー
	D3D11_SAMPLER_DESC samplerDesc = {};
	D3D11_FILTER filter[] = {
		D3D11_FILTER_MIN_MAG_MIP_LINEAR,
		D3D11_FILTER_MIN_MAG_MIP_POINT,
	};
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;

	// iがSAMPLER_MAX未満の範囲を順に処理する。各回で samplerDesc.Filterを更新する。hrを更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (int i = 0; i < SAMPLER_MAX; ++i)
	{
		samplerDesc.Filter = filter[i];
		hr = g_pDevice->CreateSamplerState(&samplerDesc, &g_pSamplerState[i]);

		if (FAILED(hr)) { return hr; }
	}

	SetSamplerState(SAMPLER_LINEAR);

	// Im_Guiを初期化する。
	InitImGui(hWnd);

	// S_OKを返す。
	return S_OK;
}

// Direct_Xを終了処理で解放する。
void UninitDirectX()
{
	// 先に ImGui を終了させる（D3Dリソース解放の前）
	ShutdownImGui();

	// SAFE_DELETEを処理する。
	SAFE_DELETE(g_pDSV);
	SAFE_DELETE(g_pRTV);

	// iがSAMPLER_MAX未満の範囲を順に処理する。各回で SAFE_RELEASEを処理する。
	for (int i = 0; i < SAMPLER_MAX; ++i)
		SAFE_RELEASE(g_pSamplerState[i]);
	// iがBLEND_MAX未満の範囲を順に処理する。各回で SAFE_RELEASEを処理する。
	for (int i = 0; i < BLEND_MAX; ++i)
		SAFE_RELEASE(g_pBlendState[i]);
	// iが2未満の範囲を順に処理する。各回で SAFE_RELEASEを処理する。
	for (int i = 0; i < 2; ++i)
		SAFE_RELEASE(g_pDepthStencilState[i]);
	// iが3未満の範囲を順に処理する。各回で SAFE_RELEASEを処理する。
	for(int i = 0; i < 3; ++ i)
		SAFE_RELEASE(g_pRasterizerState[i]);
	if(g_pContext)
		g_pContext->ClearState();
	SAFE_RELEASE(g_pContext);

	if(g_pSwapChain)
		g_pSwapChain->SetFullscreenState(false, NULL);
	SAFE_RELEASE(g_pSwapChain);
	SAFE_RELEASE(g_pDevice);
}

// 描画 Direct Xを開始する。
void BeginDrawDirectX()
{
	// ImGui フレーム開始
	BeginImGuiFrame();
	// color は 色を保持し、Clear に渡すときに使う。
	float color[4] = { 0, 0, 0, 1.0f };
	g_pRTV->Clear(color);
	g_pDSV->Clear();
}
// 描画 Direct Xを終える。
void EndDrawDirectX()
{
	// ImGui の描画
	RenderImGuiDrawData();

	// ★ Viewports（外部ウィンドウ）用の描画処理
	if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
	{
		ImGui::UpdatePlatformWindows();
		ImGui::RenderPlatformWindowsDefault();
		SetRenderTargets(1, &g_pRTV, g_pDSV);
	}

	g_pSwapChain->Present(1, 0);
}


// ウィンドウサイズ更新時の処理
void OnResizeDirectX(UINT width, UINT height)
{
	if (!g_pDevice || !g_pSwapChain || width == 0 || height == 0)
		return;

	// いったん現在のレンダーターゲットのバインドを外す
	ID3D11RenderTargetView* nullRTV[1] = { nullptr };
	g_pContext->OMSetRenderTargets(1, nullRTV, nullptr);

	// 既存のRTV/DSVを破棄
	SAFE_DELETE(g_pDSV);
	SAFE_DELETE(g_pRTV);

	// スワップチェインのバッファサイズ変更
	// 0 は バッファ数そのまま。
	// DXGI_FORMAT_UNKNOWN は 既存のフォーマットを維持。
	HRESULT hr = g_pSwapChain->ResizeBuffers(
		0,
		width,
		height,
		DXGI_FORMAT_UNKNOWN,
		0
	);

	if (FAILED(hr))
	{
		// 必要ならログ出力など
		return;
	}

	// 新しいバックバッファからRTV再作成
	g_pRTV = new RenderTarget();

	if (FAILED(g_pRTV->CreateFromScreen()))
	{
		SAFE_DELETE(g_pRTV);
		return;
	}

	// 新しいサイズでDSV再作成
	g_pDSV = new DepthStencil();

	if (FAILED(g_pDSV->Create(g_pRTV->GetWidth(), g_pRTV->GetHeight(), false)))
	{
		SAFE_DELETE(g_pDSV);
		return;
	}

	// OMとビューポートを設定し直す
	SetRenderTargets(1, &g_pRTV, g_pDSV);
}

// 描画 Targetsを設定する。
void SetRenderTargets(UINT num, RenderTarget** ppViews, DepthStencil* pView)
{
	// rtvs は rtvsを保持し、OMSetRenderTargets に渡すときに使う。
	static ID3D11RenderTargetView* rtvs[4];

	// 条件 (num > 4) を確認する。
	if (num > 4) num = 4;
	// iがnum未満の範囲を順に処理する。各回で rtvs[i]を更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (UINT i = 0; i < num; ++i)
		rtvs[i] = ppViews[i]->GetView();
	g_pContext->OMSetRenderTargets(num, rtvs, pView ? pView->GetView() : nullptr);

	// ビューポートの設定
	D3D11_VIEWPORT vp;
	vp.TopLeftX = 0.0f;
	vp.TopLeftY = 0.0f;
	vp.Width = (float)ppViews[0]->GetWidth();
	vp.Height = (float)ppViews[0]->GetHeight();
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	g_pContext->RSSetViewports(1, &vp);
}

// Culling モードを設定する。
void SetCullingMode(D3D11_CULL_MODE cull)
{
	// (cull) に応じて D3D11_CULL_NONE と D3D11_CULL_FRONT と D3D11_CULL_BACK などの処理を振り分ける。
	switch (cull)
	{
	case D3D11_CULL_NONE: g_pContext->RSSetState(g_pRasterizerState[0]); break;
	case D3D11_CULL_FRONT: g_pContext->RSSetState(g_pRasterizerState[1]); break;
	case D3D11_CULL_BACK: g_pContext->RSSetState(g_pRasterizerState[2]); break;
	}
}
// 深度 Testを設定する。
void SetDepthTest(bool enable)
{
	g_pContext->OMSetDepthStencilState(
		g_pDepthStencilState[enable ? 0 : 1], 1);
}
// Blend モードを設定する。
void SetBlendMode(BlendMode blend)
{
	if (blend < 0 || blend >= BLEND_MAX) return;
	// blendFactor は blendFactorを保持し、OMSetBlendState に渡すときに使う。
	FLOAT blendFactor[4] = { D3D11_BLEND_ZERO, D3D11_BLEND_ZERO, D3D11_BLEND_ZERO, D3D11_BLEND_ZERO };
	g_pContext->OMSetBlendState(g_pBlendState[blend], blendFactor, 0xffffffff);
}
// Sampler 状態を設定する。
void SetSamplerState(SamplerState state)
{
	if (state < 0 || state >= SAMPLER_MAX) return;
	g_pContext->PSSetSamplers(0, 1, &g_pSamplerState[state]);
}



// ここからImGui関連処理
void InitImGui(HWND hWnd)
{
	if (g_ImGuiInitialized) return;

	// IMGUI_CHECKVERSIONを処理する。
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO(); (void)io;

	// StyleColorsDarkを処理する。
	ImGui::StyleColorsDark();
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
#if defined(NARAKU_EDITOR_BUILD) || !defined(NARAKU_GAME_BUILD)
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable; // OS外にウィンドウを出せる
#endif

	// 条件 (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) を確認する。
	if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
	{
		ImGuiStyle& style = ImGui::GetStyle();
		style.WindowRounding = 0.0f;     // 外部ウィンドウの角丸をなくす
		style.Colors[ImGuiCol_WindowBg].w = 1.0f; // 背景透明防止
	}

	// ImGui_ImplWin32_Initを処理する。
	ImGui_ImplWin32_Init(hWnd);
	ImGui_ImplDX11_Init(g_pDevice, g_pContext);
	// fontSize は font サイズを保持し、AddFontFromFileTTF に渡すときに使う。
	const float fontSize = 18.0f;
	// font は fontを保持し、条件を満たすか判定するために使う。
	ImFont* font = nullptr;
#if !defined(NARAKU_GAME_BUILD)
	// localFont は GetFileAttributesW から取得した localFont。後続処理を続けられるか判定するために使う。
	const DWORD localFont = GetFileAttributesW(L"Assets/Fonts/meiryob.ttc");

	if (localFont != INVALID_FILE_ATTRIBUTES && (localFont & FILE_ATTRIBUTE_DIRECTORY) == 0)
		font = io.Fonts->AddFontFromFileTTF("Assets/Fonts/meiryob.ttc", fontSize, nullptr, io.Fonts->GetGlyphRangesJapanese());
#endif
	// windowsDirectory は windowsDirectoryを保持し、GetWindowsDirectoryW に渡すときに使う。
	wchar_t windowsDirectory[MAX_PATH] = {};
	// directoryLength は GetWindowsDirectoryW から取得した directory 長さ。後続処理を続けられるか判定するために使う。
	const UINT directoryLength = GetWindowsDirectoryW(windowsDirectory, MAX_PATH);

	if (font == nullptr && directoryLength > 0 && directoryLength < MAX_PATH)
	{
		const std::wstring fontDirectory = std::wstring(windowsDirectory) + L"\\Fonts\\";
		const wchar_t* fontFiles[] = { L"meiryob.ttc", L"meiryo.ttc", L"YuGothM.ttc", L"msgothic.ttc" };

		// fontFilesの要素数分を順に処理する。各回で fontを更新する。
		for (const wchar_t* file : fontFiles)
		{
			// path は パスを保持し、条件を満たすか判定するために使う。
			const std::wstring path = fontDirectory + file;
			// attributes は GetFileAttributesW から取得した attributes。後続処理を続けられるか判定するために使う。
			const DWORD attributes = GetFileAttributesW(path.c_str());

			if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
			// pathUtf8 は パス Utf8を保持し、条件を満たすか判定するために使う。
			char pathUtf8[MAX_PATH * 4] = {};

			if (WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, pathUtf8,
				static_cast<int>(sizeof(pathUtf8)), nullptr, nullptr) == 0) continue;
			font = io.Fonts->AddFontFromFileTTF(pathUtf8, fontSize, nullptr, io.Fonts->GetGlyphRangesJapanese());

			if (font != nullptr) break;
		}
	}

	if (font == nullptr) {
		io.Fonts->AddFontDefault();
	}

	g_ImGuiInitialized = true;
}

// Im_Guiを終了する。
void ShutdownImGui()
{
	if (!g_ImGuiInitialized) return;

	// ImGui_ImplDX11_Shutdownを処理する。
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();

	// g_ImGuiInitializedを更新する。
	g_ImGuiInitialized = false;
}

// Im Gui フレームを開始する。
void BeginImGuiFrame()
{
	if (!g_ImGuiInitialized) return;

	// Im Gui Impl DX11 New フレームを処理する。
	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();

    // Feed Im Gui Gamepad 入力を処理する。
    FeedImGuiGamepadInput();
    ImGuiIO& io = ImGui::GetIO();

    if (IsInputCaptureActive()) io.ConfigFlags &= ~(ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad);
    else io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;

	// New フレームを処理する。
	ImGui::NewFrame();
}

// Im Gui 描画 データを描画する。
void RenderImGuiDrawData()
{
	if (!g_ImGuiInitialized) return;
	ImGui::Render();
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}

