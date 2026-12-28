#include "roads.h"
#include <cstdio>
#include <cwchar>

namespace {
HMODULE self;
volatile LONG started;

const char* result(roads::Status status) {
    switch (status) {
    case roads::Status::active:      return "ACTIVE  5/5 visual changes applied. Steam 1.10.89.0.";
    case roads::Status::unsupported: return "OFF  Unexpected DS2 image.";
    case roads::Status::conflict:    return "OFF  Road code differs. Check build and other mods.";
    case roads::Status::failed:      return "OFF  Could not apply changes. No edits retained.";
    case roads::Status::critical:    return "ERROR  Could not confirm cleanup. Restart without this mod.";
    }
    return "OFF  Unexpected status.";
}

void initialize() {
    wchar_t exe[1024]{}, path[1024]{};
    const DWORD a = GetModuleFileNameW(nullptr, exe, 1024);
    const DWORD b = GetModuleFileNameW(self, path, 1024);
    if (!a || a >= 1024 || !b || b >= 1024) return;
    const auto name = std::wcsrchr(exe, L'\\');
    if (!name || _wcsicmp(name + 1, L"DS2.exe")) return;
    auto ext = std::wcsrchr(path, L'.');
    if (!ext || _wcsicmp(ext, L".asi")) return;
    wcscpy_s(ext, 5, L".ini");
    const auto setting = roads::setting(path);
    const char* line = "OFF  Missing or invalid INI. Set Enabled to 0 or 1.";
    if (setting == roads::Setting::disabled) line = "OFF  Enabled=0. Original visuals.";
    if (setting == roads::Setting::enabled) {
        line = "OFF  DS2.exe SHA-256 mismatch or file not readable. Requires Steam 1.10.89.0.";
        if (roads::matchesBuild(exe))
            line = result(roads::apply(reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr))));
    }
    wcscpy_s(ext, 5, L".log");
    char msg[256];
    const int n = sprintf_s(msg, "DS2 Open Roads " MOD_VERSION " | %s\r\n", line);
    OutputDebugStringA(msg);
    HANDLE log = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (log != INVALID_HANDLE_VALUE) {
        DWORD written;
        WriteFile(log, msg, static_cast<DWORD>(n), &written, nullptr);
        CloseHandle(log);
    }
}

DWORD WINAPI worker(void* reference) {
    initialize();
    FreeLibraryAndExitThread(static_cast<HMODULE>(reference), 0);
}
} // namespace

extern "C" __declspec(dllexport) void InitializeASI() {
    if (InterlockedCompareExchange(&started, 1, 0)) return;
    HMODULE reference{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(&self), &reference)) {
        InterlockedExchange(&started, 0);
        return;
    }
    HANDLE thread = CreateThread(nullptr, 0, worker, reference, 0, nullptr);
    if (thread) CloseHandle(thread);
    else {
        FreeLibrary(reference);
        InterlockedExchange(&started, 0);
    }
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = instance;
        InitializeASI();
    }
    return TRUE;
}
