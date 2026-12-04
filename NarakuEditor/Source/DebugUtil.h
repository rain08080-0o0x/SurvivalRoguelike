#pragma once

#include <windows.h>
#include <cstdarg>
#include <cstdio>

/// @brief va 開始を処理する。vsnprintf_sを処理する。
static void DebugLog(const char* fmt, ...)
{
    // buf は bufを保持し、vsnprintf_s に渡すときに使う。
    char buf[1024];

    // argsを用意する。
    // args は argsを保持し、va_start に渡すときに使う。
    va_list args;
    va_start(args, fmt);
    vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, args);
    va_end(args);

    // Output デバッグ String Aを処理する。
    OutputDebugStringA(buf);
}

/// @brief QueryPerformanceCounterを処理する。
static double NowMS()
{
    // freq は freqを保持し、処理結果として呼び出し元へ返す。
    static LARGE_INTEGER freq = [] {
        // f は fを保持し、処理結果として呼び出し元へ返す。
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return f;
        }();

    // nowを用意する。
    // now は nowを保持し、処理結果として呼び出し元へ返す。
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart * 1000.0 / (double)freq.QuadPart;
}
