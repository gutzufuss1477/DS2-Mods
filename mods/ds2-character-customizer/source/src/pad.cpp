#include "pad.h"
#include "steam_image.h"
#include <cstring>
namespace wardrobe {
namespace {
bool inImage(const BYTE* image,DWORD offset,size_t length,DWORD access) {
    if (!image || !steam_image::image.contains(offset,length)) return false;
    MEMORY_BASIC_INFORMATION page{};
    const auto p=image+offset;
    return VirtualQuery(p,&page,sizeof(page)) && page.AllocationBase==image &&
           page.State==MEM_COMMIT && !(page.Protect&PAGE_GUARD) && (page.Protect&access) &&
           p+length<=static_cast<const BYTE*>(page.BaseAddress)+page.RegionSize;
}
}
bool PadPort::matches(const BYTE* image) noexcept {
    // Separate call sites for device discovery and state sampling. All
    // three RIP-relative references must agree with the same data slot.
    constexpr BYTE load[]={0x48,0x89,0x05,0x19,0x94,0x51,0x05};
    constexpr BYTE detect[]={0x48,0x8b,0x05,0x42,0x3f,0x4d,0x05};
    constexpr BYTE read[]={0x8b,0x89,0x7c,0x01,0,0,0xff,0x15,0x54,0x3e,0x4d,0x05,0x85,0xc0};
    const auto check=[&](DWORD rva,auto& code) {
        return inImage(image,rva,sizeof(code),PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY|PAGE_READONLY|PAGE_READWRITE)
            && !std::memcmp(image+rva,code,sizeof(code));
    };
    return image && check(0xd25570,load) && check(0xd6aa47,detect) && check(0xd6ab30,read) &&
        inImage(image,slotRva,sizeof(void*),PAGE_READWRITE|PAGE_WRITECOPY);
}
bool PadPort::hasMotorPath(const BYTE* image) noexcept {
    // XInputSetState is resolved independently of XInputGetState.
    // Both the loader and the motor call must address the same writable slot.
    constexpr BYTE load[]={0x48,0x89,0x05,0xd4,0x93,0x51,0x05};
    constexpr BYTE use[]={0x89,0x44,0x24,0x22,0xff,0x15,0x97,0x3e,0x4d,0x05};
    constexpr DWORD readable=PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY|PAGE_READONLY|PAGE_READWRITE;
    return image && inImage(image,0xd255a5,sizeof(load),readable) && !std::memcmp(image+0xd255a5,load,sizeof(load)) &&
        inImage(image,0xd6aadf,sizeof(use),readable) && !std::memcmp(image+0xd6aadf,use,sizeof(use)) &&
        inImage(image,motorRva,sizeof(void*),PAGE_READWRITE|PAGE_WRITECOPY);
}
bool PadPort::attachMotor(void* volatile* slot,Write write) noexcept {
    if (!slot_ || motorSlot_ || !slot || !write || *slot!=reinterpret_cast<void*>(write)) return false;
    Write initial=nullptr;
    if (!originalMotor.compare_exchange_strong(initial,write) && initial!=write) return false;
    const auto expected=reinterpret_cast<void*>(write);
    if (InterlockedCompareExchangePointer(slot,reinterpret_cast<void*>(&gameWrite),expected)!=expected) return false;
    motorSlot_=slot;
    return true;
}
bool PadPort::focused() noexcept {
    const auto window=owner.load();
    return window && until.load()>GetTickCount64() && GetForegroundWindow()==window && IsWindowVisible(window);
}
DWORD WINAPI PadPort::gameWrite(DWORD index,XINPUT_VIBRATION* request) noexcept {
    return forwardMotor(originalMotor.load(),index,request,muted.load()==index && focused());
}
void PadPort::restoreMotor() noexcept {
    muted=XUSER_MAX_COUNT;
    if (!motorSlot_) return;
    InterlockedCompareExchangePointer(motorSlot_,reinterpret_cast<void*>(originalMotor.load()),reinterpret_cast<void*>(&gameWrite));
    motorSlot_=nullptr;
}
bool PadPort::open(HWND window) noexcept {
    auto image=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if (!window || !matches(image)) return false;
    auto slot=reinterpret_cast<void* volatile*>(image+slotRva);
    for (const auto name:{L"xinput1_4.dll",L"xinput9_1_0.dll"}) {
        const auto module=GetModuleHandleW(name);
        if (!module) continue;
        auto symbol=GetProcAddress(module,"XInputGetState");
        Read fn{};static_assert(sizeof(symbol)==sizeof(fn));
        std::memcpy(&fn,&symbol,sizeof(fn));
        if (!fn || *slot!=reinterpret_cast<void*>(fn)) continue;
        if (!acquire(slot,fn,window)) return false;
        if (hasMotorPath(image)) {
            const auto out=GetProcAddress(module,"XInputSetState");
            Write write{};static_assert(sizeof(write)==sizeof(out));
            std::memcpy(&write,&out,sizeof(write));
            attachMotor(reinterpret_cast<void* volatile*>(image+motorRva),write);
        }
        return true;
    }
    return false;
}
bool PadPort::acquire(void* volatile* slot,Read source,HWND window) noexcept {
    if (slot_ || !slot || !source || !window || *slot!=reinterpret_cast<void*>(source)) return false;
    // A late call can still be inside gameRead after restoration. Keep
    // the original target immutable for the lifetime of this pinned ASI.
    Read initial=nullptr;
    if (!original.compare_exchange_strong(initial,source) && initial!=source) return false;
    const auto expected=reinterpret_cast<void*>(source);
    if (InterlockedCompareExchangePointer(slot,reinterpret_cast<void*>(&gameRead),expected)!=expected) return false;
    slot_=slot;owner=window;until=GetTickCount64()+450;retry_=0;
    return true;
}
DWORD WINAPI PadPort::gameRead(DWORD index,XINPUT_STATE* state) noexcept {
    const auto fn=original.load();
    const DWORD result=fn(index,state);
    return filter(result,state,focused());
}
bool PadPort::poll(ULONGLONG now,XINPUT_GAMEPAD& value) noexcept {
    if (!slot_ || *slot_!=reinterpret_cast<void*>(&gameRead)) {release();return false;}
    if (motorSlot_ && *motorSlot_!=reinterpret_cast<void*>(&gameWrite)) restoreMotor();
    until=now+450;
    if (now<retry_) return false;
    const auto fn=original.load();
    XINPUT_STATE pad{};
    if (id_==XUSER_MAX_COUNT) {
        for (DWORD i=0;i<XUSER_MAX_COUNT;++i) {
            if (fn(i,&pad)!=ERROR_SUCCESS) continue;
            id_=i;value=pad.Gamepad;
            // A motor command from the opening animation can outlive the
            // last input packet. Clear it once, never replay it on exit.
            if (motorSlot_) {
                muted=i;
                XINPUT_VIBRATION off{};
                motorStatus_=originalMotor.load()(i,&off);
            }
            return true;
        }
        retry_=now+800;
        return false;
    }
    if (fn(id_,&pad)!=ERROR_SUCCESS) {muted=XUSER_MAX_COUNT;id_=XUSER_MAX_COUNT;retry_=now+350;return false;}
    value=pad.Gamepad;return true;
}
void PadPort::release() noexcept {
    if (!slot_) return;
    until=0;owner=nullptr;restoreMotor();motorStatus_=ERROR_NOT_SUPPORTED;
    InterlockedCompareExchangePointer(slot_,reinterpret_cast<void*>(original.load()),reinterpret_cast<void*>(&gameRead));
    slot_=nullptr;id_=XUSER_MAX_COUNT;
}
}
