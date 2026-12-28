using Sample=void(__fastcall*)(void*,float,void*);
struct Clip {unsigned id,length;Byte uuid[16];const Byte* stream;};
#include "clips.h"
constexpr size_t total=std::size(clips);
static_assert(total==42);
constexpr addr mountSite=0xf9a390, exitSite=0x1004df0, sampleSite=0x2684ff0;
Single mountGame=nullptr,exitGame=nullptr;
Handoff passGame=nullptr;
Sample sampleGame=nullptr;

std::atomic<unsigned> vehicle{0};
std::atomic<unsigned> nativeHits[total]{},rideHits[total]{};

std::atomic<bool> enabled{false};
bool riderVersion(const Byte* base) {
    if(!matches(base) || !view::archiveVersion(base))return false;
    constexpr Byte begin[]={0x4c,0x8b,0xdc,0x55,0x56,0x49,0x8d,0xab,0x18,0xff,0xff,0xff,0x48,0x81,0xec,0xd8,1,0,0};
    constexpr Byte end[]={0x48,0x89,0x5c,0x24,8,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57,0x48,0x83,0xec,0x20};
    constexpr Byte sample[]={0x40,0x55,0x41,0x56,0x41,0x57,0x48,0x81,0xec,0x90,0,0,0,0x48,0x8d,0x6c,0x24,0x20,0x48,0x89,0x9d,0x90,0,0};
    constexpr Byte stream[]={0x49,0x8b,0x88,0x80,0,0,0};
    return equalBytes(base+mountSite,begin) && equalBytes(base+exitSite,end) &&
        equalBytes(base+sampleSite,sample) && equalBytes(base+0x2685093,stream);
}
// The entity handle is resolved by the game's own lookup and verified by
// its full 64-bit ID. The bike type alone cannot select a pose or a backpack.
using ResolveRide=void*(*)(const void*,const addr*);
ResolveRide resolveRide=nullptr;
unsigned vehicleType(const void* ride) noexcept {
    if(!ride||!resolveRide)return 0;
    __try{
        auto type=field<unsigned>(ride,0x2a0);
        if(type==1)return 1;
        if(type!=2||!field<void*>(ride,0x30))return 0;
        auto id=field<addr>(ride,0x220);
        if(!id || id==~addr(0))return 0;
        void* ent=resolveRide(ride,&id);
        if(!ent||field<addr>(ent,0x320)!=id||field<unsigned>(ent,0x490)!=2)return 0;
        return isTrike(ent)?2u:3u;
    }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
unsigned fromStart(const void* start) noexcept {
    if(!start)return 0;
    __try{return vehicleType(field<void*>(start,0x190));}
    __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
bool active() noexcept {
    return enabled.load() && view::seen.load()==15u && !view::failed.load();
}
void __fastcall beginRide(void* start) {
    const unsigned id=fromStart(start);
    if(vehicle.exchange(id)!=id)report("mount",id);
    mountGame(start);
}
void __fastcall finishRide(void* ride) {
    exitGame(ride);
    auto old=vehicle.exchange(0);
    for(unsigned i=0;i<total;++i) {
        unsigned a=nativeHits[i].exchange(0),b=rideHits[i].exchange(0);
        if(a)report("vanilla_pose",clips[i].id,a);
        if(b)report("trike_pose",clips[i].id,b);
    }
    report("exit",old);
}
bool handoffDecision(void* ride,Byte quiet,addr caller) noexcept {
    const Choice c=selectHandoff(ride,quiet,caller);
    if(c==Choice::unknown)return false;
    const unsigned id=vehicleType(ride);
    vehicle.store(id);
    const bool keep=c==Choice::keep && id==2 && active();
    report(keep?"keep_pack":"native_pack",id);
    return keep;
}
void __fastcall backpack(void* ride,Byte quiet){
    if(!handoffDecision(ride,quiet,reinterpret_cast<addr>(_ReturnAddress())-image))passGame(ride,quiet);
}
int identify(const void* resource) noexcept {
    if(!resource)return -1;
    __try {
        const unsigned n=field<unsigned>(resource,0x78);
        for(unsigned i=0;i<total;++i){
            if(n!=clips[i].length)continue;
            auto b=static_cast<const Byte*>(resource);
            if(!memcmp(b+0x10,clips[i].uuid,16) || !memcmp(b+0x0c,clips[i].uuid,16))return int(i);
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){return -1;}
    return -1;
}
void __fastcall samplePose(void* resource,float time,void* out){
    const unsigned id=vehicle.load();
    if(id==1 || id==3 || (id==2 && active())){
        const int key=identify(resource);
        if(key>=0){
            if(id!=2)nativeHits[key].fetch_add(1,std::memory_order_relaxed);
            else{
                // In 1.10.89.0 the synchronous sampler only reads duration, rig
                // and stream. A call-local view leaves the shared object unchanged.
                alignas(64) Byte local[0x90]{};
                memcpy(local,resource,0x88);
                memcpy(local+0x80,&clips[key].stream,sizeof(void*));
                rideHits[key].fetch_add(1,std::memory_order_relaxed);
                sampleGame(local,time,out);
                return;
            }
        }
    }
    sampleGame(resource,time,out);
}
