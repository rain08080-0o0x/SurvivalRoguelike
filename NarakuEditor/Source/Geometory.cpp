#include "Geometory.h"

// m_pBox は m_pBoxを保持し、条件を満たすか判定するために使う。
MeshBuffer* Geometory::m_pBox;
// m_pCylinder は m_pCylinderを保持し、条件を満たすか判定するために使う。
MeshBuffer* Geometory::m_pCylinder;
// m_pSphere は m_pSphereを保持し、条件を満たすか判定するために使う。
MeshBuffer* Geometory::m_pSphere;
// m_pLines は m_pLinesを保持し、SAFE_DELETE に渡すときに使う。
MeshBuffer* Geometory::m_pLines;
// m_pVS は m_pVSを保持し、SAFE_DELETE に渡すときに使う。
Shader* Geometory::m_pVS;
// m_pPS は m_pPSを保持し、SAFE_DELETE に渡すときに使う。
Shader* Geometory::m_pPS;
// m_pLineShader は p Line シェーダーを保持し、SAFE_DELETE に渡すときに使う。
Shader* Geometory::m_pLineShader[2];
// m_WVP は m_WVPを保持し、XMStoreFloat4x4 に渡すときに使う。
DirectX::XMFLOAT4X4 Geometory::m_WVP[3];
// m_pLineVtx は m_pLineVtxを保持し、SAFE_DELETE_ARRAY に渡すときに使う。
void* Geometory::m_pLineVtx;
// m_lineCnt は m_lineCntを保持し、配列や一覧の参照位置を指定する。
int Geometory::m_lineCnt = 0;

// XMStoreFloat4x4を処理する。ボックスを生成する。
void Geometory::Init()
{
	// iが3未満の範囲を順に処理する。各回で XMStoreFloat4x4を処理する。
	for (int i = 0; i < 3; ++i)
		DirectX::XMStoreFloat4x4(&m_WVP[i], DirectX::XMMatrixIdentity());
	MakeBox();
	MakeCylinder();
	MakeSphere();
	MakeVS();
	MakePS();
	MakeLineShader();
	MakeLine();
}
// SAFE_DELETE_ARRAYを処理する。SAFE_DELETEを処理する。
void Geometory::Uninit()
{
	SAFE_DELETE_ARRAY(m_pLineVtx);
	SAFE_DELETE(m_pLineShader[1]);
	SAFE_DELETE(m_pLineShader[0]);
	SAFE_DELETE(m_pPS);
	SAFE_DELETE(m_pVS);
	SAFE_DELETE(m_pLines);
	SAFE_DELETE(m_pSphere);
	SAFE_DELETE(m_pCylinder);
	SAFE_DELETE(m_pBox);
}

// ワールドを設定する。
void Geometory::SetWorld(DirectX::XMFLOAT4X4 world)
{
	m_WVP[0] = world;
}
// ビューを設定する。
void Geometory::SetView(DirectX::XMFLOAT4X4 view)
{
	m_WVP[1] = view;
}
// Projectionを設定する。
void Geometory::SetProjection(DirectX::XMFLOAT4X4 proj)
{
	m_WVP[2] = proj;
}

// 線を加える。
void Geometory::AddLine(DirectX::XMFLOAT3 start, DirectX::XMFLOAT3 end, DirectX::XMFLOAT4 color)
{
	if (m_lineCnt < MAX_LINE_NUM)
	{
		// pVtx は pVtxを作業値として保持し、処理中に更新する。
		LineVertex* pVtx = reinterpret_cast<LineVertex*>(m_pLineVtx);
		pVtx[m_lineCnt * 2 + 0] = { start.x, start.y, start.z, color.x, color.y, color.z, color.w};
		pVtx[m_lineCnt * 2 + 1] = { end.x, end.y, end.z, color.x, color.y, color.z, color.w };
		++m_lineCnt;
	}
}
// Linesを描画する。
void Geometory::DrawLines()
{
	if (m_lineCnt == 0)
		return;

	// バッファを書き出す。
	m_pLineShader[0]->WriteBuffer(0, m_WVP);
	m_pLineShader[0]->Bind();
	m_pLineShader[1]->Bind();
	m_pLines->Write(m_pLineVtx);
	m_pLines->Draw(m_lineCnt * 2);
	m_lineCnt = 0;
}

// ボックスを描画する。
void Geometory::DrawBox()
{
	if (m_pBox == nullptr)
		return;
	m_pVS->WriteBuffer(0, m_WVP);
	m_pVS->Bind();
	m_pPS->Bind();
	m_pBox->Draw();
}
// Cylinderを描画する。
void Geometory::DrawCylinder()
{
	if (m_pCylinder == nullptr)
		return;
	m_pVS->WriteBuffer(0, m_WVP);
	m_pVS->Bind();
	m_pPS->Bind();
	m_pCylinder->Draw();
}
// Sphereを描画する。
void Geometory::DrawSphere()
{
	if (m_pSphere == nullptr)
		return;
	m_pVS->WriteBuffer(0, m_WVP);
	m_pVS->Bind();
	m_pPS->Bind();
	m_pSphere->Draw();
}

// VSを生成する。
void Geometory::MakeVS()
{
// VSCode は VSCodeを保持し、Compile に渡すときに使う。
const char* VSCode = R"EOT(
struct VS_IN {
	float3 pos : POSITION0;
	float2 uv : TEXCOORD0;
};
struct VS_OUT {
	float4 pos : SV_POSITION;
	float2 uv : TEXCOORD0;
};
cbuffer Matrix : register(b0) {
	float4x4 world;
	float4x4 view;
	float4x4 proj;
};
VS_OUT main(VS_IN vin) {
	VS_OUT vout;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos = mul(vout.pos, world);
	vout.pos = mul(vout.pos, view);
	vout.pos = mul(vout.pos, proj);
	vout.uv = vin.uv;
	return vout;
})EOT";

	// m_pVSを更新する。
	m_pVS = new VertexShader();
	m_pVS->Compile(VSCode);
}

// PSを生成する。
void Geometory::MakePS()
{
#ifdef _DEBUG
	// PSCode は PSCodeを保持し、Compile に渡すときに使う。
	const char* PSCode = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float2 uv : TEXCOORD0;
};
float4 main(PS_IN pin) : SV_TARGET0 {
	float4 color = float4(1,1,1,1);
	float2 halfGrid = floor(abs(pin.uv) * 2.0f);
	float2 quatGrid = floor(abs(pin.uv) * 8.0f);

	float half = fmod(halfGrid.x + halfGrid.y, 2.0f);
	float quat = fmod(quatGrid.x + quatGrid.y, 2.0f);

	color.rgb = ((half * 0.1f) * quat + 0.45f) + (1 - quat) * 0.05f;
	return color;
})EOT";
#else
	// PSCode は PSCodeを保持し、Compile に渡すときに使う。
	const char* PSCode = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float2 uv : TEXCOORD0;
};
float4 main(PS_IN pin) : SV_TARGET0 {
	return float4(1.0f, 0.0f, 1.0f, 1.0f);
})EOT";
#endif

	// m_pPSを更新する。
	m_pPS = new PixelShader();
	m_pPS->Compile(PSCode);
}
// 線 シェーダーを生成する。
void Geometory::MakeLineShader()
{
	// VSCode は VSCodeを保持し、Compile に渡すときに使う。
	const char* VSCode = R"EOT(
struct VS_IN {
	float3 pos : POSITION0;
	float4 color : COLOR0;
};
struct VS_OUT {
	float4 pos : SV_POSITION;
	float4 color : COLOR0;
};
cbuffer Matrix : register(b0) {
	float4x4 world;
	float4x4 view;
	float4x4 proj;
};
VS_OUT main(VS_IN vin) {
	VS_OUT vout;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos = mul(vout.pos, view);
	vout.pos = mul(vout.pos, proj);
	vout.color = vin.color;
	return vout;
})EOT";

	// * PSCodeを用意する。
	// PSCode は PSCodeを保持し、Compile に渡すときに使う。
	const char* PSCode = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float4 color : COLOR0;
};
float4 main(PS_IN pin) : SV_TARGET0 {
	return pin.color;
})EOT";

	// m_pLineShader[0]を更新する。
	m_pLineShader[0] = new VertexShader();
	m_pLineShader[0]->Compile(VSCode);
	m_pLineShader[1] = new PixelShader();
	m_pLineShader[1]->Compile(PSCode);
}
// 線を生成する。
void Geometory::MakeLine()
{
	m_pLineVtx = new LineVertex[MAX_LINE_NUM * 2];
	m_lineCnt = 0;
	// desc は descを保持し、Create に渡すときに使う。
	MeshBuffer::Description desc = {};
	desc.pVtx = m_pLineVtx;
	desc.vtxCount = MAX_LINE_NUM * 2;
	desc.vtxSize = sizeof(LineVertex);
	desc.topology = D3D11_PRIMITIVE_TOPOLOGY_LINELIST;
	desc.isWrite = true;
	m_pLines = new MeshBuffer();
	m_pLines->Create(desc);
}
