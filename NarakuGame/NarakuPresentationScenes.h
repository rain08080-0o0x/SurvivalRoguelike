#pragma once

#include "Scene.h"
#include "Texture.h"

class SceneNarakuTitle final : public Scene
{
public:
    SceneNarakuTitle();
    void Update() override {}
    void Draw() override;

private:
    Texture m_background;
    int m_selection = 0;
    bool m_confirmReset = false;
    bool m_saveExists = false;
    const char* m_error = nullptr;
};

class SceneNarakuTown final : public Scene
{
public:
    void Update() override;
    void Draw() override;
};

class SceneNarakuDive final : public Scene
{
public:
    void Update() override;
    void Draw() override;
};

class SceneNarakuResult final : public Scene
{
public:
    void Update() override;
    void Draw() override;
};
