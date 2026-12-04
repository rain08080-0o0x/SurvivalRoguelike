#ifndef __GEOMETORY_H__
#define __GEOMETORY_H__

#include <DirectXMath.h>
#include "Shader.h"
#include "MeshBuffer.h"

class Geometory
{
private:
	struct LineVertex
	{
		/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
		float pos[3];
		/// color は 色を保持し、関連する処理で状態や値を参照するために使う。
		float color[4];
	};
	struct Vertex
	{
		/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
		float pos[3];
		float uv[2];
	};
public:
	/// @brief Initを処理する。
	static void Init();
	/// @brief Uninitを処理する。
	static void Uninit();

	/// @brief ワールドを設定する。
	static void SetWorld(DirectX::XMFLOAT4X4 world);
	/// @brief ビューを設定する。
	static void SetView(DirectX::XMFLOAT4X4 view);
	/// @brief Projectionを設定する。
	static void SetProjection(DirectX::XMFLOAT4X4 proj);

	/// @brief 線を加える。
	static void AddLine(DirectX::XMFLOAT3 start, DirectX::XMFLOAT3 end,
		DirectX::XMFLOAT4 color = DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f));
	/// @brief Linesを描画する。
	static void DrawLines();
	/// @brief ボックスを描画する。
	static void DrawBox();
	/// @brief Cylinderを描画する。
	static void DrawCylinder();
	/// @brief Sphereを描画する。
	static void DrawSphere();

private:
	/// @brief VSを生成する。
	static void MakeVS();
	/// @brief PSを生成する。
	static void MakePS();
	/// @brief 線 シェーダーを生成する。
	static void MakeLineShader();
	/// @brief 線を生成する。
	static void MakeLine();

private:
	/// @brief ボックスを生成する。
	static void MakeBox();
	/// @brief Cylinderを生成する。
	static void MakeCylinder();
	/// @brief Sphereを生成する。
	static void MakeSphere();

private:
	/// MAX_LINE_NUM は 最大 LINE 数を保持し、処理対象の数や範囲を決めるために使う。
	static const int MAX_LINE_NUM = 50000;
	static const int CIRCLE_DETAIL = 16;
private:
	static MeshBuffer* m_pBox;
	static MeshBuffer* m_pCylinder;
	static MeshBuffer* m_pSphere;
	static MeshBuffer* m_pLines;
	static Shader* m_pVS;
	static Shader* m_pPS;
	/// m_pLineShader は p Line シェーダーを保持し、関連する処理で状態や値を参照するために使う。
	static Shader* m_pLineShader[2];
	static DirectX::XMFLOAT4X4 m_WVP[3];
	static void* m_pLineVtx;
	static int m_lineCnt;
};

#endif // __GEOMETORY_H__
