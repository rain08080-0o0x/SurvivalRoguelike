#include "Shader.h"
#include "GameShaderBytecode.h"
#include <d3dcompiler.h>
#include <stdio.h>

#pragma comment(lib, "d3dcompiler.lib")

//----------
// 基本クラス
Shader::Shader(Kind kind)
	: m_kind(kind)
{
}
// Shader が破棄されるときに保持している状態を終了する。
Shader::~Shader()
{
	// it は begin から取得した it。後続処理を続けられるか判定するために使う。
	std::vector<ID3D11Buffer*>::iterator it = m_pBuffers.begin();

	// 条件 (it != m_pBuffers.end()) を満たす間繰り返す。各回で SAFE_RELEASEを処理する。
	while (it != m_pBuffers.end())
	{
		SAFE_RELEASE((*it));
		++it;
	}

	// テクスチャ Itを用意する。
	// textureIt は begin から取得した テクスチャ It。後続処理を続けられるか判定するために使う。
	std::vector<ID3D11ShaderResourceView*>::iterator textureIt = m_pTextures.begin();

	// 条件 (textureIt != m_pTextures.end()) を満たす間繰り返す。各回で SAFE_RELEASEを処理する。
	while (textureIt != m_pTextures.end())
	{
		SAFE_RELEASE((*textureIt));
		++textureIt;
	}
}
// fopen_sを処理する。fseekを処理する。
HRESULT Shader::Load(const char* pFileName)
{
	// hr は hrを保持し、処理結果として呼び出し元へ返す。
	HRESULT hr = E_FAIL;

	// ファイルを読み込む
	FILE* fp;
	fopen_s(&fp, pFileName, "rb");

	if (!fp) { return hr; }

	// ファイルのサイズを調べる
	int fileSize = 0;
	fseek(fp, 0, SEEK_END);
	fileSize = ftell(fp);

	// メモリに読み込み
	fseek(fp, 0, SEEK_SET);
	// pData は p データを保持し、条件を満たすか判定するために使う。
	char* pData = new char[fileSize];
	fread(pData, fileSize, 1, fp);
	fclose(fp);

	// シェーダー作成
	hr = Make(pData, fileSize);
	
	// 終了処理
	if (pData) { delete[] pData; }
	return hr;
}
// Built_Inを読み込む。
HRESULT Shader::LoadBuiltIn(const wchar_t* fileName)
{
    // bytecode は bytecodeを保持し、ReadGameShaderBytecode に渡すときに使う。
    ID3DBlob* bytecode = nullptr;
    // readResult は ReadGameShaderBytecode から取得した read 結果。処理結果として呼び出し元に返す。
    const HRESULT readResult = ReadGameShaderBytecode(fileName, &bytecode);

    if (FAILED(readResult)) return readResult;
    // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
    const HRESULT result = Make(bytecode->GetBufferPointer(), static_cast<UINT>(bytecode->GetBufferSize()));
    bytecode->Release();
    return result;
}

// hrを更新する。SAFE_RELEASEを処理する。
HRESULT Shader::Compile(const char *pCode)
{
	// pTargetList は p 対象 一覧を保持し、D3DCompile に渡すときに使う。
	static const char *pTargetList[] = 
	{
		"vs_5_0",
		"ps_5_0"
	};

	// hrを用意する。
	// hr は hrを保持し、処理結果として呼び出し元へ返す。
	HRESULT hr;
	// pBlob は pBlobを保持し、D3DCompile に渡すときに使う。
	ID3DBlob *pBlob;
	// error は エラーを保持し、D3DCompile に渡すときに使う。
	ID3DBlob *error;
	// compileFlag は compileFlagを保持し、D3DCompile に渡すときに使う。
	UINT compileFlag = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
	hr = D3DCompile(pCode, strlen(pCode), nullptr, nullptr, nullptr,
		"main", pTargetList[m_kind], compileFlag, 0, &pBlob, &error);
	if (FAILED(hr)) { return hr; }

	// シェーダ作成
	hr = Make(pBlob->GetBufferPointer(), (UINT)pBlob->GetBufferSize());
	SAFE_RELEASE(pBlob);
	SAFE_RELEASE(error);
	return hr;
}

// バッファを書き出す。
void Shader::WriteBuffer(UINT slot, void* pData)
{
	if(slot < m_pBuffers.size())
		GetContext()->UpdateSubresource(m_pBuffers[slot], 0, nullptr, pData, 0, 0);
}
// テクスチャを設定する。
void Shader::SetTexture(UINT slot, Texture* tex)
{
	if (slot >= m_pTextures.size()) { return; }
	// pTex は pTexを保持し、条件を満たすか判定するために使う。
	ID3D11ShaderResourceView* pTex = tex ? tex->GetResource() : nullptr;

	if (pTex)
	{
		pTex->AddRef();
	}

	SAFE_RELEASE(m_pTextures[slot]);
	m_pTextures[slot] = pTex;

	// (m_kind) に応じて 頂点 と Pixel などの処理を振り分ける。
	switch (m_kind)
	{
	case Vertex:	GetContext()->VSSetShaderResources(slot, 1, &pTex); break;
	case Pixel:		GetContext()->PSSetShaderResources(slot, 1, &pTex); break;
	}
}

// hrを更新する。Descを取得する。
HRESULT Shader::Make(void* pData, UINT size)
{
	// hr は hrを保持し、処理結果として呼び出し元へ返す。
	HRESULT hr;
	// pDevice は GetDevice から取得した p デバイス。後続の計算や参照に使う。
	ID3D11Device* pDevice = GetDevice();

	// 解析用のリフレクション作成
	ID3D11ShaderReflection* pReflection;
	hr = D3DReflect(pData, size, IID_PPV_ARGS(&pReflection));

	if (FAILED(hr)) { return hr; }

	// 定数バッファ作成
	D3D11_SHADER_DESC shaderDesc;
	pReflection->GetDesc(&shaderDesc);
	m_pBuffers.resize(shaderDesc.ConstantBuffers, nullptr);

	// iがshaderDesc.ConstantBuffers未満の範囲を順に処理する。各回で Descを取得する。bufDesc.ByteWidthを更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (UINT i = 0; i < shaderDesc.ConstantBuffers; ++i)
	{
		// シェーダーの定数バッファの情報を取得
		D3D11_SHADER_BUFFER_DESC shaderBufDesc;
		// cbuf は GetConstantBufferByIndex から取得した cbuf。後続の計算や参照に使う。
		ID3D11ShaderReflectionConstantBuffer* cbuf = pReflection->GetConstantBufferByIndex(i);
		cbuf->GetDesc(&shaderBufDesc);

		// 作成するバッファの情報
		D3D11_BUFFER_DESC bufDesc = {};
		bufDesc.ByteWidth = shaderBufDesc.Size;
		bufDesc.Usage = D3D11_USAGE_DEFAULT;
		bufDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

		// バッファの作成
		hr = pDevice->CreateBuffer(&bufDesc, nullptr, &m_pBuffers[i]);

		if (FAILED(hr)) { return hr; }
	}

	// テクスチャ領域作成
	m_pTextures.resize(shaderDesc.TextureNormalInstructions, nullptr);
	SAFE_RELEASE(pReflection);

	// MakeShader(pData, size)を返す。
	return MakeShader(pData, size);
}

//----------
// 頂点シェーダ
VertexShader::VertexShader()
	: Shader(Shader::Vertex)
	, m_pVS(nullptr)
	, m_pInputLayout(nullptr)
{
}

// VertexShader が破棄されるときに保持している状態を終了する。
VertexShader::~VertexShader()
{
	SAFE_RELEASE(m_pInputLayout);
	SAFE_RELEASE(m_pVS);
}

// VS Set シェーダーを処理する。IA Set 入力 Layoutを処理する。
void VertexShader::Bind(void)
{
	// pContext は GetContext から取得した p コンテキスト。後続の計算や参照に使う。
	ID3D11DeviceContext* pContext =	GetContext();
	pContext->VSSetShader(m_pVS, NULL, 0);
	pContext->IASetInputLayout(m_pInputLayout);

	// m_pBuffersの要素数分を順に処理する。各回で VSSetConstantBuffersを処理する。
	for (int i = 0; i < m_pBuffers.size(); ++i)
		pContext->VSSetConstantBuffers(i, 1, &m_pBuffers[i]);
	// m_pTexturesの要素数分を順に処理する。各回で VS Set シェーダー Resourcesを処理する。
	for (int i = 0; i < m_pTextures.size(); ++i)
		pContext->VSSetShaderResources(i, 1, &m_pTextures[i]);
}

// シェーダーを生成する。
HRESULT VertexShader::MakeShader(void* pData, UINT size)
{
	// hr は hrを保持し、処理結果として呼び出し元へ返す。
	HRESULT hr;
	// pDevice は GetDevice から取得した p デバイス。後続の計算や参照に使う。
	ID3D11Device* pDevice = GetDevice();
	
	// シェーダー作成
	hr = pDevice->CreateVertexShader(pData, size, NULL, &m_pVS);

	if(FAILED(hr)) { return hr; }

	/*
	シェーダ作成時にシェーダリフレクションを通してインプットレイアウトを取得
	セマンティクスの配置などから識別子を作成
	識別子が登録済→再利用、なければ新規作成
	https://blog.techlab-xe.net/dxc-shader-reflection/
	*/

	// pReflection は pReflectionを保持し、IID_PPV_ARGS に渡すときに使う。
	ID3D11ShaderReflection *pReflection = nullptr;
	// shaderDesc は シェーダー Descを保持し、GetDesc に渡すときに使う。
	D3D11_SHADER_DESC shaderDesc;
	// pInputDesc は p 入力 Descを保持し、CreateInputLayout に渡すときに使う。
	D3D11_INPUT_ELEMENT_DESC* pInputDesc;
	// sigDesc は sigDescを保持し、条件を満たすか判定するために使う。
	D3D11_SIGNATURE_PARAMETER_DESC sigDesc;

	// formats[][4]を用意する。
	DXGI_FORMAT formats[][4] =
	{
		{
			DXGI_FORMAT_R32_UINT,
			DXGI_FORMAT_R32G32_UINT,
			DXGI_FORMAT_R32G32B32_UINT,
			DXGI_FORMAT_R32G32B32A32_UINT,
		}, {
			DXGI_FORMAT_R32_SINT,
			DXGI_FORMAT_R32G32_SINT,
			DXGI_FORMAT_R32G32B32_SINT,
			DXGI_FORMAT_R32G32B32A32_SINT,
		}, {
			DXGI_FORMAT_R32_FLOAT,
			DXGI_FORMAT_R32G32_FLOAT,
			DXGI_FORMAT_R32G32B32_FLOAT,
			DXGI_FORMAT_R32G32B32A32_FLOAT,
		},
	};

	// hrを更新する。
	hr = D3DReflect(pData, size, IID_PPV_ARGS(&pReflection));

	if (FAILED(hr)) { return hr; }

	// Descを取得する。
	pReflection->GetDesc(&shaderDesc);
	pInputDesc = new D3D11_INPUT_ELEMENT_DESC[shaderDesc.InputParameters];

	// iがshaderDesc.InputParameters未満の範囲を順に処理する。各回で 入力 Parameter Descを取得する。pInputDesc[i].SemanticNameを更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for(UINT i = 0; i < shaderDesc.InputParameters; ++ i)
	{
		pReflection->GetInputParameterDesc(i, &sigDesc);
		pInputDesc[i].SemanticName = sigDesc.SemanticName;
		pInputDesc[i].SemanticIndex = sigDesc.SemanticIndex;

		// http://marupeke296.com/TIPS_No17_Bit.html
		// elementCount は element 件数を保持し、配列や一覧の参照位置を指定する。
		BYTE elementCount = sigDesc.Mask;
		elementCount = (elementCount & 0x05) + ((elementCount >> 1) & 0x05);
		elementCount = (elementCount & 0x03) + ((elementCount >> 2) & 0x03);

		// (sigDesc.ComponentType) に応じて D3D_REGISTER_COMPONENT_UINT32 と D3D_REGISTER_COMPONENT_SINT32 と D3D_REGISTER_COMPONENT_FLOAT32 などの処理を振り分ける。
		switch (sigDesc.ComponentType)
		{
			case D3D_REGISTER_COMPONENT_UINT32:
				pInputDesc[i].Format = formats[0][elementCount - 1];
				break;
			case D3D_REGISTER_COMPONENT_SINT32:
				pInputDesc[i].Format = formats[1][elementCount - 1];
				break;
			case D3D_REGISTER_COMPONENT_FLOAT32:
				pInputDesc[i].Format = formats[2][elementCount - 1];
				break;
		}

		pInputDesc[i].InputSlot = 0;
		pInputDesc[i].AlignedByteOffset = i == 0 ? 0 : D3D11_APPEND_ALIGNED_ELEMENT;
		pInputDesc[i].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
		pInputDesc[i].InstanceDataStepRate = 0;
	}

	// hrを更新する。
	hr = pDevice->CreateInputLayout(
		pInputDesc, shaderDesc.InputParameters,
		pData, size, &m_pInputLayout
	);
	
	// 不要になったオブジェクトを解放する。
	delete[] pInputDesc;
	SAFE_RELEASE(pReflection);

	// hrを返す。
	return hr;
}

//----------
// ピクセルシェーダ
PixelShader::PixelShader()
	: Shader(Shader::Pixel)
	, m_pPS(nullptr)
{
}
// PixelShader が破棄されるときに保持している状態を終了する。
PixelShader::~PixelShader()
{
	SAFE_RELEASE(m_pPS);
}
// PS Set シェーダーを処理する。PSSetConstantBuffersを処理する。
void PixelShader::Bind(void)
{
	// pContext は GetContext から取得した p コンテキスト。後続の計算や参照に使う。
	ID3D11DeviceContext* pContext = GetContext();
	pContext->PSSetShader(m_pPS, nullptr, 0);

	// m_pBuffersの要素数分を順に処理する。各回で PSSetConstantBuffersを処理する。
	for (int i = 0; i < m_pBuffers.size(); ++i)
		pContext->PSSetConstantBuffers(i, 1, &m_pBuffers[i]);
	// m_pTexturesの要素数分を順に処理する。各回で PS Set シェーダー Resourcesを処理する。
	for (int i = 0; i < m_pTextures.size(); ++i)
		pContext->PSSetShaderResources(i, 1, &m_pTextures[i]);
}
// シェーダーを生成する。
HRESULT PixelShader::MakeShader(void* pData, UINT size)
{
	return GetDevice()->CreatePixelShader(pData, size, NULL, &m_pPS);
}
