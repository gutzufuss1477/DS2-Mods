#pragma once

// Include after the mod's Win32 declarations. These fields match
// BY_HANDLE_FILE_INFORMATION in the Windows SDK.
namespace ds2log {
struct FileInfo {
    DWORD attributes;
    DWORD times[6];
    DWORD volumeSerial;
    DWORD sizeHigh, sizeLow;
    DWORD links;
    DWORD indexHigh, indexLow;
};
static_assert(sizeof(FileInfo) == 52, "Unexpected Win32 file information layout");
extern "C" __declspec(dllimport) BOOL WINAPI GetFileInformationByHandle(HANDLE, FileInfo*);
extern "C" __declspec(dllimport) BOOL WINAPI SetEndOfFile(HANDLE);
extern "C" __declspec(dllimport) DWORD WINAPI GetFileType(HANDLE);

inline HANDLE openSessionLog(const WCHAR* path) {
    constexpr DWORD writeAccess = 0x40000000, shareRead = 1, openAlways = 4;
    constexpr DWORD openReparsePoint = 0x00200000, normal = 0x80;
    constexpr DWORD directory = 0x10, reparsePoint = 0x400, disk = 1;
    const HANDLE invalid = reinterpret_cast<HANDLE>(-1LL);
    HANDLE file = CreateFileW(path, writeAccess, shareRead, nullptr, openAlways,
                              normal | openReparsePoint, nullptr);
    if (file == invalid) return invalid;

    // OPEN_ALWAYS leaves bytes intact and positions a disk file at offset zero.
    // Inspect and truncate the same handle, with competing writes/deletes denied.
    FileInfo info{};
    if (GetFileType(file) == disk && GetFileInformationByHandle(file, &info) &&
        !(info.attributes & (directory | reparsePoint)) && info.links == 1 &&
        SetEndOfFile(file)) {
        return file;
    }
    CloseHandle(file);
    return invalid;
}
}
