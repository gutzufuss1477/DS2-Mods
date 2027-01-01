#pragma once
#include <windows.h>
#include <array>
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <cwchar>

namespace sky {
using Slots = std::array<unsigned char,8>;
using Weights = std::array<float,4>;
constexpr int wrap(int x,int n){return (x%n+n)%n;}
constexpr int presetHour[]={0,3,6,9,12,15,18,21};
constexpr int order[]={2,0,1,7,8,3,4,5,6,9,10,11,12,13};

inline int binding(const wchar_t* key){
    if(!_wcsicmp(key,L"Insert")||!_wcsicmp(key,L"Einfg")) return VK_INSERT;
    if(!_wcsicmp(key,L"Home")||!_wcsicmp(key,L"Pos1")) return VK_HOME;
    if(!_wcsicmp(key,L"End")||!_wcsicmp(key,L"Ende")) return VK_END;
    if(!_wcsicmp(key,L"Delete")||!_wcsicmp(key,L"Entf")) return VK_DELETE;
    if((key[0]==L'F'||key[0]==L'f') && key[1]>=L'1' && key[1]<=L'9'){
        int n=key[1]-L'0';
        if(key[2]){
            if(key[2]<L'0'||key[2]>L'9'||key[3])return 0;
            n=n*10+key[2]-L'0';
        }
        return n<=24 ? VK_F1+n-1 : 0;
    }
    if(key[0]&&!key[1]){
        int k=towupper(key[0]);
        if((k>='A'&&k<='Z')||(k>='0'&&k<='9'))return k;
    }
    return 0;
}
constexpr bool valid(const Slots& slots){
    for(auto v:slots)if(v>3)return false;
    return true;
}
inline bool valid(const Weights& weights){
    float sum=0;
    for(float v:weights){
        if(!std::isfinite(v)||v<0||v>1)return false;
        sum+=v;
    }
    return std::abs(sum-1.f)<.001f;
}
// Simulate only a short sequence. Never change the persistent DS2 profile,
// its global forecast timer or the game's random state.
inline Slots sample(const Weights& weights,uint32_t seed){
    Slots slots{};
    for(auto& v:slots){
        seed=seed*1664525u+1013904223u;
        double u=(seed>>8)/16777216.0;
        for(int j=3;j>=0;--j){
            if(u<weights[j]){v=static_cast<unsigned char>(j);break;}
            u-=weights[j];
        }
    }
    return slots;
}
// One daily change point is enough for a constant schedule. A zero count
// means disabled. Inputs may be in any order until the user applies them.
struct DayPlan {
    int count{};
    std::array<int,8> times{};
    Slots weather{};
    bool operator==(const DayPlan&)const=default;
    bool valid()const{
        if(count<1||count>8)return false;
        for(int i=0;i<count;i++){
            if(times[i]<0||times[i]>=1440||weather[i]>3)return false;
            for(int j=0;j<i;j++)if(times[i]==times[j])return false;
        }
        return true;
    }
    int indexAt(int minute)const{
        int best=1440,index=-1;
        for(int i=0;i<count;i++){
            const int delta=wrap(minute-times[i],1440);
            if(delta<best){best=delta;index=i;}
        }
        return index;
    }
    int nextAfter(int minute)const{
        if(count<2)return -1;
        int best=1440,index=-1;
        for(int i=0;i<count;i++){
            const int delta=wrap(times[i]-minute,1440);
            if(delta>0&&delta<best){best=delta;index=i;}
        }
        return index;
    }
    void sort(){
        for(int i=1;i<count;i++)for(int j=i;j>0&&times[j]<times[j-1];--j){
            std::swap(times[j],times[j-1]);std::swap(weather[j],weather[j-1]);
        }
    }
};
enum class Action { none, time, direct, plan, restore };
enum class Result { none, clock, forecast, restored, expired, unavailable, changed, error, started };
enum class Gate { waiting, state, busy, player, clock, manager, map, region, data, event, ready };
constexpr const char* gateName[]={"frame","state","busy","player","clock","manager","map","region","forecast","event","ready"};
struct View {
    Gate gate=Gate::waiting;
    uint64_t stamp{},epoch{};
    int minute=-1,region=0,local=-1,profile=-1;
    unsigned special{};
    bool canWeather{},canRestore{},fault{};
    int target=-1;
    uint64_t elapsed{};
    bool reached{},accelerated{};
    float period{},remaining{};
    DayPlan plan{};
    Slots slots{};
    std::array<Weights,14> weights{};
};
struct Request {
    Action action{};
    uint64_t stamp{},epoch{};
    int minute{},region{},originalProfile{};
    DayPlan plan{};
    Slots slots{},seen{};
};
struct Menu {
    int row=0,minute=720,preset=4,direct=0;
    uint32_t seed=1;
    bool initialized=false,flow=false;
    int section=0,profileIndex=-1;
    DayPlan draft{2,{360,480},{0,2}},own=draft;
    void init(const View& v,uint32_t salt){
        if(initialized||v.minute<0)return;
        minute=v.minute;
        direct=v.target>=0?v.target:std::clamp(v.local,0,3);
        seed=salt;
        initialized=true;
    }
    void openPlan(const View& v){
        row=3;flow=true;section=0;profileIndex=-1;
        if(v.plan.count)own=v.plan;
        draft=own;
    }
    int startRow()const{return draft.count+(draft.count<8?1:0);}
    bool onTime()const{return section>=0&&section<draft.count;}
    void move(int delta){
        if(flow){section=wrap(section+1+delta,startRow()+2)-1;return;}
        row=wrap(row+delta,5);
    }
    void change(int delta,bool fine){
        switch(row){
        case 0:minute=wrap(minute+delta*(fine?1:15),1440);break;
        case 1:preset=wrap(preset+delta,8);break;
        case 2:direct=wrap(direct+delta,4);break;
        case 3:if(!flow)row=4;break;
        case 4:row=3;break;
        }
    }
    void edited(){profileIndex=-1;own=draft;}
    void shuffle(const View& v){
        if(profileIndex<0||!v.canWeather)return;
        seed+=0x9e3779b9u;
        draft.count=8;
        for(int i=0;i<8;++i)draft.times[i]=i*180;
        draft.weather=sample(v.weights[order[profileIndex]],seed);
    }
    void adjust(const View& v,int delta,bool fine){
        if(!flow){change(delta,fine);return;}
        if(section==-1&&v.canWeather){
            profileIndex=wrap(profileIndex+1+delta,15)-1;
            if(profileIndex<0)draft=own;
            else shuffle(v);
        }else if(onTime()){
            draft.times[section]=wrap(draft.times[section]+delta*(fine?1:15),1440);
            edited();
        }
    }
    void cycle(int delta){
        if(!flow||!onTime())return;
        auto& value=draft.weather[section];
        value=static_cast<unsigned char>(wrap(value+delta,4));edited();
    }
    void add(){
        if(!flow||draft.count>=8)return;
        int t=wrap(draft.times[draft.count-1]+120,1440);
        while(std::find(draft.times.begin(),draft.times.begin()+draft.count,t)!=draft.times.begin()+draft.count)
            t=wrap(t+15,1440);
        section=draft.count++;
        draft.times[section]=t;draft.weather[section]=0;
        edited();
    }
    void remove(){
        if(!flow||!onTime()||draft.count<=1)return;
        for(int i=section+1;i<draft.count;i++){
            draft.times[i-1]=draft.times[i];draft.weather[i-1]=draft.weather[i];
        }
        --draft.count;section=std::min(section,draft.count-1);edited();
    }
    Request request(const View& v,uint64_t now)const{
        Request q{};
        if(v.fault||!initialized||v.minute<0||now-v.stamp>450||(row==3&&!flow))return q;
        q.epoch=v.epoch;q.stamp=now;q.region=v.region;q.seen=v.slots;q.originalProfile=v.profile;
        if(row<=1){
            q.action=Action::time;
            q.minute=row==0?minute:presetHour[preset]*60;
        }else if(v.canWeather){
            q.action=row==2?Action::direct:row==3?Action::plan:Action::restore;
            if(row==4&&!v.canRestore)return {};
            if(row==2)q.slots.fill(static_cast<unsigned char>(direct));
            if(row==3){
                if(!draft.valid())return {};
                q.plan=draft;q.plan.sort();
            }
        }
        return q;
    }
};
// A successful schedule write is not a measurement of the weather at Sam.
struct Transition {
    uint64_t since{},matching{};
    int region{},profile{},target=-1;
    bool fast{};
    void begin(const View& v,bool quick){
        *this={v.stamp,0,v.region,v.profile,v.slots[0],quick};
    }
    void observe(View& v){
        if(target<0)return;
        if(region!=v.region||profile!=v.profile||target!=v.slots[0]||!v.canWeather||
           v.stamp-since>90000){*this={};return;}
        v.target=target;v.accelerated=fast;v.elapsed=v.stamp-since;
        if(v.local!=target)matching=0;
        else if(!matching)matching=v.stamp;
        v.reached=matching&&v.stamp-matching>=300;
    }
};
// The DS2 update shifts its 32 slots by floor(elapsed / step). Retain only
// the overlapping prefix we actually changed. A script always has priority.
struct Undo {
    int count=0,profile=-1;
    float start{},step{};
    Slots original{},written{};
    bool sync(float next,float interval,int kind,const Slots& current){
        if(!count||kind!=profile||interval!=step||next<start||!(step>0))return clear();
        const float shift=(next-start)/step;
        if(!(shift>=0&&shift<float(count))||(next>start&&shift<1))return clear();
        const int skip=static_cast<int>(shift);
        count-=skip;
        for(int i=0;i<count;i++){
            if(current[i]!=written[skip+i])return clear();
            original[i]=original[skip+i];written[i]=current[i];
        }
        start=next;
        return true;
    }
    bool clear(){count=0;return false;}
    void remember(float next,float interval,int kind,const Slots& before,const Slots& after){
        for(int i=count;i<8;i++)original[i]=before[i];
        written=after;count=8;profile=kind;start=next;step=interval;
    }
    Slots restore(const Slots& current)const{
        Slots out=current;
        std::copy_n(original.begin(),count,out.begin());
        return out;
    }
};
constexpr uint64_t bit(unsigned n){return 1ull<<(n%64);}
constexpr bool blocked(uint64_t low,uint64_t high){
    constexpr uint64_t busy=((1ull<<29)-1)|bit(30)|bit(31)|bit(32)|bit(34)|bit(36)|
        bit(38)|bit(39)|bit(40)|bit(41)|bit(42)|bit(45)|bit(48)|bit(49)|bit(50)|bit(51)|
        bit(54)|bit(55)|bit(56)|bit(57)|bit(58)|bit(61);
    constexpr uint64_t pause=bit(64)|bit(67)|bit(69)|bit(70)|bit(71)|bit(72)|
        bit(73)|bit(74)|bit(77)|bit(80)|bit(81)|bit(83)|bit(84);
    return (low&busy)||(high&pause);
}
}
