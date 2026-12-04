#pragma once
#include "Scene.h"
#include <memory>

class SceneWebTerrainEditor final : public Scene
{
public:
    /// @brief SceneWebTerrainEditor のインスタンスを初期化する。
    SceneWebTerrainEditor();
    /// @brief SceneWebTerrainEditor が破棄されるときに保持している状態を終了する。
    ~SceneWebTerrainEditor() override;
    /// @brief Updateを処理する。
    void Update() override;
    /// @brief 描画を処理する。
    void Draw() override;
    /// @brief Verify の条件を判定して結果を返す。
    static bool Verify();

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
