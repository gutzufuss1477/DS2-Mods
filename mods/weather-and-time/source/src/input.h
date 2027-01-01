#pragma once
#include "controls.h"
#include "pad_capture.h"
#include <atomic>

namespace sky {
// Only the current game's registered mouse target. The user keeps their
// desktop cursor, active window, raw device registrations and mouse clipping.
class MousePort {
    static inline SRWLOCK mutex=SRWLOCK_INIT;
    static inline HWND target{},host{};
    static inline WNDPROC previous{};
    static inline Pointer pointer{};
    static inline uint64_t deadline{};
    static inline bool flow{};
    static inline float speed=.52f;
    static inline HANDLE wake{};
    static inline bool signalled{};

    static LRESULT CALLBACK receive(HWND window,UINT msg,WPARAM w,LPARAM l){
        AcquireSRWLockExclusive(&mutex);
        WNDPROC forward=previous;
        bool consume=false;
        if(window==target&&host&&GetTickCount64()<deadline&&GetForegroundWindow()==host){
            if(msg==WM_INPUT&&GET_RAWINPUT_CODE_WPARAM(w)==RIM_INPUT){
                RAWINPUT data{};UINT bytes=sizeof(data);
                const auto n=GetRawInputData(reinterpret_cast<HRAWINPUT>(l),RID_INPUT,&data,&bytes,sizeof(RAWINPUTHEADER));
                if(n!=UINT(-1)&&n>=sizeof(RAWINPUTHEADER)+sizeof(RAWMOUSE)&&bytes<=sizeof(data)&&
                        data.header.dwType==RIM_TYPEMOUSE&&data.header.dwSize>=sizeof(RAWINPUTHEADER)+sizeof(RAWMOUSE)){
                    pointer.feed(data.data.mouse,speed,flow);consume=true;
                    if(wake&&!signalled){
                        signalled=true;
                        SetEvent(wake);
                    }
                }
            }else if(msg>=WM_MOUSEFIRST&&msg<=WM_MOUSELAST)consume=true;
        }
        if(msg==WM_NCDESTROY&&window==target){
            target=nullptr;host=nullptr;previous=nullptr;deadline=0;
        }
        ReleaseSRWLockExclusive(&mutex);
        if(consume||!forward)return DefWindowProcW(window,msg,w,l);
        return CallWindowProcW(forward,window,msg,w,l);
    }
    static HWND destination(HWND game){
        RAWINPUTDEVICE devices[64]{};
        UINT count=64;
        const UINT n=GetRegisteredRawInputDevices(devices,&count,sizeof(RAWINPUTDEVICE));
        if(n<=64)for(UINT i=0;i<n;i++){
            auto& d=devices[i];
            if(d.usUsagePage==1&&d.usUsage==2&&d.hwndTarget)return d.hwndTarget;
        }
        return game;
    }
public:
    static bool attach(HWND game,float sensitivity,bool sub,HANDLE signal=nullptr){
        HWND window=destination(game);
        DWORD pid{};
        GetWindowThreadProcessId(window,&pid);
        if(pid!=GetCurrentProcessId()||!IsWindowUnicode(window))return false;
        AcquireSRWLockExclusive(&mutex);
        if(!target){
            auto old=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(window,GWLP_WNDPROC,
                reinterpret_cast<LONG_PTR>(receive)));
            if(old){target=window;previous=old;}
        }
        bool ok=window==target;
        if(ok){
            pointer={};host=game;flow=sub;speed=sensitivity;
            wake=signal;signalled=false;
            deadline=GetTickCount64()+450;
        }
        ReleaseSRWLockExclusive(&mutex);
        return ok;
    }
    static MouseFrame poll(bool sub){
        AcquireSRWLockExclusive(&mutex);
        if(sub!=flow){pointer.pressing=false;flow=sub;}
        MouseFrame frame=pointer.drain();
        signalled=false;
        deadline=GetTickCount64()+450;
        ReleaseSRWLockExclusive(&mutex);
        return frame;
    }
    static void pause(){
        AcquireSRWLockExclusive(&mutex);
        host=nullptr;deadline=0;pointer={};wake=nullptr;signalled=false;
        ReleaseSRWLockExclusive(&mutex);
    }
};

// Neutralize only DS2's own XInput reader while the menu has focus.
// The system DLL and any pre-existing third party handler stay untouched.
class PadPort {
    using Fn=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
    static inline std::atomic<Fn> original{};
    static inline std::atomic<HWND> host{};
    static inline std::atomic<uint64_t> deadline{};
    static inline std::atomic<DWORD> index{XUSER_MAX_COUNT};
    void* volatile* slot{};
    DWORD id=XUSER_MAX_COUNT;
    uint64_t nextSearch{};
    PadKeys keys;
    static DWORD WINAPI filtered(DWORD i,XINPUT_STATE* state){
        auto err=original.load()(i,state);
        if(err==ERROR_SUCCESS&&state&&index.load()==i&&GetTickCount64()<deadline.load()&&
            host.load()==GetForegroundWindow())state->Gamepad={};
        return err;
    }
public:
    bool enabled=true;
    bool acquire(void* volatile* address,Fn source,HWND window){
        if(!address||!source||!window||slot)return false;
        Fn empty=nullptr;
        if(!original.compare_exchange_strong(empty,source)&&empty!=source)return false;
        auto expected=reinterpret_cast<void*>(source);
        if(InterlockedCompareExchangePointer(address,reinterpret_cast<void*>(filtered),expected)!=expected)
            return false;
        slot=address;host=window;index=id;deadline=GetTickCount64()+450;
        return true;
    }
    bool attach(HWND window,BYTE* image){
        if(!enabled||!window||!image)return false;
        constexpr BYTE a[]={0x48,0x89,0x05,0x19,0x94,0x51,0x05};
        constexpr BYTE b[]={0x8b,0x89,0x7c,1,0,0,0xff,0x15,0x54,0x3e,0x4d,5,0x85,0xc0};
        if(memcmp(image+0xd25570,a,sizeof a)||memcmp(image+0xd6ab30,b,sizeof b))return false;
        auto address=reinterpret_cast<void* volatile*>(image+0x623e990);
        for(auto dll:{L"xinput1_4.dll",L"xinput9_1_0.dll"}){
            HMODULE lib=GetModuleHandleW(dll);
            if(!lib)continue;
            auto entry=GetProcAddress(lib,"XInputGetState");
            Fn source{};memcpy(&source,&entry,sizeof source);
            if(source&&reinterpret_cast<void*>(source)==*address)
                return acquire(address,source,window);
        }
        return false;
    }
    bool attached()const{return slot&&*slot==reinterpret_cast<void*>(filtered);}
    void release(){
        deadline=0;host=nullptr;index=XUSER_MAX_COUNT;
        if(slot)InterlockedCompareExchangePointer(slot,reinterpret_cast<void*>(original.load()),
            reinterpret_cast<void*>(filtered));
        slot=nullptr;keys={};nextSearch=0;
    }
    PadEvent poll(uint64_t now,bool open){
        if(!enabled||now<nextSearch)return {};
        if(slot&&!attached())release();
        XINPUT_STATE state{};
        Fn get=attached()?original.load():&XInputGetState;
        if(id==XUSER_MAX_COUNT||get(id,&state)!=ERROR_SUCCESS){
            keys={};
            id=0;
            while(id<XUSER_MAX_COUNT&&get(id,&state)!=ERROR_SUCCESS)++id;
            if(id==XUSER_MAX_COUNT){index=id;nextSearch=now+550;return {};}
        }
        if(attached()){index=id;deadline=now+450;}
        return keys.sample(state.Gamepad,now,open);
    }
};
}
