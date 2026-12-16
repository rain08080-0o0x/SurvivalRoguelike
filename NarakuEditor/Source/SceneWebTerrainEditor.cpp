#include "SceneWebTerrainEditor.h"
#include "SceneManager.h"
#include "Model.h"
#include "Texture.h"
#include "imgui.h"
#include <DirectXMath.h>
#include <d3dcompiler.h>
#include <commdlg.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <vector>

#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "comdlg32.lib")

namespace
{
    namespace Fs = std::filesystem;
    using Microsoft::WRL::ComPtr;
    using DirectX::XMFLOAT3;
    struct Vertex { /* point は 地点を保持し、条件を満たすか判定するために使う。 */ XMFLOAT3 point; /* color は 色を保持し、AddCircleFilled に渡すときに使う。 building は buildingを保持し、条件を満たすか判定するために使う。 solid は solidを保持し、条件を満たすか判定するために使う。 */ float color, building, solid; };
    struct Building { /* id は IDを保持し、処理結果として呼び出し元へ返す。 source は 元を保持し、関連する処理で状態や値を参照するために使う。 */ std::string id, source; /* point は 地点を保持し、条件を満たすか判定するために使う。 */ XMFLOAT3 point; /* angle は 角度を保持し、条件を満たすか判定するために使う。 */ float angle; };
    struct Anchor { /* index は インデックスを保持し、処理結果として呼び出し元へ返す。 */ int index; /* layer は レイヤーを保持し、配列や一覧の参照位置を指定する。 */ std::string layer; /* point は 地点を保持し、条件を満たすか判定するために使う。 */ XMFLOAT3 point; };
    struct ObjectAsset { /* id は IDを保持し、処理結果として呼び出し元へ返す。 kind は kindを保持し、処理結果として呼び出し元へ返す。 label は labelを保持し、条件を満たすか判定するために使う。 */ std::string id, kind, label; };
    struct PlacedObject { /* id は IDを保持し、処理結果として呼び出し元へ返す。 asset は assetを保持し、処理結果として呼び出し元へ返す。 */ std::string id, asset; /* layer は レイヤーを保持し、配列や一覧の参照位置を指定する。 */ int layer; /* point は 地点を保持し、条件を満たすか判定するために使う。 */ XMFLOAT3 point; /* turn は turnを保持し、条件を満たすか判定するために使う。 */ int turn; };
    // TerrainScale は 地形 倍率を保持し、関連する処理で状態や値を参照するために使う。
    constexpr float TerrainScale = 0.075f;

    struct ObjectVertex
    {
        XMFLOAT3 point;
        DirectX::XMFLOAT2 uv;
    };

    struct ObjectMesh
    {
        ComPtr<ID3D11Buffer> vertices;
        ComPtr<ID3D11ShaderResourceView> texture;
        DirectX::XMFLOAT4 color{1, 1, 1, 1};
        UINT count = 0;
    };

    struct ObjectVisual
    {
        std::vector<ObjectMesh> meshes;
        XMFLOAT3 anchor{};
        XMFLOAT3 scale{1, 1, 1};
        bool billboard = false;
    };

    // Quoteを処理する。
    std::wstring Quote(std::wstring value)
    {
        // All paths supplied by the editor are files or generated directory names.
        return L"\"" + value + L"\"";
    }

    // picker.lStructSizeを更新する。picker.hwndOwnerを更新する。
    Fs::path PickJson(bool save)
    {
        // name は 名前を保持し、処理結果として呼び出し元へ返す。
        wchar_t name[4096] = {};
        // picker は pickerを保持し、条件を満たすか判定するために使う。
        OPENFILENAMEW picker = {};
        picker.lStructSize = sizeof(picker);
        picker.hwndOwner = GetActiveWindow();
        picker.lpstrFile = name;
        picker.nMaxFile = _countof(name);
        picker.lpstrFilter = L"編集プロジェクト (*.json)\0*.json\0\0";
        picker.lpstrDefExt = L"json";
        picker.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);

        if (save ? GetSaveFileNameW(&picker) : GetOpenFileNameW(&picker)) return name;
        return {};
    }

    // Dotを処理する。
    float Dot(XMFLOAT3 a, XMFLOAT3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
    // Subtractを処理する。
    XMFLOAT3 Subtract(XMFLOAT3 a, XMFLOAT3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
    // Json 地点を処理する。
    void JsonPoint(std::ostream& stream, XMFLOAT3 p) { stream << '[' << p.x << ',' << p.y << ',' << p.z << ']'; }
}

struct SceneWebTerrainEditor::Impl
{
    enum Tool { View, Raise, Lower, Flatten, Road, Town, Checkpoint, Objects };
    enum Job { None, Open, Layer, Edit, RoadEdit, Undo, Export };
    /// tool は toolを保持し、条件を満たすか判定するために使う。
    Tool tool = View;
    /// job は jobを保持し、条件を満たすか判定するために使う。
    Job job = None;
    /// process は processを保持し、条件を満たすか判定するために使う。
    HANDLE process = nullptr;
    /// workspace は workspaceを保持し、条件を満たすか判定するために使う。 script は scriptを保持し、条件を満たすか判定するために使う。 exportPath は export パスを保持し、Quote に渡すときに使う。
    Fs::path workspace, script, exportPath;
    /// project は projectを保持し、条件を満たすか判定するために使う。 status は statusを保持し、条件を満たすか判定するために使う。
    std::string project, status = u8"地形を読み込み中…";
    /// history は historyを保持し、条件を満たすか判定するために使う。
    std::vector<std::string> history;
    /// vertices は 頂点一覧を保持し、条件を満たすか判定するために使う。
    std::vector<Vertex> vertices;
    /// buildings は buildingsを保持し、条件を満たすか判定するために使う。
    std::vector<Building> buildings;
    /// anchors は anchorsを保持し、条件を満たすか判定するために使う。
    std::vector<Anchor> anchors;
    /// objectAssets は オブジェクト Assetsを保持し、処理結果として呼び出し元へ返す。
    std::vector<ObjectAsset> objectAssets;
    /// placedObjects は placedObjectsを保持し、処理結果として呼び出し元へ返す。
    std::vector<PlacedObject> placedObjects;
    // 編集処理が完了するまでは、クリックした配置だけを一時的に描画する。
    std::optional<PlacedObject> pendingObject;
    std::map<std::string, ObjectVisual> objectVisuals;
    struct PlacementHit
    {
        float x, y, yaw, pitch, span;
        XMFLOAT3 center;
        bool perspective;
        std::optional<XMFLOAT3> point;
    };
    std::optional<PlacementHit> placementHit;
    /// activeAsset は 有効 Assetを保持し、条件を満たすか判定するために使う。 activeObject は 有効 オブジェクトを保持し、処理結果として呼び出し元へ返す。
    std::string activeAsset, activeObject;
    /// assetFilter は assetFilterを保持し、処理結果として呼び出し元へ返す。
    ImGuiTextFilter assetFilter;
    /// objectTurn は オブジェクト Turnを保持し、Combo に渡すときに使う。
    int objectTurn=0;
    /// movingObject は moving オブジェクトのフラグ。条件分岐の切り替えに使う。
    bool movingObject=false;
    /// showAssets は showAssetsのフラグ。条件分岐の切り替えに使う。 focusAssets は focusAssetsのフラグ。条件分岐の切り替えに使う。
    bool showAssets=false, focusAssets=false;
    /// roadPoints は road 地点一覧を保持し、条件を満たすか判定するために使う。
    std::vector<XMFLOAT3> roadPoints;
    /// layer は レイヤーを保持し、配列や一覧の参照位置を指定する。 requestedLayer は requested レイヤーを保持し、to_wstring に渡すときに使う。 selection は selectionを保持し、配列や一覧の参照位置を指定する。 anchorIndex は anchor インデックスを保持し、一覧から対象を特定するために使う。 placement は placementを保持し、条件を満たすか判定するために使う。
    int layer = 0, requestedLayer = 0, selection = 0, anchorIndex = 0, placement = 0;
    /// dirty は dirtyのフラグ。条件分岐の切り替えに使う。
    bool dirty = false;
    /// brushRadius は brush 半径を保持し、SliderFloat に渡すときに使う。 strength は strengthを保持し、SliderFloat に渡すときに使う。 roadWidth は road 幅を保持し、SliderFloat に渡すときに使う。 grade は gradeを保持し、SliderFloat に渡すときに使う。 angle は 角度を保持し、条件を満たすか判定するために使う。
    float brushRadius=5, strength=1, roadWidth=2, grade=0, angle=0;
    /// yaw は 水平角を保持し、cosf に渡すときに使う。 pitch は 上下角を保持し、sinf に渡すときに使う。 span は spanを保持し、処理結果として呼び出し元へ返す。
    float yaw=0.55f, pitch=0.82f, span=1000;
    /// perspective は perspectiveのフラグ。条件分岐の切り替えに使う。 editClick は editClickのフラグ。条件分岐の切り替えに使う。
    bool perspective=true, editClick=false;
    /// cameraDrag は カメラ Dragを保持し、条件を満たすか判定するために使う。
    int cameraDrag=-1;
    /// pressPosition は press 位置を作業値として保持し、処理中に更新する。
    ImVec2 pressPosition={};
    /// center は 中心を保持し、Subtract に渡すときに使う。 right は rightを保持し、Dot に渡すときに使う。 up は upを保持し、Dot に渡すときに使う。 outward は outwardを保持し、Subtract に渡すときに使う。
    XMFLOAT3 center={}, right={}, up={}, outward={};
    /// width は 幅を保持し、条件を満たすか判定するために使う。 height は 高さを保持し、条件を満たすか判定するために使う。
    UINT width=0, height=0;
    /// drawContext は draw コンテキストを保持し、CreateDeferredContext に渡すときに使う。
    ComPtr<ID3D11DeviceContext> drawContext;
    /// vs は vsを保持し、CreateVertexShader に渡すときに使う。
    ComPtr<ID3D11VertexShader> vs;
    /// ps は psを保持し、CreatePixelShader に渡すときに使う。
    ComPtr<ID3D11PixelShader> ps;
    /// layout は レイアウトを保持し、CreateInputLayout に渡すときに使う。
    ComPtr<ID3D11InputLayout> layout;
    /// rasterizer は rasterizerを保持し、CreateRasterizerState に渡すときに使う。
    ComPtr<ID3D11RasterizerState> rasterizer;
    /// depthState は 深度 Stateを保持し、CreateDepthStencilState に渡すときに使う。
    ComPtr<ID3D11DepthStencilState> depthState;
    /// mesh は メッシュを保持し、条件を満たすか判定するために使う。 constants は constantsを保持し、CreateBuffer に渡すときに使う。
    ComPtr<ID3D11Buffer> mesh, constants;
    /// target は 対象を保持し、条件を満たすか判定するために使う。
    ComPtr<ID3D11RenderTargetView> target;
    /// image は imageを保持し、CreateShaderResourceView に渡すときに使う。
    ComPtr<ID3D11ShaderResourceView> image;
    /// depth は 深度を保持し、条件を満たすか判定するために使う。
    ComPtr<ID3D11DepthStencilView> depth;
    ComPtr<ID3D11VertexShader> objectVS;
    ComPtr<ID3D11PixelShader> objectPS;
    ComPtr<ID3D11InputLayout> objectLayout;
    ComPtr<ID3D11Buffer> objectConstants;
    ComPtr<ID3D11SamplerState> objectSampler;
    ComPtr<ID3D11BlendState> previewBlend;
    ComPtr<ID3D11DepthStencilState> previewDepth;

    // Module ファイル Name Wを取得する。scriptを更新する。
    Impl()
    {
        // executable は executableを保持し、GetModuleFileNameW に渡すときに使う。
        wchar_t executable[32768] = {};
        GetModuleFileNameW(nullptr, executable, _countof(executable));
        script = Fs::path(executable).parent_path() / L"WebTerrainTools" / L"native.mjs";
        // error は エラーを保持し、条件を満たすか判定するために使う。
        std::error_code error;
        workspace = Fs::temp_directory_path(error) / (L"NarakuTerrain-" +
            std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
        if (error || !Fs::create_directories(workspace,error))
        {
            status=u8"一時フォルダーを作成できません。";
            return;
        }

        if (!InitializeRenderer()) { status=u8"DirectXのプレビューを初期化できません。"; return; }
        Start(Open,L"-");
    }

    // Impl が破棄されるときに保持している状態を終了する。
    ~Impl()
    {
        if (process)
        {
            if (job != Export) TerminateProcess(process,1);
            CloseHandle(process);
        }
    }

    // Start の条件を判定して結果を返す。
    bool Start(Job kind, const Fs::path& input, const std::string& operation = {})
    {
        if (process) return false;
        if (!Fs::exists(script)) { status=u8"WebTerrainTools が見つかりません。Editorをビルドしてください。"; return false; }
        // log は ログを保持し、CreateFileW に渡すときに使う。
        const auto log = workspace / "node.log";

        if (!operation.empty())
        {
            // file は ファイルを保持し、条件を満たすか判定するために使う。
            std::ofstream file(workspace/"operation.json",std::ios::binary);

            if (!(file<<operation)) { status=u8"編集内容を保存できません。"; return false; }
        }

        // command は commandを保持し、CreateProcessW に渡すときに使う。
        std::wstring command = L"node.exe " + Quote(script.wstring()) +
            (kind==Export ? L" export " : L" preview ") + Quote(workspace.wstring()) +
            L" " + Quote(input.wstring()) + L" " +
            (kind==Export ? Quote(exportPath.wstring()) : std::to_wstring(requestedLayer));
        if (!operation.empty()) command+=L" "+Quote((workspace/"operation.json").wstring());
        // inherit は inheritを保持し、CreateFileW に渡すときに使う。
        SECURITY_ATTRIBUTES inherit={sizeof(inherit),nullptr,TRUE};
        // logHandle は CreateFileW から取得した ログ Handle。後続処理を続けられるか判定するために使う。
        const HANDLE logHandle=CreateFileW(log.c_str(),GENERIC_WRITE,FILE_SHARE_READ,&inherit,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        // inputHandle は CreateFileW から取得した 入力 Handle。後続処理を続けられるか判定するために使う。
        const HANDLE inputHandle=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&inherit,OPEN_EXISTING,0,nullptr);

        if (logHandle==INVALID_HANDLE_VALUE || inputHandle==INVALID_HANDLE_VALUE)
        {
            if(logHandle!=INVALID_HANDLE_VALUE)CloseHandle(logHandle);
            if(inputHandle!=INVALID_HANDLE_VALUE)CloseHandle(inputHandle);
            status=u8"子プロセスのログを開けません。";
            return false;
        }

        // startup は startupを保持し、CreateProcessW に渡すときに使う。
        STARTUPINFOW startup={};
        startup.cb=sizeof(startup);
        startup.dwFlags=STARTF_USESTDHANDLES;
        startup.hStdInput=inputHandle;
        startup.hStdOutput=startup.hStdError=logHandle;
        // info は infoを保持し、CreateProcessW に渡すときに使う。
        PROCESS_INFORMATION info={};
        // started は CreateProcessW から取得した started。後続処理を続けられるか判定するために使う。
        const BOOL started=CreateProcessW(nullptr,&command[0],nullptr,nullptr,TRUE,CREATE_NO_WINDOW,
            nullptr,nullptr,&startup,&info);
        CloseHandle(inputHandle);
        CloseHandle(logHandle);

        if(!started) { status=u8"Node.jsを起動できません。node.exe のPATHを確認してください。"; return false; }
        CloseHandle(info.hThread);
        process=info.hProcess;
        job=kind;
        status=kind==Export?u8"ゲーム用データを書き出し中…":u8"プレビューを更新中…";
        return true;
    }

    // Projectを書き出す。
    Fs::path WriteProject(const std::string& value)
    {
        // file は ファイルを保持し、処理結果として呼び出し元へ返す。
        const auto file=workspace/"input.json";
        std::ofstream output(file,std::ios::binary);

        if(!(output<<value))return {};
        return file;
    }

    // 状態を更新する。開始を処理する。
    void Apply(const char* key, const std::string& edit)
    {
        // input は WriteProject から取得した 入力。後続処理を続けられるか判定するために使う。
        const auto input=WriteProject(project);

        if(input.empty()) { status=u8"編集データを一時保存できません。"; return; }
        Start(strcmp(key,"roads")==0?RoadEdit:Edit,input,std::string("{\"key\":\"")+key+"\",\"edit\":"+edit+"}");
    }

    // Exit_Code_Processを取得する。Handleを閉じる。
    void Poll()
    {
        if(!process || WaitForSingleObject(process,0)!=WAIT_OBJECT_0)return;
        // code は codeを保持し、条件を満たすか判定するために使う。
        DWORD code=1;
        GetExitCodeProcess(process,&code);
        CloseHandle(process);
        process=nullptr;
        pendingObject.reset();
        // completed は completedを保持し、条件を満たすか判定するために使う。
        const auto completed=job;
        job=None;

        if(code!=0)
        {
            // log は ログを保持し、assign に渡すときに使う。
            std::ifstream log(workspace/"node.log",std::ios::binary);
            status.assign(std::istreambuf_iterator<char>(log),{});

            if(status.empty())status=u8"地形処理に失敗しました。";
            requestedLayer=layer;
            return;
        }

        if(completed==Export)
        {
            status=u8"書き出し先: "+exportPath.u8string();
            return;
        }

        // binary は binaryを保持し、条件を満たすか判定するために使う。
        std::ifstream binary(workspace/"scene.bin",std::ios::binary|std::ios::ate);
        // byteSize は byte サイズを保持し、条件を満たすか判定するために使う。
        const auto byteSize=static_cast<std::streamoff>(binary.tellg());

        if(byteSize<=0 || byteSize>128*1024*1024 || byteSize%sizeof(Vertex))
        {
            status=u8"地形プレビューデータが不正です。";return;
        }

        // nextVertices は 次 頂点一覧を保持し、read に渡すときに使う。
        std::vector<Vertex> nextVertices(static_cast<size_t>(byteSize)/sizeof(Vertex));
        binary.seekg(0);

        if(!binary.read(reinterpret_cast<char*>(nextVertices.data()),byteSize))return;
        // metadata は metadataを保持し、条件を満たすか判定するために使う。
        std::ifstream metadata(workspace/"scene.txt");
        // count は 件数を保持し、条件を満たすか判定するために使う。
        size_t count;

        if(!(metadata>>count) || count>10000)return;
        std::vector<Building> nextBuildings(count);

        // nextBuildingsの要素数分を順に処理する。
        for(auto& b:nextBuildings)
            if(!(metadata>>b.id>>b.source>>b.point.x>>b.point.y>>b.point.z>>b.angle))return;
        if(!(metadata>>count) || count>100)return;
        std::vector<Anchor> nextAnchors(count);

        // nextAnchorsの要素数分を順に処理する。
        for(auto& a:nextAnchors)
            if(!(metadata>>a.index>>a.layer>>a.point.x>>a.point.y>>a.point.z))return;
        if(!(metadata>>count) || count>300)return;
        std::vector<ObjectAsset> nextAssets(count);

        // nextAssetsの要素数分を順に処理する。
        for(auto& asset:nextAssets)
            if(!(metadata>>asset.id>>asset.kind>>std::quoted(asset.label)))return;
        if(!(metadata>>count) || count>300)return;
        std::vector<PlacedObject> nextObjects(count);

        // nextObjectsの要素数分を順に処理する。
        for(auto& object:nextObjects)
            if(!(metadata>>object.id>>object.asset>>object.layer>>object.point.x>>object.point.y>>object.point.z>>object.turn))return;
        std::ifstream document(workspace/"next.json",std::ios::binary);
        // nextProject は 次 Projectを保持し、条件を満たすか判定するために使う。
        std::string nextProject((std::istreambuf_iterator<char>(document)),{});

        if(nextProject.empty())return;
        // buffer は バッファを保持し、条件を満たすか判定するために使う。
        D3D11_BUFFER_DESC buffer={};
        buffer.ByteWidth=static_cast<UINT>(byteSize);
        buffer.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        buffer.Usage=D3D11_USAGE_IMMUTABLE;
        // data は データを保持し、条件を満たすか判定するために使う。
        D3D11_SUBRESOURCE_DATA data={nextVertices.data()};
        // nextMesh は 次 メッシュを保持し、条件を満たすか判定するために使う。
        ComPtr<ID3D11Buffer> nextMesh;

        if(FAILED(GetDevice()->CreateBuffer(&buffer,&data,&nextMesh))) { status=u8"地形をGPUに読み込めません。"; return; }
        mesh=std::move(nextMesh);
        placementHit.reset();
        vertices=std::move(nextVertices);
        buildings=std::move(nextBuildings);
        anchors=std::move(nextAnchors);
        objectAssets=std::move(nextAssets);
        placedObjects=std::move(nextObjects);
        movingObject=false;

        if(!SelectedObject())activeObject.clear();
        if(completed==Open) { history.clear();dirty=false;selection=0;placement=0;activeObject.clear();roadPoints.clear(); }
        if(completed==Edit || completed==RoadEdit)
        {
            if(history.size()==40)history.erase(history.begin());
            history.push_back(project);
            dirty=true;

            if(completed==RoadEdit)roadPoints.clear();
        }

        if(completed==Undo) { history.pop_back();dirty=true;selection=0; }
        if(completed==Layer || completed==Open)
        {
            layer=requestedLayer;selection=0;placement=0;anchorIndex=0;roadPoints.clear();activeObject.clear();ResetCamera();
        }

        project=std::move(nextProject);

        if(std::none_of(anchors.begin(),anchors.end(),[&](const Anchor& a){return a.index==anchorIndex && AnchorVisible(a);}))
            // anchorsの要素数分を順に処理する。各回で アンカー インデックスを更新する。
            for(const auto& a:anchors)if(AnchorVisible(a)){anchorIndex=a.index;break;}
        status=std::to_string(vertices.size()/3)+u8" 三角形";
    }

    // カメラを初期状態に戻す。
    void ResetCamera()
    {
        static const XMFLOAT3 focus[]={{0,0,0},{-130,-376,-176},{90,-1173,250},{210,-3491,-245},{0,-5528,0}};
        center=focus[layer];span=layer==0?1000.f:720.f;yaw=.55f;pitch=.82f;
    }

    // カメラ 距離を処理する。
    float CameraDistance() const { return span*1.7320508f; }

    // Basisの状態を進める。
    void UpdateBasis()
    {
        right={cosf(yaw),0,-sinf(yaw)};
        up={-sinf(yaw)*sinf(pitch),cosf(pitch),-cosf(yaw)*sinf(pitch)};
        outward={sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch)};
    }

    // yawを更新する。pitchを更新する。
    void Aim(ImVec2 delta, bool fly)
    {
        // before は 変更前を保持し、Subtract に渡すときに使う。
        const auto before=outward;
        yaw-=delta.x*.008f;
        // limit は 上限を保持し、関連する処理で状態や値を参照するために使う。
        const float limit=1.55f;
        pitch=(std::max)(-limit,(std::min)(limit,pitch+(fly?-1.f:1.f)*delta.y*.008f));
        UpdateBasis();

        if(fly)
        {
            // offset は Subtract から取得した オフセット。後続の計算や参照に使う。
            const auto offset=Subtract(before,outward);
            // distance は CameraDistance から取得した 距離。後続の計算や参照に使う。
            const float distance=CameraDistance();
            center.x+=offset.x*distance;center.y+=offset.y*distance;center.z+=offset.z*distance;
        }
    }

    // Rendererを初期化する。
    bool InitializeRenderer()
    {
        // shader は シェーダーを保持し、D3DCompile に渡すときに使う。
        static const char shader[]=R"(
cbuffer Camera:register(b0) {float4 center;float4 right;float4 up;float4 outward;float4 extent;}
struct Input {float3 position:POSITION;float color:COLOR;float building:BLENDINDICES;};
struct Output {float4 clip:SV_POSITION;float3 world:TEXCOORD0;float3 rgb:COLOR;};
float4 Project(float3 world){
  float3 p=world-center.xyz;
  float z=dot(p,outward.xyz);
  if(extent.w>0){
    float depth=extent.w-z;
    return float4(dot(p,right.xyz)/extent.x,dot(p,up.xyz)/extent.y,
      (depth-.5)*24000/(23999.5*extent.w),depth/extent.w);
  }
  return float4(dot(p,right.xyz)/extent.x,dot(p,up.xyz)/extent.y,0.5-z/24000,1);
}
Output VS(Input v){
  Output o;
  o.clip=Project(v.position);
  o.world=v.position; o.rgb=fmod(floor(v.color/float3(65536,256,1)),256)/255;
  if(extent.z>0 && v.building==extent.z)o.rgb=lerp(o.rgb,float3(.4,.94,.88),.52);
  return o;
}
float4 PS(Output i):SV_TARGET {
  float3 n=normalize(cross(ddx(i.world),ddy(i.world)));
  return float4(i.rgb*(.68+.32*abs(dot(n,normalize(float3(.4,1,.5))))),1);
}
cbuffer Object:register(b1) {
  row_major float4x4 objectWorld;
  float4 objectColor;
  float4 objectOptions;
}
Texture2D objectTexture:register(t0);
SamplerState objectSampler:register(s0);
struct ObjectInput {float3 position:POSITION;float2 uv:TEXCOORD0;};
struct ObjectOutput {float4 clip:SV_POSITION;float3 world:TEXCOORD0;float2 uv:TEXCOORD1;};
ObjectOutput ObjectVS(ObjectInput v) {
  ObjectOutput o;
  o.world=mul(float4(v.position,1),objectWorld).xyz;
  o.clip=Project(o.world);
  o.uv=v.uv;
  return o;
}
float4 ObjectPS(ObjectOutput i):SV_TARGET {
  float4 color=objectOptions.x!=0 ? objectTexture.Sample(objectSampler,i.uv) : objectColor;
  clip(color.a-.2);
  float3 n=normalize(cross(ddx(i.world),ddy(i.world)));
  float light=objectOptions.y!=0 ? 1 : .68+.32*abs(dot(n,normalize(float3(.4,1,.5))));
  return float4(color.rgb*light,objectColor.a);
})";
        // device は GetDevice から取得した デバイス。処理結果として呼び出し元に返す。
        auto* device=GetDevice();
        // vertex は 頂点を保持し、D3DCompile に渡すときに使う。 pixel は pixelを保持し、D3DCompile に渡すときに使う。
        ComPtr<ID3DBlob> vertex,pixel,modelVertex,modelPixel;

        if(FAILED(D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"VS","vs_5_0",0,0,&vertex,nullptr)) ||
            FAILED(D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"PS","ps_5_0",0,0,&pixel,nullptr)) ||
            FAILED(device->CreateVertexShader(vertex->GetBufferPointer(),vertex->GetBufferSize(),nullptr,&vs)) ||
            FAILED(device->CreatePixelShader(pixel->GetBufferPointer(),pixel->GetBufferSize(),nullptr,&ps)) ||
            FAILED(D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"ObjectVS","vs_5_0",0,0,&modelVertex,nullptr)) ||
            FAILED(D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"ObjectPS","ps_5_0",0,0,&modelPixel,nullptr)) ||
            FAILED(device->CreateVertexShader(modelVertex->GetBufferPointer(),modelVertex->GetBufferSize(),nullptr,&objectVS)) ||
            FAILED(device->CreatePixelShader(modelPixel->GetBufferPointer(),modelPixel->GetBufferSize(),nullptr,&objectPS)) ||
            FAILED(device->CreateDeferredContext(0,&drawContext)))return false;
        // elements は elementsを保持し、CreateInputLayout に渡すときに使う。
        const D3D11_INPUT_ELEMENT_DESC elements[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"BLENDINDICES",0,DXGI_FORMAT_R32_FLOAT,0,16,D3D11_INPUT_PER_VERTEX_DATA,0}
        };
        // rast は rastを保持し、CreateRasterizerState に渡すときに使う。
        D3D11_RASTERIZER_DESC rast={};
        rast.FillMode=D3D11_FILL_SOLID;rast.CullMode=D3D11_CULL_NONE;rast.DepthClipEnable=TRUE;
        // ds は dsを保持し、CreateDepthStencilState に渡すときに使う。
        D3D11_DEPTH_STENCIL_DESC ds={};
        ds.DepthEnable=TRUE;ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;ds.DepthFunc=D3D11_COMPARISON_LESS;
        // buffer は バッファを保持し、CreateBuffer に渡すときに使う。
        D3D11_BUFFER_DESC buffer={};
        buffer.ByteWidth=80;buffer.Usage=D3D11_USAGE_DEFAULT;buffer.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        if (FAILED(device->CreateInputLayout(elements,_countof(elements),vertex->GetBufferPointer(),vertex->GetBufferSize(),&layout)) ||
            FAILED(device->CreateRasterizerState(&rast,&rasterizer)) ||
            FAILED(device->CreateDepthStencilState(&ds,&depthState)) ||
            FAILED(device->CreateBuffer(&buffer,nullptr,&constants))) return false;

        const D3D11_INPUT_ELEMENT_DESC objectElements[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0}
        };
        buffer.ByteWidth = sizeof(DirectX::XMFLOAT4X4) + 2 * sizeof(DirectX::XMFLOAT4);
        D3D11_SAMPLER_DESC sampler{};
        sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
        sampler.MaxLOD = D3D11_FLOAT32_MAX;
        sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;

        // 仮配置は地形の奥に隠れるが、地形や配置済みモデルの深度は変更しない。
        ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        D3D11_BLEND_DESC blend{};
        auto& color = blend.RenderTarget[0];
        color.BlendEnable = TRUE;
        color.SrcBlend = D3D11_BLEND_SRC_ALPHA;
        color.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        color.BlendOp = color.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        color.SrcBlendAlpha = D3D11_BLEND_ONE;
        color.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        color.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

        return SUCCEEDED(device->CreateInputLayout(objectElements, _countof(objectElements),
                modelVertex->GetBufferPointer(), modelVertex->GetBufferSize(), &objectLayout)) &&
            SUCCEEDED(device->CreateBuffer(&buffer, nullptr, &objectConstants)) &&
            SUCCEEDED(device->CreateSamplerState(&sampler, &objectSampler)) &&
            SUCCEEDED(device->CreateDepthStencilState(&ds, &previewDepth)) &&
            SUCCEEDED(device->CreateBlendState(&blend, &previewBlend));
    }

    ObjectMesh MakeObjectMesh(const std::vector<ObjectVertex>& points, ID3D11ShaderResourceView* texture)
    {
        ObjectMesh result;
        if (points.empty()) return result;

        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = static_cast<UINT>(points.size() * sizeof(ObjectVertex));
        desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        desc.Usage = D3D11_USAGE_IMMUTABLE;
        const D3D11_SUBRESOURCE_DATA source{points.data()};
        if (FAILED(GetDevice()->CreateBuffer(&desc, &source, &result.vertices))) return result;
        result.count = static_cast<UINT>(points.size());
        result.texture = texture;
        return result;
    }

    ObjectVisual LoadObjectVisual(const ObjectAsset& asset)
    {
        ObjectVisual visual;
        if (asset.kind == "enemy")
        {
            // 敵はゲームと同じ画像を、足元を原点とするカメラ向きの板に貼る。
            Texture texture;
            const char* path = asset.id == "charger" ? "Assets/Enemy/skeleton.png" : "Assets/Enemy/monster.png";
            if (FAILED(texture.Create(path))) return visual;
            const std::vector<ObjectVertex> quad{
                {{-1.2f, 0, 0}, {0, 1}}, {{-1.2f, 2.4f, 0}, {0, 0}}, {{1.2f, 2.4f, 0}, {1, 0}},
                {{-1.2f, 0, 0}, {0, 1}}, {{1.2f, 2.4f, 0}, {1, 0}}, {{1.2f, 0, 0}, {1, 1}}
            };
            auto batch = MakeObjectMesh(quad, texture.GetResource());
            if (batch.count) visual.meshes.push_back(std::move(batch));
            visual.billboard = true;
            return visual;
        }

        std::string path;
        float targetWidth = 0;
        if (asset.kind == "model")
        {
            // 編集用の登録を優先する。古い登録簿に標準モデルがまだない場合は、同梱した登録を引く。
            const Fs::path catalogs[] = {"Assets/Naraku/environment_models.cfg",
                script.parent_path() / "environment_models.cfg"};
            for (const auto& catalogPath : catalogs)
            {
                std::ifstream catalog(catalogPath);
                for (std::string line; std::getline(catalog, line);)
                {
                    std::istringstream entry(line);
                    std::string id, name, registeredPath;
                    XMFLOAT3 scale;
                    if (!(entry >> std::quoted(id) >> std::quoted(name) >> std::quoted(registeredPath) >>
                        scale.x >> scale.y >> scale.z) || id != asset.id) continue;
                    path = std::move(registeredPath);
                    visual.scale = scale;
                    break;
                }
                if (!path.empty()) break;
            }
        }
        else if (asset.kind == "mining")
        {
            path = "Assets/Model/Mining/garakuta.fbx";
            targetWidth = 1.8f;
        }
        else if (asset.kind == "facility")
        {
            // 施設の配置は入口座標なので、建物モデルを入口マーカーの大きさに収める。
            if (asset.id == "surface_shop") path = "Assets/Model/ground/shopping.fbx";
            else if (asset.id == "surface_armory") path = "Assets/Model/ground/medieval_blacksmith_1_001.fbx";
            else if (asset.id == "surface_restaurant") path = "Assets/Model/ground/SALOON.fbx";
            targetWidth = 2.4f;
        }

        Model model;
        if (path.empty() || !model.LoadStatic(path.c_str(), 1.0f, Model::ZFlip)) return visual;
        const float limit = (std::numeric_limits<float>::max)();
        XMFLOAT3 minimum{limit, limit, limit}, maximum{-limit, -limit, -limit};
        for (unsigned int index = 0; index < model.GetMeshNum(); ++index)
        {
            const auto* part = model.GetMesh(index);
            if (!part) continue;

            std::vector<ObjectVertex> points;
            points.reserve(part->indices.size());
            for (const auto vertexIndex : part->indices)
            {
                const auto& vertex = part->vertices[vertexIndex];
                const auto& p = vertex.pos;
                minimum = {(std::min)(minimum.x, p.x), (std::min)(minimum.y, p.y), (std::min)(minimum.z, p.z)};
                maximum = {(std::max)(maximum.x, p.x), (std::max)(maximum.y, p.y), (std::max)(maximum.z, p.z)};
                points.push_back({p, vertex.uv});
            }
            const auto* material = model.GetMaterial(part->materialID);
            auto batch = MakeObjectMesh(points,
                material && material->pTexture ? material->pTexture->GetResource() : nullptr);
            if (!batch.count) continue;
            if (material) batch.color = material->diffuse;
            visual.meshes.push_back(std::move(batch));
        }
        if (visual.meshes.empty()) return visual;

        // ゲームと同じく底面の中央を配置座標に合わせる。
        visual.anchor = {(minimum.x + maximum.x) * 0.5f, minimum.y, (minimum.z + maximum.z) * 0.5f};
        if (targetWidth > 0)
        {
            const float width = (std::max)(0.001f, (std::max)(maximum.x - minimum.x, maximum.z - minimum.z));
            visual.scale = {targetWidth / width, targetWidth / width, targetWidth / width};
        }
        return visual;
    }

    void DrawObject(ID3D11DeviceContext* context, const PlacedObject& object, float alpha)
    {
        using namespace DirectX;
        const auto* asset = FindAsset(object.asset);
        if (!asset) return;

        // 同じアセットの配置を増やしても、モデルの読込と頂点バッファを共有する。
        const auto entry = objectVisuals.try_emplace(asset->id);
        if (entry.second) entry.first->second = LoadObjectVisual(*asset);
        const auto& visual = entry.first->second;
        const float rotation = visual.billboard ? yaw : XM_PIDIV2 * static_cast<float>(object.turn);
        const auto world = XMMatrixTranslation(-visual.anchor.x, -visual.anchor.y, -visual.anchor.z) *
            XMMatrixScaling(visual.scale.x / TerrainScale, visual.scale.y / TerrainScale, visual.scale.z / TerrainScale) *
            XMMatrixRotationY(rotation) * XMMatrixTranslation(object.point.x, object.point.y, object.point.z);
        struct DrawData { XMFLOAT4X4 world; XMFLOAT4 color; XMFLOAT4 options; };
        DrawData data{};
        XMStoreFloat4x4(&data.world, world);
        const UINT stride = sizeof(ObjectVertex), offset = 0;
        for (const auto& batch : visual.meshes)
        {
            data.color = {batch.color.x, batch.color.y, batch.color.z, alpha};
            data.options = {batch.texture ? 1.f : 0.f, visual.billboard ? 1.f : 0.f, 0, 0};
            context->UpdateSubresource(objectConstants.Get(), 0, nullptr, &data, 0, 0);
            context->IASetVertexBuffers(0, 1, batch.vertices.GetAddressOf(), &stride, &offset);
            context->PSSetShaderResources(0, 1, batch.texture.GetAddressOf());
            context->Draw(batch.count, 0);
        }
    }

    // 配置済みモデルと仮配置を同じカメラと深度バッファで描画する。
    bool Render(UINT w, UINT h, const PlacedObject* preview = nullptr)
    {
        if(!mesh || !w || !h)return false;
        if(width!=w || height!=h)
        {
            width=height=0;image.Reset();depth.Reset();target.Reset();
            // desc は descを保持し、CreateTexture2D に渡すときに使う。
            D3D11_TEXTURE2D_DESC desc={};
            desc.Width=w;desc.Height=h;desc.ArraySize=desc.MipLevels=1;desc.SampleDesc.Count=1;
            desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
            // tex は texを保持し、CreateTexture2D に渡すときに使う。
            ComPtr<ID3D11Texture2D> tex;
            // device は GetDevice から取得した デバイス。後続処理を続けられるか判定するために使う。
            auto* device=GetDevice();

            if(FAILED(device->CreateTexture2D(&desc,nullptr,&tex)) ||
                FAILED(device->CreateRenderTargetView(tex.Get(),nullptr,&target)) ||
                FAILED(device->CreateShaderResourceView(tex.Get(),nullptr,&image)))return false;
            desc.Format=DXGI_FORMAT_D32_FLOAT;desc.BindFlags=D3D11_BIND_DEPTH_STENCIL;
            tex.Reset();

            if(FAILED(device->CreateTexture2D(&desc,nullptr,&tex)) ||
                FAILED(device->CreateDepthStencilView(tex.Get(),nullptr,&depth)))return false;
            width=w;height=h;
        }

        UpdateBasis();
        // camera は カメラを保持し、UpdateSubresource に渡すときに使う。
        const DirectX::XMFLOAT4 camera[]={{center.x,center.y,center.z,0},{right.x,right.y,right.z,0},
            {up.x,up.y,up.z,0},{outward.x,outward.y,outward.z,0},{span*w/h,span,float(selection),perspective?CameraDistance():0}};
        // context は Get から取得した コンテキスト。後続処理を続けられるか判定するために使う。
        auto* context=drawContext.Get();
        context->ClearState();
        // clear は clearを保持し、ClearRenderTargetView に渡すときに使う。
        const float clear[]={.20f,.28f,.32f,1};
        context->ClearRenderTargetView(target.Get(),clear);
        context->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,1,0);
        context->OMSetRenderTargets(1,target.GetAddressOf(),depth.Get());
        context->OMSetDepthStencilState(depthState.Get(),0);
        context->RSSetState(rasterizer.Get());
        // viewport は viewportを保持し、RSSetViewports に渡すときに使う。
        const D3D11_VIEWPORT viewport={0,0,float(w),float(h),0,1};
        context->RSSetViewports(1,&viewport);
        context->IASetInputLayout(layout.Get());
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        // stride は strideを保持し、IASetVertexBuffers に渡すときに使う。 offset は オフセットを保持し、IASetVertexBuffers に渡すときに使う。
        UINT stride=sizeof(Vertex),offset=0;
        context->IASetVertexBuffers(0,1,mesh.GetAddressOf(),&stride,&offset);
        context->VSSetShader(vs.Get(),nullptr,0);
        context->PSSetShader(ps.Get(),nullptr,0);
        context->UpdateSubresource(constants.Get(),0,nullptr,camera,0,0);
        context->VSSetConstantBuffers(0,1,constants.GetAddressOf());
        context->Draw(static_cast<UINT>(vertices.size()),0);

        context->IASetInputLayout(objectLayout.Get());
        context->VSSetShader(objectVS.Get(), nullptr, 0);
        context->PSSetShader(objectPS.Get(), nullptr, 0);
        context->VSSetConstantBuffers(1, 1, objectConstants.GetAddressOf());
        context->PSSetConstantBuffers(1, 1, objectConstants.GetAddressOf());
        context->PSSetSamplers(0, 1, objectSampler.GetAddressOf());
        for (const auto& object : placedObjects)
        {
            if (object.layer == layer && (!pendingObject || object.id != pendingObject->id))
                DrawObject(context, object, 1.0f);
        }
        if (pendingObject && pendingObject->layer == layer) DrawObject(context, *pendingObject, 1.0f);
        if (preview)
        {
            context->OMSetDepthStencilState(previewDepth.Get(), 0);
            context->OMSetBlendState(previewBlend.Get(), nullptr, 0xffffffff);
            DrawObject(context, *preview, 0.38f);
        }
        // commands は commandsを保持し、条件を満たすか判定するために使う。
        ComPtr<ID3D11CommandList> commands;

        if(FAILED(context->FinishCommandList(FALSE,&commands)))return false;
        GetContext()->ExecuteCommandList(commands.Get(),TRUE);
        return true;
    }

    // AnchorVisible の条件を判定して結果を返す。
    bool AnchorVisible(const Anchor& anchor) const
    {
        if(layer==1)return anchor.layer=="forest";
        if(layer<2)return false;
        // names は namesを保持し、処理結果として呼び出し元へ返す。
        static const char* names[]={"deep","basins","lake"};
        return anchor.layer==names[layer-2];
    }

    // Pick の条件を判定して結果を返す。
    bool Pick(float x, float y, Vertex& pick) const
    {
        // nearest は nearestを保持し、処理結果として呼び出し元へ返す。
        float nearest=-std::numeric_limits<float>::infinity();
        // scale は 倍率を保持し、関連する処理で状態や値を参照するために使う。
        const float scale=perspective?1.f/CameraDistance():0;
        // axisX は 軸 X座標を保持し、Dot に渡すときに使う。
        const XMFLOAT3 axisX={right.x+x*scale*outward.x,right.y+x*scale*outward.y,right.z+x*scale*outward.z};
        // axisY は 軸 Y座標を保持し、Dot に渡すときに使う。
        const XMFLOAT3 axisY={up.x+y*scale*outward.x,up.y+y*scale*outward.y,up.z+y*scale*outward.z};

        // 継続条件 i+2<vertices.size() を満たす間繰り返す。各回で nearestを更新する。pickを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for(size_t i=0;i+2<vertices.size();i+=3)
        {
            const auto& a=vertices[i];
            // selectBuilding は selectBuildingのフラグ。条件分岐の切り替えに使う。
            const bool selectBuilding=tool==Town && !placement;

            if(!selectBuilding && (!a.solid || a.building))continue;
            // u は Subtract から取得した u。Dot に渡すときに使う。 v は Subtract から取得した v。Dot に渡すときに使う。
            const auto u=Subtract(vertices[i+1].point,a.point),v=Subtract(vertices[i+2].point,a.point);

            if(tool==Road || tool==Checkpoint || tool==Objects || (tool==Town && placement))
            {
                // n は nを保持し、条件を満たすか判定するために使う。
                const XMFLOAT3 n={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};

                if(std::fabs(n.y)<std::sqrt(Dot(n,n))*.72f)continue;
            }

            // p は Subtract から取得した p。Dot に渡すときに使う。
            const auto p=Subtract(a.point,center);
            // ux は Dot から取得した ux。後続の計算や参照に使う。 uy は Dot から取得した uy。後続の計算や参照に使う。 vx は Dot から取得した vx。後続の計算や参照に使う。 vy は Dot から取得した vy。後続の計算や参照に使う。
            const float ux=Dot(u,axisX),uy=Dot(u,axisY),vx=Dot(v,axisX),vy=Dot(v,axisY);
            // determinant は determinantを保持し、条件を満たすか判定するために使う。
            const float determinant=ux*vy-uy*vx;

            if(std::fabs(determinant)<.0001f)continue;
            const float sx=x-Dot(p,axisX),sy=y-Dot(p,axisY);
            // b は bを保持し、条件を満たすか判定するために使う。 c は cを保持し、条件を満たすか判定するために使う。
            const float b=(sx*vy-sy*vx)/determinant,c=(ux*sy-uy*sx)/determinant;

            if(b<0 || c<0 || b+c>1)continue;
            // hit は 命中を保持し、Subtract に渡すときに使う。
            const XMFLOAT3 hit={a.point.x+u.x*b+v.x*c,a.point.y+u.y*b+v.y*c,a.point.z+u.z*b+v.z*c};
            // distance は Dot から取得した 距離。後続処理を続けられるか判定するために使う。
            const float distance=Dot(Subtract(hit,center),outward);
            // depth は 深度を保持し、条件を満たすか判定するために使う。
            const float depth=CameraDistance()-distance;

            if(perspective ? depth<.5f || depth>24000.f : std::fabs(distance)>12000.f)continue;
            if(distance>nearest){ nearest=distance;pick=a;pick.point=hit; }
        }

        return std::isfinite(nearest);
    }

    // Standing エリアが存在するか判定する。
    bool HasStandingArea(XMFLOAT3 point) const
    {
        // radius は 半径を保持し、関連する処理で状態や値を参照するために使う。 tolerance は toleranceを保持し、条件を満たすか判定するために使う。
        constexpr float radius=.4f/TerrainScale,tolerance=.45f/TerrainScale;
        const float offsets[][2]={{radius,0},{-radius,0},{0,radius},{0,-radius}};

        // offsetsの要素数分を順に処理する。各回で supportedを更新する。
        for(const auto& offset:offsets)
        {
            // x は X座標を保持し、条件を満たすか判定するために使う。 z は Z座標を保持し、条件を満たすか判定するために使う。
            const float x=point.x+offset[0],z=point.z+offset[1];
            // supported は supportedのフラグ。条件分岐の切り替えに使う。
            bool supported=false;

            // 継続条件 i+2<vertices.size() を満たす間繰り返す。各回で supportedを更新する。
            // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for(size_t i=0;i+2<vertices.size();i+=3)
            {
                if(!vertices[i].solid || vertices[i].building)continue;
                // a は aを保持し、条件を満たすか判定するために使う。 b は bを保持し、条件を満たすか判定するために使う。 c は cを保持し、条件を満たすか判定するために使う。
                const auto a=vertices[i].point,b=vertices[i+1].point,c=vertices[i+2].point;

                if(x<(std::min)({a.x,b.x,c.x}) || x>(std::max)({a.x,b.x,c.x}) ||
                    z<(std::min)({a.z,b.z,c.z}) || z>(std::max)({a.z,b.z,c.z}))continue;
                // den は denを保持し、条件を満たすか判定するために使う。
                const float den=(b.x-a.x)*(c.z-a.z)-(c.x-a.x)*(b.z-a.z);

                if(std::fabs(den)<.0001f)continue;
                // u は uを保持し、条件を満たすか判定するために使う。
                const float u=((x-a.x)*(c.z-a.z)-(z-a.z)*(c.x-a.x))/den;
                // v は vを保持し、条件を満たすか判定するために使う。
                const float v=((b.x-a.x)*(z-a.z)-(b.z-a.z)*(x-a.x))/den;

                if(u>=0 && v>=0 && u+v<=1 && std::fabs(a.y+u*(b.y-a.y)+v*(c.y-a.y)-point.y)<=tolerance)
                {supported=true;break;}
            }

            if(!supported)return false;
        }

        return true;
    }

    std::optional<PlacedObject> PreviewObject(float x, float y)
    {
        if (tool != Objects || process) return {};
        const auto* moving = movingObject ? SelectedObject() : nullptr;
        if (movingObject ? !moving : !FindAsset(activeAsset)) return {};

        // マウスと投影が同じ間は地形へのレイと周囲の床を調べ直さない。
        if (!placementHit || placementHit->x != x || placementHit->y != y ||
            placementHit->yaw != yaw || placementHit->pitch != pitch || placementHit->span != span ||
            placementHit->perspective != perspective || placementHit->center.x != center.x ||
            placementHit->center.y != center.y || placementHit->center.z != center.z)
        {
            placementHit = PlacementHit{x, y, yaw, pitch, span, center, perspective, {}};
            Vertex hit;
            if (Pick(x, y, hit) && HasStandingArea(hit.point)) placementHit->point = hit.point;
        }
        if (!placementHit->point) return {};
        return PlacedObject{"", moving ? moving->asset : activeAsset, layer, *placementHit->point,
            moving ? moving->turn : objectTurn};
    }

    // Json 地点を処理する。Applyを処理する。
    void EditBuilding(const char* operation, XMFLOAT3 point)
    {
        if(selection<=0 || size_t(selection)>buildings.size())return;
        const auto& house=buildings[selection-1];
        // copy は copyのフラグ。条件分岐の切り替えに使う。
        const bool copy=strcmp(operation,"copy")==0;
        // edit は editを保持し、JsonPoint に渡すときに使う。
        std::ostringstream edit;
        edit << std::setprecision(9) << "{\"id\":\"" << (copy&&house.source!="-"?house.source:house.id)
            << "\",\"op\":\"" << operation << "\",\"angle\":" << angle << ",\"position\":";
        JsonPoint(edit,point);

        if(copy)edit << ",\"instance\":\"copy:" << GetCurrentProcessId() << '-' << GetTickCount64() << "\"";
        edit << '}';
        Apply("buildings",edit.str());
    }

    // Assetを検索する。
    const ObjectAsset* FindAsset(const std::string& id) const
    {
        // it は find_if から取得した it。処理結果として呼び出し元に返す。
        const auto it=std::find_if(objectAssets.begin(),objectAssets.end(),
            [&](const ObjectAsset& asset){return asset.id==id;});
        return it==objectAssets.end()?nullptr:&*it;
    }

    // 選択済み オブジェクトを処理する。
    const PlacedObject* SelectedObject() const
    {
        // it は find_if から取得した it。処理結果として呼び出し元に返す。
        const auto it=std::find_if(placedObjects.begin(),placedObjects.end(),
            [&](const PlacedObject& object){return object.id==activeObject && object.layer==layer;});
        return it==placedObjects.end()?nullptr:&*it;
    }

    // Json 地点を処理する。Applyを処理する。
    void EditObject(const PlacedObject& object)
    {
        // edit は editを保持し、JsonPoint に渡すときに使う。
        std::ostringstream edit;
        edit << std::setprecision(9) << "{\"id\":\"" << object.id << "\",\"asset\":\"" << object.asset
            << "\",\"layer\":" << object.layer << ",\"turn\":" << object.turn << ",\"position\":";
        JsonPoint(edit,object.point);
        edit << '}';
        Apply("objects",edit.str());
        if (process) pendingObject = object;
    }

    // Assets ウィンドウを描画する。
    void DrawAssetsWindow()
    {
        if(!showAssets)return;
        // viewport は GetMainViewport から取得した viewport。ImVec2 に渡すときに使う。
        const auto* viewport=ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x+viewport->WorkSize.x-326.f,
            viewport->WorkPos.y+86.f),ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(310.f,425.f),ImGuiCond_FirstUseEver);

        if(focusAssets){ImGui::SetNextWindowFocus();focusAssets=false;}
        if(ImGui::Begin("Assets##WebTerrainAssets",&showAssets))
        {
            ImGui::BeginDisabled(process!=nullptr || project.empty());
            ImGui::SeparatorText("Assets");
            assetFilter.Draw(u8"検索",-1);

            if(ImGui::BeginChild("ObjectAssets",ImVec2(0,145),ImGuiChildFlags_Borders))
            {
                // {std::make_pair("enemy",u8"敵"),std::make_pair("mining",u8"採掘"), std::make_pair("fa などの要素数分を順に処理する。各回で TextDisabledを処理する。IDを積む。
                for(const auto& category : {std::make_pair("enemy",u8"敵"),std::make_pair("mining",u8"採掘"),
                    std::make_pair("facility",u8"店舗の入口"),std::make_pair("model",u8"環境モデル")})
                {
                    if(!std::any_of(objectAssets.begin(),objectAssets.end(),[&](const auto& asset){
                        return asset.kind==category.first && assetFilter.PassFilter(asset.label.c_str());
                    }))continue;
                    ImGui::TextDisabled("%s",category.second);

                    // オブジェクト Assetsの要素数分を順に処理する。各回で IDを積む。有効 Assetを更新する。
                    for(const auto& asset:objectAssets)
                        if(asset.kind==category.first && assetFilter.PassFilter(asset.label.c_str()))
                        {
                            ImGui::PushID(asset.id.c_str());

                            if(ImGui::Selectable(asset.label.c_str(),activeAsset==asset.id))
                            { activeAsset=asset.id;activeObject.clear();movingObject=false;tool=Objects; }
                            ImGui::PopID();
                        }
                }
            }

            ImGui::EndChild();
            // rotations は rotationsを保持し、Combo に渡すときに使う。
            static const char* rotations[]={u8"0°",u8"90°",u8"180°",u8"270°"};
            ImGui::Combo(u8"向き",&objectTurn,rotations,_countof(rotations));
            ImGui::SeparatorText(u8"この層の配置済み");

            if(ImGui::BeginChild("PlacedObjects",ImVec2(0,105),ImGuiChildFlags_Borders))
            {
                // index は インデックスを保持し、条件を満たすか判定するために使う。
                int index=0;

                // placedObjectsの要素数分を順に処理する。各回で IDを積む。有効 オブジェクトを更新する。
                for(const auto& object:placedObjects)if(object.layer==layer)
                {
                    // asset は FindAsset から取得した asset。処理結果として呼び出し元に返す。
                    const auto* asset=FindAsset(object.asset);

                    if(!asset)continue;
                    // label は labelを保持し、条件を満たすか判定するために使う。
                    const auto label=std::to_string(++index)+". "+asset->label;
                    ImGui::PushID(object.id.c_str());

                    if(ImGui::Selectable(label.c_str(),activeObject==object.id))
                    {activeObject=object.id;objectTurn=object.turn;movingObject=false;}
                    ImGui::PopID();
                }

                if(!index)ImGui::TextDisabled(u8"配置済みオブジェクトなし");
            }

            ImGui::EndChild();

            if(const auto* object=SelectedObject())
            {
                if(ImGui::Button(u8"移動先を選ぶ")){movingObject=true;tool=Objects;}
                if(ImGui::Button(u8"向きを適用"))
                { /* updated は updatedを保持し、EditObject に渡すときに使う。 */ auto updated=*object;updated.turn=objectTurn;EditObject(updated); }
                ImGui::SameLine();

                if(ImGui::Button(u8"削除"))Apply("objects","{\"remove\":true,\"id\":\""+object->id+"\"}");
            }

            if(movingObject)ImGui::TextWrapped(u8"移動先の床をクリック。");
            else if(tool==Objects)
            {
                if(const auto* asset=FindAsset(activeAsset))
                    ImGui::TextWrapped(u8"%s を配置します。床をクリック。",asset->label.c_str());
            }

            ImGui::EndDisabled();
        }

        ImGui::End();

        if(!showAssets)
        {
            movingObject=false;

            if(tool==Objects)tool=View;
        }
    }

    // 状態を更新する。EditBuildingを処理する。
    void EditAt(float x,float y)
    {
        if(tool==View || process)return;
        // hit は 命中を保持し、条件を満たすか判定するために使う。
        Vertex hit;

        if(!Pick(x,y,hit)) { status=u8"編集できる面がありません。"; return; }
        if(tool==Town)
        {
            if(placement) { EditBuilding(placement==1?"move":"copy",hit.point); placement=0; }
            else { selection=int(hit.building);if(selection>0)angle=buildings[selection-1].angle; }
            return;
        }

        if(tool==Road)
        {
            if(roadPoints.size()<100){hit.point.y+=grade/TerrainScale;roadPoints.push_back(hit.point);}
            return;
        }

        // edit は editを保持し、JsonPoint に渡すときに使う。
        std::ostringstream edit;
        edit<<std::setprecision(9);

        if(tool==Objects)
        {
            if(!HasStandingArea(hit.point))
            { status=u8"配置先の周囲に立てる床が必要です。";return; }
            if(movingObject)
            {
                if(const auto* selected=SelectedObject())
                {
                    // moved は movedを保持し、EditObject に渡すときに使う。
                    auto moved=*selected;
                    moved.point=hit.point;
                    EditObject(moved);
                }
            }
            else if(FindAsset(activeAsset))
            {
                // id は IDを保持し、EditObject に渡すときに使う。
                const auto id="object:"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64());
                EditObject({id,activeAsset,layer,hit.point,objectTurn});
            }
            else status=u8"Assets一覧から置くものを選んでください。";
            return;
        }

        if(tool==Checkpoint)
        {
            if(!HasStandingArea(hit.point)) { status=u8"中継地点の周囲に立てる床が必要です。";return; }
            // anchorsの要素数分を順に処理する。各回で Json 地点を処理する。Applyを処理する。
            for(const auto& anchor:anchors)if(anchor.index==anchorIndex && AnchorVisible(anchor))
            {
                edit<<"{\"index\":"<<anchor.index<<",\"position\":";
                JsonPoint(edit,hit.point);edit<<'}';Apply("checkpoints",edit.str());return;
            }

            status=u8"この層には編集できる中継地点がありません。";
            return;
        }

        edit<<"{\"mode\":\""<<(tool==Flatten?"flatten":"raise")<<"\",\"radius\":"
            <<brushRadius/TerrainScale<<",\"amount\":"<<(tool==Lower?-strength:strength)/TerrainScale<<",\"center\":";
        JsonPoint(edit,hit.point);edit<<'}';Apply("brushes",edit.str());
    }
};

// SceneWebTerrainEditor のインスタンスを初期化する。
SceneWebTerrainEditor::SceneWebTerrainEditor() : m_impl(new Impl) {}
// SceneWebTerrainEditor が破棄されるときに保持している状態を終了する。
SceneWebTerrainEditor::~SceneWebTerrainEditor() = default;
// Pollを処理する。
void SceneWebTerrainEditor::Update() { m_impl->Poll(); }

// Verify の条件を判定して結果を返す。
bool SceneWebTerrainEditor::Verify()
{
    // scene は シーンを保持し、関連する処理で状態や値を参照するために使う。
    SceneWebTerrainEditor scene;
    auto& editor=*scene.m_impl;

    if(!editor.process || WaitForSingleObject(editor.process,30000)!=WAIT_OBJECT_0)return false;
    editor.Poll();

    if(editor.project.empty() || editor.buildings.empty() || !editor.Render(320,180))return false;
    // count は 件数を保持し、条件を満たすか判定するために使う。
    const auto count=editor.vertices.size();
    editor.requestedLayer=4;

    if(!editor.Start(Impl::Layer,editor.WriteProject(editor.project)) ||
        WaitForSingleObject(editor.process,30000)!=WAIT_OBJECT_0)return false;
    editor.Poll();

    if(editor.layer!=4 || editor.vertices.size()==count || !editor.Render(320,180))return false;
    if(!editor.FindAsset("charger") || !editor.FindAsset("relic_ore") || !editor.FindAsset("l1_mini_rocks"))return false;
    // finish は finishを保持し、条件を満たすか判定するために使う。
    const auto finish=[&]() {
        if(!editor.process || WaitForSingleObject(editor.process,30000)!=WAIT_OBJECT_0)return false;
        editor.Poll();
        return true;
    };
    // testObject は テスト オブジェクトを保持し、EditObject に渡すときに使う。
    const PlacedObject testObject{"object:verify","charger",4,{0,-5528,0},0};
    editor.EditObject(testObject);

    if (!editor.pendingObject || !editor.Render(320,180) ||
        editor.objectVisuals.at("charger").meshes.empty()) return false;
    if(!finish() || editor.placedObjects.size()!=1 || editor.placedObjects.front().asset!="charger")return false;
    if (editor.pendingObject || !editor.Render(320,180)) return false;
    const PlacedObject preview{"", "l1_mini_rocks", 4, testObject.point, 1};
    if (!editor.Render(320,180,&preview) || editor.objectVisuals.at(preview.asset).meshes.empty()) return false;
    for (const auto& asset : editor.objectAssets)
    {
        if (editor.objectVisuals.count(asset.id) == 0 && editor.LoadObjectVisual(asset).meshes.empty())
            return false;
    }
    // rotated は rotatedを保持し、EditObject に渡すときに使う。
    auto rotated=testObject;
    rotated.turn=2;
    editor.EditObject(rotated);

    if(!finish() || editor.placedObjects.size()!=1 || editor.placedObjects.front().turn!=2)return false;
    editor.Apply("objects","{\"remove\":true,\"id\":\"object:verify\"}");

    if(!finish() || !editor.placedObjects.empty())return false;
    editor.perspective=false;

    if(!editor.Render(320,180))return false;
    editor.center={};editor.right={1,0,0};editor.up={0,1,0};editor.outward={0,0,1};editor.span=100;
    editor.vertices={{{30,-10,80},0,0,1},{{50,-10,80},0,0,1},{{40,10,80},0,0,1}};
    // hit は 命中を保持し、処理結果として呼び出し元へ返す。
    Vertex hit;

    if(!editor.Pick(40,0,hit) || std::fabs(hit.point.x-40)>0.01f)return false;
    editor.perspective=true;
    // projected は projectedを保持し、処理結果として呼び出し元へ返す。
    const float projected=40*editor.CameraDistance()/(editor.CameraDistance()-80);
    return !editor.Pick(40,0,hit) && editor.Pick(projected,0,hit) && std::fabs(hit.point.x-40)<0.01f;
}

// Next ウィンドウ Posを設定する。Next ウィンドウ サイズを設定する。
void SceneWebTerrainEditor::Draw()
{
    auto& e=*m_impl;
    // viewport は GetMainViewport から取得した viewport。SetNextWindowPos に渡すときに使う。
    const auto* viewport=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin(u8"Web地形編集",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::BeginDisabled(e.process!=nullptr);

    if(ImGui::Button(u8"ピース編集へ"))
    {
        if(e.dirty)ImGui::OpenPopup(u8"編集中の変更");
        else SceneManager::ChangeScene(SceneManager::SCENE_NARAKU_PIECE_EDITOR);
    }

    if(ImGui::BeginPopupModal(u8"編集中の変更",nullptr,ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted(u8"変更が保存されていません。");

        if(ImGui::Button(u8"編集を続ける"))ImGui::CloseCurrentPopup();
        ImGui::SameLine();

        if(ImGui::Button(u8"保存せず戻る"))SceneManager::ChangeScene(SceneManager::SCENE_NARAKU_PIECE_EDITOR);
        ImGui::EndPopup();
    }

    ImGui::SameLine();

    if(ImGui::Button(u8"JSONを開く"))
    {
        if(!e.dirty){/* file は PickJson から取得した ファイル。後続処理を続けられるか判定するために使う。 */ const auto file=PickJson(false);if(!file.empty())e.Start(Impl::Open,file);}
        else e.status=u8"先に編集中の変更を保存してください。";
    }

    ImGui::SameLine();
    ImGui::BeginDisabled(e.project.empty());

    if(ImGui::Button(u8"編集データを保存"))
    {
        // file は PickJson から取得した ファイル。後続処理を続けられるか判定するために使う。
        const auto file=PickJson(true);

        if(!file.empty())
        {
            std::ofstream out(file,std::ios::binary);
            out<<e.project;out.close();

            if(out){e.dirty=false;e.status=u8"保存しました。";}
            else e.status=u8"保存できませんでした。";
        }
    }

    ImGui::SameLine();

    if(ImGui::Button(u8"ゲーム用に書き出す"))
    {
        // file は WriteProject から取得した ファイル。後続処理を続けられるか判定するために使う。
        const auto file=e.WriteProject(e.project);

        if(!file.empty())
        {
            // error は エラーを保持し、条件を満たすか判定するために使う。
            std::error_code error;
            e.exportPath=Fs::current_path(error)/L"WebTerrainExports"/
                (L"export-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
            if(!error)e.Start(Impl::Export,file);
            else e.status=u8"書き出し先を決められませんでした。";
        }
    }

    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::SameLine();

    if(ImGui::Button("Assets")){e.showAssets=true;e.focusAssets=true;}
    ImGui::TextWrapped("%s",e.status.c_str());
    ImGui::Separator();
    ImGui::BeginChild("TerrainTools",ImVec2(235,0),ImGuiChildFlags_Borders);
    ImGui::BeginDisabled(e.process!=nullptr || e.project.empty());
    // layers は layersを保持し、条件を満たすか判定するために使う。
    static const char* layers[]={u8"第1層",u8"第2層",u8"第3層",u8"第4層",u8"第5層"};
    // target は 対象を保持し、条件を満たすか判定するために使う。
    int target=e.layer;

    if(ImGui::Combo(u8"階層",&target,layers,5))
    {
        // input は WriteProject から取得した 入力。後続処理を続けられるか判定するために使う。
        const auto input=e.WriteProject(e.project);

        if(!input.empty()){e.requestedLayer=target;e.Start(Impl::Layer,input);}
    }

    // tools は toolsを保持し、条件を満たすか判定するために使う。
    static const char* tools[]={u8"見る",u8"地形を盛る",u8"地形を削る",u8"地形をならす",u8"道を作る",u8"建物",u8"中継地点",u8"Assetsを配置"};
    // tool は toolを保持し、条件を満たすか判定するために使う。
    int tool=e.tool;

    if(ImGui::Combo(u8"編集ツール",&tool,tools,_countof(tools)))
    {
        e.tool=static_cast<Impl::Tool>(tool);e.placement=0;e.movingObject=false;

        if(e.tool==Impl::Objects){e.showAssets=true;e.focusAssets=true;}
    }

    if(e.tool>=Impl::Raise && e.tool<=Impl::Flatten)
    {
        ImGui::SliderFloat(u8"半径 (m)",&e.brushRadius,.2f,30.f);

        if(e.tool!=Impl::Flatten)ImGui::SliderFloat(u8"高さ (m)",&e.strength,.1f,11.f);
    }

    if(e.tool==Impl::Road)
    {
        ImGui::SliderFloat(u8"幅 (m)",&e.roadWidth,.4f,9.f);
        ImGui::SliderFloat(u8"高さ補正 (m)",&e.grade,-1.f,3.f);
        ImGui::Text(u8"経由点 %d 個",int(e.roadPoints.size()));

        if(ImGui::Button(u8"点を取り消す") && !e.roadPoints.empty())e.roadPoints.pop_back();
        if(ImGui::Button(u8"道を確定") && e.roadPoints.size()>=2)
        {
            // edit は editを保持し、JsonPoint に渡すときに使う。
            std::ostringstream edit;
            edit<<std::setprecision(9)<<"{\"width\":"<<e.roadWidth/TerrainScale<<",\"points\":[";

            // e.roadPointsの要素数分を順に処理する。各回で Json 地点を処理する。
            for(size_t i=0;i<e.roadPoints.size();++i){if(i)edit<<',';JsonPoint(edit,e.roadPoints[i]);}
            edit<<"]}";e.Apply("roads",edit.str());
        }
    }

    if(e.tool==Impl::Town && e.selection>0 && size_t(e.selection)<=e.buildings.size())
    {
        const auto& building=e.buildings[e.selection-1];
        ImGui::Text(u8"建物 %d",e.selection);
        ImGui::DragFloat(u8"回転 (度)",&e.angle,1,-360,360);

        if(ImGui::Button(u8"回転を適用"))e.EditBuilding("move",building.point);
        if(ImGui::Button(u8"移動先を選ぶ"))e.placement=1;
        if(ImGui::Button(u8"複製先を選ぶ"))e.placement=2;
        if(ImGui::Button(u8"削除")){e.EditBuilding("remove",building.point);e.selection=0;}
        if(e.placement)ImGui::TextWrapped(u8"配置先の床をクリック。");
    }

    if(e.tool==Impl::Checkpoint)
        // e.anchorsの要素数分を順に処理する。各回で IDを積む。Radio ボタンを処理する。
        for(const auto& a:e.anchors)if(e.AnchorVisible(a))
        {
            ImGui::PushID(a.index);
            ImGui::RadioButton((std::string(u8"中継地点 ")+std::to_string(a.index+1)).c_str(),&e.anchorIndex,a.index);
            ImGui::PopID();
        }
    if(ImGui::Button(u8"元に戻す") && !e.history.empty())
    {
        // file は WriteProject から取得した ファイル。後続処理を続けられるか判定するために使う。
        const auto file=e.WriteProject(e.history.back());

        if(!file.empty())e.Start(Impl::Undo,file);
    }

    if(ImGui::Button(u8"視点を戻す"))e.ResetCamera();
    // projection は projectionを保持し、条件を満たすか判定するために使う。
    int projection=e.perspective?0:1;

    if(ImGui::Combo(u8"投影",&projection,u8"透視投影\0平行投影\0"))e.perspective=projection==0;
    ImGui::EndDisabled();
    ImGui::TextWrapped(u8"左クリックで編集。Alt＋左で回転、中ドラッグで平行移動、ホイールで拡大縮小。透視投影では右ボタン＋WASD・QEで視点移動。Fで選択建物に寄る。");
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("TerrainPreview");
    // size は GetContentRegionAvail から取得した サイズ。後続処理を続けられるか判定するために使う。 at は GetCursorScreenPos から取得した at。AddImage に渡すときに使う。
    const ImVec2 size=ImGui::GetContentRegionAvail(), at=ImGui::GetCursorScreenPos();

    if(size.x>1 && size.y>1)
    {
        ImGui::InvisibleButton("TerrainCanvas",size,
            ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonMiddle|ImGuiButtonFlags_MouseButtonRight);
        const auto& io=ImGui::GetIO();
        e.UpdateBasis();

        if(ImGui::IsItemHovered() && io.MouseWheel!=0)
            e.span=(std::max)(6.f,(std::min)(3200.f,e.span*std::exp(-io.MouseWheel*.14f)));
        if(ImGui::IsItemClicked(ImGuiMouseButton_Left))
        {
            e.editClick=!io.KeyAlt;
            e.cameraDrag=io.KeyAlt?0:-1;
            e.pressPosition=io.MousePos;
        }

        if(ImGui::IsItemClicked(ImGuiMouseButton_Middle))e.cameraDrag=1;
        if(ImGui::IsItemClicked(ImGuiMouseButton_Right))e.cameraDrag=io.KeyAlt?2:(e.perspective?3:4);
        if(e.cameraDrag==0 && ImGui::IsMouseDragging(ImGuiMouseButton_Left))e.Aim(io.MouseDelta,false);
        if(e.cameraDrag==1 && ImGui::IsMouseDragging(ImGuiMouseButton_Middle))
        {
            const float factor=2*e.span/size.y;
            e.center.x+=factor*(-io.MouseDelta.x*e.right.x+io.MouseDelta.y*e.up.x);
            e.center.y+=factor*io.MouseDelta.y*e.up.y;
            e.center.z+=factor*(-io.MouseDelta.x*e.right.z+io.MouseDelta.y*e.up.z);
        }

        if(ImGui::IsMouseDown(ImGuiMouseButton_Right))
        {
            if(e.cameraDrag==2)
                e.span=(std::max)(6.f,(std::min)(3200.f,e.span*std::exp(-io.MouseDelta.y*.012f)));
            if(e.cameraDrag==4)e.Aim(ImVec2(io.MouseDelta.x,-io.MouseDelta.y),false);
            if(e.cameraDrag==3)
            {
                e.Aim(ImVec2(io.MouseDelta.x,-io.MouseDelta.y),true);
                // speed は 速度を保持し、関連する処理で状態や値を参照するために使う。
                const float speed=(std::max)(40.f,e.span)*io.DeltaTime*(io.KeyShift?3.0f:0.8f);
                const float forward=float(ImGui::IsKeyDown(ImGuiKey_W))-float(ImGui::IsKeyDown(ImGuiKey_S));
                const float strafe=float(ImGui::IsKeyDown(ImGuiKey_D))-float(ImGui::IsKeyDown(ImGuiKey_A));
                const float vertical=float(ImGui::IsKeyDown(ImGuiKey_E))-float(ImGui::IsKeyDown(ImGuiKey_Q));
                e.center.x+=speed*(strafe*e.right.x-forward*e.outward.x);
                e.center.y+=speed*(vertical-forward*e.outward.y);
                e.center.z+=speed*(strafe*e.right.z-forward*e.outward.z);
            }
        }

        if(ImGui::IsMouseReleased(ImGuiMouseButton_Left) || ImGui::IsMouseReleased(ImGuiMouseButton_Middle) ||
            ImGui::IsMouseReleased(ImGuiMouseButton_Right))e.cameraDrag=-1;
        if(ImGui::IsItemHovered() && !io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F,false) &&
            e.selection>0 && size_t(e.selection)<=e.buildings.size())
        {e.center=e.buildings[e.selection-1].point;e.span=65;}
        const float cursorX = ((io.MousePos.x - at.x) / size.x * 2 - 1) * e.span * size.x / size.y;
        const float cursorY = (1 - (io.MousePos.y - at.y) / size.y * 2) * e.span;
        const auto preview = ImGui::IsItemHovered() && e.cameraDrag < 0 && !io.KeyAlt
            ? e.PreviewObject(cursorX, cursorY) : std::optional<PlacedObject>{};
        if(e.Render(static_cast<UINT>(size.x),static_cast<UINT>(size.y),preview ? &*preview : nullptr))
        {
            // draw は GetWindowDrawList から取得した draw。後続の計算や参照に使う。
            auto* draw=ImGui::GetWindowDrawList();
            draw->AddImage(reinterpret_cast<ImTextureID>(e.image.Get()),at,ImVec2(at.x+size.x,at.y+size.y));
            // screen は screenを保持し、条件を満たすか判定するために使う。
            const auto screen=[&](XMFLOAT3 point, ImVec2& marker) {
                // p は Subtract から取得した p。Dot に渡すときに使う。
                const auto p=Subtract(point,e.center);
                // depth は 深度を保持し、条件を満たすか判定するために使う。
                const float depth=e.CameraDistance()-Dot(p,e.outward);

                if(e.perspective && (depth<.5f || depth>24000.f))return false;
                // scale は 倍率を保持し、ImVec2 に渡すときに使う。
                const float scale=size.y/(2*e.span)*(e.perspective?e.CameraDistance()/depth:1.f);
                marker=ImVec2(at.x+size.x*.5f+Dot(p,e.right)*scale,at.y+size.y*.5f-Dot(p,e.up)*scale);
                return true;
            };

            // e.anchorsの要素数分を順に処理する。各回で Circle_Filledを加える。Textを加える。
            for(const auto& a:e.anchors)if(e.AnchorVisible(a))
            {
                // marker は markerを保持し、条件を満たすか判定するために使う。
                ImVec2 marker;

                if(!screen(a.point,marker))continue;
                draw->AddCircleFilled(marker,5,IM_COL32(150,228,255,255));
                // label は labelを保持し、AddText に渡すときに使う。
                const auto label=std::string(u8"中継 ")+std::to_string(a.index+1);
                draw->AddText(ImVec2(marker.x+8,marker.y-12),IM_COL32(190,238,255,255),label.c_str());
            }

            // e.placedObjectsの要素数分を順に処理する。各回で Circle_Filledを加える。Circleを加える。
            for(const auto& object:e.placedObjects)if(object.layer==e.layer)
            {
                if (e.pendingObject && object.id == e.pendingObject->id) continue;
                // marker は markerを保持し、条件を満たすか判定するために使う。
                ImVec2 marker;
                // asset は FindAsset から取得した asset。後続処理を続けられるか判定するために使う。
                const auto* asset=e.FindAsset(object.asset);

                if(!asset || !screen(object.point,marker))continue;
                // color は 色を保持し、AddCircleFilled に渡すときに使う。
                const ImU32 color=asset->kind=="enemy"?IM_COL32(255,171,155,255):
                    asset->kind=="mining"?IM_COL32(255,224,160,255):
                    asset->kind=="facility"?IM_COL32(182,217,255,255):IM_COL32(183,247,231,255);
                // radius は 半径を保持し、AddCircleFilled に渡すときに使う。
                const float radius=e.activeObject==object.id?7.f:5.f;
                draw->AddCircleFilled(marker,radius,color);
                draw->AddCircle(marker,radius,IM_COL32(21,43,54,255));
                // label は labelを保持し、AddText に渡すときに使う。
                const ImVec2 label(marker.x+8,marker.y-12);
                draw->AddText(ImVec2(label.x+1,label.y+1),IM_COL32(21,43,54,255),asset->label.c_str());
                draw->AddText(label,color,asset->label.c_str());
            }

            // e.roadPointsの要素数分を順に処理する。各回で Circle_Filledを加える。線を加える。
            for(size_t i=0;i<e.roadPoints.size();++i)
            {
                // marker は markerを保持し、条件を満たすか判定するために使う。
                ImVec2 marker;

                if(!screen(e.roadPoints[i],marker))continue;
                draw->AddCircleFilled(marker,4,IM_COL32(255,223,162,255));
                // previous は 直前を保持し、条件を満たすか判定するために使う。
                ImVec2 previous;

                if(i && screen(e.roadPoints[i-1],previous))draw->AddLine(previous,marker,IM_COL32(255,223,162,255),2);
            }

            // dx は dxを保持し、条件を満たすか判定するために使う。 dy は dyを保持し、条件を満たすか判定するために使う。
            const float dx=io.MousePos.x-e.pressPosition.x,dy=io.MousePos.y-e.pressPosition.y;

            if(ImGui::IsMouseDown(ImGuiMouseButton_Left) && dx*dx+dy*dy>=16)e.editClick=false;
            if(ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && e.editClick && dx*dx+dy*dy<16)
                e.EditAt(cursorX, cursorY);
            if(ImGui::IsMouseReleased(ImGuiMouseButton_Left))e.editClick=false;
        }
    }

    ImGui::EndChild();
    ImGui::End();
    e.DrawAssetsWindow();
}
