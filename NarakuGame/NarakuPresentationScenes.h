#pragma once

#include "Scene.h"
#include "NarakuTitlePresentation.h"

class SceneNarakuTitle final : public Scene
{
public:
    /// @brief シーン Naraku タイトルを処理する。
    SceneNarakuTitle();
    /// @brief Updateを処理する。
    void Update() override;
    /// @brief 描画を処理する。
    void Draw() override;

private:
    NarakuTitlePresentation m_presentation;
    int m_selection = 0;
    /// m_confirmReset は m_confirmResetのフラグ。対象の状態を表すために使う。
    bool m_confirmReset = false;
    /// m_configOpen は config 開くのフラグ。対象の状態を表すために使う。
    bool m_configOpen = false;
    /// m_saveExists は 保存 Existsのフラグ。対象の状態を表すために使う。
    bool m_saveExists = false;
    /// m_loading は m_loadingのフラグ。対象の状態を表すために使う。
    bool m_loading = false;
    /// m_loadingContinue は m_loadingContinueのフラグ。対象の状態を表すために使う。
    bool m_loadingContinue = false;
    /// m_loadingWebTerrain は loading Web 地形のフラグ。対象の状態を表すために使う。
    bool m_loadingWebTerrain = false;
    /// m_loadingReady は m_loadingReadyのフラグ。対象の状態を表すために使う。
    bool m_loadingReady = false;
    /// m_error は エラーを保持し、関連する処理で状態や値を参照するために使う。
    const char* m_error = nullptr;
};

class SceneNarakuTown final : public Scene
{
public:
    /// @brief Updateを処理する。
    void Update() override;
    /// @brief 描画を処理する。
    void Draw() override;
};

class SceneNarakuDive final : public Scene
{
public:
    /// @brief Updateを処理する。
    void Update() override;
    /// @brief 描画を処理する。
    void Draw() override;
};

class SceneNarakuResult final : public Scene
{
public:
    /// @brief Updateを処理する。
    void Update() override;
    /// @brief 描画を処理する。
    void Draw() override;
};
