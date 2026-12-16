#include "ShaderList.h"


// m_pVS は m_pVSを保持し、処理結果として呼び出し元へ返す。
VertexShader* ShaderList::m_pVS[VS_KIND_MAX];
// m_pPS は m_pPSを保持し、処理結果として呼び出し元へ返す。
PixelShader* ShaderList::m_pPS[PS_KIND_MAX];


// ShaderList のインスタンスを初期化する。
ShaderList::ShaderList()
{
}
// ShaderList が破棄されるときに保持している状態を終了する。
ShaderList::~ShaderList()
{
}

// ワールド VSを生成する。Anime_VSを生成する。
void ShaderList::Init()
{
	MakeWorldVS();
	MakeAnimeVS();
	MakeLambertPS();
	MakeSpecularPS();
	MakeToonPS();
	MakeFogPS();

	// matを用意する。
	// mat は matを保持し、XMStoreFloat4x4 に渡すときに使う。
	DirectX::XMFLOAT4X4 mat[250];

	// iが250未満の範囲を順に処理する。各回で XMStoreFloat4x4を処理する。
	for (int i = 0; i < 250; ++i)
	{
		DirectX::XMStoreFloat4x4(&mat[i], DirectX::XMMatrixIdentity());
	}

	SetWVP(mat);
	SetBones(mat);

	// マテリアルを用意する。
	// material は マテリアルを保持し、SetMaterial に渡すときに使う。
	Model::Material material = {
		DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f),
		DirectX::XMFLOAT4(0.3f, 0.3f, 0.3f, 1.0f),
		DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f),
		nullptr
	};
	SetMaterial(material);
	SetLight(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), DirectX::XMFLOAT3(-1.0f, -1.0f, -1.0f));
	SetCameraPos(DirectX::XMFLOAT3(0.0f, 1.0f, -2.0f));
	SetFog(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), 50.0f, 50.0f);
}

// 不要になったオブジェクトを解放する。m_pVS[i]を更新する。
void ShaderList::Uninit()
{
	// iがVS_KIND_MAX未満の範囲を順に処理する。各回で 不要になったオブジェクトを解放する。m_pVS[i]を更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (int i = 0; i < VS_KIND_MAX; ++i)
	{
		if (m_pVS[i])
		{
			delete m_pVS[i];
			m_pVS[i] = nullptr;
		}
	}

	// iがPS_KIND_MAX未満の範囲を順に処理する。各回で 不要になったオブジェクトを解放する。m_pPS[i]を更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (int i = 0; i < PS_KIND_MAX; ++i)
	{
		if (m_pPS[i])
		{
			delete m_pPS[i];
			m_pPS[i] = nullptr;
		}
	}
}

// VSを取得する。
VertexShader* ShaderList::GetVS(VSKind vs)
{
	return m_pVS[vs];
}
// PSを取得する。
PixelShader* ShaderList::GetPS(PSKind ps)
{
	return m_pPS[ps];
}

// WVPを設定する。
void ShaderList::SetWVP(DirectX::XMFLOAT4X4* wvp)
{
	// iがVS_KIND_MAX未満の範囲を順に処理する。各回で バッファを書き出す。
	for (int i = 0; i < VS_KIND_MAX; ++i)
	{
		m_pVS[i]->WriteBuffer(0, wvp);
	}
}
// Bonesを設定する。
void ShaderList::SetBones(DirectX::XMFLOAT4X4* bones200)
{
	m_pVS[VS_ANIME]->WriteBuffer(1, bones200);
}
// マテリアルを設定する。
void ShaderList::SetMaterial(const Model::Material& material, bool useVertexColor)
{
	// param は paramを保持し、WriteBuffer に渡すときに使う。
	DirectX::XMFLOAT4 param[3] = {
		material.diffuse,
		material.ambient,
		material.specular
	};
	param[1].w = useVertexColor ? -1.0f : (material.pTexture ? 1.0f : 0.0f);

	// iがPS_KIND_MAX未満の範囲を順に処理する。各回で テクスチャを設定する。バッファを書き出す。
	for (int i = 0; i < PS_KIND_MAX; ++i)
	{
		m_pPS[i]->SetTexture(0, material.pTexture);
		m_pPS[i]->WriteBuffer(0, param);
	}
}
// 照明を設定する。
void ShaderList::SetLight(DirectX::XMFLOAT4 color, DirectX::XMFLOAT3 dir)
{
	// param は paramを保持し、XMStoreFloat4 に渡すときに使う。
	DirectX::XMFLOAT4 param[2] = {
		color
	};
	DirectX::XMStoreFloat4(&param[1], DirectX::XMVector3Normalize(
		DirectX::XMVectorSet(dir.x, dir.y, dir.z, 0.0f)
	));
	// extended は extendedを保持し、WriteBuffer に渡すときに使う。
	ExtendedLight extended;
	extended.directionalColor = param[0];
	extended.directionalDirection = param[1];
	m_pPS[PS_LAMBERT]->WriteBuffer(1, &extended);

	// iがPS_KIND_MAX未満の範囲を順に処理する。各回で バッファを書き出す。
	for (int i = PS_SPECULAR; i < PS_KIND_MAX; ++i)
	{
		m_pPS[i]->WriteBuffer(1, param);
	}
}
// カメラ Posを設定する。
void ShaderList::SetCameraPos(const DirectX::XMFLOAT3 pos)
{
	// param は paramを保持し、WriteBuffer に渡すときに使う。
	DirectX::XMFLOAT4 param[] = {
		{pos.x, pos.y, pos.z, 0.0f}
	};
	m_pPS[PS_SPECULAR]->WriteBuffer(2, param);
	m_pPS[PS_TOON]->WriteBuffer(2, param);
}
// Fogを設定する。
void ShaderList::SetFog(DirectX::XMFLOAT4 color, float start, float range)
{
	// param は paramを保持し、WriteBuffer に渡すときに使う。
	DirectX::XMFLOAT4 param[] = {
		color,
		{start, range, 0.0f, 0.0f}
	};
	m_pPS[PS_FOG]->WriteBuffer(3, param);
}

// ワールド VSを生成する。
void ShaderList::MakeWorldVS()
{
	m_pVS[VS_WORLD] = new VertexShader();
	m_pVS[VS_WORLD]->LoadBuiltIn(L"World.vs.cso");
}
// Anime_VSを生成する。
void ShaderList::MakeAnimeVS()
{
	m_pVS[VS_ANIME] = new VertexShader();
	m_pVS[VS_ANIME]->LoadBuiltIn(L"Animated.vs.cso");
}
// Lambert_PSを生成する。
void ShaderList::MakeLambertPS()
{
	m_pPS[PS_LAMBERT] = new PixelShader();
	m_pPS[PS_LAMBERT]->LoadBuiltIn(L"Lambert.ps.cso");
}
// Specular_PSを生成する。
void ShaderList::MakeSpecularPS()
{
	m_pPS[PS_SPECULAR] = new PixelShader();
	m_pPS[PS_SPECULAR]->LoadBuiltIn(L"Specular.ps.cso");
}
// Toon_PSを生成する。
void ShaderList::MakeToonPS()
{
	m_pPS[PS_TOON] = new PixelShader();
	m_pPS[PS_TOON]->LoadBuiltIn(L"Toon.ps.cso");
}
// Fog_PSを生成する。
void ShaderList::MakeFogPS()
{
	m_pPS[PS_FOG] = new PixelShader();
	m_pPS[PS_FOG]->LoadBuiltIn(L"Fog.ps.cso");
}
// Extended 照明を設定する。
void ShaderList::SetExtendedLight(const ExtendedLight& light)
{
	// writable は writableを保持し、WriteBuffer に渡すときに使う。
	ExtendedLight writable = light;
	m_pPS[PS_LAMBERT]->WriteBuffer(1, &writable);
}
