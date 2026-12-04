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
		/// MaxPointLights は 最大 地点 Lightsを保持し、関連する処理で状態や値を参照するために使う。
		static constexpr int MaxPointLights = 8;
		/// directionalColor は directional 色を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT4 directionalColor = { 1, 1, 1, 1 };
		/// directionalDirection は directional 方向を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT4 directionalDirection = { 0, -1, 0, 0 };
		/// pointColorEnabled は 地点 色 有効を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT4 pointColorEnabled[MaxPointLights] = {};
		/// pointPositionRange は 地点 位置 範囲を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT4 pointPositionRange[MaxPointLights] = {};
		/// spotColorEnabled は spot 色 有効を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT4 spotColorEnabled = {};
		/// spotPositionRange は spot 位置 範囲を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT4 spotPositionRange = {};
		/// spotDirectionInnerCos は spot 方向 Inner Cosを保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT4 spotDirectionInnerCos = {};
		DirectX::XMFLOAT4 spotOuterCos = {};
		/// atmosphereColorStrength は atmosphere 色 Strengthを保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT4 atmosphereColorStrength = {};
		/// atmosphereOriginStart は atmosphere 原点 開始を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT4 atmosphereOriginStart = {};
		/// atmosphereRange は atmosphere 範囲を保持し、関連する処理で状態や値を参照するために使う。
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
	/// @brief ShaderList のインスタンスを初期化する。
	ShaderList();
	/// @brief ShaderList が破棄されるときに保持している状態を終了する。
	~ShaderList();

	/// @brief Initを処理する。
	static void Init();
	/// @brief Uninitを処理する。
	static void Uninit();

	// シェーダー設定
	static VertexShader* GetVS(VSKind vs);
	static PixelShader* GetPS(PSKind ps);

	// 定数バッファへの設定
	static void SetWVP(DirectX::XMFLOAT4X4* wvp);
	/// @brief Bonesを設定する。
	static void SetBones(DirectX::XMFLOAT4X4* bones200);
	/// @brief マテリアルを設定する。
	static void SetMaterial(const Model::Material& material, bool useVertexColor = false);
	/// @brief 照明を設定する。
	static void SetLight(DirectX::XMFLOAT4 color, DirectX::XMFLOAT3 dir);
	/// @brief Extended 照明を設定する。
	static void SetExtendedLight(const ExtendedLight& light);
	/// @brief カメラ Posを設定する。
	static void SetCameraPos(const DirectX::XMFLOAT3 pos);
	/// @brief Fogを設定する。
	static void SetFog(DirectX::XMFLOAT4 color, float start, float range);
	
private:
	/// @brief ワールド VSを生成する。
	static void MakeWorldVS();
	/// @brief Anime_VSを生成する。
	static void MakeAnimeVS();
	/// @brief Lambert_PSを生成する。
	static void MakeLambertPS();
	/// @brief Specular_PSを生成する。
	static void MakeSpecularPS();
	/// @brief Toon_PSを生成する。
	static void MakeToonPS();
	/// @brief Fog_PSを生成する。
	static void MakeFogPS();

private:
	static VertexShader* m_pVS[VS_KIND_MAX];
	static PixelShader* m_pPS[PS_KIND_MAX];
	
};

#endif // __SHADER_LIST_H__
