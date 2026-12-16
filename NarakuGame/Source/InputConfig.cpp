#include "InputConfig.h"
#include <fstream>
#include <sstream>
#include <Xinput.h>
#include <unordered_map>

// Instance()を取得する。
InputConfig& InputConfig::GetInstance()
{
    // instance は instanceを保持し、処理結果として呼び出し元へ返す。
    static InputConfig instance;
    return instance;
}

// InputConfig のインスタンスを初期化する。
InputConfig::InputConfig()
{
    SetDefaults();
    LoadFromFile();
}

// 既定 Bindingsを取得する。
InputBindings InputConfig::GetDefaultBindings()
{
    // b は bを保持し、処理結果として呼び出し元へ返す。
    InputBindings b{};

    // --- キーボード＆マウス初期値 ---
    b.kbmBindings[static_cast<int>(GameAction::MoveUp)] = 'W';
    b.kbmBindings[static_cast<int>(GameAction::MoveDown)] = 'S';
    b.kbmBindings[static_cast<int>(GameAction::MoveLeft)] = 'A';
    b.kbmBindings[static_cast<int>(GameAction::MoveRight)] = 'D';
    b.kbmBindings[static_cast<int>(GameAction::Attack)] = MOUSE_BUTTON_LEFT;
    b.kbmBindings[static_cast<int>(GameAction::Interact)] = 'F';
    b.kbmBindings[static_cast<int>(GameAction::Jump)] = VK_SPACE;
    b.kbmBindings[static_cast<int>(GameAction::DashStep)] = VK_SHIFT;
    b.kbmBindings[static_cast<int>(GameAction::Skill)] = 'Q';
    b.kbmBindings[static_cast<int>(GameAction::MenuMap)] = 'E';
    b.kbmBindings[static_cast<int>(GameAction::MenuInventory)] = 'I';
    b.kbmBindings[static_cast<int>(GameAction::MenuSettings)] = VK_ESCAPE;
    b.kbmBindings[static_cast<int>(GameAction::CameraZoomHold)] = 0;
    b.kbmBindings[static_cast<int>(GameAction::ToggleLight)] = 0;
    b.kbmBindings[static_cast<int>(GameAction::HookTrial)] = 'G';

    // --- XInput初期値 ---
    b.xinputBindings[static_cast<int>(GameAction::MoveUp)] = XINPUT_GAMEPAD_DPAD_UP;
    b.xinputBindings[static_cast<int>(GameAction::MoveDown)] = XINPUT_GAMEPAD_DPAD_DOWN;
    b.xinputBindings[static_cast<int>(GameAction::MoveLeft)] = XINPUT_GAMEPAD_DPAD_LEFT;
    b.xinputBindings[static_cast<int>(GameAction::MoveRight)] = XINPUT_GAMEPAD_DPAD_RIGHT;
    b.xinputBindings[static_cast<int>(GameAction::Attack)] = XINPUT_GAMEPAD_RIGHT_SHOULDER;
    b.xinputBindings[static_cast<int>(GameAction::Interact)] = XINPUT_GAMEPAD_X;
    b.xinputBindings[static_cast<int>(GameAction::Jump)] = XINPUT_GAMEPAD_A;
    b.xinputBindings[static_cast<int>(GameAction::DashStep)] = XINPUT_GAMEPAD_B;
    b.xinputBindings[static_cast<int>(GameAction::Skill)] = XINPUT_VIRTUAL_LT;
    b.xinputBindings[static_cast<int>(GameAction::MenuMap)] = XINPUT_GAMEPAD_Y;
    b.xinputBindings[static_cast<int>(GameAction::MenuInventory)] = 0;
    b.xinputBindings[static_cast<int>(GameAction::MenuSettings)] = XINPUT_GAMEPAD_START;
    b.xinputBindings[static_cast<int>(GameAction::CameraZoomHold)] = XINPUT_GAMEPAD_LEFT_SHOULDER;
    b.xinputBindings[static_cast<int>(GameAction::ToggleLight)] = 0;
    b.xinputBindings[static_cast<int>(GameAction::HookTrial)] = XINPUT_VIRTUAL_RT;

    // --- DirectInput初期値 ---
    b.dinputBindings[static_cast<int>(GameAction::MoveUp)] = DINPUT_POV_UP;
    b.dinputBindings[static_cast<int>(GameAction::MoveDown)] = DINPUT_POV_DOWN;
    b.dinputBindings[static_cast<int>(GameAction::MoveLeft)] = DINPUT_POV_LEFT;
    b.dinputBindings[static_cast<int>(GameAction::MoveRight)] = DINPUT_POV_RIGHT;
    b.dinputBindings[static_cast<int>(GameAction::Attack)] = 5;
    b.dinputBindings[static_cast<int>(GameAction::Interact)] = 2;
    b.dinputBindings[static_cast<int>(GameAction::Jump)] = 0;
    b.dinputBindings[static_cast<int>(GameAction::DashStep)] = 1;
    b.dinputBindings[static_cast<int>(GameAction::Skill)] = 6;
    b.dinputBindings[static_cast<int>(GameAction::MenuMap)] = 3;
    b.dinputBindings[static_cast<int>(GameAction::MenuInventory)] = -1;
    b.dinputBindings[static_cast<int>(GameAction::MenuSettings)] = 9;
    b.dinputBindings[static_cast<int>(GameAction::CameraZoomHold)] = 4;
    b.dinputBindings[static_cast<int>(GameAction::ToggleLight)] = -1;

    // bを返す。
    return b;
}

// Defaultsを設定する。
void InputConfig::SetDefaults()
{
    m_bindings = GetDefaultBindings();
}

// Bindingを取得する。
int InputConfig::GetBinding(GameAction action, int deviceType) const
{
    // idx は idxを保持し、配列や一覧の参照位置を指定する。
    const int idx = static_cast<int>(action);

    if (idx < 0 || idx >= static_cast<int>(GameAction::Count)) return (deviceType == 2 ? -1 : 0);

    // (deviceType) に応じて 0 と 1 と 2 と 既定値 などの処理を振り分ける。
    switch (deviceType)
    {
    case 0: return m_bindings.kbmBindings[idx];
    case 1: return m_bindings.xinputBindings[idx];
    case 2: return m_bindings.dinputBindings[idx];
    default: return (deviceType == 2 ? -1 : 0);
    }
}

// Bindingを設定する。
void InputConfig::SetBinding(GameAction action, int deviceType, int code)
{
    // idx は idxを保持し、配列や一覧の参照位置を指定する。
    const int idx = static_cast<int>(action);

    if (idx < 0 || idx >= static_cast<int>(GameAction::Count)) return;

    // (deviceType) に応じて 0 と 1 と 2 などの処理を振り分ける。
    switch (deviceType)
    {
    case 0: m_bindings.kbmBindings[idx] = code; break;
    case 1: m_bindings.xinputBindings[idx] = code; break;
    case 2: m_bindings.dinputBindings[idx] = code; break;
    }
}

// From ファイルを読み込む。
bool InputConfig::LoadFromFile(const char* filepath)
{
    std::ifstream file(filepath);

    if (!file.is_open()) return false;

    // 線を用意する。
    // line は lineを保持し、条件を満たすか判定するために使う。
    std::string line;

    // 条件 (std::getline(file, line)) を満たす間繰り返す。各回で 値を更新する。m_bindings.rightStickXAxisを更新する。
    while (std::getline(file, line))
    {
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;

        // eqPosを用意する。
        // eqPos は find から取得した eq 位置。後続処理を続けられるか判定するために使う。
        const size_t eqPos = line.find('=');

        if (eqPos == std::string::npos) continue;

        // キーを用意する。
        // key は substr から取得した キー。後続処理を続けられるか判定するために使う。
        const std::string key = line.substr(0, eqPos);
        // valStr は substr から取得した valStr。stoi に渡すときに使う。
        const std::string valStr = line.substr(eqPos + 1);
        // value は 値を保持し、条件を満たすか判定するために使う。
        int value = 0;

        try {
            value = std::stoi(valStr, nullptr, 0); // 16進数(0x)も対応
        } catch (...) {
            continue;
        }

        // 条件 (key == "DIN_RightStickX") を確認する。
        if (key == "DIN_RightStickX") { if (value >= 0 && value < 6) m_bindings.rightStickXAxis = value; continue; }
        if (key == "DIN_RightStickY") { if (value >= 0 && value < 6) m_bindings.rightStickYAxis = value; continue; }
        if (key == "DIN_InvertY") { m_bindings.rightStickInvertY = value != 0; continue; }
        try {
        // key format: "KBM_ActionIdx", "XIN_ActionIdx", "DIN_ActionIdx"
        if (key.rfind("KBM_", 0) == 0)
        {
            // act は actを保持し、配列や一覧の参照位置を指定する。
            int act = std::stoi(key.substr(4));

            if (act >= 0 && act < static_cast<int>(GameAction::Count))
                m_bindings.kbmBindings[act] = value;
        }
        else if (key.rfind("XIN_", 0) == 0)
        {
            // act は actを保持し、配列や一覧の参照位置を指定する。
            int act = std::stoi(key.substr(4));

            if (act >= 0 && act < static_cast<int>(GameAction::Count))
                m_bindings.xinputBindings[act] = value;
        }
        else if (key.rfind("DIN_", 0) == 0)
        {
            // act は actを保持し、配列や一覧の参照位置を指定する。
            int act = std::stoi(key.substr(4));

            if (act >= 0 && act < static_cast<int>(GameAction::Count))
                m_bindings.dinputBindings[act] = value;
        }
        } catch (const std::exception&) { continue; }
    }

    return true;
}

// To ファイルを保存する。
bool InputConfig::SaveToFile(const char* filepath) const
{
    std::ofstream file(filepath);

    if (!file.is_open()) return false;

    file << "# Naraku Game Input Configuration\n\n";

    file << "[KeyboardMouse]\n";

    // iがstatic_cast<int>(GameAction::Count)未満の範囲を順に処理する。
    for (int i = 0; i < static_cast<int>(GameAction::Count); ++i)
    {
        file << "KBM_" << i << "=" << m_bindings.kbmBindings[i]
             << " # " << GetActionName(static_cast<GameAction>(i)) << "\n";
    }

    file << "\n[XInput]\n";

    // iがstatic_cast<int>(GameAction::Count)未満の範囲を順に処理する。
    for (int i = 0; i < static_cast<int>(GameAction::Count); ++i)
    {
        file << "XIN_" << i << "=" << m_bindings.xinputBindings[i]
             << " # " << GetActionName(static_cast<GameAction>(i)) << "\n";
    }

    file << "\n[DirectInput]\n";

    // iがstatic_cast<int>(GameAction::Count)未満の範囲を順に処理する。
    for (int i = 0; i < static_cast<int>(GameAction::Count); ++i)
    {
        file << "DIN_" << i << "=" << m_bindings.dinputBindings[i]
             << " # " << GetActionName(static_cast<GameAction>(i)) << "\n";
    }

    file << "DIN_RightStickX=" << m_bindings.rightStickXAxis << "\n";
    file << "DIN_RightStickY=" << m_bindings.rightStickYAxis << "\n";
    file << "DIN_InvertY=" << m_bindings.rightStickInvertY << "\n";
    file.flush();
    return file.good();
}

// 操作 Nameを取得する。
const char* InputConfig::GetActionName(GameAction action)
{
    // (action) に応じて GameAction::MoveUp と GameAction::MoveDown と GameAction::MoveLeft と GameAction::MoveRight と GameAction::Attack などの処理を振り分ける。
    switch (action)
    {
    case GameAction::MoveUp:         return u8"上移動";
    case GameAction::MoveDown:       return u8"下移動";
    case GameAction::MoveLeft:       return u8"左移動";
    case GameAction::MoveRight:      return u8"右移動";
    case GameAction::Attack:         return u8"攻撃";
    case GameAction::Interact:       return u8"調べる / 利用";
    case GameAction::Jump:           return u8"ジャンプ";
    case GameAction::DashStep:       return u8"ダッシュ / ステップ";
    case GameAction::Skill:          return u8"精神力スキル";
    case GameAction::MenuMap:        return u8"地図を開く";
    case GameAction::MenuInventory:  return u8"所持品を開く";
    case GameAction::MenuSettings:   return u8"設定 / メニュー";
    case GameAction::CameraZoomHold: return u8"カメラ拡縮ホールド";
    case GameAction::ToggleLight:    return u8"携帯ライト 点灯 / 消灯";
    case GameAction::HookTrial:      return u8"フック（試作）";
    default:                         return u8"不明";
    }
}

// 操作 Descriptionを取得する。
const char* InputConfig::GetActionDescription(GameAction action)
{
    // (action) に応じて GameAction::Attack と GameAction::Interact と GameAction::Jump と GameAction::DashStep と GameAction::Skill などの処理を振り分ける。
    switch (action)
    {
    case GameAction::Attack:         return u8"前方60度範囲へ攻撃（マウス方向または向いている方向）";
    case GameAction::Interact:       return u8"採取ポイントの調査、施設やゲートの利用、会話";
    case GameAction::Jump:           return u8"足場を飛び越える";
    case GameAction::DashStep:       return u8"短押しでステップ回避、長押しでスタミナ消費ダッシュ";
    case GameAction::Skill:          return u8"短押しでスキル1（探知）、長押しでスキル2（瞑想）";
    case GameAction::MenuMap:        return u8"統合メニューの地図タブを開く";
    case GameAction::MenuInventory:  return u8"統合メニューの所持品タブを開く";
    case GameAction::MenuSettings:   return u8"統合メニューの設定タブを開く";
    case GameAction::CameraZoomHold: return u8"押しながら右スティック前後でカメラ距離を調整";
    case GameAction::ToggleLight:    return u8"所持中の携帯ライトを点灯または消灯する";
    case GameAction::HookTrial:      return u8"試作エリアで足場へ牽引し、再入力で解除する";
    default:                         return "";
    }
}

// Kbm キー Nameを取得する。
std::string InputConfig::GetKbmKeyName(int code)
{
    if (code == 0) return u8"なし";
    if (code == MOUSE_BUTTON_LEFT) return u8"左クリック";
    if (code == MOUSE_BUTTON_RIGHT) return u8"右クリック";
    if (code == MOUSE_BUTTON_MIDDLE) return u8"中クリック";
    if (code == VK_SPACE) return "Space";
    if (code == VK_SHIFT || code == VK_LSHIFT || code == VK_RSHIFT) return "Shift";
    if (code == VK_ESCAPE) return "Esc";
    if (code == VK_RETURN) return "Enter";
    if (code == VK_TAB) return "Tab";
    if (code == VK_CONTROL || code == VK_LCONTROL || code == VK_RCONTROL) return "Ctrl";
    if (code == VK_UP) return u8"↑ (Up)";
    if (code == VK_DOWN) return u8"↓ (Down)";
    if (code == VK_LEFT) return u8"← (Left)";
    if (code == VK_RIGHT) return u8"→ (Right)";

    // 条件 (code >= 'A' && code <= 'Z') を確認する。
    if (code >= 'A' && code <= 'Z')
    {
        return std::string(1, static_cast<char>(code));
    }

    if (code >= '0' && code <= '9')
    {
        return std::string(1, static_cast<char>(code));
    }

    // bufを用意する。
    // buf は bufを保持し、処理結果として呼び出し元へ返す。
    char buf[32];
    snprintf(buf, sizeof(buf), "Key(0x%X)", code);
    return buf;
}

// X 入力 ボタン Nameを取得する。
std::string InputConfig::GetXInputButtonName(int code)
{
    if (code == 0) return u8"なし";
    if (code == XINPUT_GAMEPAD_A) return "A";
    if (code == XINPUT_GAMEPAD_B) return "B";
    if (code == XINPUT_GAMEPAD_X) return "X";
    if (code == XINPUT_GAMEPAD_Y) return "Y";
    if (code == XINPUT_GAMEPAD_LEFT_SHOULDER) return "LB";
    if (code == XINPUT_GAMEPAD_RIGHT_SHOULDER) return "RB";
    if (code == XINPUT_VIRTUAL_LT) return "LT";
    if (code == XINPUT_VIRTUAL_RT) return "RT";
    if (code == XINPUT_GAMEPAD_START) return "START";
    if (code == XINPUT_GAMEPAD_BACK) return "BACK";
    if (code == XINPUT_GAMEPAD_LEFT_THUMB) return "L-Thumb";
    if (code == XINPUT_GAMEPAD_RIGHT_THUMB) return "R-Thumb";
    if (code == XINPUT_GAMEPAD_DPAD_UP) return u8"十字キー上";
    if (code == XINPUT_GAMEPAD_DPAD_DOWN) return u8"十字キー下";
    if (code == XINPUT_GAMEPAD_DPAD_LEFT) return u8"十字キー左";
    if (code == XINPUT_GAMEPAD_DPAD_RIGHT) return u8"十字キー右";

    // bufを用意する。
    // buf は bufを保持し、処理結果として呼び出し元へ返す。
    char buf[32];
    snprintf(buf, sizeof(buf), "Btn(0x%X)", code);
    return buf;
}

// D 入力 ボタン Nameを取得する。
std::string InputConfig::GetDInputButtonName(int code)
{
    if (code < 0) return u8"なし";
    if (code == DINPUT_POV_UP) return u8"POV 上";
    if (code == DINPUT_POV_DOWN) return u8"POV 下";
    if (code == DINPUT_POV_LEFT) return u8"POV 左";
    if (code == DINPUT_POV_RIGHT) return u8"POV 右";
    if (code == DINPUT_AXIS_Z_POS) return "Z Axis +";
    if (code == DINPUT_AXIS_Z_NEG) return "Z Axis -";
    if (code == DINPUT_AXIS_RZ_POS) return "RZ Axis +";
    if (code == DINPUT_AXIS_RZ_NEG) return "RZ Axis -";

    // bufを用意する。
    // buf は bufを保持し、処理結果として呼び出し元へ返す。
    char buf[32];
    snprintf(buf, sizeof(buf), "Button %d", code + 1);
    return buf;
}

// 操作 Prompt Textを取得する。
std::string InputConfig::GetActionPromptText(GameAction action, ActiveInputDevice activeDevice, bool isDirectInput) const
{
    // idx は idxを保持し、配列や一覧の参照位置を指定する。
    const int idx = static_cast<int>(action);

    if (idx < 0 || idx >= static_cast<int>(GameAction::Count)) return "";

    // 条件 (activeDevice == ActiveInputDevice::KeyboardMouse) を確認する。
    if (activeDevice == ActiveInputDevice::KeyboardMouse)
    {
        return "[" + GetKbmKeyName(m_bindings.kbmBindings[idx]) + "]";
    }
    else
    {
        if (isDirectInput)
        {
            return "[" + GetDInputButtonName(m_bindings.dinputBindings[idx]) + "]";
        }
        else
        {
            return "[" + GetXInputButtonName(m_bindings.xinputBindings[idx]) + "]";
        }
    }
}
