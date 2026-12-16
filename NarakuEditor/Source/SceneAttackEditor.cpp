#include "SceneAttackEditor.h"
#include "DirectX.h"
#include "EditorPerformanceProfiler.h"
#include "Geometory.h"
#include "Model.h"
#include "SceneManager.h"
#include "ShaderList.h"
#include "Texture.h"
#include "imgui.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cfloat>

#undef min
#undef max

namespace
{
    // PhaseNames は PhaseNamesを保持し、条件を満たすか判定するために使う。
    const char* PhaseNames[] = { u8"発生", u8"攻撃", u8"中間隙", u8"後隙", u8"無敵" };
    // PhaseColors は PhaseColorsを保持し、AddRectFilled に渡すときに使う。
    const ImU32 PhaseColors[] = {
        IM_COL32(46, 204, 133, 255), IM_COL32(235, 55, 55, 255),
        IM_COL32(46, 204, 133, 255), IM_COL32(55, 110, 235, 255), IM_COL32(165, 75, 225, 255) };

    // EditString の条件を判定して結果を返す。
    bool EditString(const char* label, std::string& value)
    {
        // buffer は バッファを保持し、条件を満たすか判定するために使う。
        char buffer[1024] = {};
        strncpy_s(buffer, value.c_str(), _TRUNCATE);

        if (!ImGui::InputText(label, buffer, sizeof(buffer))) return false;
        value = buffer;
        return true;
    }

    // replaceを処理する。cを更新する。
    std::string AttackPath(const NarakuCombat::AttackDefinition& attack)
    {
        if (!attack.sourcePath.empty())
        {
            // path は パスを保持し、処理結果として呼び出し元へ返す。
            std::string path = attack.sourcePath;
            std::replace(path.begin(), path.end(), '\\', '/');
            return path;
        }

        // name は 名前を保持し、処理結果として呼び出し元へ返す。
        std::string name = attack.id;

        // nameの要素数分を順に処理する。各回で cを更新する。
        for (char& c : name)
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '_' || c == '-')) c = '_';
        return "Assets/Data/Combat/" + name + ".nattack";
    }

    // データを発行する。
    int PublishData()
    {
        const char* paths[] = { "Tools\\Publish-NarakuCombat.ps1", "..\\Tools\\Publish-NarakuCombat.ps1",
            "..\\..\\..\\Tools\\Publish-NarakuCombat.ps1" };
        // pathsの要素数分を順に処理する。
        for (const char* path : paths)
        {
            if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) continue;
            // command は commandを保持し、処理結果として呼び出し元へ返す。
            const std::string command = "powershell -NoProfile -ExecutionPolicy Bypass -File \"" +
                std::string(path) + "\" -EditorAssetsPath Assets";
            return std::system(command.c_str());
        }

        return -1;
    }

    // 開始を更新する。
    int PhaseStart(const NarakuCombat::AttackDefinition& attack, int index)
    {
        // start は 開始を保持し、処理結果として呼び出し元へ返す。
        int start = 0;

        // iがindex未満の範囲を順に処理する。各回で 開始を更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int i = 0; i < index; ++i) start += attack.phases[i].frames;
        return start;
    }

    // key.frameを更新する。key.hurtboxを更新する。
    NarakuCombat::FrameKey& FrameOverride(NarakuCombat::AttackDefinition& attack, int index, int frame)
    {
        auto& phase = attack.phases[index];
        // local は localを保持し、条件を満たすか判定するために使う。
        const int local = frame - PhaseStart(attack, index);
        // found は lower_bound から取得した found。処理結果として呼び出し元に返す。
        auto found = std::lower_bound(phase.keys.begin(), phase.keys.end(), local,
            [](const NarakuCombat::FrameKey& key, int f) { return key.frame < f; });
        if (found != phase.keys.end() && found->frame == local) return *found;
        // state は EvaluateFrame から取得した state。後続の計算や参照に使う。
        const auto state = NarakuCombat::EvaluateFrame(attack, static_cast<float>(frame));
        // key は キーを保持し、処理結果として呼び出し元へ返す。
        NarakuCombat::FrameKey key;
        key.frame = local; key.hurtbox = state.hurtbox; key.attackBox = state.attackBox;
        return *phase.keys.insert(found, key);
    }

    // EditBox の条件を判定して結果を返す。
    bool EditBox(const char* id, NarakuCombat::HitboxKey& box)
    {
        ImGui::PushID(id);
        // changed は changedのフラグ。判定結果として呼び出し元に返す。
        bool changed = ImGui::DragFloat3(u8"位置", &box.center.x, 0.01f);
        changed |= ImGui::DragFloat3(u8"サイズ（半幅）", &box.size.x, 0.01f, 0.0f, 1000.0f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
        box.size.x = std::max(0.0f, box.size.x);
        box.size.y = std::max(0.0f, box.size.y);
        box.size.z = std::max(0.0f, box.size.z);
        ImGui::PopID();
        return changed;
    }

    // Next ウィンドウ Posを設定する。Next ウィンドウ サイズを設定する。
    void WindowLayout(int column, int row)
    {
        // viewport は GetMainViewport から取得した viewport。SetNextWindowPos に渡すときに使う。
        const auto* viewport = ImGui::GetMainViewport();
        // left は leftを保持し、SetNextWindowPos に渡すときに使う。
        const float left = viewport->WorkSize.x * 0.72f;
        // top は topを保持し、SetNextWindowPos に渡すときに使う。
        const float top = viewport->WorkSize.y * 0.66f;
        ImGui::SetNextWindowPos({ viewport->WorkPos.x + (column ? left : 0),
            viewport->WorkPos.y + (row ? top : 0) }, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({ column ? viewport->WorkSize.x - left : left,
            row ? viewport->WorkSize.y - top : top }, ImGuiCond_FirstUseEver);
    }

    // corners[i]を更新する。線を加える。
    void WireBox(const NarakuCombat::HitboxKey& box, const DirectX::XMFLOAT4& color)
    {
        const auto c = box.center, s = box.size;
        // corners は cornersを保持し、AddLine に渡すときに使う。
        DirectX::XMFLOAT3 corners[8];

        // iが8未満の範囲を順に処理する。各回で corners[i]を更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int i = 0; i < 8; ++i)
            corners[i] = { c.x + ((i & 1) ? s.x : -s.x), c.y + ((i & 2) ? s.y : -s.y),
                c.z + ((i & 4) ? s.z : -s.z) };
        // iが8未満の範囲を順に処理する。各回で 線を加える。
        for (int i = 0; i < 8; ++i)
            // axisが3未満の範囲を順に処理する。各回で 線を加える。
            for (int axis = 0; axis < 3; ++axis)
                if (!(i & (1 << axis))) Geometory::AddLine(corners[i], corners[i | (1 << axis)], color);
    }

    // 開始を更新する。endを更新する。
    void EditRange(const char* label, int& start, int& end)
    {
        // range は 範囲を保持し、条件を満たすか判定するために使う。
        int range[] = { start < 0 ? 0 : start + 1, end < 0 ? 0 : end + 1 };

        if (ImGui::InputInt2(label, range))
        {
            start = range[0] <= 0 ? -1 : range[0] - 1;
            end = range[1] <= 0 ? -1 : range[1] - 1;
        }
    }
}

// SceneAttackEditor のインスタンスを初期化する。
SceneAttackEditor::SceneAttackEditor() { ResetPreviewCamera(); Reload(); }
// SceneAttackEditor が破棄されるときに保持している状態を終了する。
SceneAttackEditor::~SceneAttackEditor() { ReleasePreviewResources(); }
// エディタ PROFILE FUNCTIONを処理する。
void SceneAttackEditor::Update() { EDITOR_PROFILE_FUNCTION(); }

// 選択済み 攻撃を取得する。
NarakuCombat::AttackDefinition* SceneAttackEditor::GetSelectedAttack()
{
    return m_selected < 0 || m_selected >= static_cast<int>(m_catalog.attacks.size())
        ? nullptr : &m_catalog.attacks[m_selected];
}

// プレビュー モデルのリソースを解放する。選択済みを更新する。
void SceneAttackEditor::ChangeSelection(int index)
{
    ReleasePreviewModel(); m_selected = index; m_selectedPhase = -1; m_previewFrame = 0;
    m_playing = false; m_dragFace = -1; m_editDefaultBox = false;
}

// m_catalogを更新する。Catalogを読み込む。
void SceneAttackEditor::Reload()
{
    m_catalog = {}; /* error は エラーを保持し、LoadCatalog に渡すときに使う。 */ std::string error;
    NarakuCombat::LoadCatalog("Assets/Data/Combat", m_catalog, &error);
    ChangeSelection(m_catalog.attacks.empty() ? -1 : 0);
    m_message = error.empty() ? u8"攻撃データを読み込みました。" : error;
}

// 攻撃を作成する。
void SceneAttackEditor::CreateAttack()
{
    // attack は 攻撃を保持し、FindAttack に渡すときに使う。
    NarakuCombat::AttackDefinition attack;
    // number は numberを保持し、to_string に渡すときに使う。
    int number = 1;
    // 条件 (NarakuCombat::FindAttack(m_catalog, attack.id)) を満たす間繰り返す。各回で attack.idを更新する。
    do { attack.id = "attack_" + std::to_string(number++); }
    while (NarakuCombat::FindAttack(m_catalog, attack.id));
    attack.displayName = u8"新しい攻撃";
    m_catalog.attacks.push_back(attack);
    ChangeSelection(static_cast<int>(m_catalog.attacks.size()) - 1);
    m_message = u8"新しい攻撃データを作成しました。";
}

// 選択済みを保存する。
void SceneAttackEditor::SaveSelected()
{
    // attack は GetSelectedAttack から取得した 攻撃。後続処理を続けられるか判定するために使う。
    auto* attack = GetSelectedAttack(); if (!attack) return;
    m_saveWarnings = NarakuCombat::SaveWarnings(*attack);

    if (m_saveWarnings.empty()) SaveNow(false);
    else { m_pendingSave = 1; m_openSaveConfirmation = true; }
}

// clearを処理する。push_backを処理する。
void SceneAttackEditor::Publish()
{
    m_saveWarnings.clear();

    // m_catalog.attacksの要素数分を順に処理する。各回で push_backを処理する。
    for (const auto& attack : m_catalog.attacks)
        // NarakuCombat::SaveWarnings(attack)の要素数分を順に処理する。各回で push_backを処理する。
        for (const auto& warning : NarakuCombat::SaveWarnings(attack))
            m_saveWarnings.push_back(attack.displayName + ": " + warning);
    if (m_saveWarnings.empty()) SaveNow(true);
    else { m_pendingSave = 2; m_openSaveConfirmation = true; }
}

// 編集用データを検証してから選択中の攻撃を保存する。発行の場合は全攻撃が対象になる。
// IDと保存パスの重複、コンボの接続先、定義の整合性を確認した後にファイルへ書き出す。
void SceneAttackEditor::SaveNow(bool publish)
{
    // 攻撃を一つずつ基準にし、後ろの攻撃とだけ比較して全ての組を一度ずつ調べる。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t i = 0; i < m_catalog.attacks.size(); ++i)
        // 両方の攻撃が今回の単体保存に無関係なら、その組は後続の条件で飛ばす。
        // j は jを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t j = i + 1; j < m_catalog.attacks.size(); ++j)
        {
            const auto& a = m_catalog.attacks[i]; const auto& b = m_catalog.attacks[j];

            if (!publish && &a != GetSelectedAttack() && &b != GetSelectedAttack()) continue;
            if (a.id == b.id || _stricmp(AttackPath(a).c_str(), AttackPath(b).c_str()) == 0)
            { m_message = u8"攻撃IDまたは保存先が重複しています。"; return; }
        }

    // 検証対象を一時コピーにする。単体保存では対象を絞るが、編集中のカタログやコンボ参照は変更しない。
    NarakuCombat::Catalog validation = m_catalog;

    if (!publish)
    {
        // attack は GetSelectedAttack から取得した 攻撃。後続処理を続けられるか判定するために使う。
        auto* attack = GetSelectedAttack(); if (!attack) return;

        if (!attack->nextAttackId.empty() && !NarakuCombat::FindAttack(m_catalog, attack->nextAttackId))
        { m_message = u8"次の攻撃IDが見つかりません。"; return; }
        validation.attacks = { *attack };
        // 他の攻撃へのコンボ参照はカタログ全体で確認します。
        validation.attacks[0].nextAttackId.clear();
    }

    // 定義に不整合があれば先頭の指摘を表示し、ファイルの書き出しへ進まない。
    const auto issues = NarakuCombat::Validate(validation);

    if (!issues.empty()) { m_message = issues.front(); return; }

    // 発行時は全件、単体保存時は選択中の一件だけを書き出す。
    // 保存に成功した定義には、次回の編集で参照する保存先を記録する。
    for (auto& attack : m_catalog.attacks)
    {
        if (!publish && &attack != GetSelectedAttack()) continue;
        // path は AttackPath から取得した パス。後続処理を続けられるか判定するために使う。
        const std::string path = AttackPath(attack);
        // error は エラーを保持し、条件を満たすか判定するために使う。
        std::string error;

        if (!NarakuCombat::SaveAttack(path, attack, &error)) { m_message = error; return; }
        attack.sourcePath = path;
    }

    m_message = publish ? (PublishData() == 0 ? u8"ゲームへ発行しました。" : u8"ゲームへの発行に失敗しました。")
        : u8"保存しました。";
}

// 保存 Confirmationを描画する。
void SceneAttackEditor::DrawSaveConfirmation()
{
    if (m_openSaveConfirmation)
    {
        ImGui::OpenPopup(u8"保存前の警告"); m_openSaveConfirmation = false;
    }

    if (!ImGui::BeginPopupModal(u8"保存前の警告", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    // 保存 Warningsの要素数分を順に処理する。各回で TextUnformattedを処理する。
    for (const auto& warning : m_saveWarnings) ImGui::TextUnformatted(warning.c_str());
    if (ImGui::Button(u8"そのまま保存"))
    {
        SaveNow(m_pendingSave == 2); m_pendingSave = 0; ImGui::CloseCurrentPopup();
    }

    ImGui::SameLine();

    if (ImGui::Button(u8"キャンセル")) { m_pendingSave = 0; ImGui::CloseCurrentPopup(); }
    ImGui::EndPopup();
}

// ネイティブメニューから届いたコマンドを実行し、攻撃エディタで処理したかを返す。
bool SceneAttackEditor::HandleNativeMenuCommand(unsigned int id)
{
    // コマンドIDで攻撃データの操作、他エディタへの切り替え、編集ウィンドウの表示切り替えを振り分ける。
    switch (id)
    {
    case MenuReload: Reload(); return true;
    case MenuSave: SaveSelected(); return true;
    case MenuPublish: Publish(); return true;
    case MenuNewAttack: CreateAttack(); return true;
    case MenuShowStageEditor: SceneManager::ChangeScene(SceneManager::SCENE_NARAKU_EDITOR); return true;
    case MenuShowPieceEditor: SceneManager::ChangeScene(SceneManager::SCENE_NARAKU_PIECE_EDITOR); return true;
    case MenuToggleDataWindow: m_showDataWindow = !m_showDataWindow; return true;
    case MenuToggleTimelineWindow: m_showTimelineWindow = !m_showTimelineWindow; return true;
    case MenuToggleHitboxWindow: m_showHitboxWindow = !m_showHitboxWindow; return true;
    case MenuTogglePreviewWindow: m_showPreviewWindow = !m_showPreviewWindow; return true;
    default: return false;
    }
}

// Native メニュー 状態を同期する。
void SceneAttackEditor::SyncNativeMenuState(void* handle) const
{
    // menu は menuを保持し、条件を満たすか判定するために使う。
    const auto menu = static_cast<HMENU>(handle); if (!menu) return;
    const auto sync = [menu](int id, bool on) { CheckMenuItem(menu, id, MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED)); };
    sync(MenuToggleDataWindow, m_showDataWindow); sync(MenuToggleTimelineWindow, m_showTimelineWindow);
    sync(MenuToggleHitboxWindow, m_showHitboxWindow); sync(MenuTogglePreviewWindow, m_showPreviewWindow);
}

// 設定 ウィンドウを描画する。
void SceneAttackEditor::DrawSettingsWindow()
{
    if (!m_showDataWindow) return;
    WindowLayout(1, 0);

    if (!ImGui::Begin(u8"設定###AttackSettings", &m_showDataWindow)) { ImGui::End(); return; }
    if (ImGui::Button(u8"新規")) CreateAttack();
    ImGui::SameLine(); if (ImGui::Button(u8"保存")) SaveSelected();
    ImGui::SameLine(); if (ImGui::Button(u8"発行")) Publish();

    if (ImGui::BeginCombo(u8"データ", GetSelectedAttack() ? GetSelectedAttack()->displayName.c_str() : u8"未選択"))
    {
        // iがstatic_cast<int>(m_catalog.attacks.size())未満の範囲を順に処理する。各回で IDを積む。ChangeSelectionを処理する。
        for (int i = 0; i < static_cast<int>(m_catalog.attacks.size()); ++i)
        {
            ImGui::PushID(i);

            if (ImGui::Selectable((m_catalog.attacks[i].displayName + " (" + m_catalog.attacks[i].id + ")").c_str(), m_selected == i))
                ChangeSelection(i);
            ImGui::PopID();
        }

        ImGui::EndCombo();
    }

    // attack は GetSelectedAttack から取得した 攻撃。後続処理を続けられるか判定するために使う。
    auto* attack = GetSelectedAttack();

    if (attack && ImGui::BeginTabBar("SettingsTabs"))
    {
        auto& a = *attack;

        if (ImGui::BeginTabItem("Camera"))
        {
            // angles は anglesを保持し、条件を満たすか判定するために使う。
            float angles[] = { DirectX::XMConvertToDegrees(m_previewCameraPitch), DirectX::XMConvertToDegrees(m_previewCameraYaw) };

            if (ImGui::DragFloat2(u8"回転（度）", angles, 0.5f))
            {
                m_previewCameraPitch = DirectX::XMConvertToRadians(std::max(-89.0f, std::min(89.0f, angles[0])));
                m_previewCameraYaw = DirectX::XMConvertToRadians(angles[1]);
            }

            // cp は cos から取得した cp。後続の計算や参照に使う。
            float cp = std::cos(m_previewCameraPitch);
            // eye は eyeを保持し、条件を満たすか判定するために使う。
            float eye[] = { m_previewCameraTarget.x + std::sin(m_previewCameraYaw) * cp * m_previewCameraZoom,
                m_previewCameraTarget.y + std::sin(m_previewCameraPitch) * m_previewCameraZoom,
                m_previewCameraTarget.z + std::cos(m_previewCameraYaw) * cp * m_previewCameraZoom };
            if (ImGui::DragFloat3(u8"位置", eye, 0.01f))
                m_previewCameraTarget = { eye[0] - std::sin(m_previewCameraYaw) * cp * m_previewCameraZoom,
                    eye[1] - std::sin(m_previewCameraPitch) * m_previewCameraZoom,
                    eye[2] - std::cos(m_previewCameraYaw) * cp * m_previewCameraZoom };
            ImGui::DragFloat3(u8"注視点", &m_previewCameraTarget.x, 0.01f);
            ImGui::DragFloat(u8"距離", &m_previewCameraZoom, 0.01f, 0.01f, 1000, "%.2f", ImGuiSliderFlags_AlwaysClamp);

            if (ImGui::Button(u8"初期化")) ResetPreviewCamera();
            ImGui::TextWrapped(u8"Alt+左: 回転 / 中: 平行移動 / ホイール: ズーム / 右ドラッグ+WASD: 移動");
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Add"))
        {
            // typeが5未満の範囲を順に処理する。各回で m_messageを更新する。phase.typeを更新する。
            // type は typeを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int type = 0; type < 5; ++type)
                if (ImGui::Button(PhaseNames[type]))
                {
                    if (NarakuCombat::PhaseFrames(a) >= a.totalFrames) m_message = u8"区間を追加するには最大フレーム数を増やしてください。";
                    else
                    {
                        // phase は phaseを保持し、配列や一覧の参照位置を指定する。
                        NarakuCombat::Phase phase;
                        phase.type = static_cast<NarakuCombat::PhaseType>(type);
                        phase.hurtbox = NarakuCombat::EvaluateFrame(a, static_cast<float>(NarakuCombat::PhaseFrames(a))).hurtbox;
                        a.phases.push_back(phase);
                        m_selectedPhase = static_cast<int>(a.phases.size()) - 1;
                        m_previewFrame = static_cast<float>(PhaseStart(a, m_selectedPhase));
                        m_playing = false; m_editDefaultBox = false;
                    }
                }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Frame"))
        {
            // maximum は 最大を保持し、条件を満たすか判定するために使う。
            int maximum = a.totalFrames;

            if (ImGui::InputInt(u8"最大フレーム数", &maximum))
            {
                // count は 件数を保持し、条件を満たすか判定するために使う。
                const auto count = a.phases.size();
                NarakuCombat::ResizeTimeline(a, maximum);

                if (a.phases.size() != count) m_message = u8"最大フレーム数を超えた区間を削除しました。";
                if (m_selectedPhase >= static_cast<int>(a.phases.size())) m_selectedPhase = -1;
            }

            ImGui::InputInt(u8"フレームレート", &a.framesPerSecond);
            a.framesPerSecond = std::max(1, a.framesPerSecond);

            if (ImGui::CollapsingHeader(u8"基本情報"))
            {
                EditString(u8"攻撃ID", a.id); EditString(u8"表示名", a.displayName);
                // type は typeを保持し、配列や一覧の参照位置を指定する。
                int type = static_cast<int>(a.dataType);

                if (ImGui::Combo(u8"攻撃データタイプ", &type, u8"全て\0攻撃\0移動\0ガード\0無敵\0"))
                    a.dataType = static_cast<NarakuCombat::DataType>(type);
                ImGui::Checkbox(u8"完成品（未チェックは作業中）", &a.completed);
                EditString(u8"使用者ID", a.userId);
                // user は userを保持し、条件を満たすか判定するために使う。
                int user = static_cast<int>(a.userKind);

                if (ImGui::Combo(u8"使用者", &user, u8"プレイヤー\0敵\0")) a.userKind = static_cast<NarakuCombat::UserKind>(user);
                // presentation は presentationを保持し、条件を満たすか判定するために使う。
                int presentation = static_cast<int>(a.presentation);

                if (ImGui::Combo(u8"表示方式", &presentation, u8"武器変形\0スプライト連番\0モデルアニメーション\0"))
                { a.presentation = static_cast<NarakuCombat::PresentationKind>(presentation); ReleasePreviewModel(); }
                if (EditString(u8"モデルID", a.modelId)) ReleasePreviewModel();
                if (EditString(u8"アニメーションファイル", a.animationPath)) ReleasePreviewModel();
                ImGui::TextWrapped(u8"アニメーションファイルの先頭クリップを再生します。");
                ImGui::InputInt(u8"スプライト開始", &a.spriteStartFrame);
                ImGui::InputInt(u8"スプライト枚数", &a.spriteFrameCount);
            }

            if (ImGui::CollapsingHeader(u8"戦闘設定"))
            {
                EditString(u8"次の攻撃ID", a.nextAttackId);
                ImGui::InputFloat(u8"ダメージ倍率", &a.damageMultiplier);
                ImGui::InputFloat(u8"ノックバック", &a.knockback);
                ImGui::InputFloat(u8"スタミナ消費", &a.staminaCost);
                ImGui::InputFloat(u8"再使用時間（秒）", &a.cooldownSeconds);
                ImGui::Checkbox(u8"壁を貫通", &a.piercesWalls);
                ImGui::Checkbox(u8"敵を貫通", &a.piercesEnemies);
                ImGui::Checkbox(u8"同じ対象には一度だけ命中", &a.singleHitPerTarget);
                ImGui::TextWrapped(u8"期間は1始まり。0は未設定です。");
                EditRange(u8"パリィ開始・終了", a.parryStartFrame, a.parryEndFrame);
                EditRange(u8"移動開始・終了", a.movementStartFrame, a.movementEndFrame);
                EditRange(u8"方向転換開始・終了", a.turnStartFrame, a.turnEndFrame);
                EditRange(u8"コンボ開始・終了", a.comboInputStartFrame, a.comboInputEndFrame);
                EditRange(u8"回避開始・終了", a.dodgeCancelStartFrame, a.dodgeCancelEndFrame);
            }

            if (ImGui::CollapsingHeader(u8"武器変形"))
            {
                // iがstatic_cast<int>(a.transformKeys.size())未満の範囲を順に処理する。各回で IDを積む。key.frameを更新する。
                // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
                for (int i = 0; i < static_cast<int>(a.transformKeys.size()); ++i)
                {
                    auto& key = a.transformKeys[i]; ImGui::PushID(i);
                    // frame は フレームを保持し、処理結果として呼び出し元へ返す。
                    int frame = key.frame + 1;

                    if (ImGui::InputInt(u8"フレーム", &frame)) key.frame = std::max(0, frame - 1);
                    ImGui::DragFloat3(u8"位置", &key.position.x, 0.01f);
                    ImGui::DragFloat3(u8"回転", &key.rotationDegrees.x, 0.5f);
                    ImGui::DragFloat3(u8"拡大率", &key.scale.x, 0.01f);

                    if (ImGui::Button(u8"削除")) { a.transformKeys.erase(a.transformKeys.begin() + i); ImGui::PopID(); break; }
                    ImGui::Separator(); ImGui::PopID();
                }

                if (ImGui::Button(u8"変形キー追加"))
                {
                    // key は EvaluateTransform から取得した キー。DragFloat3 に渡すときに使う。
                    auto key = NarakuCombat::EvaluateTransform(a, m_previewFrame);
                    key.frame = static_cast<int>(m_previewFrame); a.transformKeys.push_back(key);
                }

                std::stable_sort(a.transformKeys.begin(), a.transformKeys.end(), [](const auto& x, const auto& y) { return x.frame < y.frame; });
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Hierarchy"))
        {
            // start は 開始を保持し、to_string に渡すときに使う。
            int start = 0;

            // iがstatic_cast<int>(a.phases.size())未満の範囲を順に処理する。各回で IDを積む。選択済み Phaseを更新する。
            // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int i = 0; i < static_cast<int>(a.phases.size()); ++i)
            {
                ImGui::PushID(i);
                const auto& phase = a.phases[i];
                // label は labelを保持し、条件を満たすか判定するために使う。
                const std::string label = std::string(PhaseNames[static_cast<int>(phase.type)]) + "  " +
                    std::to_string(start + 1) + u8"～" + std::to_string(start + phase.frames);
                if (ImGui::Selectable(label.c_str(), m_selectedPhase == i))
                { m_selectedPhase = i; m_previewFrame = static_cast<float>(start); m_playing = false; m_editDefaultBox = false; }
                start += phase.frames; ImGui::PopID();
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("HitBox"))
        {
            ImGui::TextWrapped(u8"区間を通過する前の通常被弾判定です。区間終了後は、その区間の最後の通常ヒットボックスを維持します。");
            EditBox("Default", a.defaultHurtbox);
            ImGui::Checkbox(u8"ビューで既存ヒットボックスを編集", &m_editDefaultBox);
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::Separator(); ImGui::TextWrapped("%s", m_message.c_str());
    ImGui::End();
}

// PlaybackFramesを処理する。
int SceneAttackEditor::PlaybackFrames() const
{
    if (m_selected < 0 || m_selected >= static_cast<int>(m_catalog.attacks.size())) return 1;
    const auto& attack = m_catalog.attacks[m_selected];
    return std::max(attack.totalFrames, static_cast<int>(std::ceil(m_animationSeconds * attack.framesPerSecond - 0.0001f)));
}

// Timeline ウィンドウを描画する。
void SceneAttackEditor::DrawTimelineWindow()
{
    if (!m_showTimelineWindow) return;
    WindowLayout(0, 1);

    if (!ImGui::Begin(u8"フレームメータ###AttackMeter", &m_showTimelineWindow)) { ImGui::End(); return; }
    // a は GetSelectedAttack から取得した a。後続処理を続けられるか判定するために使う。
    auto* a = GetSelectedAttack();

    if (a)
    {
        // maximum は PlaybackFrames から取得した 最大。後続処理を続けられるか判定するために使う。
        const int maximum = PlaybackFrames();

        if (ImGui::Button(m_playing ? u8"□ 停止" : u8"▷ 再生"))
        {
            if (!m_playing && m_previewFrame >= maximum - 1) m_previewFrame = 0;
            m_playing = !m_playing;
        }

        ImGui::SameLine(); ImGui::Checkbox(u8"ループ", &m_loopPlayback);
        ImGui::SameLine(); ImGui::SetNextItemWidth(95);

        if (ImGui::InputFloat(u8"倍速", &m_playbackSpeed, 0.1f, 0.1f, "%.1f"))
            m_playbackSpeed = std::isfinite(m_playbackSpeed)
                ? std::max(0.1f, std::min(2.0f, std::round(m_playbackSpeed * 10) / 10)) : 1.0f;
        ImGui::SameLine(); ImGui::Text("Frame:%d/%d", static_cast<int>(m_previewFrame) + 1, maximum);
        // frame は フレームを保持し、条件を満たすか判定するために使う。
        int frame = static_cast<int>(m_previewFrame) + 1;
        ImGui::SetNextItemWidth(-1);

        if (ImGui::SliderInt("##Frame", &frame, 1, maximum))
        {
            m_previewFrame = static_cast<float>(frame - 1); m_playing = false;
            m_selectedPhase = NarakuCombat::EvaluateFrame(*a, m_previewFrame).phaseIndex;
        }

        // origin は GetCursorScreenPos から取得した 原点。AddRectFilled に渡すときに使う。
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        // width は 幅を保持し、条件を満たすか判定するために使う。
        const float width = std::max(1.0f, ImGui::GetContentRegionAvail().x);
        ImGui::InvisibleButton("##Meter", { width, 30 });
        // draw は GetWindowDrawList から取得した draw。後続の計算や参照に使う。
        auto* draw = ImGui::GetWindowDrawList();
        draw->AddRectFilled(origin, { origin.x + width, origin.y + 30 }, IM_COL32(40, 40, 45, 255));
        // start は 開始を保持し、AddRectFilled に渡すときに使う。
        int start = 0;

        // iがstatic_cast<int>(a->phases.size())未満の範囲を順に処理する。各回で Rect_Filledを加える。Rectを加える。
        for (int i = 0; i < static_cast<int>(a->phases.size()); ++i)
        {
            const auto& p = a->phases[i];
            draw->AddRectFilled({ origin.x + width * start / maximum, origin.y },
                { origin.x + width * (start + p.frames) / maximum, origin.y + 30 }, PhaseColors[static_cast<int>(p.type)]);
            if (m_selectedPhase == i) draw->AddRect({ origin.x + width * start / maximum, origin.y },
                { origin.x + width * (start + p.frames) / maximum, origin.y + 30 }, IM_COL32_WHITE, 0, 0, 2);
            start += p.frames;
        }

        if (width / maximum >= 3)
            // iがmaximum未満の範囲を順に処理する。各回で 線を加える。
            for (int i = 1; i < maximum; ++i)
                draw->AddLine({ origin.x + width * i / maximum, origin.y }, { origin.x + width * i / maximum, origin.y + 30 }, IM_COL32(0, 0, 0, 90));
        // cursor は cursorを保持し、AddLine に渡すときに使う。
        const float cursor = origin.x + width * (m_previewFrame + 0.5f) / maximum;
        draw->AddLine({ cursor, origin.y - 3 }, { cursor, origin.y + 33 }, IM_COL32_WHITE, 2);

        if (ImGui::IsItemActive())
        {
            m_previewFrame = static_cast<float>(std::max(0, std::min(maximum - 1,
                static_cast<int>((ImGui::GetIO().MousePos.x - origin.x) / width * maximum))));
            m_selectedPhase = NarakuCombat::EvaluateFrame(*a, m_previewFrame).phaseIndex; m_playing = false;
        }

        if (ImGui::Button(u8"前フレーム")) { m_previewFrame = std::max(0.0f, std::floor(m_previewFrame) - 1); m_playing = false; }
        ImGui::SameLine();

        if (ImGui::Button(u8"次フレーム")) { m_previewFrame = std::min(static_cast<float>(maximum - 1), std::floor(m_previewFrame) + 1); m_playing = false; }
        // iが5未満の範囲を順に処理する。各回で Same 線を処理する。TextColoredを処理する。
        for (int i = 0; i < 5; ++i)
        {
            if (i) ImGui::SameLine();
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(PhaseColors[i]), "%s", PhaseNames[i]);
        }
    }

    ImGui::End();
}

// フレーム ウィンドウを描画する。
void SceneAttackEditor::DrawFrameWindow()
{
    if (!m_showHitboxWindow) return;
    WindowLayout(1, 1);

    if (!ImGui::Begin(u8"フレーム設定###AttackFrame", &m_showHitboxWindow)) { ImGui::End(); return; }
    // a は GetSelectedAttack から取得した a。後続処理を続けられるか判定するために使う。
    auto* a = GetSelectedAttack();

    if (a && m_selectedPhase >= 0 && m_selectedPhase < static_cast<int>(a->phases.size()))
    {
        auto& phase = a->phases[m_selectedPhase];
        // type は typeを保持し、条件を満たすか判定するために使う。
        int type = static_cast<int>(phase.type);

        if (ImGui::Combo(u8"タイプ", &type, u8"発生\0攻撃\0中間隙\0後隙\0無敵\0"))
            phase.type = static_cast<NarakuCombat::PhaseType>(type);
        // frames は framesを保持し、処理結果として呼び出し元へ返す。
        int frames = phase.frames;

        if (ImGui::InputInt(u8"フレーム数", &frames))
        {
            phase.frames = std::max(1, std::min(a->totalFrames - NarakuCombat::PhaseFrames(*a) + phase.frames, frames));
            phase.keys.erase(std::remove_if(phase.keys.begin(), phase.keys.end(), [&](const auto& k) { return k.frame >= phase.frames; }), phase.keys.end());
        }

        // start は PhaseStart から取得した 開始。後続処理を続けられるか判定するために使う。
        const int start = PhaseStart(*a, m_selectedPhase);
        ImGui::Text(u8"区間: %d～%d", start + 1, start + phase.frames);
        ImGui::TextUnformatted(u8"通常ヒットボックス（区間共通）");
        EditBox("Hurtbox", phase.hurtbox);
        ImGui::Checkbox(u8"専用ヒットボックス", &phase.hasAttackBox);

        if (phase.hasAttackBox) EditBox("AttackBox", phase.attackBox);
        ImGui::Separator();
        // current は 現在を保持し、条件を満たすか判定するために使う。
        const int current = static_cast<int>(m_previewFrame);

        if (current >= start && current < start + phase.frames)
        {
            // local は localを保持し、処理結果として呼び出し元へ返す。
            const int local = current - start;
            // found は find_if から取得した found。erase に渡すときに使う。
            auto found = std::find_if(phase.keys.begin(), phase.keys.end(), [local](const auto& k) { return k.frame == local; });
            // overrideFrame は override フレームのフラグ。条件分岐の切り替えに使う。
            bool overrideFrame = found != phase.keys.end();

            if (ImGui::Checkbox(u8"現在フレームを個別設定", &overrideFrame))
            {
                if (overrideFrame) FrameOverride(*a, m_selectedPhase, current);
                else phase.keys.erase(found);
            }

            if (overrideFrame)
            {
                auto& key = FrameOverride(*a, m_selectedPhase, current);
                EditBox("FrameHurtbox", key.hurtbox);

                if (phase.hasAttackBox) EditBox("FrameAttackBox", key.attackBox);
            }

            ImGui::TextWrapped(u8"未設定フレームは直前の値を維持します。");
        }
        else ImGui::TextWrapped(u8"個別編集するフレームへメータを移動してください。");
        ImGui::Checkbox(u8"ビューで専用ヒットボックスを編集", &m_editAttackBox);

        if (ImGui::Button(u8"区間を削除"))
        { a->phases.erase(a->phases.begin() + m_selectedPhase); m_selectedPhase = -1; }
    }
    else ImGui::TextUnformatted(u8"区間を選択してください。");
    ImGui::End();
}

// EnsurePreviewRenderTarget の条件を判定して結果を返す。
bool SceneAttackEditor::EnsurePreviewRenderTarget(unsigned int width, unsigned int height)
{
    if (m_previewRenderTarget && m_previewDepthStencil && width == m_previewWidth && height == m_previewHeight) return true;
    SAFE_DELETE(m_previewRenderTarget); SAFE_DELETE(m_previewDepthStencil);
    m_previewRenderTarget = new RenderTarget();

    if (FAILED(m_previewRenderTarget->Create(DXGI_FORMAT_R8G8B8A8_UNORM, width, height))) { SAFE_DELETE(m_previewRenderTarget); return false; }
    m_previewDepthStencil = new DepthStencil();

    if (FAILED(m_previewDepthStencil->Create(width, height, false)))
    { SAFE_DELETE(m_previewDepthStencil); SAFE_DELETE(m_previewRenderTarget); return false; }
    m_previewWidth = width; m_previewHeight = height; return true;
}

// プレビュー モデルのリソースを解放する。プレビュー モデル Attemptedを更新する。
void SceneAttackEditor::EnsurePreviewModel(const NarakuCombat::AttackDefinition& attack)
{
    // key は キーを保持し、条件を満たすか判定するために使う。
    const std::string key = attack.modelId + "|" + attack.animationPath + "|" + std::to_string(static_cast<int>(attack.presentation));

    if (m_previewModelAttempted && m_previewModelId == key) return;
    ReleasePreviewModel(); m_previewModelAttempted = true; m_previewModelId = key;
    // definition は FindModel から取得した definition。後続処理を続けられるか判定するために使う。
    const auto* definition = NarakuCombat::FindModel(m_catalog, attack.modelId);

    if (!definition) return;
    m_previewModel = new Model();
    // animated は animatedのフラグ。条件分岐の切り替えに使う。
    const bool animated = attack.presentation == NarakuCombat::PresentationKind::ModelAnimation;
    // flip は flipを保持し、Load に渡すときに使う。
    const auto flip = definition->zFlip ? (animated ? Model::ZFlipUseAnime : Model::ZFlip) : Model::None;
    // loaded は loadedのフラグ。条件分岐の切り替えに使う。
    const bool loaded = animated ? m_previewModel->Load(definition->filePath.c_str(), 1, flip)
        : m_previewModel->LoadStatic(definition->filePath.c_str(), 1, flip);
    if (!loaded) { SAFE_DELETE(m_previewModel); m_message = u8"モデルを読み込めませんでした。"; return; }
    if (animated)
    {
        m_previewAnimation = m_previewModel->AddAnimation((attack.animationPath.empty() ? definition->filePath : attack.animationPath).c_str());
        // animation は GetAnimation から取得した animation。後続処理を続けられるか判定するために使う。
        const auto* animation = m_previewModel->GetAnimation(m_previewAnimation);

        if (!animation) m_message = u8"アニメーションを読み込めませんでした。";
        else { m_animationSeconds = animation->totalTime; m_previewModel->Play(m_previewAnimation, false); }
    }

    // minimum は 最小を作業値として保持し、処理中に更新する。 maximum は 最大を作業値として保持し、処理中に更新する。
    DirectX::XMFLOAT3 minimum = { FLT_MAX, FLT_MAX, FLT_MAX }, maximum = { -FLT_MAX, -FLT_MAX, -FLT_MAX };

    // iがm_previewModel->GetMeshNum()未満の範囲を順に処理する。各回で minimumを更新する。maximumを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (unsigned int i = 0; i < m_previewModel->GetMeshNum(); ++i)
        // m_previewModel->GetMesh(i)->verticesの要素数分を順に処理する。各回で minimumを更新する。maximumを更新する。
        for (const auto& v : m_previewModel->GetMesh(i)->vertices)
        {
            minimum = { std::min(minimum.x, v.pos.x), std::min(minimum.y, v.pos.y), std::min(minimum.z, v.pos.z) };
            maximum = { std::max(maximum.x, v.pos.x), std::max(maximum.y, v.pos.y), std::max(maximum.z, v.pos.z) };
        }
    m_previewModelCenter = { (minimum.x + maximum.x) / 2, (minimum.y + maximum.y) / 2, (minimum.z + maximum.z) / 2 };
    m_previewModelLongestSize = std::max(0.001f, std::max(maximum.x - minimum.x, std::max(maximum.y - minimum.y, maximum.z - minimum.z)));
}

// Preview3_Dを描画する。
void SceneAttackEditor::RenderPreview3D(const NarakuCombat::AttackDefinition& attack, unsigned int width, unsigned int height)
{
    using namespace DirectX;

    if (!EnsurePreviewRenderTarget(width, height)) return;
    // targets は targetsを保持し、SetRenderTargets に渡すときに使う。
    RenderTarget* targets[] = { m_previewRenderTarget }; SetRenderTargets(1, targets, m_previewDepthStencil);
    // clear は clearを保持し、Clear に渡すときに使う。
    const float clear[] = { 0.035f, 0.045f, 0.06f, 1 }; m_previewRenderTarget->Clear(clear); m_previewDepthStencil->Clear();
    SetDepthTest(true); SetBlendMode(BLEND_NONE); SetCullingMode(D3D11_CULL_BACK);
    // cp は cos から取得した cp。後続の計算や参照に使う。
    const float cp = std::cos(m_previewCameraPitch);
    // eye は eyeを保持し、XMLoadFloat3 に渡すときに使う。
    const XMFLOAT3 eye = { m_previewCameraTarget.x + std::sin(m_previewCameraYaw) * cp * m_previewCameraZoom,
        m_previewCameraTarget.y + std::sin(m_previewCameraPitch) * m_previewCameraZoom,
        m_previewCameraTarget.z + std::cos(m_previewCameraYaw) * cp * m_previewCameraZoom };
    // view は XMMatrixLookAtLH から取得した ビュー。XMStoreFloat4x4 に渡すときに使う。
    const auto view = XMMatrixLookAtLH(XMLoadFloat3(&eye), XMLoadFloat3(&m_previewCameraTarget), XMVectorSet(0, 1, 0, 0));
    // projection は XMMatrixPerspectiveFovLH から取得した projection。XMStoreFloat4x4 に渡すときに使う。
    const auto projection = XMMatrixPerspectiveFovLH(XMConvertToRadians(42), static_cast<float>(width) / height, 0.01f, 1000);
    XMStoreFloat4x4(&m_viewMatrix, view); XMStoreFloat4x4(&m_projectionMatrix, projection);
    // identity は identityを保持し、XMStoreFloat4x4 に渡すときに使う。 vt は vtを保持し、XMStoreFloat4x4 に渡すときに使う。 pt は ptを保持し、XMStoreFloat4x4 に渡すときに使う。
    XMFLOAT4X4 identity, vt, pt; XMStoreFloat4x4(&identity, XMMatrixIdentity());
    XMStoreFloat4x4(&vt, XMMatrixTranspose(view)); XMStoreFloat4x4(&pt, XMMatrixTranspose(projection));
    Geometory::SetWorld(identity); Geometory::SetView(vt); Geometory::SetProjection(pt);

    // iが10以下の範囲を順に処理する。各回で 線を加える。
    for (int i = -10; i <= 10; ++i)
    {
        // color は 色を保持し、AddLine に渡すときに使う。
        const XMFLOAT4 color = i == 0 ? XMFLOAT4{0.3f, 0.45f, 0.6f, 1} : XMFLOAT4{0.14f, 0.17f, 0.2f, 1};
        Geometory::AddLine({ i * 0.5f, 0, -5 }, { i * 0.5f, 0, 5 }, color);
        Geometory::AddLine({ -5, 0, i * 0.5f }, { 5, 0, i * 0.5f }, color);
    }

    // state は EvaluateFrame から取得した state。後続処理を続けられるか判定するために使う。
    const auto state = NarakuCombat::EvaluateFrame(attack, m_previewFrame);
    WireBox(state.hurtbox, {0.25f, 0.85f, 1, 1});

    if (state.hasAttackBox) WireBox(state.attackBox, {1, 0.15f, 0.15f, 1});
    if (m_editDefaultBox) WireBox(attack.defaultHurtbox, {1, 1, 0.25f, 1});
    Geometory::DrawLines();

    if (m_previewModel)
    {
        // definition は FindModel から取得した definition。後続の計算や参照に使う。
        const auto* definition = NarakuCombat::FindModel(m_catalog, attack.modelId);
        // transform は EvaluateTransform から取得した transform。XMMatrixScaling に渡すときに使う。
        const auto transform = NarakuCombat::EvaluateTransform(attack, m_previewFrame);
        // animated は animatedのフラグ。条件分岐の切り替えに使う。
        const bool animated = m_previewAnimation != Model::ANIME_NONE;

        if (animated)
        {
            m_previewModel->SetAnimationTime(m_previewAnimation, m_previewFrame / attack.framesPerSecond);
            m_previewModel->Step(0);
        }

        // scale は 倍率を保持し、XMMatrixScaling に渡すときに使う。
        const float scale = definition->scale * (animated ? 1.0f : 0.6f / m_previewModelLongestSize);
        // center は 中心を保持し、XMMatrixTranslation に渡すときに使う。
        const auto center = animated ? XMFLOAT3{} : m_previewModelCenter;
        // world は worldを保持し、XMMatrixTranspose に渡すときに使う。
        const auto world = XMMatrixTranslation(-center.x, -center.y, -center.z) *
            XMMatrixScaling(scale * transform.scale.x, scale * transform.scale.y, scale * transform.scale.z) *
            XMMatrixRotationRollPitchYaw(XMConvertToRadians(transform.rotationDegrees.x), XMConvertToRadians(transform.rotationDegrees.y), XMConvertToRadians(transform.rotationDegrees.z)) *
            XMMatrixTranslation(transform.position.x, transform.position.y, transform.position.z);
        // wvp は wvpを保持し、XMStoreFloat4x4 に渡すときに使う。
        XMFLOAT4X4 wvp[3]; XMStoreFloat4x4(&wvp[0], XMMatrixTranspose(world)); wvp[1] = vt; wvp[2] = pt;
        ShaderList::SetWVP(wvp); ShaderList::SetLight({1, 1, 1, 1}, {-0.35f, -0.85f, 0.3f}); ShaderList::SetCameraPos(eye);
        m_previewModel->SetVertexShader(ShaderList::GetVS(animated ? ShaderList::VS_ANIME : ShaderList::VS_WORLD));
        m_previewModel->SetPixelShader(ShaderList::GetPS(ShaderList::PS_LAMBERT));

        // iがm_previewModel->GetMeshNum()未満の範囲を順に処理する。各回で XMStoreFloat4x4を処理する。Bonesを設定する。
        for (unsigned int i = 0; i < m_previewModel->GetMeshNum(); ++i)
        {
            // mesh は GetMesh から取得した メッシュ。XMMatrixTranspose に渡すときに使う。
            const auto* mesh = m_previewModel->GetMesh(i);

            if (animated)
            {
                // bones は bonesを保持し、XMStoreFloat4x4 に渡すときに使う。
                XMFLOAT4X4 bones[200];

                // bonesの要素数分を順に処理する。各回で XMStoreFloat4x4を処理する。
                for (auto& bone : bones) XMStoreFloat4x4(&bone, XMMatrixIdentity());
                // jがstd::min<std::size_t>(200, mesh->bones.size())未満の範囲を順に処理する。各回で XMStoreFloat4x4を処理する。
                for (std::size_t j = 0; j < std::min<std::size_t>(200, mesh->bones.size()); ++j)
                    XMStoreFloat4x4(&bones[j], XMMatrixTranspose(mesh->bones[j].invOffset * m_previewModel->GetBone(mesh->bones[j].index)));
                ShaderList::SetBones(bones);
            }

            // material は GetMaterial から取得した マテリアル。後続処理を続けられるか判定するために使う。
            const auto* material = m_previewModel->GetMaterial(mesh->materialID);

            if (material) ShaderList::SetMaterial(*material);
            m_previewModel->Draw(static_cast<int>(i));
        }
    }

    // defaults は defaultsを保持し、SetRenderTargets に渡すときに使う。
    RenderTarget* defaults[] = { GetDefaultRTV() }; SetRenderTargets(1, defaults, GetDefaultDSV());
}

// (&point.x)[axis]を更新する。Rect_Filledを加える。
void SceneAttackEditor::EditPreviewBox(const DirectX::XMFLOAT2& origin, const DirectX::XMFLOAT2& size)
{
    using namespace DirectX;
    // a は GetSelectedAttack から取得した a。後続処理を続けられるか判定するために使う。
    auto* a = GetSelectedAttack(); if (!a) return;
    // state は EvaluateFrame から取得した state。後続処理を続けられるか判定するために使う。
    const auto state = NarakuCombat::EvaluateFrame(*a, m_previewFrame);

    if (!m_editDefaultBox && (state.phaseIndex < 0 || (m_editAttackBox && !state.hasAttackBox))) return;
    // box は boxを保持し、project に渡すときに使う。
    auto box = m_editDefaultBox ? a->defaultHurtbox : (m_editAttackBox ? state.attackBox : state.hurtbox);
    const auto project = [&](XMFLOAT3 point)
    {
        // out は outを保持し、処理結果として呼び出し元へ返す。
        XMFLOAT3 out;
        XMStoreFloat3(&out, XMVector3Project(XMLoadFloat3(&point), origin.x, origin.y, size.x, size.y, 0, 1,
            XMLoadFloat4x4(&m_projectionMatrix), XMLoadFloat4x4(&m_viewMatrix), XMMatrixIdentity()));
        return out;
    };
    // draw は GetWindowDrawList から取得した draw。後続の計算や参照に使う。
    auto* draw = ImGui::GetWindowDrawList();
    auto& io = ImGui::GetIO();
    // center は project から取得した 中心。project に渡すときに使う。
    const auto center = project({ box.center.x, box.center.y, box.center.z });

    // faceが6未満の範囲を順に処理する。各回で (&point.x)[axis]を更新する。Rect_Filledを加える。
    for (int face = 0; face < 6; ++face)
    {
        // axis は 軸を保持し、配列や一覧の参照位置を指定する。
        const int axis = face / 2; const float sign = face % 2 ? 1.0f : -1.0f;
        // point は 地点を保持し、XMLoadFloat3 に渡すときに使う。
        XMFLOAT3 point = {box.center.x, box.center.y, box.center.z};
        (&point.x)[axis] += sign * (&box.size.x)[axis];
        // screen は project から取得した screen。後続処理を続けられるか判定するために使う。
        const auto screen = project(point);

        if (screen.z < 0 || screen.z > 1) continue;
        // p は pを保持し、AddRectFilled に渡すときに使う。
        const ImVec2 p = { screen.x, screen.y };
        draw->AddRectFilled({p.x - 4, p.y - 4}, {p.x + 4, p.y + 4}, IM_COL32(255, 230, 65, 255));
        // 辺からも、その面の軸方向へサイズを変更できます。
        float distance = std::hypot(io.MousePos.x - p.x, io.MousePos.y - p.y);
        // otherA は otherAを保持し、配列や一覧の参照位置を指定する。 otherB は otherBを保持し、配列や一覧の参照位置を指定する。
        const int otherA = (axis + 1) % 3, otherB = (axis + 2) % 3;
        // corners は cornersを作業値として保持し、処理中に更新する。
        XMFLOAT3 corners[4];

        // nが4未満の範囲を順に処理する。各回で (&v.x)[otherA]を更新する。(&v.x)[otherB]を更新する。
        // n は nを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int n = 0; n < 4; ++n)
        {
            // v は vを保持し、条件を満たすか判定するために使う。
            auto v = point;
            (&v.x)[otherA] += ((n == 0 || n == 3) ? -1 : 1) * (&box.size.x)[otherA];
            (&v.x)[otherB] += ((n < 2) ? -1 : 1) * (&box.size.x)[otherB];
            corners[n] = project(v);
        }

        // nが4未満の範囲を順に処理する。各回で 距離を更新する。
        // n は nを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int n = 0; n < 4; ++n)
        {
            // u は uを保持し、条件を満たすか判定するために使う。 v は vを保持し、条件を満たすか判定するために使う。
            const auto u = corners[n], v = corners[(n + 1) % 4];
            // dx は dxを保持し、hypot に渡すときに使う。 dy は dyを保持し、hypot に渡すときに使う。 length は 長さを保持し、条件を満たすか判定するために使う。
            const float dx = v.x - u.x, dy = v.y - u.y, length = dx * dx + dy * dy;

            if (length < 1 || u.z < 0 || v.z < 0) continue;
            // t は tを保持し、hypot に渡すときに使う。
            const float t = std::max(0.0f, std::min(1.0f, ((io.MousePos.x - u.x) * dx + (io.MousePos.y - u.y) * dy) / length));
            distance = std::min(distance, std::hypot(io.MousePos.x - u.x - t * dx, io.MousePos.y - u.y - t * dy));
        }

        // axisLength は hypot から取得した 軸 長さ。後続処理を続けられるか判定するために使う。
        const float axisLength = std::hypot(screen.x - center.x, screen.y - center.y);

        if (ImGui::IsItemHovered() && !(GetAsyncKeyState(VK_MENU) & 0x8000) &&
            ImGui::IsMouseClicked(0) && distance < 6 && axisLength > 3 && m_dragFace < 0)
        {
            m_dragFace = face; m_playing = false;
            m_dragStartMouse = { io.MouseClickedPos[0].x, io.MouseClickedPos[0].y };
            m_dragStartHalfSize = (&box.size.x)[axis];
            // unit は unitを保持し、project に渡すときに使う。
            auto unit = XMFLOAT3{box.center.x, box.center.y, box.center.z};
            (&unit.x)[axis] += sign;
            // projected は project から取得した projected。後続の計算や参照に使う。
            const auto projected = project(unit);
            m_dragScreenAxis = { projected.x - center.x, projected.y - center.y };
        }
    }

    if (m_dragFace >= 0)
    {
        // axis は 軸を保持し、配列や一覧の参照位置を指定する。
        const int axis = m_dragFace / 2;
        // dx は dxを保持し、hypot に渡すときに使う。 dy は dyを保持し、hypot に渡すときに使う。 length は 長さを保持し、条件を満たすか判定するために使う。
        const float dx = m_dragScreenAxis.x, dy = m_dragScreenAxis.y, length = dx * dx + dy * dy;

        if (length > 1)
        {
            (&box.size.x)[axis] = std::max(0.0f, m_dragStartHalfSize +
                ((io.MousePos.x - m_dragStartMouse.x) * dx + (io.MousePos.y - m_dragStartMouse.y) * dy) / length);
            if (m_editDefaultBox) a->defaultHurtbox = box;
            else
            {
                auto& key = FrameOverride(*a, state.phaseIndex, static_cast<int>(m_previewFrame));

                if (m_editAttackBox) key.attackBox = box; else key.hurtbox = box;
                m_selectedPhase = state.phaseIndex;
            }
        }
    }

    if (!ImGui::IsMouseDown(0)) m_dragFace = -1;
}

// プレビューを描画する。
void SceneAttackEditor::DrawPreview()
{
    if (!m_showPreviewWindow) return;
    WindowLayout(0, 0);

    if (!ImGui::Begin(u8"ビュー###AttackView", &m_showPreviewWindow)) { ImGui::End(); return; }
    // a は GetSelectedAttack から取得した a。後続処理を続けられるか判定するために使う。
    auto* a = GetSelectedAttack();

    if (a)
    {
        // available は GetContentRegionAvail から取得した available。RenderPreview3D に渡すときに使う。
        ImVec2 available = ImGui::GetContentRegionAvail();
        available.x = std::max(1.0f, available.x); available.y = std::max(1.0f, available.y);
        // origin は GetCursorScreenPos から取得した 原点。SetCursorScreenPos に渡すときに使う。
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        RenderPreview3D(*a, static_cast<unsigned int>(available.x), static_cast<unsigned int>(available.y));

        if (m_previewRenderTarget && m_previewRenderTarget->GetResource())
        {
            ImGui::Image(reinterpret_cast<ImTextureID>(m_previewRenderTarget->GetResource()), available);
            ImGui::SetCursorScreenPos(origin);
            ImGui::InvisibleButton("##ViewInteraction", available, ImGuiButtonFlags_MouseButtonLeft |
                ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
            EditPreviewBox({origin.x, origin.y}, {available.x, available.y});

            if ((ImGui::IsItemHovered() || ImGui::IsItemActive()) && m_dragFace < 0)
            {
                auto& io = ImGui::GetIO();

                if (((GetAsyncKeyState(VK_MENU) & 0x8000) && ImGui::IsMouseDragging(0, 0)) || ImGui::IsMouseDragging(1, 0))
                {
                    m_previewCameraYaw -= io.MouseDelta.x * 0.01f;
                    m_previewCameraPitch = std::max(-1.55f, std::min(1.55f, m_previewCameraPitch + io.MouseDelta.y * 0.01f));
                }

                // forward は forwardを保持し、XMLoadFloat3 に渡すときに使う。
                const DirectX::XMFLOAT3 forward = { -std::sin(m_previewCameraYaw) * std::cos(m_previewCameraPitch),
                    -std::sin(m_previewCameraPitch), -std::cos(m_previewCameraYaw) * std::cos(m_previewCameraPitch) };
                // f は XMLoadFloat3 から取得した f。XMVector3Cross に渡すときに使う。
                const auto f = DirectX::XMLoadFloat3(&forward);
                // right は XMVector3Normalize から取得した right。XMVector3Cross に渡すときに使う。
                const auto right = DirectX::XMVector3Normalize(DirectX::XMVector3Cross(DirectX::XMVectorSet(0, 1, 0, 0), f));
                // up は XMVector3Cross から取得した up。XMVectorScale に渡すときに使う。
                const auto up = DirectX::XMVector3Cross(f, right);
                // target は XMLoadFloat3 から取得した 対象。XMVectorAdd に渡すときに使う。
                auto target = DirectX::XMLoadFloat3(&m_previewCameraTarget);

                if (ImGui::IsMouseDragging(2, 0))
                    target = DirectX::XMVectorAdd(target, DirectX::XMVectorAdd(
                        DirectX::XMVectorScale(right, -io.MouseDelta.x * m_previewCameraZoom * 0.0025f),
                        DirectX::XMVectorScale(up, io.MouseDelta.y * m_previewCameraZoom * 0.0025f)));
                if (ImGui::IsMouseDown(1))
                {
                    // speed は 速度を保持し、XMVectorScale に渡すときに使う。
                    const float speed = io.DeltaTime * (io.KeyShift ? 8 : 2);
                    // z は Z座標を保持し、XMVectorScale に渡すときに使う。
                    const float z = (ImGui::IsKeyDown(ImGuiKey_W) ? 1.0f : 0) - (ImGui::IsKeyDown(ImGuiKey_S) ? 1.0f : 0);
                    // x は X座標を保持し、RenderPreview3D に渡すときに使う。
                    const float x = (ImGui::IsKeyDown(ImGuiKey_D) ? 1.0f : 0) - (ImGui::IsKeyDown(ImGuiKey_A) ? 1.0f : 0);
                    target = DirectX::XMVectorAdd(target, DirectX::XMVectorAdd(DirectX::XMVectorScale(f, z * speed), DirectX::XMVectorScale(right, x * speed)));
                }

                DirectX::XMStoreFloat3(&m_previewCameraTarget, target);
                m_previewCameraZoom = std::max(0.01f, std::min(1000.0f, m_previewCameraZoom * std::pow(0.85f, io.MouseWheel)));
            }
        }
    }

    ImGui::End();
}

// プレビュー カメラを初期状態に戻す。
void SceneAttackEditor::ResetPreviewCamera()
{
    m_previewCameraYaw = DirectX::XMConvertToRadians(145);
    m_previewCameraPitch = DirectX::XMConvertToRadians(22);
    m_previewCameraZoom = 4.8f; m_previewCameraTarget = {0, 0.65f, 0.45f};
}

// プレビュー モデルのリソースを解放する。
void SceneAttackEditor::ReleasePreviewModel()
{
    SAFE_DELETE(m_previewModel); m_previewModelAttempted = false; m_previewModelId.clear();
    m_previewAnimation = -1; m_animationSeconds = 0; m_previewModelCenter = {}; m_previewModelLongestSize = 1;
}

// プレビュー Resourcesのリソースを解放する。
void SceneAttackEditor::ReleasePreviewResources()
{
    ReleasePreviewModel(); SAFE_DELETE(m_previewDepthStencil); SAFE_DELETE(m_previewRenderTarget);
}

// エディタ PROFILE FUNCTIONを処理する。設定 ウィンドウを描画する。
void SceneAttackEditor::Draw()
{
    EDITOR_PROFILE_FUNCTION();
    DrawSettingsWindow();

    if (auto* a = GetSelectedAttack())
    {
        EnsurePreviewModel(*a);
        // maximum は PlaybackFrames から取得した 最大。後続処理を続けられるか判定するために使う。
        const int maximum = PlaybackFrames();

        if (m_playing)
        {
            m_previewFrame += ImGui::GetIO().DeltaTime * a->framesPerSecond * m_playbackSpeed;

            if (m_previewFrame >= maximum)
            {
                if (m_loopPlayback) m_previewFrame = std::fmod(m_previewFrame, static_cast<float>(maximum));
                else { m_previewFrame = static_cast<float>(maximum) - 0.0001f; m_playing = false; }
            }
        }

        m_previewFrame = std::max(0.0f, std::min(static_cast<float>(maximum) - 0.0001f, m_previewFrame));
    }

    DrawTimelineWindow(); DrawFrameWindow(); DrawPreview(); DrawSaveConfirmation();
}
