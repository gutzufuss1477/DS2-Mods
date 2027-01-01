#include "panel.h"
namespace sky {
using namespace Gdiplus;
namespace {
using C=ARGB;
constexpr C white=0xffedf8ff,soft=0xffa4bed0,cyan=0xff7be6ed,amber=0xffffce84,muted=0xff7291a3;
struct Draw {
    Graphics& g;
    FontFamily family{L"Segoe UI"};
    void box(float x,float y,float w,float h,C c){
        SolidBrush b(c);g.FillRectangle(&b,x,y,w,h);
    }
    void line(float x,float y,float u,float v,C c,float weight=1){
        Pen p(c,weight);p.SetStartCap(LineCapRound);p.SetEndCap(LineCapRound);g.DrawLine(&p,x,y,u,v);
    }
    void circle(float x,float y,float r,C c){
        SolidBrush b(c);g.FillEllipse(&b,x-r,y-r,r*2,r*2);
    }
    void text(const wchar_t* s,float x,float y,float w,float size,C c,bool bold=false,int align=0){
        Font font(&family,size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
        StringFormat format(StringFormat::GenericTypographic());
        format.SetAlignment(static_cast<StringAlignment>(align));
        format.SetLineAlignment(StringAlignmentCenter);
        format.SetFormatFlags(StringFormatFlagsNoWrap);
        SolidBrush b(c);g.DrawString(s,-1,&font,RectF(x,y-size,w,size*2),&format,&b);
    }
    void arrow(float x,float y,int n,C c){
        const float dx=4.4f*n;
        line(x-dx,y-4,x,y,c,1.7f);line(x-dx,y+4,x,y,c,1.7f);
    }
    void skyIcon(int type,float x,float y,float s,C c){
        if(type==0){
            circle(x,y,4.7f*s,amber);
            for(int i=0;i<8;i++){
                const float a=.78539816f*i,dx=std::cos(a)*s,dy=std::sin(a)*s;
                line(x+dx*7,y+dy*7,x+dx*9,y+dy*9,amber,1.6f*s);
            }
            return;
        }
        y-=type>=2?3*s:0;
        circle(x-s,y-1*s,5*s,c);circle(x-5.4f*s,y+s,3.2f*s,c);
        circle(x+4.4f*s,y+.5f*s,3.7f*s,c);box(x-5*s,y,10*s,4.15f*s,c);
        if(type==2){
            for(int i=-1;i<=1;i++)line(x+(i*5+1)*s,y+6.8f*s,x+(i*5-.5f)*s,y+10*s,cyan,1.6f*s);
        }else if(type==3){
            PointF flash[]={{x,y+5.5f*s},{x+4*s,y+5.5f*s},{x+s,y+8.7f*s},{x+3.5f*s,y+8.7f*s},
                            {x-3*s,y+14*s},{x-1*s,y+10*s},{x-4*s,y+10*s}};
            SolidBrush b(amber);g.FillPolygon(&b,flash,7);
        }
    }
    void landscape(int minute){
        const bool night=minute<330||minute>=1230;
        const bool dusk=!night&&(minute<475||minute>1050);
        RectF bounds(16,58,420,109);
        LinearGradientBrush b(bounds,Color(night?0xff11283e:dusk?0xff183650:0xff10445d),
            Color(night?0xff345e75:dusk?0xffe09765:0xff5ab4c7),LinearGradientModeVertical);
        b.SetWrapMode(WrapModeTileFlipXY);
        g.FillRectangle(&b,bounds);
        if(night){
            for(int i=1;i<=32;i++)circle(18.f+(i*137)%415,59.f+(i*115)%65,i%3==0?.9f:.5f,0x88c6e5f4);
        }
        const float progress=night?wrap(minute-1230,1440)/540.f:(minute-330)/900.f;
        const float sx=158+progress*118,sy=126-43*std::sin(progress*3.14159f);
        circle(sx,sy,24,0x12ffebae);circle(sx,sy,17,0x24ffedba);
        circle(sx,sy,11,night?0xffdfedf9:0xffffdfa3);
        if(night)circle(sx+4,sy-4,9,0xff21405b);
        for(int j=0;j<3;j++){
            PointF points[57]{};
            for(int i=0;i<=54;++i){
                float x=i*420.f/54;
                float peak=std::abs(std::sin(x*.024f+j*2.38f))*(21-j*4);
                points[i]=PointF(16+x,131.f+j*13-peak-float(((i*31+j*7)^(i*14))%8));
            }
            points[55]=PointF(436,167);points[56]=PointF(16,167);
            SolidBrush layer(j==0?0xff366377:j==1?0xff1c4156:0xff102a3c);
            g.FillPolygon(&layer,points,57);
        }
        RectF a(16,58,181,109),r(266,58,170,109);
        LinearGradientBrush side(a,Color(0xf20d2032),Color(0x000d2032),LinearGradientModeHorizontal);
        LinearGradientBrush right(r,Color(0x000a2030),Color(0xe20a2030),LinearGradientModeHorizontal);
        side.SetWrapMode(WrapModeTileFlipXY);right.SetWrapMode(WrapModeTileFlipXY);
        g.FillRectangle(&side,a);g.FillRectangle(&right,r);
    }

    void key(float x,float y,float w,float h,const wchar_t* title,bool selected,bool enabled=true){
        box(x,y,w,h,selected?0xff155467:0xff132b3c);
        if(selected)box(x,y+h-2,w,2,cyan);
        text(title,x,y+h/2-1,w,15,enabled?(selected?cyan:white):muted,true,1);
    }
    static void pointer(Graphics& g,float x,float y){
        const PointF points[]={{x,y},{x+1,y+20},{x+6,y+15},{x+10,y+23},{x+14,y+21},
                              {x+10,y+13},{x+17,y+13}};
        SolidBrush b(white);Pen edge(0xff04131e,1.8f);
        g.FillPolygon(&b,points,7);g.DrawPolygon(&edge,points,7);
    }
};
}
void Panel::paintPointer(Graphics& g,int w,int h)const{
    if(away||device!=Device::mouse)return;
    g.SetPageUnit(UnitPixel);
    g.ScaleTransform(w/float(width),h/float(height));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    Draw::pointer(g,float(x),float(y));
}
void Panel::paint(Graphics& g,int w,int h,bool withPointer)const{
    g.SetPageUnit(UnitPixel);
    g.ScaleTransform(w/float(width),h/float(height));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.Clear(Color(0xff0a1824));
    Draw d{g};
    const auto& ui=captions(language);
    const auto& v=live;
    const auto& m=menu;
    const bool ready=v.minute>=0&&!v.fault;
    const bool pad=device==Device::pad;
    const bool mouse=device==Device::mouse&&!away;
    const auto hoverTarget=hover();
    const auto hovered=hoverTarget.command;
    auto focus=[&](int row){return (mouse?hoverTarget.row:m.row)==row;};
    wchar_t str[128]{};
    d.box(0,0,width,2,cyan);
    d.skyIcon(2,30,29,1.16f,cyan);
    d.text(m.flow?ui.planner:ui.title,52,28,244,21,white,true);
    const auto hotkey=ui.displayKey(key);
    swprintf_s(str,wcslen(hotkey)>3?L"%s   ×":ui.close,hotkey);
    if(away)d.text(ui.inactive,322,28,114,14,amber,true,1);
    else d.key(322,10,114,37,str,hovered==Command::close);
    if(!m.flow){
    d.landscape(ready?v.minute:90);
    d.text(ui.localTime,31,83,143,11,cyan,true);
    if(ready)swprintf_s(str,L"%02d:%02d",v.minute/60,v.minute%60);
    else wcscpy_s(str,L"--:--");
    d.text(str,29,119,151,39,white,true);
    if(v.region>0)swprintf_s(str,ui.region,v.region);
    else wcscpy_s(str,ui.location);
    d.text(str,221,83,198,11,cyan,true,2);
    const wchar_t* condition=v.special&4?ui.btRain:v.special&2?ui.sandstorm:v.special&8?ui.watcher:
        v.special&1?ui.aurora:v.local>=0?ui.names[v.local]:ui.noSignal;
    d.text(condition,250,118,169,20,white,true,2);
        d.text(ui.timeOfDay,19,182,130,12,cyan,true);
        d.text(pad?ui.padMinutes:ui.keyMinutes,130,182,302,13,soft,false,2);
        for(int row=0;row<2;row++){
            const float top=196.f+50*row;
            const bool select=focus(row);
            d.box(16,top,352,44,select?0xff143e51:0xff112638);
            d.text(row?ui.preset:ui.time,27,top+21,100,14,select?cyan:soft,true);
            if(row)swprintf_s(str,L"%s  %02d:00",ui.presetName[m.preset],presetHour[m.preset]);
            else swprintf_s(str,L"%02d:%02d",m.minute/60,m.minute%60);
            d.text(str,158,top+21,169,row?15.f:19.f,ready?white:muted,true,1);
            if(select&&mouse&&hovered==Command::previous)d.box(119,top,42,44,0xff235969);
            if(select&&mouse&&hovered==Command::next)d.box(326,top,42,44,0xff235969);
            d.arrow(137,top+22,-1,cyan);d.arrow(350,top+22,1,cyan);
            d.key(374,top,62,44,ui.set,select&&(!mouse||hovered==Command::apply),ready);
        }
        d.text(ui.chooseWeather,19,314,170,12,cyan,true);
        d.text(v.plan.count?ui.endsPlan:mouse?ui.clickWeather:pad?ui.padWeather:ui.keyWeather,183,314,249,13,v.plan.count?amber:soft,false,2);
        for(int i=0;i<4;i++){
            const float xx=16.f+106*i;
            const bool select=focus(2)&&m.direct==i;
            d.box(xx,333,102,74,select?0xff155467:0xff132b3c);
            if(select)d.box(xx,404,102,3,cyan);
            d.skyIcon(i,xx+51,355,1.35f,white);
            d.text(ui.names[i],xx,385,102,15,!v.canWeather?muted:select?cyan:white,true,1);
        }
        d.key(16,419,208,45,v.plan.count?ui.editPlan:ui.planWeather,focus(3),v.canWeather);
        d.key(230,419,206,45,v.plan.count?ui.stopPlan:ui.resetWeather,focus(4),v.canWeather&&v.canRestore);
    }else{
        const auto& plan=m.draft;
        const bool validPlan=plan.valid();
        const bool canStart=validPlan&&v.canWeather;
        const int point=validPlan&&ready?plan.indexAt(v.minute):-1;
        const auto selected=[&](int i){return mouse?hoverTarget.section==i:m.section==i;};
        d.box(16,55,420,24,0xff112638);
        d.text(ui.daily,25,67,167,11,cyan,true);
        if(ready)swprintf_s(str,ui.regionTime,v.region,v.minute/60,v.minute%60);
        else wcscpy_s(str,ui.noTime);
        d.text(str,195,66,232,13,white,true,2);
        d.box(16,86,288,38,selected(-1)?0xff155467:0xff132b3c);
        d.arrow(38,105,-1,selected(-1)&&hovered==Command::previous?white:cyan);
        d.arrow(281,105,1,selected(-1)&&hovered==Command::next?white:cyan);
        d.text(m.profileIndex<0?ui.customPlan:ui.labels[order[m.profileIndex]],57,104,206,14,white,true,1);
        d.key(310,86,126,38,ui.shuffle,hovered==Command::shuffle,m.profileIndex>=0&&v.canWeather);
        d.text(ui.startTime,21,137,150,11,cyan,true);
        d.text(ui.weather,200,137,145,11,cyan,true);
        swprintf_s(str,L"%d / 8",plan.count);
        d.text(str,379,137,49,11,soft,true,2);
        for(int i=0;i<plan.count;++i){
            const float y0=151.f+i*33;
            const bool pick=selected(i);
            const int t=plan.times[i],kind=plan.weather[i];
            const C tone=pick?0xff155467:0xff132b3c;
            d.box(16,y0,166,30,tone);
            d.box(186,y0,203,30,pick&&hovered==Command::cycle?0xff246374:tone);
            if(i==point)d.box(16,y0,3,30,amber);
            d.arrow(39,y0+15,-1,pick&&hovered==Command::previous?white:cyan);
            d.arrow(158,y0+15,1,pick&&hovered==Command::next?white:cyan);
            swprintf_s(str,L"%02d:%02d",t/60,t%60);
            d.text(str,53,y0+14,92,17,pick?cyan:white,true,1);
            d.skyIcon(kind,213,y0+14,.96f,white);
            d.text(ui.names[kind],240,y0+14,140,14,white,true);
            if(plan.count>1)d.key(393,y0,43,30,L"×",pick&&hovered==Command::erase);
        }
        if(plan.count<8)d.key(16,151.f+33*plan.count,420,30,ui.add,selected(plan.count));
        if(plan.count<=4&&validPlan){
            const float top=160.f+33*plan.count+33;
            d.box(16,top,420,411-top,0xff102334);
            d.text(ui.timeline,29,top+16,158,11,cyan,true);
            if(point>=0){
                swprintf_s(str,ui.plannedNow,ui.names[plan.weather[point]]);
                d.text(str,166,top+16,255,13,white,true,2);
            }
            constexpr C band[]={0xff895428,0xff41546a,0xff15526f,0xff483c66};
            const float bar=top+34;
            int from=0;
            while(from<1440){
                const auto kind=plan.weather[plan.indexAt(from)];
                const int n=plan.nextAfter(from);
                const int to=n>=0&&plan.times[n]>from?plan.times[n]:1440;
                const float x0=32.f+from*(388.f/1440),span=(to-from)*(388.f/1440);
                d.box(x0,bar,span,380-bar,band[kind]);
                if(span>24)d.skyIcon(kind,x0+span/2,(bar+380)*.5f,plan.count==4?.74f:1.f,white);
                from=to;
            }
            if(ready){
                const float marker=32+v.minute*(388.f/1440);
                d.line(marker,bar-3,marker,383,white,1.6f);
                d.circle(marker,bar-3,2.7f,white);
            }
            for(int i=0;i<5;++i){
                swprintf_s(str,L"%02d",i*6);
                d.text(str,17.f+97*i,395,30,12,soft,true,1);
            }
        }
        d.key(16,424,161,42,ui.back,hovered==Command::back);
        d.key(184,424,252,42,v.plan.count?ui.applyPlan:ui.startPlan,
            mouse?hovered==Command::apply:m.section==m.startRow(),canStart);
    }
    d.line(16,478,436,478,0xff244053);
    C color=soft;
    const wchar_t* note=nullptr;
    if(away){note=ui.suspended;color=amber;}
    else if(v.fault||result==Result::error){note=ui.fault;color=amber;}
    else if(!ready){note=ui.waiting;color=amber;}
    else if(pending){note=ui.pending;color=cyan;}
    else if(result==Result::expired||result==Result::changed){note=ui.changed;color=amber;}
    else if(m.flow&&!m.draft.valid()){note=ui.duplicate;color=amber;}
    else if(result==Result::unavailable){note=ui.unavailable;color=amber;}
    else if(!v.canWeather){note=v.plan.count?ui.planPaused:ui.blocked;color=amber;}
    else if(m.flow){
        if(m.onTime()&&!mouse)note=pad?ui.padDelete:ui.keyDelete;
        else if(m.section==-1)note=ui.templateHelp;
        else note=ui.repeatHelp;
    }else if(v.plan.count){
        const auto& plan=v.plan;
        int current=plan.indexAt(v.minute),next=plan.nextAfter(v.minute);
        const auto weather=ui.names[plan.weather[current]];
        if(focus(4))note=ui.stopHelp;
        else if(next<0){swprintf_s(str,ui.constant,weather);note=str;}
        else{
            const int t=plan.times[next];
            swprintf_s(str,ui.nextChange,weather,t/60,t%60,ui.names[plan.weather[next]]);
            note=str;
        }
        color=cyan;
    }else if(result==Result::clock){note=ui.clockSet;color=cyan;}
    else if(focus(3)){
        note=ui.planHelp;
    }else if(v.target>=0){
        const auto target=ui.names[v.target];
        if(v.reached&&result==Result::restored){
            swprintf_s(str,ui.restored,target);color=cyan;
        }else if(v.reached){
            swprintf_s(str,ui.confirmed,target);color=cyan;
        }else if(v.elapsed<10000){
            swprintf_s(str,ui.inProgress,target,v.elapsed/1000);color=amber;
        }else{
            swprintf_s(str,ui.unconfirmed,target);color=amber;
        }
        note=str;
    }
    else if(focus(4))note=v.canRestore?ui.restoreHelp:ui.nothingToRestore;
    else note=ui.mainHelp;
    d.text(note,10,500,432,14,color,false,1);
    d.text(away?ui.resume:
           m.flow&&mouse?ui.mouseEntry:
           m.flow&&m.onTime()?(pad?ui.padEntry:ui.keyEntry):
           m.flow&&m.section==-1&&m.profileIndex<0?ui.customHelp:
           m.flow&&m.section==-1?(pad?ui.padTemplate:ui.keyTemplate):
           m.flow?(pad?ui.padChoose:ui.keyChoose):
           pad?ui.padMain:
           mouse?ui.mouseMain:
           ui.keyMain,5,541,442,14,white,true,1);
    if(mouse&&withPointer)Draw::pointer(g,float(x),float(y));
}
}
