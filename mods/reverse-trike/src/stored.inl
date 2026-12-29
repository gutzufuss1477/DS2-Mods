// Stored vehicles use a different menu tree than the fabrication catalog.
namespace storedUI {
using Line=void(__fastcall*)(void*,int,void*);
using Panel=void(__fastcall*)(void*,Byte);
Line lineGame{};
Panel panelGame{};
unsigned model(const void* item) noexcept {
    if(!item||!active())return 0;
    __try {
        // Type 3 is a populated vehicle line. Header, placeholder and
        // empty rows also pass through the native row painter.
        if(field<Byte>(item,0x1c)!=3)return 0;
        auto row=field<void*>(item,0);
        bool tx=false;
        if(row&&instance::carMarked(row))return 3;
        if(!row||!instance::garageMarked(row,&tx))return 0;
        return tx?2u:1u;
    }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
const char* title(unsigned kind){
    return kind==3?"Roadster":kind==2?"Reverse Trike: Transporter":"Reverse Trike";
}
unsigned details(const Controls& c,addr screen,unsigned kind,void* icon){
    if(!kind||kind>3)return 0;
    auto box=c.child(screen,0x02a2749e);
    if(!box)return 0;
    const bool name=c.caption(box,0x6e6375e9,title(kind));
    const bool picture=c.art(box,icon);
    const bool desc=c.caption(box,0x5460df6e,menuText::description(kind));
    return unsigned(name)+2u*unsigned(picture)+4u*unsigned(desc);
}
bool labelRow(const Controls& c,addr screen,int index,unsigned kind){
    if(!kind||kind>3||index<0||!screen)return false;
    const unsigned rowHash=0x678889e4;
    const auto parent=c.node(c.ctx,screen,&rowHash,index);
    return parent&&c.caption(parent,0x59754b20,title(kind));
}
void __fastcall line(void* ui,int index,void* item){
    lineGame(ui,index,item);
    auto k=model(item);
    if(!k)return;
    auto c=controls(ui);
    const bool ok=labelRow(c,field<addr>(ui,0xf8),index,k);
    static std::atomic<unsigned> titles{};
    if(!ok || titles.fetch_add(1)<12)report(ok?"stored_title":"stored_row_missing",k,unsigned(index));
}
void __fastcall panel(void* ui,Byte mode){
    panelGame(ui,mode);
    auto state=field<void*>(ui,0xe0);
    if(!state||field<Byte>(state,0x21)==5)return;
    auto k=model(field<void*>(state,0x58));
    if(!k)return;
    const unsigned flags=details(controls(ui),field<addr>(ui,0xf8),k,k==3?carImage():menuImage(k==2));
    static std::atomic<unsigned> panels{};
    if(panels.fetch_add(1)<12)report("stored_details",k,flags);
}
}
