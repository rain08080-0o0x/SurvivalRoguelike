#include "MeshBuffer.h"

// MeshBuffer のインスタンスを初期化する。
MeshBuffer::MeshBuffer()
	: m_pVtxBuffer(NULL), m_pIdxBuffer(NULL), m_desc{}
{
}
// MeshBuffer が破棄されるときに保持している状態を終了する。
MeshBuffer::~MeshBuffer()
{
	SAFE_DELETE_ARRAY(m_desc.pIdx);
	SAFE_DELETE_ARRAY(m_desc.pVtx);
	SAFE_RELEASE(m_pIdxBuffer);
	SAFE_RELEASE(m_pVtxBuffer);
}

// hrを更新する。m_descを更新する。
HRESULT MeshBuffer::Create(const Description& desc)
{
	// hr は hrを保持し、処理結果として呼び出し元へ返す。
	HRESULT hr = E_FAIL;

	// 頂点バッファ作成
	hr = CreateVertexBuffer(desc.pVtx, desc.vtxSize, desc.vtxCount, desc.isWrite);

	if (FAILED(hr)) { return hr; }

	// インデックスバッファ作成
	if (desc.pIdx) {
		hr = CreateIndexBuffer(desc.pIdx, desc.idxSize, desc.idxCount);

		if (FAILED(hr)) { return hr; }
	}

	// バッファ情報のコピー
	m_desc = desc;

	if (!desc.keepCpuCopy)
	{
		m_desc.pVtx = nullptr;
		m_desc.pIdx = nullptr;
		return hr;
	}

	// 頂点、インデックスの情報をコピー
	rsize_t vtxMemSize = desc.vtxSize * desc.vtxCount;
	// pVtx は pVtxを保持し、CreateVertexBuffer に渡すときに使う。
	void* pVtx = new char[vtxMemSize];
	memcpy_s(pVtx, vtxMemSize, desc.pVtx, vtxMemSize);
	m_desc.pVtx = pVtx;

	if (m_desc.pIdx) {
		// idxMemSize は idx Mem サイズを保持し、memcpy_s に渡すときに使う。
		rsize_t idxMemSize = desc.idxSize * desc.idxCount;
		// pIdx は pIdxを保持し、一覧から対象を特定するために使う。
		void* pIdx = new char[idxMemSize];
		memcpy_s(pIdx, idxMemSize, desc.pIdx, idxMemSize);
		m_desc.pIdx = pIdx;
	}

	// hrを返す。
	return hr;
}


// IASetPrimitiveTopologyを処理する。IA Set 頂点 Buffersを処理する。
void MeshBuffer::Draw(int count)
{
	// pContext は GetContext から取得した p コンテキスト。後続の計算や参照に使う。
	ID3D11DeviceContext* pContext = GetContext();
	// stride は strideを保持し、IASetVertexBuffers に渡すときに使う。
	UINT stride = m_desc.vtxSize;
	// offset は オフセットを保持し、IASetVertexBuffers に渡すときに使う。
	UINT offset = 0;

	// IASetPrimitiveTopologyを処理する。
	pContext->IASetPrimitiveTopology(m_desc.topology);
	pContext->IASetVertexBuffers(0, 1, &m_pVtxBuffer, &stride, &offset);

	// 描画
	if (m_desc.idxCount > 0)
	{
		// format は 形式を保持し、IASetIndexBuffer に渡すときに使う。
		DXGI_FORMAT format;

		// (m_desc.idxSize) に応じて 4 と 2 などの処理を振り分ける。
		switch (m_desc.idxSize)
		{
		case 4: format = DXGI_FORMAT_R32_UINT; break;
		case 2: format = DXGI_FORMAT_R16_UINT; break;
		}

		pContext->IASetIndexBuffer(m_pIdxBuffer, format, 0);
		pContext->DrawIndexed(count ? count : m_desc.idxCount, 0, 0);
	}
	else
	{
		// 頂点バッファのみで描画
		pContext->Draw(count ? count : m_desc.vtxCount, 0);
	}

}

// hrを更新する。memcpy_sを処理する。
HRESULT MeshBuffer::Write(void* pVtx)
{
	if (!m_desc.isWrite) { return E_FAIL; }

	// hrを用意する。
	// hr は hrを保持し、処理結果として呼び出し元へ返す。
	HRESULT hr;
	// pDevice は GetDevice から取得した p デバイス。後続の計算や参照に使う。
	ID3D11Device* pDevice = GetDevice();
	// pContext は GetContext から取得した p コンテキスト。後続の計算や参照に使う。
	ID3D11DeviceContext* pContext = GetContext();
	// mapResource は マップ Resourceを保持し、Map に渡すときに使う。
	D3D11_MAPPED_SUBRESOURCE mapResource;

	// データコピー
	hr = pContext->Map(m_pVtxBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapResource);

	if (SUCCEEDED(hr))
	{
		// size は サイズを保持し、memcpy_s に渡すときに使う。
		rsize_t size = m_desc.vtxCount * m_desc.vtxSize;
		memcpy_s(mapResource.pData, size, pVtx, size);
		pContext->Unmap(m_pVtxBuffer, 0);
	}

	return hr;
}

// Descを取得する。
MeshBuffer::Description MeshBuffer::GetDesc()
{
	return m_desc;
}

// 頂点 バッファを作成する。
HRESULT MeshBuffer::CreateVertexBuffer(const void* pVtx, UINT size, UINT count, bool isWrite)
{
	//--- 作成するバッファの情報
	D3D11_BUFFER_DESC bufDesc = {};
	bufDesc.ByteWidth = size * count;
	bufDesc.Usage = D3D11_USAGE_DEFAULT;
	bufDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

	if (isWrite)
	{
		bufDesc.Usage = D3D11_USAGE_DYNAMIC;
		bufDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	}

	//--- バッファの初期値を設定
	D3D11_SUBRESOURCE_DATA subResource = {};
	subResource.pSysMem = pVtx;

	//--- 頂点バッファの作成
	HRESULT hr;
	// pDevice は GetDevice から取得した p デバイス。後続の計算や参照に使う。
	ID3D11Device* pDevice = GetDevice();
	hr = pDevice->CreateBuffer(&bufDesc, &subResource, &m_pVtxBuffer);

	// hrを返す。
	return hr;
}

// インデックス バッファを作成する。
HRESULT MeshBuffer::CreateIndexBuffer(const void* pIdx, UINT size, UINT count)
{
	// インデックスサイズの確認
	switch (size)
	{
	default:
		return E_FAIL;
	case 2:
	case 4:
		break;
	}

	// バッファの情報を設定
	D3D11_BUFFER_DESC bufDesc = {};
	bufDesc.ByteWidth = size * count;
	bufDesc.Usage = D3D11_USAGE_DEFAULT;
	bufDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	// バッファの初期データ
	D3D11_SUBRESOURCE_DATA subResource = {};
	subResource.pSysMem = pIdx;

	// インデックスバッファ生成
	ID3D11Device* pDevice = GetDevice();
	// hr は hrを保持し、処理結果として呼び出し元へ返す。
	HRESULT hr;
	hr = pDevice->CreateBuffer(&bufDesc, &subResource, &m_pIdxBuffer);

	// hrを返す。
	return hr;
}