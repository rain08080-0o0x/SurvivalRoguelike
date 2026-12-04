#ifndef __TEXTURE_H__
#define __TEXTURE_H__

#include "DirectX.h"

/// <summary>
/// テクスチャ
/// </summary>
class Texture
{
public:
	/// @brief Texture のインスタンスを初期化する。
	Texture();
	/// @brief Texture が破棄されるときに保持している状態を終了する。
	virtual ~Texture();
	/// @brief Createを処理する。
	HRESULT Create(const char* fileName);
	/// @brief Createを処理する。
	HRESULT Create(DXGI_FORMAT format, UINT width, UINT height, const void* pData = nullptr);

	/// @brief 幅を取得する。
	UINT GetWidth() const;
	/// @brief 高さを取得する。
	UINT GetHeight() const;
	ID3D11ShaderResourceView* GetResource() const;

protected:
	/// @brief Tex_Descを生成する。
	D3D11_TEXTURE2D_DESC MakeTexDesc(DXGI_FORMAT format, UINT width, UINT height);
	/// @brief Resourceを作成する。
	virtual HRESULT CreateResource(D3D11_TEXTURE2D_DESC &desc, const void* pData);

protected:
	UINT m_width;	///< 横幅
	UINT m_height;	///< 縦幅
	ID3D11ShaderResourceView *m_pSRV;
	ID3D11Texture2D* m_pTex;
};

/// <summary>
/// レンダーターゲット
/// </summary>
class RenderTarget : public Texture
{
public:
	/// @brief 対象を描画する。
	RenderTarget();
	/// @brief RenderTarget が破棄されるときに保持している状態を終了する。
	~RenderTarget();
	/// @brief Clearを処理する。
	void Clear();
	/// @brief Clearを処理する。
	void Clear(const float* color);
	/// @brief Createを処理する。
	HRESULT Create(DXGI_FORMAT format, UINT width, UINT height);
	/// @brief From_Screenを作成する。
	HRESULT CreateFromScreen();
	ID3D11RenderTargetView* GetView() const;

protected:
	/// @brief Resourceを作成する。
	virtual HRESULT CreateResource(D3D11_TEXTURE2D_DESC& desc, const void* pData = nullptr);

private:
	ID3D11RenderTargetView* m_pRTV;
};

/// <summary>
/// 深度テクスチャ
/// </summary>
class DepthStencil : public Texture
{
public:
	/// @brief 深度 Stencilを処理する。
	DepthStencil();
	/// @brief DepthStencil が破棄されるときに保持している状態を終了する。
	~DepthStencil();
	/// @brief Clearを処理する。
	void Clear();
	/// @brief Createを処理する。
	HRESULT Create(UINT width, UINT height, bool useStencil);
	ID3D11DepthStencilView* GetView() const;

protected:
	/// @brief Resourceを作成する。
	virtual HRESULT CreateResource(D3D11_TEXTURE2D_DESC& desc, const void* pData = nullptr);

private:
	ID3D11DepthStencilView* m_pDSV;
};

#endif // __TEXTURE_H__