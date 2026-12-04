#ifndef __SHADER_H__
#define __SHADER_H__

#include "DirectX.h"
#include "Texture.h"
#include <string>
#include <map>
#include <vector>

// シェーダーの基本クラス
class Shader
{
protected:
	enum Kind
	{
		Vertex,
		Pixel
	};
protected:
	/// @brief Shader のインスタンスを初期化する。
	Shader(Kind kind);
public:
	/// @brief Shader が破棄されるときに保持している状態を終了する。
	virtual ~Shader();
public:
	// シェーダーファイル(*.cso)を読み込む処理
	HRESULT Load(const char* pFileName);
	/// @brief Built_Inを読み込む。
	HRESULT LoadBuiltIn(const wchar_t* fileName);
	// 文字列からシェーダをコンパイル
	HRESULT Compile(const char* pCode);


	// 定数の書き込み
	void WriteBuffer(UINT slot, void* pData);
	// テクスチャの設定
	void SetTexture(UINT slot, Texture* tex);
	// シェーダーを描画に使用
	virtual void Bind(void) = 0;

private:
	/// @brief Makeを処理する。
	HRESULT Make(void* pData, UINT size);
protected:
	// シェーダーファイルを読み込んだ後、シェーダーの種類別に処理を行う
	virtual HRESULT MakeShader(void* pData, UINT size) = 0;

private:
	Kind m_kind;
protected:
	/// m_pBuffers は m_pBuffersの一覧。対応する要素を取り出すときや順番に処理するときに使う。
	std::vector<ID3D11Buffer*> m_pBuffers;
	/// m_pTextures は m_pTexturesの一覧。対応する要素を取り出すときや順番に処理するときに使う。
	std::vector<ID3D11ShaderResourceView*> m_pTextures;
};

//----------
// 頂点シェーダ
class VertexShader : public Shader
{
public:
	/// @brief 頂点 シェーダーを処理する。
	VertexShader();
	/// @brief VertexShader が破棄されるときに保持している状態を終了する。
	~VertexShader();
	/// @brief Bindを処理する。
	void Bind(void);
protected:
	/// @brief シェーダーを生成する。
	HRESULT MakeShader(void* pData, UINT size);

private:
	ID3D11VertexShader* m_pVS;
	/// m_pInputLayout は p 入力 レイアウトを保持し、関連する処理で状態や値を参照するために使う。
	ID3D11InputLayout* m_pInputLayout;
};
//----------
// ピクセルシェーダ
class PixelShader : public Shader
{
public:
	/// @brief Pixel シェーダーを処理する。
	PixelShader();
	/// @brief PixelShader が破棄されるときに保持している状態を終了する。
	~PixelShader();
	/// @brief Bindを処理する。
	void Bind(void);
protected:
	/// @brief シェーダーを生成する。
	HRESULT MakeShader(void* pData, UINT size);
private:
	ID3D11PixelShader* m_pPS;
};

#endif