#include "roads.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { \
    std::fprintf(stderr, "Line %d failed: %s (Win32 %lu)\n", __LINE__, #expr, GetLastError()); \
    std::exit(1); } } while (false)

namespace {
using roads::Status;
using roads::Setting;
namespace fs = std::filesystem;

void loader(const wchar_t* asi, const wchar_t* ini) {
    REQUIRE(roads::setting(ini) == Setting::enabled);
    REQUIRE(!roads::matchesBuild(asi));
    const auto temporary = fs::absolute("roads_test_" + std::to_string(GetCurrentProcessId()) + ".ini");
    REQUIRE(!fs::exists(temporary));
    REQUIRE(roads::setting(temporary.c_str()) == Setting::invalid);
    for (const auto value : {L"0", L"1", L"2", L"yes", L"-1", L"1x", L""}) {
        REQUIRE(WritePrivateProfileStringW(L"OpenRoads", L"Enabled", value, temporary.c_str()));
        const auto expected = !wcscmp(value, L"1") ? Setting::enabled :
                              !wcscmp(value, L"0") ? Setting::disabled : Setting::invalid;
        REQUIRE(roads::setting(temporary.c_str()) == expected);
    }
    REQUIRE(fs::remove(temporary));
    HMODULE mod = LoadLibraryW(asi);
    REQUIRE(mod);
    const auto symbol = GetProcAddress(mod, "InitializeASI");
    REQUIRE(symbol);
    void (*init)() = nullptr;
    static_assert(sizeof(init) == sizeof(symbol));
    std::memcpy(&init, &symbol, sizeof(init));
    init();
    init();
    REQUIRE(FreeLibrary(mod));
    for (unsigned i = 0; i < 100 && GetModuleHandleW(L"ds2_open_roads.asi"); ++i) Sleep(10);
    REQUIRE(!GetModuleHandleW(L"ds2_open_roads.asi"));
    std::puts("PASS  ASI load/unload, repeated init, unsupported host, INI on/off and invalid settings");
}

unsigned flushCalls;
BOOL WINAPI failFirstFlush(HANDLE, LPCVOID, SIZE_T) {
    return ++flushCalls > 1;
}

struct Edit { DWORD rva; BYTE before, after; };
constexpr std::array<Edit, 5> expected{{
    {0x1f14a68, 2, 3}, {0x1f162a2, 2, 3}, {0x1f1691b, 2, 3},
    {0x1f19b59, 0xfd, 0xff}, {0x1f1a08a, 0x74, 0xeb}
}};

void verifyProtection(BYTE* image) {
    for (const auto& edit : expected) {
        MEMORY_BASIC_INFORMATION info{};
        REQUIRE(VirtualQuery(image + edit.rva, &info, sizeof(info)));
        REQUIRE(info.Protect == PAGE_READONLY);
    }
}

void checkLogic(const BYTE* image) {
    // Inputs to CMP and MOV in the inspected build, verified separately by the
    // signatures and by a full comparison of .text below.
    for (int level = 0; level <= 3; ++level) {
        for (int visible = 0; visible <= 1; ++visible) {
            for (int hidden = 0; hidden <= 1; ++hidden) {
                const int visual = level == 2 ? 1 : level;
                REQUIRE((visible && level >= image[0x1f14a68]) == (visible && visual >= 2));
                REQUIRE((level >= image[0x1f1691b]) == (visual >= 2));
                REQUIRE((level >= image[0x1f162a2] && !hidden) == (visual >= 2 && !hidden));
            }
        }
    }
    for (unsigned mask = 0; mask < 64; ++mask) {
        bool any = false, material = false;
        for (unsigned k = 0; k < 3; ++k) {
            const unsigned level = (mask >> (2 * k)) & 3u;
            if (level == 2) {
                any = true;
                if (image[0x1f19b59] == 0xfd) material = true;
            }
        }
        const bool submesh = any && image[0x1f1a08a] == 0x74;
        REQUIRE(!material && !submesh);
    }
    std::puts("PASS  Decision model for levels 0..3, visibility, refresh and 64 junction combinations");
}

void offline(const wchar_t* exe) {
    REQUIRE(roads::matchesBuild(exe));
    REQUIRE(roads::apply(nullptr) == Status::unsupported);
    // Only read the PE header and .text into private non-executable memory.
    std::ifstream f(fs::path(exe), std::ios::binary);
    constexpr DWORD size = 0x0b292000;
    BYTE* image = static_cast<BYTE*>(VirtualAlloc(nullptr, size, MEM_RESERVE, PAGE_NOACCESS));
    REQUIRE(image);
    REQUIRE(VirtualAlloc(image, 4096, MEM_COMMIT, PAGE_READWRITE));
    REQUIRE(f.read(reinterpret_cast<char*>(image), 4096));
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(
        image + reinterpret_cast<IMAGE_DOS_HEADER*>(image)->e_lfanew);
    REQUIRE(nt->OptionalHeader.SizeOfImage == size);
    const auto section = IMAGE_FIRST_SECTION(nt);
    REQUIRE(!std::memcmp(section->Name, ".text", 5));
    auto text = image + section->VirtualAddress;
    const DWORD bytes = section->SizeOfRawData;
    REQUIRE(VirtualAlloc(text, bytes, MEM_COMMIT, PAGE_READWRITE));
    f.seekg(section->PointerToRawData);
    REQUIRE(f.read(reinterpret_cast<char*>(text), bytes));
    f.close();
    std::vector<BYTE> reference(text, text + bytes);
    auto identical = [&] { return std::memcmp(text, reference.data(), bytes) == 0; };

    nt->FileHeader.TimeDateStamp ^= 1;
    REQUIRE(roads::apply(image) == Status::unsupported && identical());
    nt->FileHeader.TimeDateStamp ^= 1;
    for (const auto rva : {0x1f148e0, 0x1f161f0, 0x1f16988, 0x1f19a70, 0x1f19e80}) {
        image[rva] ^= 1;
        REQUIRE(roads::apply(image) == Status::conflict);
        image[rva] ^= 1;
        REQUIRE(identical());
    }
    for (const auto& edit : expected) {
        REQUIRE(image[edit.rva] == edit.before);
        for (const DWORD offset : {edit.rva, edit.rva - 1}) {
            image[offset] ^= 1;
            REQUIRE(roads::apply(image) == Status::conflict);
            image[offset] ^= 1;
            REQUIRE(identical());
        }
    }
    DWORD old;
    REQUIRE(VirtualProtect(text, bytes, PAGE_READONLY, &old));
    REQUIRE(VirtualProtect(image + expected.back().rva, 1, PAGE_NOACCESS, &old));
    REQUIRE(roads::apply(image) == Status::conflict);
    REQUIRE(VirtualProtect(image + expected.back().rva, 1, PAGE_READONLY, &old));
    REQUIRE(identical());
    std::puts("PASS  Exact build, bad version, 15 conflicts and unreadable last page");

    REQUIRE(roads::apply(image, failFirstFlush) == Status::failed);
    REQUIRE(flushCalls == 2 && identical());
    verifyProtection(image);
    std::puts("PASS  Simulated cache failure rolls back every edit and restores page protection");

    REQUIRE(roads::apply(image) == Status::active);
    for (const auto& edit : expected)
        reference[edit.rva - section->VirtualAddress] = edit.after;
    REQUIRE(identical());
    verifyProtection(image);
    REQUIRE(roads::apply(image) == Status::conflict && identical());
    std::printf("PASS  Exactly five single-byte changes across all %lu bytes of .text\n", bytes);
    checkLogic(image);
    REQUIRE(VirtualFree(image, 0, MEM_RELEASE));
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc == 4 && !wcscmp(argv[1], L"loader")) loader(argv[2], argv[3]);
    else if (argc == 3 && !wcscmp(argv[1], L"image")) offline(argv[2]);
    else return 2;
    return 0;
}
