#include "NarakuGameSession.h"

#include "SceneNaraku.h"

// Instance()を処理する。
NarakuGameSession& NarakuGameSession::Instance()
{
    // instance は instanceを保持し、処理結果として呼び出し元へ返す。
    static NarakuGameSession instance;
    return instance;
}

// NarakuGameSession が破棄されるときに保持している状態を終了する。
NarakuGameSession::~NarakuGameSession()
{
    Shutdown();
}

// Runtime()を取得する。
SceneNaraku& NarakuGameSession::GetRuntime()
{
    if (m_runtime == nullptr)
    {
        m_runtime = new SceneNaraku();
    }

    return *m_runtime;
}

// 保存が存在するか判定する。
bool NarakuGameSession::HasSave() const
{
    return SceneNaraku::HasSavedProgress(true);
}

// Loadingを開始する。
void NarakuGameSession::BeginLoading(bool loadExisting, bool webTerrainTrial)
{
    m_loadingRuntime = new SceneNaraku(SceneNaraku::Initialization::Deferred);
    m_loadExisting = loadExisting;
    m_loadingRuntime->m_webCampaign = !webTerrainTrial;
    m_loadingStage = 0;
}

// Initial_Visualsを読み込む。Initial_Modelsを読み込む。
NarakuGameSession::LoadingResult NarakuGameSession::AdvanceLoading()
{
    // (m_loadingStage++) に応じて 0 と 1 と 2 と 既定値 などの処理を振り分ける。
    switch (m_loadingStage)
    {
    case 0:
        m_loadingRuntime->BeginWebTerrainTrial();
        m_loadingRuntime->LoadInitialVisuals();
        ++m_loadingStage;
        return LoadingResult::Pending;
    case 1: ++m_loadingStage; m_loadingRuntime->LoadInitialModels(); return LoadingResult::Pending;
    case 2: ++m_loadingStage; m_loadingRuntime->InitializeProgressAndWorld(false, true); return LoadingResult::Pending;
    default: break;
    }

    const auto result = m_loadingRuntime->AdvanceWebTerrainTrial();
    if (result == SceneNaraku::WebTerrainLoadStatus::Pending) return LoadingResult::Pending;
    if (result == SceneNaraku::WebTerrainLoadStatus::Failed ||
        (m_loadingRuntime->m_webCampaign && !m_loadingRuntime->FinishWebCampaignLoading(m_loadExisting)))
    {
        delete m_loadingRuntime;
        m_loadingRuntime = nullptr;
        return LoadingResult::Failed;
    }

    // 新しいチェックポイントを確定した後に、前の本編の終了処理で上書きしない。
    if (m_runtime && m_runtime->m_webCampaign) m_runtime->m_progressReady = false;
    delete m_runtime;
    m_runtime = m_loadingRuntime;
    m_loadingRuntime = nullptr;
    ++m_loadingStage;
    return LoadingResult::Ready;
}

// Loading 進行状況を取得する。
float NarakuGameSession::GetLoadingProgress() const
{
    return static_cast<float>(m_loadingStage) / 4.0f;
}

// 不要になったオブジェクトを解放する。実行時を更新する。
void NarakuGameSession::Shutdown()
{
    delete m_runtime;
    m_runtime = nullptr;

    if (m_loadingRuntime != nullptr) m_loadingRuntime->m_progressReady = false;
    delete m_loadingRuntime;
    m_loadingRuntime = nullptr;
}
