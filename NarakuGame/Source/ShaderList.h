#ifndef __SHADER_LIST_H__
#define __SHADER_LIST_H__

#include "Shader.h"
#include "Model.h"


class ShaderList
{
	// 定義
public:
	struct ExtendedLight
	{
		static constexpr int MaxPointLights = 8;
		DirectX::XMFLOAT4 directionalColor = { 1, 1, 1, 1 };
		DirectX::XMFLOAT4 directionalDirection = { 0, -1, 0, 0 };
		DirectX::XMFLOAT4 pointColorEnabled[MaxPointLights] = {};
		DirectX::XMFLOAT4 pointPositionRange[MaxPointLights] = {};
		DirectX::XMFLOAT4 spotColorEnabled = {};
		DirectX::XMFLOAT4 spotPositionRange = {};
		DirectX::XMFLOAT4 spotDirectionInnerCos = {};
		DirectX::XMFLOAT4 spotOuterCos = {};
		DirectX::XMFLOAT4 atmosphereColorStrength = {};
		DirectX::XMFLOAT4 atmosphereOriginStart = {};
		DirectX::XMFLOAT4 atmosphereRange = { 1, 0, 0, 0 };
	};
	enum VSKind
	{
		VS_WORLD, // SetWVP
		VS_ANIME, // SetWVP,SetBones
		VS_KIND_MAX
	};
	enum PSKind
	{
		PS_LAMBERT, //SetMaterial, SetLight
		PS_SPECULAR, //SetMaterial, SetLight, SetCameraPos
		PS_TOON, // SetMaterial, SetLight
		PS_FOG, // SetMaterial, SetLight,SetFog
		PS_KIND_MAX
	};


public:
	ShaderList();
	~ShaderList();

	static void Init();
	static void Uninit();

	// シェーダー設定
	static VertexShader* GetVS(VSKind vs);
	static PixelShader* GetPS(PSKind ps);

	// 定数バッファへの設定
	static void SetWVP(DirectX::XMFLOAT4X4* wvp);
	static void SetBones(DirectX::XMFLOAT4X4* bones200);
	static void SetMaterial(const Model::Material& material);
	static void SetLight(DirectX::XMFLOAT4 color, DirectX::XMFLOAT3 dir);
	static void SetExtendedLight(const ExtendedLight& light);
	static void SetCameraPos(const DirectX::XMFLOAT3 pos);
	static void SetFog(DirectX::XMFLOAT4 color, float start, float range);
	
private:
	static void MakeWorldVS();
	static void MakeAnimeVS();
	static void MakeLambertPS();
	static void MakeSpecularPS();
	static void MakeToonPS();
	static void MakeFogPS();

private:
	static VertexShader* m_pVS[VS_KIND_MAX];
	static PixelShader* m_pPS[PS_KIND_MAX];
	
};

#endif // __SHADER_LIST_H__
