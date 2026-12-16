#include "NarakuPieceEditorHistory.h"

#include "EditorPerformanceProfiler.h"

// エディタ PROFILE FUNCTIONを処理する。push_backを処理する。
void NarakuPieceEditorHistory::Push(const Snapshot& snapshot)
{
    EDITOR_PROFILE_FUNCTION();
    m_undoStack.push_back(snapshot);
    Trim(m_undoStack);
    m_redoStack.clear();
}

// Undoの条件を満たす場合に処理する。
bool NarakuPieceEditorHistory::TryUndo(const Snapshot& currentSnapshot, Snapshot& outSnapshot)
{
    EDITOR_PROFILE_FUNCTION();

    // Undo対象が無い場合は現在状態を変更しません。
    if (m_undoStack.empty())
    {
        return false;
    }

    // push_backを処理する。
    m_redoStack.push_back(currentSnapshot);
    Trim(m_redoStack);
    outSnapshot = m_undoStack.back();
    m_undoStack.pop_back();
    return true;
}

// Redoの条件を満たす場合に処理する。
bool NarakuPieceEditorHistory::TryRedo(const Snapshot& currentSnapshot, Snapshot& outSnapshot)
{
    EDITOR_PROFILE_FUNCTION();

    // Redo対象が無い場合は現在状態を変更しません。
    if (m_redoStack.empty())
    {
        return false;
    }

    // push_backを処理する。
    m_undoStack.push_back(currentSnapshot);
    Trim(m_undoStack);
    outSnapshot = m_redoStack.back();
    m_redoStack.pop_back();
    return true;
}

// エディタ PROFILE FUNCTIONを処理する。clearを処理する。
void NarakuPieceEditorHistory::Clear()
{
    EDITOR_PROFILE_FUNCTION();
    m_undoStack.clear();
    m_redoStack.clear();
}

// Undoが可能か判定する。
bool NarakuPieceEditorHistory::CanUndo() const
{
    EDITOR_PROFILE_FUNCTION();
    return !m_undoStack.empty();
}

// Redoが可能か判定する。
bool NarakuPieceEditorHistory::CanRedo() const
{
    EDITOR_PROFILE_FUNCTION();
    return !m_redoStack.empty();
}

// Undo 件数を取得する。
size_t NarakuPieceEditorHistory::GetUndoCount() const
{
    EDITOR_PROFILE_FUNCTION();
    return m_undoStack.size();
}

// Redo 件数を取得する。
size_t NarakuPieceEditorHistory::GetRedoCount() const
{
    EDITOR_PROFILE_FUNCTION();
    return m_redoStack.size();
}

// エディタ PROFILE FUNCTIONを処理する。eraseを処理する。
void NarakuPieceEditorHistory::Trim(std::vector<Snapshot>& stack)
{
    EDITOR_PROFILE_FUNCTION();

    // 保持上限を超えた古い履歴だけを先頭から破棄します。
    if (stack.size() <= kMaximumHistoryCount)
    {
        return;
    }

    // overflow 件数を用意する。
    // overflowCount は overflow 件数を保持し、erase に渡すときに使う。
    const size_t overflowCount = stack.size() - kMaximumHistoryCount;
    stack.erase(stack.begin(), stack.begin() + overflowCount);
}
