#pragma once

// Include after the mod's Win32 declarations. These fields match
// BY_HANDLE_FILE_INFORMATION in the Windows SDK.
namespace ds2log {
#ifndef _WINDOWS_
struct FileInfo {
    DWORD attributes;
    DWORD times[6];
    DWORD volumeSerial;
    DWORD sizeHigh, sizeLow;
    DWORD links;
    DWORD indexHigh, indexLow;
};
static_assert(sizeof(FileInfo) == 52, "Unexpected Win32 file information layout");
extern "C" __declspec(dllimport) int __stdcall GetFileInformationByHandle(HANDLE, FileInfo*);
extern "C" __declspec(dllimport) int __stdcall SetEndOfFile(HANDLE);
extern "C" __declspec(dllimport) DWORD __stdcall GetFileType(HANDLE);
extern "C" __declspec(dllimport) void __stdcall OutputDebugStringA(const char*);
#endif

// Some callers pass a length-delimited message. The debugger API requires a
// null-terminated string and must never read beyond the caller's buffer.
inline void reportToDebugger(const char* text, DWORD length) {
    if (!text) return;
    while (length) {
        char part[256];
        DWORD count = length < sizeof(part) ? length : sizeof(part) - 1;
        for (DWORD i = 0; i < count; ++i) part[i] = text[i];
        part[count] = '\0';
        OutputDebugStringA(part);
        text += count;
        length -= count;
    }
}

enum class Mode { replace, append };

inline HANDLE openSessionLog(const wchar_t* path, Mode mode = Mode::replace) {
    constexpr DWORD writeAccess = 0x40000000, appendData = 4, shareRead = 1, shareWrite = 2, openAlways = 4;
    constexpr DWORD openReparsePoint = 0x00200000, normal = 0x80;
    constexpr DWORD directory = 0x10, reparsePoint = 0x400, disk = 1;
    const HANDLE invalid = reinterpret_cast<HANDLE>(-1LL);
    const DWORD access = mode == Mode::append ? appendData : writeAccess;
    const DWORD share = mode == Mode::append ? shareRead | shareWrite : shareRead;
    HANDLE file = CreateFileW(path, access, share, nullptr, openAlways,
                              normal | openReparsePoint, nullptr);
    if (file == invalid) return invalid;

    // OPEN_ALWAYS leaves bytes intact and positions a disk file at offset zero.
    // Inspect and truncate the same handle, before returning it. Append handles may coexist.
#ifdef _WINDOWS_
    BY_HANDLE_FILE_INFORMATION info{};
    bool regular = GetFileInformationByHandle(file, &info) &&
                   !(info.dwFileAttributes & (directory | reparsePoint)) && info.nNumberOfLinks == 1;
#else
    FileInfo info{};
    bool regular = GetFileInformationByHandle(file, &info) &&
                   !(info.attributes & (directory | reparsePoint)) && info.links == 1;
#endif
    if (regular && GetFileType(file) == disk && (mode == Mode::append || SetEndOfFile(file))) {
        return file;
    }
    CloseHandle(file);
    return invalid;
}
}
