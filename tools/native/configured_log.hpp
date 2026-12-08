#pragma once
#include "checked_log.hpp"

namespace ds2log {
#ifndef _WINDOWS_
extern "C" __declspec(dllimport) DWORD __stdcall GetPrivateProfileStringW(
    const wchar_t*, const wchar_t*, const wchar_t*, wchar_t*, DWORD, const wchar_t*);
#endif

template<unsigned N>
bool setBasename(wchar_t (&path)[N], unsigned start, const wchar_t* name) {
    for (unsigned i = 0; start < N; ++i, ++start) {
        path[start] = name[i];
        if (!name[i]) return true;
    }
    path[0] = 0;
    return false;
}

// All names are constants at the call site. A missing or malformed setting
// leaves the output empty and existing files untouched.
template<unsigned N>
bool configurePath(HMODULE module, const wchar_t* iniName, const wchar_t* section,
                   const wchar_t* logName, wchar_t (&path)[N]) {
    DWORD len = GetModuleFileNameW(module, path, N);
    if (!len || len >= N) {
        path[0] = 0;
        return false;
    }
    while (len && path[len-1] != L'\\' && path[len-1] != L'/') --len;
    wchar_t value[8]{};
    if (!len || !setBasename(path, len, iniName) ||
        GetPrivateProfileStringW(section, L"DebugLog", L"0", value, 8, path) != 1 ||
        value[0] != L'1') {
        path[0] = 0;
        return false;
    }
    return setBasename(path, len, logName);
}
}
