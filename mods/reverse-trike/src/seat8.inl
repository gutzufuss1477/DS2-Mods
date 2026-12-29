// Final GameRig -> skeleton conversions on the supported Steam build.
// A local pose view ensures the original graph, including its cached idle,
// remains intact for the pickup, other graph layers and later frames.
namespace seat {
#include "rest82.h"
using V=helm::V4;
using Convert=void(__fastcall*)(void*,void*);
Convert bakeGame{},solveGame{};
struct alignas(16) View {
    void* table;
    const void* rig;
    V* q;
    V* t;
    Byte movement[0x30];
    V rotations[76], translations[27];
};
static_assert(offsetof(View,rotations)==0x50 && offsetof(View,t)==0x18);
bool seated(const V* t){
    const V& h=t[1];
    const V& r=t[2];const V& l=t[6];
    // A guard on the pelvis, pedals and both wrists together distinguishes
    // a seated pickup pose from walking, reaching and the current DS1 grip.
    const auto forward=[&](const V& v){return v.y-h.y;};
    const auto high=[&](const V& v){return v.z-h.z;};
    return std::abs(h.x-t[0].x)<.15f && std::abs(h.y-t[0].y)<.16f &&
        high(t[0])<-.01f && high(t[0])>-.23f &&
        forward(t[10])>.49f && forward(t[12])>.49f &&
        forward(t[10])<1.01f && forward(t[12])<1.01f &&
        std::abs(high(t[10]))<.36f && std::abs(high(t[12]))<.36f &&
        r.x-h.x>.16f && h.x-l.x>.16f && r.x-l.x>.38f && r.x-l.x<.88f &&
        forward(r)>.01f && forward(r)<.34f && forward(l)>.01f && forward(l)<.34f &&
        high(r)>-.14f && high(l)>-.14f && high(r)<.245f && high(l)<.245f;
}
void note(unsigned flag,const char* label,unsigned a,unsigned b){
    if(!(helm::poseReports.load()&flag) && !(helm::poseReports.fetch_or(flag)&flag))report(label,a,b);
}
bool prepare(void* in,View& result,unsigned path) noexcept {
    if(!in||vehicle.load()!=4||!helm::settled.load()||helm::leaving.load()||
       !helm::driver.load()||!active()||!sampleGame)return false;
    __try {
        const void* rig=field<const void*>(in,8);
        if(!rig||rig!=helm::activeRig.load()||field<int>(rig,0x68)!=76||
           field<int>(rig,0x6c)!=27||field<int>(rig,0x28)!=50)return false;
        auto q=field<const V*>(in,0x10);
        auto t=field<const V*>(in,0x18);
        if(!q||!t||reinterpret_cast<addr>(t)!=reinterpret_cast<addr>(q)+76*sizeof(V))return false;
        note(path,"roadster_rig_output",path,76);
        if(!seated(t)){
            // One bounded diagnostic per conversion path, even if the rig
            // uses a different origin than the prerecorded pickup idle.
            const float width=std::abs(t[2].x-t[6].x);
            const float reach=.5f*(t[2].y+t[6].y)-t[1].y;
            if(width>.37f && width<1.f && reach>=0.f && reach<.65f)
                note(path<<4,"roadster_idle_unmatched_mm",unsigned(width*1000.f),unsigned(reach*1000.f));
            return false;
        }
        const int turn=helm::turn.load();
        if(turn< -helm::range||turn>helm::range)return false;
        const auto neutral=turn==0?rest:helm::poses[0][turn+helm::range];
        // Use the game's own part decoder on private, aligned channels.
        // At time zero this sampler reads rig, duration and 80AE stream.
        alignas(64) Byte resource[0x90]{};
        memcpy(resource+0x70,&rig,sizeof(rig));
        memcpy(resource+0x78,&neutral.bytes,sizeof(neutral.bytes));
        memcpy(resource+0x80,&neutral.stream,sizeof(neutral.stream));
        memcpy(&result,in,0x41);
        result.q=result.rotations;result.t=result.translations;
        memcpy(result.q,q,sizeof(result.rotations));
        memcpy(result.t,t,sizeof(result.translations));
        sampleGame(resource,0.f,&result);
        if(!helm::knownAngle(result.q[1])||!helm::knownAngle(result.q[11])||!helm::knownAngle(result.q[34]))return false;
        // Preserve current root motion, gaze, equipment and non-body channels.
        const V relative=result.t[0];
        for(int j=0;j<76;++j)
            if(j==0 || (j>=6&&j<=8) || (j>=29&&j<=31) || j>=52)result.q[j]=q[j];
        for(int j=0;j<27;++j){
            if(j==1 || j==2 || j==6){
                result.t[j].x+=t[0].x-relative.x;
                result.t[j].y+=t[0].y-relative.y;
                result.t[j].z+=t[0].z-relative.z;
            }else result.t[j]=t[j];
        }
        // Extra clearance between the idle pelvis and the rear edge of the seat.
        result.t[1].y+=.045f;
        memcpy(result.movement,static_cast<Byte*>(in)+0x20,0x21);
        if(helm::leaving.load()||rig!=helm::activeRig.load()||vehicle.load()!=4)return false;
        note(path<<2,"roadster_idle_grip",path,unsigned((t[2].x-t[6].x)*1000.f));
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void __fastcall solve(void* pose,void* dest){
    View copy;
    solveGame(prepare(pose,copy,1)?static_cast<void*>(&copy):pose,dest);
}
void __fastcall bake(void* pose,void* dest){
    View copy;
    bakeGame(prepare(pose,copy,2)?static_cast<void*>(&copy):pose,dest);
}
}
