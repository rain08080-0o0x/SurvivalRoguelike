#include "Model.h"
#include "DirectXTex/TextureLoad.h"
#include <algorithm>
#include <assimp/Importer.hpp>
#include <assimp/IOStream.hpp>
#include <assimp/IOSystem.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <cstdio>

#ifdef _DEBUG
#include "Geometory.h"
#endif

#if _MSC_VER >= 1930
#ifdef _DEBUG
#pragma comment(lib, "assimp-vc143-mtd.lib")
#else
#pragma comment(lib, "assimp-vc143-mt.lib")
#endif
#elif _MSC_VER >= 1920
#ifdef _DEBUG
#pragma comment(lib, "assimp-vc142-mtd.lib")
#else
#pragma comment(lib, "assimp-vc142-mt.lib")
#endif
#elif _MSC_VER >= 1910
#ifdef _DEBUG
#pragma comment(lib, "assimp-vc141-mtd.lib")
#else
#pragma comment(lib, "assimp-vc141-mt.lib")
#endif
#endif

// staticメンバ変数定義
VertexShader*	Model::m_pDefVS		= nullptr;
// m_pDefPS は m_pDefPSを保持し、MakeModelDefaultShader に渡すときに使う。
PixelShader*	Model::m_pDefPS		= nullptr;
// m_shaderRef は シェーダー Refを保持し、条件を満たすか判定するために使う。
unsigned int	Model::m_shaderRef	= 0;
#ifdef _DEBUG
// m_errorStr は エラー Strを保持し、処理結果として呼び出し元へ返す。
std::string		Model::m_errorStr	= "";
#endif

/*
* @brief assimp内の行列をXMMATRIX型に変換
* @param[in] M assimpの行列
* @return 変換後の行列
*/
DirectX::XMMATRIX GetMatrixFromAssimpMatrix(aiMatrix4x4 M)
{
	return DirectX::XMMatrixSet(
		M.a1, M.b1, M.c1, M.d1,
		M.a2, M.b2, M.c2, M.d2,
		M.a3, M.b3, M.c3, M.d3,
		M.a4, M.b4, M.c4, M.d4
	);
}

/*
* @brief デフォルトのシェーダーを作成
* @param[out] vs 頂点シェーダー格納先
* @param[out] ps ピクセルシェーダー格納先
*/
void MakeModelDefaultShader(VertexShader** vs, PixelShader** ps)
{
	// ModelVS は モデル VSを保持し、Compile に渡すときに使う。
	const char* ModelVS = R"EOT(
struct VS_IN {
	float3 pos : POSITION0;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
};
struct VS_OUT {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
};
VS_OUT main(VS_IN vin) {
	VS_OUT vout;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos.z += 0.5f;
	vout.pos.y -= 0.8f;
	vout.normal = vin.normal;
	vout.uv = vin.uv;
	return vout;
})EOT";
	// ModelPS は モデル PSを保持し、Compile に渡すときに使う。
	const char* ModelPS = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
float4 main(PS_IN pin) : SV_TARGET
{
	return tex.Sample(samp, pin.uv);
})EOT";
	*vs = new VertexShader();
	(*vs)->Compile(ModelVS);
	*ps = new PixelShader();
	(*ps)->Compile(ModelPS);
}



/*
* @brief コンストラクタ
*/
Model::Model()
	: m_loadScale(1.0f)
	, m_loadFlip(None)
	, m_playNo(ANIME_NONE)
	, m_blendNo(ANIME_NONE)
	, m_parametric{ANIME_NONE, ANIME_NONE}
	, m_blendTime(0.0f)
	, m_blendTotalTime(0.0f)
	, m_parametricBlend(0.0f)
{
	// デフォルトシェーダーの適用
	if (m_shaderRef == 0)
	{
		MakeModelDefaultShader(&m_pDefVS, &m_pDefPS);
	}

	m_pVS = m_pDefVS;
	m_pPS = m_pDefPS;
	++m_shaderRef;
}

/*
* @brief デストラクタ
*/
Model::~Model()
{
	Reset();
	--m_shaderRef;

	if (m_shaderRef <= 0)
	{
		delete m_pDefPS;
		delete m_pDefVS;
	}
}

/*
* @brief 内部データ削除
*/
void Model::Reset()
{
	// meshIt は begin から取得した メッシュ It。後続処理を続けられるか判定するために使う。
	auto meshIt = m_meshes.begin();

	// 条件 (meshIt != m_meshes.end()) を満たす間繰り返す。各回で 不要になったオブジェクトを解放する。
	while (meshIt != m_meshes.end())
	{
		if (meshIt->pMesh) delete meshIt->pMesh;
		++meshIt;
	}

	// matItを用意する。
	// matIt は begin から取得した matIt。後続処理を続けられるか判定するために使う。
	auto matIt = m_materials.begin();

	// 条件 (matIt != m_materials.end()) を満たす間繰り返す。各回で 不要になったオブジェクトを解放する。
	while (matIt != m_materials.end())
	{
		if (matIt->pTexture) delete matIt->pTexture;
		++matIt;
	}
}

/*
* @brief 頂点シェーダー設定
*/
void Model::SetVertexShader(VertexShader* vs)
{
	m_pVS = vs;
}

/*
* @brief ピクセルシェーダー設定
*/
void Model::SetPixelShader(PixelShader* ps)
{
	m_pPS = ps;
}

namespace
{
	// MultiByteToWideCharを処理する。pop_backを処理する。
	std::wstring Utf8ToWideHelper(const char* utf8Str)
	{
		if (utf8Str == nullptr || *utf8Str == '\0') return L"";
		// len は MultiByteToWideChar から取得した len。後続処理を続けられるか判定するために使う。
		int len = MultiByteToWideChar(CP_UTF8, 0, utf8Str, -1, NULL, 0);

		if (len <= 0) return L"";
		// wide は wideを保持し、処理結果として呼び出し元へ返す。
		std::wstring wide(len, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, utf8Str, -1, &wide[0], len);

		if (!wide.empty() && wide.back() == L'\0') wide.pop_back();
		return wide;
	}

	// WideCharToMultiByteを処理する。pop_backを処理する。
	std::string WideToUtf8Helper(const std::wstring& wideStr)
	{
		if (wideStr.empty()) return "";
		// len は WideCharToMultiByte から取得した len。後続処理を続けられるか判定するために使う。
		int len = WideCharToMultiByte(CP_UTF8, 0, wideStr.c_str(), -1, NULL, 0, NULL, NULL);

		if (len <= 0) return "";
		// utf8 は utf8を保持し、処理結果として呼び出し元へ返す。
		std::string utf8(len, '\0');
		WideCharToMultiByte(CP_UTF8, 0, wideStr.c_str(), -1, &utf8[0], len, NULL, NULL);

		if (!utf8.empty() && utf8.back() == '\0') utf8.pop_back();
		return utf8;
	}

	// Absolute パスを取得する。
	std::wstring GetAbsolutePath(const std::wstring& path)
	{
		// required は GetFullPathNameW から取得した required。後続処理を続けられるか判定するために使う。
		const DWORD required = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);

		if (required == 0) return path;
		// absolute は absoluteを保持し、処理結果として呼び出し元へ返す。
		std::wstring absolute(required, L'\0');
		// written は GetFullPathNameW から取得した written。後続処理を続けられるか判定するために使う。
		const DWORD written = GetFullPathNameW(path.c_str(), required, &absolute[0], nullptr);

		if (written == 0 || written >= required) return path;
		absolute.resize(written);
		return absolute;
	}

	class Utf8FileStream final : public Assimp::IOStream
	{
	public:
		// Utf8 ファイル Streamを処理する。
		explicit Utf8FileStream(FILE* file) : m_file(file) {}
		// Utf8FileStream が破棄されるときに保持している状態を終了する。
		~Utf8FileStream() override { if (m_file != nullptr) std::fclose(m_file); }
		// Readを処理する。
		size_t Read(void* buffer, size_t size, size_t count) override { return std::fread(buffer, size, count, m_file); }
		// Writeを処理する。
		size_t Write(const void* buffer, size_t size, size_t count) override { return std::fwrite(buffer, size, count, m_file); }
		// seekOriginを更新する。
		aiReturn Seek(size_t offset, aiOrigin origin) override
		{
			// seekOrigin は seek 原点を保持し、処理結果として呼び出し元へ返す。
			int seekOrigin = SEEK_SET;

			if (origin == aiOrigin_CUR) seekOrigin = SEEK_CUR;
			else if (origin == aiOrigin_END) seekOrigin = SEEK_END;
			return _fseeki64(m_file, static_cast<__int64>(offset), seekOrigin) == 0 ? aiReturn_SUCCESS : aiReturn_FAILURE;
		}

		// Tellを処理する。
		size_t Tell() const override { return static_cast<size_t>(_ftelli64(m_file)); }
		// _fseeki64を処理する。
		size_t FileSize() const override
		{
			// current は _ftelli64 から取得した 現在。_fseeki64 に渡すときに使う。
			const __int64 current = _ftelli64(m_file);
			_fseeki64(m_file, 0, SEEK_END);
			// size は _ftelli64 から取得した サイズ。処理結果として呼び出し元に返す。
			const __int64 size = _ftelli64(m_file);
			_fseeki64(m_file, current, SEEK_SET);
			return static_cast<size_t>(size);
		}

		// fflushを処理する。
		void Flush() override { std::fflush(m_file); }

	private:
		/// m_file は ファイルを保持し、処理結果として呼び出し元へ返す。
		FILE* m_file;
	};

	class Utf8FileIOSystem final : public Assimp::IOSystem
	{
	public:
		// m_baseDirectoryを更新する。
		explicit Utf8FileIOSystem(const std::wstring& sourcePath)
		{
			// separator は find_last_of から取得した separator。substr に渡すときに使う。
			const size_t separator = sourcePath.find_last_of(L"\\/");
			m_baseDirectory = separator == std::wstring::npos ? L"" : sourcePath.substr(0, separator + 1);
		}

		// Exists の条件を判定して結果を返す。
		bool Exists(const char* file) const override
		{
			// attributes は GetFileAttributesW から取得した attributes。処理結果として呼び出し元に返す。
			const DWORD attributes = GetFileAttributesW(ResolvePath(file).c_str());
			return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
		}

		// getOsSeparatorを処理する。
		char getOsSeparator() const override { return '\\'; }
		// Openを処理する。
		Assimp::IOStream* Open(const char* file, const char* mode = "rb") override
		{
			if (mode == nullptr || mode[0] != 'r') return nullptr;
			// handle は handleを保持し、処理結果として呼び出し元へ返す。
			FILE* handle = nullptr;

			if (_wfopen_s(&handle, ResolvePath(file).c_str(), L"rb") != 0 || handle == nullptr) return nullptr;
			return new Utf8FileStream(handle);
		}

		// 不要になったオブジェクトを解放する。
		void Close(Assimp::IOStream* file) override { delete file; }

	private:
		// パスを解決する。
		std::wstring ResolvePath(const char* file) const
		{
			// path は Utf8ToWideHelper から取得した パス。処理結果として呼び出し元に返す。
			std::wstring path = Utf8ToWideHelper(file);

			if (path.size() >= 2 && path[1] == L':') return path;
			if (!path.empty() && (path[0] == L'\\' || path[0] == L'/')) return path;
			return m_baseDirectory + path;
		}

		/// m_baseDirectory は m_baseDirectoryを保持し、処理結果として呼び出し元へ返す。
		std::wstring m_baseDirectory;
	};

	// Assimp シーン From パスを読み取る。
	const aiScene* ReadAssimpSceneFromPath(Assimp::Importer& importer, const char* file, int flag)
	{
		// absolutePath は GetAbsolutePath から取得した absolute パス。WideToUtf8Helper に渡すときに使う。
		const std::wstring absolutePath = GetAbsolutePath(Utf8ToWideHelper(file));
		// absolutePathUtf8 は WideToUtf8Helper から取得した absolute パス Utf8。処理結果として呼び出し元に返す。
		const std::string absolutePathUtf8 = WideToUtf8Helper(absolutePath);

		if (absolutePathUtf8.empty()) return nullptr;
		importer.SetIOHandler(new Utf8FileIOSystem(absolutePath));
		return importer.ReadFile(absolutePathUtf8, flag);
	}
}

/*
* @brief モデルデータ読み込み
* @param[in] file 読み込むモデルファイルへのパス
* @param[in] scale モデルのサイズ変更
* @param[in] flip 反転設定
* @return 読み込み結果
*/
bool Model::Load(const char* file, float scale, Flip flip)
{
#ifdef _DEBUG
	m_errorStr = "";
#endif
	Reset();

	// assimpの設定
	Assimp::Importer importer;
	// flag は flagを保持し、ReadAssimpSceneFromPath に渡すときに使う。
	int flag = 0;
	flag |= aiProcess_Triangulate;
	flag |= aiProcess_FlipUVs;
	//flag |= aiProcess_MakeLeftHanded;

	// assimpで読み込み
	const aiScene* pScene = ReadAssimpSceneFromPath(importer, file, flag);

	if (!pScene) {
#ifdef _DEBUG
		m_errorStr = importer.GetErrorString();
#endif
		return false;
	}

	// 読み込み時の設定を保存
	m_loadScale = scale;
	m_loadFlip = flip;

	// ディレクトリの読み取り
	std::string directory = file;
	// strIt は begin から取得した strIt。後続処理を続けられるか判定するために使う。
	auto strIt = directory.begin();

	// 条件 (strIt != directory.end()) を満たす間繰り返す。各回で *strItを更新する。
	while (strIt != directory.end()) {
		if (*strIt == '/')
			*strIt = '\\';
		++strIt;
	}

	directory = directory.substr(0, directory.find_last_of('\\') + 1);

	// ノードの作成
	MakeBoneNodes(pScene);
	// メッシュ作成
	MakeMesh(pScene, scale, flip);
	// マテリアルの作成
	MakeMaterial(pScene, directory);

	// trueを返す。
	return true;
}

/*
* @brief 静的モデルデータ読み込み (ノード変換を頂点へ焼き込む)
* @param[in] file 読み込むモデルファイルへのパス
* @param[in] scale モデルのサイズ変更
* @param[in] flip 反転設定
* @return 読み込み結果
*/
bool Model::LoadStatic(const char* file, float scale, Flip flip)
{
#ifdef _DEBUG
	m_errorStr = "";
#endif
	Reset();

	// assimpの設定 (静的モデル用: ノード変換階層を頂点へ焼き込む)
	Assimp::Importer importer;
	// flag は flagを保持し、ReadAssimpSceneFromPath に渡すときに使う。
	int flag = 0;
	flag |= aiProcess_Triangulate;
	flag |= aiProcess_FlipUVs;
	flag |= aiProcess_PreTransformVertices;

	// assimpで読み込み
	const aiScene* pScene = ReadAssimpSceneFromPath(importer, file, flag);

	if (!pScene) {
#ifdef _DEBUG
		m_errorStr = importer.GetErrorString();
#endif
		return false;
	}

	// 読み込み時の設定を保存
	m_loadScale = scale;
	m_loadFlip = flip;

	// ディレクトリの読み取り
	std::string directory = file;
	// strIt は begin から取得した strIt。後続処理を続けられるか判定するために使う。
	auto strIt = directory.begin();

	// 条件 (strIt != directory.end()) を満たす間繰り返す。各回で *strItを更新する。
	while (strIt != directory.end()) {
		if (*strIt == '/')
			*strIt = '\\';
		++strIt;
	}

	directory = directory.substr(0, directory.find_last_of('\\') + 1);

	// ノードの作成
	MakeBoneNodes(pScene);
	// メッシュ作成
	MakeMesh(pScene, scale, flip);
	// マテリアルの作成
	MakeMaterial(pScene, directory);

	// trueを返す。
	return true;
}

/*
* @brief 描画
* @param[in] meshNo 描画するメッシュ、-1は全部表示
* @param[in] func メッシュ描画コールバック
*/
void Model::Draw(int meshNo)
{
	// シェーダー設定
	m_pVS->Bind();
	m_pPS->Bind();

	// テクスチャ自動設定
	bool isAutoTexture = (meshNo == -1);

	// 描画数設定
	size_t drawNum = m_meshes.size();

	if (meshNo != -1)
		drawNum = meshNo + 1;
	else
		meshNo = 0;


	// 描画
	for (UINT i = meshNo; i < drawNum; ++i)
	{
		if (isAutoTexture) {
			m_pPS->SetTexture(0, m_materials[m_meshes[i].materialID].pTexture);
		}

		m_meshes[i].pMesh->Draw();
	}
}

/*
* @brief メッシュ情報取得
* @param[in] index メッシュ番号
* @return 該当メッシュ情報
*/
const Model::Mesh* Model::GetMesh(unsigned int index)
{
	if (index < GetMeshNum())
	{
		return &m_meshes[index];
	}

	return nullptr;
}

/*
* @brief メッシュ数取得
*/
uint32_t Model::GetMeshNum()
{
	return static_cast<uint32_t>(m_meshes.size());
}

/*
* @brief マテリアル情報取得
* @param[in] index マテリアル番号
* @return 該当マテリアル情報
*/
const Model::Material* Model::GetMaterial(unsigned int index)
{
	if (index < GetMaterialNum())
	{
		return &m_materials[index];
	}

	return nullptr;
}

/*
* @brief マテリアル数取得
*/
uint32_t Model::GetMaterialNum()
{
	return static_cast<uint32_t>(m_materials.size());
}

/*
* @brief アニメーション後の変換行列取得
* @param[in] index ボーン番号
* @return 該当ボーンの変換行列
*/
DirectX::XMMATRIX Model::GetBone(NodeIndex index)
{
	if (index < m_nodes.size())
	{
		return m_nodes[index].mat;
	}

	return DirectX::XMMatrixIdentity();
}

/*
* @brief アニメーション情報取得
* @param[in] no アニメ番号
* @return 該当アニメーション情報
*/
const Model::Animation* Model::GetAnimation(AnimeNo no)
{
	if (AnimeNoCheck(no))
	{
		return &m_animes[no];
	}

	return nullptr;
}


/*
* @brief アニメーション読み込み
* @param[in] file 読み込むアニメーションファイルへのパス
* @return 内部で割り当てられたアニメーション番号
*/
Model::AnimeNo Model::AddAnimation(const char* file)
{
#ifdef _DEBUG
	m_errorStr = "";
#endif

	// assimpの設定
	Assimp::Importer importer;
	// flag は flagを保持し、ReadAssimpSceneFromPath に渡すときに使う。
	int flag = 0;
	flag |= aiProcess_Triangulate;
	flag |= aiProcess_FlipUVs;

	if (m_loadFlip == Flip::XFlip)  flag |= aiProcess_MakeLeftHanded;

	// assimpで読み込み
	const aiScene* pScene = ReadAssimpSceneFromPath(importer, file, flag);

	if (!pScene)
	{
#ifdef _DEBUG
		m_errorStr += importer.GetErrorString();
#endif
		return ANIME_NONE;
	}

	// アニメーションチェック
	if (!pScene->HasAnimations())
	{
#ifdef _DEBUG
		m_errorStr += "no animation.";
#endif
		return ANIME_NONE;
	}

	// アニメーションデータ確保
	aiAnimation* assimpAnime = pScene->mAnimations[0];
	m_animes.push_back(Animation());
	Animation& anime = m_animes.back();

	// アニメーション設定
	float animeFrame = static_cast<float>(assimpAnime->mTicksPerSecond);

	if (animeFrame <= 0.0f || assimpAnime->mDuration <= 0.0)
	{
		m_animes.pop_back();
		return ANIME_NONE;
	}

	anime.totalTime = static_cast<float>(assimpAnime->mDuration )/ animeFrame;
	anime.channels.resize(assimpAnime->mNumChannels);
	// channelIt は begin から取得した channelIt。後続処理を続けられるか判定するために使う。
	Channels::iterator channelIt = anime.channels.begin();

	// 条件 (channelIt != anime.channels.end()) を満たす間繰り返す。各回で channelIt->indexを更新する。insertを処理する。
	while (channelIt != anime.channels.end())
	{
		// 対応するチャンネル(ボーン)を探索
		uint32_t channelIdx = static_cast<uint32_t>(channelIt - anime.channels.begin());
		// assimpChannel は assimpChannelを保持し、処理結果として呼び出し元へ返す。
		aiNodeAnim* assimpChannel = assimpAnime->mChannels[channelIdx];
		// nodeIt は find_if から取得した nodeIt。後続処理を続けられるか判定するために使う。
		Model::Nodes::iterator nodeIt = std::find_if(m_nodes.begin(), m_nodes.end(),
			[assimpChannel](Node& node) {
				return node.name == assimpChannel->mNodeName.data;
			});
		if (nodeIt == m_nodes.end())
		{
			channelIt->index = INDEX_NONE;
			++ channelIt;
			continue;
		}

		// 各キーの値を設定
		channelIt->index = static_cast<NodeIndex>(nodeIt - m_nodes.begin());
		Timeline& timeline = channelIt->timeline;

		// 一度XMVECTOR型で格納
		using XMVectorKey = std::pair<float, DirectX::XMVECTOR>;
		using XMVectorKeys = std::map<float, DirectX::XMVECTOR>;
		// keys は keysを保持し、条件を満たすか判定するために使う。
		XMVectorKeys keys[3];

		// 位置
		for (UINT i = 0; i < assimpChannel->mNumPositionKeys; ++i)
		{
			aiVectorKey& key = assimpChannel->mPositionKeys[i];
			keys[0].insert(XMVectorKey(static_cast<float>(key.mTime) / animeFrame,
					DirectX::XMVectorSet(key.mValue.x, key.mValue.y, key.mValue.z, 0.0f)
			));
		}

		// 回転
		for (UINT i = 0; i < assimpChannel->mNumRotationKeys; ++i)
		{
			aiQuatKey& key = assimpChannel->mRotationKeys[i];
			keys[1].insert(XMVectorKey(static_cast<float>(key.mTime) / animeFrame,
				DirectX::XMVectorSet(key.mValue.x, key.mValue.y, key.mValue.z, key.mValue.w)));
		}

		// 拡縮
		for (UINT i = 0; i < assimpChannel->mNumScalingKeys; ++i)
		{
			aiVectorKey& key = assimpChannel->mScalingKeys[i];
			keys[2].insert(XMVectorKey(static_cast<float>(key.mTime) / animeFrame,
				DirectX::XMVectorSet(key.mValue.x, key.mValue.y, key.mValue.z, 0.0f)));
		}

		// 条件 (keys[0].empty() || keys[1].empty() || keys[2].empty()) を確認する。
		if (keys[0].empty() || keys[1].empty() || keys[2].empty())
		{
			++channelIt;
			continue;
		}

		// 各タイムラインの先頭の参照を設定
		XMVectorKeys::iterator it[] = {keys[0].begin(), keys[1].begin(), keys[2].begin()};

		// iが3未満の範囲を順に処理する。
		for (int i = 0; i < 3; ++i)
		{
			// キーが一つしかない場合は、参照終了
			if (keys[i].size() == 1)
				++ it[i];
		}

		// 各要素ごとのタイムラインではなく、すべての変換を含めたタイムラインの作成
		while (timeline.empty() || it[0] != keys[0].end() || it[1] != keys[1].end() || it[2] != keys[2].end())
		{
			// 現状の参照位置で一番小さい時間を取得
			float time = timeline.empty() ? 0.0f : anime.totalTime;

			// iが3未満の範囲を順に処理する。各回で 時間を更新する。
			// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
			for (int i = 0; i < 3; ++i)
			{
				if (!timeline.empty() && it[i] != keys[i].end())
				{
					time = std::min(it[i]->first, time);
				}
			}

			// 時間に基づいて補間値を計算
			DirectX::XMVECTOR result[3];

			// iが3未満の範囲を順に処理する。各回で result[i]を更新する。it[i]を更新する。
			// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
			for (int i = 0; i < 3; ++i)
			{
				// 先頭のキーより小さい時間であれば、先頭の値を設定
				if (time <= keys[i].begin()->first)
				{
					result[i] = keys[i].begin()->second;

					if (it[i] != keys[i].end() && it[i]->first <= time) ++it[i];
				}
				// 最終キーより大きい時間であれば、最終の値を設定
				else if (keys[i].rbegin()->first <= time)
				{
					result[i] = keys[i].rbegin()->second;
					it[i] = keys[i].end();
				}
				// キー同士に挟まれた時間であれば、補間値を計算
				else
				{
					// 参照している時間と同じであれば、次の参照へキーを進める
					if (it[i]->first <= time)
					{
						++it[i];
					}

					// 補間値の計算
					XMVectorKeys::iterator prev = it[i];
					--prev;
					// rate は rateを保持し、XMQuaternionSlerp に渡すときに使う。
					float rate = (time - prev->first) / (it[i]->first - prev->first);
					result[i] = i == 1
						? DirectX::XMQuaternionSlerp(prev->second, it[i]->second, rate)
						: DirectX::XMVectorLerp(prev->second, it[i]->second, rate);
				}
			}

			// 指定時間に基づいたキーを追加
			Transform transform;
			DirectX::XMStoreFloat3(&transform.translate, result[0]);
			DirectX::XMStoreFloat4(&transform.quaternion, result[1]);
			DirectX::XMStoreFloat3(&transform.scale, result[2]);
			timeline.insert(Key(time, transform));
		}

		++ channelIt;
	}

	// アニメ番号を返す
	return static_cast<AnimeNo>(m_animes.size() - 1);
}

/*
* @brief アニメーションの更新処理
* @param[in] tick アニメーション経過時間
*/
void Model::Step(float tick)
{
	// アニメーションの再生確認
	if (m_playNo == ANIME_NONE) { return; }

	//--- アニメーション行列の更新
	// パラメトリック
	if (m_playNo == PARAMETRIC_ANIME || m_blendNo == PARAMETRIC_ANIME)
	{
		CalcAnime(PARAMETRIC0, m_parametric[0]);
		CalcAnime(PARAMETRIC1, m_parametric[1]);
	}

	// メインアニメ
	if (m_playNo != ANIME_NONE && m_playNo != PARAMETRIC_ANIME)
	{
		CalcAnime(MAIN, m_playNo);
	}

	// ブレンドアニメ
	if (m_blendNo != ANIME_NONE && m_blendNo != PARAMETRIC_ANIME)
	{
		CalcAnime(BLEND, m_blendNo);
	}

	// アニメーション行列に基づいて骨行列を更新
	CalcBones(0, DirectX::XMMatrixScaling(m_loadScale, m_loadScale, m_loadScale));

	//--- アニメーションの時間更新
	// メインアニメ
	UpdateAnime(m_playNo, tick);

	// ブレンドアニメ
	if (m_blendNo != ANIME_NONE)
	{
		UpdateAnime(m_blendNo, tick);
		m_blendTime += tick;

		if (m_blendTime <= m_blendTime)
		{
			// ブレンドアニメの自動終了
			m_blendTime = 0.0f;
			m_blendTotalTime = 0.0f;
			m_playNo = m_blendNo;
			m_blendNo = ANIME_NONE;
		}
	}

	// パラメトリック
	if (m_playNo == PARAMETRIC_ANIME || m_blendNo == PARAMETRIC_ANIME)
	{
		UpdateAnime(m_parametric[0], tick);
		UpdateAnime(m_parametric[1], tick);
	}
}

/*
* @brief アニメーション再生
* @param[in] no 再生するアニメーション番号
* @param[in] loop ループ再生フラグ
* @param[in] speed 再生速度
*/
void Model::Play(AnimeNo no, bool loop, float speed)
{
	// 再生チェック
	if (!AnimeNoCheck(no)) { return; }
	if (m_playNo == no) { return; }

	// 合成アニメーションかチェック
	if (no != PARAMETRIC_ANIME)
	{
		// 通常の初期化
		InitAnime(no);
		m_animes[no].isLoop = loop;
		m_animes[no].speed = speed;
	}
	else
	{
		// 合成アニメーションの元になっているアニメーションを初期化
		InitAnime(m_parametric[0]);
		InitAnime(m_parametric[1]);
		m_animes[m_parametric[0]].isLoop = loop;
		m_animes[m_parametric[1]].isLoop = loop;
		SetParametricBlend(0.0f);
	}

	// 再生アニメーションの設定
	m_playNo = no;
}

/*
* @brief ブレンド再生
* @param[in] no アニメーション番号
* @param[in] blendTime ブレンドに掛ける時間
* @param[in] loop ループフラグ
* @param[in] speed 再生速度
*/
void Model::PlayBlend(AnimeNo no, float blendTime, bool loop, float speed)
{
	// 再生チェック
	if (!AnimeNoCheck(no)) { return; }

	// 合成アニメーションかチェック
	if (no != PARAMETRIC_ANIME)
	{
		InitAnime(no);
		m_animes[no].isLoop = loop;
		m_animes[no].speed = speed;
	}
	else
	{
		// 合成アニメーションの元になっているアニメーションを初期化
		InitAnime(m_parametric[0]);
		InitAnime(m_parametric[1]);
		m_animes[m_parametric[0]].isLoop = loop;
		m_animes[m_parametric[1]].isLoop = loop;
		SetParametricBlend(0.0f);
	}

	// ブレンドの設定
	m_blendTime = 0.0f;
	m_blendTotalTime = blendTime;
	m_blendNo = no;
}

/*
* @brief 合成元アニメーションの設定
* @param[in] no1 合成元アニメ1
* @param[in] no2 合成元アニメ2
*/
void Model::SetParametric(AnimeNo no1, AnimeNo no2)
{
	// アニメーションチェック
	if (!AnimeNoCheck(no1)) { return; }
	if (!AnimeNoCheck(no2)) { return; }

	// 合成設定
	m_parametric[0] = no1;
	m_parametric[1] = no2;
	SetParametricBlend(0.0f);
}

/*
* @brief アニメーションの合成割合設定
* @param[in] blendRate 合成割合
*/
void Model::SetParametricBlend(float blendRate)
{
	// 合成元アニメが設定されているか確認
	if (m_parametric[0] == ANIME_NONE || m_parametric[1] == ANIME_NONE) return;

	// 合成割合設定
	m_parametricBlend = blendRate;

	// 割合に基づいてアニメーションの再生速度を設定
	Animation& anime1 = m_animes[m_parametric[0]];
	Animation& anime2 = m_animes[m_parametric[1]];
	// blendTotalTime は blend Total 時間を保持し、関連する処理で状態や値を参照するために使う。
	float blendTotalTime = anime1.totalTime * (1.0f - m_parametricBlend) + anime2.totalTime * m_parametricBlend;
	anime1.speed = anime1.totalTime / blendTotalTime;
	anime2.speed = anime2.totalTime / blendTotalTime;
}

/*
* @brief アニメーションの再生時間を変更
* @param[in] no 変更するアニメ
* @param[in] time 新しい再生時間
*/
void Model::SetAnimationTime(AnimeNo no, float time)
{
	// アニメーションチェック
	if (!AnimeNoCheck(no)) { return; }

	// 再生時間変更
	Animation& anime = m_animes[no];
	anime.nowTime = (std::max)(0.0f, (std::min)(time, anime.totalTime));
}

/*
* @brief 再生フラグの取得
* @param[in] no 調べるアニメ番号
* @return 現在再生中ならtrue
*/
bool Model::IsPlay(AnimeNo no)
{
	// アニメーションチェック
	if (!AnimeNoCheck(no)) { return false; }

	// パラメトリックは合成元のアニメを基準に判断
	if (no == PARAMETRIC_ANIME) { no = m_parametric[0]; }

	// 再生時間の判定
	if (m_animes[no].totalTime < m_animes[no].nowTime) { return false; }

	// それぞれの再生番号に設定されているか確認
	if (m_playNo == no) { return true; }
	if (m_blendNo == no) { return true; }
	if (m_playNo == PARAMETRIC_ANIME || m_blendNo == PARAMETRIC_ANIME)
	{
		if (m_parametric[0] == no) { return true; }
		if (m_parametric[1] == no) { return true; }
	}

	// 再生中でない
	return false;
}

/*
* @brief 再生中の番号の取得
* @return アニメ番号
*/
Model::AnimeNo Model::GetPlayNo()
{
	return m_playNo;
}

/*
* @brief 再生中のブレンドアニメの取得
* @return アニメ番号
*/
Model::AnimeNo Model::GetBlendNo()
{
	return m_blendNo;
}


#ifdef _DEBUG

/*
* @brief エラーメッセージ取得
* @returnn エラーメッセージ
*/
std::string Model::GetError()
{
	return m_errorStr;
}

/*
* @brief ボーンデバッグ描画
*/
void Model::DrawBone()
{
	// 再帰処理
	std::function<void(int, DirectX::XMFLOAT3)> FuncDrawBone =
		[&FuncDrawBone, this](int idx, DirectX::XMFLOAT3 parent)
	{
		// 親ノードから現在位置まで描画
		DirectX::XMFLOAT3 pos;
		DirectX::XMStoreFloat3(&pos, DirectX::XMVector3TransformCoord(DirectX::XMVectorZero(), m_nodes[idx].mat));
		Geometory::AddLine(parent, pos, DirectX::XMFLOAT4(1.0f, 0.0f, 0.0f, 1.0f));

		// 子ノードの描画
		auto it = m_nodes[idx].children.begin();

		// 条件 (it != m_nodes[idx].children.end()) を満たす間繰り返す。各回で Func 描画 Boneを処理する。
		while (it != m_nodes[idx].children.end())
		{
			FuncDrawBone(*it, pos);
			++it;
		}
	};

	// 描画実行
	FuncDrawBone(0, DirectX::XMFLOAT3());
	Geometory::DrawLines();
}

#endif


// Bone_Nodesを生成する。
void Model::MakeBoneNodes(const void* ptr)
{
	// 再帰処理でAssimpのノード情報を読み取り
	std::function<NodeIndex(aiNode*, NodeIndex, DirectX::XMMATRIX mat)> FuncAssimpNodeConvert =
		[&FuncAssimpNodeConvert, this](aiNode* assimpNode, NodeIndex parent, DirectX::XMMATRIX mat)
	{
		// transform は GetMatrixFromAssimpMatrix から取得した transform。後続の計算や参照に使う。
		DirectX::XMMATRIX transform = GetMatrixFromAssimpMatrix(assimpNode->mTransformation);
		// name は 名前を保持し、条件を満たすか判定するために使う。
		std::string name = assimpNode->mName.data;

		if (name.find("$AssimpFbx") != std::string::npos && assimpNode->mNumChildren == 1)
		{
			mat = transform * mat;
			return FuncAssimpNodeConvert(assimpNode->mChildren[0], parent, mat);
		}
		else
		{
			// Assimpのノード情報をモデルクラスへ格納
			Node node;
			node.name = assimpNode->mName.data;
			node.parent = parent;
			node.children.resize(assimpNode->mNumChildren);
			node.mat = transform * mat;
			// scale は 倍率を保持し、XMMatrixDecompose に渡すときに使う。 rotation は rotationを保持し、XMMatrixDecompose に渡すときに使う。 translation は translationを保持し、XMMatrixDecompose に渡すときに使う。
			DirectX::XMVECTOR scale, rotation, translation;
			DirectX::XMMatrixDecompose(&scale, &rotation, &translation, node.mat);
			DirectX::XMStoreFloat3(&node.bindTransform.scale, scale);
			DirectX::XMStoreFloat4(&node.bindTransform.quaternion, rotation);
			DirectX::XMStoreFloat3(&node.bindTransform.translate, translation);

			// ノードリストに追加
			m_nodes.push_back(node);
			// nodeIndex は node インデックスを保持し、配列や一覧の参照位置を指定する。
			NodeIndex nodeIndex = static_cast<NodeIndex>(m_nodes.size() - 1);

			// 子要素も同様に変換
			for (UINT i = 0; i < assimpNode->mNumChildren; ++i)
			{
				m_nodes[nodeIndex].children[i] = FuncAssimpNodeConvert(
					assimpNode->mChildren[i], nodeIndex, DirectX::XMMatrixIdentity());
			}

			return nodeIndex;
		}
	};

	// ノード作成
	m_nodes.clear();
	FuncAssimpNodeConvert(reinterpret_cast<const aiScene*>(ptr)->mRootNode, INDEX_NONE, DirectX::XMMatrixIdentity());

	// アニメーション計算領域に、ノード数分の初期データを作成
	Transform init = {
		DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f),
		DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f),
		DirectX::XMFLOAT3(1.0f, 1.0f, 1.0f)
	};

	// iがMAX_TRANSFORM未満の範囲を順に処理する。各回で resizeを処理する。m_nodeTransform[i][node]を更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (int i = 0; i < MAX_TRANSFORM; ++i)
	{
		m_nodeTransform[i].resize(m_nodes.size(), init);

		// m_nodesの要素数分を順に処理する。各回で m_nodeTransform[i][node]を更新する。
		// node は nodeを現在の反復位置として保持し、その回で処理する要素の指定に使う。
		for (std::size_t node = 0; node < m_nodes.size(); ++node)
			m_nodeTransform[i][node] = m_nodes[node].bindTransform;
	}
}

// Weightを生成する。
void Model::MakeWeight(const void* ptr, int meshIdx)
{
	// pScene は p シーンを保持し、条件を満たすか判定するために使う。
	const aiScene* pScene = reinterpret_cast<const aiScene*>(ptr);

	// メッシュに対応するボーンがあるか
	aiMesh* assimpMesh = pScene->mMeshes[meshIdx];
	Mesh& mesh = m_meshes[meshIdx];

	if (assimpMesh->HasBones())
	{
		// メッシュ内の頂点領域作成
		struct WeightPair
		{
			unsigned int idx;
			/// weight は weightを保持し、配列や一覧の参照位置を指定する。
			float weight;
		};
		// weights は weightsを保持し、条件を満たすか判定するために使う。
		std::vector<std::vector<WeightPair>> weights;
		weights.resize(mesh.vertices.size());


		// メッシュに割り当てられているボーン領域確保
		mesh.bones.resize(assimpMesh->mNumBones);

		// 継続条件 boneIt != mesh.bones.end() を満たす間繰り返す。各回で boneIt->indexを更新する。boneIt->invOffsetを更新する。
		// boneIt は boneItを現在の反復位置として保持し、その回で処理する要素の指定に使う。
		for (auto boneIt = mesh.bones.begin(); boneIt != mesh.bones.end(); ++boneIt)
		{
			// boneIdx は boneIdxを保持し、配列や一覧の参照位置を指定する。
			UINT boneIdx = static_cast<UINT>(boneIt - mesh.bones.begin());
			// assimpBone は assimpBoneを保持し、GetMatrixFromAssimpMatrix に渡すときに使う。
			aiBone* assimpBone = assimpMesh->mBones[boneIdx];
			// 構築済みのボーンノードから該当ノードを取得
			std::string boneName = assimpBone->mName.data;
			// nodeIt は find_if から取得した nodeIt。後続処理を続けられるか判定するために使う。
			auto nodeIt = std::find_if(m_nodes.begin(), m_nodes.end(),
				[boneName](const Node& val) {
				return val.name == boneName;
			});

			// メッシュに割り当てられているボーンが、ノードに存在しない
			if (nodeIt == m_nodes.end())
			{
				boneIt->index = INDEX_NONE;
				continue;
			}

			// メッシュのボーンとノードの紐づけ
			boneIt->index = static_cast<NodeIndex>(nodeIt - m_nodes.begin());
			boneIt->invOffset = GetMatrixFromAssimpMatrix(assimpBone->mOffsetMatrix);
			boneIt->invOffset.r[3].m128_f32[0] *= m_loadScale;
			boneIt->invOffset.r[3].m128_f32[1] *= m_loadScale;
			boneIt->invOffset.r[3].m128_f32[2] *= m_loadScale;
			boneIt->invOffset =
				DirectX::XMMatrixScaling(m_loadFlip == ZFlipUseAnime ? -1.0f : 1.0f, 1.0f, 1.0f) *
				boneIt->invOffset * 
				DirectX::XMMatrixScaling(1.f / m_loadScale, 1.f / m_loadScale, 1.f / m_loadScale);

			// ウェイトの設定
			UINT weightNum = assimpBone->mNumWeights;

			// iがweightNum未満の範囲を順に処理する。各回で push_backを処理する。
			for (UINT i = 0; i < weightNum; ++i)
			{
				// weight は weightを保持し、配列や一覧の参照位置を指定する。
				aiVertexWeight weight = assimpBone->mWeights[i];
				weights[weight.mVertexId].push_back({boneIdx, weight.mWeight});
			}
		}

		// 取得してきた頂点ウェイトを設定
		for (int i = 0; i < weights.size(); ++i)
		{
			if (weights[i].size() >= 4)
			{
				std::sort(weights[i].begin(), weights[i].end(), [](WeightPair& a, WeightPair& b) {
					return a.weight > b.weight;
				});
				// ウェイト数4に合わせて正規化
				float total = 0.0f;

				// jが4未満の範囲を順に処理する。各回で totalを更新する。
				// j は jを現在の反復位置として保持し、その回で処理する要素の指定に使う。
				for (int j = 0; j < 4; ++j)
					total += weights[i][j].weight;
				// jが4未満の範囲を順に処理する。各回で weights[i][j].weightを更新する。
				// j は jを現在の反復位置として保持し、その回で処理する要素の指定に使う。
				for (int j = 0; j < 4; ++j)
					weights[i][j].weight /= total;
			}

			// 継続条件 j < weights[i].size() && j < 4 を満たす間繰り返す。各回で mesh.vertices[i].index[j]を更新する。mesh.vertices[i].weight[j]を更新する。
			// j は jを現在の反復位置として保持し、その回で処理する要素の指定に使う。
			for (int j = 0; j < weights[i].size() && j < 4; ++j)
			{
				mesh.vertices[i].index[j] = weights[i][j].idx;
				mesh.vertices[i].weight[j] = weights[i][j].weight;
			}
		}
	}
	else
	{
		// メッシュの親ノードをトランスフォーム元として計算
		std::string nodeName = assimpMesh->mName.data;
		// nodeIt は find_if から取得した nodeIt。後続処理を続けられるか判定するために使う。
		auto nodeIt = std::find_if(m_nodes.begin(), m_nodes.end(),
			[nodeName](const Node& val) {
				return val.name == nodeName;
			});
		if (nodeIt == m_nodes.end())
		{
			return;	// ボーンデータなし
		}

		// メッシュでない親ノードを再帰探索
		std::function<int(int)> FuncFindNode =
			[&FuncFindNode, this, pScene](NodeIndex parent)
		{
			// name は 名前を保持し、条件を満たすか判定するために使う。
			std::string name = m_nodes[parent].name;

			// iがpScene->mNumMeshes未満の範囲を順に処理する。
			for (UINT i = 0; i < pScene->mNumMeshes; ++i)
			{
				if (name == pScene->mMeshes[i]->mName.data)
				{
					return FuncFindNode(m_nodes[parent].parent);
				}
			}

			return parent;
		};

		// boneを用意する。
		// bone は boneを保持し、配列や一覧の参照位置を指定する。
		Bone bone;
		bone.index = FuncFindNode(nodeIt->parent);
		bone.invOffset = DirectX::XMMatrixInverse(nullptr, m_nodes[bone.index].mat);

		// 継続条件 vtxIt != mesh.vertices.end() を満たす間繰り返す。各回で vtxIt->weight[0]を更新する。
		// vtxIt は vtxItを現在の反復位置として保持し、その回で処理する要素の指定に使う。
		for (auto vtxIt = mesh.vertices.begin(); vtxIt != mesh.vertices.end(); ++vtxIt)
		{
			vtxIt->weight[0] = 1.0f;
		}

		// resizeを処理する。
		mesh.bones.resize(1);
		mesh.bones[0] = bone;
	}
}



// AnimeNoCheck の条件を判定して結果を返す。
bool Model::AnimeNoCheck(AnimeNo no)
{
	// パラメトリックアニメーション確認
	if (no == PARAMETRIC_ANIME)
	{
		// パラメトリックのアニメーションが両方正しく設定されているか
		return
			m_parametric[0] != ANIME_NONE &&
			m_parametric[1] != ANIME_NONE;
	}
	else
	{
		// 問題ないアニメーション番号かどうか
		return 0 <= no && no < m_animes.size();
	}
}
// Animeを初期化する。
void Model::InitAnime(AnimeNo no)
{
	// アニメの設定なし、パラメトリックで設定されているなら初期化しない
	if (no == ANIME_NONE || no == PARAMETRIC_ANIME) { return; }

	// & animeを用意する。
	Animation& anime = m_animes[no];
	anime.nowTime = 0.0f;
	anime.speed = 1.0f;
	anime.isLoop = false;
}
// Animeを算出する。
void Model::CalcAnime(AnimeTransform kind, AnimeNo no)
{
	Animation& anime = m_animes[no];
	// channelIt は channelItを保持し、配列や一覧の参照位置を指定する。
	Channels::iterator channelIt = anime.channels.begin();

	// 条件 (channelIt != anime.channels.end()) を満たす間繰り返す。各回で 変換を更新する。開始 Itを更新する。
	while (channelIt != anime.channels.end())
	{
		// 一致するボーンがなければスキップ
		Timeline& timeline = channelIt->timeline;

		if (channelIt->index == INDEX_NONE || timeline.empty())
		{
			++channelIt;
			continue;
		}

		//--- 該当ノードの姿勢をアニメーションで更新
		Transform& transform = m_nodeTransform[kind][channelIt->index];

		if (timeline.size() <= 1)
		{
			// キーが一つしかないので値をそのまま使用
			transform = timeline.begin()->second;
		}
		else
		{
			// startIt は begin から取得した 開始 It。後続処理を続けられるか判定するために使う。
			Timeline::iterator startIt = timeline.begin();

			if (anime.nowTime <= startIt->first)
			{
				// 先頭キーよりも前の時間なら、先頭の値を使用
				transform = startIt->second;
			}
			else if (timeline.rbegin()->first <= anime.nowTime)
			{
				// 最終キーよりも後の時間なら、最後の値を使用
				transform = timeline.rbegin()->second;
			}
			else
			{
				// 指定された時間を挟む2つのキーから、補間された値を計算
				Timeline::iterator nextIt = timeline.upper_bound(anime.nowTime);
				startIt = nextIt;
				--startIt;
				// rate は rateを保持し、LerpTransform に渡すときに使う。
				float rate = (anime.nowTime - startIt->first) / (nextIt->first - startIt->first);
				LerpTransform(&transform, startIt->second, nextIt->second, rate);
			}
		}

		++channelIt;
	}
}
// Animeの状態を進める。
void Model::UpdateAnime(AnimeNo no, float tick)
{
	if (no == PARAMETRIC_ANIME) { return; }

	// & animeを用意する。
	Animation& anime = m_animes[no];
	anime.nowTime += anime.speed * tick;

	if (anime.isLoop)
	{
		// 条件 (anime.nowTime >= anime.totalTime) を満たす間繰り返す。各回で anime.nowTimeを更新する。
		while (anime.nowTime >= anime.totalTime)
		{
			anime.nowTime -= anime.totalTime;
		}
	}
}
// Bonesを算出する。
void Model::CalcBones(NodeIndex index, const DirectX::XMMATRIX parent)
{
	//--- アニメーションごとのパラメータを合成
	Transform transform;

	// パラメトリック
	if (m_playNo == PARAMETRIC_ANIME || m_blendNo == PARAMETRIC_ANIME)
	{
		LerpTransform(&transform, m_nodeTransform[PARAMETRIC0][index], m_nodeTransform[PARAMETRIC1][index], m_parametricBlend);

		if (m_playNo == PARAMETRIC_ANIME)
		{
			m_nodeTransform[MAIN][index] = transform;
		}

		if (m_blendNo == PARAMETRIC_ANIME)
		{
			m_nodeTransform[BLEND][index] = transform;
		}
	}

	// ブレンドアニメ
	if (m_blendNo != ANIME_NONE)
	{
		LerpTransform(&transform, m_nodeTransform[MAIN][index], m_nodeTransform[BLEND][index], m_blendTime / m_blendTotalTime);
	}
	else
	{
		// メインアニメのみ
		transform = m_nodeTransform[MAIN][index];
	}

	// 該当ノードの姿勢行列を計算
	Node& node = m_nodes[index];
	// T は XMMatrixTranslationFromVector から取得した T。後続の計算や参照に使う。
	DirectX::XMMATRIX T = DirectX::XMMatrixTranslationFromVector(DirectX::XMLoadFloat3(&transform.translate));
	// R は XMMatrixRotationQuaternion から取得した R。後続の計算や参照に使う。
	DirectX::XMMATRIX R = DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&transform.quaternion));
	// S は XMMatrixScalingFromVector から取得した S。後続の計算や参照に使う。
	DirectX::XMMATRIX S = DirectX::XMMatrixScalingFromVector(DirectX::XMLoadFloat3(&transform.scale));
	node.mat = (S * R * T) * parent;

	// 子要素の姿勢を更新
	Children::iterator it = node.children.begin();

	// 条件 (it != node.children.end()) を満たす間繰り返す。各回で Bonesを算出する。
	while (it != node.children.end())
	{
		CalcBones(*it, node.mat);
		++it;
	}
}

// vec[i][0]を更新する。XMStoreFloat3を処理する。
void Model::LerpTransform(Transform* pOut, const Transform& a, const Transform& b, float rate)
{
	// vec は vecを保持し、XMQuaternionSlerp に渡すときに使う。
	DirectX::XMVECTOR vec[][2] = {
		{ DirectX::XMLoadFloat3(&a.translate),	DirectX::XMLoadFloat3(&b.translate) },
		{ DirectX::XMLoadFloat4(&a.quaternion),	DirectX::XMLoadFloat4(&b.quaternion) },
		{ DirectX::XMLoadFloat3(&a.scale),		DirectX::XMLoadFloat3(&b.scale) },
	};

	// iが3未満の範囲を順に処理する。各回で vec[i][0]を更新する。
	// i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (int i = 0; i < 3; ++i)
	{
		vec[i][0] = i == 1 ? DirectX::XMQuaternionSlerp(vec[i][0], vec[i][1], rate)
			: DirectX::XMVectorLerp(vec[i][0], vec[i][1], rate);
	}

	DirectX::XMStoreFloat3(&pOut->translate, vec[0][0]);
	DirectX::XMStoreFloat4(&pOut->quaternion, vec[1][0]);
	DirectX::XMStoreFloat3(&pOut->scale, vec[2][0]);
}

