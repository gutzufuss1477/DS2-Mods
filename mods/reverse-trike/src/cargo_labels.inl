// Cargo list and placement options use different DS2 controls. Match the
// actual private slot, including when two truck carriers are in one menu.
namespace cargoUI {
using Header=void(__fastcall*)(void*,addr,void*,Byte);
using Option=void(__fastcall*)(void*,addr,void*);
using Format=addr*(__fastcall*)(void*,addr*,Byte);
using Find=void*(__fastcall*)(void*,Byte,int);
Header headerGame{};
Option optionGame{};
Format formatGame{};
static thread_local bool inRoadOption=false;
bool isCarHeader(void* state,void* row,Find find) noexcept {
    __try {
        if(!row||!state||field<Byte>(row,0x30)!=1||field<Byte>(row,0x10)!=22)return false;
        auto owner=find(static_cast<Byte*>(state)+0xbe8,6,field<int>(row,0x28));
        if(!owner||field<Byte>(owner,0x10)!=6)return false;
        auto slots=field<Byte*>(owner,0x30);
        int n=field<int>(owner,0x28);
        if(!slots||unsigned(n)>64)return false;
        for(int i=0;i<n;++i){
            auto slot=slots+0x1d0*i;
            if(!*slot&&field<void*>(slot,8)==owner&&cargo::carDeck(slot))return true;
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
    return false;
}
void __fastcall header(void* ui,addr panel,void* row,Byte mode){
    headerGame(ui,panel,row,mode);
    if(!ui||!panel||!active()||!isCarHeader(field<void*>(ui,0xe0),row,reinterpret_cast<Find>(image+0x1551c20)))return;
    if(controls(ui).caption(panel,0x2d7cebc1,"Roadster")){
        static std::atomic<bool> seen{false};
        if(!seen.exchange(true))report("road_cargo_title",1);
    }
}
void __fastcall option(void* ui,addr panel,void* row){
    const bool previous=inRoadOption;
    inRoadOption=active() && row && cargo::carDeck(field<void*>(row,0x38));
    optionGame(ui,panel,row);
    inRoadOption=previous;
}
// Keep translated verbs, formatting and DS2's own multi-vehicle numbering.
bool rewrite(const char* src,char (&dst)[512]){
    if(!src)return false;
    auto n=strnlen_s(src,sizeof(dst));
    if(!n||n>=sizeof(dst))return false;
    for(const char* token:{"Pick-up-Geländewagen","Pickup Off-Roader","Pick-up Off-Roader","Pickup Off-roader","Pick-up Off-roader"}){
        auto hit=strstr(src,token);
        if(!hit)continue;
        const auto start=size_t(hit-src),end=start+strlen(token);
        memcpy(dst,src,start);
        memcpy(dst+start,"Roadster",8);
        memcpy(dst+start+8,src+end,n-end+1);
        return true;
    }
    return false;
}
addr* __fastcall format(void* source,addr* out,Byte action){
    auto result=formatGame(source,out,action);
    if(inRoadOption && result==out && out && *out && reinterpret_cast<addr>(_ReturnAddress())-image==0x1565dc8){
        char text[512]{};
        bool changed=rewrite(reinterpret_cast<const char*>(*out),text);
        if(changed){
            addr fresh=0;
            reinterpret_cast<MakeText>(image+0xa4100)(&fresh,text,unsigned(strlen(text)));
            if(fresh){
                reinterpret_cast<ReleaseText>(image+0xa38a0)(out);
                *out=fresh;
            }else changed=false;
        }
        static std::atomic<unsigned> seen{0};
        if(seen.fetch_add(1)<8)report("road_cargo_option",action,unsigned(changed));
    }
    return result;
}
}
