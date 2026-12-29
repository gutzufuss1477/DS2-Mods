// Private visual pose only. Keep the DS2 suspension, tyre contact and steering physics.
namespace helm {
using V4=front::Translation;
using Pose=void(__fastcall*)(void*,float,V4*,V4*);
using Camera=void(__fastcall*)(void*,unsigned,addr,unsigned,void*,Byte);
Pose poseGame{};
Camera cameraGame{};
constexpr addr site=0x1f90eb0, dispatch=0x1f92689;
constexpr addr cameraSite=0xe21880, enterCam=0xf9afd1, leaveCam=0xf980bc;
std::atomic<unsigned> trace{};
bool knownAngle(const V4& q) noexcept {
    float norm=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;
    return norm>.97f && norm<1.03f;
}
int notch(const V4& a,const V4& b) noexcept {
    // DS2 joints 4 and 8 are the steering knuckles, not the spinning tyres.
    auto yaw=[](const V4& v){return std::atan2(2.f*(v.w*v.z+v.x*v.y),1.f-2.f*(v.y*v.y+v.z*v.z));};
    const float input=(yaw(a)+yaw(b))*.5f;
    return int(std::round(std::clamp(-input/.48f,-1.f,1.f)*range));
}
bool adjust(const void* car,V4* q,V4* t,addr caller) noexcept {
    if(caller!=dispatch||!active()||!q||!t||!isRoadster(car))return false;
    __try {
        const addr id=field<addr>(car,0x320);
        if(!id||id==~addr(0))return false;
        const auto anim=field<void*>(car,0xc8);
        if(!anim)return false;
        const auto page=field<unsigned>(anim,0x230);
        if(page>1)return false;
        auto rig=field<void*>(anim,0xf0+0xb0*page);
        if(!rig)return false;
        const int joints=field<int>(rig,0x30);
        if((joints!=55 && joints!=122) || reinterpret_cast<addr>(t)!=reinterpret_cast<addr>(q)+sizeof(V4)*joints)return false;
        if(!knownAngle(q[4])||!knownAngle(q[8]))return false;
        const int k=notch(q[4],q[8]);
        const float half=.5f*radians*(float(k)/range),s=std::sin(half);
        q[41]={0.f,.95750701f*s,-.28840998f*s,std::cos(half)};
        t[41].x=-.3130647f;t[41].y=-.20794678f;t[41].z=.91990227f;
        if(driver.load()==id && vehicle.load()==4){
            turn.store(k);
            unsigned flag=k<0?1u:k>0?2u:4u;
            if((trace.load()&flag)==0 && !(trace.fetch_or(flag)&flag))
                report(k<0?"roadster_steer_left":k>0?"roadster_steer_right":"roadster_straight",unsigned(std::abs(k)),unsigned(joints));
        }
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void __fastcall pose(void* car,float dt,V4* q,V4* t){
    auto caller=reinterpret_cast<addr>(_ReturnAddress())-image;
    poseGame(car,dt,q,t);
    adjust(car,q,t,caller);
}
// Exact requests made by the two pickup transitions. All other game
// cameras keep their original arguments, even while the Roadster is active.
bool externalView(addr caller,unsigned cue,unsigned flags,const void* car) noexcept {
    if(caller==enterCam && flags==8){
        switch(cue){
            case 0x01db16b4: case 0x3dfd6efc: case 0x75b4f600:
            case 0x3897a3d5: case 0x53758bed: case 0x6f53f3a5: break;
            default:return false;
        }
    } else if(caller==leaveCam && flags==0x18){
        switch(cue){
            case 0x571091ab: case 0x6b36e9e3: case 0x15371611:
            case 0x7ed53e29: case 0x42f34661: break;
            default:return false;
        }
    }else return false;
    if(!active()||vehicle.load()!=4||!isRoadster(car))return false;
    __try {
        auto id=field<addr>(car,0x320);
        return id && id!=~addr(0) && driver.load()==id;
    } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void __fastcall camera(void* manager,unsigned cue,addr arg,unsigned flags,void* car,Byte force){
    auto caller=reinterpret_cast<addr>(_ReturnAddress())-image;
    if(externalView(caller,cue,flags,car)){
        if(caller==leaveCam){leaving=true;settled=false;}
        report(caller==enterCam?"roadster_entry_view":"roadster_exit_view",cue,flags);
        return;
    }
    cameraGame(manager,cue,arg,flags,car,force);
}
}
