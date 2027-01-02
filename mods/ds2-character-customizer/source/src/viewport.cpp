#include "editor.h"
#include "framing.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace wardrobe {
namespace {
// The beginning and the two alternative tails of the same DS2 camera
// update run on one thread. Never retain an actor or camera pointer.
thread_local unsigned armedEpoch{};
constexpr WORD outfitFull=Viewport::outfitFull;
thread_local bool armedRestore{};
thread_local unsigned controlled{};
thread_local float lastLens{};
template<class T> T readAt(const BYTE* object,size_t offset) noexcept {
    T value;
    std::memcpy(&value,object+offset,sizeof value);
    return value;
}
}

bool Viewport::active() const noexcept {
    const auto token=lease.load();
    if (!token) return false;
    const auto now=GetTickCount64();
    const auto kind=static_cast<View>(token&3);
    return now<(token>>2) && kind!=View::none && state.enabled.load() && state.combined &&
        state.lastType[0].load()==0 && state.lastType[1].load()==0 &&
        !state.rejected.load() && state.view.recent(now,480)==kind;
}

// Only the ordinary top-level widget pass. The special passes following the
// composite, dialog rendering, recursion, gameplay and 3D scene stay native.
void onWidget(BYTE* widget,int pass,const void* transform) {
    auto& p=state.view.viewport;
    if (p.clean && widget && transform && pass==1 && (p.active() || (state.terminal.back.fadeUntil && state.terminal.back.covering(GetTickCount64()))) &&
        !readAt<uintptr_t>(widget,0x138) && readAt<uintptr_t>(widget,0x3b8)) {
        p.hidden.fetch_add(1,std::memory_order_relaxed);
        return;
    }
    p.draw(widget,pass,transform);
}

// Latest target wins. Both axes in milliradians relative to the first drag.
// A packed timestamp prevents stale input crossing a pause or a menu switch.
void Viewport::rotate(int yaw,int pitch) noexcept {
    if (!drag || !active()) return;
    const auto x=static_cast<unsigned>(std::clamp(yaw,-3142,3142)+4096);
    const auto y=static_cast<unsigned>(std::clamp(pitch,-650,650)+1024);
    motion.store(((GetTickCount64()+400)<<24)|(Bits(y)<<13)|x);
    ++requests;
}

// The original camera lookup runs at the start of the AKukan update. Use
// the same angle command and orientation space as that routine. No global
// input state, direct transform edits or game-thread work on the UI thread.
BYTE* onCamera(BYTE* component) {
    armedEpoch=0;armedRestore=false;
    auto& p=state.view.viewport;
    auto cam=p.camera();
    const auto now=GetTickCount64();
    const bool active=p.active();
    const bool restore=!active && controlled && now<p.restoreBy.load() && state.enabled &&
        state.view.recent(now,250)==View::costume && !p.lease.load();
    if (!p.drag || !cam || !component || !(active || restore) ||
        readAt<uintptr_t>(component,0)!=p.cameraClass) return cam;
    auto owner=readAt<const BYTE*>(component,0x48);
    if (!owner || !state.sceneClass || readAt<uintptr_t>(owner,0)!=state.sceneClass) return cam;
    auto config=readAt<const BYTE*>(cam,0x788);
    if (!config || config[0x28]!=1) return cam;
    p.samples.fetch_add(1,std::memory_order_relaxed);
    const auto id=p.epoch.load();
    if (p.closeup && (restore || (p.lease.load()&3)==static_cast<unsigned>(View::costume))) {
        const auto param=readAt<WORD>(config,0x2a);
        p.lastParam.store(param,std::memory_order_relaxed);
        if (param==outfitFull && (restore || p.framing.load() || controlled)) {
            armedEpoch=id;armedRestore=restore;
            if (controlled && std::abs(readAt<float>(cam,0x914)-lastLens)<.01f) ++p.nearSeen;
        }
    }
    if (!active) return cam;
    const auto command=p.motion.exchange(0);
    if (!command || GetTickCount64()>=(command>>24)) return cam;
    const float pitch=readAt<float>(cam,0xf90),yaw=readAt<float>(cam,0xf94);
    if (!std::isfinite(pitch) || !std::isfinite(yaw) || std::abs(pitch)>1.6f || std::abs(yaw)>6.4f) {
        ++p.invalid;return cam;
    }
    if (p.originId!=id) {p.homePitch=pitch;p.homeYaw=yaw;p.originId=id;}
    const auto x=(int(command&8191)-4096)*0.001f;
    const auto y=(int((command>>13)&2047)-1024)*0.001f;
    const auto azimuth=std::remainder(p.homeYaw+x,6.2831853f);
    const auto tilt=std::clamp(p.homePitch+y,-1.45f,1.45f);
    if (id==p.epoch.load() && p.active()) {
        p.angles(cam,tilt,azimuth,.035f,0x37855370,3);
        ++p.applied;
    }
    return cam;
}
namespace {
// Only the native outfit update writes this transient command buffer here.
// Use the camera's own offset + FOV channels, leaving the world transform,
// shared lens resources, distance and angle channels unchanged.
void frameZoom(BYTE* cam,BYTE layer,DWORD source) {
    const auto id=armedEpoch;
    armedEpoch=0;
    auto& p=state.view.viewport;
    if (!id || !cam || layer!=1 || source!=0x139c9546 || !p.closeup ||
        id!=p.epoch.load() || readAt<BYTE>(cam,0x7e1) || readAt<WORD>(cam,0x792)!=outfitFull) return;
    if (armedRestore) {
        if (p.lease || GetTickCount64()>=p.restoreBy.load()) return;
    } else if (!p.active() || (p.lease.load()&3)!=unsigned(View::costume)) return;
    const Bits target=armedRestore?0:p.framing.load();
    if (!target && !controlled) return;
    const auto frame=Framing::decode(target);
    if (frame.scale<.799f || frame.scale>5.001f || std::abs(frame.x)>1.051f || std::abs(frame.z)>1.201f) {
        ++p.invalid;return;
    }
    const DWORD flags=readAt<DWORD>(cam,0xdb0);
    if (flags&6u) {++p.collisions;return;}
    struct Command {float value,seconds;DWORD mode,source;};
    static_assert(sizeof(Command)==16);
    const float ease=target?.065f:.04f;
    const float offset[]{frame.x,0.f,frame.z,0.f};
    const Command slide{0.f,ease,5,0xffffffffu},lens{frame.fov(),ease,5,0xffffffffu};
    DWORD pending=flags|6u;
    std::memcpy(cam+0xdf0,offset,sizeof(offset));
    std::memcpy(cam+0xe10,&slide,sizeof(slide));
    std::memcpy(cam+0xe40,&lens,sizeof(lens));
    std::memcpy(cam+0xdb0,&pending,sizeof(pending));
    controlled=target?id:0;lastLens=lens.value;
    if (!target) p.restoreBy=0;
    ++p.nearFrames;
}
}
void onBlendIn(BYTE* cam,BYTE layer,BYTE flag,float value,float time,DWORD source) {
    frameZoom(cam,layer,source);
    state.view.viewport.blendIn(cam,layer,flag,value,time,source);
}
void onBlendOut(BYTE* cam,BYTE layer,float time,DWORD source) {
    frameZoom(cam,layer,source);
    state.view.viewport.blendOut(cam,layer,time,source);
}
}
