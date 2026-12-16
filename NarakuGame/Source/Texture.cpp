#include "Texture.h"
#include "DirectXTex/TextureLoad.h"

/// <summary>
/// テクスチャ
/// </summary>
// Texture のインスタンスを初期化する。
Texture::Texture()
	: m_width(0), m_height(0)
	, m_pTex(nullptr)
	, m_pSRV(nullptr)
{
}
// Texture が破棄されるときに保持している状態を終了する。
Texture::~Texture()
{
	SAFE_RELEASE(m_pSRV);
	SAFE_RELEASE(m_pTex);
}
// MultiByteToWideCharを処理する。hrを更新する。
HRESULT Texture::Create(const char* fileName)
{
	// hr は hrを保持し、処理結果として呼び出し元へ返す。
	HRESULT hr = S_OK;

	// 文字変換
	wchar_t wPath[MAX_PATH];
	size_t wLen = 0;
	MultiByteToWideChar(CP_UTF8, 0, fileName, -1, wPath, MAX_PATH);

	// ファイル別読み込み
	DirectX::TexMetadata mdata;
	// image は imageを保持し、LoadFromDDSFile に渡すときに使う。
	DirectX::ScratchImage image;

	if (strstr(fileName, ".dds"))
		hr = DirectX::LoadFromDDSFile(wPath, DirectX::DDS_FLAGS_NONE, &mdata, image);
	else if (strstr(fileName, ".tga"))
		hr = DirectX::LoadFromTGAFile(wPath, &mdata, image);
	else
		hr = DirectX::LoadFromWICFile(wPath, DirectX::WIC_FLAGS::WIC_FLAGS_IGNORE_SRGB, &mdata, image);
	if (FAILED(hr)) {
		return E_FAIL;
	}

	// シェーダリソース生成
	hr = CreateShaderResourceView(GetDevice(), image.GetImages(), image.GetImageCount(), mdata, &m_pSRV);

	if (SUCCEEDED(hr))
	{
		m_width = (UINT)mdata.width;
		m_height = (UINT)mdata.height;
	}

	return hr;
}
// Createを処理する。
HRESULT Texture::Create(DXGI_FORMAT format, UINT width, UINT height, const void* pData)
{
	// desc は MakeTexDesc から取得した desc。処理結果として呼び出し元に返す。
	D3D11_TEXTURE2D_DESC desc = MakeTexDesc(format, width, height);
	return CreateResource(desc, pData);
}

// 幅を取得する。
UINT Texture::GetWidth() const
{
	return m_width;
}
// 高さを取得する。
UINT Texture::GetHeight() const
{
	return m_height;
}
// Resourceを取得する。
ID3D11ShaderResourceView* Texture::GetResource() const
{
	return m_pSRV;
}

// Tex_Descを生成する。
D3D11_TEXTURE2D_DESC Texture::MakeTexDesc(DXGI_FORMAT format, UINT width, UINT height)
{
	// desc は descを保持し、処理結果として呼び出し元へ返す。
	D3D11_TEXTURE2D_DESC desc = {};
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.Format = format;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	desc.Width = width;
	desc.Height = height;
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.SampleDesc.Count = 1;
	return desc;
}
// Resourceを作成する。
HRESULT Texture::CreateResource(D3D11_TEXTURE2D_DESC& desc, const void* pData)
{
	// hr は hrを保持し、処理結果として呼び出し元へ返す。
	HRESULT hr = E_FAIL;

	// テクスチャ作成
	D3D11_SUBRESOURCE_DATA data = {};
	data.pSysMem = pData;
	data.SysMemPitch = desc.Width * 4;
	hr = GetDevice()->CreateTexture2D(&desc, pData ? &data : nullptr, &m_pTex);

	if (FAILED(hr)) { return hr; }

	// 設定
	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};

	// (desc.Format) に応じて 既定値 と DXGI 形式 R32 TYPELESS などの処理を振り分ける。
	switch (desc.Format)
	{
	default:						srvDesc.Format = desc.Format;			break;
	case DXGI_FORMAT_R32_TYPELESS: 	srvDesc.Format = DXGI_FORMAT_R32_FLOAT;	break;
	}

	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = 1;
	// 生成
	hr = GetDevice()->CreateShaderResourceView(m_pTex, &srvDesc, &m_pSRV);

	if (SUCCEEDED(hr))
	{
		m_width = desc.Width;
		m_height = desc.Height;
	}

	return hr;
}

/// <summary>
/// レンダーターゲット
/// </summary>
// 対象を描画する。
RenderTarget::RenderTarget()
	: m_pRTV(nullptr)
{
}
// RenderTarget が破棄されるときに保持している状態を終了する。
RenderTarget::~RenderTarget()
{
	SAFE_RELEASE(m_pRTV);
}
// Clearを処理する。
void RenderTarget::Clear()
{
	// color は 色を保持し、Clear に渡すときに使う。
	static float color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	Clear(color);
}
// 描画 対象 ビューを空にする。
void RenderTarget::Clear(const float* color)
{
	GetContext()->ClearRenderTargetView(m_pRTV, color);
}
// desc.BindFlagsを更新する。
HRESULT RenderTarget::Create(DXGI_FORMAT format, UINT width, UINT height)
{
	// desc は MakeTexDesc から取得した desc。処理結果として呼び出し元に返す。
	D3D11_TEXTURE2D_DESC desc = MakeTexDesc(format, width, height);
	desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
	return CreateResource(desc);
}
// From_Screenを作成する。
HRESULT RenderTarget::CreateFromScreen()
{
	// hr は hrを保持し、処理結果として呼び出し元へ返す。
	HRESULT hr;

	// バックバッファのポインタを取得
	ID3D11Texture2D* pBackBuffer = NULL;
	hr = GetSwapChain()->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&m_pTex);

	if (FAILED(hr)) { return hr; }

	// バックバッファへのポインタを指定してレンダーターゲットビューを作成
	D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
	rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
	rtvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	rtvDesc.Texture2D.MipSlice = 0;
	hr = GetDevice()->CreateRenderTargetView(m_pTex, &rtvDesc, &m_pRTV);

	if (SUCCEEDED(hr))
	{
		// desc は descを保持し、GetDesc に渡すときに使う。
		D3D11_TEXTURE2D_DESC desc;
		m_pTex->GetDesc(&desc);
		m_width = desc.Width;
		m_height = desc.Height;
	}

	return hr;
}
// ビューを取得する。
ID3D11RenderTargetView* RenderTarget::GetView() const
{
	return m_pRTV;
}
// Resourceを作成する。
HRESULT RenderTarget::CreateResource(D3D11_TEXTURE2D_DESC& desc, const void* pData)
{
	// テクスチャリソース作成
	HRESULT hr = Texture::CreateResource(desc, nullptr);

	if (FAILED(hr)) { return hr; }

	// 設定
	D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
	rtvDesc.Format = desc.Format;
	rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;

	// 生成
	return GetDevice()->CreateRenderTargetView(m_pTex, &rtvDesc, &m_pRTV);
}

/// <summary>
/// 深度テクスチャ
/// </summary>
// DepthStencil のインスタンスを初期化する。
DepthStencil::DepthStencil()
	: m_pDSV(nullptr)
{
}
// DepthStencil が破棄されるときに保持している状態を終了する。
DepthStencil::~DepthStencil()
{
	SAFE_RELEASE(m_pDSV);
}
// 深度 Stencil ビューを空にする。
void DepthStencil::Clear()
{
	GetContext()->ClearDepthStencilView(m_pDSV, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
}
// desc.BindFlagsを更新する。
HRESULT DepthStencil::Create(UINT width, UINT height, bool useStencil)
{
	// https://docs.microsoft.com/ja-jp/windows/win32/direct3d11/d3d10-graphics-programming-guide-depth-stencil#compositing
	// desc は MakeTexDesc から取得した desc。処理結果として呼び出し元に返す。
	D3D11_TEXTURE2D_DESC desc = MakeTexDesc(useStencil ? DXGI_FORMAT_R24G8_TYPELESS : DXGI_FORMAT_R32_TYPELESS, width, height);
	desc.BindFlags |= D3D11_BIND_DEPTH_STENCIL;
	return CreateResource(desc);
}
// ビューを取得する。
ID3D11DepthStencilView* DepthStencil::GetView() const
{
	return m_pDSV;
}
// Resourceを作成する。
HRESULT DepthStencil::CreateResource(D3D11_TEXTURE2D_DESC& desc, const void* pData)
{
	// ステンシル使用判定
	bool useStencil = (desc.Format == DXGI_FORMAT_R24G8_TYPELESS);

	// リソース生成
	desc.BindFlags |= D3D11_BIND_DEPTH_STENCIL;
	// hr は CreateResource から取得した hr。処理結果として呼び出し元に返す。
	HRESULT hr = Texture::CreateResource(desc, nullptr);

	if (FAILED(hr)) { return hr; }

	// 設定
	D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
	dsvDesc.Format = useStencil ? DXGI_FORMAT_D24_UNORM_S8_UINT : DXGI_FORMAT_D32_FLOAT;
	dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;

	// 生成
	return GetDevice()->CreateDepthStencilView(m_pTex, &dsvDesc, &m_pDSV);
}
