#pragma once
#include "controls.h"
#include "language.h"
#include <objidl.h>
#include <gdiplus.h>

namespace sky {
struct Panel {
    Language language=Language::english;
    Menu menu{};
    View live{};
    Result result{};
    bool pending{},away{};
    Device device=Device::keyboard;
    int x=width/2,y=height/2;
    Hit hover() const{
        if(away||device!=Device::mouse)return {};
        auto h=locate(menu.flow,x,y);
        if(menu.flow&&h.section>=0){
            if(h.section>menu.draft.count)return {};
            if(h.section==menu.draft.count)h.command=Command::add;
            if(h.command==Command::erase&&menu.draft.count==1)return {};
        }
        return h;
    }
    Command interact(const MouseFrame& event,bool fine){
        x=event.x;y=event.y;device=Device::mouse;
        auto h=hover();
        if(event.back)return Command::back;
        h.select(menu);
        if(event.wheel&&h.row>=0&&(h.row<2||menu.flow)){
            const int delta=std::clamp(event.wheel,-6,6);
            if(h.command==Command::cycle)menu.cycle(delta);
            else if(!menu.flow||h.section==-1||(menu.onTime()&&h.command!=Command::erase))
                menu.adjust(live,delta,fine);
            return Command::none;
        }
        return event.click?h.command:Command::none;
    }
    Command accept() const{
        if(menu.flow){
            if(menu.onTime())return Command::cycle;
            if(menu.section==-1)return menu.profileIndex>=0?Command::shuffle:Command::next;
            return menu.section==menu.startRow()?Command::apply:Command::add;
        }
        return menu.row==3?Command::openFlow:Command::apply;
    }
    wchar_t key[16]=L"F8";
    void paint(Gdiplus::Graphics& g,int w,int h,bool withPointer=true) const;
    void paintPointer(Gdiplus::Graphics& g,int w,int h) const;
};
}
