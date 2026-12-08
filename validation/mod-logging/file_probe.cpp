#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cwchar>
#include "../../tools/native/configured_log.hpp"

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 1;
    wchar_t path[1024]{};
    const auto enabled = ds2log::configurePath(nullptr, L"fixture.ini", L"Test", L"output.log", path);
    if (!enabled) return path[0] == 0 ? 10 : 1;

    const bool replace = wcscmp(argv[1], L"replace") == 0;
    HANDLE file = ds2log::openSessionLog(path, replace ? ds2log::Mode::replace : ds2log::Mode::append);
    if (file == INVALID_HANDLE_VALUE) return 11;
    HANDLE second = INVALID_HANDLE_VALUE;
    if (wcscmp(argv[1], L"concurrent") == 0) {
        second = ds2log::openSessionLog(path, ds2log::Mode::append);
        if (second == INVALID_HANDLE_VALUE) return 1;
    }
    DWORD written = 0;
    bool ok = WriteFile(file, "A", 1, &written, nullptr) && written == 1;
    if (second != INVALID_HANDLE_VALUE) {
        ok = ok && WriteFile(second, "B", 1, &written, nullptr) && written == 1;
        CloseHandle(second);
    }
    CloseHandle(file);
    return ok ? 0 : 1;
}
