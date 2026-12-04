#ifndef __SPRITE_H__
#define __SPRITE_H__

#include <DirectXMath.h>
#include <memory>
#include "MeshBuffer.h"
#include "Shader.h"
#include "Texture.h"

class Sprite
{
public:
	/// @brief Initを処理する。
	static void Init();
	/// @brief Uninitを処理する。
	static void Uninit();
	/// @brief 描画を処理する。
	static void Draw();

	/// @brief オフセットを設定する。
	static void SetOffset(DirectX::XMFLOAT2 offset);
	/// @brief サイズを設定する。
	static void SetSize(DirectX::XMFLOAT2 size);
	/// @brief UV_Posを設定する。
	static void SetUVPos(DirectX::XMFLOAT2 pos);
	/// @brief UV_Scaleを設定する。
	static void SetUVScale(DirectX::XMFLOAT2 scale);
	/// @brief 色を設定する。
	static void SetColor(DirectX::XMFLOAT4 color);
	/// @brief テクスチャを設定する。
	static void SetTexture(Texture* tex);

	/// @brief ワールドを設定する。
	static void SetWorld(DirectX::XMFLOAT4X4 world);
	/// @brief ビューを設定する。
	static void SetView(DirectX::XMFLOAT4X4 view);
	/// @brief Projectionを設定する。
	static void SetProjection(DirectX::XMFLOAT4X4 proj);

	/// @brief 頂点 シェーダーを設定する。
	static void SetVertexShader(Shader* vs);
	/// @brief Pixel シェーダーを設定する。
	static void SetPixelShader(Shader* ps);

private:
	struct Data
	{
		/// mesh は メッシュを保持し、関連する処理で状態や値を参照するために使う。
		std::shared_ptr<MeshBuffer> mesh;
		DirectX::XMFLOAT4X4 matrix[3];
		DirectX::XMFLOAT4 param[3];
		/// texture は テクスチャを保持し、関連する処理で状態や値を参照するために使う。
		Texture* texture;
		Shader* vs;
		Shader* ps;
	};
	/// m_data は データを保持し、関連する処理で状態や値を参照するために使う。
	static Data m_data;
	static std::shared_ptr<VertexShader> m_defVS;
	static std::shared_ptr<PixelShader> m_defPS;
};

#endif // __SPRITE_H__