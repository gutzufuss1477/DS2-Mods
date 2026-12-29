// Visual adjustment after the stock solver has stored the physical wheel
// positions and returned to parent-relative translations (Steam 1.10.89.0).
namespace front {
struct alignas(16) Translation {float x,y,z,w;};
using Pose=void(__fastcall*)(void*,float,Translation*);
Pose poseGame{};
constexpr addr site=0x1f30020, dispatch=0x1f32b7d;
struct Motion {const void* object;addr id;float t;bool boost;};
Motion states[16]{};
SRWLOCK lock=SRWLOCK_INIT;
unsigned nextSlot=0;
std::atomic<unsigned> reports{0};
float step(float t,float dt,bool on){
    if(!(dt>0 && dt<1))return t;
    return std::clamp(t+(std::min)(dt,.08f)*(on?4.0f:-3.2f),0.f,1.f);
}
bool enabledFor(const void* bike) {
    // Same condition used by the native SteeringScaleInBoost branch.
    if(!field<unsigned>(bike,0x4fc)||field<int>(bike,0x4e4)!=2)return false;
    auto input=field<void*>(bike,0x5c0);
    return input && field<float>(input,0x14)>1.000001f;
}
bool adjust(const void* bike,float dt,Translation* p,addr caller) noexcept {
    if(caller!=dispatch || !active() || !p || !isTrike(bike))return false;
    __try{
        const auto id=field<addr>(bike,0x320);
        if(!id||id==~addr(0))return false;
        // IDs resolved by DS2 from FrontWheelLeft/Right and BackWheel.
        if(field<int>(bike,0x1210)!=7 || field<int>(bike,0x1214)!=29 ||
           field<int>(bike,0x1218)!=47){
            if(reports.fetch_add(1)<4)report("front_ids",field<unsigned>(bike,0x1210),field<unsigned>(bike,0x1214));
            return false;
        }
        auto anim=field<void*>(bike,0xc8);
        if(!anim)return false;
        const auto index=field<unsigned>(anim,0x230);
        if(index>1)return false;
        auto rig=field<void*>(anim,0xf0+0xb0*index);
        if(!rig||field<int>(rig,0x30)!=57)return false;
        const bool on=enabledFor(bike);
        // Check for the local, fully open pose. Never accumulate a previous
        // frame's offset or modify a different animation representation.
        const float a=p[3].x,b=p[25].x;
        if(!(a<-.15f&&a>-.21f&&b>.15f&&b<.21f&&p[4].x>-.04f&&
             p[4].x<.04f&&p[26].x>-.04f&&p[26].x<.04f)){
            if(reports.fetch_add(1)<4)report("front_pose_skipped",on?1:0);
            return false;
        }
        AcquireSRWLockExclusive(&lock);
        Motion* m=nullptr;
        for(auto& s:states)if(s.object==bike&&s.id==id){m=&s;break;}
        if(!m){m=&states[nextSlot++%std::size(states)];*m={bike,id,0,false};}
        const bool changed=on!=m->boost;
        m->boost=on;
        const float t=m->t=step(m->t,dt,on);
        ReleaseSRWLockExclusive(&lock);
        if(changed&&reports.fetch_add(1)<30)report(on?"front_boost":"front_normal",7,29);
        if(t<=0)return false;
        // Pull the arm back by 47 mm, the outer fork by another 90 mm.
        // Splitting this keeps the two inner arm ends on their own side.
        const float blend=t*t*(3.f-2.f*t);
        p[3].x+=.047f*blend;p[25].x-=.047f*blend;
        p[4].x+=.090f*blend;p[26].x-=.090f*blend;
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void __fastcall pose(void* bike,float dt,Translation* p){
    const auto caller=reinterpret_cast<addr>(_ReturnAddress())-image;
    poseGame(bike,dt,p);
    adjust(bike,dt,p,caller);
}
}
