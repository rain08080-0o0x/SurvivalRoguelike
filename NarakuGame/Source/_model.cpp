#include "Model.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>


// Assimpの頂点と面を座標系に合わせて変換しDirectXの描画バッファを作る。
void Model::MakeMesh(const void* ptr, float scale, Flip flip)
{
	// 事前準備
	aiVector3D zero3(0.0f, 0.0f, 0.0f);
	aiColor4D one4(1.0f, 1.0f, 1.0f, 1.0f);
	// pScene は p シーンを保持し、resize に渡すときに使う。
	const aiScene* pScene = reinterpret_cast<const aiScene*>(ptr);
	// xFlip は X座標 Flipを保持し、XMFLOAT3 に渡すときに使う。
	float xFlip = flip == Flip::XFlip ? -1.0f : 1.0f;
	// zFlip は Z座標 Flipを保持し、XMFLOAT3 に渡すときに使う。
	float zFlip = (flip == Flip::ZFlip || flip == Flip::ZFlipUseAnime) ? -1.0f : 1.0f;
	// idx1 は idx1を保持し、配列や一覧の参照位置を指定する。
	int idx1 = (flip == Flip::XFlip || flip == Flip::ZFlip) ? 2 : 1;
	// idx2 は idx2を保持し、配列や一覧の参照位置を指定する。
	int idx2 = (flip == Flip::XFlip || flip == Flip::ZFlip) ? 1 : 2;

	// メッシュの作成
	m_meshes.resize(pScene->mNumMeshes);

	// m_meshesの要素数分を順に処理する。各回で resizeを処理する。m_meshes[i].vertices[j]を更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (unsigned int i = 0; i < m_meshes.size(); ++i)
	{
		// 頂点書き込み先の領域を用意
		m_meshes[i].vertices.resize(pScene->mMeshes[i]->mNumVertices);

		// 頂点データの書き込み
		for (unsigned int j = 0; j < m_meshes[i].vertices.size(); ++j) {
			// ☆モデルデータから値の取得
			aiVector3D pos = pScene->mMeshes[i]->mVertices[j];
			// normal は 法線を保持し、XMFLOAT3 に渡すときに使う。
			aiVector3D normal = pScene->mMeshes[i]->HasNormals() ?
				pScene->mMeshes[i]->mNormals[j] : zero3;
			// uv は uvを保持し、XMFLOAT2 に渡すときに使う。
			aiVector3D uv = pScene->mMeshes[i]->HasTextureCoords(0) ?
				pScene->mMeshes[i]->mTextureCoords[0][j] : zero3;
			// color は 色を保持し、XMFLOAT4 に渡すときに使う。
			aiColor4D color = pScene->mMeshes[i]->HasVertexColors(0) ?
				pScene->mMeshes[i]->mColors[0][j] : one4;

			// ☆値を設定
			m_meshes[i].vertices[j] = {
				DirectX::XMFLOAT3(pos.x * scale * xFlip, pos.y * scale, pos.z * scale * zFlip),
                DirectX::XMFLOAT3(normal.x * xFlip, normal.y, normal.z * zFlip),
				DirectX::XMFLOAT2(uv.x, uv.y),
				DirectX::XMFLOAT4(color.r, color.g, color.b, color.a)
			};
		}

		// ボーン生成
		MakeWeight(pScene, i);

		// インデックスの書き込み先の用意
		// mNumFacesはポリゴンの数を表す(１ポリゴンで3インデックス
		m_meshes[i].indices.resize(pScene->mMeshes[i]->mNumFaces * 3);

		// インデックスの書き込み
		for (unsigned int j = 0; j < pScene->mMeshes[i]->mNumFaces; ++j) {
			// ☆モデルデータから値の取得
			aiFace face = pScene->mMeshes[i]->mFaces[j];
			// ☆値の設定
			int idx = j * 3;
			m_meshes[i].indices[idx + 0] = face.mIndices[0];
			m_meshes[i].indices[idx + 1] = face.mIndices[idx1];
			m_meshes[i].indices[idx + 2] = face.mIndices[idx2];
		}

		// マテリアルの割り当て
		m_meshes[i].materialID = pScene->mMeshes[i]->mMaterialIndex;

		// ☆頂点バッファに必要なデータを設定
		MeshBuffer::Description desc = {};
		desc.pVtx = m_meshes[i].vertices.data();
		desc.vtxSize = sizeof(Vertex);
		desc.vtxCount = m_meshes[i].vertices.size();
		desc.pIdx = m_meshes[i].indices.data();
		desc.idxSize = sizeof(unsigned long);
		desc.idxCount = m_meshes[i].indices.size();
		desc.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
				
		// ☆頂点バッファ作成
		m_meshes[i].pMesh = new MeshBuffer();
		m_meshes[i].pMesh->Create(desc);
	}
}
// Assimpから色とテクスチャを読み取り描画用マテリアルを作る。
void Model::MakeMaterial(const void* ptr, std::string directory)
{
	// 事前準備
	aiColor3D color(0.0f, 0.0f, 0.0f);
	// shininess は shininessを保持し、条件を満たすか判定するために使う。
	float shininess = 0.0f;
	// pScene は p シーンを保持し、条件を満たすか判定するために使う。
	const aiScene* pScene = reinterpret_cast<const aiScene*>(ptr);

	// マテリアルの作成
	m_materials.resize(pScene->mNumMaterials);

	// m_materialsの要素数分を順に処理する。各回で m_materials[i].diffuseを更新する。m_materials[i].ambientを更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (unsigned int i = 0; i < m_materials.size(); ++i)
	{
		//--- 各種マテリアルパラメーターの読み取り
		// ☆拡散光の読み取り
		if (pScene->mMaterials[i]->Get(AI_MATKEY_COLOR_DIFFUSE, color) == AI_SUCCESS)
			m_materials[i].diffuse = DirectX::XMFLOAT4(color.r, color.g, color.b, 1.0f);
		else
			m_materials[i].diffuse = DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
		// ☆環境光の読み取り
		if (pScene->mMaterials[i]->Get(AI_MATKEY_COLOR_AMBIENT, color) == AI_SUCCESS)
			m_materials[i].ambient = DirectX::XMFLOAT4(color.r, color.g, color.b, 1.0f);
		else
			m_materials[i].ambient = DirectX::XMFLOAT4(0.3f, 0.3f, 0.3f, 1.0f);
		// ☆反射光の読み取り
		if (pScene->mMaterials[i]->Get(AI_MATKEY_COLOR_SPECULAR, color) == AI_SUCCESS)
			m_materials[i].specular = DirectX::XMFLOAT4(color.r, color.g, color.b, 0.0f);
		else
			m_materials[i].specular = DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
		// ☆反射光の強さを読み取り
		if (pScene->mMaterials[i]->Get(AI_MATKEY_SHININESS, shininess) == AI_SUCCESS)
			m_materials[i].specular.w = shininess;

		// テクスチャ読み込み処理
		HRESULT hr;
		// path は パスを保持し、条件を満たすか判定するために使う。
		aiString path;

		// テクスチャのパス情報を読み込み
		m_materials[i].pTexture = nullptr;

		if (pScene->mMaterials[i]->Get(AI_MATKEY_TEXTURE_DIFFUSE(0), path) != AI_SUCCESS) {
			continue;
		}

		// テクスチャ領域確保
		m_materials[i].pTexture = new Texture;

		// そのまま読み込み
		hr = m_materials[i].pTexture->Create(path.C_Str());

		if (SUCCEEDED(hr)) { continue; }

		// ディレクトリと連結して探索
		hr = m_materials[i].pTexture->Create((directory + path.C_Str()).c_str());

		if (SUCCEEDED(hr)) { continue; }

		// モデルと同じ階層を探索
		// パスからファイル名のみ取得
		std::string fullPath = path.C_Str();
		// strIt は begin から取得した strIt。後続処理を続けられるか判定するために使う。
		std::string::iterator strIt = fullPath.begin();

		// 条件 (strIt != fullPath.end()) を満たす間繰り返す。各回で *strItを更新する。
		while (strIt != fullPath.end()) {
			if (*strIt == '/')
				*strIt = '\\';
			++strIt;
		}

		// find は find_last_of から取得した find。後続処理を続けられるか判定するために使う。
		size_t find = fullPath.find_last_of("\\");
		// fileName は ファイル 名前を保持し、Create に渡すときに使う。
		std::string fileName = fullPath;

		if (find != std::string::npos)
			fileName = fileName.substr(find + 1);
		// テクスチャの読込
		hr = m_materials[i].pTexture->Create((directory + fileName).c_str());

		if (SUCCEEDED(hr)) { continue; }

		// モデルと同じ階層の texture サブフォルダを探索
		hr = m_materials[i].pTexture->Create((directory + "texture\\" + fileName).c_str());

		if (SUCCEEDED(hr)) { continue; }

		// モデルと同じ階層の textures サブフォルダを探索
		hr = m_materials[i].pTexture->Create((directory + "textures\\" + fileName).c_str());

		if (SUCCEEDED(hr)) { continue; }

		// テクスチャが見つからなかった
		delete m_materials[i].pTexture;
		m_materials[i].pTexture = nullptr;
#ifdef _DEBUG
		m_errorStr += path.C_Str();
#endif
	}
}
