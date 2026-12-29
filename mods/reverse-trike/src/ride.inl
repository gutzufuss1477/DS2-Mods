using Sample=void(__fastcall*)(void*,float,void*);
struct Clip {unsigned id,length;Byte uuid[16];const Byte* stream;};
#include "clips.h"
struct CarClip {unsigned id,length; Byte uuid[16]; const Byte* stream; unsigned bytes;};
#include "car_clips.h"
static_assert(std::size(carClips)==59);
namespace helm {
struct PoseRef {const Byte* stream;unsigned bytes;};
#include "steer7.h"
std::atomic<addr> driver{};
std::atomic<int> turn{};
std::atomic<const void*> activeRig{};
std::atomic<bool> settled{},leaving{};
std::atomic<unsigned> poseReports{};
void resetSeat(){
    settled=false;leaving=false;activeRig=nullptr;poseReports=0;
}
void trackSeat(unsigned key,const void* source,float time){
    if(!driver.load())return;
    switch(key){
        case 4123:case 4366:case 7173:case 20003:case 34987:case 43799:case 44596:case 46199:
            leaving=true;settled=false;return;
        case 6048:case 17481:case 19705:case 35822:case 39836:case 40405:
            if(time+.095f<field<float>(source,0x3c))return;
            break;
        default:break;
    }
    if(leaving.load())return;
    auto rig=field<const void*>(source,0x70);
    if(rig){activeRig=rig;settled=true;}
}
void selectDriver(addr id) noexcept {
    if(driver.exchange(id)!=id){turn=0;resetSeat();}
}
PoseRef bank(const CarClip& clip,int k,float& time) noexcept {
    if(k && k>=-range && k<=range){
        const int index=space(clip.id);
        if(index>=0){
            time=0.f;
            return poses[index][range+k];
        }
    }
    return {clip.stream,clip.bytes};
}
}
std::atomic<unsigned> carHits[std::size(carClips)]{};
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
        if((type!=1&&type!=2)||!field<void*>(ride,0x30))return 0;
        auto id=field<addr>(ride,0x220);
        if(!id || id==~addr(0))return 0;
        void* ent=resolveRide(ride,&id);
        if(!ent||field<addr>(ent,0x320)!=id||field<unsigned>(ent,0x490)!=type)return 0;
        if(type==1 && isRoadster(ent)){
            helm::selectDriver(id);
            return 4u;
        }
        helm::selectDriver(0);
        if(type==1)return 1u;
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
    // The mounted controller can dispatch repeatedly while the vehicle
    // waits for input. selectDriver handles a change of entity within type 4.
    if(vehicle.exchange(id)!=id){
        if(id!=4)helm::selectDriver(0);
        report("mount",id);
    }
    mountGame(start);
}
void __fastcall finishRide(void* ride) {
    exitGame(ride);
    auto old=vehicle.exchange(0);
    helm::selectDriver(0);
    for(unsigned i=0;i<total;++i) {
        unsigned a=nativeHits[i].exchange(0),b=rideHits[i].exchange(0);
        if(a)report("vanilla_pose",clips[i].id,a);
        if(b)report("trike_pose",clips[i].id,b);
    }
    if(old==4)for(unsigned i=0;i<std::size(carClips);++i){
        auto n=carHits[i].exchange(0);
        if(n)report("roadster_pose",carClips[i].id,n);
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
template<typename T,size_t N>
int identify(const void* resource,const T (&set)[N]) noexcept {
    if(!resource)return -1;
    __try {
        const unsigned n=field<unsigned>(resource,0x78);
        for(unsigned i=0;i<N;++i){
            if(n!=set[i].length)continue;
            auto b=static_cast<const Byte*>(resource);
            if(!memcmp(b+0x10,set[i].uuid,16) || !memcmp(b+0x0c,set[i].uuid,16))return int(i);
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){return -1;}
    return -1;
}
void __fastcall samplePose(void* resource,float time,void* out){
    const unsigned id=vehicle.load();
    if(id==4 && active()){
        const int key=identify(resource,carClips);
        if(key>=0){
            const auto& clip=carClips[key];
            alignas(64) Byte local[0x90]{};
            memcpy(local,resource,0x88);
            helm::trackSeat(clip.id,local,time);
            const auto pose=helm::bank(clip,helm::turn.load(),time);
            memcpy(local+0x78,&pose.bytes,sizeof(pose.bytes));
            memcpy(local+0x80,&pose.stream,sizeof(pose.stream));
            if(!carHits[key].fetch_add(1,std::memory_order_relaxed))report("roadster_first_pose",clip.id);
            sampleGame(local,time,out);
            return;
        }
    }
    if(id==1 || id==3 || (id==2 && active())){
        const int key=identify(resource,clips);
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
