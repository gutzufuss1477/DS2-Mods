#include "view.h"
#include <cstddef>
#include <array>
#include <algorithm>

// 1.10.89.0. Vehicle identity in a separate mod-owned file.
using Single=void(__fastcall*)(void*);
using Preview=void*(__fastcall*)(int,addr,int);
using Compare=Byte(__fastcall*)(const void*,const void*);
Single populateGame{},paintGame{},selectGame{},confirmGame{},payGame{};
Preview previewGame{};
Compare compareGame{};
addr image{};
std::atomic<unsigned> events{0};
HANDLE sessionLog=INVALID_HANDLE_VALUE;
void beginLog(){
    if(!portable::regular(logName,true))return;
    HANDLE h=CreateFileW(logName,GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return;
    BY_HANDLE_FILE_INFORMATION info{};
    if(!GetFileInformationByHandle(h,&info)||info.nNumberOfLinks!=1 ||
       (info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)||!SetEndOfFile(h)){CloseHandle(h);return;}
    sessionLog=h;
}
void report(const char* name,unsigned type,unsigned count) noexcept {
#ifdef TRIKE_TEST
    (void)name;(void)type;(void)count;
#else
    if(sessionLog==INVALID_HANDLE_VALUE || events.fetch_add(1)>600)return;
    SYSTEMTIME t{};GetLocalTime(&t);
    char line[180]{};
    const int n=sprintf_s(line,"%02u:%02u:%02u %s %u %u archives=%u failure=%u\r\n",
        t.wHour,t.wMinute,t.wSecond,name,type,count,view::seen.load(),unsigned(view::failed.load()));
    DWORD sent{};
    if(n>0)WriteFile(sessionLog,line,DWORD(n),&sent,nullptr);
#endif
}

struct Finger {addr rva; Byte bytes[12];};
bool riderVersion(const Byte* base);
constexpr Finger sites[]={
    {0x17ad7e0,{0x40,0x55,0x41,0x54,0x41,0x55,0x41,0x56,0x48,0x8d,0x6c,0x24}},
    {0x17acf30,{0x48,0x89,0x74,0x24,0x20,0x55,0x41,0x54,0x41,0x55,0x41,0x56}},
    {0x68c850,{0x40,0x55,0x56,0x57,0x48,0x83,0xec,0x40,0x41,0x0f,0xb6,0x30}},
    {0xc19d10,{0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57,0x48}},
    {0xc199f0,{0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57,0x48}},
    {0xc1b630,{0x40,0x53,0x56,0x57,0x48,0x83,0xec,0x20,0x48,0x8b,0xf9,0x48}},
    {0x1783c0,{0x4c,0x8b,0x0d,0xe9,0x5a,0x0c,0x06,0x4c,0x8b,0x02,0x49,0x8b}},
    {0x169cb0,{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89}},
    {0x1f68600,{0x48,0x8b,0xc4,0x48,0x89,0x58,0x08,0x48,0x89,0x70,0x10,0x48}},
    {0xc1a000,{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89}},
    {0xc1a100,{0x4c,0x8b,0xdc,0x49,0x89,0x5b,0x18,0x49,0x89,0x6b,0x20,0x56}},
    {0x1f26af0,{0x48,0x8b,0xc4,0x48,0x89,0x58,0x10,0x44,0x88,0x48,0x20,0x55}},
    {0x1f20ba0,{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48}},
    {0x1f264a0,{0x4c,0x8b,0xdc,0x49,0x89,0x4b,0x08,0x53,0x48,0x81,0xec,0xb0}},
    {0xf9a390,{0x4c,0x8b,0xdc,0x55,0x56,0x49,0x8d,0xab,0x18,0xff,0xff,0xff}},
    {0x1004df0,{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89}},
    {0x2684ff0,{0x40,0x55,0x41,0x56,0x41,0x57,0x48,0x81,0xec,0x90,0x00,0x00}},
    {0x67da30,{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x30,0x4c,0x89}},
    {0xe1d70,{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20,0x48,0x8b}},
    {0x1766580,{0x40,0x53,0x48,0x83,0xec,0x60,0x48,0x8b,0x05,0x73,0x32,0x25}},
    {0x1765e60,{0x48,0x8b,0xc4,0x48,0x89,0x48,0x08,0x48,0x81,0xec,0x88,0x00}},
    {0x17af010,{0x40,0x55,0x53,0x56,0x57,0x41,0x55,0x41,0x57,0x48,0x8d,0x6c}},
    {0x17b8480,{0x48,0x89,0x5c,0x24,0x18,0x55,0x56,0x57,0x48,0x8b,0xec,0x48}},
    {0x17b6860,{0x40,0x53,0x48,0x83,0xec,0x50,0x48,0x8b,0x05,0x93,0x2f,0x20}},
    {0x1f25870,{0x41,0x83,0xf8,0x03,0x75,0x0f,0x48,0x8b,0x05,0x6b,0x04,0x2b}},
    {0x232b3d0,{0x48,0x89,0x54,0x24,0x10,0x55,0x56,0x41,0x57,0x48,0x83,0xec}},
    {0x1489de0,{0x48,0x89,0x54,0x24,0x10,0x55,0x57,0x41,0x57,0x48,0x83,0xec}},
    {0xa4100,{0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57,0x48}},
    {0xa38a0,{0x48,0x8b,0x11,0x48,0x8d,0x05,0xe6,0x13,0xa9,0x03,0x48,0x83}},
    {0xc05de0,{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20,0x48,0x8b}},
};
bool validImage(const Byte* base) {
    if(!riderVersion(base))return false;
    // Garage event -> completion, completion -> artwork and formatted text.
    {const Byte site[]={0xe8,0x79,0x3d,0x00,0x00}; if(!equalBytes(base+0x17a9a62,site))return false;}
    {const Byte site[]={0xe8,0x56,0x1b,0xfb,0xff}; if(!equalBytes(base+0x17adc85,site))return false;}
    {const Byte site[]={0xe8,0x23,0xc1,0xcd,0xff}; if(!equalBytes(base+0x17adcb8,site))return false;}
    {const Byte site[]={0xe8,0x83,0xe9,0xfa,0xff}; if(!equalBytes(base+0x17ad508,site))return false;}
    {const Byte site[]={0xe8,0x45,0x2f,0x24,0xfe}; if(!equalBytes(base+0x1f26d66,site))return false;}
    {const Byte site[]={0xe8,0xd7,0x33,0x24,0xfe}; if(!equalBytes(base+0x1f268d4,site))return false;}
    {const Byte site[]={0xe8,0x7d,0x68,0x4b,0xff}; if(!equalBytes(base+0x176377e,site))return false;}
    {const Byte site[]={0xe8,0xdd,0xc3,0x30,0x01}; if(!equalBytes(base+0xc1a70e,site))return false;}
    {const Byte site[]={0xe8,0xe7,0xc1,0x30,0x01}; if(!equalBytes(base+0xc1a904,site))return false;}
    {const Byte site[]={0xe8,0x82,0xee,0x03,0x00}; if(!equalBytes(base+0x1f29779,site))return false;}
    {const Byte site[]={0xe8,0x63,0xf9,0x2f,0x01}; if(!equalBytes(base+0xc21238,site))return false;}
    {const Byte site[]={0xe8,0xc6,0x30,0x30,0x01}; if(!equalBytes(base+0xc1dad5,site))return false;}
    for(const auto& s:sites)if(!equalBytes(base+s.rva,s.bytes))return false;
    const Byte a[]={0xe8,0xc7,0x17,0xe1,0xff}, b[]={0xe8,0x83,0x17,0xe1,0xff}, c[]={0xe8,0x08,0x11,0x13,0x01};
    return equalBytes(base+0xdf4614,a)&&equalBytes(base+0xdf4658,b)&&equalBytes(base+0xdf4763,c);
}

struct Row {
    unsigned kind,unused;
    void* recipe;
    Byte status, pad[3];
    int preset;
    void* settings;
    int parts,capacity;
    void* items;
};
static_assert(sizeof(Row)==48 && offsetof(Row,parts)==32);
struct Rows {int count,capacity; Row* data; int selected;};
static_assert(offsetof(Rows,selected)==16);
Rows* rows(void* state){return reinterpret_cast<Rows*>(static_cast<Byte*>(state)+0xd8);}
bool bike(const Row& r) {
    return r.kind==2 && r.recipe && r.preset==-1 && !r.settings && !r.parts && !r.capacity && !r.items;
}
constexpr unsigned marker=0x31545247; // row alignment hole, never serialized
int append(Rows& a){
    if(a.count<=0||a.count>=a.capacity||!a.data||a.capacity>64)return -1;
    const Row* source=nullptr;
    for(int k=0;k<a.count;k++){
        const auto& r=a.data[k];
        if(bike(r)){
            if(source || r.unused==marker)return -1;
            source=&r;
        }
    }
    if(!source)return -1;
    Row extra{};
    extra.kind=2;extra.unused=marker;extra.recipe=source->recipe;
    extra.preset=-1;extra.status=source->status; // Preserve the real material check. Confirmation and payment have their own gate.
    a.data[a.count]=extra;
    return a.count++;
}
int findRow(const Rows& a){
    if(!a.data || a.count<2 || a.capacity<a.count || a.capacity>64)return -1;
    auto& last=a.data[a.count-1];
    return last.unused==marker && bike(last)?a.count-1:-1;
}
bool selected(void* s) noexcept {
    if(!s)return false;
    __try {
        if(field<Byte>(s,0x21)!=1)return false;
        auto& a=*rows(s);
        const int idx=findRow(a);
        return idx>=0 && idx==a.selected;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
std::atomic<void*> selection{};
std::atomic<bool> displayed{false};
// DS2's own allocator accepts a byte length, with 16-byte alignment and
// the same per-thread heap rules used in the list builder. The rows remain
// owned by DS2, including the arrays embedded in all user presets.
using Resize=Row*(*)(Row*,size_t);
bool growIfFull(Rows& a,Resize resize) {
    if(a.count!=5 || a.capacity!=5 || !a.data)return false;
    if(!std::any_of(a.data,a.data+5,bike))return false;
    auto fresh=resize(a.data,6*sizeof(Row));
    if(!fresh)return false;
    a.data=fresh;a.capacity=6;
    return true;
}
void __fastcall populate(void* state) {
    selection.store(nullptr);
    // Vanilla initializes named fields without touching padding in reused rows.
    auto& a=*rows(state);
    const int previous=findRow(a);
    if(previous>=0)a.data[previous].unused=0;
    populateGame(state);
#ifndef TRIKE_TEST
    if(!view::builder::complete.load() || view::failed.load())return;
#endif
    for(int k=0;a.data && k<a.count && k<64;k++)
        if(a.data[k].unused==marker)a.data[k].unused=0;
    if(growIfFull(a,reinterpret_cast<Resize>(image+0xe1d70)))report("sixth_slot",5,6);
    const auto idx=append(a);
    if(idx<0)report("no_slot_or_locked",unsigned(a.count),unsigned(a.capacity));
    else report("reverse_row",unsigned(idx),unsigned(a.count));
}

using GetNode=addr(*)(void*,addr,const unsigned*,int);
using SetText=void(*)(void*,addr,addr*);
using MakeText=void(*)(addr*,const char*,unsigned);
using ReleaseText=void(*)(addr*);
using ImageSetter=Byte(*)(void*,addr,void*);
void* menuImage()noexcept;
// The small vehicle-category glyph is not the actual garage illustration.
// DS2 builds both the order and list artwork through 0x175f3f0. Update the
// same local base layer and switch off both stock paint masks on this row.
using SetFlag=void(*)(void*,addr,const Byte*);
struct Controls {
    void* ctx;
    GetNode node;
    SetText text;
    MakeText make;
    ReleaseText release;
    ImageSetter picture;
    SetFlag flag;
    addr child(addr parent,unsigned hash) const {
        return parent?node(ctx,parent,&hash,0):0;
    }
    bool caption(addr parent,unsigned hash,const char* msg) const {
        const auto fieldNode=child(parent,hash);
        if(!fieldNode)return false;
        addr tmp=0;
        make(&tmp,msg,unsigned(strlen(msg)));
        if(!tmp)return false;
        text(ctx,fieldNode,&tmp);
        release(&tmp);
        return true;
    }
    bool art(addr parent,void* texture) const {
        if(!texture)return false;
        const auto artRoot=child(parent,0x09c4bde1);
        const auto surface=child(artRoot,0x173b8d3d);
        const auto showBase=child(artRoot,0x41039bc5);
        const auto layered=child(artRoot,0x6a437889);
        const auto paintA=child(artRoot,0x336818c6);
        const auto paintB=child(artRoot,0x2038eb32);
        if(!surface||!showBase||!layered||!paintA||!paintB)return false;
        const Byte off=0,on=1;
        picture(ctx,surface,texture);
        flag(ctx,showBase,&on);
        flag(ctx,layered,&off);
        flag(ctx,paintA,&off);
        flag(ctx,paintB,&off);
        return true;
    }
    // The post-purchase popup owns its own text and the vehicle art
    // directly. The confirmation list and its item nodes are not reused.
    unsigned receipt(addr screen,void* texture) const {
        const auto panel=child(screen,0x439a2d6c);
        if(!panel)return 0;
        const auto named=caption(panel,0x370d4c27,"Reverse Trike hergestellt.");
        return unsigned(named) | (unsigned(art(panel,texture))<<1);
    }
    unsigned order(addr screen,void* texture) const {
        const auto panel=child(screen,0x06103a65);
        const auto item=child(panel,0x5bc504fc);
        if(!item)return 0;
        const auto named=caption(item,0x75d83edf,"Reverse Trike");
        return unsigned(named) | (unsigned(art(item,texture))<<1);
    }
};
Controls controls(void* ui){
    return {static_cast<Byte*>(ui)+0x20,reinterpret_cast<GetNode>(image+0x232b3d0),
        reinterpret_cast<SetText>(image+0x1489de0),reinterpret_cast<MakeText>(image+0xa4100),
        reinterpret_cast<ReleaseText>(image+0xa38a0),reinterpret_cast<ImageSetter>(image+0x67da30),
        reinterpret_cast<SetFlag>(image+0x68c850)};
}
Single receiptGame{};
bool trikeReceipt(const void* ui){
    // Re-check the live row in this screen, never the last order or the
    // cached preview. This handler also draws part confirmations (mode 3).
    return ui && selected(field<void*>(ui,0xe0));
}
void __fastcall receipt(void* ui){
    receiptGame(ui);
    if(!trikeReceipt(ui))return;
    const auto flags=controls(ui).receipt(field<addr>(ui,0xf8),menuImage());
    report(flags==3?"receipt_reverse_ui":"receipt_ui_incomplete",flags);
}
Single dialogGame{};
void __fastcall dialog(void* ui){
    dialogGame(ui);
    if(!selected(field<void*>(ui,0xe0)))return;
    auto flags=controls(ui).order(field<addr>(ui,0xf8),menuImage());
    report(flags==3?"order_reverse_ui":"order_ui_incomplete",flags);
}
bool label(void* ui,int index) {
    const auto c=controls(ui);
    auto line=c.node(c.ctx,field<addr>(ui,0xf8),reinterpret_cast<const unsigned*>(image+0x2e435a8),index);
    if(!line)return false;
    const bool art=c.art(line,menuImage());
    report(art?"list_image":"list_image_unavailable",unsigned(index),5744);
    return c.caption(line,0x59754b20,"Reverse Trike") &&
           c.caption(line,0x1d15bace,"Elektrisches Dreirad mit zwei Vorderrädern und seitlichen Gepäckträgern. Sam behält seinen Rucksack während der Fahrt.");
}
void __fastcall paint(void* ui){
    paintGame(ui);
    void* s=field<void*>(ui,0xe0);
    if(!s)return;
    const auto idx=findRow(*rows(s));
    if(idx>=0)report(label(ui,idx)?"named":"label_failed",unsigned(idx));
}
void updateSelection(void* s) {
    const bool wanted=selected(s);
    selection.store(wanted?s:nullptr);
    if(wanted){
        report("selected_reverse_material",unsigned(rows(s)->selected),field<Byte>(s,0x124));
    }
}
void __fastcall selectLine(void* s){
    selectGame(s);
    updateSelection(s);
}
namespace instance {bool ready();void pay(void*);}
bool gate(void* ui) {
    auto s=field<void*>(ui,0xd8);
    if(!selected(s)||instance::ready())return false;
    *(static_cast<Byte*>(s)+0xd3)=0; // cancel the pending confirmation like the native menu
    report("preview_only",unsigned(rows(s)->selected));
    return true;
}
void __fastcall confirm(void* ui){if(!gate(ui))confirmGame(ui);}
void __fastcall payment(void* ui){instance::pay(ui);}

// Locate only the native resource group owning the exact stock bike passed
// by the renderer. Never retain a resource across a stream unload.
bool readable(const void* p,size_t n){
    MEMORY_BASIC_INFORMATION m{};
    if(!p || !VirtualQuery(p,&m,sizeof(m)) || m.State!=MEM_COMMIT ||
       (m.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return false;
    const addr off=reinterpret_cast<addr>(p)-reinterpret_cast<addr>(m.BaseAddress);
    return off<m.RegionSize && n<=m.RegionSize-off;
}
int keyOffset(void* p,const Byte* key) {
    if(!readable(p,32))return 0;
    for(int j:{16,12})if(!memcmp(static_cast<Byte*>(p)+j,key,16))return j;
    return 0;
}
void* inGroup(const void* header,void* stock,int at){
    constexpr unsigned count=5745;
    if(!at || !readable(header,0x68) || field<unsigned>(header,0x40)!=count ||
       field<unsigned>(header,0x44)!=count || field<unsigned>(header,0x64)!=24083)return nullptr;
    auto table=field<void**>(header,0x48);
    if(!readable(table,sizeof(void*)*count)||table[2]!=stock)return nullptr;
    auto extra=table[5721];
    if(!extra || extra==stock || keyOffset(stock,view::bikeKey)!=at ||
       keyOffset(extra,view::trikeKey)!=at || field<addr>(stock,0)!=field<addr>(extra,0))return nullptr;
    return extra;
}
void* iconFromGroup(const void* header,int at){
    auto table=field<void**>(header,0x48);
    auto texture=table[5744];
    if(!readable(texture,0x38) || !at || keyOffset(texture,view::iconKey)!=at ||
       field<unsigned>(texture,0x24)!=256 || field<unsigned>(texture,0x28)!=160 ||
       field<Byte>(texture,0x20)!=0 || !field<addr>(texture,0))return nullptr;
    return texture;
}
void* sibling(void* stock,bool thumbnail=false)noexcept{
    __try {
        const int at=keyOffset(stock,view::bikeKey);
        if(!at){report("unexpected_bike_resource",2);return nullptr;}
        const addr page=reinterpret_cast<addr>(stock)&~addr(65535);
        void* found=nullptr;
        for(int delta=-512;delta<=512;++delta){
            auto header=reinterpret_cast<const void*>(page+addr(delta)*65536);
            if(auto ptr=inGroup(header,stock,at)){
                if(found)return nullptr;
                found=thumbnail?iconFromGroup(header,at):ptr;
            }
        }
        if(!found)report("group_not_found",24083,unsigned(at));
        return found;
    }__except(EXCEPTION_EXECUTE_HANDLER){return nullptr;}
}
void* menuImage()noexcept{
    if(!previewGame || view::failed.load() || !(view::seen.load()&1))return nullptr;
    __try{
        // Same lookup as the verified native preview path, with the default
        // motorbike variation. Check the table before calling the accessor.
        auto catalog=field<const void*>(reinterpret_cast<void*>(image),0xa1d5ce8);
        if(!readable(catalog,0x30))return nullptr;
        auto entries=field<void**>(catalog,0x28);
        if(!readable(entries,24) || !entries[2])return nullptr;
        void* stock=previewGame(2,0,0);
        if(stock!=entries[2])return nullptr;
        return sibling(stock,true);
    }__except(EXCEPTION_EXECUTE_HANDLER){return nullptr;}
}
#include "records.h"
#include "vehicles.inl"
bool wantReverse(){
    return !view::failed.load() && (view::seen.load()&1) && selected(selection.load());
}
bool changePreview(addr caller,const void* target,bool requested,bool shown){
    return (caller==0xdf4619 || caller==0xdf465d) && requested!=shown &&
           target && (field<Byte>(target,0)&0xf)==2;
}
Byte __fastcall sameConfig(const void* a,const void* b){
    const addr caller=reinterpret_cast<addr>(_ReturnAddress())-image;
    if((caller==0xdf4619 || caller==0xdf465d) && changePreview(caller,b,((field<Byte>(b,0)>>4)&3)==1?instance::previewStored():wantReverse(),displayed.load()))return 0;
    return compareGame(a,b);
}
void* __fastcall preview(int type,addr context,int variation){
    auto original=previewGame(type,context,variation);
    if(reinterpret_cast<addr>(_ReturnAddress())-image!=0xdf4768)return original;
    const bool wanted=type==2 && ((variation==0 && wantReverse()) || (variation==1 && instance::previewStored()));
    auto addon=wanted?sibling(original):nullptr;
    displayed.store(addon!=nullptr);
    report(addon?"reverse_preview":wanted?"preview_fallback":"native_preview",unsigned(type),unsigned(variation));
    return addon?addon:original;
}
#ifndef TRIKE_TEST
template<typename Fn>bool bindSite(addr rva,Fn hook,Fn& original) {
    LPVOID saved=nullptr;
    if(MH_CreateHook(reinterpret_cast<void*>(image+rva),reinterpret_cast<void*>(hook),&saved)!=MH_OK)return false;
    original=reinterpret_cast<Fn>(saved);
    return true;
}
DWORD WINAPI run(void*){
    wchar_t path[MAX_PATH]{};
    const auto n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!n || n>=MAX_PATH || !portable::localPaths(path))return 0;
    beginLog();
    report("ReverseTrike_0.9.0-beta",9);
    if(portable::oldModule(path)){report("old_test_module_detected",0);return 0;}
    if(!view::builder::verifyGame() || !validImage(reinterpret_cast<Byte*>(image))){
        report("unsupported_DS2",0);return 0;
    }
    if(!view::paths(path,false)){report("paths_unavailable",0);return 0;}
    resolveRide=reinterpret_cast<ResolveRide>(image+0x1783c0);
    const bool ok=records::load(registryName);
    records::usable.store(ok);
    report(ok?"metadata_ready":"metadata_unavailable",records::book.header.count);
    if(!ok)return 0;
    if(MH_Initialize()!=MH_OK){report("init_failed",0);return 0;}
    if(!bindSite(view::packageSite,&view::archive,view::gameOpen) ||
       !bindSite(0x1765e60,&populate,populateGame) ||
       !bindSite(0x17af010,&paint,paintGame) ||
       !bindSite(0x17acf30,&dialog,dialogGame) ||
       !bindSite(0x17ad7e0,&receipt,receiptGame) ||
       !bindSite(0xc19d10,&instance::withdraw,instance::withdrawGame) ||
       !bindSite(0xc199f0,&instance::park,instance::parkGame) ||
       !bindSite(0xc1b630,&instance::transfer,instance::transferGame) ||
       !bindSite(0x1766580,&selectLine,selectGame) ||
       !bindSite(0x17b6860,&confirm,confirmGame) ||
       !bindSite(0x17b8480,&payment,payGame) ||
       !bindSite(0xc05de0,&sameConfig,compareGame) ||
       !bindSite(0x1f25870,&preview,previewGame) ||
       !bindSite(0xc1a000,&instance::request,instance::requestGame) ||
       !bindSite(0xc1a100,&instance::deliver,instance::deliverGame) ||
       !bindSite(0x1f26af0,&instance::retrieve,instance::retrieveGame) ||
       !bindSite(0x1f20ba0,&instance::collect,instance::collectGame) ||
       !bindSite(0x169cb0,&instance::create,instance::factoryGame) ||
       !bindSite(0x1f264a0,&instance::load,instance::loadGame) ||
       !bindSite(0x1f68600,&instance::save,instance::saveGame) ||
       !bindSite(mountSite,&beginRide,mountGame) || !bindSite(exitSite,&finishRide,exitGame) ||
       !bindSite(entry,&backpack,passGame) || !bindSite(sampleSite,&samplePose,sampleGame) ||
       MH_EnableHook(MH_ALL_HOOKS)!=MH_OK){
        MH_Uninitialize();report("inactive",0);return 0;
    }
    if(!view::publish(reinterpret_cast<Byte*>(image))){
        MH_DisableHook(MH_ALL_HOOKS);
        report("overlay_failed",0);return 0;
    }
    // The worker normally wins. A simultaneous first archive request joins
    // this same initialization rather than seeing a half-built cache.
    if(!view::builder::ready())return 0;
    enabled.store(true);report("ready",9);
    unsigned last=0;
    for(unsigned j=0;j<1200;j++){
        Sleep(500);
        const auto x=view::seen.load();
        if(x!=last||j==19||j==119)report("archives",x,view::attempts.load());
        if(x==15||view::failed.load())break;
        last=x;
    }
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE mod,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){
        auto base=GetModuleHandleW(nullptr);
        if(!base || GetModuleHandleW(L"DS2.exe")!=base)return TRUE;
        portable::module=mod;
        image=reinterpret_cast<addr>(base);
        const auto thread=CreateThread(nullptr,0,run,nullptr,0,nullptr);
        if(thread)CloseHandle(thread);
    }
    return TRUE;
}
#endif
