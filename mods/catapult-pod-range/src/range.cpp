#include "range.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <charconv>
#include <cstring>

namespace pod {
namespace {
static_assert(sizeof(void*) == 8);
constexpr DWORD imageSize = 0x0B292000;
constexpr DWORD timestamp = 0x6A3DAE46;
constexpr DWORD context = 0x0109217C;
constexpr DWORD first = 0x01092185;
constexpr DWORD second = 0x01092195;
constexpr DWORD originalFirst = 0x034623F8;
constexpr DWORD originalSecond = 0x0346240C;
constexpr int instructionSize = 8;
constexpr int displacementOffset = 4;
constexpr Byte flight[] = {
    0xc5,0xe0,0xc6,0xcb,0xaa,0xc5,0xe8,0x58,0xe1,
    0xc5,0xf8,0x2f,0x25,0x6b,0x02,0x3d,0x02, // vcomiss xmm4, [350^2]
    0x41,0x0f,0xb6,0xc1,0x41,0x0f,0x47,0xc0,
    0xc5,0xf8,0x2f,0x25,0x6f,0x02,0x3d,0x02, // vcomiss xmm4, [360^2]
    0x89,0x84,0x24,0x20,0x01,0x00,0x00,0x76,0x0a,
    0xba,0x04,0x00,0x00,0x00,0xe9,0x02,0xe2,0xff,0xff
};
constexpr Byte typeCheck[] = {
    0x48,0x8b,0x07,0xba,0xa3,0xfe,0xd2,0x39,0x48,0x8b,0xcf,0xff,0x50,0x70
};
constexpr Byte catapultSlot[] = {
    0x4c,0x8b,0x79,0x48,0x4d,0x85,0xff,0x75,0x05,
    0x4d,0x8b,0xfe,0xeb,0x04,0x4d,0x8b,0x7f,0x30
};
constexpr Byte stateChange[] = {0x48,0x8b,0xce,0xe8,0x96,0xd2,0xff,0xff};

std::string_view trim(std::string_view s) {
    const auto a = s.find_first_not_of(" \t\r");
    if (a == s.npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
}

bool validRange(unsigned value) { return value >= 350 && value <= 1500; }

bool readable(const Byte* image, DWORD start, DWORD end) {
    MEMORY_BASIC_INFORMATION region{};
    if (!VirtualQuery(image + start, &region, sizeof(region)) ||
        region.AllocationBase != image || region.State != MEM_COMMIT ||
        (region.Protect & PAGE_GUARD) != 0) return false;
    constexpr DWORD allowed = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
        PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    return (region.Protect & allowed) != 0 && reinterpret_cast<uintptr_t>(image + end) <=
        reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
}

bool supported(const Byte* image) {
    if (!image || !readable(image, 0, 0x1000)) return false;
    auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 64 ||
        dos->e_lfanew > 0xC00) return false;
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image + dos->e_lfanew);
    return nt->Signature == IMAGE_NT_SIGNATURE &&
           nt->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
           nt->FileHeader.TimeDateStamp == timestamp &&
           nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
           nt->OptionalHeader.SizeOfImage == imageSize &&
           readable(image, 0x1090135, 0x10903B2 + sizeof(stateChange)) &&
           readable(image, context, context + sizeof(flight)) &&
           readable(image, originalFirst, originalSecond + sizeof(float));
}

bool matches(const Byte* image) {
    return !std::memcmp(image + 0x1090135, typeCheck, sizeof(typeCheck)) &&
           !std::memcmp(image + 0x1090272, catapultSlot, sizeof(catapultSlot)) &&
           !std::memcmp(image + 0x10903B2, stateChange, sizeof(stateChange)) &&
           !std::memcmp(image + context, flight, sizeof(flight)) &&
           *reinterpret_cast<const float*>(image + originalFirst) == 122500.0f &&
           *reinterpret_cast<const float*>(image + originalSecond) == 129600.0f;
}

} // namespace

Byte* allocateNearby(const Byte* code) {
    SYSTEM_INFO system{};
    GetSystemInfo(&system);
    const uintptr_t granularity = system.dwAllocationGranularity;
    const uintptr_t centre = reinterpret_cast<uintptr_t>(code) & ~(granularity - 1);
    const uintptr_t radius = 0x70000000;
    const uintptr_t low = reinterpret_cast<uintptr_t>(system.lpMinimumApplicationAddress);
    const uintptr_t high = reinterpret_cast<uintptr_t>(system.lpMaximumApplicationAddress);
    MEM_ADDRESS_REQUIREMENTS bounds{};
    bounds.LowestStartingAddress = reinterpret_cast<void*>(
        centre > radius ? std::max(low, centre - radius) : low);
    bounds.HighestEndingAddress = reinterpret_cast<void*>(std::min(high, centre + radius - 1));
    MEM_EXTENDED_PARAMETER param{};
    param.Type = MemExtendedParameterAddressRequirements;
    param.Pointer = &bounds;
    return static_cast<Byte*>(VirtualAlloc2(GetCurrentProcess(), nullptr,
        system.dwPageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE, &param, 1));
}

namespace {
// Keep the new constants private. In particular, 350^2 is used by other systems.
// They must fit both signed RIP-relative displacements and survive ASI unload.
struct Limits { float rangeSquared, stopSquared; };
Limits* makeLimits(const Byte* code, unsigned metres) {
    auto page = reinterpret_cast<Limits*>(allocateNearby(code));
    if (!page) return nullptr;
    const float r = static_cast<float>(metres);
    *page = {r * r, (r + 10) * (r + 10)};
    DWORD old;
    if (!VirtualProtect(page, sizeof(Limits), PAGE_READONLY, &old)) {
        VirtualFree(page, 0, MEM_RELEASE);
        return nullptr;
    }
    return page;
}

// The unaligned displacement is entirely inside a single aligned 8-byte word.
// Require that the opcode and adjacent instruction bytes still match as well.
struct Edit {
    volatile LONG64* address;
    LONG64 before, after;

    bool prepare(Byte* image, DWORD site, const float* value) {
        const DWORD field = site + displacementOffset;
        const DWORD aligned = field & ~DWORD{7};
        if (field - aligned > 4 || aligned < context || aligned + 8 > context + sizeof(flight))
            return false;
        auto delta = reinterpret_cast<intptr_t>(value) -
                     reinterpret_cast<intptr_t>(image + site + instructionSize);
        if (delta < INT32_MIN || delta > INT32_MAX) return false;
        const auto disp = static_cast<int32_t>(delta);
        address = reinterpret_cast<volatile LONG64*>(image + aligned);
        std::memcpy(&before, flight + (aligned - context), sizeof(before));
        after = before;
        std::memcpy(reinterpret_cast<Byte*>(&after) + (field - aligned), &disp, sizeof(disp));
        return true;
    }
    bool apply() const { return InterlockedCompareExchange64(address, after, before) == before; }
    bool undo() const { return InterlockedCompareExchange64(address, before, after) == after; }
};

Status publish(Byte* image, const Edit& range, const Edit& stop) {
    if (!matches(image)) return Status::conflict;
    // Raise the outer limit first. A partial update can never reverse their order.
    if (!stop.apply()) return Status::conflict;
    const bool both = range.apply();
    if (both && FlushInstructionCache(GetCurrentProcess(), image + context, sizeof(flight)))
        return Status::active;
    bool restored = !both || range.undo();
    restored = stop.undo() && restored;
    if (!FlushInstructionCache(GetCurrentProcess(), image + context, sizeof(flight)) || !restored)
        return Status::critical;
    return Status::rolledBack;
}
} // namespace

namespace {
float automaticSpeed(unsigned metres) {
    return std::min(150.0f,110.0f*std::sqrt(static_cast<float>(metres)/350.0f));
}
template<class T>
bool number(std::string_view value,T& out,T low,T high,bool allowAuto=false) {
    const auto end=value.data()+value.size();
    auto result=std::from_chars(value.data(),end,out);
    return result.ec==std::errc{} && result.ptr==end &&
           ((out>=low && out<=high) || (allowAuto && out==0));
}
} // namespace

Settings Settings::launchProfile(bool sam) const {
    Settings selected=*this;
    if (!sam && splitLaunch()) selected.metres=autoCargoRange;
    return selected;
}

float Settings::launchSpeed() const { return launch>0 ? launch : automaticSpeed(metres); }

float Settings::linearDamping() const {
    if (drag>0) return drag;
    if (metres==600) return podDamping;
    // At a 30 degree release, find drag k making height at the selected
    // horizontal distance zero. Use the automatic speed here so an explicit
    // LaunchSpeed change still affects range instead of being cancelled.
    const double t0=metres/(automaticSpeed(metres)*std::cos(std::numbers::pi/6));
    const double rise=metres*std::tan(std::numbers::pi/6);
    double lo=0.001,hi=1/t0;
    for (unsigned j=0;j<32;++j) {
        const double k=(lo+hi)/2;
        const double z=rise+9.81*(k*t0+std::log1p(-k*t0))/(k*k);
        if (z>0) lo=k; else hi=k;
    }
    return static_cast<float>(std::round(hi*10000.0)/10000.0);
}

unsigned Settings::loadRadius() const { return metres+(cargoGuard?128u:10u); }
unsigned Settings::guardRadius() const { return cargoGuard?std::min(metres+3,cargoLimit):0; }

bool parse(std::string_view file, Settings& out,unsigned* errorLine) {
    if (errorLine) *errorLine=0;
    if (file.starts_with("\xEF\xBB\xBF")) file.remove_prefix(3);
    if (file.find('\0') != file.npos) return false;
    Settings s{};
    bool section=false,enabled=false,range=false,hud=false;
    std::array<std::string_view,32> seen{};
    size_t count=0;
    unsigned row=0;
    while (!file.empty()) {
        ++row;
        const auto eol=file.find('\n');
        auto line=file.substr(0,eol);
        file.remove_prefix(eol==file.npos?file.size():eol+1);
        line=trim(line.substr(0,line.find_first_of(";#")));
        if (line.empty()) continue;
        if (errorLine) *errorLine=row;
        if (!section) {
            if (line!="[CatapultPodRange]") return false;
            section=true;
            continue;
        }
        const auto split=line.find('=');
        if (split==line.npos) return false;
        const auto key=trim(line.substr(0,split));
        const auto v=trim(line.substr(split+1));
        if (key.empty() || v.empty() || count>=seen.size() ||
            std::find(seen.begin(),seen.end(),key)!=seen.end()) return false;
        seen[count++]=key;
        const auto flag=[v](bool& target) {
            target=v=="1";
            return target || v=="0";
        };
        bool ok=false;
        if (key=="Enabled") ok=enabled=flag(s.enabled);
        else if (key=="RangeMeters") ok=range=number(v,s.metres,350u,1500u);
        else if (key=="LaunchSpeed") ok=number(v,s.launch,40.0f,150.0f,true);
        else if (key=="LinearDamping") ok=number(v,s.drag,0.02f,0.30f,true);
        else if (key=="CargoGuard") ok=flag(s.cargoGuard);
        else if (key=="CargoLimitMeters") ok=number(v,s.cargoLimit,350u,1500u);
        else if (key=="SmoothSteering") ok=flag(s.smoothSteering);
        else if (key=="AirTurnDegrees") ok=number(v,s.turnDegrees,0.0f,180.0f);
        else if (key=="AirResponseMs") ok=number(v,s.turnResponseMs,25.0f,500.0f);
        else if (key=="GlideSpeed") ok=number(v,s.glideSpeed,5u,50u);
        else if (key=="GlideAcceleration") ok=number(v,s.acceleration,10.0f,200.0f);
        else if (key=="GlideResponseMs") ok=number(v,s.glideResponseMs,25.0f,500.0f);
        else if (key=="DeadZone") ok=number(v,s.deadZone,0.0f,0.5f);
        else if (key=="HighVisibility") ok=flag(s.highVisibility);
        else if (key=="ShowPreview") ok=hud=flag(s.showPreview);
        else if (key=="ArcWidth") ok=number(v,s.arcWidth,0.1f,4.0f);
        else if (key=="ArcBrightness") ok=number(v,s.brightness,0.5f,6.0f);
        else if (key=="TargetSize") ok=number(v,s.targetSize,6.0f,40.0f);
        else if (key=="ArcColor") {
            const auto end=v.data()+v.size();
            auto result=std::from_chars(v.data(),end,s.arcRGB,16);
            ok=v.size()==6 && result.ec==std::errc{} && result.ptr==end;
        } else if (key=="HudScale") ok=number(v,s.hudScale,70u,160u);
        else if (key=="HudOpacity") ok=number(v,s.hudOpacity,30u,100u);
        else if (key=="HudX") ok=number(v,s.hudX,0u,100u);
        else if (key=="HudY") ok=number(v,s.hudY,0u,100u);
        else if (key=="HudLanguage") {
            ok=v=="auto" || v=="de" || v=="en";
            s.language=v=="de"?1u:v=="en"?2u:0u;
        } else if (key=="LogMotion") ok=flag(s.logMotion);
        else if (key=="LogCargo") ok=flag(s.logCargo);
        if (!ok) return false;
    }
    if (!range) return false;
    if (!enabled) {
        // The single-key format opts into automatic range and cargo tuning.
        // Keep explicit 1.0 files, including Enabled=0 and custom caps, intact.
        if (count!=1) return false;
        s.enabled=true;
        s.singleRange=true;
        s.cargoLimit=autoCargoRange;
    }
    if (errorLine) *errorLine=0;
    if (!hud) s.showPreview=s.highVisibility;
    out=s;
    return true;
}

Status preflight(Byte* image, Settings settings) {
    if (!validRange(settings.metres)) return Status::invalid;
    if (!settings.enabled || settings.metres == 350) return Status::inactive;
    if (!supported(image)) return Status::unsupported;
    if (!matches(image)) return Status::conflict;
    return Status::ready;
}

Status install(Byte* image, Settings settings) {
    auto checked = preflight(image, settings);
    if (checked != Status::ready) return checked;
    auto page = makeLimits(image + first, settings.metres);
    if (!page) return Status::noMemory;
    Edit range{}, stop{};
    if (!range.prepare(image, first, &page->rangeSquared) ||
        !stop.prepare(image, second, &page->stopSquared)) {
        VirtualFree(page, 0, MEM_RELEASE);
        return Status::noMemory;
    }
    static_assert((context >> 12) == ((context + sizeof(flight) - 1) >> 12));
    DWORD old;
    if (!VirtualProtect(image + context, sizeof(flight), PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(page, 0, MEM_RELEASE);
        return Status::protection;
    }
    const auto result = publish(image, range, stop);
    DWORD previous;
    const BOOL restored = VirtualProtect(image + context, sizeof(flight), old, &previous);
    // Never free a page that a running instruction may already reference.
    if (result == Status::conflict) VirtualFree(page, 0, MEM_RELEASE);
    return restored ? result : Status::critical;
}
} // namespace pod
