#pragma once
#include <windows.h>
#include <Xinput.h>
#include <algorithm>
#include <cmath>
#include <atomic>
namespace wardrobe {
struct PadEvent {
    int key{},zoom{};
    float yaw{},pitch{};
    bool active() const {return key || zoom || yaw || pitch;}
};

// Pure edge/repeat handling. A new owner, a return from Alt+Tab or an
// unplugged device always needs a fresh neutral frame before any action.
struct PadInput {
    bool ready{},stopRepeat{};
    WORD last{},held{};
    int arrow{},trigger{};
    ULONGLONG repeat{},stamp{};
    PadEvent sample(const XINPUT_GAMEPAD& p,ULONGLONG now) noexcept {
        PadEvent event;
        const WORD buttons=p.wButtons;
        const int dx=((buttons&XINPUT_GAMEPAD_DPAD_RIGHT)!=0 || p.sThumbLX>17500)-
                     ((buttons&XINPUT_GAMEPAD_DPAD_LEFT)!=0 || p.sThumbLX<-17500);
        const int dy=((buttons&XINPUT_GAMEPAD_DPAD_DOWN)!=0 || p.sThumbLY<-17500)-
                     ((buttons&XINPUT_GAMEPAD_DPAD_UP)!=0 || p.sThumbLY>17500);
        const auto direction=dy?(dy>0?VK_DOWN:VK_UP):dx?(dx>0?VK_RIGHT:VK_LEFT):0;
        if (!direction) stopRepeat=false;
        const int z=int(p.bRightTrigger>140)-int(p.bLeftTrigger>140);
        auto axis=[](int raw) {
            constexpr int dead=9200;
            return std::copysign(std::clamp(float(std::abs(raw)-dead)/(32767-dead),0.f,1.f),float(raw));
        };
        const float x=axis(p.sThumbRX),y=axis(p.sThumbRY);
        const float dt=std::min(50ULL,now-stamp)*.001f;
        stamp=now;
        if (!ready) {
            ready=!buttons && !direction && p.bRightTrigger<65 && p.bLeftTrigger<65 && !x && !y;
            return event;
        }
        const auto edge=buttons&~last;
        last=buttons;
        if (held) {
            if (!(held&buttons)) {
                if (!buttons && !direction && !z)
                    event.key=held==XINPUT_GAMEPAD_START?VK_RETURN:held==XINPUT_GAMEPAD_B?VK_ESCAPE:VK_SPACE;
                held=0;
            }
            return event;
        }
        if (edge&XINPUT_GAMEPAD_B) held=XINPUT_GAMEPAD_B;
        else if (edge&XINPUT_GAMEPAD_START) held=XINPUT_GAMEPAD_START;
        else if (edge&XINPUT_GAMEPAD_A) held=XINPUT_GAMEPAD_A;
        if (held) {arrow=0;return event;}
        if (edge&XINPUT_GAMEPAD_LEFT_SHOULDER) event.key=VK_PRIOR;
        else if (edge&XINPUT_GAMEPAD_RIGHT_SHOULDER) event.key=VK_NEXT;
        else if (edge&XINPUT_GAMEPAD_X) event.key='G';
        else if (edge&XINPUT_GAMEPAD_Y) event.key='M';
        else if (edge&XINPUT_GAMEPAD_LEFT_THUMB) event.key='R';
        else if (edge&XINPUT_GAMEPAD_RIGHT_THUMB) event.key=VK_CLEAR;
        else if (edge&XINPUT_GAMEPAD_BACK) event.key='P';
        else if (direction && !stopRepeat && (direction!=arrow || ((direction==VK_UP || direction==VK_DOWN) && now>=repeat))) {
            event.key=direction;
            repeat=now+(direction==arrow?135:385);
        }
        arrow=direction;
        if (z && !trigger) {event.zoom=z;trigger=z;}
        if (p.bRightTrigger<65 && p.bLeftTrigger<65) trigger=0;
        event.yaw=-x*dt*3.3f;
        event.pitch=-y*dt*1.35f;
        return event;
    }
};

// Only the game's own XInput state slot for Steam 1.10.89.0. Never modify
// an XInput DLL, hotkey registry, desktop input stream or other processes.
class PadPort {
public:
    using Read=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
    using Write=DWORD(WINAPI*)(DWORD,XINPUT_VIBRATION*);
    static constexpr DWORD motorRva=0x623e980;
    static bool hasMotorPath(const BYTE*) noexcept;
    bool attachMotor(void* volatile*,Write) noexcept;
    bool motorAttached() const noexcept {return motorSlot_!=nullptr;}
    DWORD stopResult() const noexcept {return motorStatus_;}
    static DWORD forwardMotor(Write send,DWORD index,XINPUT_VIBRATION* request,bool quiet) noexcept {
        XINPUT_VIBRATION off{};
        return send(index,quiet && request?&off:request);
    }
    static constexpr DWORD slotRva=0x623e990;
    static bool matches(const BYTE* image) noexcept;
    static DWORD filter(DWORD status,XINPUT_STATE* packet,bool active) noexcept {
        if (status==ERROR_SUCCESS && active && packet) packet->Gamepad={};
        return status;
    }
    bool open(HWND window) noexcept;
    bool acquire(void* volatile* slot,Read source,HWND window) noexcept;
    bool poll(ULONGLONG now,XINPUT_GAMEPAD& value) noexcept;
    void release() noexcept;
    bool attached() const noexcept {return slot_!=nullptr;}
    ~PadPort() { release(); }
    PadPort()=default;
    PadPort(const PadPort&)=delete;
    PadPort& operator=(const PadPort&)=delete;
private:
    void* volatile* slot_{};
    void* volatile* motorSlot_{};
    DWORD motorStatus_=ERROR_NOT_SUPPORTED;
    static inline std::atomic<Write> originalMotor{};
    static inline std::atomic<DWORD> muted{XUSER_MAX_COUNT};
    static bool focused() noexcept;
    static DWORD WINAPI gameWrite(DWORD,XINPUT_VIBRATION*) noexcept;
    void restoreMotor() noexcept;
    ULONGLONG retry_{};
    DWORD id_=XUSER_MAX_COUNT;
    static inline std::atomic<Read> original{};
    static inline std::atomic<HWND> owner{};
    static inline std::atomic<ULONGLONG> until{};
    static DWORD WINAPI gameRead(DWORD,XINPUT_STATE*) noexcept;
};
}
