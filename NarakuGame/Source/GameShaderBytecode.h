#pragma once

#include <windows.h>
#include <d3dcompiler.h>
#include <string>

/// @brief Game シェーダー Bytecodeを読み取る。
inline HRESULT ReadGameShaderBytecode(const wchar_t* name, ID3DBlob** bytecode)
{
    // executable は executableを保持し、GetModuleFileNameW に渡すときに使う。
    wchar_t executable[MAX_PATH]{};
    // length は GetModuleFileNameW から取得した 長さ。後続処理を続けられるか判定するために使う。
    const DWORD length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
    if (length == 0 || length == MAX_PATH) return E_FAIL;
    /// @brief パスを処理する。
    std::wstring path(executable, length);
    path.resize(path.find_last_of(L"\\/") + 1);
    path += L"Assets\\Shaders\\";
    path += name;
    return D3DReadFileToBlob(path.c_str(), bytecode);
}
