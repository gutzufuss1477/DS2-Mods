#include "range.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <numbers>

namespace pod {
namespace {
constexpr DWORD table = 0x3261a78;
constexpr DWORD tickSlot = table+0x70;
constexpr DWORD tickRva = 0x108fd70;
constexpr DWORD moverTable = 0x33c63b0;
std::atomic<unsigned> events{};
std::atomic<uintptr_t> newFlight{};
std::atomic<float> damping{0.30f};
SRWLOCK motionLock=SRWLOCK_INIT;
MotionSample latest{};
Byte* game{};
Settings settings{};

template<class T> T at(const Byte* p,size_t off) {
    return *reinterpret_cast<const T*>(p+off);
}
Byte* ptr(const Byte* p,size_t off) { return at<Byte*>(p,off); }
bool valid(const Byte* p) {
    auto x = reinterpret_cast<uintptr_t>(p);
    return x>=0x10000 && x<0x00007fffffff0000ull && !(x&7);
}
bool type(const Byte* image, const Byte* p, DWORD rva) {
    return valid(p) && ptr(p,0)==image+rva;
}
int stale(DWORD code) {
    return (code==EXCEPTION_ACCESS_VIOLATION || code==EXCEPTION_IN_PAGE_ERROR)
        ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}
template<size_t N>
bool match(const Byte* image, DWORD rva, const char (&bytes)[N]) {
    return !std::memcmp(image+rva,bytes,N-1);
}
bool expected(Byte* image) {
    __try {
        return ptr(image,tickSlot)==image+tickRva &&
            ptr(image,moverTable+0xc8)==image+0xa35b10 &&
            ptr(image,moverTable+0xd0)==image+0xa35b50 &&
            match(image,0x108fd9b,"\x48\x8b\x81\x18\x03\x00\x00\x48\x8b\xf1\xc5\xfa") &&
            match(image,0x109002f,"\x48\x8b\x43\x08\x48\x8d\x94\x24\xb0\x00\x00\x00") &&
            match(image,0x1090e9f,"\x48\x8b\x96\x28\x03\x00\x00\x48\x85\xd2\x0f\x84") &&
            match(image,0x1091b95,"\x83\xf8\x03\x0f\x85\xd9\xed\xff\xff") &&
            match(image,0x1091bfe,"\x49\x8b\x85\x48\x04\x00\x00\x48\x8d\x8c\x24\xb0") &&
            match(image,0x1091c4f,"\x48\x85\xc0\x48\x8d\x78\xe0\x49\x0f\x44\xfe\xe8") &&
            match(image,0x1093041,"\xe8\xaa\xd0\xda\xff\xc5\xfa\x10\x8e\xd8\x01\x00") &&
            match(image,0x109310f,"\xc7\x86\xd8\x01\x00\x00\xcd\xcc\xcc\x3d") &&
            match(image,0x1093187,"\xc5\xfa\x10\x05\xbd\xde\x3c\x02\xc5\xf8\x2f\xc1") &&
            match(image,0xe400f0,
                "\xf6\x81\x58\x73\x00\x00\x01\x74\x0a\xc5\xf0\x57\xc9\xc5\xe8\x57\xd2\xeb\x10"
                "\xc5\xfa\x10\x91\x88\x31\x00\x00\xc5\xfa\x10\x89\x84\x31\x00\x00") &&
            match(image,0xa35b10,"\x48\x83\xec\x38\x80\xb9\x98\x00\x00\x00\x00\x74") &&
            match(image,0xa35b50,"\x40\x53\x48\x83\xec\x30\x80\xb9\x98\x00\x00\x00") &&
            match(image,0x1fd061a,"\x4c\x8b\x81\xc0\x00\x00\x00") &&
            match(image,0x1fd0698,"\xff\x90\xd0\x00\x00\x00") &&
            match(image,0x1901d0,"\x48\x83\xec\x38\x4c\x8b\x41\x48\x4c\x8b\xda\x4d");
    } __except(stale(GetExceptionCode())) { return false; }
}

Byte* launcherOf(Byte* image,Byte* action) {
    // Same two handle lookups as 0x108FDBC and 0x1269998. Skip inactive
    // entries. Never guess the launcher by distance to the player.
    auto root=ptr(image,0x623ead8);
    const auto key=at<uint64_t>(action,0x318);
    if (!type(image,root,0x3286cc8) || key==UINT64_MAX) return nullptr;
    auto states=ptr(root,0x58);
    auto objects=ptr(root,0x48);
    if (!valid(states) || !valid(objects)) return nullptr;
    auto record=ptr(states,((key>>41)&0x7fff)*8);
    if (!valid(record)) return nullptr;
    const auto handle=at<uint64_t>(record,8);
    if ((handle>>56)!=0x1f) return nullptr;
    auto launcher=ptr(objects,((handle>>41)&0x7fff)*8);
    if (!type(image,launcher,0x3283e08) || at<WORD>(launcher,0x28)!=0x0e05) return nullptr;
    return launcher;
}

bool readOffset(Byte* image,Byte* pod,Point& d) {
    auto sys=ptr(image,0x623df40);
    if (!valid(sys)) return false;
    const auto n=at<unsigned>(sys,0x38);
    auto players=ptr(sys,0x40);
    if (!valid(players) || n>16) return false;
    for (unsigned j=0;j<n;++j) {
        auto p=ptr(players,j*8);
        if (!valid(p) || at<unsigned>(p,0x70)) continue;
        const auto a=at<Point>(pod,0xe8), b=at<Point>(p,0x650);
        d={a.x-b.x,a.y-b.y,a.z-b.z};
        return std::abs(d.x)<3000 && std::abs(d.y)<3000 && std::abs(d.z)<3000;
    }
    return false;
}

// The pod direction handler resolves the active camera via 0x256970.
// Its first orientation column is the horizontal screen-right axis.
Movement screenRight(Byte* image,Movement launch) {
    __try {
        auto sys=ptr(image,0x623df40);
        if (valid(sys)) {
            auto view=ptr(sys,0x48);
            auto lens=valid(view)?ptr(view,0xc8):nullptr;
            auto camera=valid(lens)?ptr(lens,0x18):nullptr;
            if (valid(camera)) {
                const float x=at<float>(camera,0x20), y=at<float>(camera,0x24);
                const float len=std::sqrt(x*x+y*y);
                if (len>0.8f && len<1.1f) return {x/len,y/len};
            }
        }
    } __except(stale(GetExceptionCode())) {}
    const float len=std::hypot(launch.x,launch.y);
    if (len>0.01f && len<250) return {launch.y/len,-launch.x/len};
    return {1,0};
}
} // namespace

bool playerOffset(Byte* image,Byte* pod,Point& d) {
    __try { return readOffset(image,pod,d); }
    __except(stale(GetExceptionCode())) { return false; }
}
void setDamping(float value) { damping.store(value,std::memory_order_relaxed); }
void noteEvent(unsigned bits) { events.fetch_or(bits,std::memory_order_relaxed); }
unsigned takeSteeringEvents() { return events.exchange(0,std::memory_order_relaxed); }
uintptr_t takeFlight(bool& cargo) {
    const uintptr_t tag=newFlight.exchange(0);
    cargo=(tag&1)!=0;
    return tag&~uintptr_t(1);
}
bool takeMotion(MotionSample& sample) {
    AcquireSRWLockExclusive(&motionLock);
    sample=latest;
    latest={};
    ReleaseSRWLockExclusive(&motionLock);
    return sample.frames!=0;
}

Pod activePod(Byte* image,Byte* action) {
    __try {
        if (!type(image,action,table) || at<DWORD>(action,0x198)!=3 || action[0x19c]>1) return {};
        auto launcher=launcherOf(image,action);
        if (!launcher) return {};
        auto ref=ptr(launcher,0x448);
        if (!valid(ref)) return {};
        auto e=ref-0x20;
        if (!type(image,e,0x33c8728) || at<unsigned>(e,0x558)==1) return {};
        auto behavior=ptr(e,0xb80);
        if (!type(image,behavior,0x33c5878) || behavior[0x79] || behavior[0x78]>1) return {};
        // The native pod update uses this exact mover at 0x1FD061A.
        auto primary=ptr(e,0xc0);
        if (primary) {
            if (!type(image,primary,moverTable) || ptr(primary,0x48)!=e ||
                ptr(launcher,0x448)!=ref) return {};
            return {e,primary,behavior[0x78]!=0};
        }
        auto list=ptr(e,0xa8);
        const auto n=at<unsigned>(e,0xb0);
        if (!valid(list) || n>64) return {};
        for (unsigned j=0;j<n;++j) {
            auto m=ptr(list,8*j);
            if (type(image,m,moverTable) && ptr(m,0x48)==e && ptr(launcher,0x448)==ref)
                return {e,m,behavior[0x78]!=0};
        }
    } __except(stale(GetExceptionCode())) {}
    return {};
}

bool Steering::update(Movement& v,Movement axes,Movement right,bool chute,float dt,const Settings& config) {
    if (!(dt>0 && dt<=0.25f)) return false;
    const float length=std::hypot(axes.x,axes.y);
    const float power=std::clamp((length-config.deadZone)/(1-config.deadZone),0.0f,1.0f);
    if (!std::isfinite(length) || length>2 || !std::isfinite(right.x) || !std::isfinite(right.y)) return false;
    const float k=power>0 ? power/length : 0;
    const float dx=(axes.x*right.x-axes.y*right.y)*k;
    const float dy=(axes.x*right.y+axes.y*right.x)*k;
    const float speed=std::hypot(v.x,v.y);
    if (!std::isfinite(speed) || speed>175 || !std::isfinite(v.z)) return false;
    if (!chute) {
        // Turn the existing horizontal velocity on a bounded arc. Preserve
        // launch energy, height, gravity and native drag on each update.
        if (speed<0.1f) return false;
        float requested=0;
        if (power>0) {
            const float error=std::atan2(v.x*dy-v.y*dx,v.x*dx+v.y*dy);
            const float maxRate=config.turnDegrees*std::numbers::pi_v<float>/180;
            requested=std::clamp(error*4.5f,-maxRate,maxRate)*power;
        }
        yawRate+=(requested-yawRate)*(1-std::exp(-dt*1000/config.turnResponseMs));
        if (std::abs(yawRate)<0.001f) { yawRate=0; return false; }
        const float sn=std::sin(yawRate*dt),cs=std::cos(yawRate*dt);
        const float x=v.x*cs-v.y*sn;
        v.y=v.x*sn+v.y*cs;
        v.x=x;
        return true;
    }
    // Replace the thrust pulses with a bounded response in metres/second.
    // Once the player stops steering, coast briefly then return to the game.
    yawRate=0;
    if (power==0 && !braking) return false;
    braking=true;
    const float glideSpeed=static_cast<float>(config.glideSpeed);
    const float x=glideSpeed*dx-v.x, y=glideSpeed*dy-v.y;
    const float delta=std::hypot(x,y);
    // More authority against chute drag, with a continuous ramp on reversal.
    const float gain=std::min(1-std::exp(-dt*1000/config.glideResponseMs),config.acceleration*dt/std::max(delta,0.001f));
    v.x+=x*gain;
    v.y+=y*gain;
    if (power==0 && std::hypot(v.x,v.y)<0.12f) {
        v.x=v.y=0;
        braking=false;
    }
    return true;
}

bool containCargo(Movement& v,Point d,unsigned range,float dt,unsigned limit) {
    // Keep the cargo pod inside the player-relative state-4 cutoff. Also
    // reserve room for height within the user's independent cargo radius.
    if (!(dt>0 && dt<=0.25f) || !std::isfinite(d.z)) return false;
    const double radius=std::hypot(d.x,d.y);
    if (!(radius>1 && radius<3000)) return false;
    const double height=std::max(std::abs(d.z),std::abs(d.z+v.z*dt));
    const double ceiling=std::min(range+3.0,std::sqrt(std::max(0.0,static_cast<double>(limit)*limit-height*height)));
    const double rx=d.x/radius,ry=d.y/radius;
    const double outward=v.x*rx+v.y*ry;
    const double side=v.x*ry-v.y*rx;
    const double curvature=side*side*dt/std::max(1.0,radius);
    const double allowed=std::max(-12.0,(ceiling-radius)*1.6-curvature);
    if (!(outward>allowed)) return false;
    v.x-=static_cast<float>((outward-allowed)*rx);
    v.y-=static_cast<float>((outward-allowed)*ry);
    return true;
}

namespace {
struct Ride {
    Steering steering{};
    Byte* pod{};
    Movement launch{};
    Movement last{};
    MotionSample stats{};
    Point start{};
    float aimWait{};
    unsigned announced{};
    void report(unsigned bit) {
        if (!(announced&bit)) { announced|=bit; noteEvent(bit); }
    }
    void observe(Point position,Movement current,Movement applied,float dt,bool sam,bool chute) {
        if (!stats.frames || stats.chute!=chute) {
            stats={1,sam,chute};
            start=position;
        } else {
            stats.seconds+=dt;
            ++stats.frames;
            stats.maxGap=std::max(stats.maxGap,dt);
            stats.maxChange=std::max(stats.maxChange,std::hypot(current.x-last.x,current.y-last.y));
            if (stats.seconds>=0.49f) {
                stats.distance=static_cast<float>(std::hypot(position.x-start.x,position.y-start.y));
                stats.speed=std::hypot(current.x,current.y);
                if (TryAcquireSRWLockExclusive(&motionLock)) {
                    latest=stats;
                    ReleaseSRWLockExclusive(&motionLock);
                }
                stats={1,sam,chute};
                start=position;
            }
        }
        last=applied;
    }
};
using Tick = void (*)(Byte*,float);
// Consecutive action updates can run on different game workers. Keep each
// mode's history on the action and never wait on another game's worker.
struct Slot {
    SRWLOCK lock=SRWLOCK_INIT;
    Byte* action{};
    bool aiming{};
    Ride ride{};
};
Slot slots[2]{};

void steer(Byte* action,float dt,Ride& ride,unsigned mode,ReadVelocity getVelocity,SetVelocity setVelocity) {
    const auto body=activePod(game,action);
    if (!body.entity) {
        ride.stats={};
        if (at<float>(action,0x1e0)>0.45f && !ride.pod) ride.report(missingBody);
        return;
    }
    if (ride.pod!=body.entity) {
        ride={};
        ride.pod=body.entity;
        // Only use the aligned address as an identity token on the worker.
        newFlight.store(reinterpret_cast<uintptr_t>(body.entity) | (mode==0?1u:0u));
        std::memcpy(&ride.launch,body.entity+0x500,sizeof(ride.launch));
        ride.report(mode?samFlight:cargoFlight);
    }
    auto controls=ptr(action,0xa0);
    Movement axes{};
    if (settings.smoothSteering && valid(controls) && !(controls[0x7358]&1)) {
        axes.x=at<float>(controls,0x3184);
        axes.y=at<float>(controls,0x3188);
    }
    const bool pressed=std::hypot(axes.x,axes.y)>settings.deadZone;
    const bool control=settings.smoothSteering && (body.chute || settings.turnDegrees>0) &&
                       (pressed || ride.steering.braking || ride.steering.yawRate!=0);
    const bool guard=settings.cargoGuard && mode==0;
    if (!pressed) ride.stats={};
    if (!control && !guard) return;
    alignas(16) Movement v{};
    if (getVelocity(body.mover,&v)!=&v || !(std::hypot(v.x,v.y)<175) || !(std::abs(v.z)<175)) {
        ride.stats={};
        ride.report(steeringBlocked);
        return;
    }
    const auto original=v;
    if (std::hypot(ride.launch.x,ride.launch.y)<0.1f) ride.launch=v;
    const bool changed=control && ride.steering.update(v,axes,screenRight(game,ride.launch),body.chute,dt,settings);
    Point relative{};
    const bool haveReference=guard && playerOffset(game,body.entity,relative);
    if (guard && !haveReference) ride.report(guardUnavailable);
    const bool limited=haveReference && containCargo(v,relative,settings.metres,dt,settings.cargoLimit);
    if (changed || limited) {
        if (v.x!=original.x || v.y!=original.y) setVelocity(body.mover,&v);
        if (limited) ride.report(guardActive);
        if (changed && pressed) ride.report(body.chute ? (mode?samGlide:cargoGlide) : (mode?samTurn:cargoTurn));
    }
    // The native event path can also run on the chute transition frame.
    // Keep it in the quiet timer branch during both stages of direct control.
    if (control) {
        auto& timer=*reinterpret_cast<float*>(action+0x1d8);
        if (timer>=0 && timer<=1) timer=0.12f;
        if (pressed && settings.logMotion) ride.observe(at<Point>(body.entity,0xe8),original,v,dt,mode!=0,body.chute);
    }
}
} // namespace

void processAction(Byte* action,float dt,ReadVelocity getVelocity,SetVelocity setVelocity) {
    __try {
        if (!type(game,action,table) || action[0x19c]>1 || !(dt>0 && dt<=0.25f)) return;
        const auto mode=action[0x19c];
        const auto phase=at<DWORD>(action,0x198);
        auto& slot=slots[mode];
        if (!TryAcquireSRWLockExclusive(&slot.lock)) return;
        __try {
            auto& ride=slot.ride;
            if (slot.action!=action) {
                if (phase!=2 && phase!=3) return;
                slot.action=action;
                ride={};
            }
            if (slot.aiming && phase!=2) endPreview(mode==0);
            slot.aiming=phase==2 && (settings.highVisibility || settings.showPreview);
            if (phase==3) {
                if (settings.smoothSteering || settings.cargoGuard || settings.logCargo)
                    steer(action,dt,ride,mode,getVelocity,setVelocity);
            } else if (phase==2) {
                if (ride.pod) ride={};
                const auto power=selectLaunch(game,settings,mode!=0);
                if (power==Status::active) ride.report(mode?samPower:cargoPower);
                else if (power!=Status::inactive && power!=Status::waiting) ride.report(powerConflict);
                if (!slot.aiming) return;
                Profile view{};
                if (readPreview(game,action,view,damping.load(std::memory_order_relaxed),settings)) {
                    ride.report(view.estimate?estimated:aimReady);
                    if (view.exhausted) ride.report(arcExhausted);
                    ride.aimWait=0;
                } else {
                    view={};
                    view.cargo=mode==0;
                    if ((ride.aimWait+=dt)>1.0f) ride.report(aimUnavailable);
                }
                if (settings.showPreview) publishPreview(view);
            } else {
                slot.action=nullptr;
                ride={};
            }
        } __finally {
            ReleaseSRWLockExclusive(&slot.lock);
        }
    } __except(stale(GetExceptionCode())) { noteEvent(tickFault); }
}

namespace {
void updateAction(Byte* action,float dt) {
    processAction(action,dt,reinterpret_cast<ReadVelocity>(game+0xa35b50),
                  reinterpret_cast<SetVelocity>(game+0xa35b10));
    // Always run the game's original action exactly once, retaining its
    // collision, landing, chute deployment, inventory and animation logic.
    reinterpret_cast<Tick>(game+tickRva)(action,dt);
}
} // namespace

Status installSteering(Byte* image,Settings config) {
    if (!config.enabled || config.metres==350 ||
        (!config.smoothSteering && !config.highVisibility && !config.showPreview && !config.cargoGuard && !config.logCargo))
        return Status::inactive;
    if (!expected(image)) return Status::conflict;
    HMODULE pinned{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&game),&pinned)) return Status::protection;
    // Both catapult actions use this one virtual method. Publish the wrapper
    // atomically without modifying any shared controller or physics routine.
    DWORD old;
    if (!VirtualProtect(image+tickSlot,sizeof(void*),PAGE_READWRITE,&old)) return Status::protection;
    game=image;
    settings=config;
    auto slot=reinterpret_cast<void* volatile*>(image+tickSlot);
    auto original=image+tickRva;
    const bool applied=InterlockedCompareExchangePointer(slot,reinterpret_cast<void*>(&updateAction),
                                                         original)==original;
    DWORD ignored;
    if (!VirtualProtect(image+tickSlot,sizeof(void*),old,&ignored)) return Status::critical;
    return applied?Status::active:Status::conflict;
}
} // namespace pod
