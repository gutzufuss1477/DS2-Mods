#pragma once
#include "model.h"
#include <Xinput.h>

namespace sky {
constexpr int width=452,height=568;
enum class Device { keyboard,mouse,pad };
enum class Command { none, previous, next, apply, openFlow, back, shuffle, close, cycle, add, erase };
struct Hit {
    int row=-1,weather=-1;
    Command command=Command::none;
    int section=-2;
    bool operator==(const Hit&)const=default;
    void select(Menu& m)const{
        if(row>=0)m.row=row;
        if(weather>=0)m.direct=weather;
        if(m.flow&&section!=-2)m.section=section==-3?m.startRow():section;
    }
};
inline Hit locate(bool flow,int x,int y){
    using C=Command;
    if(x<16||x>=436)return {};
    if(y>=8&&y<50&&x>=322)return {-1,-1,C::close};
    if(flow){
        if(y>=86&&y<124){
            if(x>=310)return {3,-1,C::shuffle,-1};
            if(x<59)return {3,-1,C::previous,-1};
            if(x>=262)return {3,-1,C::next,-1};
            return {3,-1,C::none,-1};
        }
        if(y>=151&&y<415){
            const int n=(y-151)/33;
            if(x<60)return {3,-1,C::previous,n};
            if(x<137)return {3,-1,C::none,n};
            if(x<182)return {3,-1,C::next,n};
            if(x<391)return {3,-1,C::cycle,n};
            return {3,-1,C::erase,n};
        }
        if(y>=424&&y<466)return x<177?Hit{3,-1,C::back}:Hit{3,-1,C::apply,-3};
        return {};
    }
    for(int row=0;row<2;row++){
        int top=196+50*row;
        if(y>=top&&y<top+44){
            if(x>=119&&x<161)return {row,-1,C::previous};
            if(x>=326&&x<368)return {row,-1,C::next};
            if(x>=374)return {row,-1,C::apply};
            return {row,-1,C::none};
        }
    }
    if(y>=333&&y<407&&(x-16)%106<102)return {2,(x-16)/106,C::apply};
    if(y>=419&&y<464)return x<224?Hit{3,-1,C::openFlow}:Hit{4,-1,C::apply};
    return {};
}
struct MouseFrame {
    int x=width/2,y=height/2,wheel=0;
    bool moved=false,click=false,back=false;
};
struct Pointer {
    float px=width*.5f,py=height*.5f;
    int remainder=0;
    bool pressing=false;
    Hit origin{};
    MouseFrame event{};
    void feed(const RAWMOUSE& m,float speed,bool flow){
        if(m.usFlags&MOUSE_MOVE_ABSOLUTE){
            px=m.lLastX*(width-1)/65535.f;py=m.lLastY*(height-1)/65535.f;
        }else{
            px+=m.lLastX*speed;py+=m.lLastY*speed;
        }
        px=std::clamp(px,0.f,float(width-1));py=std::clamp(py,0.f,float(height-1));
        int x=int(px),y=int(py);
        if(event.click||event.back)return;
        event.moved|=event.x!=x||event.y!=y;
        event.x=x;event.y=y;
        const auto flags=m.usButtonFlags;
        if(flags&RI_MOUSE_WHEEL){
            remainder+=static_cast<SHORT>(m.usButtonData);
            event.wheel+=remainder/WHEEL_DELTA;remainder%=WHEEL_DELTA;
        }
        if(flags&RI_MOUSE_LEFT_BUTTON_DOWN){pressing=true;origin=locate(flow,x,y);}
        if(flags&RI_MOUSE_LEFT_BUTTON_UP){
            event.click=pressing&&origin==locate(flow,x,y);pressing=false;
        }
        if(flags&RI_MOUSE_RIGHT_BUTTON_UP)event.back=true;
    }
    MouseFrame drain(){
        const MouseFrame out=event;
        event={out.x,out.y};return out;
    }
};
struct Press {
    bool held=false;
    uint64_t again=0;
    bool edge(bool isDown,uint64_t now,bool repeat=false){
        bool was=held;held=isDown;
        if(!held)return false;
        if(!was){again=now+360;return true;}
        if(!repeat||now<again)return false;
        again=now+100;return true;
    }
};
struct PadEvent {
    int dx=0,dy=0;
    bool toggle=false,accept=false,back=false,shuffle=false,fine=false;
    bool any()const{return dx||dy||toggle||accept||back||shuffle;}
};
struct PadKeys {
    bool armed=false,comboReady=false,closing=false;
    uint64_t comboStart{};
    Press left,right,up,down,a,b,x;
    static constexpr WORD chord=XINPUT_GAMEPAD_LEFT_THUMB|XINPUT_GAMEPAD_RIGHT_THUMB;
    PadEvent sample(const XINPUT_GAMEPAD& p,uint64_t now,bool visible){
        PadEvent out{};
        auto buttons=p.wButtons;
        const int dx=int(!!(buttons&XINPUT_GAMEPAD_DPAD_RIGHT)||p.sThumbLX>17000)-
                     int(!!(buttons&XINPUT_GAMEPAD_DPAD_LEFT)||p.sThumbLX<-17000);
        const int dy=int(!!(buttons&XINPUT_GAMEPAD_DPAD_DOWN)||p.sThumbLY<-17000)-
                     int(!!(buttons&XINPUT_GAMEPAD_DPAD_UP)||p.sThumbLY>17000);
        if(closing){
            if(!(buttons&chord)){
                closing=false;comboStart=0;comboReady=true;out.toggle=visible;
            }
            return out;
        }
        if(!(buttons&chord))comboReady=true;
        if((buttons&chord)==chord){
            if(comboReady){
                if(!comboStart)comboStart=now;
                if(now-comboStart>=500){
                    // Return control to DS2 only once both sticks are up.
                    out.toggle=!visible;closing=visible;comboReady=false;armed=false;
                }
            }
            return out;
        }
        comboStart=0;
        if(!visible){armed=false;return out;}
        if(!armed){
            if(!buttons&&!dx&&!dy){*this={};armed=true;comboReady=true;}
            return out;
        }
        out.fine=(buttons&XINPUT_GAMEPAD_LEFT_SHOULDER)!=0;
        out.dx=int(right.edge(dx>0,now,true))-int(left.edge(dx<0,now,true));
        out.dy=int(down.edge(dy>0,now,true))-int(up.edge(dy<0,now,true));
        out.accept=a.edge((buttons&XINPUT_GAMEPAD_A)!=0,now);
        // Release B before giving control back to DS2.
        out.back=b.held&&!(buttons&XINPUT_GAMEPAD_B);
        b.held=(buttons&XINPUT_GAMEPAD_B)!=0;
        out.shuffle=x.edge((buttons&XINPUT_GAMEPAD_X)!=0,now);
        if(out.dy)out.dx=0;
        return out;
    }
};
enum class Focus { closed, visible, away };
struct Visibility {
    Focus mode=Focus::closed;
    Focus next(bool hostActive,bool toggle){
        if(!hostActive){if(mode!=Focus::closed)mode=Focus::away;}
        else if(mode==Focus::away)mode=Focus::visible;
        else if(toggle)mode=mode==Focus::visible?Focus::closed:Focus::visible;
        return mode;
    }
};
}
