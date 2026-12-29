// One update of the player's local joint buffer, just before model-space
// transforms. Includes frames where the pickup uses a cached pose.
namespace hands {
using V=helm::V4;
struct Joint { V q,t,scale; };
struct Upper { V hips,q[47],right,left; };
#include "arms9.h"
static_assert(sizeof(Joint)==48 && std::size(bank)==2*helm::range+1);
constexpr addr site=0x224d70,caller=0x27dbdd;
using Publish=void(__fastcall*)(void*,void*);
Publish publishGame{};
V add(V a,V b)noexcept{return {a.x+b.x,a.y+b.y,a.z+b.z,0};}
V sub(V a,V b)noexcept{return {a.x-b.x,a.y-b.y,a.z-b.z,0};}
float norm2(V a)noexcept{return a.x*a.x+a.y*a.y+a.z*a.z;}
V mul(V a,V b)noexcept{
    return {a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
            a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
            a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,
            a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};
}
V inv(V a)noexcept{return {-a.x,-a.y,-a.z,a.w};}
V rotate(V q,V p)noexcept{p.w=0;return mul(mul(q,p),inv(q));}
struct Point {
    V p{},q{0,0,0,1};
    bool advance(const Joint* joints,int first,int last)noexcept{
        for(int j=first;j<=last;++j){
            const auto& a=joints[j];
            if(!helm::knownAngle(a.q)||!(norm2(a.t)<2.5f))return false;
            p=add(p,rotate(q,a.t));
            q=mul(q,a.q);
        }
        return true;
    }
};
struct Contacts {
    Point chest,r,l,a,b;
    bool read(const Joint* j)noexcept{
        if(!chest.advance(j,1,1))return false;
        a=b=chest;
        if(!chest.advance(j,2,5))return false;
        r=l=chest;
        return r.advance(j,6,9)&&l.advance(j,36,39)&&a.advance(j,63,65)&&b.advance(j,68,70);
    }
    V right()const noexcept{return add(r.p,rotate(r.q,{0,.082f,0,0}));}
    V left()const noexcept{return add(l.p,rotate(l.q,{0,-.082f,0,0}));}
    bool seated(V h)const noexcept{
        const auto forward=[&](V p){return p.y-h.y;};
        const auto height=[&](V p){return p.z-h.z;};
        return forward(a.p)>.42f && forward(b.p)>.42f &&
            std::abs(height(a.p))<.43f && std::abs(height(b.p))<.43f &&
            height(chest.p)>.12f && height(chest.p)<.32f &&
            r.p.x-l.p.x>.35f && r.p.x-l.p.x<.92f &&
            forward(r.p)>-.08f && forward(l.p)>-.08f &&
            forward(r.p)<.37f && forward(l.p)<.37f &&
            height(r.p)<.265f && height(l.p)<.265f;
    }
};
// If the game reuses the previous local pose, only advance a grip that
// exactly matches our own joint outputs. Never redirect another gesture.
const Upper* previous(const Joint* j)noexcept{
    for(const auto& a:bank){
        if(!memcmp(&j[7].q,&a.q[6],sizeof(V)) && !memcmp(&j[8].q,&a.q[7],sizeof(V)) &&
           !memcmp(&j[37].q,&a.q[27],sizeof(V)) && !memcmp(&j[38].q,&a.q[28],sizeof(V)) &&
           !memcmp(&j[1].q,&a.q[0],sizeof(V)))return &a;
    }
    return nullptr;
}
bool apply(void* page,addr from) noexcept{
    if(from!=caller||!page||vehicle.load()!=4||!active()||!helm::settled.load()||helm::leaving.load())return false;
    const auto id=helm::driver.load();
    const auto rig=helm::activeRig.load();
    if(!rig||!id)return false;
    __try {
        auto sk=field<const void*>(page,0x20);
        if(!sk || field<int>(page,0x28)!=2 || field<int>(sk,0x30)!=80)return false;
        seat::note(0x100,"roadster_local_page",80,2);
        if(field<const void*>(rig,0x20)!=sk || field<int>(rig,0x68)!=76 ||
            field<int>(rig,0x6c)!=27 || field<int>(rig,0x28)!=50)return false;
        auto j=field<Joint*>(page,0x30);
        if(!j || reinterpret_cast<addr>(j)%16 || field<addr>(page,0x38)!=reinterpret_cast<addr>(j)+80*sizeof(Joint))return false;
        Contacts before;
        if(!before.read(j))return false;
        const V h=j[1].t;
        const int turn=helm::turn.load();
        if(turn< -helm::range||turn>helm::range)return false;
        const auto& src=bank[turn+helm::range];
        const auto width=std::abs(before.r.p.x-before.l.p.x);
        const auto reach=std::abs((before.r.p.y+before.l.p.y)*.5f-h.y);
        seat::note(0x200,"roadster_local_wrists_mm",unsigned(width*1000),unsigned(reach*1000));
        const Upper* old=previous(j);
        if(old==&src || (!old&&!before.seated(h)))return false;
        // The local pickup idle uses the entry/exit handoff as its origin.
        // Preserve the host translation. A cached pose already carries the
        // entire handoff correction, even if the steering direction changes.
        V bias=sub(h,old?old->hips:V{0,0,.088f,0});
        if(!old){
            if(norm2(bias)<.0009f)bias={};
            bias.y+=idleAdvance;
        }
        const auto hip=add(src.hips,bias);
        if(!(norm2(sub(hip,h))<(old?.0121f:.0441f)))return false;
        // A clean frame supplies the stock seated pose. Work in root-local
        // space and preserve the existing leg orientations, gaze and gear.
        Joint temp[80];
        memcpy(temp,j,sizeof(temp));
        const auto compensate=mul(inv(src.q[0]),j[1].q);
        for(int k:{63,68})temp[k].q=mul(compensate,j[k].q);
        for(int k=1;k<=26;++k)temp[k].q=src.q[k-1];
        for(int k=36;k<=56;++k)temp[k].q=src.q[k-10];
        temp[1].t={hip.x,hip.y,hip.z,h.w};
        Contacts after;
        if(!after.read(temp) || norm2(sub(after.right(),add(src.right,bias)))>.0004f ||
           norm2(sub(after.left(),add(src.left,bias)))>.0004f){
            seat::note(0x400,"roadster_local_mismatch",unsigned(turn+helm::range),0);
            return false;
        }
        if(!helm::settled.load()||helm::leaving.load()||vehicle.load()!=4 ||
           id!=helm::driver.load()||rig!=helm::activeRig.load())return false;
        for(int k=1;k<=26;++k)j[k].q=temp[k].q;
        for(int k=36;k<=56;++k)j[k].q=temp[k].q;
        j[1].t=temp[1].t;
        j[63].q=temp[63].q;j[68].q=temp[68].q;
        if(!old){
            auto mm=[](float y){return unsigned(3000.f+1000.f*std::clamp(y,-2.99f,2.99f));};
            seat::note(0x4000u,"roadster_rest_y_mm_plus3000",mm(h.y),mm(hip.y));
            seat::note(0x8000u,"roadster_grip_y_mm_plus3000",mm(after.right().y),mm(after.left().y));
            if(std::isfinite(j[0].t.y))seat::note(0x10000u,"roadster_root_y_mm_plus3000",mm(j[0].t.y),unsigned(turn+helm::range));
        }
        seat::note(turn==0?0x800u:turn>0?0x1000u:0x2000u,"roadster_local_grip",unsigned(turn+helm::range),unsigned(width*1000));
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void __fastcall publish(void* state,void* page){
    const auto from=reinterpret_cast<addr>(_ReturnAddress())-image;
    publishGame(state,page);
    apply(page,from);
}
}
