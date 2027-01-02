#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace porter {
inline constexpr DWORD editCapacity=6144;
struct Edit { DWORD pos, skip, length; BYTE bytes[editCapacity]; };
struct Change {
    const char* source;
    DWORD size;
    const char* result;
    DWORD length;
    Edit edits[40];
};
struct Plan {
    const char* profile;
    const char* outfit;
    Change graph, table;
};
#include "plans.h"
constexpr char steamHash[]="bf3d1c665545930bc850d8f5df486f7395885bb729d4fd408fdb03390de0765b";
constexpr char linkHash[]="6f4e41debb19b1bb702b2effc8932108dd77255ea6fec9dbc459a1d5a7bab28d";
constexpr char trikeLinks[]="62f2b0f078da07ddc9104504336e7984742e4a93012d6b0bf8f48805c5ddd5f7";
enum class Mode { invalid, off, hood, vest, bandit, editor, room, swim };
Mode settings(const wchar_t* file);
bool digest(const BYTE* data, DWORD size, const char* expected);
bool verifyFile(const wchar_t* path, const char* expected, DWORD length = 0);
const Plan* choose(Mode mode, const BYTE* data, DWORD size, bool withScanner=false);
const Change& scannerRecipe() noexcept;
bool prepareScanner(const wchar_t* parent,const wchar_t* dir);
bool transform(const Change& plan, const BYTE* data, DWORD size, std::vector<BYTE>& dst);
struct File {
    HANDLE h;
    explicit File(HANDLE file) : h(file) {}
    File(const File&)=delete;
    File& operator=(const File&)=delete;
    ~File() { if(h && h!=INVALID_HANDLE_VALUE) CloseHandle(h); }
};
struct Mapping {
    const BYTE* data{};
    DWORD size{};
    explicit Mapping(HANDLE file);
    Mapping(const Mapping&)=delete;
    Mapping& operator=(const Mapping&)=delete;
    ~Mapping() { if(data) UnmapViewOfFile(data); }
};
bool publish(const wchar_t* folder, const Change& plan, const Mapping& src, wchar_t (&path)[1024], bool table);
bool readBlock(const wchar_t*,unsigned long long,DWORD,BYTE*,DWORD);
bool fillStitches(BYTE*,DWORD);
inline constexpr wchar_t skinName[]=L"c82c1f03f5504322f3426844ba7f0c188730810d7d4b4e2278c3dfb285ca1a42.stream";
inline constexpr wchar_t panelsName[]=L"fragile-h3.bin";
bool verifySkin(const wchar_t* dir);
bool prepareLayers(const wchar_t* parent,const wchar_t* dir);
bool transportRead(DWORD access,DWORD disp,DWORD flags);
bool targetPath(const wchar_t* path,const wchar_t* game,const wchar_t* trike);
}
