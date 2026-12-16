#include "EditorPerformanceProfiler.h"

#include "imgui.h"

#include <algorithm>
#include <unordered_map>
#include <vector>

namespace
{
    // kAveragePreviousWeight は k Average 直前 Weightの固定値。対応する処理の既定値や計算の基準にする。
    constexpr double kAveragePreviousWeight = 0.85;
    // kAverageSampleWeight は kAverageSampleWeightの固定値。対応する処理の既定値や計算の基準にする。
    constexpr double kAverageSampleWeight = 0.15;

    struct ProfileEntry
    {
        /// name は 名前を保持し、配列や一覧の参照位置を指定する。
        std::string name;
        /// currentFrameMilliseconds は 現在 フレーム Millisecondsを作業値として保持し、処理中に更新する。
        double currentFrameMilliseconds = 0.0;
        /// previousFrameMilliseconds は 直前 フレーム Millisecondsを保持し、処理結果として呼び出し元へ返す。
        double previousFrameMilliseconds = 0.0;
        /// averageMilliseconds は averageMillisecondsを保持し、条件を満たすか判定するために使う。
        double averageMilliseconds = 0.0;
        /// maximumMilliseconds は 最大 Millisecondsを保持し、Text に渡すときに使う。
        double maximumMilliseconds = 0.0;
        /// currentFrameCalls は 現在 フレーム Callsを保持し、条件を満たすか判定するために使う。
        unsigned int currentFrameCalls = 0;
        /// previousFrameCalls は 直前 フレーム Callsを保持し、条件を満たすか判定するために使う。
        unsigned int previousFrameCalls = 0;
    };

    using ProfileEntries = std::unordered_map<std::string, ProfileEntry>;

    // g_windowEntries は ウィンドウ Entriesを保持し、処理結果として呼び出し元へ返す。
    ProfileEntries g_windowEntries;
    // g_classEntries は g_classEntriesを保持し、処理結果として呼び出し元へ返す。
    ProfileEntries g_classEntries;
    // g_functionEntries は g_functionEntriesを保持し、処理結果として呼び出し元へ返す。
    ProfileEntries g_functionEntries;
    // g_classCallDepths は g_classCallDepthsを保持し、条件を満たすか判定するために使う。
    std::unordered_map<std::string, unsigned int> g_classCallDepths;
    // g_target は 対象を保持し、条件を満たすか判定するために使う。
    EditorPerformanceProfiler::Target g_target = EditorPerformanceProfiler::Target::None;
    // g_showProfilerWindow は show Profiler ウィンドウのフラグ。条件分岐の切り替えに使う。
    bool g_showProfilerWindow = false;
    // g_showOnlyActiveEntries は show Only 有効 Entriesのフラグ。条件分岐の切り替えに使う。
    bool g_showOnlyActiveEntries = true;

    // Category category)を処理する。
    ProfileEntries& GetEntries(EditorPerformanceProfiler::Category category)
    {
        // 計測分類ごとに対応する保存先を選択します。
        switch (category)
        {
        case EditorPerformanceProfiler::Category::Window:
            return g_windowEntries;
        case EditorPerformanceProfiler::Category::Class:
            return g_classEntries;
        case EditorPerformanceProfiler::Category::Function:
        default:
            return g_functionEntries;
        }
    }

    // entry.previousFrameMillisecondsを更新する。entry.previousFrameCallsを更新する。
    void FinalizeEntries(ProfileEntries& entries)
    {
        // 登録済みの全項目について直前フレームの統計値を確定します。
        for (auto& pair : entries)
        {
            ProfileEntry& entry = pair.second;
            entry.previousFrameMilliseconds = entry.currentFrameMilliseconds;
            entry.previousFrameCalls = entry.currentFrameCalls;

            // 初回計測はその値を平均値の初期値として使用します。
            if (entry.currentFrameCalls > 0)
            {
                if (entry.averageMilliseconds <= 0.0)
                {
                    entry.averageMilliseconds = entry.currentFrameMilliseconds;
                }
                else
                {
                    entry.averageMilliseconds =
                        entry.averageMilliseconds * kAveragePreviousWeight +
                        entry.currentFrameMilliseconds * kAverageSampleWeight;
                }

                entry.maximumMilliseconds =
                    std::max(entry.maximumMilliseconds, entry.currentFrameMilliseconds);
            }

            // entry.currentFrameMillisecondsを更新する。
            entry.currentFrameMilliseconds = 0.0;
            entry.currentFrameCalls = 0;
        }
    }

    // Entriesを空にする。
    void ClearEntries()
    {
        g_windowEntries.clear();
        g_classEntries.clear();
        g_functionEntries.clear();
        g_classCallDepths.clear();
    }

    // 対象 Nameを取得する。
    const char* GetTargetName(EditorPerformanceProfiler::Target target)
    {
        // (target) に応じて EditorPerformanceProfiler::Target::StageEditor と EditorPerformanceProfiler::Target::PieceEditor と EditorPerformanceProfiler::Target::AttackEditor と EditorPerformanceProfiler::Target::GeneratedPreview と EditorPerformanceProfiler::Target::None などの処理を振り分ける。
        switch (target)
        {
        case EditorPerformanceProfiler::Target::StageEditor:
            return u8"Stage Editor";
        case EditorPerformanceProfiler::Target::PieceEditor:
            return u8"Piece Editor";
        case EditorPerformanceProfiler::Target::AttackEditor:
            return u8"Attack Editor";
        case EditorPerformanceProfiler::Target::GeneratedPreview:
            return u8"生成プレビュー";
        case EditorPerformanceProfiler::Target::None:
        default:
            return u8"なし";
        }
    }

    // Entry_Tableを描画する。
    void DrawEntryTable(ProfileEntries& entries, const char* tableId, ImGuiTextFilter& filter)
    {
        // sortedEntries は sortedEntriesを保持し、sort に渡すときに使う。
        std::vector<const ProfileEntry*> sortedEntries;
        sortedEntries.reserve(entries.size());

        // 表示条件を満たす項目だけを一覧へ集めます。
        for (const auto& pair : entries)
        {
            const ProfileEntry& entry = pair.second;

            if (g_showOnlyActiveEntries && entry.previousFrameCalls == 0)
            {
                continue;
            }

            if (!filter.PassFilter(entry.name.c_str()))
            {
                continue;
            }

            sortedEntries.push_back(&entry);
        }

        // 重い項目を先頭に表示してボトルネックを見つけやすくします。
        std::sort(sortedEntries.begin(), sortedEntries.end(),
            [](const ProfileEntry* left, const ProfileEntry* right)
            {
                if (left->previousFrameMilliseconds != right->previousFrameMilliseconds)
                {
                    return left->previousFrameMilliseconds > right->previousFrameMilliseconds;
                }

                return left->name < right->name;
            });

        // table フラグを用意する。
        // tableFlags は table フラグを保持し、条件を満たすか判定するために使う。
        const ImGuiTableFlags tableFlags =
            ImGuiTableFlags_Borders |
            ImGuiTableFlags_RowBg |
            ImGuiTableFlags_Resizable |
            ImGuiTableFlags_ScrollY |
            ImGuiTableFlags_SizingStretchProp;
        if (!ImGui::BeginTable(tableId, 5, tableFlags, ImVec2(0.0f, 0.0f)))
        {
            return;
        }

        // TableSetupScrollFreezeを処理する。
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn(u8"名前", ImGuiTableColumnFlags_WidthStretch, 3.0f);
        ImGui::TableSetupColumn(u8"前フレーム ms", ImGuiTableColumnFlags_WidthFixed, 105.0f);
        ImGui::TableSetupColumn(u8"平均 ms", ImGuiTableColumnFlags_WidthFixed, 85.0f);
        ImGui::TableSetupColumn(u8"最大 ms", ImGuiTableColumnFlags_WidthFixed, 85.0f);
        ImGui::TableSetupColumn(u8"呼出回数", ImGuiTableColumnFlags_WidthFixed, 75.0f);
        ImGui::TableHeadersRow();

        // 絞り込みと並び替えを反映した計測結果を行単位で描画します。
        for (const ProfileEntry* entry : sortedEntries)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(entry->name.c_str());
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%.4f", entry->previousFrameMilliseconds);
            ImGui::TableSetColumnIndex(2);
            ImGui::Text("%.4f", entry->averageMilliseconds);
            ImGui::TableSetColumnIndex(3);
            ImGui::Text("%.4f", entry->maximumMilliseconds);
            ImGui::TableSetColumnIndex(4);
            ImGui::Text("%u", entry->previousFrameCalls);
        }

        // Tableを終える。
        ImGui::EndTable();
    }

    // ExtractClassNameを処理する。
    std::string ExtractClassName(const char* functionName)
    {
        if (functionName == nullptr)
        {
            return std::string();
        }

        // fullNameを用意する。
        const std::string fullName(functionName);
        // separator は rfind から取得した separator。処理結果として呼び出し元に返す。
        const size_t separator = fullName.rfind("::");

        if (separator == std::string::npos)
        {
            return std::string();
        }

        return fullName.substr(0, separator);
    }
}

// フレームを開始する。
void EditorPerformanceProfiler::BeginFrame()
{
    if (!g_showProfilerWindow)
    {
        return;
    }

    FinalizeEntries(g_windowEntries);
    FinalizeEntries(g_classEntries);
    FinalizeEntries(g_functionEntries);
}

// 対象を設定する。
void EditorPerformanceProfiler::SetTarget(Target target)
{
    if (g_target == target)
    {
        return;
    }

    // 対象を更新する。
    g_target = target;
    ClearEntries();
}

// Recording_Enabledに該当するか判定する。
bool EditorPerformanceProfiler::IsRecordingEnabled()
{
    return g_showProfilerWindow;
}

// entry.nameを更新する。entry.currentFrameMillisecondsを更新する。
void EditorPerformanceProfiler::Record(Category category, const char* name, double elapsedMilliseconds)
{
    if (name == nullptr || name[0] == '\0')
    {
        return;
    }

    // & entriesを用意する。
    ProfileEntries& entries = GetEntries(category);
    ProfileEntry& entry = entries[name];

    if (entry.name.empty())
    {
        entry.name = name;
    }

    entry.currentFrameMilliseconds += elapsedMilliseconds;
    ++entry.currentFrameCalls;
}

// EnterClass の条件を判定して結果を返す。
bool EditorPerformanceProfiler::EnterClass(const std::string& className)
{
    if (className.empty())
    {
        return false;
    }

    // & depthを用意する。
    unsigned int& depth = g_classCallDepths[className];
    // isOutermostCall は isOutermostCallのフラグ。判定結果として呼び出し元に返す。
    const bool isOutermostCall = depth == 0;
    ++depth;
    return isOutermostCall;
}

// ExitClassを処理する。
void EditorPerformanceProfiler::ExitClass(const std::string& className)
{
    // found は find から取得した found。後続処理を続けられるか判定するために使う。
    const auto found = g_classCallDepths.find(className);

    if (found == g_classCallDepths.end())
    {
        return;
    }

    // 対応する関数スコープが終了した分だけ呼び出し深度を戻します。
    if (found->second > 0)
    {
        --found->second;
    }
}

// ウィンドウを描画する。
void EditorPerformanceProfiler::DrawWindow()
{
    // F3入力で閉じた計測ウィンドウも再表示できるようにします。
    if (ImGui::IsKeyPressed(ImGuiKey_F3, false))
    {
        g_showProfilerWindow = !g_showProfilerWindow;

        if (g_showProfilerWindow)
        {
            ClearEntries();
        }
    }

    if (!g_showProfilerWindow)
    {
        return;
    }

    // Next ウィンドウ サイズを設定する。
    ImGui::SetNextWindowSize(ImVec2(760.0f, 520.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin(u8"Editor 処理時間", &g_showProfilerWindow))
    {
        ImGui::End();
        return;
    }

    // Textを処理する。
    ImGui::Text(u8"計測対象: %s", GetTargetName(g_target));

    // filterを用意する。
    // filter は filterを保持し、DrawEntryTable に渡すときに使う。
    static ImGuiTextFilter filter;
    filter.Draw(u8"絞り込み", 260.0f);
    ImGui::SameLine();
    ImGui::Checkbox(u8"前フレームで実行した項目のみ", &g_showOnlyActiveEntries);
    ImGui::SameLine();

    if (ImGui::Button(u8"統計をリセット"))
    {
        ClearEntries();
    }

    ImGui::TextDisabled(u8"F3: 表示切替 / 時間はCPU側の包括時間（1フレーム内の合計）です");

    // 分類別のタブでウィンドウ、クラス、関数の統計を切り替えます。
    if (ImGui::BeginTabBar("##EditorPerformanceTabs"))
    {
        if (ImGui::BeginTabItem(u8"ウィンドウ"))
        {
            DrawEntryTable(g_windowEntries, "##EditorWindowPerformance", filter);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(u8"クラス"))
        {
            DrawEntryTable(g_classEntries, "##EditorClassPerformance", filter);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(u8"関数"))
        {
            DrawEntryTable(g_functionEntries, "##EditorFunctionPerformance", filter);
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    // Endを処理する。
    ImGui::End();
}

// EditorPerformanceScope のインスタンスを初期化する。
EditorPerformanceScope::EditorPerformanceScope(
    EditorPerformanceProfiler::Category category,
    const char* name)
    : m_category(category)
    , m_name(name)
{
    m_active = EditorPerformanceProfiler::IsRecordingEnabled();

    if (!m_active)
    {
        return;
    }

    // m_startedAtを更新する。
    m_startedAt = Clock::now();

    if (m_category == EditorPerformanceProfiler::Category::Function)
    {
        m_className = ExtractClassName(m_name);
        m_recordsClass = EditorPerformanceProfiler::EnterClass(m_className);
    }
}

// EditorPerformanceScope が破棄されるときに保持している状態を終了する。
EditorPerformanceScope::~EditorPerformanceScope()
{
    if (!m_active)
    {
        return;
    }

    // finishedAtを用意する。
    // finishedAt は now から取得した finishedAt。後続の計算や参照に使う。
    const Clock::time_point finishedAt = Clock::now();
    // elapsedMilliseconds は count から取得した 経過 Milliseconds。Record に渡すときに使う。
    const double elapsedMilliseconds =
        std::chrono::duration<double, std::milli>(finishedAt - m_startedAt).count();

    // 記録を処理する。
    EditorPerformanceProfiler::Record(m_category, m_name, elapsedMilliseconds);

    if (m_category == EditorPerformanceProfiler::Category::Function)
    {
        if (m_recordsClass)
        {
            EditorPerformanceProfiler::Record(
                EditorPerformanceProfiler::Category::Class,
                m_className.c_str(),
                elapsedMilliseconds);
        }

        EditorPerformanceProfiler::ExitClass(m_className);
    }
}
