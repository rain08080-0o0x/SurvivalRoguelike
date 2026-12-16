#include "SceneManager.h"

#include "SceneNarakuEditor.h"
#include "SceneNarakuPieceEditor.h"
#include "SceneNaraku.h"
#include "SceneAttackEditor.h"
#include "SceneWebTerrainEditor.h"
#include "EditorPerformanceProfiler.h"
#include "RelicCatalogEditor.h"

// m_pScene は p シーンを保持し、条件を満たすか判定するために使う。
Scene* SceneManager::m_pScene = nullptr;
// m_current は 現在を保持し、条件を満たすか判定するために使う。
SceneManager::SceneType SceneManager::m_current = SceneManager::SCENE_NARAKU_PIECE_EDITOR;
// m_next は 次を作業値として保持し、処理中に更新する。
SceneManager::SceneType SceneManager::m_next = SceneManager::SCENE_NARAKU_PIECE_EDITOR;
// m_result は 結果を保持し、処理結果として呼び出し元へ返す。
SceneManager::ResultType SceneManager::m_result = SceneManager::None;
// m_isChanging は m_isChangingのフラグ。条件分岐の切り替えに使う。
bool SceneManager::m_isChanging = false;
// m_openGeneratedPreviewOnNextEditor は 開く Generated Preview On 次 Editorのフラグ。条件分岐の切り替えに使う。
bool SceneManager::m_openGeneratedPreviewOnNextEditor = false;

// 現在を更新する。m_nextを更新する。
void SceneManager::Init()
{
    m_current = SCENE_NARAKU_PIECE_EDITOR;
    m_next = SCENE_NARAKU_PIECE_EDITOR;
    m_isChanging = false;
    m_openGeneratedPreviewOnNextEditor = false;
    CreateScene(m_current);
}

// 不要になったオブジェクトを解放する。p シーンを更新する。
void SceneManager::Uninit()
{
    delete m_pScene;
    m_pScene = nullptr;
}

// シーンを作成する。
void SceneManager::CreateScene(SceneType type)
{
    delete m_pScene;
    m_pScene = nullptr;

    // (type) に応じて シーン NARAKU エディタ と シーン NARAKU 小ステージ エディタ と シーン NARAKU と シーン 攻撃 エディタ と シーン WEB 地形 エディタ などの処理を振り分ける。
    switch (type)
    {
    case SCENE_NARAKU_EDITOR:
    {
        auto* editor = new SceneNarakuEditor();

        if (m_openGeneratedPreviewOnNextEditor)
        {
            editor->ShowGeneratedPreviewWindow();
        }

        m_openGeneratedPreviewOnNextEditor = false;
        m_pScene = editor;
        break;
    }

    case SCENE_NARAKU_PIECE_EDITOR:
        m_pScene = new SceneNarakuPieceEditor();
        break;
    case SCENE_NARAKU:
        m_pScene = new SceneNaraku();
        break;
    case SCENE_ATTACK_EDITOR:
        m_pScene = new SceneAttackEditor();
        break;
    case SCENE_WEB_TERRAIN_EDITOR:
        m_pScene = new SceneWebTerrainEditor();
        break;
    default:
        m_pScene = new SceneNarakuPieceEditor();
        m_current = SCENE_NARAKU_PIECE_EDITOR;
        m_next = SCENE_NARAKU_PIECE_EDITOR;
        break;
    }
}

// open Generated プレビュー On Next エディタを更新する。Change シーンを処理する。
void SceneManager::ChangeToNarakuEditorGeneratedPreview()
{
    m_openGeneratedPreviewOnNextEditor = true;
    ChangeScene(SCENE_NARAKU_EDITOR);
}

// m_nextを更新する。m_isChangingを更新する。
void SceneManager::ChangeScene(SceneType next)
{
    if (next != SCENE_NARAKU_EDITOR && next != SCENE_NARAKU_PIECE_EDITOR &&
        next != SCENE_NARAKU && next != SCENE_ATTACK_EDITOR && next != SCENE_WEB_TERRAIN_EDITOR)
    {
        return;
    }

    if (next != m_current)
    {
        m_next = next;
        m_isChanging = true;
    }
}

// シーンを作成する。m_nextを更新する。
void SceneManager::ReloadCurrentScene()
{
    CreateScene(m_current);
    m_next = m_current;
    m_isChanging = false;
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

    // profiler 対象を用意する。
    // profilerTarget は profiler 対象を保持し、SetTarget に渡すときに使う。
    EditorPerformanceProfiler::Target profilerTarget = EditorPerformanceProfiler::Target::None;

    // (m_current) に応じて シーン NARAKU エディタ と シーン NARAKU 小ステージ エディタ と シーン 攻撃 エディタ と シーン NARAKU と 既定値 などの処理を振り分ける。
    switch (m_current)
    {
    case SCENE_NARAKU_EDITOR:
        profilerTarget = EditorPerformanceProfiler::Target::StageEditor;
        break;
    case SCENE_NARAKU_PIECE_EDITOR:
        profilerTarget = EditorPerformanceProfiler::Target::PieceEditor;
        break;
    case SCENE_ATTACK_EDITOR:
        profilerTarget = EditorPerformanceProfiler::Target::AttackEditor;
        break;
    case SCENE_NARAKU:
        profilerTarget = EditorPerformanceProfiler::Target::GeneratedPreview;
        break;
    default:
        break;
    }

    EditorPerformanceProfiler::SetTarget(profilerTarget);

    // 条件 (m_pScene != nullptr) を確認する。
    if (m_pScene != nullptr)
    {
        m_pScene->RootUpdate();
    }
}

// Root 描画を処理する。
void SceneManager::Draw()
{
    if (m_pScene != nullptr)
    {
        m_pScene->RootDraw();
    }

    RelicCatalogEditor::Draw();
}
