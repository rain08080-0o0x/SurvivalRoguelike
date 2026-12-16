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
void ShaderList::SetMaterial(const Model::Material& material)
{
	// param は paramを保持し、WriteBuffer に渡すときに使う。
	DirectX::XMFLOAT4 param[3] = {
		material.diffuse,
		material.ambient,
		material.specular
	};
	param[1].w = material.pTexture ? 1.0f : 0.0f;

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
	// code は codeを保持し、Compile に渡すときに使う。
	const char* code = R"EOT(
struct VS_IN {
	float3 pos : POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
};
struct VS_OUT {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float4 wPos : POSITION0;
};
cbuffer WVP : register(b0) {
	float4x4 world;
	float4x4 view;
	float4x4 proj;
};
VS_OUT main(VS_IN vin) {
	VS_OUT vout;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos = mul(vout.pos, world);
	vout.wPos = vout.pos;
	vout.pos = mul(vout.pos, view);
	vout.pos = mul(vout.pos, proj);
	vout.normal = mul(vin.normal, (float3x3)world);
	vout.uv = vin.uv;
	vout.color = vin.color;
	return vout;
})EOT";
	m_pVS[VS_WORLD] = new VertexShader();
	m_pVS[VS_WORLD]->Compile(code);
}
// Anime_VSを生成する。
void ShaderList::MakeAnimeVS()
{
	// code は codeを保持し、Compile に渡すときに使う。
	const char* code = R"EOT(
struct VS_IN {
	float3 pos : POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float4 weight : WEIGHT0;
	uint4 index : INDEX0;
};
struct VS_OUT {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float4 wPos : POSITION0;
};
cbuffer WVP : register(b0) {
	float4x4 world;
	float4x4 view;
	float4x4 proj;
};
cbuffer Bone : register(b1) {
	float4x4 bone[200];
};
VS_OUT main(VS_IN vin) {
	VS_OUT vout;
	float4x4 anime;
	anime  = bone[vin.index.x] * vin.weight.x;
	anime += bone[vin.index.y] * vin.weight.y;
	anime += bone[vin.index.z] * vin.weight.z;
	anime += bone[vin.index.w] * vin.weight.w;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos = mul(vout.pos, anime);
	vout.pos = mul(vout.pos, world);
	vout.wPos = vout.pos;
	vout.pos = mul(vout.pos, view);
	vout.pos = mul(vout.pos, proj);
	vout.normal = vin.normal;
	vout.normal = mul(vout.normal, (float3x3)anime);
	vout.normal = mul(vout.normal, (float3x3)world);
	vout.uv = vin.uv;
	vout.color = vin.color;
	return vout;
})EOT";
	m_pVS[VS_ANIME] = new VertexShader();
	m_pVS[VS_ANIME]->Compile(code);
}
// Lambert_PSを生成する。
void ShaderList::MakeLambertPS()
{
	// code は codeを保持し、Compile に渡すときに使う。
	const char* code = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float4 wPos : POSITION0;
};
cbuffer Material : register(b0)
{
	float4 objDiffuse;
	float4 objAmbient;
	float4 objSpecular;
};
cbuffer Light : register(b1)
{
	float4 lightDiffuse;
	float4 lightDir;
	float4 pointColorEnabled[8];
	float4 pointPositionRange[8];
	float4 spotColorEnabled;
	float4 spotPositionRange;
	float4 spotDirectionInnerCos;
	float4 spotOuterCos;
	float4 atmosphereColorStrength;
	float4 atmosphereOriginStart;
	float4 atmosphereRange;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
float4 main(PS_IN pin, bool frontFace : SV_IsFrontFace) : SV_TARGET
{
	float4 color = float4(1.0f, 1.0f, 1.0f, 1.0f);
	if(objAmbient.a >= 1.0f)
		color = tex.Sample(samp, pin.uv);
	float3 N = normalize(pin.normal) * (frontFace ? 1.0f : -1.0f);
	float3 L = normalize(-lightDir);
	float dotNL = saturate((dot(N, L) + 0.5f) / 1.5f);
	float3 illumination = lightDiffuse.rgb * dotNL;
	[unroll]
	for (int pointIndex = 0; pointIndex < 8; ++pointIndex)
	{
		float3 toPoint = pointPositionRange[pointIndex].xyz - pin.wPos.xyz;
		float pointDistance = length(toPoint);
		float pointAttenuation = pow(saturate(
			1.0f - pointDistance / max(0.001f, pointPositionRange[pointIndex].w)), 2.0f);
		illumination += pointColorEnabled[pointIndex].rgb * pointColorEnabled[pointIndex].w * pointAttenuation *
			saturate((dot(N, normalize(toPoint)) + 0.5f) / 1.5f);
	}
	float3 fromSpot = pin.wPos.xyz - spotPositionRange.xyz;
	float spotDistance = length(fromSpot);
	float spotCone = smoothstep(spotOuterCos.x, spotDirectionInnerCos.w,
		dot(normalize(fromSpot), normalize(spotDirectionInnerCos.xyz)));
	float spotAttenuation = pow(saturate(1.0f - spotDistance / max(0.001f, spotPositionRange.w)), 2.0f);
	illumination += spotColorEnabled.rgb * spotColorEnabled.w * spotCone * spotAttenuation *
		saturate((dot(N, normalize(-fromSpot)) + 0.5f) / 1.5f);
	illumination = saturate(illumination);
	float3 baseColor = color.rgb * objDiffuse.rgb;
	color.rgb = saturate(baseColor * max(illumination, 0.015f));
	color.rgb += objSpecular.rgb * illumination *
		pow(saturate(max(illumination.r, max(illumination.g, illumination.b))),
		max(0.01f, objSpecular.a) * 0.5f) * 0.5f;
	float atmosphereDistance = length(pin.wPos.xyz - atmosphereOriginStart.xyz);
	float atmosphereAmount = saturate(
		(atmosphereDistance - atmosphereOriginStart.w) / max(0.001f, atmosphereRange.x));
	color.rgb = lerp(color.rgb, atmosphereColorStrength.rgb,
		atmosphereAmount * atmosphereColorStrength.w);
	return color;
})EOT";
	m_pPS[PS_LAMBERT] = new PixelShader();
	m_pPS[PS_LAMBERT]->Compile(code);
}
// Specular_PSを生成する。
void ShaderList::MakeSpecularPS()
{
	// code は codeを保持し、Compile に渡すときに使う。
	const char* code = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float4 wPos : POSITION0;
};
cbuffer Material : register(b0)
{
	float4 objDiffuse;
	float4 objAmbient;
	float4 objSpecular;
};
cbuffer Light : register(b1)
{
	float4 lightDiffuse;
	float4 lightDir;
};
cbuffer Camera : register(b2)
{
	float4 cameraPos;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = float4(1.0f, 1.0f, 1.0f, 1.0f);
	if(objAmbient.a >= 1.0f)
		color = tex.Sample(samp, pin.uv);
	float3 N = normalize(pin.normal);
	float3 L = normalize(-lightDir);
	float3 V = normalize(cameraPos.xyz - pin.wPos.xyz);
	float3 R = reflect(-V, N);
	float dotNL = saturate((dot(N, L) + 0.5f) / 1.5f);
	float dotRL = saturate(dot(R, L));
	float3 diffuse = objDiffuse.rgb * lightDiffuse.rgb;
	float3 ambient = objAmbient.rgb * lightDiffuse.rgb;
	float3 specular = objSpecular.rgb * lightDiffuse.rgb;
	// Lambertの計算を参考
	color.rgb *= saturate(lerp(
		lerp(diffuse * ambient, diffuse + ambient, pow(ambient, 4.0f)),
		diffuse, dotNL));
	color.rgb += specular * saturate(pow(dotRL, max(0.01f, objSpecular.a)));
	return color;
})EOT";
	m_pPS[PS_SPECULAR] = new PixelShader();
	m_pPS[PS_SPECULAR]->Compile(code);
}
// Toon_PSを生成する。
void ShaderList::MakeToonPS()
{
	// code は codeを保持し、Compile に渡すときに使う。
	const char* code = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
};
cbuffer Material : register(b0)
{
	float4 objDiffuse;
	float4 objAmbient;
	float4 objSpecular;
};
cbuffer Light : register(b1)
{
	float4 lightDiffuse;
	float4 lightDir;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = float4(1.0f, 1.0f, 1.0f, 1.0f);
	if(objAmbient.a >= 1.0f)
		color = tex.Sample(samp, pin.uv);
	float3 N = normalize(pin.normal);
	float3 L = normalize(-lightDir);
	float dotNL = dot(N, L); // マイナス込で計算
	float3 diffuse = objDiffuse.rgb * lightDiffuse.rgb;
	float3 ambient = objAmbient.rgb * lightDiffuse.rgb;
	float3 specular = objSpecular.rgb * lightDiffuse.rgb;
	float toonNL = saturate((dot(N, L) + 0.5f) / 1.5f * 100.0f); // 陰の境目を柔らかく
	// Lambertの計算を参考
	color.rgb *= saturate(lerp(
		lerp(diffuse * ambient, diffuse + ambient, pow(ambient, 4.0f)),
		diffuse, toonNL));
	if(objSpecular.a >= 1.0f)
		color.rgb += specular * saturate(pow(dotNL, max(0.01f, objSpecular.a)) * 100.0f);
	return color;
})EOT";
	m_pPS[PS_TOON] = new PixelShader();
	m_pPS[PS_TOON]->Compile(code);
}
// Fog_PSを生成する。
void ShaderList::MakeFogPS()
{
	// code は codeを保持し、Compile に渡すときに使う。
	const char* code = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float4 wPos : POSITION0;
};
cbuffer Material : register(b0)
{
	float4 objDiffuse;
	float4 objAmbient;
	float4 objSpecular;
};
cbuffer Light : register(b1)
{
	float4 lightDiffuse;
	float4 lightDir;
};
cbuffer Camera : register(b2)
{
	float4 cameraPos;
};
cbuffer Param : register(b3)
{
	float4 fogColor;
	float fogStart;
	float fogRange;
	float2 dummy;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = float4(1.0f, 1.0f, 1.0f, 1.0f);
	if(objAmbient.a >= 1.0f)
		color = tex.Sample(samp, pin.uv);
	float3 N = normalize(pin.normal);
	float3 L = normalize(-lightDir);
	float dotNL = saturate((dot(N, L) + 0.5f) / 1.5f);
	float3 diffuse = objDiffuse.rgb * lightDiffuse.rgb;
	float3 ambient = objAmbient.rgb * lightDiffuse.rgb;
	color.rgb *= saturate(diffuse * dotNL + ambient);
	float vLen = length(pin.wPos.xyz - cameraPos.xyz);
	color.rgb = lerp(color.rgb, fogColor.rgb, saturate((vLen - fogStart) / fogRange));
	return color;
})EOT";
	m_pPS[PS_FOG] = new PixelShader();
	m_pPS[PS_FOG]->Compile(code);
}
// Extended 照明を設定する。
void ShaderList::SetExtendedLight(const ExtendedLight& light)
{
	// writable は writableを保持し、WriteBuffer に渡すときに使う。
	ExtendedLight writable = light;
	m_pPS[PS_LAMBERT]->WriteBuffer(1, &writable);
}
