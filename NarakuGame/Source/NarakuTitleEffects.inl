    // cameraSpeed は カメラ 速度を保持し、read に渡すときに使う。 fogStrength は fogStrengthを保持し、read に渡すときに使う。 waveStrength は waveStrengthを保持し、read に渡すときに使う。 particleAmount は particleAmountを保持し、read に渡すときに使う。
    float cameraSpeed=1, fogStrength=1, waveStrength=1, particleAmount=1;
    // masterVolume は masterVolumeを保持し、read に渡すときに使う。 ambientVolume は ambientVolumeを保持し、read に渡すときに使う。 effectVolume は effectVolumeを保持し、read に渡すときに使う。
    float masterVolume=0.6f, ambientVolume=0.55f, effectVolume=0.65f;
    // shadows は shadowsのフラグ。対象の状態を表すために使う。 audioAvailable は audioAvailableのフラグ。対象の状態を表すために使う。
    bool shadows=true, audioAvailable=false;
    // camp は campを保持し、Quad に渡すときに使う。
    XMFLOAT3 camp={25,0,0};
    // physicsRemainder は physicsRemainderを保持し、条件を満たすか判定するために使う。 physicsTime は physics 時間を保持し、float に渡すときに使う。
    double physicsRemainder=0, physicsTime=0;
    static constexpr int FlagColumns = 16;
    static constexpr int FlagRows = 10;
    static constexpr double FlagStep = 1.0 / 120.0;
    static constexpr int FlagMaxSubsteps = 8;
    double flagRemainder = 0, flagTime = 0;
    uint32_t flagWindState = 1;
    struct MassPoint { /* rest は restを保持し、XMLoadFloat3 に渡すときに使う。 position は 位置を保持し、sin に渡すときに使う。 velocity は 速度を保持し、XMLoadFloat3 に渡すときに使う。 */ XMFLOAT3 rest,position,velocity; /* fixed は fixedのフラグ。条件分岐の切り替えに使う。 */ bool fixed; };
    struct Spring { /* a は aを保持し、配列や一覧の参照位置を指定する。 b は bを保持し、配列や一覧の参照位置を指定する。 */ int a,b; /* length は 長さを保持し、条件を満たすか判定するために使う。 */ float length,stiffness; };
    // cloth は clothを保持し、XMLoadFloat3 に渡すときに使う。 rope は ロープを保持し、StepPhysics に渡すときに使う。
    std::vector<MassPoint> cloth,rope;
    std::vector<MassPoint> logoFlags[2];
    uint32_t logoFlagWindStates[2] = {2, 3};
    // clothSprings は clothSpringsを保持し、StepPhysics に渡すときに使う。 ropeSprings は ロープ Springsを保持し、StepPhysics に渡すときに使う。
    std::vector<Spring> clothSprings,ropeSprings;
    // shadowShader は shadow シェーダーを保持し、CreateVertexShader に渡すときに使う。
    ComPtr<ID3D11VertexShader> shadowShader;
    // shadowTexture は shadow テクスチャを保持し、条件を満たすか判定するために使う。 environment は 環境を保持し、CreateTexture2D に渡すときに使う。 depthCopy は 深度 Copyを保持し、CopyResource に渡すときに使う。
    ComPtr<ID3D11Texture2D> shadowTexture,environment,depthCopy;
    // shadowView は shadow ビューを保持し、CreateDepthStencilView に渡すときに使う。
    ComPtr<ID3D11DepthStencilView> shadowView;
    // shadowImage は shadowImageを保持し、CreateShaderResourceView に渡すときに使う。 environmentImage は 環境 Imageを保持し、CreateShaderResourceView に渡すときに使う。 depthImage は 深度 Imageを保持し、PSSetShaderResources に渡すときに使う。
    ComPtr<ID3D11ShaderResourceView> shadowImage,environmentImage,depthImage;
    // shadowRaster は shadowRasterを保持し、条件を満たすか判定するために使う。
    ComPtr<ID3D11RasterizerState> shadowRaster;
    // comparisonSampler は comparisonSamplerを保持し、条件を満たすか判定するために使う。 environmentSampler は 環境 Samplerを保持し、条件を満たすか判定するために使う。
    ComPtr<ID3D11SamplerState> comparisonSampler,environmentSampler;
    // transparentDepth は transparent 深度を保持し、条件を満たすか判定するために使う。
    ComPtr<ID3D11DepthStencilState> transparentDepth;
    // alphaBlend は alphaBlendを保持し、条件を満たすか判定するために使う。 addBlend は addBlendを保持し、条件を満たすか判定するために使う。
    ComPtr<ID3D11BlendState> alphaBlend,addBlend;
    // dynamicVertices は dynamic 頂点一覧を保持し、条件を満たすか判定するために使う。
    ComPtr<ID3D11Buffer> dynamicVertices;
    // audio は audioを保持し、条件を満たすか判定するために使う。
    ComPtr<IXAudio2> audio;
    // mastering は masteringを保持し、条件を満たすか判定するために使う。
    IXAudio2MasteringVoice* mastering=nullptr;
    // ambientVoice は ambientVoiceを保持し、条件を満たすか判定するために使う。
    IXAudio2SourceVoice* ambientVoice=nullptr;
    // confirmVoice は confirmVoiceを保持し、条件を満たすか判定するために使う。
    IXAudio2SourceVoice* confirmVoice=nullptr;
    // ambientSamples は ambientSamplesを保持し、条件を満たすか判定するために使う。
    std::vector<unsigned char> ambientSamples;
    // confirmSamples は confirmSamplesの一覧。対応する要素を取り出すときや順番に処理するときに使う。
    std::vector<short> confirmSamples;
    /// @brief Impl が破棄されるときに保持している状態を終了する。
    ~Impl() {
        if(ambientVoice)ambientVoice->DestroyVoice();
        if(confirmVoice)confirmVoice->DestroyVoice();
        if(mastering)mastering->DestroyVoice();
    }

    /// @brief 設定を読み込む。
    void LoadSettings() {
        // path は パスを保持し、GetPrivateProfileStringA に渡すときに使う。
        const char* path=".\\Assets\\Config\\User\\title.ini";
        const auto read=[&](const char* key,float value,float low,float high){
            // text は テキストを保持し、処理結果として呼び出し元へ返す。
            char text[64]={}; GetPrivateProfileStringA("Title",key,"",text,64,path);

            if(!text[0])return value;
            // end は 終了を保持し、処理結果として呼び出し元へ返す。
            char* end=nullptr; /* parsed は strtof から取得した parsed。処理結果として呼び出し元に返す。 */ float parsed=strtof(text,&end);
            return end!=text && *end==0 && std::isfinite(parsed)?(std::max)(low,(std::min)(high,parsed)):value;
        };
        masterVolume=read("MasterVolume",masterVolume,0,1);
        ambientVolume=read("AmbientVolume",ambientVolume,0,1);
        effectVolume=read("EffectVolume",effectVolume,0,1);
        cameraSpeed=read("CameraSpeed",cameraSpeed,0.25f,2);
        fogStrength=read("Fog",fogStrength,0,2);
        waveStrength=read("Waves",waveStrength,0,2);
        particleAmount=read("Particles",particleAmount,0,1);
        shadows=read("Shadows",1,0,1)>=0.5f;
    }

    /// @brief 設定を保存する。
    bool SaveSettings() {
        CreateDirectoryA("Assets/Config",nullptr); CreateDirectoryA("Assets/Config/User",nullptr);
        // keys は keysを保持し、WritePrivateProfileStringA に渡すときに使う。
        const char* keys[]={"MasterVolume","AmbientVolume","EffectVolume","CameraSpeed","Fog","Waves","Particles","Shadows"};
        // values は valuesを保持し、sprintf_s に渡すときに使う。
        const float values[]={masterVolume,ambientVolume,effectVolume,cameraSpeed,fogStrength,waveStrength,particleAmount,shadows?1.0f:0.0f};
        // success は successのフラグ。判定結果として呼び出し元に返す。
        bool success=true;

        // iが8未満の範囲を順に処理する。各回で sprintf_sを処理する。successを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for(int i=0;i<8;i++){/* value は 値を保持し、sprintf_s に渡すときに使う。 */ char value[32]; sprintf_s(value,"%.4f",values[i]); success=WritePrivateProfileStringA("Title",keys[i],value,".\\Assets\\Config\\User\\title.ini")!=0 && success;}
        return success;
    }

    /// @brief Volumeを反映する。
    void ApplyVolume(){if(mastering)mastering->SetVolume(masterVolume); if(ambientVoice)ambientVoice->SetVolume(ambientVolume); if(confirmVoice)confirmVoice->SetVolume(effectVolume);}
    /// @brief Audioを初期化する。
    void InitializeAudio() {
        if(FAILED(XAudio2Create(&audio))||FAILED(audio->CreateMasteringVoice(&mastering)))return;
        // file は ファイルを保持し、条件を満たすか判定するために使う。
        std::ifstream file("Assets/Title/Audio/ambient-loop.wav",std::ios::binary);
        // riff は riffを保持し、条件を満たすか判定するために使う。
        char riff[12]; if(!file.read(riff,12)||memcmp(riff,"RIFF",4)||memcmp(riff+8,"WAVE",4))return;
        // format は 形式を保持し、条件を満たすか判定するために使う。
        WAVEFORMATEX format={};
        // tag は tagを保持し、条件を満たすか判定するために使う。
        char tag[4]; /* bytes は bytesを保持し、条件を満たすか判定するために使う。 */ uint32_t bytes=0;

        // 条件 (file.read(tag,4)&&file.read(reinterpret_cast<char*>(&bytes),4)) を満たす間繰り返す。各回で seekgを処理する。resizeを処理する。
        while(file.read(tag,4)&&file.read(reinterpret_cast<char*>(&bytes),4)){
            if(bytes>64*1024*1024)return;
            if(!memcmp(tag,"fmt ",4)){
                if(bytes<16)return;
                if(!file.read(reinterpret_cast<char*>(&format),16))return;
                file.seekg(bytes-16,std::ios::cur);
            }else if(!memcmp(tag,"data",4)){
                ambientSamples.resize(bytes); if(!file.read(reinterpret_cast<char*>(ambientSamples.data()),bytes))return;
            }else file.seekg(bytes,std::ios::cur);

            if(bytes&1)file.seekg(1,std::ios::cur);
        }

        if(format.wFormatTag!=WAVE_FORMAT_PCM||format.wBitsPerSample!=16||format.nChannels!=2||
            format.nSamplesPerSec!=44100||format.nBlockAlign!=4||ambientSamples.empty())return;
        if(FAILED(audio->CreateSourceVoice(&ambientVoice,&format)))return;
        // buffer は バッファを保持し、条件を満たすか判定するために使う。
        XAUDIO2_BUFFER buffer={};buffer.AudioBytes=static_cast<UINT32>(ambientSamples.size());buffer.pAudioData=ambientSamples.data();buffer.LoopCount=XAUDIO2_LOOP_INFINITE;

        if(FAILED(ambientVoice->SubmitSourceBuffer(&buffer)))return;
        // mono は monoを保持し、条件を満たすか判定するために使う。
        WAVEFORMATEX mono={WAVE_FORMAT_PCM,1,44100,88200,2,16,0};
        confirmSamples.resize(22050);

        // confirmSamplesの要素数分を順に処理する。各回で confirmSamples[i]を更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for(size_t i=0;i<confirmSamples.size();i++){
            // t は tを保持し、sin に渡すときに使う。
            const double t=double(i)/44100;
            // value は 値を保持し、関連する処理で状態や値を参照するために使う。
            const double value=(sin(t*XM_2PI*220)+0.45*sin(t*XM_2PI*593)+0.2*sin(t*XM_2PI*937))*exp(-t*12)*(std::min)(1.0,t*200);
            confirmSamples[i]=static_cast<short>(value*11000);
        }

        if(FAILED(audio->CreateSourceVoice(&confirmVoice,&mono)))return;
        ApplyVolume();
        audioAvailable=SUCCEEDED(ambientVoice->Start());
    }

    /// @brief Stopを処理する。Flush 元 Buffersを処理する。
    void Confirm() {
        if(!confirmVoice)return;
        confirmVoice->Stop(); confirmVoice->FlushSourceBuffers();
        // buffer は バッファを保持し、SubmitSourceBuffer に渡すときに使う。
        XAUDIO2_BUFFER buffer={}; buffer.AudioBytes=static_cast<UINT32>(confirmSamples.size()*2);buffer.pAudioData=reinterpret_cast<BYTE*>(confirmSamples.data());buffer.Flags=XAUDIO2_END_OF_STREAM;
        confirmVoice->SubmitSourceBuffer(&buffer);confirmVoice->Start();
    }

    /// @brief XMStoreFloat3を処理する。push_backを処理する。
    static void Triangle(std::vector<TitleVertex>& out,XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT4 color){
        // n は nを保持し、XMStoreFloat3 に渡すときに使う。
        XMFLOAT3 n;XMStoreFloat3(&n,XMVector3Normalize(XMVector3Cross(XMLoadFloat3(&b)-XMLoadFloat3(&a),XMLoadFloat3(&c)-XMLoadFloat3(&a))));
        out.push_back({a,n,color});out.push_back({b,n,color});out.push_back({c,n,color});
    }

    /// @brief 三角形を処理する。
    static void Quad(std::vector<TitleVertex>& out,XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d,XMFLOAT4 color){Triangle(out,a,b,c,color);Triangle(out,a,c,d,color);}
    /// @brief Quadを処理する。
    static void Box(std::vector<TitleVertex>& out,XMFLOAT3 lo,XMFLOAT3 hi,XMFLOAT4 color){
        Quad(out,{lo.x,lo.y,lo.z},{lo.x,hi.y,lo.z},{hi.x,hi.y,lo.z},{hi.x,lo.y,lo.z},color);
        Quad(out,{lo.x,lo.y,hi.z},{hi.x,lo.y,hi.z},{hi.x,hi.y,hi.z},{lo.x,hi.y,hi.z},color);
        Quad(out,{lo.x,lo.y,lo.z},{lo.x,lo.y,hi.z},{lo.x,hi.y,hi.z},{lo.x,hi.y,lo.z},color);
        Quad(out,{hi.x,lo.y,lo.z},{hi.x,hi.y,lo.z},{hi.x,hi.y,hi.z},{hi.x,lo.y,hi.z},color);
        Quad(out,{lo.x,hi.y,lo.z},{lo.x,hi.y,hi.z},{hi.x,hi.y,hi.z},{hi.x,hi.y,lo.z},color);
        Quad(out,{lo.x,lo.y,lo.z},{hi.x,lo.y,lo.z},{hi.x,lo.y,hi.z},{lo.x,lo.y,hi.z},color);
    }

    /// @brief Propsを加える。
    bool AddProps(std::vector<TitleVertex>& mesh,std::vector<uint32_t>& meshIndices){
        // ground は groundを保持し、条件を満たすか判定するために使う。
        float ground=-1000;

        // meshIndicesの要素数分を順に処理する。各回で groundを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for(size_t i=0;i<meshIndices.size();i+=3){
            const auto a=mesh[meshIndices[i]].position,b=mesh[meshIndices[i+1]].position,c=mesh[meshIndices[i+2]].position;
            // den は denを保持し、条件を満たすか判定するために使う。
            const float den=(b.z-c.z)*(a.x-c.x)+(c.x-b.x)*(a.z-c.z);

            if(fabs(den)<1e-7f)continue;
            // u は uを保持し、条件を満たすか判定するために使う。
            const float u=((b.z-c.z)*(camp.x-c.x)+(c.x-b.x)*(camp.z-c.z))/den;
            // v は vを保持し、条件を満たすか判定するために使う。
            const float v=((c.z-a.z)*(camp.x-c.x)+(a.x-c.x)*(camp.z-c.z))/den;

            if(u>=0&&v>=0&&u+v<=1)ground=(std::max)(ground,u*a.y+v*b.y+(1-u-v)*c.y);
        }

        if(ground==-1000)return false; camp.y=ground+0.25f;
        // file は ファイルを保持し、条件を満たすか判定するために使う。
        std::ifstream file("Assets/Title/props.nmesh",std::ios::binary|std::ios::ate);

        if(!file)return false; /* length は uint64_t から取得した 長さ。後続処理を続けられるか判定するために使う。 */ const uint64_t length=uint64_t(file.tellg());file.seekg(0);
        // header は headerを保持し、条件を満たすか判定するために使う。
        uint32_t header[4];if(!file.read(reinterpret_cast<char*>(header),16)||memcmp(header,"NTTL",4)||header[1]!=1||header[2]>100000||header[3]>300000||header[3]%3||length!=16+uint64_t(header[2])*40+uint64_t(header[3])*4)return false;
        std::vector<TitleVertex> props(header[2]);std::vector<uint32_t> ids(header[3]);

        if(!file.read(reinterpret_cast<char*>(props.data()),props.size()*40)||!file.read(reinterpret_cast<char*>(ids.data()),ids.size()*4))return false;
        const uint32_t base=static_cast<uint32_t>(mesh.size());

        // propsの要素数分を順に処理する。各回で p.position.xを更新する。p.position.yを更新する。
        for(auto& p:props){p.position.x+=camp.x;p.position.y+=camp.y;p.position.z+=camp.z;mesh.push_back(p);}
        // idsの要素数分を順に処理する。各回で push_backを処理する。
        for(auto index:ids){if(index>=props.size())return false;meshIndices.push_back(base+index);}
        // platform は platformを保持し、Quad に渡すときに使う。
        std::vector<TitleVertex> platform;
        Quad(platform,{camp.x-5,camp.y,camp.z-4},{camp.x-5,camp.y,camp.z+4},{camp.x+5,camp.y,camp.z+4},{camp.x+5,camp.y,camp.z-4},{0.3f,0.24f,0.18f,1});
        // timber は timberを保持し、Box に渡すときに使う。
        const XMFLOAT4 timber={0.25f,0.19f,0.12f,1};
        Box(platform,{camp.x-4.08f,camp.y,camp.z-0.08f},{camp.x-3.92f,camp.y+5.2f,camp.z+0.08f},timber);
        Box(platform,{camp.x-5.08f,camp.y,camp.z+1.92f},{camp.x-4.92f,camp.y+4.1f,camp.z+2.08f},timber);

        // {-1,1}の要素数分を順に処理する。各回で ボックスを処理する。
        for(int x:{-1,1})for(int z:{-1,1})Box(platform,{camp.x+x*4.7f-0.15f,ground-2,camp.z+z*3.7f-0.15f},{camp.x+x*4.7f+0.15f,camp.y,camp.z+z*3.7f+0.15f},timber);
        // stone は stoneを保持し、Box に渡すときに使う。
        const XMFLOAT4 stone={0.43f,0.43f,0.37f,1};
        Box(platform,{camp.x+1.9f,camp.y,camp.z-3.1f},{camp.x+2,camp.y+0.16f,camp.z-0.34f},stone);
        Box(platform,{camp.x+4.56f,camp.y,camp.z-3.1f},{camp.x+4.66f,camp.y+0.16f,camp.z-0.34f},stone);
        Box(platform,{camp.x+2,camp.y,camp.z-3.1f},{camp.x+4.56f,camp.y+0.16f,camp.z-3},stone);
        Box(platform,{camp.x+2,camp.y,camp.z-0.44f},{camp.x+4.56f,camp.y+0.16f,camp.z-0.34f},stone);

        // platformの要素数分を順に処理する。各回で push_backを処理する。
        for(const auto& p:platform){meshIndices.push_back(static_cast<uint32_t>(mesh.size()));mesh.push_back(p);}
        return true;
    }

    /// @brief Physicsを初期化する。
    void InitializePhysics(){
        for (int y = 0; y < FlagRows; ++y)
            for (int x = 0; x < FlagColumns; ++x)
            {
                const XMFLOAT3 rest{camp.x - 4 + x * 0.22f, camp.y + 5 - y * 0.22f, camp.z};
                cloth.push_back({rest, rest, {}, x == 0});
            }
        const auto connect = [&](int first, int second) {
            const float length = XMVectorGetX(XMVector3Length(
                XMLoadFloat3(&cloth[first].rest) - XMLoadFloat3(&cloth[second].rest)));
            clothSprings.push_back({first, second, length, 110.0f});
        };

        for (int y = 0; y < FlagRows; ++y)
            for (int x = 0; x < FlagColumns; ++x)
            {
                const int i = y * FlagColumns + x;

                if (x + 1 < FlagColumns) connect(i, i + 1);
                if (y + 1 < FlagRows) connect(i, i + FlagColumns);
                if (x + 1 < FlagColumns && y + 1 < FlagRows)
                {
                    connect(i, i + FlagColumns + 1);
                    connect(i + 1, i + FlagColumns);
                }
            }
        for (auto& flag : logoFlags) flag = cloth;
        // iが12未満の範囲を順に処理する。各回で push_backを処理する。
        for(int i=0;i<12;i++){XMFLOAT3 p={camp.x-5,camp.y+4-i*0.3f,camp.z+2};rope.push_back({p,p,{},i==0});if(i)ropeSprings.push_back({i-1,i,0.3f,170});}
    }

    void StepFlag(std::vector<MassPoint>& points, uint32_t& windState, float windPhase, float dt)
    {
        constexpr float mass = 1.5f;
        constexpr float drag = 1.0f;
        XMVECTOR forces[FlagColumns * FlagRows]{};
        const auto turbulence = [&]() {
            windState = windState * 1664525u + 1013904223u;
            return (static_cast<float>(windState >> 24) / 255.0f - 0.5f) * 0.8f;
        };

        for (size_t i = 0; i < points.size(); ++i)
        {
            const auto& point = points[i];

            if (point.fixed) continue;
            const float phase = windPhase - (point.rest.x - points.front().rest.x) * 1.8f;
            const float windX = 1.4f + turbulence();
            const float windY = 0.3f + turbulence();
            const float windZ = 1.3f + 1.1f * std::sin(phase) + turbulence();
            forces[i] = XMVectorSet(windX, mass * -0.98f + windY, windZ, 0) -
                XMLoadFloat3(&point.velocity) * drag;
        }

        for (const auto& spring : clothSprings)
        {
            const auto delta = XMLoadFloat3(&points[spring.b].position) - XMLoadFloat3(&points[spring.a].position);
            const float lengthSquared = XMVectorGetX(XMVector3LengthSq(delta));

            if (lengthSquared <= 0.000001f) continue;
            const float length = std::sqrt(lengthSquared);
            const auto force = delta * (spring.stiffness * (length - spring.length) / length);
            forces[spring.a] += force;
            forces[spring.b] -= force;
        }

        for (size_t i = 0; i < points.size(); ++i)
        {
            auto& point = points[i];

            if (point.fixed) continue;
            const auto velocity = XMLoadFloat3(&point.velocity) + forces[i] * (dt / mass);
            XMStoreFloat3(&point.velocity, velocity);
            XMStoreFloat3(&point.position, XMLoadFloat3(&point.position) + velocity * dt);
        }
    }

    /// @brief force[i]を更新する。force[spring.a]を更新する。
    void StepPhysics(std::vector<MassPoint>& points,const std::vector<Spring>& springs,float dt){
        // force は forceの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<XMVECTOR> force(points.size(),XMVectorSet(0,-0.8f,0,0));

        // pointsの要素数分を順に処理する。各回で force[i]を更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for(size_t i=0;i<points.size();i++)force[i]+=XMVectorSet(0.25f,0,1.2f+0.5f*sin(float(physicsTime)*2.3f+points[i].position.x),0);
        // springsの要素数分を順に処理する。各回で force[spring.a]を更新する。force[spring.b]を更新する。
        for(const auto& spring:springs){/* delta は 差分を保持し、XMVector3Length に渡すときに使う。 */ const auto delta=XMLoadFloat3(&points[spring.b].position)-XMLoadFloat3(&points[spring.a].position);/* length は XMVectorGetX から取得した 長さ。後続処理を続けられるか判定するために使う。 */ const float length=XMVectorGetX(XMVector3Length(delta));if(length<1e-6f)continue;const auto f=delta*(spring.stiffness*(length-spring.length)/length);force[spring.a]+=f;force[spring.b]-=f;}
        // pointsの要素数分を順に処理する。各回で XMStoreFloat3を処理する。
        for(size_t i=0;i<points.size();i++){if(points[i].fixed)continue;auto velocity=(XMLoadFloat3(&points[i].velocity)+force[i]*dt)*expf(-2.0f*dt);XMStoreFloat3(&points[i].velocity,velocity);XMStoreFloat3(&points[i].position,XMLoadFloat3(&points[i].position)+velocity*dt);}
    }

    /// @brief Physicsの状態を進める。
    void UpdatePhysics(float dt){
        physicsRemainder+=(std::min)(0.1f,dt);

        // 条件 (physicsRemainder>=1.0/240) を満たす間繰り返す。各回で physics 時間を更新する。ステップ Physicsを処理する。
        while(physicsRemainder>=1.0/240){physicsTime+=1.0/240;StepPhysics(rope,ropeSprings,1.0f/240);physicsRemainder-=1.0/240;}

        flagRemainder += (std::min)(static_cast<double>(dt), FlagStep * FlagMaxSubsteps);

        for (int step = 0; step < FlagMaxSubsteps && flagRemainder >= FlagStep; ++step)
        {
            flagTime += FlagStep;
            const float phase = static_cast<float>(flagTime) * 3.0f;
            const float dt = static_cast<float>(FlagStep);
            StepFlag(cloth, flagWindState, phase, dt);
            const float logoPhase = static_cast<float>(flagTime) * 3.5f;
            ApplyLogoPull(dt);
            StepFlag(logoFlags[0], logoFlagWindStates[0], logoPhase, dt);
            StepFlag(logoFlags[1], logoFlagWindStates[1], logoPhase + XM_PIDIV2, dt);
            flagRemainder -= FlagStep;
        }
    }

    static constexpr float TitleFrameColumns[] = {0.0f, 241.0f, 358.0f, 1824.0f, 1942.0f, 2172.0f};
    static constexpr float TitleFrameHeight = 724.0f;
    static constexpr float LogoFlagTop = 480.0f, LogoFlagBottom = 710.0f;

    struct LogoFlagHit { int flag = -1; float x = 0, y = 0; };
    struct LogoFlagGrab
    {
        LogoFlagHit hit;
        int point = 0;
        ImVec2 origin;
        XMFLOAT3 position, target;
        bool pulling = false;
    } logoGrab{};

    LogoFlagHit FindLogoFlag(ImVec2 mouse, ImVec2 topLeft, ImVec2 size) const
    {
        // 元画像のピクセル座標で当たりを定義し、表示サイズの違いと布の横揺れを補正する。
        const float clickedX = (mouse.x - topLeft.x) / size.x * TitleFrameColumns[5];
        const float clickedY = (mouse.y - topLeft.y) / size.y * TitleFrameHeight;

        if (clickedY < 392.0f || clickedY > 662.0f || logoFlags[0].empty()) return {};

        for (int flag = 0; flag < 2; ++flag)
        {
            auto& points = logoFlags[flag];
            const float tip = (std::max)(0.0f, (clickedY - 550.0f) / 112.0f);
            const float center = flag == 0 ? 297.0f - 22.0f * tip : 1881.0f + 7.0f * tip;
            const float windY = (std::max)(clickedY, LogoFlagTop + 24.0f);
            const int row = static_cast<int>((windY - LogoFlagTop) / (LogoFlagBottom - LogoFlagTop) * (FlagColumns - 1));
            const auto& centerPoint = points[(FlagRows / 2) * FlagColumns + row];
            const float sway = 19.0f * std::tanh((centerPoint.position.z - centerPoint.rest.z) * 0.95f);
            const float localX = clickedX - (clickedY >= LogoFlagTop ? sway : 0.0f);

            if (std::fabs(localX - center) <= 39.0f - 30.0f * tip) return {flag, localX, windY};
        }
        return {};
    }

    void ApplyLogoGust(LogoFlagHit hit)
    {
        if (hit.flag < 0) return;
        auto& points = logoFlags[hit.flag];
        const float x0 = TitleFrameColumns[1 + hit.flag * 2], x1 = TitleFrameColumns[2 + hit.flag * 2];
        for (int col = 0; col < FlagRows; ++col)
            for (int row = 1; row < FlagColumns; ++row)
            {
                auto& point = points[col * FlagColumns + row];
                const float dx = (x0 + (x1 - x0) * col / (FlagRows - 1) - hit.x) / 58.0f;
                const float dy = (LogoFlagTop + (LogoFlagBottom - LogoFlagTop) * row / (FlagColumns - 1) - hit.y) / 90.0f;
                const float weight = (std::max)(0.0f, 1.0f - dx * dx - dy * dy);
                point.velocity.z -= 15.0f * weight * weight;
                point.velocity.y += 3.0f * weight * weight;
            }
    }

    void BeginLogoGrab(LogoFlagHit hit, ImVec2 mouse)
    {
        if (hit.flag < 0) return;
        const float x0 = TitleFrameColumns[1 + hit.flag * 2], x1 = TitleFrameColumns[2 + hit.flag * 2];
        const int col = (std::max)(1, (std::min)(FlagRows - 2,
            static_cast<int>(std::lround((hit.x - x0) / (x1 - x0) * (FlagRows - 1)))));
        const int row = (std::max)(1, static_cast<int>(std::lround((hit.y - LogoFlagTop) /
            (LogoFlagBottom - LogoFlagTop) * (FlagColumns - 1))));
        const int index = col * FlagColumns + row;
        const auto position = logoFlags[hit.flag][index].position;
        logoGrab = {hit, index, mouse, position, position, false};
    }

    void MoveLogoGrab(ImVec2 mouse, ImVec2 size, bool startPull)
    {
        if (logoGrab.hit.flag < 0 || (!startPull && !logoGrab.pulling)) return;
        logoGrab.pulling = true;
        const float dx = (mouse.x - logoGrab.origin.x) * TitleFrameColumns[5] / size.x;
        const float dy = (mouse.y - logoGrab.origin.y) * TitleFrameHeight / size.y;
        logoGrab.target.z = logoGrab.position.z + (std::max)(-3.4f, (std::min)(3.4f, dx * 0.095f));
        logoGrab.target.y = logoGrab.position.y + (std::max)(-1.6f, (std::min)(1.6f, dy * 0.068f));
    }

    void EndLogoGrab(bool released)
    {
        // ドラッグや長押しに移行する前に離した場合だけ、クリックの突風を起こす。
        if (released && !logoGrab.pulling) ApplyLogoGust(logoGrab.hit);
        logoGrab = {};
    }

    void ApplyLogoPull(float dt)
    {
        if (!logoGrab.pulling) return;
        // 掴んだ点をポインターの目標位置にバネで引き寄せ、周囲の点には布のバネを通じて力を伝える。
        auto& point = logoFlags[logoGrab.hit.flag][logoGrab.point];
        point.velocity.z += ((logoGrab.target.z - point.position.z) * 220 - point.velocity.z * 17) * dt;
        point.velocity.y += ((logoGrab.target.y - point.position.y) * 220 - point.velocity.y * 17) * dt;
    }

    void UpdateLogoPointer(ImVec2 topLeft, ImVec2 size, bool enabled)
    {
        constexpr auto button = ImGuiMouseButton_Left;
        const auto& io = ImGui::GetIO();
        if (!enabled || io.AppFocusLost || !ImGui::IsMousePosValid())
        {
            EndLogoGrab(false);
            return;
        }
        const auto mouse = ImGui::GetMousePos();
        if (ImGui::IsMouseClicked(button) && ImGui::IsWindowHovered())
            BeginLogoGrab(FindLogoFlag(mouse, topLeft, size), mouse);
        if (ImGui::IsMouseDown(button))
            MoveLogoGrab(mouse, size, ImGui::IsMouseDragging(button) || io.MouseDownDuration[button] >= 0.25f);
        else
            EndLogoGrab(ImGui::IsMouseReleased(button));
    }

    void DrawTitleFrame(ImDrawList* draw, ImVec2 topLeft, ImVec2 size, ImU32 color) const
    {
        const auto texture = reinterpret_cast<ImTextureID>(frame.GetResource());

        if (!texture) return;

        // title_frame.png の赤い垂れ布が飾り枠から離れる位置から下だけを変形する。
        const auto& columns = TitleFrameColumns;
        constexpr float top = LogoFlagTop, bottom = LogoFlagBottom, imageHeight = TitleFrameHeight;
        const auto uv = [](float x, float y) { return ImVec2(x / TitleFrameColumns[5], y / TitleFrameHeight); };
        const auto position = [&](ImVec2 texcoord) {
            return ImVec2(topLeft.x + texcoord.x * size.x, topLeft.y + texcoord.y * size.y);
        };
        const auto drawRect = [&](float x0, float y0, float x1, float y1) {
            const auto a = uv(x0, y0), b = uv(x1, y1);
            draw->AddImage(texture, position(a), position(b), a, b, color);
        };

        if (logoFlags[0].empty())
        {
            drawRect(0, 0, columns[5], imageHeight);
            return;
        }

        drawRect(0, 0, columns[5], top);
        drawRect(0, bottom, columns[5], imageHeight);

        for (int i = 0; i < 5; i += 2)
            drawRect(columns[i], top, columns[i + 1], bottom);

        for (int flag = 0; flag < 2; ++flag)
        {
            const float x0 = columns[1 + flag * 2], x1 = columns[2 + flag * 2];
            ImVec2 texcoords[FlagColumns][FlagRows];
            ImVec2 vertices[FlagColumns][FlagRows];

            for (int row = 0; row < FlagColumns; ++row)
                for (int col = 0; col < FlagRows; ++col)
                {
                    const float across = static_cast<float>(col) / (FlagRows - 1);
                    const float down = static_cast<float>(row) / (FlagColumns - 1);
                    const float x = x0 + (x1 - x0) * across;
                    const float y = top + (bottom - top) * down;
                    const auto& point = logoFlags[flag][col * FlagColumns + row];
                    const float weight = (std::min)(1.0f, 5.0f * (std::min)(across, 1.0f - across)) *
                        (std::min)(1.0f, 5.0f * (1.0f - down));
                    texcoords[row][col] = uv(x, y);
                    const float sway = 19.0f * std::tanh((point.position.z - point.rest.z) * 0.95f);
                    const float lift = 8.0f * std::tanh((point.position.y - point.rest.y) * 0.67f);
                    vertices[row][col] = position(uv(x + sway * weight, y + lift * weight));
                }
            for (int row = 0; row + 1 < FlagColumns; ++row)
                for (int col = 0; col + 1 < FlagRows; ++col)
                    draw->AddImageQuad(texture, vertices[row][col], vertices[row][col + 1],
                        vertices[row + 1][col + 1], vertices[row + 1][col], texcoords[row][col],
                        texcoords[row][col + 1], texcoords[row + 1][col + 1], texcoords[row + 1][col], color);
        }
    }

    /// @brief Effectsを初期化する。
    bool InitializeEffects(){
        // device は GetDevice から取得した デバイス。後続処理を続けられるか判定するために使う。
        auto* device=GetDevice();
        // code は codeを保持し、ReadGameShaderBytecode に渡すときに使う。
        ComPtr<ID3DBlob> code;

        if (FAILED(ReadGameShaderBytecode(L"TitleShadow.vs.cso", &code)) ||
            FAILED(device->CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &shadowShader)))
            return false;
        // desc は descを保持し、条件を満たすか判定するために使う。
        D3D11_TEXTURE2D_DESC desc={};desc.Width=desc.Height=2048;desc.ArraySize=desc.MipLevels=1;desc.SampleDesc.Count=1;desc.Format=DXGI_FORMAT_R24G8_TYPELESS;desc.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;

        if(FAILED(device->CreateTexture2D(&desc,nullptr,&shadowTexture)))return false;
        // dsv は dsvを保持し、CreateDepthStencilView に渡すときに使う。
        D3D11_DEPTH_STENCIL_VIEW_DESC dsv={};dsv.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;dsv.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
        // srv は srvを保持し、CreateShaderResourceView に渡すときに使う。
        D3D11_SHADER_RESOURCE_VIEW_DESC srv={};srv.Format=DXGI_FORMAT_R24_UNORM_X8_TYPELESS;srv.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;srv.Texture2D.MipLevels=1;

        if(FAILED(device->CreateDepthStencilView(shadowTexture.Get(),&dsv,&shadowView))||FAILED(device->CreateShaderResourceView(shadowTexture.Get(),&srv,&shadowImage)))return false;
        // raster は rasterを保持し、条件を満たすか判定するために使う。
        D3D11_RASTERIZER_DESC raster={};raster.FillMode=D3D11_FILL_SOLID;raster.CullMode=D3D11_CULL_NONE;raster.DepthClipEnable=TRUE;raster.DepthBias=1000;raster.SlopeScaledDepthBias=1.5f;

        if(FAILED(device->CreateRasterizerState(&raster,&shadowRaster)))return false;
        // sampler は samplerを保持し、条件を満たすか判定するために使う。
        D3D11_SAMPLER_DESC sampler={};sampler.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_BORDER;sampler.BorderColor[0]=sampler.BorderColor[1]=sampler.BorderColor[2]=sampler.BorderColor[3]=1;sampler.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;sampler.MaxLOD=D3D11_FLOAT32_MAX;

        if(FAILED(device->CreateSamplerState(&sampler,&comparisonSampler)))return false;
        sampler.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;

        if(FAILED(device->CreateSamplerState(&sampler,&environmentSampler)))return false;
        // ds は dsを保持し、条件を満たすか判定するために使う。
        D3D11_DEPTH_STENCIL_DESC ds={};ds.DepthEnable=TRUE;ds.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;

        if(FAILED(device->CreateDepthStencilState(&ds,&transparentDepth)))return false;
        // blend は blendを保持し、条件を満たすか判定するために使う。
        D3D11_BLEND_DESC blend={};auto& b=blend.RenderTarget[0];b.BlendEnable=TRUE;b.SrcBlend=D3D11_BLEND_SRC_ALPHA;b.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;b.BlendOp=b.BlendOpAlpha=D3D11_BLEND_OP_ADD;b.SrcBlendAlpha=D3D11_BLEND_ONE;b.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;b.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;

        if(FAILED(device->CreateBlendState(&blend,&alphaBlend)))return false;b.DestBlend=D3D11_BLEND_ONE;
        if(FAILED(device->CreateBlendState(&blend,&addBlend)))return false;
        // buffer は バッファを保持し、条件を満たすか判定するために使う。
        D3D11_BUFFER_DESC buffer={};buffer.ByteWidth=16384*sizeof(TitleVertex);buffer.Usage=D3D11_USAGE_DYNAMIC;buffer.BindFlags=D3D11_BIND_VERTEX_BUFFER;buffer.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;

        if(FAILED(device->CreateBuffer(&buffer,nullptr,&dynamicVertices)))return false;
        // hdr は hdrを保持し、条件を満たすか判定するために使う。
        DirectX::ScratchImage hdr;/* metadata は metadataを保持し、条件を満たすか判定するために使う。 */ DirectX::TexMetadata metadata;

        if(FAILED(DirectX::LoadFromHDRFile(L"Assets/Title/Environment/forest_slope_1k.hdr",&metadata,hdr)))return false;
        // source は GetImage から取得した 元。後続処理を続けられるか判定するために使う。
        const auto* source=hdr.GetImage(0,0,0);if(!source||source->format!=DXGI_FORMAT_R32G32B32A32_FLOAT)return false;
        // pixels は pixelsの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::vector<XMFLOAT4> pixels(6*128*128);/* faces は 面一覧を保持し、条件を満たすか判定するために使う。 */ D3D11_SUBRESOURCE_DATA faces[6]={};

        // faceが6未満の範囲を順に処理する。各回で dを更新する。XMStoreFloat3を処理する。
        for(int face=0;face<6;face++){
            // yが128未満の範囲を順に処理する。各回で dを更新する。XMStoreFloat3を処理する。
            for(int y=0;y<128;y++)for(int x=0;x<128;x++){
                const float u=2*(x+0.5f)/128-1,v=2*(y+0.5f)/128-1;
                // d は dを保持し、XMStoreFloat3 に渡すときに使う。
                XMFLOAT3 d;switch(face){case 0:d={1,-v,-u};break;case 1:d={-1,-v,u};break;case 2:d={u,1,v};break;case 3:d={u,-1,-v};break;case 4:d={u,-v,1};break;default:d={-u,-v,-1};}
                XMStoreFloat3(&d,XMVector3Normalize(XMLoadFloat3(&d)));
                // longitude は longitudeを保持し、size_t に渡すときに使う。 latitude は latitudeを保持し、size_t に渡すときに使う。
                const float longitude=atan2f(d.z,d.x)/XM_2PI+0.5f,latitude=acosf((std::max)(-1.0f,(std::min)(1.0f,d.y)))/XM_PI;
                // sx は sxを保持し、配列や一覧の参照位置を指定する。
                const size_t sx=(std::min)(source->width-1,size_t(longitude*source->width)),sy=(std::min)(source->height-1,size_t(latitude*source->height));
                // row は 行を保持し、関連する処理で状態や値を参照するために使う。
                const auto* row=reinterpret_cast<const XMFLOAT4*>(source->pixels+sy*source->rowPitch);const auto c=row[sx];
                pixels[face*128*128+y*128+x]={c.x/(1+c.x),c.y/(1+c.y),c.z/(1+c.z),1};
            }

            faces[face].pSysMem=pixels.data()+face*128*128;faces[face].SysMemPitch=128*sizeof(XMFLOAT4);
        }

        desc.Width=desc.Height=128;desc.ArraySize=6;desc.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;desc.MiscFlags=D3D11_RESOURCE_MISC_TEXTURECUBE;

        if(FAILED(device->CreateTexture2D(&desc,faces,&environment))||FAILED(device->CreateShaderResourceView(environment.Get(),nullptr,&environmentImage)))return false;
        InitializePhysics();return InitializeCampLighting();
    }

    /// @brief Dynamicを描画する。
    bool DrawDynamic(const std::vector<TitleVertex>& data,FrameConstants& frameData,float pass){
        if(data.empty())return true;if(data.size()>16384)return false;
        // mapped は mappedを保持し、条件を満たすか判定するために使う。
        D3D11_MAPPED_SUBRESOURCE mapped;

        if(FAILED(context->Map(dynamicVertices.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return false;
        memcpy(mapped.pData,data.data(),data.size()*sizeof(TitleVertex));context->Unmap(dynamicVertices.Get(),0);
        // stride は strideを保持し、IASetVertexBuffers に渡すときに使う。 offset は オフセットを保持し、IASetVertexBuffers に渡すときに使う。
        UINT stride=sizeof(TitleVertex),offset=0;context->IASetVertexBuffers(0,1,dynamicVertices.GetAddressOf(),&stride,&offset);
        frameData.effect.y=pass;context->UpdateSubresource(constants.Get(),0,nullptr,&frameData,0,0);context->Draw(static_cast<UINT>(data.size()),0);return true;
    }

    /// @brief Effectsを描画する。
    bool DrawEffects(FrameConstants& frameData,XMVECTOR eye,XMVECTOR focus){
        // data は データを保持し、処理結果として呼び出し元へ返す。
        std::vector<TitleVertex> data;

        for (int y = 0; y + 1 < FlagRows; ++y)
            for (int x = 0; x + 1 < FlagColumns; ++x)
            {
                const int i = y * FlagColumns + x;
                Quad(data, cloth[i].position, cloth[i + 1].position,
                    cloth[i + FlagColumns + 1].position, cloth[i + FlagColumns].position, {0.55f, 0.14f, 0.09f, 1});
            }
        // iが12未満の範囲を順に処理する。各回で c.xを更新する。d.xを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for(int i=1;i<12;i++){/* a は aを保持し、処理結果として呼び出し元へ返す。 b は bを保持し、処理結果として呼び出し元へ返す。 */ auto a=rope[i-1].position,b=rope[i].position;/* c は cを保持し、Quad に渡すときに使う。 d は dを保持し、Quad に渡すときに使う。 */ auto c=b,d=a;c.x+=0.05f;d.x+=0.05f;Quad(data,a,b,c,d,{0.3f,0.23f,0.13f,1});}
        if(!DrawDynamic(data,frameData,6))return false;
        data.clear();
        // waterY は water Y座標を保持し、Quad に渡すときに使う。
        const float waterY=camp.y+0.07f;

        // yが64未満の範囲を順に処理する。各回で Quadを処理する。clearを処理する。
        for(int y=0;y<64;y++)for(int x=0;x<64;x++){
            // a は aを保持し、処理結果として呼び出し元へ返す。 b は bを保持し、処理結果として呼び出し元へ返す。
            const float a=camp.x+2+x*0.04f,b=camp.z-3+y*0.04f;
            Quad(data,{a,waterY,b},{a,waterY,b+0.04f},{a+0.04f,waterY,b+0.04f},{a+0.04f,waterY,b},{0.12f,0.35f,0.38f,-1});

            if(data.size()>=12000){if(!DrawDynamic(data,frameData,0))return false;data.clear();}
        }

        if(!DrawDynamic(data,frameData,0))return false;
        data.clear();
        // lantern は lanternを保持し、Quad に渡すときに使う。
        const auto lantern=rope.back().position;
        Quad(data,{lantern.x-0.15f,lantern.y-0.3f,lantern.z},{lantern.x+0.15f,lantern.y-0.3f,lantern.z},{lantern.x+0.15f,lantern.y,lantern.z},{lantern.x-0.15f,lantern.y,lantern.z},{0.5f,0.44f,0.3f,1});

        if(!DrawDynamic(data,frameData,7))return false;
        data.clear();
        AddCampGeometry(data);
        if (!DrawDynamic(data, frameData, 6) || !DrawCampLantern(frameData, lantern)) return false;
        // 不透明物の深度を別テクスチャへコピーし、半透明物の深度テストと交差部のフェードに使い分ける。
        context->OMSetRenderTargets(0,nullptr,nullptr);context->CopyResource(depthCopy.Get(),depth.Get());
        context->OMSetRenderTargets(1,targetView.GetAddressOf(),depthView.Get());context->PSSetShaderResources(2,1,depthImage.GetAddressOf());context->OMSetDepthStencilState(transparentDepth.Get(),0);
        context->OMSetBlendState(alphaBlend.Get(),nullptr,0xffffffff);
        data.clear();

        // 継続条件 layer>=0 を満たす間繰り返す。各回で Quadを処理する。
        for(int layer=3;layer>=0;layer--){float h=-5-layer*7.0f;Quad(data,{-22,h,-22},{-22,h,22},{22,h,22},{22,h,-22},{0.5f,0.66f,0.67f,0.38f*fogStrength});}
        if(!DrawDynamic(data,frameData,2))return false;
        // forward は XMVector3Normalize から取得した forward。XMVector3Cross に渡すときに使う。
        const auto forward=XMVector3Normalize(focus-eye);
        // right は XMVector3Normalize から取得した right。XMVector3Cross に渡すときに使う。
        const auto right=XMVector3Normalize(XMVector3Cross(XMVectorSet(0,1,0,0),forward));
        // up は XMVector3Cross から取得した up。XMStoreFloat3 に渡すときに使う。
        const auto up=XMVector3Cross(forward,right);
        struct Particle{/* p は pを保持し、XMLoadFloat3 に渡すときに使う。 */ XMFLOAT3 p;/* size は サイズを保持し、条件を満たすか判定するために使う。 */ float size;/* color は 色を作業値として保持し、処理中に更新する。 */ XMFLOAT4 color;/* distance は 距離を保持し、処理結果として呼び出し元へ返す。 */ float distance;};

        // passが5以下の範囲を順に処理する。各回で p.pを更新する。p.sizeを更新する。
        // pass は passを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for(int pass=3;pass<=5;pass++){
            // particles は particlesを保持し、sort に渡すときに使う。
            std::vector<Particle> particles;/* count は 件数を保持し、関連する処理で状態や値を参照するために使う。 */ const int count=static_cast<int>((pass==3?400:pass==4?120:200)*particleAmount);

            // iがcount未満の範囲を順に処理する。各回で p.pを更新する。p.sizeを更新する。
            // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for(int i=0;i<count;i++){
                // phase は fmodf から取得した phase。後続の計算や参照に使う。 age は float から取得した age。sinf に渡すときに使う。
                float phase=fmodf(i*0.618034f,1),age=float(std::fmod(effectsTime/35*(pass==3?2:pass==4?5:3)+i*0.137,1.0));
                // angle は 角度を保持し、cosf に渡すときに使う。
                float angle=phase*XM_2PI+age*2;
                // p は pを保持し、XMLoadFloat3 に渡すときに使う。
                Particle p={};

                if(pass==3){p.p={cosf(angle)*(4+phase*12),-45+age*55,sinf(angle)*(4+phase*12)};p.size=0.08f+phase*0.08f;p.color={1,0.35f,0.08f,sinf(age*XM_PI)*0.7f};}
                if(pass==4){/* a は aを保持し、処理結果として呼び出し元へ返す。 */ float a=(i%12)*XM_2PI/12;p.p={cosf(a)*25+age*3,6+age*9,sinf(a)*25+age*2};p.size=0.2f+age;p.color={0.54f,0.53f,0.48f,sinf(age*XM_PI)*0.16f};}
                if(pass==5){p.p={-30+age*60,3+phase*20,cosf(angle*3)*20};p.size=0.1f;p.color={0.36f,0.55f,0.18f,sinf(age*XM_PI)*0.65f};}
                p.distance=XMVectorGetX(XMVector3LengthSq(XMLoadFloat3(&p.p)-eye));particles.push_back(p);
            }

            std::sort(particles.begin(),particles.end(),[](const Particle& a,const Particle& b){return a.distance>b.distance;});
            data.clear();

            // particlesの要素数分を順に処理する。各回で XMStoreFloat3を処理する。push_backを処理する。
            for(const auto& p:particles){const int corners[]={0,1,2,0,2,3};const float u[]={-1,1,1,-1},v[]={-1,-1,1,1};for(int corner:corners){XMFLOAT3 point;XMStoreFloat3(&point,XMLoadFloat3(&p.p)+right*(u[corner]*p.size)+up*(v[corner]*p.size));data.push_back({point,{u[corner],v[corner],0},p.color});}}
            context->OMSetBlendState(pass==3?addBlend.Get():alphaBlend.Get(),nullptr,0xffffffff);

            if(!DrawDynamic(data,frameData,float(pass)))return false;
        }

        data.clear();

        // iが3未満の範囲を順に処理する。各回で XMStoreFloat3を処理する。push_backを処理する。
        for(int i=0;i<3;i++){
            // top は topを保持し、XMLoadFloat3 に渡すときに使う。 bottom は bottomを保持し、XMLoadFloat3 に渡すときに使う。
            const XMFLOAT3 top={12.0f+i*3,7,0},bottom={-4.0f+i*3,-24,4};
            // corners は cornersを保持し、XMStoreFloat3 に渡すときに使う。
            XMFLOAT3 corners[4];XMStoreFloat3(&corners[0],XMLoadFloat3(&top)-right*0.4f);XMStoreFloat3(&corners[1],XMLoadFloat3(&top)+right*0.4f);XMStoreFloat3(&corners[2],XMLoadFloat3(&bottom)+right*2);XMStoreFloat3(&corners[3],XMLoadFloat3(&bottom)-right*2);
            const int ids[]={0,1,2,0,2,3};const XMFLOAT3 uv[]={{-1,-1,0},{1,-1,0},{1,1,0},{-1,1,0}};

            // idsの要素数分を順に処理する。各回で push_backを処理する。
            for(int id:ids)data.push_back({corners[id],uv[id],{0.9f,0.8f,0.55f,0.06f*fogStrength}});
        }

        context->OMSetBlendState(addBlend.Get(),nullptr,0xffffffff);
        if (!DrawDynamic(data, frameData, 8)) return false;
        data.clear();
        AddCampSplash(data, right, up);
        context->OMSetBlendState(alphaBlend.Get(),nullptr,0xffffffff);
        return DrawDynamic(data, frameData, 10);
    }
