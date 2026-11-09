#pragma once

class SceneNaraku;

class NarakuGameSession
{
public:
    static NarakuGameSession& Instance();

    SceneNaraku& GetRuntime();
    bool HasSave() const;
    bool StartNewGame();
    bool ContinueGame();
    void Shutdown();

private:
    NarakuGameSession() = default;
    ~NarakuGameSession();
    NarakuGameSession(const NarakuGameSession&) = delete;
    NarakuGameSession& operator=(const NarakuGameSession&) = delete;

    SceneNaraku* m_runtime = nullptr;
};
