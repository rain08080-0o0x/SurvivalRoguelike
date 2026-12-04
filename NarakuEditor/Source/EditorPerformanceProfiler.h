#pragma once

#include <chrono>
#include <string>

/**
 * @brief Editor専用のCPU処理時間を集計してImGuiへ表示します。
 */
class EditorPerformanceProfiler
{
public:
    /** @brief 現在計測しているEditorの種類です。 */
    enum class Target
    {
        None,
        StageEditor,
        PieceEditor,
        AttackEditor,
        GeneratedPreview,
    };

    /** @brief 計測対象の分類です。 */
    enum class Category
    {
        Window,
        Class,
        Function,
    };

    /** @brief 現在フレームの集計を開始し、直前フレームの値を確定します。 */
    static void BeginFrame();

    /** @brief 計測対象を切り替え、以前の対象の統計を破棄します。 */
    static void SetTarget(Target target);

    /** @brief 計測結果ウィンドウが開いており、計測処理が有効かを返します。 */
    static bool IsRecordingEnabled();

    /** @brief 指定した分類と名前へ計測値を加算します。 */
    static void Record(Category category, const char* name, double elapsedMilliseconds);

    /** @brief 同一クラスの最外側呼び出しかを判定し、クラス呼び出し深度を増やします。 */
    static bool EnterClass(const std::string& className);

    /** @brief クラス呼び出し深度を減らします。 */
    static void ExitClass(const std::string& className);

    /** @brief Editor処理時間ウィンドウを描画します。F3でも表示状態を切り替えられます。 */
    static void DrawWindow();

private:
    /// @brief EditorPerformanceProfiler のインスタンスを初期化する。
    EditorPerformanceProfiler() = delete;
};

/**
 * @brief スコープを抜けるまでのCPU経過時間を自動記録します。
 */
class EditorPerformanceScope
{
public:
    /// @brief エディタ Performance Scopeを処理する。
    EditorPerformanceScope(EditorPerformanceProfiler::Category category, const char* name);
    /// @brief EditorPerformanceScope が破棄されるときに保持している状態を終了する。
    ~EditorPerformanceScope();

    /// @brief エディタ Performance Scopeを処理する。
    EditorPerformanceScope(const EditorPerformanceScope&) = delete;
    /// @brief & operator=(const エディタ Performance Scope&)を処理する。
    EditorPerformanceScope& operator=(const EditorPerformanceScope&) = delete;

private:
    using Clock = std::chrono::steady_clock;

    EditorPerformanceProfiler::Category m_category;
    /// m_name は 名前を保持し、関連する処理で状態や値を参照するために使う。
    const char* m_name;
    /// m_className は class 名前を保持し、関連する処理で状態や値を参照するために使う。
    std::string m_className;
    Clock::time_point m_startedAt;
    /// m_recordsClass は m_recordsClassのフラグ。対象の状態を表すために使う。
    bool m_recordsClass = false;
    /// m_active は 有効のフラグ。対象の状態を表すために使う。
    bool m_active = false;
};

#define EDITOR_PROFILE_JOIN_IMPL(left, right) left##right
#define EDITOR_PROFILE_JOIN(left, right) EDITOR_PROFILE_JOIN_IMPL(left, right)

/** @brief 現在の関数をEditor関数として計測します。 */
#define EDITOR_PROFILE_FUNCTION() \
    EditorPerformanceScope EDITOR_PROFILE_JOIN(editorFunctionScope_, __LINE__)( \
        EditorPerformanceProfiler::Category::Function, __FUNCTION__)

/** @brief 指定したImGuiウィンドウの描画処理を計測します。 */
#define EDITOR_PROFILE_WINDOW(name) \
    EditorPerformanceScope EDITOR_PROFILE_JOIN(editorWindowScope_, __LINE__)( \
        EditorPerformanceProfiler::Category::Window, name)
