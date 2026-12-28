#include "roads.h"
#include <bcrypt.h>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <intrin.h>

namespace roads {
namespace {
constexpr DWORD imageSize = 0x0B292000;
constexpr DWORD stamp = 0x6A3DAE46;
constexpr BYTE sha256[] = {
    0xbf,0x3d,0x1c,0x66,0x55,0x45,0x93,0x0b,0xc8,0x50,0xd8,0xf5,0xdf,0x48,0x6f,0x73,
    0x95,0x88,0x5b,0xb7,0x29,0xd4,0xfd,0x40,0x8f,0xdb,0x03,0x39,0x0d,0xe0,0x76,0x5b
};

struct Site {
    DWORD start;
    BYTE index;
    BYTE replacement;
    BYTE original[30];
};

// Every edit is one byte. No jumps into the plugin or changes to road objects.
constexpr Site sites[] = {
    // DSRoad visibility. Use the level-one submesh path at level two.
    {0x01f14a62, 6, 0x03, {
        0x83,0xbf,0x38,0x05,0x00,0x00,0x02,0x7c,0x15,0x40,
        0x38,0xb7,0x31,0x05,0x00,0x00,0x74,0x04,0x84,0xc9,
        0x75,0x08,0xc6,0x84,0x24,0xd8,0x02,0x00,0x00,0x01}},
    // Refresh of the second material parameter when the hide condition changes.
    {0x01f1629c, 6, 0x03, {
        0x83,0xbb,0x38,0x05,0x00,0x00,0x02,0x7c,0x0e,0x84,
        0xc0,0x75,0x0a,0xc5,0xfa,0x10,0x0d,0xfb,0xb0,0x54,
        0x01,0xeb,0x04,0xc5,0xf0,0x57,0xc9,0x48,0x8d,0x93}},
    // Threshold shared by both material values. EDX still holds the actual
    // level for the comparison and store at 1f16980 and 1f16988.
    {0x01f16910, 11, 0x03, {
        0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x40,
        0xb8,0x02,0x00,0x00,0x00,0x48,0x8b,0xd9,0xc5,0xf9,
        0x6e,0xc0,0xc5,0xf9,0x6e,0xca,0xc5,0xf9,0x66,0xd1}},
    // Junction material loop. CMOVE EDI,EBP -> CMOVE EDI,EDI keeps the
    // local flag clear. The levels of all connected roads are read only.
    {0x01f19b50, 9, 0xff, {
        0x83,0x39,0x02,0x40,0x0f,0xb6,0xff,0x0f,0x44,0xfd,
        0x48,0x83,0xc1,0x04,0x48,0x3b,0xca,0x75,0xed,0x33,
        0xc9,0x40,0x0f,0xb6,0xc7,0xc5,0xf9,0x6e,0xc0,0xc5}},
    // Junction submesh only. JE -> JMP to the normal removal path.
    {0x01f1a070, 26, 0xeb, {
        0x83,0x39,0x02,0x0f,0xb6,0xd2,0x41,0x0f,0x44,0xd4,
        0x48,0x83,0xc1,0x04,0x49,0x3b,0xc9,0x75,0xed,0x45,
        0x84,0xf6,0x74,0x43,0x84,0xd2,0x74,0x3f,0x41,0x8b}}
};

bool readable(const BYTE* image, DWORD offset, size_t length) {
    MEMORY_BASIC_INFORMATION m{};
    const auto p = image + offset;
    constexpr DWORD readableModes = PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
        PAGE_EXECUTE_WRITECOPY | PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY;
    return VirtualQuery(p, &m, sizeof(m)) && m.AllocationBase == image &&
        m.State == MEM_COMMIT && !(m.Protect & PAGE_GUARD) && (m.Protect & readableModes) &&
        p + length <= static_cast<const BYTE*>(m.BaseAddress) + m.RegionSize;
}

bool supported(const BYTE* image) {
    if (!image || !readable(image, 0, 4096)) return false;
    const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 64 || dos->e_lfanew > 0xc00)
        return false;
    const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image + dos->e_lfanew);
    return nt->Signature == IMAGE_NT_SIGNATURE &&
        nt->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
        nt->FileHeader.TimeDateStamp == stamp &&
        nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
        nt->OptionalHeader.SizeOfImage == imageSize;
}

bool check(const BYTE* image, bool modified) {
    // Reject entry detours and changes to the real level comparison/store.
    struct Anchor { DWORD start; BYTE expected[12]; };
    constexpr BYTE levelStore[] = {
        0x39,0x91,0x38,0x05,0x00,0x00,0x74,0x5b,0x89,0x91,0x38,0x05,0x00,0x00
    };
    if (!readable(image, 0x1f16980, sizeof(levelStore)) ||
        std::memcmp(image + 0x1f16980, levelStore, sizeof(levelStore))) return false;
    static constexpr Anchor anchors[] = {
        {0x1f148e0, {0x48,0x89,0x5c,0x24,0x18,0x56,0x57,0x41,0x55,0x41,0x56,0x41}},
        {0x1f161f0, {0x4c,0x8b,0xdc,0x49,0x89,0x5b,0x18,0x55,0x49,0x8d,0x6b,0xa1}},
        {0x1f19a70, {0x40,0x53,0x48,0x83,0xec,0x60,0x80,0xb9,0x68,0x01,0x00,0x00}},
        {0x1f19e80, {0x40,0x53,0x41,0x54,0x41,0x55,0x41,0x56,0x48,0x83,0xec,0x58}}
    };
    for (const auto& a : anchors)
        if (!readable(image, a.start, sizeof(a.expected)) ||
            std::memcmp(image + a.start, a.expected, sizeof(a.expected))) return false;
    for (const auto& s : sites) {
        if (!readable(image, s.start, sizeof(s.original))) return false;
        for (size_t i = 0; i < sizeof(s.original); ++i) {
            const BYTE want = modified && i == s.index ? s.replacement : s.original[i];
            if (image[s.start + i] != want) return false;
        }
    }
    return true;
}

struct Page {
    BYTE* address;
    DWORD oldMode;
};

bool restore(const Page* pages, size_t count) {
    bool ok = true;
    while (count) {
        const auto& p = pages[--count];
        DWORD ignored;
        if (!VirtualProtect(p.address, 1, p.oldMode, &ignored)) ok = false;
    }
    return ok;
}

bool swapByte(BYTE* image, const Site& s, bool undo) {
    const auto p = reinterpret_cast<volatile char*>(image + s.start + s.index);
    const char before = static_cast<char>(s.original[s.index]);
    const char after = static_cast<char>(s.replacement);
    const char expected = undo ? after : before;
    return _InterlockedCompareExchange8(p, undo ? before : after, expected) == expected;
}

} // namespace

Setting setting(const wchar_t* ini) {
    wchar_t value[16]{};
    GetPrivateProfileStringW(L"OpenRoads", L"Enabled", L"", value, 16, ini);
    if (std::wcscmp(value, L"1") == 0) return Setting::enabled;
    if (std::wcscmp(value, L"0") == 0) return Setting::disabled;
    return Setting::invalid;
}

bool matchesBuild(const wchar_t* path) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    BCRYPT_HASH_HANDLE hash{};
    BYTE data[32768], digest[sizeof(sha256)]{};
    bool ok = BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &hash, nullptr, 0, nullptr, 0, 0) >= 0;
    while (ok) {
        DWORD count = 0;
        ok = ReadFile(file, data, sizeof(data), &count, nullptr) != FALSE;
        if (!ok || !count) break;
        ok = BCryptHashData(hash, data, count, 0) >= 0;
    }
    ok = ok && BCryptFinishHash(hash, digest, sizeof(digest), 0) >= 0;
    if (hash) BCryptDestroyHash(hash);
    CloseHandle(file);
    return ok && std::memcmp(digest, sha256, sizeof(sha256)) == 0;
}

Status apply(BYTE* image, decltype(&FlushInstructionCache) flushCache) {
    const auto flush = [&] {
        constexpr auto first = sites[0].start;
        constexpr auto last = sites[std::size(sites) - 1].start;
        return flushCache(GetCurrentProcess(), image + first, last + sizeof(Site::original) - first);
    };
    if (!supported(image)) return Status::unsupported;
    if (!check(image, false)) return Status::conflict;
    // Obtain all permissions before writing. The two edits on the same page
    // are unwound in reverse order, restoring its original protection last.
    Page pages[std::size(sites)]{};
    size_t opened = 0;
    for (const auto& s : sites) {
        auto& page = pages[opened];
        page.address = image + s.start + s.index;
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(page.address, &m, sizeof(m)))
            return restore(pages, opened) ? Status::failed : Status::critical;
        const DWORD mode = m.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
            PAGE_EXECUTE_WRITECOPY) ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE;
        if (!VirtualProtect(page.address, 1, mode, &page.oldMode))
            return restore(pages, opened) ? Status::failed : Status::critical;
        ++opened;
    }
    size_t changed = 0;
    for (const auto& s : sites) {
        if (!swapByte(image, s, false)) break;
        ++changed;
    }
    const bool complete = changed == std::size(sites) && check(image, true) && flush();
    bool clean = true;
    if (!complete) {
        while (changed)
            if (!swapByte(image, sites[--changed], true)) clean = false;
        if (!flush()) clean = false;
    }
    if (!restore(pages, opened) || !clean) return Status::critical;
    return complete ? Status::active : Status::failed;
}
} // namespace roads
