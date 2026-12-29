namespace testSeat {
using seat::View;
#include "rest82_samples.h"
unsigned samples{},pass{},changed{};
void __fastcall decode(void* resource,float seconds,void* pose){
    auto& v=*static_cast<View*>(pose);
    const auto& mark=seat::rest;
    if(seconds || field<const void*>(resource,0x70)!=v.rig ||
       field<const Byte*>(resource,0x80)!=mark.stream || field<unsigned>(resource,0x78)!=mark.bytes)return;
    ++samples;
    v.t[0]={0,0,0,0};
    v.t[1]={0,0,.105f,0};
    v.t[2]={.158f,.354f,.341f,0};
    v.t[6]={-.153f,.356f,.334f,0};
}
void __fastcall output(void* pose,void* dst){
    auto& v=*static_cast<View*>(pose);
    auto& old=*static_cast<View*>(dst);
    if(pose==dst){++pass;return;}
    if(v.q!=old.q&&v.t!=old.t&&std::abs(v.t[2].y-v.t[0].y-.354f)<.001f &&
       std::abs(v.t[1].y-v.t[0].y-.045f)<.001f && !seat::seated(v.t)&&
       !memcmp(v.q+6,old.q+6,3*sizeof(seat::V))&&!memcmp(v.t+10,old.t+10,17*sizeof(seat::V))&&
       !memcmp(v.movement,old.movement,0x21))++changed;
}
int run(){
    Byte def[0x108]{},resource[0x90]{};
    put<int>(def,0x28,50);put<int>(def,0x68,76);put<int>(def,0x6c,27);
    put<void*>(resource,0x70,def);put<float>(resource,0x3c,3.55f);
    View v{};v.rig=def;v.q=v.rotations;v.t=v.translations;
    for(auto& q:v.rotations)q.w=1.f;
    v.t[1]={0,0,.09f,0};v.t[2]={.32f,.22f,.21f,0};v.t[6]={-.30f,.22f,.25f,0};
    v.t[10]={.16f,.79f,0,0};v.t[12]={-.17f,.79f,0,0};v.movement[3]=55;
    auto saved=sampleGame;
    sampleGame=decode;seat::solveGame=output;seat::bakeGame=output;
    enabled=true;view::failed=false;view::seen=15;
    helm::selectDriver(117);vehicle=4;
    helm::trackSeat(6048,resource,1.f);
    seat::solve(&v,&v);
    CHECK(!helm::settled && pass==1);
    helm::trackSeat(6048,resource,3.54f);
    CHECK(helm::settled && seat::seated(v.t));
    for(float y:{0.f,-.66f,1.565f}){
        for(auto& t:v.translations)t.y+=y;
        View before=v;
        seat::solve(&v,&v);seat::bake(&v,&v);
        CHECK(!memcmp(&before,&v,sizeof(v)));
        for(auto& t:v.translations)t.y-=y;
    }
    CHECK(samples==6 && changed==6);
    // Replay real absolute and seat-relative translations as final graph inputs.
    // Both output paths must keep the caller's channels byte-identical.
    View keep=v;
    constexpr int keys[]={0,1,2,6,10,12};
    for(const auto& frame:idleFrames){
        for(int j=0;j<6;++j)v.translations[keys[j]]=frame[j];
        CHECK(seat::seated(v.t));
        View before=v;
        seat::solve(&v,&v);seat::bake(&v,&v);
        CHECK(!memcmp(&before,&v,sizeof(v)));
    }
    CHECK(samples==6+2*std::size(idleFrames) && changed==samples);
    printf("OK %zu DS2 parked poses and transition endpoints on both conversions\n",std::size(idleFrames));
    v=keep;samples=changed=6;
    vehicle=1;seat::solve(&v,&v);vehicle=4;
    v.t[2].x=.158f;v.t[2].y=.354f;seat::solve(&v,&v);
    v.t[2]={.32f,.22f,.21f,0};
    v.t[10].y=0;seat::solve(&v,&v);v.t[10].y=.79f;
    put<int>(def,0x68,75);seat::solve(&v,&v);put<int>(def,0x68,76);
    helm::trackSeat(44596,resource,0.f);
    helm::trackSeat(28881,resource,.2f);
    seat::bake(&v,&v);
    CHECK(pass==6 && samples==6 && !helm::settled);
    vehicle=0;helm::selectDriver(0);sampleGame=saved;
    puts("OK local rest pose view, both conversions, 3 origins, pickup, entry, exit, active grip and wrong rig untouched");
    return 0;
}
}
