#include "SceneManager.h"

#include "NarakuGameSession.h"
#include "NarakuPresentationScenes.h"
#include "SceneNaraku.h"

// m_pScene は p シーンを保持し、条件を満たすか判定するために使う。
Scene* SceneManager::m_pScene = nullptr;
// m_current は 現在を保持し、条件を満たすか判定するために使う。
SceneManager::SceneType SceneManager::m_current = SceneManager::SCENE_TITLE;
// m_next は 次を作業値として保持し、処理中に更新する。
SceneManager::SceneType SceneManager::m_next = SceneManager::SCENE_TITLE;
// m_result は 結果を保持し、処理結果として呼び出し元へ返す。
SceneManager::ResultType SceneManager::m_result = SceneManager::None;
// m_isChanging は m_isChangingのフラグ。条件分岐の切り替えに使う。
bool SceneManager::m_isChanging = false;

// 現在を更新する。m_nextを更新する。
void SceneManager::Init()
{
    m_current = SCENE_TITLE;
    m_next = SCENE_TITLE;
    m_isChanging = false;
    CreateScene(m_current);
}

// 不要になったオブジェクトを解放する。p シーンを更新する。
void SceneManager::Uninit()
{
    delete m_pScene;
    m_pScene = nullptr;
    NarakuGameSession::Instance().Shutdown();
}

// シーンを作成する。
void SceneManager::CreateScene(SceneType type)
{
    delete m_pScene;
    m_pScene = nullptr;

    if (type == SCENE_TITLE)
    {
        m_pScene = new SceneNarakuTitle();
    }
    else if (type == SCENE_GAME)
    {
        m_pScene = new SceneNarakuTown();
    }
    else if (type == SCENE_NARAKU)
    {
        m_pScene = new SceneNarakuDive();
    }
    else if (type == SCENE_RESULT)
    {
        m_pScene = new SceneNarakuResult();
    }
}

// m_nextを更新する。m_isChangingを更新する。
void SceneManager::ChangeScene(SceneType next)
{
    if ((next == SCENE_TITLE || next == SCENE_GAME || next == SCENE_NARAKU || next == SCENE_RESULT) &&
        next != m_current)
    {
        m_next = next;
        m_isChanging = true;
    }
}

// 結果 Typeを取得する。
SceneManager::ResultType SceneManager::GetResultType() { return m_result; }
// 結果を更新する。
void SceneManager::ChangeResult(ResultType result) { m_result = result; }

// 現在を更新する。シーンを作成する。
void SceneManager::Update()
{
    if (m_isChanging)
    {
        m_current = m_next;
        CreateScene(m_current);
        m_isChanging = false;
    }

    if (m_pScene != nullptr)
    {
        m_pScene->RootUpdate();
    }

    // 条件 (m_current == SCENE_TITLE || m_isChanging) を確認する。
    if (m_current == SCENE_TITLE || m_isChanging) return;

    // presentationを用意する。
    // presentation は GetPresentationScene から取得した presentation。後続の計算や参照に使う。
    const SceneNaraku::PresentationScene presentation =
        NarakuGameSession::Instance().GetRuntime().GetPresentationScene();
    // desired は desiredを保持し、ChangeScene に渡すときに使う。
    const SceneType desired = presentation == SceneNaraku::PresentationScene::Town
        ? SCENE_GAME
        : (presentation == SceneNaraku::PresentationScene::Result ? SCENE_RESULT : SCENE_NARAKU);
    ChangeScene(desired);
}

// Root 描画を処理する。
void SceneManager::Draw()
{
    if (m_pScene != nullptr)
    {
        m_pScene->RootDraw();
    }
}
