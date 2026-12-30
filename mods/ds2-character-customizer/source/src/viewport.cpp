#include "editor.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace wardrobe {
namespace {
// The beginning and the two alternative tails of the same DS2 camera
// update run on one thread. Never retain an actor or camera pointer.
thread_local unsigned armedEpoch{};
constexpr WORD outfitFull=Viewport::shots[0];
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
    armedEpoch=0;
    auto& p=state.view.viewport;
    auto cam=p.camera();
    if (!p.drag || !cam || !component || !p.active() ||
        readAt<uintptr_t>(component,0)!=p.cameraClass) return cam;
    auto owner=readAt<const BYTE*>(component,0x48);
    if (!owner || !state.sceneClass || readAt<uintptr_t>(owner,0)!=state.sceneClass) return cam;
    auto config=readAt<const BYTE*>(cam,0x788);
    if (!config || config[0x28]!=1) return cam;
    p.samples.fetch_add(1,std::memory_order_relaxed);
    const auto id=p.epoch.load();
    if (p.closeup && (p.lease.load()&3)==static_cast<unsigned>(View::costume)) {
        const auto param=readAt<WORD>(config,0x2a);
        p.lastParam.store(param,std::memory_order_relaxed);
        const auto z=p.zoom.load();
        if (z && z<std::size(p.shots) && p.known(param)) {
            if (param==p.shots[z]) ++p.nearSeen;
            armedEpoch=id;
        }
    }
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
// DS2 has already submitted its regular camera request. Substitute only this
// frame's full-body outfit request. The game submits its own choice again on
// the next tick. Keep shared presets, stored selections and cargo untouched.
void frameZoom(BYTE* cam,BYTE layer,DWORD source) {
    const auto id=armedEpoch;
    armedEpoch=0;
    auto& p=state.view.viewport;
    const auto z=p.zoom.load();
    if (!id || !cam || layer!=1 || source!=0x139c9546 || !p.closeup || !z || z>=std::size(p.shots) ||
        id!=p.epoch.load() || !p.active() || (p.lease.load()&3)!=static_cast<unsigned>(View::costume) ||
        readAt<BYTE>(cam,0x7e1) || readAt<WORD>(cam,0x792)!=outfitFull) return;
    std::memcpy(cam+0x792,&p.shots[z],sizeof(WORD));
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
