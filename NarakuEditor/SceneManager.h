#pragma once

#include "Scene.h"

class SceneManager
{
public:
    enum SceneType
    {
        SCENE_TITLE = 0, SCENE_GAME, SCENE_RESULT, SCENE_ENGINE_EDITOR,
        SCENE_EFFECT_DEBUG, SCENE_BOSS_EDITOR, SCENE_FINAL_BOSS_EDITOR,
        SCENE_NEW_BOSS_EDITOR, SCENE_NARAKU_EDITOR, SCENE_NARAKU_PIECE_EDITOR,
        SCENE_NARAKU, SCENE_ATTACK_EDITOR, SCENE_WEB_TERRAIN_EDITOR, SCENE_MAX
    };
    enum ResultType { None, Win, Lose };

    /// @brief Initを処理する。
    static void Init();
    /// @brief Uninitを処理する。
    static void Uninit();
    /// @brief Updateを処理する。
    static void Update();
    /// @brief 描画を処理する。
    static void Draw();
    /// @brief Change シーンを処理する。
    static void ChangeScene(SceneType next);
    /// @brief Change To Naraku エディタ Generated プレビューを処理する。
    static void ChangeToNarakuEditorGeneratedPreview();
    /// @brief Reload 現在 シーンを処理する。
    static void ReloadCurrentScene();
    /// @brief 現在を取得する。
    static SceneType GetCurrent() { return m_current; }
    /// @brief シーンを取得する。
    static Scene* GetScene() { return m_pScene; }
    /// @brief 結果 Typeを取得する。
    static ResultType GetResultType();
    /// @brief Change 結果を処理する。
    static void ChangeResult(ResultType result);

private:
    /// @brief シーンを作成する。
    static void CreateScene(SceneType type);
    /// m_result は 結果を保持し、関連する処理で状態や値を参照するために使う。
    static ResultType m_result;
    /// m_pScene は p シーンを保持し、処理結果として呼び出し元へ返す。
    static Scene* m_pScene;
    /// m_current は 現在を保持し、処理結果として呼び出し元へ返す。
    static SceneType m_current;
    /// m_next は 次を保持し、関連する処理で状態や値を参照するために使う。
    static SceneType m_next;
    /// m_isChanging は m_isChangingのフラグ。対象の状態を表すために使う。
    static bool m_isChanging;
    /// m_openGeneratedPreviewOnNextEditor は 開く Generated Preview On 次 Editorのフラグ。対象の状態を表すために使う。
    static bool m_openGeneratedPreviewOnNextEditor;
};
