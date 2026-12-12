#pragma once

#include <memory>
#include "imgui.h"

class NarakuTitlePresentation final
{
public:
    /// @brief NarakuTitlePresentation のインスタンスを初期化する。
    explicit NarakuTitlePresentation(bool enableAudio = true);
    /// @brief NarakuTitlePresentation が破棄されるときに保持している状態を終了する。
    ~NarakuTitlePresentation();
    /// @brief NarakuTitlePresentation のインスタンスを初期化する。
    NarakuTitlePresentation(const NarakuTitlePresentation&) = delete;
    /// @brief & operator=(const Naraku タイトル Presentation&)を処理する。
    NarakuTitlePresentation& operator=(const NarakuTitlePresentation&) = delete;

    /// @brief Updateを処理する。
    void Update(float deltaSeconds);
    bool SkipIntro();
    float OverlayProgress() const;
    /// @brief PlayConfirmを処理する。
    void PlayConfirm();
    /// @brief 設定を描画する。
    bool DrawConfig();
    /// @brief 描画を処理する。
    ImVec4 Draw(ImDrawList* draw, const ImVec2& origin, const ImVec2& size, bool flagInput = true);

private:
    friend struct TitlePresentationTestAccess;
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
