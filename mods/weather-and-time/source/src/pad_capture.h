#pragma once
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstring>

namespace sky {
// The menu reads XInput independently. DS2 can poll the very same device via
// Windows.Gaming.Input or Sce. Mask just DS2's decoded input after each poll.
class PadCapture {
public:
    struct Backend { size_t slot,entry;uint64_t prefix; };
    static constexpr Backend backends[]={
        {0x3225a90,0xd686d0,0x5641554154415540ull}, // GamepadWindowsInput
        {0x322e680,0xd64930,0x000130ec81485340ull}, // GamepadSce
        {0x322f180,0xd6aaf0,0x8b4850ec83485340ull}  // GamepadXInput
    };
    static void neutral(BYTE* pad){
        // Same input defaults as DS2+0xd6a190. Keep connection, packet
        // counters, haptics, device identity and the poll's return value.
        pad[0x78]=0;
        constexpr uint32_t up=1;
        for(size_t offset=0x80;offset<0xf8;offset+=sizeof(up))
            memcpy(pad+offset,&up,sizeof(up));
        memset(pad+0xf8,0,0x134-0xf8);
        memset(pad+0x134,1,8);
    }
    static bool active(HWND game,HWND foreground,uint64_t now,uint64_t until){
        return game&&game==foreground&&now<until;
    }
    static uint64_t finish(unsigned backend,BYTE* pad,uint64_t result,HWND foreground,uint64_t now){
        if(pad&&pad[0x79]&&active(owner.load(),foreground,now,deadline.load())){
            neutral(pad);
            samples[backend].fetch_add(1,std::memory_order_relaxed);
        }
        return result;
    }
private:
    using Poll=uint64_t(*)(BYTE*);
    static inline std::atomic<BYTE*> image{};
    static inline std::atomic<HWND> owner{};
    static inline std::atomic<uint64_t> deadline{};
    static inline std::atomic<unsigned> samples[3]{};
    unsigned owned=0;
    template<unsigned I> static uint64_t poll(BYTE* pad){
        auto read=reinterpret_cast<Poll>(image.load()+backends[I].entry);
        const auto result=read(pad);
        return finish(I,pad,result,GetForegroundWindow(),GetTickCount64());
    }
    static bool matches(const BYTE* base,size_t rva,uint64_t value){
        return memcmp(base+rva,&value,sizeof(value))==0;
    }
    static bool swapSlot(unsigned i,bool install){
        static constexpr Poll handlers[]={poll<0>,poll<1>,poll<2>};
        const auto& b=backends[i];
        auto base=image.load();
        auto addr=base+b.slot;
        auto orig=static_cast<void*>(base+b.entry);
        auto filter=reinterpret_cast<void*>(handlers[i]);
        auto expected=install?orig:filter;
        auto slot=reinterpret_cast<void* volatile*>(addr);
        if(*slot!=expected)return false;
        DWORD protection{},ignore{};
        if(!VirtualProtect(addr,sizeof(void*),PAGE_READWRITE,&protection))return false;
        const auto before=InterlockedCompareExchangePointer(slot,install?filter:orig,expected);
        VirtualProtect(addr,sizeof(void*),protection,&ignore);
        return before==expected;
    }
public:
    unsigned attach(HWND game,BYTE* base){
        if(!game||!base||owned||!matches(base,0xd6a190,0x83485708245c8948ull)||
           !matches(base,0xd6a19a,0x81c7ff33007841c6ull))return 0;
        // In-flight poll calls always keep their original target, including
        // across a release and the next opening of the panel.
        BYTE* empty=nullptr;
        if(!image.compare_exchange_strong(empty,base)&&empty!=base)return 0;
        for(unsigned i=0;i<3;++i){
            samples[i]=0;
            auto& b=backends[i];
            if(matches(base,b.entry,b.prefix)&&swapSlot(i,true))owned|=1u<<i;
        }
        owner=game;
        refresh();
        return owned;
    }
    void refresh(){if(owned)deadline=GetTickCount64()+450;}
    unsigned count(unsigned i)const{return samples[i].load();}
    void release(){
        deadline=0;owner=nullptr;
        for(unsigned i=0;i<3;++i)if(owned&(1u<<i))swapSlot(i,false);
        owned=0;
    }
};
}
