#include "NarakuGameSession.h"

#include "SceneNaraku.h"
#include <memory>

NarakuGameSession& NarakuGameSession::Instance()
{
    static NarakuGameSession instance;
    return instance;
}

NarakuGameSession::~NarakuGameSession()
{
    Shutdown();
}

SceneNaraku& NarakuGameSession::GetRuntime()
{
    if (m_runtime == nullptr)
    {
        m_runtime = new SceneNaraku();
    }
    return *m_runtime;
}

bool NarakuGameSession::HasSave() const
{
    return SceneNaraku::HasSavedProgress();
}

bool NarakuGameSession::StartNewGame()
{
    auto runtime = std::make_unique<SceneNaraku>(false);
    if (!runtime->CreateNewProgress()) return false;
    m_runtime = runtime.release();
    return true;
}

bool NarakuGameSession::ContinueGame()
{
    auto runtime = std::make_unique<SceneNaraku>();
    if (!runtime->m_progressReady) return false;
    m_runtime = runtime.release();
    return true;
}

void NarakuGameSession::Shutdown()
{
    delete m_runtime;
    m_runtime = nullptr;
}
