#include <windows.h>

#include "Defines.h"
#include "DirectX.h"
#include "Input.h"
#include "Main.h"
#include "SceneNaraku.h"
#include "imgui_impl_win32.h"

#include <crtdbg.h>
#include <direct.h>
#include <cstring>
#include <fstream>

#pragma comment(lib, "winmm.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);

namespace
{
    // 現在の全画面表示状態。同じ表示モードへの切り替えを省き、トグル時は現在値の反対を指定する。
    bool g_fullscreen = false;
    // メインウィンドウのハンドル。初期化、全画面切り替え、終了時の破棄に使う。
    HWND g_window = nullptr;
    // 全画面にする直前のウィンドウ位置と表示状態。ウィンドウ表示へ戻すときに復元する。
    WINDOWPLACEMENT g_placement = { sizeof(WINDOWPLACEMENT) };
    // 全画面へ切り替える前の標準ウィンドウスタイル。元の枠やタイトルバーの設定を復元する。
    DWORD g_windowStyle = 0;
    // 全画面へ切り替える前の拡張ウィンドウスタイル。ウィンドウ表示へ戻す際に標準スタイルとともに復元する。
    DWORD g_windowExStyle = 0;

    // DirectoryExists の条件を判定して結果を返す。
    bool DirectoryExists(const wchar_t* path)
    {
        // 指定パスの属性。取得の成否とディレクトリ属性から、フォルダの有無を判定する。
        const DWORD attributes = GetFileAttributesW(path);
        return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }

    // *separatorを更新する。現在 Directory Wを設定する。
    void ConfigureRuntimeWorkingDirectory()
    {
        if (DirectoryExists(L"Assets"))
        {
            return;
        }

        // executablePath は executable パスを保持し、条件を満たすか判定するために使う。
        wchar_t executablePath[MAX_PATH] = {};

        if (GetModuleFileNameW(nullptr, executablePath, MAX_PATH) == 0)
        {
            return;
        }

        // separator は wcsrchr から取得した separator。後続処理を続けられるか判定するために使う。
        wchar_t* separator = wcsrchr(executablePath, L'\\');

        if (separator != nullptr)
        {
            *separator = L'\0';
            SetCurrentDirectoryW(executablePath);
        }
    }

    // Directory_Wを作成する。
    void MigrateLegacySaveIfNeeded()
    {
        // destinationDirectory は 移動先 Directoryを保持し、CreateDirectoryW に渡すときに使う。
        const wchar_t* destinationDirectory = L"Assets\\Save";
        // destination は 移動先を保持し、条件を満たすか判定するために使う。
        const wchar_t* destination = L"Assets\\Save\\naraku_save.dat";

        if (GetFileAttributesW(destination) != INVALID_FILE_ATTRIBUTES)
        {
            return;
        }

        // Directory_Wを作成する。
        CreateDirectoryW(L"Assets", nullptr);
        CreateDirectoryW(destinationDirectory, nullptr);
        const wchar_t* candidates[] =
        {
            L"Assets\\Save\\naraku_proto_save.dat",
            L"..\\Assets\\Save\\naraku_proto_save.dat",
            L"..\\DX22_Project\\Assets\\Save\\naraku_proto_save.dat",
            L"..\\..\\..\\Assets\\Save\\naraku_proto_save.dat",
            L"..\\..\\..\\DX22_Project\\Assets\\Save\\naraku_proto_save.dat",
            L"..\\..\\..\\NarakuGame\\Assets\\Save\\naraku_proto_save.dat"
        };

        // candidatesの要素数分を順に処理する。
        for (const wchar_t* source : candidates)
        {
            if (GetFileAttributesW(source) != INVALID_FILE_ATTRIBUTES &&
                CopyFileW(source, destination, TRUE))
            {
                break;
            }
        }
    }

    // ウィンドウ Fullscreenを設定する。
    void SetWindowFullscreen(HWND window, bool fullscreen)
    {
        if (window == nullptr || fullscreen == g_fullscreen)
        {
            return;
        }

        // 条件 (fullscreen) を確認する。
        if (fullscreen)
        {
            g_windowStyle = static_cast<DWORD>(GetWindowLongPtr(window, GWL_STYLE));
            g_windowExStyle = static_cast<DWORD>(GetWindowLongPtr(window, GWL_EXSTYLE));
            GetWindowPlacement(window, &g_placement);
            // monitorInfo は monitorInfoを保持し、GetMonitorInfo に渡すときに使う。
            MONITORINFO monitorInfo = { sizeof(MONITORINFO) };
            GetMonitorInfo(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitorInfo);
            SetWindowLongPtr(window, GWL_STYLE, WS_POPUP | WS_VISIBLE);
            SetWindowLongPtr(window, GWL_EXSTYLE, WS_EX_APPWINDOW);
            SetWindowPos(window, HWND_TOP, monitorInfo.rcMonitor.left, monitorInfo.rcMonitor.top,
                monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left,
                monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top,
                SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        }
        else
        {
            SetWindowLongPtr(window, GWL_STYLE, g_windowStyle);
            SetWindowLongPtr(window, GWL_EXSTYLE, g_windowExStyle);
            SetWindowPlacement(window, &g_placement);
            SetWindowPos(window, nullptr, 0, 0, 0, 0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER |
                SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        }

        g_fullscreen = fullscreen;
    }
}

// App_Fullscreenを設定する。
void SetAppFullscreen(bool fullscreen) { SetWindowFullscreen(g_window, fullscreen); }
// App_Fullscreenを切り替える。
void ToggleAppFullscreen() { SetWindowFullscreen(g_window, !g_fullscreen); }
// App_Fullscreenに該当するか判定する。
bool IsAppFullscreen() { return g_fullscreen; }

// App_Fullscreenを切り替える。Mouse_Wheel_Deltaを積む。
LRESULT CALLBACK NarakuGameWndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_KEYDOWN && wParam == VK_F11 && (lParam & 0x40000000) == 0)
    {
        ToggleAppFullscreen();
        return 0;
    }

    if (message == WM_MOUSEWHEEL)
    {
        PushMouseWheelDelta(static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) /
            static_cast<float>(WHEEL_DELTA));
    }

    if (ImGui_ImplWin32_WndProcHandler(window, message, wParam, lParam))
    {
        return TRUE;
    }

    // (message) に応じて WM サイズ と WM_DESTROY と 既定値 などの処理を振り分ける。
    switch (message)
    {
    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED)
        {
            OnResizeDirectX(LOWORD(lParam), HIWORD(lParam));
        }

        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window, message, wParam, lParam);
    }
}

// _CrtSetDbgFlagを処理する。Configure 実行時 Working Directoryを処理する。
int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR commandLine, int commandShow)
{
#ifdef _DEBUG
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif
    ConfigureRuntimeWorkingDirectory();
    // verifyWebTerrain は verify Web 地形のフラグ。条件分岐の切り替えに使う。
    const bool verifyWebTerrain = commandLine != nullptr &&
        std::strstr(commandLine, "--verify-web-terrain") != nullptr;
    const bool verifyCampaignStart = commandLine && std::strstr(commandLine, "--verify-web-campaign-start");
    const bool verifyCampaignContinue = commandLine && std::strstr(commandLine, "--verify-web-campaign-continue");
    const bool verifying = verifyWebTerrain || verifyCampaignStart || verifyCampaignContinue;
    if (!verifying) MigrateLegacySaveIfNeeded();
    // windowClass は ウィンドウ Classを保持し、条件を満たすか判定するために使う。
    WNDCLASSEXW windowClass = {};
    windowClass.cbSize = sizeof(WNDCLASSEXW);
    windowClass.style = CS_CLASSDC | CS_DBLCLKS;
    windowClass.lpfnWndProc = NarakuGameWndProc;
    windowClass.hInstance = instance;
    windowClass.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    windowClass.hIconSm = windowClass.hIcon;
    windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    windowClass.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    windowClass.lpszClassName = L"NarakuTowerGameWindow";

    if (!RegisterClassExW(&windowClass))
    {
        return 1;
    }

    // rectangleを用意する。
    // rectangle は rectangleを保持し、AdjustWindowRectEx に渡すときに使う。
    RECT rectangle = { 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT };
    // style は styleを保持し、AdjustWindowRectEx に渡すときに使う。
    const DWORD style = WS_CAPTION | WS_SYSMENU;
    // extendedStyle は extendedStyleを保持し、AdjustWindowRectEx に渡すときに使う。
    const DWORD extendedStyle = WS_EX_OVERLAPPEDWINDOW;
    AdjustWindowRectEx(&rectangle, style, FALSE, extendedStyle);
    g_window = CreateWindowExW(extendedStyle, windowClass.lpszClassName, L"奈落塔", style,
        CW_USEDEFAULT, CW_USEDEFAULT, rectangle.right - rectangle.left,
        rectangle.bottom - rectangle.top, nullptr, nullptr, instance, nullptr);
    if (g_window == nullptr)
    {
        UnregisterClassW(windowClass.lpszClassName, instance);
        return 1;
    }

    // Show ウィンドウを処理する。
    ShowWindow(g_window, verifying ? SW_HIDE : commandShow);
    UpdateWindow(g_window);
    // client は clientを保持し、GetClientRect に渡すときに使う。
    RECT client = {};
    GetClientRect(g_window, &client);

    if (FAILED(Init(g_window, client.right - client.left, client.bottom - client.top)))
    {
        UnregisterClassW(windowClass.lpszClassName, instance);
        return 1;
    }

    // 条件 (verifyWebTerrain) を確認する。
    if (verifying)
    {
        // error は エラーを保持し、VerifyWebTerrainTrial に渡すときに使う。
        std::string error;
        // verified は verifiedのフラグ。判定結果として呼び出し元に返す。
        const bool verified = verifyWebTerrain ? SceneNaraku::VerifyWebTerrainTrial(error)
            : SceneNaraku::VerifyWebCampaign(verifyCampaignContinue, error);
        CreateDirectoryW(L"Assets/Temp", nullptr);
        // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
        std::ofstream result(verifyWebTerrain ? "Assets/Temp/web_terrain_result.txt"
            : "Assets/Temp/web_campaign_result.txt");
        result << (verified ? "OK" : error);
        result.close();
        Uninit();
        DestroyWindow(g_window);
        UnregisterClassW(windowClass.lpszClassName, instance);
        return verified ? 0 : 2;
    }

    timeBeginPeriod(1);
    // previousFrame は timeGetTime から取得した 直前 フレーム。後続処理を続けられるか判定するために使う。
    DWORD previousFrame = timeGetTime();
    // message は messageを保持し、条件を満たすか判定するために使う。
    MSG message = {};
    // running は runningのフラグ。条件分岐の切り替えに使う。
    bool running = true;

    // 条件 (running) を満たす間繰り返す。各回で runningを更新する。TranslateMessageを処理する。
    while (running)
    {
        // 条件 (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE)) を満たす間繰り返す。各回で runningを更新する。TranslateMessageを処理する。
        while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE))
        {
            if (message.message == WM_QUIT)
            {
                running = false;
                break;
            }

            TranslateMessage(&message);
            DispatchMessage(&message);
        }

        if (!running)
        {
            break;
        }

        // nowを用意する。
        // now は timeGetTime から取得した now。後続処理を続けられるか判定するために使う。
        const DWORD now = timeGetTime();

        if (static_cast<float>(now - previousFrame) >= 1000.0f / fFPS)
        {
            Update();
            Draw();
            previousFrame = now;
        }
    }

    // 時間 End Periodを処理する。
    timeEndPeriod(1);
    Uninit();
    UnregisterClassW(windowClass.lpszClassName, instance);
    return 0;
}
