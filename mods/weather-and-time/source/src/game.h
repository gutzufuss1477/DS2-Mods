#pragma once
#include "model.h"
#include <cstring>

namespace sky {
using Byte=unsigned char;
namespace rva {
constexpr size_t slot=0x318a4a8,frame=0x6fd510,state=0x623e4c0,players=0x623df40,
    module=0x623e338,weather=0x623fa10,region=0x1f09800,set=0x1f09a20,
    hour=0x74f2b0,setHour=0x74f240,local=0x1ef6760;
}
template<typename T>T read(const Byte* p,size_t at){
    T v;
    memcpy(&v,p+at,sizeof v);
    return v;
}
inline Byte* ptr(const Byte* p,size_t at){return read<Byte*>(p,at);}
inline bool liveImage(Byte* base){
    // Stock frame slot plus independent checks of the call sites and callees.
    constexpr std::pair<size_t,uint64_t> checks[]={
        {rva::hour,0x4805aef081058b48},{rva::setHour,0xed0d8b4858ec8348},
        {0x6eae90,0x02d77494055ef2c5},{rva::frame,0x83485708245c8948},
        {rva::region,0xccccccffff250be9},{0x1efbd10,0xf5058b4c48ec8348},
        {0x1efbf40,0x8910f8c508ec8348},{rva::set,0xccccccffff219be9},
        {0x1efbbc0,0x35058b4868ec8348},{0x1ef6800,0x4c56411824748948},
        {rva::local,0x8b4830ec83485340},{0x1ef3240,0x5508488948c48b48},
        {0x1ef38c1,0xbf000008ec8e8d49},{0x1ef41b6,0x0008ec378cb60f42},
        {0x1ef412c,0x00006b4586b60f41},{0x1ef4180,0xfac520c44a71c3c4},
        {0x1ef44b7,0x0000006b4586c641},{0x1ef5bd7,0x7500006b45bb3844},
        {0x1ef5be9,0x44000002f0af8844},{0x1f099d0,0x4804336039058b48}
    };
    for(auto [offset,value]:checks)if(read<uint64_t>(base,offset)!=value)return false;
    return ptr(base,rva::slot)==base+rva::frame && ptr(base,rva::slot-8)==base+0x174fb0
        && ptr(base,rva::slot+8)==base+0x6fd570;
}
struct Api {
    using Direct=void(*)(uint8_t,int,int,int,int,int,int,int,int);
    float (*hour)();
    void (*setHour)(float);
    uint16_t (*region)();
    uint8_t (*local)(void*,const double*,float);
    Direct direct;
    static Api bind(Byte* b){
        return {reinterpret_cast<decltype(hour)>(b+rva::hour),
            reinterpret_cast<decltype(setHour)>(b+rva::setHour),
            reinterpret_cast<decltype(region)>(b+rva::region),
            reinterpret_cast<decltype(local)>(b+rva::local),
            reinterpret_cast<Direct>(b+rva::set)};
    }
};
struct Engine {
    Byte* base{};
    Api api{};
    Byte *lastClock{},*lastManager{},*lastMap{},*lastPlayer{};
    int lastBank=-1;
    float lastNow=-1;
    uint64_t epoch=1;
    std::array<Undo,64> history{};
    // Session-only, one independent timetable per visited region.
    struct Running {
        DayPlan day{};
        int profile=-1,index=-1;
        float start{};
    };
    std::array<Running,64> plans{};
    uint64_t planned{};
    bool wantsUpdate(bool open,bool tracking,HWND host,HWND foreground)const{
        return host&&host==foreground&&(open||tracking||planned);
    }
    void stop(int region){
        planned&=~bit(region);
        plans[region]={};
    }
    Transition transition{};
    bool quick=true;
    bool requestFast(Byte* manager,const View& v)const{
        if(!quick||v.local==v.slots[0]||v.special)return false;
        auto flags=reinterpret_cast<volatile SHORT*>(manager+0x6b44);
        return InterlockedCompareExchange16(flags,0x0101,0)==0;
    }
    void blend(Byte* manager,View& v){
        // DS2 handles both one-shot flags. 6B45 accelerates the grid blend,
        // then 6B44 refreshes the visible weather on the following update.
        // Do not run ResetForecastTime, advance time or replace a pending request.
        transition.begin(v,requestFast(manager,v));
        transition.observe(v);
        v.reached=false;
    }
    bool active=false;
    void invalidate(){
        if(active){
            ++epoch;active=false;transition={};planned=0;plans={};
            for(auto& u:history)u.clear();
        }
    }
    Byte* object(size_t addr,size_t table) const{
        auto p=ptr(base,addr);
        return p && ptr(p,0)==base+table?p:nullptr;
    }
    Byte* player()const{
        auto mgr=object(rva::players,0x318a938);
        if(!mgr)return nullptr;
        auto array=ptr(mgr,0x40);
        int count=read<int>(mgr,0x38);
        if(count<=0||count>16||!array)return nullptr;
        for(int i=0;i<count;++i){
            auto p=ptr(array,8*i);
            if(!p)return nullptr; // DS2's own lookup assumes every visited entry is live.
            if(read<int>(p,0x70))continue;
            const auto pos=read<std::array<double,3>>(p,0x650);
            for(auto v:pos)if(!std::isfinite(v)||std::abs(v)>1e7)return nullptr;
            return p;
        }
        return nullptr;
    }
    bool weights(View& v)const{
        // Resolve the alternate table only for the extra difficulty tier,
        // following the game's selector at 1cbd750 and 1ef3692.
        auto level=ptr(base,0x623f958);
        bool extra=false;
        if(level && level[8])extra=level[9]>=5;
        else if(auto settings=ptr(base,0x6281f68)){
            if(auto config=ptr(settings,0xa0))extra=config[1]==4||(config[1]==3&&config[0x48]);
        }
        for(int i=0;i<14;++i){
            v.weights[i]=read<Weights>(base,(extra&&i<3?0x33a6640:0x33a6760)+16*i);
            if(!valid(v.weights[i]))return false;
        }
        return true;
    }
    bool write(Byte* manager,Byte* record,View& v,const Slots& desired,bool restore){
        auto& undo=history[v.region];
        if(!valid(desired))return false;
        if(desired!=v.slots){
            const float end=read<float>(record,8);
            api.direct(static_cast<uint8_t>(v.region),desired[0],desired[1],desired[2],desired[3],
                       desired[4],desired[5],desired[6],desired[7]);
            if(read<Slots>(record,12)!=desired||read<float>(record,8)!=end)return false;
            if(!restore)undo.remember(read<float>(record,4),v.period,v.profile,v.slots,desired);
            v.slots=desired;
        }
        if(restore)undo.clear();
        v.canRestore=undo.count>0||v.plan.count>0;
        blend(manager,v);
        return true;
    }
    // Called after the normal game update, never from the window thread.
    Result tick(unsigned mode,const Request& q,View& v,uint64_t now){
        v={};v.stamp=now;
        v.gate=Gate::state;
        const auto idle=q.action==Action::none?Result::none:Result::unavailable;
        auto state=object(rva::state,0x31f97a8);
        if(!state){invalidate();return idle;}
        const auto low=read<uint64_t>(state,0x160)|read<uint64_t>(state,0x170);
        const auto high=read<uint64_t>(state,0x168)|read<uint64_t>(state,0x178);
        if(!mode||(low&(bit(13)|bit(24)|bit(31)|bit(40)|bit(41)))||(high&bit(67)))invalidate();
        v.gate=Gate::busy;
        if(mode!=2||blocked(low,high))return idle;
        v.gate=Gate::player;
        auto game=object(rva::module,0x318a6e0);
        auto sam=player();
        auto clock=game?ptr(game,0x58):nullptr;
        if(!sam||!clock){invalidate();return idle;}
        auto manager=object(rva::weather,0x33a64d8);
        auto map=manager?ptr(manager,0x7250):nullptr;
        const int bank=manager?read<int>(manager,0x68c0):-1;
        const auto t=manager?read<float>(manager,0x68c8):0.f;
        if(lastClock!=clock||lastManager!=manager||lastMap!=map||lastBank!=bank||
            lastPlayer!=sam||t<lastNow)invalidate();
        lastClock=clock;lastManager=manager;lastMap=map;lastBank=bank;lastNow=t;lastPlayer=sam;
        active=true;v.epoch=epoch;
        v.gate=Gate::clock;
        const float h=api.hour();
        if(!(h>=0&&h<24))return idle;
        v.minute=static_cast<int>(h*60.f+.001f)%1440;
        const bool pending=q.action!=Action::none;
        if(pending&&(q.epoch!=epoch||now-q.stamp>350))return Result::expired;
        if(q.action==Action::time){
            if(q.minute<0||q.minute>=1440)return Result::unavailable;
            const auto day=read<int>(clock,0x28);
            // One second of headroom avoids the game's integer minute truncation.
            api.setHour((q.minute*60+1)/3600.f);
            const float after=api.hour();
            if(!(after>=0&&after<24)||read<int>(clock,0x28)!=day||
                static_cast<int>(after*60)!=q.minute)return Result::error;
            v.minute=q.minute;
        }
        const auto timeResult=q.action==Action::time?Result::clock:idle;
        v.gate=Gate::manager;
        if(!manager||!map||bank<0||bank>3||!std::isfinite(t)||t<0||
            !ptr(manager,0x6b10)||read<int>(manager,0x48)<=0||read<int>(manager,0x4c)<=0)
            return timeResult;
        v.gate=Gate::map;
        if(read<int>(map,0x20)<=0||read<int>(map,0x24)<=0||
            !(read<int>(map,0x48)?ptr(map,0x50):ptr(map,0x80)))return timeResult;
        auto pos=read<std::array<double,3>>(sam,0x650);
        const auto local=api.local(nullptr,pos.data(),0.f);
        v.local=local<4?int(local):-1;
        v.special=(manager[0x6b52]?1u:0u)|(manager[0x6b54]?2u:0u)|
            (manager[0x6b56]?4u:0u)|(manager[0x6b55]?8u:0u);
        v.gate=Gate::region;
        const int region=api.region();
        if(region<1||region>63||!(read<uint64_t>(manager,0x58)&bit(region)))return timeResult;
        v.region=region;v.gate=Gate::data;
        Byte* record=manager+0x8c0+(64*bank+region)*0x60;
        v.profile=read<int>(record,0);
        v.slots=read<Slots>(record,12);
        const float start=read<float>(record,4),end=read<float>(record,8);
        const float step=read<float>(manager,0x68d4);
        // Never cause the direct setter to extend a partial/quest forecast.
        if(v.profile<0||v.profile>=14||!valid(v.slots)||!(step>0&&step<86400)||
            !std::isfinite(start)||!std::isfinite(end)||start>t||t-start>=step||
            end<t+7*step||!weights(v))return timeResult;
        v.canWeather=(v.special&14u)==0;
        v.period=step;
        const float next=read<float>(manager,0x68d0)-t;
        v.remaining=next>0&&next<=step?next:step-(t-start);
        v.gate=v.canWeather?Gate::ready:Gate::event;
        auto& undo=history[region];
        auto& run=plans[region];
        const bool saved=undo.sync(start,step,v.profile,v.slots);
        if(run.day.count){
            // Never fight a quest or another mod that replaced our forecast.
            if(run.index<0||v.profile!=run.profile||start<run.start||
               (start==run.start&&v.slots[0]!=run.day.weather[run.index]))stop(region);
        }
        v.plan=run.day;
        v.canRestore=saved||v.plan.count;
        transition.observe(v);
        if(!v.canWeather)return timeResult;
        if(pending&&q.action!=Action::time){
            if(q.region!=region||v.slots!=q.seen||v.profile!=q.originalProfile)return Result::changed;
            if(q.action==Action::direct||q.action==Action::restore){
                const bool restore=q.action==Action::restore;
                if(restore&&!v.canRestore)return Result::changed;
                const Slots desired=restore?undo.restore(v.slots):q.slots;
                if(!valid(desired))return Result::unavailable;
                stop(region);v.plan={};
                if(!write(manager,record,v,desired,restore))return Result::error;
                return restore?Result::restored:Result::forecast;
            }
            if(q.action!=Action::plan||!q.plan.valid())return Result::unavailable;
            run={q.plan,v.profile,-1,start};
            planned|=bit(region);v.plan=run.day;
        }
        if(!run.day.count)return timeResult;

        // Resolve the destination minute once, including immediately after
        // setHour. Never play through skipped entries or advance DS2's timer.
        const int index=run.day.indexAt(v.minute);
        const auto target=run.day.weather[index];
        if(run.index!=index||run.start!=start){
            // Keep the current and following native slot aligned across a
            // normal weather tick. Leave all later regional slots unchanged.
            Slots desired=v.slots;
            desired[0]=desired[1]=target;
            if(desired!=v.slots||index!=run.index){
                if(!write(manager,record,v,desired,false)){stop(region);return Result::error;}
            }
            run.index=index;run.start=start;
        }else if(v.target==target&&!v.accelerated&&!v.reached&&v.elapsed<=1500){
            // A second clock jump can land while the previous fast blend
            // is still busy. Claim the pair once when DS2 releases it.
            if(requestFast(manager,v))transition.fast=v.accelerated=true;
        }
        return q.action==Action::plan?Result::started:timeResult;
    }
};
}
