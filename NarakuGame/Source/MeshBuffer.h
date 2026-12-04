#ifndef __MESH_BUFFER_H__
#define __MESH_BUFFER_H__

#include "DirectX.h"

class MeshBuffer
{
public:
	struct Description
	{
		const void* pVtx;
		/// vtxSize は vtx サイズを保持し、処理対象の数や範囲を決めるために使う。
		UINT vtxSize;
		/// vtxCount は vtx 件数を保持し、処理対象の数や範囲を決めるために使う。
		UINT vtxCount;
		/// isWrite は isWriteのフラグ。対象の状態を表すために使う。
		bool isWrite;
		/// pIdx は pIdxを保持し、一覧から対象を特定するために使う。
		const void* pIdx;
		/// idxSize は idx サイズを保持し、処理対象の数や範囲を決めるために使う。
		UINT idxSize;
		/// idxCount は idx 件数を保持し、処理対象の数や範囲を決めるために使う。
		UINT idxCount;
		D3D11_PRIMITIVE_TOPOLOGY topology;
		/// keepCpuCopy は keepCpuCopyのフラグ。対象の状態を表すために使う。
		bool keepCpuCopy = true;
	};
public:
	/// @brief MeshBuffer のインスタンスを初期化する。
	MeshBuffer();
	/// @brief MeshBuffer が破棄されるときに保持している状態を終了する。
	~MeshBuffer();

	/// @brief Createを処理する。
	HRESULT Create(const Description& desc);
	/// @brief 描画を処理する。
	void Draw(int count = 0);
	/// @brief Writeを処理する。
	HRESULT Write(void* pVtx);

	/// @brief Descを取得する。
	Description GetDesc();

private:
	/// @brief 頂点 バッファを作成する。
	HRESULT CreateVertexBuffer(const void* pIdx, UINT size, UINT count, bool isWrite);
	/// @brief インデックス バッファを作成する。
	HRESULT CreateIndexBuffer(const void* pVtx, UINT size, UINT count);

private:
	/// m_pVtxBuffer は p Vtx バッファを保持し、関連する処理で状態や値を参照するために使う。
	ID3D11Buffer* m_pVtxBuffer;
	/// m_pIdxBuffer は p Idx バッファを保持し、関連する処理で状態や値を参照するために使う。
	ID3D11Buffer* m_pIdxBuffer;
	Description m_desc;

};

#endif // __MESH_BUFFER_H__