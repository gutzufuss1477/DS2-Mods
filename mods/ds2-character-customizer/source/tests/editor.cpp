#include "../src/menu.cpp"
#include "preview.h"
#include "fixture.h"
#include <array>
#include <cstdio>
#include <chrono>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>
#include <string>

#define REQUIRE(expr) do { if (!(expr)) { \
    std::fprintf(stderr,"FAIL line %d: %s (Win32 %lu)\n",__LINE__,#expr,GetLastError()); \
    std::exit(1); } } while (false)

extern "C" BYTE* invokeCamera(void*,BYTE*);
extern "C" BYTE* invokeScene(void*,BYTE*,BYTE*,BYTE*,BYTE*);
extern "C" unsigned invokeIdle(void*,BYTE*,unsigned);
extern "C" BYTE* invokeSuit(void*,BYTE*,BYTE*,BYTE*);
extern "C" void invokeMenuSlot(void*,BYTE*,unsigned,void*,BYTE,const DWORD*);
extern "C" void invokeEntity(void* entry, BYTE* manager, unsigned index, void* object, BYTE visible, const DWORD* reason);

namespace {
using namespace wardrobe;
namespace fs = std::filesystem;
// Verify against the actual executable's RTTI independently of our filter.
void enumCheck(const wchar_t* exe, const IMAGE_NT_HEADERS64* nt) {
    std::ifstream f(fs::path(exe),std::ios::binary);
    const auto readRva = [&](DWORD rva, void* dst, DWORD size) {
        auto s = IMAGE_FIRST_SECTION(nt);
        for (unsigned i=0;i<nt->FileHeader.NumberOfSections;++i,++s) {
            if (rva < s->VirtualAddress || rva+size > s->VirtualAddress+s->SizeOfRawData) continue;
            f.seekg(s->PointerToRawData + rva - s->VirtualAddress);
            REQUIRE(f.read(static_cast<char*>(dst),size));
            return;
        }
        REQUIRE(false);
    };
    const auto get64 = [&](DWORD rva) {
        std::uint64_t v{};
        readRva(rva,&v,sizeof(v));
        return v;
    };
    const auto ptr = [&](DWORD rva) {
        const auto raw = get64(rva);
        REQUIRE(raw >= nt->OptionalHeader.ImageBase);
        return static_cast<DWORD>(raw-nt->OptionalHeader.ImageBase);
    };
    constexpr const char* expected[] = {
        "Backpack","OdradekArm","BBPod","BB","Canteen","Shoes","SpareShoes","RingTerminal",
        "FakeHolo","DollMan","AmmoLoader","Cap","Glasses","Glove","BoomerangHolder",
        "HandgunHolster","Harmonica","WeaponProhibitedRing","HoodBalloon","Invalid"
    };
    char name[64]{};
    const auto type = ptr(0x3dbdd50);
    readRva(ptr(type+16),name,sizeof(name));
    REQUIRE(!std::strcmp(name,"EDSPlayerEquipmentEntityIndex"));
    REQUIRE(get64(type+8)==std::size(expected));
    const auto table = ptr(type+24);
    for (DWORD i=0;i<std::size(expected);++i) {
        REQUIRE(get64(table+i*48)==i);
        readRva(ptr(table+i*48+8),name,sizeof(name));
        REQUIRE(!std::strcmp(name,expected[i]));
    }
    std::puts("PASS  Native equipment enum from RTTI, all indices 0 through 18 plus Invalid");
    constexpr DWORD baggage=0x3dfad48;
    readRva(ptr(baggage+16),name,sizeof name);
    REQUIRE(!strcmp(name,"EDSBaggageSlotType"));
    constexpr const char* bodySlots[]={"RightArm","LeftArm","RightWaist","LeftWaist","RightHand","LeftHand"};
    for (DWORD i=0;i<6;++i) {
        const auto rec=ptr(baggage+24)+(4+i)*48;
        REQUIRE(get64(rec)==4+i);
        readRva(ptr(rec+8),name,sizeof name);
        REQUIRE(!strcmp(name,bodySlots[i]));
    }
    puts("PASS  Native baggage slot enum, both arms, thighs and unaffected hands");
}


void exercise(BYTE* entity,BYTE* baggage,BYTE* model,BYTE* focus,BYTE* item,BYTE* secondary,BYTE* mainBind,BYTE* parallelBind);
void exerciseSwitch(BYTE*,BYTE*,BYTE*,BYTE*);
void exerciseViewport(BYTE*,BYTE*,BYTE*,BYTE*);
void exerciseEntry(BYTE*,BYTE*,BYTE*);
void exerciseView(BYTE*,BYTE*,ViewTick,ViewTick);
unsigned flushes;
BOOL WINAPI firstFlushFails(HANDLE,LPCVOID,SIZE_T) { return ++flushes>1; }

void exercisePack(BYTE*,BYTE*,BYTE*);
void exerciseSamFeet();
void offline(const wchar_t* exe) {

    REQUIRE(install(nullptr)==Status::unsupported);
    // Map headers and .text as private data only. No game code is executed.
    std::ifstream f(fs::path(exe),std::ios::binary);
    auto image=static_cast<BYTE*>(VirtualAlloc(nullptr,0xb292000,MEM_RESERVE,PAGE_NOACCESS));
    REQUIRE(image && VirtualAlloc(image,4096,MEM_COMMIT,PAGE_READWRITE));
    REQUIRE(f.read(reinterpret_cast<char*>(image),4096));
    auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(image+reinterpret_cast<IMAGE_DOS_HEADER*>(image)->e_lfanew);
    REQUIRE(nt->OptionalHeader.SizeOfImage==0xb292000);
    enumCheck(exe,nt);
    const auto section=IMAGE_FIRST_SECTION(nt);
    REQUIRE(!std::memcmp(section->Name,".text",5));
    const auto text=image+section->VirtualAddress;
    const auto bytes=section->SizeOfRawData;
    REQUIRE(VirtualAlloc(text,bytes,MEM_COMMIT,PAGE_READWRITE));
    f.seekg(section->PointerToRawData);
    REQUIRE(f.read(reinterpret_cast<char*>(text),bytes));
    REQUIRE(!PadPort::matches(nullptr) && !PadPort::matches(image));
    REQUIRE(VirtualAlloc(image+PadPort::slotRva,sizeof(void*),MEM_COMMIT,PAGE_READWRITE));
    REQUIRE(PadPort::matches(image));
    for (DWORD rva:{0xd25570,0xd6aa47,0xd6ab30}) {
        image[rva]^=1;REQUIRE(!PadPort::matches(image));image[rva]^=1;
    }
    REQUIRE(PadPort::matches(image));
    REQUIRE(PadPort::hasMotorPath(image) && !PadPort::hasMotorPath(nullptr));
    for (DWORD rva:{0xd255a5,0xd6aae5}) {
        image[rva]^=1;REQUIRE(!PadPort::hasMotorPath(image) && PadPort::matches(image));image[rva]^=1;
    }
    puts("PASS  Steam XInput motor setter, independent of controller input");
    puts("PASS  Steam 1.10.89.0 XInput slot and all three sampling references");
    std::vector<BYTE> original(text,text+bytes);
    // Check the two reason IDs in DS2's read-only data as well as the call sites.
    for (DWORD rva:{0x2e0aa88u,0x2e0aae8u}) {
        auto s=section;
        while (s<section+nt->FileHeader.NumberOfSections &&
               !(s->VirtualAddress<=rva && rva+4<=s->VirtualAddress+s->SizeOfRawData)) ++s;
        REQUIRE(s<section+nt->FileHeader.NumberOfSections);
        DWORD key{};
        f.seekg(s->PointerToRawData+rva-s->VirtualAddress);
        REQUIRE(f.read(reinterpret_cast<char*>(&key),4));
        REQUIRE(key==(rva==0x2e0aa88u?0x2cd5c102u:0x4f95cc78u));
    }
    // Read the actual preferred-base menu dispatch slots as data, rebase
    // just these pointers in our private test allocation. Never execute DS2.
    struct Pair {DWORD rva;uintptr_t initial;};
    std::vector<Pair> slots;
    for (DWORD rva:{sceneTable,equipmentTable,cargoTable,costumeTable,
         DWORD(cargoTable+0x98),DWORD(cargoTable+0xa0),DWORD(costumeTable+0xa0),DWORD(costumeTable+0xa8)}) {
        auto s=section;
        while (s<section+nt->FileHeader.NumberOfSections &&
               !(s->VirtualAddress<=rva && rva+8<=s->VirtualAddress+s->SizeOfRawData)) ++s;
        REQUIRE(s<section+nt->FileHeader.NumberOfSections);
        uintptr_t p{};
        f.seekg(s->PointerToRawData+rva-s->VirtualAddress);
        REQUIRE(f.read(reinterpret_cast<char*>(&p),8));
        REQUIRE(p>=nt->OptionalHeader.ImageBase && p-nt->OptionalHeader.ImageBase<0xb292000);
        p=p-nt->OptionalHeader.ImageBase+reinterpret_cast<uintptr_t>(image);
        REQUIRE(VirtualAlloc(image+rva,8,MEM_COMMIT,PAGE_READWRITE));
        std::memcpy(image+rva,&p,8);slots.push_back({rva,p});
    }
    auto slotAt=[&](DWORD at) {
        uintptr_t value{};std::memcpy(&value,image+at,8);return value;
    };
    auto intact=[&](){for (auto p:slots) REQUIRE(slotAt(p.rva)==p.initial);};
    const auto identical=[&] {return std::memcmp(text,original.data(),bytes)==0;};
    nt->FileHeader.TimeDateStamp ^= 1;
    REQUIRE(install(image)==Status::unsupported && identical());
    nt->FileHeader.TimeDateStamp ^= 1;
    state.terminalSwitch=true;
    for (DWORD at : std::initializer_list<DWORD>{rightArmCall,leftArmCall,rightWaistCall,leftWaistCall,
                     DWORD(leftArmCall+1),DWORD(leftArmCall+2),DWORD(leftWaistCall+1),
                     0x22a610u,0x22a680u,0xf6e580u,0xf6e975u,0xf6ea94u,0xf6eaa6u,0xf6ec3cu,0xf6ec5au,0xf6f120u,
                     packParentCall,packParentCall+1,0xf6f027u,0xf3e5a5u,0xf77722u,findComponent,0xf6edc0u,0xf6d0c7u,0xf40126u,
                     0xf6f15cu,0x1cc7e30u,0x1194520u,0xec3d03u,0xec44d0u,0x3478e0u,0x15103cau,0x15104e3u,0x1505a60u,0xf6ec55u,0xf6ec78u,0xf6f135u,0xf6ec75u,
                     bindType,0xe621f0u,0x1505c50u,0x1505c60u,0x1505c70u,secondaryLookup,mainTypeCall,parallelTypeCall,
                     0xe621d0u,0xe621e0u,0xe62210u,0xe62430u,0x15105c0u,0x15105d0u,confirmAction,bodyJump,
                     confirmJump,DWORD(confirmJump+1),DWORD(suitEqual-1),suitEqual,DWORD(suitEqual+1),
                     0xe62490u,0xe624a0u,0xe624c0u,0xe624f0u,0xe625b3u}) {
        image[at] ^= 1;
        REQUIRE(install(image)==Status::conflict);
        image[at] ^= 1;
        REQUIRE(identical());
    }
    DWORD old;
    REQUIRE(VirtualProtect(text,bytes,PAGE_READONLY,&old));
    REQUIRE(VirtualProtect(image+eventCall,1,PAGE_NOACCESS,&old));
    REQUIRE(install(image)==Status::conflict && old==PAGE_READONLY);
    REQUIRE(VirtualProtect(image+eventCall,1,PAGE_READONLY,&old));
    REQUIRE(identical());
    std::puts("PASS  Version guard, guard byte mismatches, unreadable last page, no partial changes");

    const auto protection = [](const BYTE* addr) {
        MEMORY_BASIC_INFORMATION mem{};
        REQUIRE(VirtualQuery(addr,&mem,sizeof(mem)));
        return mem.Protect;
    };
    const auto target = [&](DWORD at) {
        if (at==suitEqual) REQUIRE(image[at-1]==0x0f && image[at]==0x84);
        else REQUIRE(image[at]==(at==secondaryLookup || at==bodyJump || at==confirmJump?0xe9:0xe8));
        int32_t offset;
        std::memcpy(&offset,image+at+1,4);
        return reinterpret_cast<BYTE*>(reinterpret_cast<intptr_t>(image+at+5)+offset);
    };

    REQUIRE(target(eventCall)==image+entitySetter && target(packParentCall)==image+entitySetter);
    REQUIRE(target(exoCall)==image+slotSetter && target(spareCall)==image+slotSetter);
    for (auto a:{rightArmCall,leftArmCall,rightWaistCall,leftWaistCall}) REQUIRE(target(a)==image+slotSetter);
    REQUIRE(target(modelCall)==image+modelStep && target(itemCall)==image+terminalFocus &&
            target(focusCall)==image+terminalFocus);
    REQUIRE(target(secondaryLookup)==image+terminalFocus);
    REQUIRE(target(bodyJump)==image+bodyResume && target(confirmJump)==image+confirmAction);
    REQUIRE(target(mainTypeCall)==image+bindType && target(parallelTypeCall)==image+bindType);
    REQUIRE(target(suitEqual)==image+equalResume);
    REQUIRE(target(widgetCall)==image+drawWidget && target(camCall)==image+getCamera);
    REQUIRE(target(sceneArtCall)==image+artBinding);
    REQUIRE(target(sceneEntityCall)==image+entitySetter && target(sceneCargoCall)==image+childVisibility);
    for (bool direct:{false,true}) {
        state.terminalSwitch=direct;
        for (auto badAt:{DWORD(0),DWORD(cargoTable+0xa0),DWORD(costumeTable+0xa0),sceneTable,equipmentTable}) {
            if (badAt) image[badAt]^=1;
            state.view.enabled=true;flushes=0;
            REQUIRE(install(image,firstFlushFails)==Status::failed);
            REQUIRE(state.view.enabled==!badAt && flushes==(badAt?7u:10u));
            if (badAt) image[badAt]^=1;
            intact();REQUIRE(identical());
        }
    }
    for (auto p:slots) REQUIRE(VirtualProtect(image+p.rva,8,PAGE_READONLY,&old));
    auto& panelState=state.view.viewport;
    for (bool direct:{false,true}) for (auto bad:{widgetCall,drawWidget,camCall,setAngles,getCamera}) {
        state.terminalSwitch=direct;
        state.view.enabled=panelState.clean=panelState.drag=true;
        REQUIRE(VirtualProtect(image+bad,1,PAGE_READWRITE,&old));
        image[bad]^=1;
        flushes=0;
        REQUIRE(install(image,firstFlushFails)==Status::failed && state.view.enabled);
        REQUIRE(panelState.clean==(bad!=widgetCall && bad!=drawWidget));
        REQUIRE(panelState.drag!=panelState.clean && flushes==11);
        image[bad]^=1;
        REQUIRE(VirtualProtect(image+bad,1,PAGE_READONLY,&old));
        intact();REQUIRE(identical());
    }
    REQUIRE(target(blendInCall)==image+blendInTarget && target(blendOutCall)==image+blendOutTarget);
    for (auto bad:{blendInCall,blendOutCall,blendInTarget,blendOutTarget,DWORD(0xeebaa6)}) {
        panelState.clean=panelState.drag=panelState.closeup=state.view.enabled=true;
        REQUIRE(VirtualProtect(image+bad,1,PAGE_READWRITE,&old));
        image[bad]^=1;flushes=0;
        REQUIRE(install(image,firstFlushFails)==Status::failed && !panelState.closeup && panelState.drag && flushes==12);
        image[bad]^=1;
        REQUIRE(VirtualProtect(image+bad,1,PAGE_READONLY,&old));
        intact();REQUIRE(identical());
    }
    REQUIRE(target(listFinishCall)==image+trimList);
    for (auto bad:{listFinishCall,trimList,DWORD(0x15066b0),DWORD(0x1506b00),DWORD(0xa3620)}) {
        state.terminal.enabled=panelState.clean=panelState.drag=panelState.closeup=state.view.enabled=true;
        REQUIRE(VirtualProtect(image+bad,1,PAGE_READWRITE,&old));
        image[bad]^=1;flushes=0;
        REQUIRE(install(image,firstFlushFails)==Status::failed && !state.terminal.enabled && flushes==13);
        image[bad]^=1;
        REQUIRE(VirtualProtect(image+bad,1,PAGE_READONLY,&old));
        intact();REQUIRE(identical());
    }
    for (const auto bad : {outfitCancel,DWORD(0x14969ef),DWORD(0x14ae650),DWORD(0x1498766),DWORD(0x14a7620)}) {
        state.terminal.back.enabled=state.terminal.enabled=panelState.clean=panelState.drag=panelState.closeup=state.view.enabled=true;
        REQUIRE(VirtualProtect(image+bad,1,PAGE_READWRITE,&old));
        image[bad]^=1;flushes=0;
        REQUIRE(install(image,firstFlushFails)==Status::failed && state.terminal.enabled &&
                !state.terminal.back.enabled && flushes==14);
        image[bad]^=1;REQUIRE(VirtualProtect(image+bad,1,PAGE_READONLY,&old));
        intact();REQUIRE(identical());
    }
    state.terminal.back.enabled=state.terminal.enabled=panelState.clean=panelState.drag=panelState.closeup=true;
    state.view.enabled=true;flushes=0;
    REQUIRE(install(image,firstFlushFails)==Status::failed && flushes==14);intact();
    REQUIRE(identical());
    REQUIRE(install(image)==Status::active);
    REQUIRE(state.view.enabled && state.terminal.back.enabled);
    REQUIRE(reinterpret_cast<BYTE*>(state.terminal.back.cancel)==image+outfitCancel);
    REQUIRE(state.terminal.back.rootSlot==image+uiRegistry);
    for (auto p:slots) {
        auto now=slotAt(p.rva);
        REQUIRE(protection(image+p.rva)==PAGE_READONLY);
        if (p.rva==cargoTable+0xa0) REQUIRE(now==reinterpret_cast<uintptr_t>(&onCargoTick));
        else if (p.rva==costumeTable+0xa0) REQUIRE(now==reinterpret_cast<uintptr_t>(&onCostumeTick));
        else REQUIRE(now==p.initial);
    }
    auto expected=original;
    for (auto a:{eventCall,packParentCall,spareCall,exoCall,modelCall,focusCall,itemCall,rightArmCall,leftArmCall,rightWaistCall,leftWaistCall,
                 secondaryLookup,mainTypeCall,parallelTypeCall,bodyJump,confirmJump,suitEqual,sceneEntityCall,sceneCargoCall,sceneArtCall,camCall,widgetCall,blendInCall,blendOutCall,listFinishCall}) {
        REQUIRE(protection(image+a)==PAGE_READONLY && protection(target(a))==PAGE_EXECUTE_READ);
        std::memcpy(expected.data()+a-section->VirtualAddress+1,image+a+1,4);
    }
    REQUIRE(!std::memcmp(text,expected.data(),bytes));
    REQUIRE(target(packParentCall)==target(eventCall));
    REQUIRE(target(spareCall)==target(exoCall));
    for (auto a:{rightArmCall,leftArmCall,rightWaistCall,leftWaistCall}) REQUIRE(target(a)==target(exoCall));
    REQUIRE(install(image)==Status::conflict);
    exercise(target(eventCall),target(exoCall),target(modelCall),target(focusCall),target(itemCall),
             target(secondaryLookup),target(mainTypeCall),target(parallelTypeCall));
    exerciseSamFeet();
    exercisePack(target(packParentCall),target(eventCall),target(rightArmCall));
    exerciseSwitch(target(bodyJump),target(confirmJump),target(suitEqual),target(sceneArtCall));
    exerciseView(target(sceneEntityCall),target(sceneCargoCall),
        reinterpret_cast<ViewTick>(slotAt(cargoTable+0xa0)),reinterpret_cast<ViewTick>(slotAt(costumeTable+0xa0)));
    exerciseViewport(target(widgetCall),target(camCall),target(blendInCall),target(blendOutCall));
    exerciseEntry(target(listFinishCall),target(secondaryLookup),target(confirmJump));
    REQUIRE(equalReturn==image+equalResume && refreshReturn==image+refreshResume);
    REQUIRE(suitReturn==image+bodyResume && sceneArtReturn==image+artBinding);
    REQUIRE(VirtualFree(image,0,MEM_RELEASE));
    puts("PASS  27 guarded sites, relocated menu tables, release relay targets, rollback and exact .text differences");
}

template<class T> void put(BYTE* p,int off,T value) {std::memcpy(p+off,&value,sizeof value);}
struct Dummy {
    BYTE component[0x100]{},owner[0x100]{},art[0x100]{},resource[0x100]{},model[0x100]{};
    BYTE ctl[95][0x30]{},part[95][0xe0]{};
    DWORD keys[95]{};
    explicit Dummy(bool vest,bool bandit=false) {
        put(component,0x48,owner);put(owner,0xd8,art);put(art,0x30,resource);
        put(owner,0xc8,model);put(model,0x48,owner);put(resource,0x88,bandit?95:76);put(resource,0x90,keys);
        put(art,0x50,bandit?95:76);put(art,0x58,ctl[0]);put(model,0x58,bandit?70:54);put(model,0x60,model);
        if (bandit) {
            keys[84]=0x73e4ac5c;keys[81]=0x29c63061;
            put(part[84],0xd0,keys[84]);put(ctl[84],0,part[84]);put(ctl[84],8,owner);
            put(ctl[84],0x10,ctl[81]);put(ctl[84],0x28,2);
            put(ctl[81],8,owner);put(ctl[81],0x10,ctl[35]);ctl[81][0x2c]=ctl[81][0x2d]=1;
        }
        auto src=bandit?BanditParts:vest?VestParts:HoodParts;
        for (int i=0;i<(bandit?81:61);++i) {
            keys[i]=src[i].name;put(part[i],0xd0,keys[i]);
            put(ctl[i],0,part[i]);put(ctl[i],8,owner);put(ctl[i],0x28,src[i].mesh);
            ctl[i][0x2c]=ctl[i][0x2d]=src[i].active;
        }
    }
};
unsigned setCalls{},entityCalls{},steps{},focuses{};
BYTE result{};
DWORD tag=0x7ed221b;
BYTE* lockedModel{};
void mockBegin(BYTE* m,DWORD reason) { REQUIRE(m && !lockedModel && reason==1);lockedModel=m; }
void mockEnd(BYTE* m) { REQUIRE(m==lockedModel);lockedModel=nullptr; }
void mockPart(BYTE* controller,BYTE show) {
    REQUIRE(lockedModel);
    DWORD key{};
    BYTE* resource{};
    std::memcpy(&resource,controller,sizeof resource);
    std::memcpy(&key,resource+0xd0,sizeof key);
    REQUIRE(key!=0x4967be10); // Never submit the jacket, even just for one frame.
    REQUIRE(controller[0x2c]!=show ||
            (key==0x28a39102 && !show && controller[0x30+0x2d]));
    controller[0x2c]=controller[0x2d]=show;
    int children{};std::memcpy(&children,controller+0x18,sizeof children);
    if (children) {
        BYTE** list{};std::memcpy(&list,controller+0x20,sizeof list);
        REQUIRE(children==1 && list && list[0]==controller+0x30 && key==0x28a39102);
        list[0][0x2d]=show && list[0][0x2c];
    }
    ++setCalls;
}
unsigned originalActions;
void normalAccept(void* item,unsigned id) {
    REQUIRE(item==&tag && id<256);++originalActions;
}
void exerciseSwitch(BYTE* select,BYTE* accept,BYTE* idle,BYTE* scene) {
    state.accept=normalAccept;
    // Even while the editor is available, vanilla confirm on every stock
    // action (including Customize Look) cannot enqueue a second interface.
    for (bool ready:{false,true}) {
        state.canOpen=ready;
        for (unsigned id=0;id<256;++id) {
            reinterpret_cast<AcceptAction>(accept)(&tag,id);
            REQUIRE(!state.openFromTerminal);
        }
    }
    REQUIRE(originalActions==512);
    state.canOpen=false;
    struct Unit {BYTE data[0x48]{};BYTE art[0x98]{};} sam,bandit,porter,fragile;
    auto make=[](Unit& u,DWORD name,int count){
        put(u.data,0x20,name);put(u.data,0x28,u.art);put(u.art,0x88,count);
    };
    make(sam,0x397d961c,164);make(bandit,0x1b7204ff,95);make(porter,0x346d2555,76);make(fragile,0x05e326cb,77);
    BYTE streaming[0xb0]{},variant[0x40]{};
    BYTE* units[]={sam.data,bandit.data,porter.data,fragile.data};
    put(variant,0x28,4);put(variant,0x30,&units[0]);
    auto pick=[&](){return invokeSuit(select,streaming,sam.data,variant);};
    state.combined=false;
    state.request=Figure::bandit;
    REQUIRE(pick()==sam.data);
    state.combined=true;
    const auto start=state.selections.load();
    for (int cycle=0;cycle<1000;++cycle) {
        for (auto figure:{Figure::bandit,Figure::fragile,Figure::porter,Figure::sam}) {
            Looks cfg;cfg.figure=figure;cfg.preset=!cfg.sam();state.choose(cfg);
            for (unsigned type=1;type<=9;++type) {
                streaming[0x6c]=BYTE(type);
                REQUIRE(pick()==sam.data);
            }
            streaming[0x6c]=0;
            REQUIRE(pick()==units[unitIndex(figure)]);
            REQUIRE(state.bound==figure);
            if (!cfg.sam()) REQUIRE(state.appearance(figure)==cfg.visual());
        }
    }
    REQUIRE(state.selections==start+4000 && !state.rejected);
    // Synthetic refs, never live game memory. Simulate the streaming branch,
    // then perform the unit choice via the actual relay and check one-shot use.
    BYTE links[9*0x20]{},resource[0x30]{},handle[16]{},entry[0x28]{},source[16]{},inactive[16]{};
    for (unsigned t=0;t<9;++t) links[0x20*t+8]=BYTE(t);
    put(resource,0x20,9);put(resource,0x28,links);
    put(links,0x18,source);put(source,0,entry);put(entry,0x20,variant);
    put(handle,0,entry);put(handle,8,bit(59));
    put(streaming,0x30,resource);put(streaming,0x78,handle);put(streaming,0x80,inactive);
    put(streaming,0x48,entry);put(streaming,0x58,entry);
    streaming[0x6e]=streaming[0x70]=9;
    state.enabled=true;
    const auto arm=[](){return state.armRefresh(GetTickCount64());};
    auto test=[&](){return invokeIdle(idle,streaming,0);};
    REQUIRE(!arm() && !test());
    state.request=Figure::bandit;
    state.terminalSwitch=false;REQUIRE(!arm());state.terminalSwitch=true;
    state.waiting=true;REQUIRE(!arm());state.waiting=false;
    for (auto& latest:state.lastType) {latest=2;REQUIRE(!arm());latest=0;}
    REQUIRE(arm());state.ticket=1;REQUIRE(!test() && state.declined.exchange(0)==9);
    REQUIRE(arm());state.request=Figure::sam;REQUIRE(!test() && state.declined.exchange(0)==10);
    state.request=Figure::bandit;
    auto reject=[&](BYTE& field,unsigned reason){
        REQUIRE(arm());field^=1;REQUIRE(test()==0 && state.declined.exchange(0)==reason);
        field^=1;REQUIRE(!state.ticket && !test());
    };
    for (int offset:{0x68,0x6c,0x6d}) reject(streaming[offset],1);
    for (int offset:{0x6e,0x70,0x9d}) reject(streaming[offset],2);
    put(streaming,0x48,uintptr_t(0));REQUIRE(arm() && !test() && state.declined.exchange(0)==3);
    put(streaming,0x48,entry);
    put(inactive,8,bit(59));REQUIRE(arm() && !test() && state.declined.exchange(0)==4);
    put(inactive,8,Bits{});
    reject(resource[0x20],5);reject(links[8],5);reject(links[8*0x20+8],5);
    put(handle,8,Bits{});REQUIRE(arm() && !test() && state.declined.exchange(0)==6);
    put(handle,8,bit(59));reject(source[0],7);reject(variant[0x28],8);
    REQUIRE(arm());streaming[0x6c]=2;REQUIRE(!invokeIdle(idle,streaming,2));
    REQUIRE(pick()==sam.data && !state.ticket);
    streaming[0x6c]=0;
    for (unsigned i=0;i<200;i++) for (auto target:{Figure::bandit,Figure::fragile,Figure::porter,Figure::sam}) {
        state.request=target;
        REQUIRE(arm() && state.ticket);
        REQUIRE(test()==1 && !state.ticket && !test());
        REQUIRE(state.issuedFor.exchange(0)==state.selections+1);
        REQUIRE(pick()==units[unitIndex(target)]);
        REQUIRE(state.bound==target && !test());
        state.waiting=false;
    }
    puts("PASS  800 one-shot terminal refresh decisions, busy, stale, priority, room and malformed cases");
    auto& v=state.view;
    auto prior=sceneArtReturn;
    static BYTE* actualOwner{};
    static BYTE* actualArt{};
    static unsigned binds{};
    sceneArtReturn=reinterpret_cast<BYTE*>(+[](BYTE* owner,BYTE* data){
        actualOwner=owner;actualArt=data;++binds;
    });
    BYTE actor[16]{};
    put(actor,0,state.sceneClass);
    const auto chooseUnit=[&](Figure f)->Unit& {return f==Figure::fragile?fragile:f==Figure::porter?porter:f==Figure::bandit?bandit:sam;};
    auto bindScene=[&](Unit& input,Unit& expected) {
        const auto priorBinds=binds;
        put(streaming,0x80,handle);streaming[0x68]=2;
        auto camouflage=invokeScene(scene,streaming,actor,input.art,input.data+0x38);
        REQUIRE(binds==priorBinds+1 && actualOwner==actor && actualArt==expected.art && camouflage==expected.data+0x38);
        put(streaming,0x80,inactive);streaming[0x68]=0;
    };
    for (auto kind:{View::cargo,View::costume}) for (auto field:{Figure::sam,Figure::porter,Figure::fragile,Figure::bandit}) {
        state.request=field;auto& fieldUnit=chooseUnit(field);
        REQUIRE(pick()==fieldUnit.data);state.waiting=false;
        for (auto menu:{Figure::sam,Figure::porter,Figure::fragile,Figure::bandit}) {
            const auto now=GetTickCount64();
            v.pulse=(now<<2)|static_cast<unsigned>(kind);
            v.select(kind,menu,now);
            REQUIRE(!test());
            v.intent= v.intent.load()- (Bits(500)<<5);
            if (field==menu) {REQUIRE(!test());v.intent=0;REQUIRE(!test());continue;}
            REQUIRE(test()==1 && !test() && pick()==fieldUnit.data);
            bindScene(fieldUnit,chooseUnit(menu));
            REQUIRE(v.shown()==menu && state.bound==field && state.request==field && !test());
            REQUIRE(!v.claim);
            v.select(View::none,field,now);
            REQUIRE(test()==1 && !test() && pick()==fieldUnit.data);
            bindScene(fieldUnit,fieldUnit);
            REQUIRE(v.shown()==field && !test());
        }
    }
    REQUIRE(v.swaps==24 && v.returned==24 && !v.bindFailure && !v.refused);
    auto ask=[&] {
        const auto now=GetTickCount64();
        v.pulse=(now<<2)|static_cast<unsigned>(View::cargo);
        v.select(View::cargo,Figure::porter,now-600);
        REQUIRE(test()==1 && pick()==bandit.data);
    };
    ask();v.intent=0;bindScene(bandit,bandit);REQUIRE(!test());
    ask();actor[0]^=1;bindScene(bandit,bandit);actor[0]^=1;REQUIRE(v.bindFailure.exchange(0)==1);
    v.intent=0;REQUIRE(!test());
    ask();bindScene(sam,sam);REQUIRE(v.bindFailure.exchange(0)==4);
    v.intent=0;REQUIRE(!test());
    ask();v.pulse=0;bindScene(bandit,bandit);
    v.intent=0;REQUIRE(!test() && !v.alternate);
    state.issuedFor=0;sceneArtReturn=prior;
    const auto afterMenu=state.selections.load();
    puts("PASS  2 menus x 4 field x 4 scene bodies, paired art and camo, debounce, cancellation, stale menus, isolation and exact restoration");
    state.request=Figure::bandit;
    put(variant,0x28,1);REQUIRE(pick()==sam.data);put(variant,0x28,4);
    porter.data[0x20]^=1;REQUIRE(pick()==sam.data);porter.data[0x20]^=1;
    put(bandit.art,0x88,76);REQUIRE(pick()==sam.data);put(bandit.art,0x88,95);
    units[1]=nullptr;REQUIRE(pick()==sam.data);
    REQUIRE(state.rejected==4 && state.selections==afterMenu && !arm());
    state.combined=false;
    puts("PASS  4000 Suit choices, 36000 other types untouched, malformed layouts and 512 original actions");
}
void mockEntity(void* entity,BYTE show,const DWORD* reason) {
    REQUIRE(entity==&tag && reason==&tag);
    result=show;++entityCalls;
}
void mockSlot(const BYTE* slot,BYTE show,DWORD reason) {
    REQUIRE(slot && *slot<=30 && reason==tag);
    result=show;++entityCalls;
}
void mockStep(BYTE* component) {REQUIRE(component);++steps;}
BYTE mockFocus(void* src,int index,BYTE from,BYTE to) {
    REQUIRE(src==&tag && index==7 && from==0 && to==0x21);++focuses;return 23;
}
BYTE mockCreate(void*,int,BYTE,BYTE) {return 0x16;}
BYTE* bindOriginal;
BYTE expectedType;
unsigned bindCalls,secondaryCalls;
void mockBind(BYTE* p,BYTE type) {
    REQUIRE(p==bindOriginal && type==expectedType);
    ++bindCalls;
}
int expectedIndex;
BYTE expectedFirst,expectedReturn;
BYTE mockSecondary(void* p,int index,BYTE first,BYTE last) {
    REQUIRE(p==bindOriginal && index==expectedIndex && first==expectedFirst && last==first+6);
    ++secondaryCalls;
    return expectedReturn;
}
void exercise(BYTE* entity,BYTE* baggage,BYTE* model,BYTE* focus,BYTE* item,BYTE* secondary,BYTE* mainBind,BYTE* parallelBind) {
    state.native={mockEntity,mockSlot,mockStep,mockPart,mockFocus,mockBegin,mockEnd,mockBind};
    auto tick=reinterpret_cast<NativeStep>(model);
    REQUIRE(reinterpret_cast<Focus>(focus)(&tag,7,0,0x21)==23);
    REQUIRE(reinterpret_cast<Focus>(item)(&tag,7,0,0x21)==23);
    REQUIRE(state.menus==2 && focuses==2);
    std::array<BYTE,0xe8> terminal{};
    bindOriginal=terminal.data();
    BYTE menuOwner[8]{};
    put(menuOwner,0,state.sceneClass);
    put(bindOriginal,0x48,menuOwner);
    for (auto value:{0,2,0}) {
        expectedType=BYTE(value);
        reinterpret_cast<BindType>(mainBind)(bindOriginal,expectedType);
        reinterpret_cast<BindType>(parallelBind)(bindOriginal,expectedType);
    }
    REQUIRE(state.sceneBinds==3);
    put(bindOriginal,0x48,uintptr_t(0));
    REQUIRE(bindCalls==6 && state.trace.history[0].exchange(0)==0x131 &&
            state.trace.history[1].exchange(0)==0x131 && !state.trace.unexpected);
    state.native.focus=mockSecondary;
    auto second=reinterpret_cast<Focus>(secondary);
    for (unsigned first:{0x21u,0x27u}) {
        auto& seen=first==0x21?state.trace.create:state.trace.facility;
        expectedFirst=BYTE(first);
        for (unsigned mask=0;mask<64;++mask) {
            seen=0;
            for (unsigned i=0;i<6;++i) terminal[0x20+first+i]=BYTE(mask&(1u<<i)?(i%2?255:0):1+i%4);
            const auto original=terminal;
            expectedIndex=0;
            unsigned visits=0;
            for (unsigned i=0;i<6;++i) if (mask&(1u<<i)) {
                visits|=1u<<i;
                expectedReturn=BYTE(first+i);
                const auto before=secondaryCalls;
                REQUIRE(second(bindOriginal,expectedIndex,expectedFirst,BYTE(first+6))==expectedReturn);
                REQUIRE(secondaryCalls==before+1 && terminal==original);
                REQUIRE(seen==(mask|(unsigned(expectedIndex)<<8)|((first+i)<<16)|(visits<<24)));
                ++expectedIndex;
            }
            REQUIRE((seen>>24)==mask && !state.trace.unexpected);
        }
    }
    expectedIndex=0;
    expectedReturn=0x24;
    const unsigned sample=state.trace.facility;
    REQUIRE(second(bindOriginal,0,0x27,0x2d)==0x24 && state.trace.facility==sample);
    REQUIRE(state.trace.unexpected.exchange(0)==1);
    expectedIndex=-1;
    expectedReturn=0;
    REQUIRE(second(bindOriginal,-1,0x27,0x2d)==0 && state.trace.facility==sample);
    REQUIRE(!state.trace.unexpected);
    RouteTrace bounded{};
    for (unsigned i=0;i<17;++i) bounded.model(1,i%2);
    REQUIRE(bounded.history[1]==0x2121212121212121ULL && bounded.unexpected==1);
    bounded.model(0,100);
    bounded.model(2,0);
    REQUIRE(bounded.history[0]==0 && bounded.unexpected==3);
    puts("PASS  Both model routes, 128 secondary menus, original IDs and fallback preserved");
    state.native.focus=mockCreate;
    for (unsigned mask=0;mask<64;++mask) {
        for (unsigned i=0;i<6;++i) terminal[0x41+i]=BYTE(mask&(1u<<i)?(i%2?5:0):1+i%4);
        const auto original=terminal;
        REQUIRE(reinterpret_cast<Focus>(item)(terminal.data(),4,0,0x21)==0x16);
        REQUIRE(state.createSample==(0x10400u|mask) && terminal==original);
    }
    state.native.focus=mockFocus;
    puts("PASS  64 terminal Create masks, native return and all source bytes preserved");
    for (const bool vest:{false,true}) {
        Dummy d(vest);
        state.enabled=true;state.look=vest?standard:(standard&~bagR)|bagL;state.issues=0;
        setCalls=0;steps=0;state.bodies=0;
        if (vest) put(d.owner,0,state.sceneClass);
        auto sceneBefore=state.sceneTicks.load(),othersBefore=state.otherTicks.load();
        tick(d.component);
        REQUIRE(state.sceneTicks==sceneBefore+unsigned(vest) && state.otherTicks==othersBefore+unsigned(!vest));
        REQUIRE(steps==1 && setCalls==0 && state.bodies==1 && state.issues==0);
        // Observed in Test 6 with every switch off. Slot 27 still showed the lower support.
        d.ctl[27][0x2c]=d.ctl[27][0x2d]=1;
        state.look=gear;tick(d.component);
        for (int n:{1,4,10,17,18,19,20,21,26,27,28,57,58,60}) REQUIRE(!d.ctl[n][0x2d]);
        for (int n:{0,2,3,39,vest?9:12}) REQUIRE(d.ctl[n][0x2d]);
        REQUIRE(!state.mismatch && state.samples.load()>0);
        // Recorded Test 7 startup and last transition. Neither setting
        // of the retired bit may hide the torso or either sleeve.
        for (Bits old:{0x000DFEFFu,0x310DFEFFu,0x010DFEFFu,0x100DFEFFu}) {
            state.look=old;tick(d.component);
            REQUIRE(d.ctl[3][0x2c] && d.ctl[3][0x2d]);
            REQUIRE(bool(d.ctl[21][0x2d])==bool(old&clips));
            REQUIRE(bool(d.ctl[19][0x2d])==bool(old&shoulder));
        }
        // No independent clip, bottle or backpack switch may revive the bracket.
        for (Bits extra:{Bits{},clips,rack,clips|rack}) {
            for (Bits hide:{Bits{},scanner}) for (Bits water:{Bits{},bottle}) {
                state.look=(gear&~(scanner|bottle))|extra|hide|water;
                tick(d.component);
                REQUIRE(bool(d.ctl[60][0x2d])==!hide && bool(d.ctl[21][0x2d])==bool(extra&clips));
                REQUIRE(!state.mismatch);
            }
        }
        state.look=gear;tick(d.component);
        d.ctl[27][0x2d]=1;tick(d.component);REQUIRE((state.mismatch&extended)!=0);
        d.ctl[27][0x2d]=0;
        for (int i=0;i<2048;++i) {
            const Bits look=static_cast<Bits>(i)<<20;
            Looks s;s.porter=look;
            if (!valid(s) || (vest && (look&bagL))) continue;
            state.look=look;
            tick(d.component);
            const auto before=setCalls;
            tick(d.component);
            REQUIRE(before==setCalls && !state.issues.load() && !lockedModel && !state.mismatch);
            for (int n=0;n<61;++n) {
                bool expected=(vest?VestParts:HoodParts)[n].active;
                if (n==1) expected=(look&hood)!=0;
                if (n==4 || (n==9 && !vest)) expected=(look&bagL)!=0;
                if (n==10 || n==57) expected=(look&bagR)!=0;
                if (n==17 || n==18 || n==58) expected=(look&hips)!=0;
                if (n==19) expected=(look&shoulder)!=0;
                if (n==20) expected=(look&arms)!=0;
                if (n==3) expected=true;
                if (n==21) expected=(look&clips)!=0;
                if (n==60) expected=!(look&scanner);
                if (n==26) expected=(look&rack)!=0;
                if (n==27) expected=(look&extended)!=0;
                if (n==28) expected=(look&rack)!=0 && !(look&extended);
                REQUIRE(d.ctl[n][0x2c]==static_cast<BYTE>(expected));
            }
        }
        for (Bits head:{Bits{},hood,porterHat,headset}) for (Bits center:{Bits{},vestSmall,vestLarge})
        for (Bits sides:{Bits{},vestLeft,vestRight,vestLeft|vestRight}) {
            state.look=gear|head|vestRig|center|sides;
            tick(d.component);
            REQUIRE(!state.issues && !state.mismatch && d.ctl[7][0x2d] && d.ctl[58][0x2d]);
            REQUIRE(bool(d.ctl[1][0x2d])==(head==hood) && bool(d.ctl[37][0x2d])==(head==porterHat));
            REQUIRE(bool(d.ctl[38][0x2d])==(head==headset));
            REQUIRE(bool(d.ctl[13][0x2d])==(center==vestLarge) && bool(d.ctl[16][0x2d])==(center==vestSmall));
            REQUIRE(bool(d.ctl[15][0x2d])==bool(sides&vestLeft) && bool(d.ctl[14][0x2d])==bool(sides&vestRight));
            REQUIRE(d.ctl[3][0x2d] && d.ctl[39][0x2d] && d.ctl[vest?9:12][0x2d]);
        }
        REQUIRE(setCalls>0);
        state.look=gear&~bottle;
        invokeEntity(entity,d.component,4,&tag,1,&tag);
        REQUIRE(result==1 && state.signal[4]==2);
        invokeEntity(entity,d.component,1,&tag,1,&tag);
        REQUIRE(result==0 && state.signal[1]==3);
        invokeEntity(entity,d.component,1,&tag,0,&tag);
        REQUIRE(result==0 && state.signal[1]==1);
        setCalls=0;state.look=0;
        put(d.ctl[28],0x28,54);
        tick(d.component);REQUIRE(!setCalls && (state.issues&16));
        put(d.ctl[28],0x28,(vest?VestParts:HoodParts)[28].mesh);
        d.keys[20]^=1;tick(d.component);REQUIRE(!setCalls && (state.issues&4));d.keys[20]^=1;
        put(d.ctl[10],0x18,1);tick(d.component);REQUIRE(!setCalls && (state.issues&8));
        put(d.ctl[10],0x18,0);
        put(d.art,0x50,50);tick(d.component);REQUIRE(!setCalls && (state.issues&1));put(d.art,0x50,76);
        for (int scheme=0;scheme<3;++scheme) {
            state.enabled=scheme!=0;
            if (scheme==1) d.keys[0]^=1;
            if (scheme!=2) {tick(d.component);REQUIRE(!setCalls);}
            const Dummy saved=d;
            for (unsigned n=0;n<25;++n) {
                state.look=n<20?bit(n):(n==20?0:n==21?gear:n==22?arms:n==23?legs:arms|legs);
                for (unsigned id=0;id<23;++id) for (BYTE v:{BYTE(0),BYTE(1)}) {
                    auto expected=scheme==2 && id<19 && (gear&state.look&bit(id))?0:v;
                    auto last=entityCalls;
                    if (id==0) expected=v; // Last reason is native for backpacks.
                    invokeEntity(entity,d.component,id,&tag,v,&tag);
                    REQUIRE(last+1==entityCalls && result==expected);
                    BYTE slot=static_cast<BYTE>(id);
                    expected=scheme==2 && ((slot>=4 && slot<=7 && !(state.look&(slot<6?arms:legs))) ||
                                            (slot==15 && (state.look&spare)) ||
                                            (slot==17 && (state.look&exo)))?0:v;
                    invokeEntity(baggage,d.component,0,&slot,v,reinterpret_cast<const DWORD*>(uintptr_t(tag)));
                    REQUIRE(result==expected && last+2==entityCalls);
                }
            }
            REQUIRE(!std::memcmp(&saved,&d,sizeof d));
            if (scheme==1) d.keys[0]^=1;
        }
    }
    printf("PASS  %u equipment cases, both models, Sam isolation, invalid controllers, both terminal events\n",entityCalls);
    Dummy d(false,true);
    state.enabled=true;state.look=gear;state.issues=0;setCalls=0;
    tick(d.component);REQUIRE(!setCalls && !state.porterActive);
    state.figure=Figure::bandit;
    Dummy porter(false);
    tick(porter.component);REQUIRE(!setCalls && !state.porterActive);
    d.keys[52]=0x506236fc; // normal NPC
    tick(d.component);REQUIRE(!setCalls && !state.porterActive);
    invokeEntity(entity,d.component,1,&tag,1,&tag);REQUIRE(result==1);
    d.keys[52]=BanditParts[52].name;
    state.look=armor::initial|armor::armBelts;
    tick(d.component);REQUIRE(!setCalls && state.porterActive && !state.issues);
    state.look=gear|armor::plates;
    d.keys[31]^=1;tick(d.component);REQUIRE(!setCalls && (state.issues&4));d.keys[31]^=1;
    put(d.art,0x50,76);tick(d.component);REQUIRE(!setCalls && (state.issues&1));
    put(d.art,0x50,95);state.issues=0;
    constexpr const bool* originals[]={Original0,Original1,Original2,Original3};
    for (unsigned idx:{3u,1u,0u,2u,1u}) {
        Session editor;editor.draft.figure=Figure::bandit;
        if (idx==1) {
            editor.current=3;editor.change(1);
            editor.current=4;editor.change(1);editor.current=5;editor.change(1);
        }
        if (idx>=2) editor.action('P');
        if (idx==3) {editor.current=14;editor.change(1);}
        Looks orig=editor.draft;
        REQUIRE(valid(orig));
        d.ctl[36][0x2c]=d.ctl[36][0x2d]=1;
        state.look=orig.visual();
        tick(d.component);
        REQUIRE(!state.mismatch && !state.issues);
        for (int n=0;n<81;++n) REQUIRE(bool(d.ctl[n][0x2d])==(n!=28 && originals[idx][n]));
        orig.customize();orig.banditExperimental=true;orig.bandit|=armor::armBelts;
        state.look=orig.visual();tick(d.component);
        for (int n=0;n<81;++n) REQUIRE(bool(d.ctl[n][0x2d])==originals[idx][n]);
    }
    puts("PASS  One bandit, individual switches reproduce all four known stock sets on 81 controllers");
    unsigned combinations=0;
    for (Bits mask=0;mask<32768;++mask) for (Bits frame:{Bits{},rack,rack|extended})
        for (Bits cargo:{Bits{},arms,legs,arms|legs}) {
        Bits look=((mask&31)<<20)|frame|cargo|gear|(mask&32?armor::armBelts:0u)|
                  (mask&64?armor::collar:0u)|(mask&128?armor::leftBag:0u)|
                  (mask&256?armor::hoodSet:0u)|(mask&512?armor::front:0u)|
                  (mask&1024?armor::hipPlates:0u)|(mask&2048?armor::leftGrenades:0u)|
                  (mask&4096?armor::rightBag:0u)|(mask&8192?armor::rightExtra:0u)|(mask&16384?armor::noTape:0u);
        Looks validLook;validLook.figure=Figure::bandit;validLook.bandit=look;
        if (((mask&256) && (mask&64)) || ((mask&128) && (mask&2048)) || ((mask&4096) && (mask&8192))) {REQUIRE(!valid(validLook));continue;}
        if ((mask&256) && (mask&1)) REQUIRE(!valid(validLook));
        else {
            REQUIRE(valid(validLook) && validLook.visual()==(look&~(arms|legs|armor::armBelts|((mask&8)?0:armor::front))));
            ++combinations;
            state.look=validLook.visual();
            tick(d.component);
            REQUIRE(!d.ctl[28][0x2d]);
            for (BYTE slot=4;slot<=9;++slot) {
                invokeEntity(baggage,d.component,0,&slot,1,reinterpret_cast<const DWORD*>(uintptr_t(tag)));
                REQUIRE(bool(result)==(slot>=8));
            }
        }
        validLook.banditExperimental=true;REQUIRE(valid(validLook));++combinations;
        state.look=validLook.visual();REQUIRE(state.look==look);
        tick(d.component);
        const auto previous=setCalls;
        tick(d.component);REQUIRE(previous==setCalls && !state.issues && !state.mismatch && !lockedModel);
        for (int n=0;n<81;++n) {
            bool on=BanditParts[n].active;
            switch(n) {
                case 49: case 54: case 59: case 80: case 13: case 64: case 18: case 65:
                case 14: case 15: case 58: case 69: case 70: case 17:on=false;break;
                case 27: case 78: case 79:on=mask&1;break;
                case 19: case 20: case 26: case 41:on=(mask&2)!=0;break;
                case 21: case 23: case 43: case 46:on=(mask&4)!=0;break;
                case 25: case 33: case 42: case 48:on=(mask&1024)!=0;break;
                case 22: case 24: case 45: case 47:on=(mask&8)!=0;break;
                case 32: case 44:on=(mask&16)!=0;break;
                case 28:on=(mask&32)!=0;break;
                case 52:on=(mask&64)!=0;break;
                case 56:on=(mask&256)!=0;break;
                case 62:on=(mask&4096)!=0;break;
                case 63:on=(mask&128)!=0;break;
                case 71:on=(mask&8192)!=0;break;
                case 76:on=(mask&2048)!=0;break;
                case 77:on=(mask&512)!=0;break;
                case 29:on=frame!=0;break;
                case 30:on=frame==rack;break;
                case 31:on=(frame&extended)!=0;break;
            }
            if (n>=41 && n<=48 && (mask&16384)) on=false;
            REQUIRE(bool(d.ctl[n][0x2d])==on);
        }
        for (BYTE slot=4;slot<=9;++slot) {
            invokeEntity(baggage,d.component,0,&slot,1,reinterpret_cast<const DWORD*>(uintptr_t(tag)));
            REQUIRE(bool(result)==(slot>=8 || bool(cargo&(slot<6?arms:legs))));
        }
        invokeEntity(entity,d.component,1,&tag,1,&tag);REQUIRE(!result);
    }
    state.figure=Figure::porter;
    REQUIRE(combinations==304128);
    state.figure=Figure::bandit;
    constexpr Bits flags[]={armor::respirator,armor::harness,armor::beltLeft,armor::beltRight,armor::wrist,armor::rearBag,scanner};
    for (bool freeMode:{false,true}) for (int m=0;m<128;++m) {
        Session edit;edit.draft.figure=Figure::bandit;edit.draft.banditExperimental=freeMode;
        edit.action('G');
        for (int i=0;i<7;++i) {
            edit.current=edit.start(2)+i;
            REQUIRE(edit.entry(edit.current).mask==flags[i]);
            if (m&(1<<i)) edit.change(1);
        }
        state.look=edit.draft.visual();tick(d.component);
        auto on=[&](int i){return d.ctl[i][0x2d]!=0;};
        REQUIRE(on(0) && on(51) && on(59)!=on(84) && on(59)==on(49) && !state.issues && !state.mismatch);
        REQUIRE(on(49)==bool(m&1) && on(54)==on(49));
        REQUIRE(on(80)==bool(m&2) && on(58)==on(80));
        REQUIRE(on(14)==on(70) && on(15)==on(69));
        REQUIRE(on(70)==bool(m&4) && on(69)==bool(m&8));
        REQUIRE(on(18)==bool(m&16) && on(65)==on(18));
        REQUIRE(on(13)==bool(m&32) && on(64)==on(13));
        invokeEntity(entity,d.component,1,&tag,1,&tag);
        REQUIRE(on(17)==bool(m&64) && on(17)==bool(result));
        int scannerCount=0;
        for (int i=0;i<edit.count();++i) scannerCount+=edit.entry(i).mask==scanner;
        REQUIRE(scannerCount==1);
    }
    state.look=gear;put(d.art,0x50,81);tick(d.component);
    REQUIRE(d.ctl[59][0x2d] && d.ctl[54][0x2d] && state.mismatch==armor::respirator);
    put(d.art,0x50,95);d.ctl[81][0x2d]=0;tick(d.component);
    REQUIRE(d.ctl[49][0x2d] && !d.ctl[84][0x2d]);
    d.ctl[81][0x2d]=1;tick(d.component);
    REQUIRE(!d.ctl[59][0x2d] && d.ctl[84][0x2d] && !state.mismatch);
    BYTE owner2[256]{},model2[256]{};
    put(owner2,0xc8,model2);put(model2,0x48,owner2);put(model2,0x58,13);put(model2,0x60,model2);
    put(d.ctl[84],8,owner2);put(d.ctl[81],8,owner2);
    state.look=armor::initial;tick(d.component);REQUIRE(state.faceStatus==5 && !d.ctl[84][0x2d]);
    state.look=gear;tick(d.component);REQUIRE(state.faceStatus==6 && d.ctl[84][0x2d]);
    put(d.ctl[84],0x28,13);tick(d.component);REQUIRE(state.faceStatus==3 && d.ctl[59][0x2d]);
    put(d.ctl[84],0x28,2);tick(d.component);REQUIRE(state.faceStatus==6 && !d.ctl[59][0x2d]);
    puts("PASS  256 detail combinations including paired Odradek and mount, mask and bag");
    state.figure=Figure::porter;
    printf("PASS  %u Bandit mode and part combinations, cargo lock, belts and base suit\n",combinations);
}
void exerciseSamFeet() {
    auto& v=state.view;
    auto combined=state.combined;
    const Figure bound=state.bound;
    const auto enabled=state.enabled.load();
    Dummy d(false);
    put(d.owner,0,state.sceneClass);put(d.art,0x50,164);put(d.resource,0x88,164);put(d.model,0x58,53);
    DWORD names[164]{};
    put(d.resource,0x90,names);
    names[17]=0x7b853be6;names[18]=0x0c496803;names[19]=0x6d95b8dd;
    d.ctl[18][0x2c]=d.ctl[18][0x2d]=1;
    constexpr DWORD feet[]{0x4ecb5641,0x75fafed9,0x49dc8691,0x72ed2e09};
    for (int i=24;i<28;++i) {
        names[i]=feet[i-24];put(d.part[i],0xd0,names[i]);
        put(d.ctl[i],0x10,d.ctl[18]);put(d.ctl[i],0x28,i);
    }
    state.enabled=true;state.combined=true;
    const auto now=GetTickCount64();
    v.select(View::costume,Figure::sam,now);
    v.pulse=(now<<2)|unsigned(View::costume);
    v.alternate=GameView::code(Figure::sam);
    auto tick=[&] {onModel(d.component);};
    for (auto actor:{Figure::porter,Figure::bandit,Figure::fragile}) {
        state.bound=actor;
        for (int active=15;active>=0;--active) {
            for(int j=0;j<4;++j) d.ctl[24+j][0x2c]=d.ctl[24+j][0x2d]=BYTE((active>>j)&1);
            auto before=setCalls;
            put(d.owner,0,uintptr_t(0));tick();put(d.owner,0,state.sceneClass);
            v.pulse=(now<<2)|unsigned(View::cargo);tick();v.pulse=(now<<2)|unsigned(View::costume);
            names[27]^=1;tick();names[27]^=1;
            v.alternate=0;tick();v.alternate=GameView::code(Figure::sam);
            REQUIRE(setCalls==before);
            tick();tick();
            REQUIRE(setCalls==before+(active?0u:2u));
            for(int j=0;j<4;++j) REQUIRE(d.ctl[24+j][0x2d]==(((active?active:9)>>j)&1));
        }
    }
    REQUIRE(v.samFeet==1 && !lockedModel);
    v.samFeet=0;v.alternate=0;v.pulse=0;v.intent=0;
    state.enabled=enabled;state.combined=combined;state.bound=bound;
    puts("PASS  48 native Sam foot combinations from three NPCs, unchanged field, cargo and incomplete previews");
}
void exercisePack(BYTE* parent,BYTE* equipment,BYTE* slotCall) {
    const auto saved=state.native;
    const bool combined=state.combined;
    const auto oldLookup=state.cylinder.lookup;
    Bits oldLooks[3]{};
    for (unsigned i=0;i<3;++i) oldLooks[i]=state.privateLook[i].load();
    state.enabled=true;state.combined=true;
    static DWORD attached=0x2cd5c102,finalKey=0x4f95cc78;
    static unsigned requests;
    state.native.entity=[](void* obj,BYTE visible,const DWORD* key) {
        REQUIRE(obj==&tag && (key==&attached || key==&finalKey));
        const unsigned mask=key==&attached?1u:4u;
        requests=visible?requests&~mask:requests|mask;
        result=visible;
    };
    static BYTE entity[0x100]{},component[0x300]{};
    state.cylinder.lookup=[](BYTE* list,const BYTE* type)->BYTE*{
        REQUIRE(list==entity+0xa0 && type==state.cylinder.type);
        return component;
    };
    put(component,0x48,entity);
    for (int mode=0;mode<4;++mode) {
        Dummy d(false,mode==1);
        if (mode==2) {
            put(d.resource,0x88,77);d.keys[0]=0x6d95b8dd;d.keys[3]=0x67d79dff;d.keys[7]=0x7b853be6;
            d.keys[10]=0x2270e1a8;d.keys[32]=0x6637cc;d.keys[60]=0x5962629c;d.keys[61]=0x7436294f;
        }
        if (mode==3) put(d.resource,0x88,164); // Sam
        BYTE manager[0xd00]{},slot=4;
        put(manager,0x48,d.owner);put(manager,0xb78,d.owner);put(manager,0x58,entity+0x20);
        auto tick=[&]{invokeEntity(slotCall,manager,0,&slot,1,reinterpret_cast<const DWORD*>(uintptr_t(tag)));};
        for (bool hidden:{false,true}) {
            for (auto& bits:state.privateLook) bits=hidden?gear:0;
            for (unsigned id=0;id<19;++id) for (BYTE a:{BYTE(0),BYTE(1)}) for (BYTE b:{BYTE(0),BYTE(1)}) {
                const bool hide=hidden && mode!=3 && (gear&bit(id));
                requests=8;
                invokeEntity(parent,manager,id,&tag,a,&attached);
                REQUIRE(result==(a && !(hide && !id)));
                invokeEntity(equipment,manager,id,&tag,b,&finalKey);
                REQUIRE(result==(b && !(hide && id)));
                REQUIRE((requests&8) && bool(requests&5)==(!a || !b || hide));
                if (!id) {
                    requests|=2; // DS2's separate equipment condition.
                    requests&=~3u; // Drop clears only the attachment and the second condition.
                    REQUIRE(requests==(b?8u:12u));
                }
            }
        }
        Dummy cylinder(false);
        put(cylinder.art,0x50,3);put(cylinder.resource,0x88,3);put(cylinder.model,0x58,3);
        put(component,0x2b8,cylinder.owner);
        constexpr DWORD keys[]{0x6f9932b4,0x2c0e9d2b,0x0d5d4878};
        for (int i=0;i<3;++i) {
            cylinder.keys[i]=keys[i];put(cylinder.part[i],0xd0,keys[i]);put(cylinder.ctl[i],0x28,i);
        }
        auto set=[&](unsigned mask) {
            for (int i=0;i<3;++i) cylinder.ctl[i][0x2c]=cylinder.ctl[i][0x2d]=BYTE((mask>>i)&1u);
        };
        auto read=[&]{unsigned mask=0;for (int i=0;i<3;++i) mask|=unsigned(cylinder.ctl[i][0x2c])<<i;return mask;};
        auto wear=[&](bool drop){
            manager[0xc2b]=BYTE(drop);component[0x214]=BYTE(!drop);
            put(cylinder.owner,0x80,drop?d.owner:entity);
        };
        for (unsigned mask=0;mask<8;++mask) {
            set(mask);wear(false);tick();REQUIRE(read()==mask);
            wear(true);
            invokeEntity(parent,manager,0,&tag,1,&attached);REQUIRE(result);
            tick();REQUIRE(read()==(mode==3?mask:0));
            auto calls=setCalls;tick();tick();REQUIRE(calls==setCalls);
            wear(false);tick();REQUIRE(read()==mask && !state.cylinder.hidden);
        }
        wear(true);set(5);
        put(d.owner,0,state.sceneClass);tick();REQUIRE(read()==5);
        put(d.owner,0,uintptr_t(0));component[0x214]=1;tick();REQUIRE(read()==5);
        component[0x214]=0;put(cylinder.owner,0x80,entity);tick();REQUIRE(read()==5);
        wear(true);cylinder.keys[2]^=1;tick();REQUIRE(read()==5);
        cylinder.keys[2]^=1;put(cylinder.ctl[2],0x28,1);tick();REQUIRE(read()==5);
        put(cylinder.ctl[2],0x28,2);tick();REQUIRE(read()==(mode==3?5u:0u));
        put(d.resource,0x88,164);tick();REQUIRE(read()==5 && !state.cylinder.hidden);
        if (mode==0) {
            put(d.resource,0x88,76);tick();REQUIRE(!read());
            BYTE replacement[3][0x30]{};
            std::memcpy(replacement,cylinder.ctl,sizeof replacement);
            put(cylinder.art,0x58,replacement[0]);
            wear(false);tick();REQUIRE(!state.cylinder.hidden);
            for (auto& controller:replacement) REQUIRE(!controller[0x2c]);
        }
    }
    state.cylinder.lookup=oldLookup;state.cylinder.report=0;
    for (unsigned i=0;i<3;++i) state.privateLook[i]=oldLooks[i];
    state.combined=combined;state.native=saved;
    puts("PASS  Attachment vs final reasons, drop cleanup, 32 cylinder masks, scene isolation, Sam restore and invalid layouts");
}
void silent(const char*) noexcept {}
void testPairsAndWear() {
    const auto saved=state.native;
    state.native.entity=mockEntity;state.native.slot=mockSlot;
    state.native.begin=mockBegin;state.native.end=mockEnd;state.native.step=mockStep;
    static BYTE* blocked{};
    state.native.part=[](BYTE* c,BYTE show){
        REQUIRE(lockedModel);
        if (blocked==c) return;
        c[0x2c]=c[0x2d]=show;
        int n{};std::memcpy(&n,c+0x18,4);
        if (n) {REQUIRE(n==1);c[0x30+0x2d]=show && c[0x30+0x2c];}
        ++setCalls;
    };
    constexpr DWORD hashes[6][2]={{0x58278006,0x3b68948c},{0x0639ad23,0x6f4ef177},
        {0x74522e20,0x1d257274},{0x20984acb,0x49ef169f},{0x52f3c9c8,0x3b84959c},{0x41a33a3c,0x28d46668}};
    for (bool bandit:{false,true}) {
        Dummy d(false,bandit);
        const int root=bandit?81:61, count=bandit?95:76;
        const auto index=[&](int i){return bandit?(i?83+2*i:82):64+2*i;};
        BYTE owner[0x100]{},model[0x100]{},*kids[6]{};
        put(owner,0xc8,model);put(model,0x48,owner);put(model,0x60,model);put(model,0x58,count-root-1);
        d.keys[root]=0x29c63061;put(d.ctl[root],8,owner);put(d.ctl[root],0x10,d.ctl[bandit?35:40]);
        d.ctl[root][0x2c]=d.ctl[root][0x2d]=1;
        const int mask=bandit?84:62;
        for (int j=mask;j<=(bandit?84:63);++j) {
            put(d.ctl[j],8,owner);put(d.ctl[j],0x28,j-root-1);d.ctl[j][0x2c]=d.ctl[j][0x2d]=1;
        }
        for (int i=0;i<6;++i) {
            auto slot=index(i);
            kids[i]=d.ctl[slot+1];put(d.ctl[slot],0x20,kids+i);put(d.ctl[slot],0x18,1);
            for (int j=0;j<2;++j) {
                auto k=slot+j;
                d.keys[k]=hashes[i][j];put(d.part[k],0xd0,d.keys[k]);put(d.ctl[k],0,d.part[k]);
                put(d.ctl[k],8,owner);put(d.ctl[k],0x10,d.ctl[j?slot:root]);put(d.ctl[k],0x28,k-root-1);
                d.ctl[k][0x2c]=d.ctl[k][0x2d]=(i==0);
            }
        }
        auto set=[&](int target){return selectFace(d.ctl[0],d.keys,bandit,count,target);};
        auto check=[&](int who){
            REQUIRE(!lockedModel);
            for(int i=0;i<6;++i) for(int j=0;j<2;++j) {
                auto c=d.ctl[index(i)+j];REQUIRE(c[0x2c]==(i==who) && c[0x2d]==(i==who));
            }
        };
        REQUIRE(set(0)==1);
        const auto start=setCalls;
        REQUIRE(set(6)==2);
        d.keys[index(4)]^=1;REQUIRE(set(4)==5);d.keys[index(4)]^=1;
        kids[3]=d.ctl[mask];REQUIRE(set(2)==6);kids[3]=d.ctl[index(3)+1];
        put(d.ctl[index(2)],8,d.owner);REQUIRE(set(2)==5);put(d.ctl[index(2)],8,owner);
        put(d.ctl[index(2)],0x28,mask-root-1);REQUIRE(set(2)==5);put(d.ctl[index(2)],0x28,index(2)-root-1);
        REQUIRE(start==setCalls);check(0);
        blocked=kids[4];REQUIRE(set(4)==7);blocked=nullptr;check(0);
        for(int i=0;i<6;++i) for(int j=0;j<6;++j) {
            REQUIRE(set(i)==1 && set(j)==1);check(j);
            const auto calls=setCalls;REQUIRE(set(j)==1 && calls==setCalls);
            REQUIRE(d.ctl[mask][0x2c] && d.ctl[mask][0x2d]);
        }
        Looks look;look.figure=bandit?Figure::bandit:Figure::porter;
        look.currentLook()=(gear&~scanner)|rack|extended|faceBits(3);
        state.choose(look);state.bound=look.figure;
        auto& w=state.worn[bandit];w.enabled=true;
        BYTE slot=4;
        auto tick=[&]{onSlot(&slot,1,tag,d.component);};
        auto signal=[&](int id,BYTE show=1){onEntity(&tag,show,&tag,(uintptr_t(d.component)<<8)|id);};
        auto out=[&]{return w.apply(look.visual(),state.selections.load());};
        tick();signal(0);REQUIRE(result);signal(1);signal(3);tick();REQUIRE(w.stable==5 && out()==look.visual());
        signal(1);tick();tick();REQUIRE(w.stable==5);
        signal(1);signal(3);tick();REQUIRE(out()==look.visual());
        signal(1);signal(3);tick();REQUIRE(out()==(look.visual()&~(rack|extended)));
        signal(0);signal(1,0);signal(3);tick();REQUIRE(out()==look.visual());
        signal(0);signal(3);tick();REQUIRE(out()==(look.visual()|scanner));
        REQUIRE(w.apply(look.visual(),state.selections.load()+1)==look.visual());
        signal(3);tick();signal(3);tick();REQUIRE(out()==(gear|faceBits(3)));
        onModel(d.component);check(3);REQUIRE((state.pairReport[0].load()&0xff)==0x41);
        const int frame=bandit?29:27;
        REQUIRE(!d.ctl[frame][0x2d]);
        put(d.owner,0,state.sceneClass);signal(0);signal(1);signal(3);tick();REQUIRE(!w.pending);
        onModel(d.component);check(3);REQUIRE(d.ctl[frame][0x2d]);
        put(d.owner,0,uintptr_t(0));signal(0);signal(1);signal(3);tick();REQUIRE(out()==look.visual());
        w.begin(w.serial.load()+1);REQUIRE(!w.stable);w.enabled=false;w.stable=15;REQUIRE(out()==look.visual());w.stable=0;
    }
    state.native=saved;
    puts("PASS  72 face/eye changes, readback, mask isolation, corrupt graphs, rollback, two-pass equipment removal and scene isolation");
}

void exerciseView(BYTE* equipment,BYTE* cargo,ViewTick cargoMenu,ViewTick costumeMenu) {
    auto& v=state.view;
    const auto orig=state.native;
    REQUIRE(v.enabled && state.enabled && !v.draft);
    state.rejected=0;state.combined=true;state.waiting=false;state.ticket=0;
    static unsigned menuCalls{},slotCalls{};
    static DWORD reason=0x19b2eb39;
    static DWORD group=0x2fdde102;
    const auto sample=[](BYTE* instance,float delta) {
        REQUIRE(instance && delta==.125f);++menuCalls;
    };
    v.step[0]=sample;v.step[1]=sample;
    state.native.entity=[](void* item,BYTE show,const DWORD* key) {
        REQUIRE(item==&tag && key==&reason);result=show;++slotCalls;
    };
    v.children=[](const BYTE* item,BYTE show,DWORD key) {
        REQUIRE(item==reinterpret_cast<const BYTE*>(&tag) && key==group);result=show;++slotCalls;
    };
    BYTE menuObject[16]{};
    cargoMenu(menuObject,.125f);REQUIRE(!v.pulse && menuCalls==1);
    for (auto source:{View::cargo,View::costume}) for (bool bandit:{false,true}) {
        put(menuObject,0,v.menuClass[static_cast<unsigned>(source)-1]);
        auto pulse=[&] {
            (source==View::cargo?cargoMenu:costumeMenu)(menuObject,.125f);
            REQUIRE(v.recent(GetTickCount64())==source);
        };
        const auto oldCount=menuCalls;
        pulse();REQUIRE(menuCalls==oldCount+1);
        Looks baseLook;baseLook.figure=bandit?Figure::bandit:Figure::porter;
        state.choose(baseLook);state.bound=baseLook.figure;
        Dummy previewBody(false,bandit),player(false,bandit);
        put(previewBody.owner,0,state.sceneClass);
        put(previewBody.component,0,v.equipmentClass);
        Menu ui;ui.log=silent;ui.data={baseLook,baseLook,baseLook};
        v.terminalFrame=v.frames[1].load();
        ui.startView(GetTickCount64());REQUIRE(!ui.usingGame());
        pulse();
        state.waiting=true;REQUIRE(!ui.readyForOutfit(GetTickCount64()));state.waiting=false;
        ui.startView(GetTickCount64());REQUIRE(ui.usingGame()==(source==View::costume));
        // Regular cargo and stale costume ticks must leave all native slots untouched.
        if (source==View::cargo) {
            REQUIRE(!ui.usingGame() && !v.draft && !v.intent);
            invokeMenuSlot(equipment,previewBody.component,1,&tag,1,&reason);
            REQUIRE(result==1);
            invokeMenuSlot(cargo,previewBody.component,0,&tag,1,reinterpret_cast<const DWORD*>(uintptr_t(group)));
            REQUIRE(result==1);continue;
        }
        ui.publish();
        REQUIRE(ui.usingGame() && v.current(bandit) && !v.current(!bandit));
        for (auto dims:{std::pair{1280,720},{1920,1080},{2560,1440},{3840,2160},{3440,1440}}) {
            auto box=fit(dims.first,dims.second);
            REQUIRE(box.x>=8 && box.x+box.w<=dims.first/2 && std::abs(box.w-MulDiv(box.h,width,height))<=1);
        }
        auto item=[&](BYTE* owner,unsigned id,BYTE show=1) {
            auto n=slotCalls;invokeMenuSlot(equipment,owner,id,&tag,show,&reason);
            REQUIRE(slotCalls==n+1);return result;
        };
        auto packages=[&](BYTE* owner,BYTE show=1) {
            auto n=slotCalls;invokeMenuSlot(cargo,owner,0,&tag,show,reinterpret_cast<const DWORD*>(uintptr_t(group)));
            REQUIRE(slotCalls==n+1);return result;
        };
        auto m=previewBody.component;
        auto saved=state.appearance(bandit);
        ui.key('G');
        REQUIRE(ui.data.draft.visual()==gear && saved==state.appearance(bandit));
        REQUIRE(v.current(bandit) && !packages(m) && packages(player.component));
        for (unsigned i=0;i<19;++i) {
            REQUIRE(!item(m,i) && !item(m,i,0) && item(player.component,i));
        }
        REQUIRE(v.parts==0x7ffff && item(m,19) && !packages(m,0));
        reason^=1;group^=1;REQUIRE(item(m,1) && packages(m));reason^=1;group^=1;
        previewBody.keys[0]^=1;REQUIRE(item(m,1) && packages(m));previewBody.keys[0]^=1;
        put(previewBody.owner,0,uintptr_t(1));REQUIRE(item(m,1) && packages(m));put(previewBody.owner,0,state.sceneClass);
        state.lastType[1]=2;REQUIRE(item(m,1) && packages(m));state.lastType[1]=0;
        state.ticket=1;REQUIRE(item(m,1) && packages(m));state.ticket=0;
        state.waiting=true;REQUIRE(item(m,1) && packages(m));state.waiting=false;
        const unsigned before=v.updates;
        onModel(m);onModel(player.component);
        const unsigned slot=bandit?17:60;
        REQUIRE(v.updates==before+1 && v.latest==gear && !previewBody.ctl[slot][0x2d] && player.ctl[slot][0x2d]);
        ui.key('R');onModel(m);REQUIRE(item(m,1) && !item(m,1,0) && previewBody.ctl[slot][0x2d]);
        ui.key('G');
        const auto priorDraft=ui.data.draft;
        for (int k:{int('V'),int('K'),VK_F8}) {
            ui.key(k);REQUIRE(ui.data.draft==priorDraft && ui.usingGame() && v.draft && !packages(m));
        }
        ui.click(224,35);ui.click(335,35);
        REQUIRE(ui.data.draft==priorDraft && ui.usingGame() && !packages(m));
        auto anchor=fit(1920,1080);
        const auto originalTarget=state.request.load();
        ui.key(VK_RIGHT);REQUIRE(ui.data.deferred() && v.intent && v.held);
        REQUIRE(!packages(m) && !item(m,1));
        ui.checkView(GetTickCount64()+2000);REQUIRE(ui.usingGame());
        REQUIRE(state.request.load()==originalTarget);
        for (int n=0;n<24;++n) {
            auto box=fit(1920,1080);
            REQUIRE(ui.usingGame() && box.x==anchor.x && box.w==anchor.w && box.h==anchor.h);
            ui.key(VK_RIGHT);
        }
        // Four bodies now. Choose the other local-capable NPC, never Sam.
        ui.key(VK_RIGHT);ui.key('G');REQUIRE(v.draft && !packages(m));
        REQUIRE(v.held);
        ui.key('V');REQUIRE(v.held && v.intent && !packages(m));
        ui.key(VK_ESCAPE);onModel(m);
        REQUIRE(!v.draft && !v.held && !v.intent && !ui.usingGame() && item(m,1) && packages(m));
        REQUIRE(v.normalGear==2 && v.normalCargo==1 && ui.reportAt);
        ui.afterView(ui.reportAt);REQUIRE(!ui.reportAt);
        REQUIRE(previewBody.ctl[slot][0x2d] && state.appearance(bandit)==saved);
        pulse();ui.startView(GetTickCount64());ui.publish();
        ui.key('G');ui.file=nullptr;ui.key(VK_RETURN);
        REQUIRE(ui.ioError && ui.usingGame() && !packages(m) && state.appearance(bandit)==saved);
        auto path=fs::absolute("view-test-"+std::to_string(GetCurrentProcessId())+".ini");
        REQUIRE(!fs::exists(path));ui.file=path.c_str();
        ui.key(VK_RETURN);
        Looks stored;
        REQUIRE(!ui.ioError && readLooks(ui.file,stored) && stored.visual()==gear);
        REQUIRE(!v.draft && item(m,1) && packages(m) && state.appearance(bandit)==gear && !state.ticket);
        REQUIRE(fs::remove(path));
        ui.file=nullptr;
        pulse();ui.startView(GetTickCount64());ui.publish();
        ui.checkView(GetTickCount64()+1801);REQUIRE(!v.draft && !ui.usingGame());
        pulse();ui.startView(GetTickCount64());ui.publish();
        ui.checkBy=0;ui.checkView(GetTickCount64());REQUIRE(v.draft && ui.usingGame() && ui.late);
        pulse();state.bound=Figure::sam;ui.startView(GetTickCount64());REQUIRE(ui.usingGame());ui.key(VK_ESCAPE);
    }
    {
        constexpr auto f=Figure::fragile;
        Looks baseLook;baseLook.figure=f;state.choose(baseLook);state.bound=f;
        Dummy scene(false),field(false);
        auto prepare=[](Dummy& d) {
            put(d.resource,0x88,77);put(d.art,0x50,77);put(d.model,0x58,32);
            const DWORD keys[]={0x6d95b8dd,0x37d113d0,0x7ae92fa8,0x67d79dff,0x2715b201,0x003fc664,
                0x46135d90,0x7b853be6,0x0cb2d927,0x025fdbb7,0x2270e1a8,0x28a39102,0x045a9cf56,0x1ab6690a,0x6cc6df42};
            for (int i=0;i<62;++i) {
                if (i<15) d.keys[i]=keys[i];
                if (i==32) d.keys[i]=0x006637cc;
                if (i==60) d.keys[i]=0x5962629c;
                if (i==61) d.keys[i]=0x7436294f;
                put(d.part[i],0xd0,d.keys[i]);
                put(d.ctl[i],0x28,i==7 || i>=33?-1:i>7?i-1:i);
                d.ctl[i][0x2c]=d.ctl[i][0x2d]=i<33 && i!=6 && i!=8 && i!=9 && i!=11 && i!=14 && i!=32;
            }
            put(d.ctl[4],0x10,d.ctl[3]);put(d.ctl[5],0x10,d.ctl[3]);put(d.ctl[12],0x10,d.ctl[11]);
            put(d.ctl[62],0x10,d.ctl[7]);d.ctl[62][0x2d]=1;
            d.keys[63]=0x14aaa35d;d.keys[64]=0x2178f8ec;
            for (int i:{63,64}) d.ctl[i][0x2c]=d.ctl[i][0x2d]=1;
        };
        prepare(scene);prepare(field);
        BYTE* sceneChild=scene.ctl[12];BYTE* fieldChild=field.ctl[12];
        put(scene.ctl[11],0x18,1);put(scene.ctl[11],0x20,&sceneChild);scene.ctl[12][0x2d]=0;
        put(field.ctl[11],0x18,1);put(field.ctl[11],0x20,&fieldChild);field.ctl[12][0x2d]=0;
        put(scene.owner,0,state.sceneClass);put(scene.component,0,v.equipmentClass);
        for (auto mode:{View::costume,View::cargo}) {
            v.pulse=(GetTickCount64()<<2)|static_cast<unsigned>(mode);
            scene.ctl[12][0x2d]=1;
            const auto before=setCalls;
            v.draft=GameView::encode(mode,baseLook);onModel(scene.component);
            REQUIRE(!v.failures && !scene.ctl[12][0x2d] && setCalls>before);
            const auto repaired=setCalls;onModel(scene.component);REQUIRE(setCalls==repaired);
            for (unsigned mask=0;mask<64;++mask) {
                if ((mask&32) && !(mask&2)) continue;
                // Test 23 permitted every combination. A hidden collar must take
                // priority over an open shirt when reading a saved outfit.
                const auto targetMask=(mask&16)?(mask&~1u):mask;
                Looks previous=baseLook;previous.fragile=gear|(Bits(mask)<<20);
                REQUIRE(previous.visual()==(gear|(Bits(targetMask)<<20)));
                Session s;s.draft=s.saved=s.running=baseLook;
                REQUIRE(s.count()==6 && s.pageCount()==1 && !wcscmp(s.label(0),L"Fragile"));
                REQUIRE(!wcscmp(s.label(5),L"Sichtbar"));
                for (int i=1;i<=5;++i) if ((mask^8)&(1u<<(i==4?2:i==3?3:i-1))) {s.current=i;s.change(i==2 && (mask&32)?-1:1);}
                REQUIRE(!wcscmp(s.label(2),mask&32?L"Ohne · Variante 2":mask&2?L"Ohne · Variante 1":L"Handschuhe"));
                s.current=2;const auto original=s.draft;s.change(1);s.change(-1);REQUIRE(s.draft==original);
                REQUIRE(!wcscmp(s.label(5),mask&16?L"Ausgeblendet":L"Sichtbar"));
                REQUIRE(valid(s.draft) && s.draft.visual()==previous.visual() && s.draft.porter==baseLook.porter);
                v.draft=GameView::encode(mode,s.draft);
                REQUIRE(v.current(f) && !v.current(false) && !v.current(true));
                onModel(scene.component);onModel(field.component);
                REQUIRE(!v.failures && v.observedBody==4 && v.latest==s.draft.visual());
                for (int i:{0,2,8,9,1,13,6,32,11,14}) {
                    bool expect=i==14?bool(mask&32):i==6?((mask&34)==2):(mask&16) && (i==2 || i==8)?false:i==11?bool(mask&4):i==0 || i==2?!(targetMask&1):i==8 || i==9?bool(targetMask&1):
                        i==13 || i==32?(mask&8) && (bool(mask&2)==(i==32)):i==1?!(mask&2):bool(mask&2);
                    REQUIRE(bool(scene.ctl[i][0x2d])==expect);
                }
                REQUIRE(bool(scene.ctl[12][0x2d])==bool(mask&4));
                REQUIRE(state.sampledFigure==f && state.hairState==0x7ff);
                REQUIRE(field.ctl[2][0x2d] && !field.ctl[8][0x2d]);
                REQUIRE(field.ctl[0][0x2d] && !field.ctl[9][0x2d] && !field.ctl[11][0x2d]);
                for (int i:{3,4,5,7,10,62}) REQUIRE(scene.ctl[i][0x2d]);
                for (unsigned slot=0;slot<19;++slot) {
                    invokeMenuSlot(equipment,scene.component,slot,&tag,1,&reason);REQUIRE(!result);
                }
                invokeMenuSlot(cargo,scene.component,0,&tag,1,reinterpret_cast<const DWORD*>(uintptr_t(group)));REQUIRE(!result);
                s.saved=s.draft;s.action('R');REQUIRE(s.draft.visual()==story::initial);
                s.action('M');REQUIRE(s.draft==s.saved);s.action('G');REQUIRE(s.draft.visual()==story::basic && !wcscmp(s.label(5),L"Ausgeblendet"));
                s.current=1;s.change(1);REQUIRE((s.draft.visual()&(story::relaxed|story::hideCollar))==story::relaxed);
                s.current=5;s.change(1);REQUIRE(s.draft.visual()==story::basic);
                s.draft=previous;s.current=5;s.change(1);
                REQUIRE(!(s.draft.fragile&story::relaxed) || !(s.draft.fragile&story::hideCollar));
            }
            const auto n=setCalls;
            v.draft=0;scene.keys[61]^=1;onModel(scene.component);REQUIRE(setCalls==n);
            scene.keys[61]^=1;
            state.issues=0;sceneChild=scene.ctl[10];onModel(scene.component);
            REQUIRE(setCalls==n && (state.issues.exchange(0)&8));sceneChild=scene.ctl[12];
            onModel(scene.component);REQUIRE(setCalls>n && scene.ctl[0][0x2d] && scene.ctl[2][0x2d]);
        }
        v.observedBody=0;
        puts("PASS  Fragile, 2 menus x 48 saved combinations, closed neckline without collar, paired layers, face and footwear, player and equipment isolation");
    }
    {
        auto& back=state.terminal.back;
        const auto oldCancel=back.cancel;const auto oldRoot=back.rootSlot;
        BYTE menu[256]{},uiRegistryMock[0x19c0]{},manager[0x140]{},slot[8]{},root[8]{};
        put(menu,0,v.menuClass[1]);put(menu,0xb0,manager);
        put(root,0,slot);put(slot,0,uiRegistryMock);put(uiRegistryMock,0x19b8,manager);
        manager[0x66]=manager[0x32]=0x2e;manager[0x30]=0x14;manager[0x50]=2;
        static unsigned calls{};static BYTE* expected;
        expected=menu;
        back.rootSlot=root;back.cancel=[](BYTE* m){REQUIRE(m==expected);++calls;};
        state.ticket=0;v.claim=0;v.alternate=0;v.draft=0;v.intent=0;
        Menu form;form.viaTerminal=true;form.terminalVisit=back.visit;
        form.view=View::costume;
        auto step=[&]{costumeMenu(menu,.125f);};
        auto arm=[&]{
            v.terminalFrame=v.frames[1].load();step();
            const auto now=GetTickCount64();const auto id=form.exitOwner(true,now);
            REQUIRE(id && !form.exitOwner(false,now) && !form.exitOwner(true,now+501));
            form.viaTerminal=false;REQUIRE(!form.exitOwner(true,now));form.viaTerminal=true;
            form.view=View::cargo;REQUIRE(!form.exitOwner(true,now));form.view=View::costume;
            REQUIRE(!form.show(nullptr,form.terminalVisit+1));
            REQUIRE(back.request(id,now) && !back.request(id,now));
        };
        {
            Menu parked;parked.log=silent;parked.view=View::costume;parked.data.draft.porter=gear|faceBits(4);
            state.lastType[0]=0;state.lastType[1]=0;
            const auto draft=parked.data.draft;
            step();parked.suspend();
            using Resume=Menu::Resume;
            REQUIRE(parked.suspended && parked.checkResume(GetTickCount64()+60000,false)==Resume::wait);
            REQUIRE(parked.checkResume(GetTickCount64(),true)==Resume::wait);
            step();REQUIRE(parked.checkResume(GetTickCount64(),true)==Resume::restore && parked.data.draft==draft);
            REQUIRE(parked.checkResume(GetTickCount64()+2400,true)==Resume::discard);
            back.invalidate();REQUIRE(parked.checkResume(GetTickCount64(),false)==Resume::discard);
            form.terminalVisit=back.visit;
        }
        puts("PASS  Alt-Tab retains the draft, waits for fresh outfit ticks and rejects expired or changed pages");
        arm();step();step();REQUIRE(calls==1 && !back.pending && back.result.exchange(0)==1);
        REQUIRE(back.covering(GetTickCount64()) && !back.covering(GetTickCount64()+560) && !back.fadeUntil);
        arm();state.ticket=1;step();state.ticket=0;v.alternate=1;step();v.alternate=0;v.claim=1;step();v.claim=0;
        REQUIRE(calls==1 && back.pending);step();step();REQUIRE(calls==2 && !back.pending);
        for (int bad:{0x50,0x32,0x66,0x122,0x123,0x136,0x7c,0x88}) {
            arm();manager[bad]^=1;step();manager[bad]^=1;step();REQUIRE(!back.pending && calls==2);
        }
        arm();back.tick(menu,GetTickCount64()+1201);step();REQUIRE(!back.pending && calls==2);
        arm();put(menu,0,v.menuClass[0]);cargoMenu(menu,.125f);put(menu,0,v.menuClass[1]);
        step();REQUIRE(!back.pending && !back.request(form.terminalVisit,GetTickCount64()) && calls==2);
        form.terminalVisit=back.visit;arm();back.invalidate();step();REQUIRE(!back.pending && calls==2);
        form.terminalVisit=back.visit;arm();v.draft=123;step();v.draft=0;step();
        REQUIRE(!back.pending && calls==2);back.enabled=false;
        REQUIRE(!back.request(form.terminalVisit,GetTickCount64()));back.enabled=true;
        back.cancel=oldCancel;back.rootSlot=oldRoot;back.result=0;
        puts("PASS  Terminal return, one native cancel on explicit exit, save/undo waits, terminal-only entry and cargo isolation, expired and stale visits");
    }
    testPairsAndWear();
    state.combined=false;state.native=orig;v.pulse=0;
    puts("PASS  DS2 cargo and costume views, 19 attachments, cargo, live NPC parts, player isolation, stale frames and restore");
}
void testLiveZoom() {
    for (auto size:{std::pair{1280,720},{1920,1080},{3440,1440},{3840,2160}}) {
        RECT r{size.first*2/5,0,size.first,size.second};
        for (double x:{0.,.14,.5,.84,1.}) for (double y:{0.,.25,.85,1.}) {
            LiveZoom zoom;zoom.area=r;
            for (int tick=0;tick<36;++tick) {
                zoom.crop.wheel(40,x,y);
                auto a=zoom.crop.rect(r);
                REQUIRE(a.left>=r.left && a.top>=0 && a.bottom<=r.bottom && a.right<=r.right);
                REQUIRE(std::abs(x*(r.right-r.left)+r.left-(a.left+x*(a.right-a.left)))<=1.1);
                REQUIRE(std::abs(y*r.bottom-(a.top+y*(a.bottom-a.top)))<=1.1);
            }
            REQUIRE(zoom.crop.scale==2.5);
            zoom.start({650,420});zoom.pan({100000,100000});
            auto a=zoom.crop.rect(r);REQUIRE(a.left==r.left && a.top==0);
            zoom.pan({-100000,-100000});a=zoom.crop.rect(r);
            REQUIRE(std::abs(a.right-r.right)<=1 && std::abs(a.bottom-r.bottom)<=1);
            zoom.crop.wheel(-3000,.5,.5);a=zoom.crop.rect(r);REQUIRE(EqualRect(&a,&r));
            zoom.reset();REQUIRE(!zoom.panning && !zoom.handle && zoom.crop.scale==1.);
        }
    }
    // Exercise DWM against two off-screen test windows. No game or desktop capture.
    BOOL enabled=FALSE;
    if (SUCCEEDED(DwmIsCompositionEnabled(&enabled)) && enabled) {
        auto dummy=[](){return CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"",WS_POPUP,
            -29000,-29000,960,540,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);};
        auto src=dummy(),surface=dummy(),shield=dummy();REQUIRE(src && surface && shield);
        ShowWindow(src,SW_SHOWNA);ShowWindow(shield,SW_SHOWNA);
        LiveZoom lens;lens.window=surface;lens.area={400,0,960,540};lens.crop.wheel(120,.4,.1);
        REQUIRE(lens.update(src,shield,{-29000,-29000}) && lens.handle);
        const auto t=lens.handle;lens.crop.wheel(360,.5,.5);
        REQUIRE(lens.update(src,shield,{-29000,-29000}) && lens.handle==t);
        REQUIRE(!lens.update(shield,shield,{-29000,-29000}));
        lens.reset();REQUIRE(!lens.handle && !IsWindowVisible(surface));
        DestroyWindow(surface);DestroyWindow(shield);DestroyWindow(src);
        puts("PASS  DWM live source, resize, invalid-source guard and restoration on private off-screen windows");
    }
    puts("PASS  Zoom at cursor, pan, 4 resolutions, fractional wheel, clamp and reset");
}
void exerciseEntry(BYTE* tail,BYTE* resolve,BYTE* accept) {
    auto& api=state.terminal;
    REQUIRE(api.enabled);
    const auto wasFocus=state.native.focus;
    const auto wasAccept=state.accept;
    const auto prevEnabled=state.enabled.load();
    const auto prevCombined=state.combined;
    state.enabled=true;state.combined=true;state.canOpen=true;
    static BYTE owner[0x120]{},source[0x110]{},menu[0x120]{},parent{},rows[8]{},title{},description{};
    put(owner,0xd8,source);put(owner,0xb8,source);put(menu,0xb0,source);
    static unsigned fills{},labels{},texts{},drops{},accepts{};
    static int trimmed{},written{};
    static bool failLabel{};
    static BYTE primary=0x16;
    state.native.focus=[](void* s,int n,BYTE first,BYTE last)->BYTE {
        REQUIRE(s==source);
        if (!first) {REQUIRE(last==0x21);return primary;}
        for (BYTE i=first;i<last;++i) {
            BYTE v=source[0x20+i];
            if ((v==0 || v>=5) && !n--) return i;
        }
        return 0;
    };
    state.accept=[](void* m,unsigned id){REQUIRE(m==menu && id==0x24);++accepts;};
    api.empty="";
    api.trim=[](BYTE* t,BYTE* target,DWORD*,int count)->BYTE {
        REQUIRE(t==owner+0x20 && target==&parent);trimmed=count;return 9;
    };
    api.child=[](BYTE* t,BYTE* target,DWORD* key,int index)->BYTE* {
        REQUIRE(t==owner+0x20);
        if (target==&parent) {
            REQUIRE(index>=1 && index<=6 && *key==0x1c852373);written=index;
            return &rows[index];
        }
        REQUIRE(target==&rows[written] && !index);
        if (*key==0x5b7420e9) return &title;
        REQUIRE(*key==0x7c250562);return failLabel?nullptr:&description;
    };
    api.fill=[](BYTE* model,BYTE* target,BYTE id,const char** empty,BYTE allowed) {
        REQUIRE(model==owner && target==&rows[written] && id==0x24 && !**empty && allowed);++fills;
    };
    api.makeString=[](const char** s,const char* txt) {++texts;*s=txt;return s;};
    api.dropString=[](const char** s){REQUIRE(*s);*s=nullptr;++drops;};
    api.setString=[](BYTE* t,BYTE* dest,const char** str)->BYTE {
        REQUIRE(t==owner+0x20 && ((dest==&title && !strcmp(*str,language::german?"Charaktereditor":"Character Editor")) ||
                (dest==&description && strstr(*str,language::german?"Ausrüstung":"gear"))));++labels;return 1;
    };
    const auto finish=reinterpret_cast<Terminal::Trim>(tail);
    const auto lookup=reinterpret_cast<Focus>(resolve);
    const auto action=reinterpret_cast<AcceptAction>(accept);
    DWORD key=0x1c852373;
    unsigned added=0;
    for (int i=0;i<117649;i++) {
        language::german=(i&1)!=0;
        int combo=i,count=0;
        for (int j=0;j<6;++j) {
            BYTE status=BYTE(combo%7);combo/=7;
            source[0x41+j]=status;
            if (!status || status>4) ++count;
        }
        const bool enable=!source[0x44];
        const auto prev=fills;
        REQUIRE(finish(owner+0x20,&parent,&key,count)==9);
        REQUIRE(trimmed==count+int(enable) && fills==prev+unsigned(enable));
        REQUIRE(texts==drops && labels==texts && labels==fills*2);
        int pos=0;
        for (int j=0;j<6;++j) {
            const auto status=source[0x41+j];
            if (!status || status>4) {
                REQUIRE(lookup(source,pos++,0x21,0x27)==0x21+j && !api.selected);
            }
        }
        REQUIRE(lookup(source,count,0x21,0x27)==(enable?0x24:0) && api.selected==enable);
        if (enable) {
            ++added;put(source,0x80,count);
            action(menu,0x24);
            REQUIRE(accepts==added && state.openFromTerminal.exchange(0)==api.back.visit.load());
        }
        REQUIRE(!lookup(source,count+1,0x21,0x27) && !api.selected);
    }
    std::memset(source+0x41,0,6);put(source,0x80,6);
    REQUIRE(finish(owner+0x20,&parent,&key,6)==9 && trimmed==7);
    REQUIRE(lookup(source,6,0x21,0x27)==0x24);
    source[0x41]=1;action(menu,0x24);
    REQUIRE(accepts==added && !state.openFromTerminal);
    source[0x41]=0;primary=0x1a;
    REQUIRE(finish(owner+0x20,&parent,&key,6)==9 && trimmed==6);
    REQUIRE(!lookup(source,6,0x27,0x2d) && !api.selected);
    primary=0x16;failLabel=true;
    REQUIRE(finish(owner+0x20,&parent,&key,6)==9 && trimmed==6 && !api.identity);
    failLabel=false;source[0x36]=5;
    REQUIRE(finish(owner+0x20,&parent,&key,6)==9 && trimmed==6);
    state.accept=wasAccept;state.native.focus=wasFocus;state.combined=prevCombined;
    state.enabled=prevEnabled;state.canOpen=false;
    api.selected=false;
    puts("PASS  Native terminal list, 117649 states, original order, disabled entries, stale confirm, other submenu and strings");
}

void exerciseViewport(BYTE* draw,BYTE* camera,BYTE* blendIn,BYTE* blendOut) {
    testLiveZoom();
    auto& v=state.view;
    auto& p=v.viewport;
    REQUIRE(p.clean && p.drag && p.closeup);
    const auto prevIn=p.blendIn;const auto prevOut=p.blendOut;
    const auto oldDraw=p.draw;
    const auto oldCamera=p.camera;
    const auto oldAngles=p.angles;
    static unsigned renders{},gets{},turns{};
    static float pitch{},yaw{};
    static BYTE widget[0x3f0]{},transform[64]{},component[0x160]{},owner[16]{},cam[0x1100]{},config[48]{};
    put(component,0,p.cameraClass);put(component,0x48,owner);
    put(owner,0,state.sceneClass);put(cam,0x788,config);config[0x28]=1;
    put(cam,0xf90,.15f);put(cam,0xf94,.2f);
    put(widget,0x3b8,transform);
    p.draw=[](BYTE* w,int pass,const void* x) {
        REQUIRE(w==widget && (pass==1 || pass==2) && x==transform);++renders;
    };
    p.camera=[]()->BYTE*{++gets;return cam;};
    p.angles=[](BYTE* value,float a,float b,float ease,DWORD id,int mode) {
        REQUIRE(value==cam && ease==.035f && id==0x37855370 && mode==3);
        REQUIRE(std::abs(a)<=1.45f && std::abs(b)<=3.142f);
        pitch=a;yaw=b;++turns;
    };
    static int forwarded{};
    p.blendIn=[](BYTE* obj,BYTE layer,BYTE flag,float strength,float time,DWORD ownerKey) {
        REQUIRE(obj==cam && layer==1 && flag==1 && strength==.375f && time==.125f && ownerKey==0x139c9546);++forwarded;
    };
    p.blendOut=[](BYTE* obj,BYTE layer,float time,DWORD ownerKey) {
        REQUIRE(obj==cam && layer==1 && time==.25f && ownerKey==0x139c9546);++forwarded;
    };
    const auto drawRoot=reinterpret_cast<Viewport::Draw>(draw);
    auto lookup=[&] {
        const unsigned prev=gets;
        REQUIRE(invokeCamera(camera,component)==cam && gets==prev+1);
    };
    state.combined=true;state.rejected=0;state.enabled=true;state.lastType[0]=0;state.lastType[1]=0;
    for (auto mode:{View::cargo,View::costume}) {
        const auto now=GetTickCount64();
        v.pulse=(now<<2)|static_cast<unsigned>(mode);
        const auto r=renders,t=turns;
        p.release();drawRoot(widget,1,transform);lookup();
        REQUIRE(renders==r+1 && turns==t);
        p.renew(mode,now);
        drawRoot(widget,1,transform);REQUIRE(renders==r+1 && p.active());
        put(widget,0x138,owner);drawRoot(widget,1,transform);put(widget,0x138,uintptr_t(0));
        drawRoot(widget,2,transform);
        put(widget,0x3b8,uintptr_t(0));drawRoot(widget,1,transform);put(widget,0x3b8,transform);
        REQUIRE(renders==r+4);
        p.rotate(100,100);component[0]^=1;lookup();component[0]^=1;
        owner[0]^=1;lookup();owner[0]^=1;config[0x28]=2;lookup();config[0x28]=1;
        REQUIRE(turns==t);
        p.motion=1;lookup();REQUIRE(turns==t);
        p.rotate(50,50);put(cam,0xf90,std::numeric_limits<float>::quiet_NaN());lookup();
        put(cam,0xf90,.15f);REQUIRE(turns==t);
        Menu ui;ui.view=mode;ui.log=silent;
        auto frame=[&](bool enter,WORD preset,WORD request,bool locked,WORD wanted) {
            put(config,0x2a,preset);put(cam,0x792,request);cam[0x7e1]=BYTE(locked);
            lookup();
            const int n=forwarded;
            if (enter) reinterpret_cast<Viewport::BlendIn>(blendIn)(cam,1,1,.375f,.125f,0x139c9546);
            else reinterpret_cast<Viewport::BlendOut>(blendOut)(cam,1,.25f,0x139c9546);
            WORD got{};std::memcpy(&got,cam+0x792,2);
            REQUIRE(got==(wanted?wanted:request) && forwarded==n+1);
        };
        for (bool enter:{false,true}) {
            frame(enter,283,283,false,false);
            ui.nativeWheel(30);ui.nativeWheel(60);REQUIRE(!p.zoom);
            ui.nativeWheel(30);
            const bool outfit=mode==View::costume;
            REQUIRE(p.zoom==(outfit?1u:0u));
            frame(enter,283,283,false,outfit?223:0);
            ui.nativeWheel(120);
            frame(enter,223,283,false,outfit?214:0);
            ui.nativeWheel(1200);
            REQUIRE(p.zoom==(outfit?3u:0u) && !ui.lens.handle && ui.lens.crop.scale==1.);
            frame(enter,214,283,false,outfit?284:0);
            frame(enter,284,283,false,outfit?284:0);
            ui.nativeWheel(-120);
            frame(enter,284,283,false,outfit?214:0);
            frame(enter,283,285,false,false);
            frame(enter,283,283,true,false);
            frame(enter,202,283,false,false);
            owner[0]^=1;frame(enter,283,283,false,false);owner[0]^=1;
            p.renew(mode,now-1000);frame(enter,283,283,false,false);p.renew(mode,now);
            ui.dragScene(WM_MBUTTONDOWN,0,0,0,1000);REQUIRE(!p.zoom);
            frame(enter,284,283,false,false);
        }
        ui.dragScene(WM_LBUTTONDOWN,MK_LBUTTON,420,100,1000);
        ui.dragScene(WM_MOUSEMOVE,MK_LBUTTON,640,500,1000);
        ui.dragScene(WM_LBUTTONUP,0,670,120,1000);
        REQUIRE(!ui.orbiting);lookup();lookup();
        REQUIRE(turns==t+1 && std::abs(pitch-.19f)<.002f && std::abs(yaw+1.371f)<.002f);
        ui.turn(3.14159265f,0);lookup();
        REQUIRE(turns==t+2 && std::abs(yaw+2.942f)<.002f);
        ui.turn(0,0);lookup();REQUIRE(turns==t+3 && pitch==.15f && yaw==.2f);
        for (int i=0;i<1000;++i) ui.turn(float(i),float(-i));
        lookup();REQUIRE(turns==t+4 && std::abs(pitch+.5f)<.002f);
        ui.dragScene(WM_LBUTTONDOWN,MK_LBUTTON,420,100,1000);
        ui.dragScene(WM_CAPTURECHANGED,0,0,0,1000);
        REQUIRE(!ui.orbiting);
        REQUIRE(Menu::padHit(185,12)==0 && Menu::padHit(280,35)==1 && Menu::padHit(130,7)<0);
        p.rotate(0,0);p.release();lookup();drawRoot(widget,1,transform);
        REQUIRE(turns==t+4 && renders==r+5 && !p.motion);
        p.renew(mode,now-1000);REQUIRE(!p.active());drawRoot(widget,1,transform);
        p.renew(mode,now);v.pulse=0;REQUIRE(!p.active());drawRoot(widget,1,transform);
        REQUIRE(renders==r+7);
        p.release();
    }
    state.combined=false;
    REQUIRE(p.nearFrames==10 && p.nearSeen==2 && !p.zoom);
    p.blendIn=prevIn;p.blendOut=prevOut;
    p.draw=oldDraw;p.camera=oldCamera;p.angles=oldAngles;
    puts("PASS  Four native zoom steps, both request paths, locked cameras, stale view, direct reset and cargo isolation");
    puts("PASS  Native view, ordinary roots only, both scene types, drag, front/back, stale input, limits, camera ownership and restoration");
}
void testUI(const fs::path& preview) {
    REQUIRE(!wcscmp(pageNames[2],L"Ausr\u00fcstung") && !wcscmp(pageNames[3],L"Zubeh\u00f6r"));
    auto dir=fs::absolute("editor-"+std::to_string(GetCurrentProcessId()));
    REQUIRE(fs::create_directory(dir));
    auto file=dir/"looks.ini";
    {
        Looks fresh;fresh.figure=Figure::bandit;
        REQUIRE(readStartup(file.c_str(),fresh) && fresh.sam() && !fresh.preset && !fresh.visual());
        REQUIRE(!fs::exists(file));
        auto personal=Looks{};
        personal.porter=gear;personal.fragile=story::basic;personal.bandit=gear;
        personal.porterExperimental=true;personal.figure=Figure::fragile;personal.preset=true;
        REQUIRE(saveLooks(file.c_str(),personal));
        REQUIRE(readStartup(file.c_str(),fresh) && fresh==personal);
        std::ifstream input(file,std::ios::binary);
        std::string saved{std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>()};
        input.close();
        auto pos=saved.find("Build=");REQUIRE(pos!=std::string::npos);
        auto expected=personal;expected.figure=Figure::sam;expected.preset=false;
        for (const bool previous:{false,true}) {
            std::string body=saved.substr(0,pos);
            if (previous) body.replace(0,15,"[PorterEditor7]");
            else body+="Build=0.0.1\r\n";
            std::ofstream(file,std::ios::binary|std::ios::trunc)<<body;
            REQUIRE(readStartup(file.c_str(),fresh) && fresh==expected && !fresh.visual());
            REQUIRE(readLooks(file.c_str(),fresh) && fresh==personal);
        }
        for (const auto f:{Figure::sam,Figure::porter,Figure::bandit,Figure::fragile}) {
            personal.figure=f;personal.preset=false;
            REQUIRE(saveLooks(file.c_str(),personal));
            REQUIRE(readStartup(file.c_str(),fresh) && fresh==personal);
        }
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<saved.substr(0,pos)<<"Build=bad\r\n";
        REQUIRE(!readStartup(file.c_str(),fresh) && fresh==personal);
        for (auto figure:{Figure::porter,Figure::bandit}) {
            Looks style;style.figure=figure;
            Session s{style,style,style};s.current=1;
            REQUIRE(s.entry(1).field==Field::portrait);
            for (unsigned i=0;i<6;++i) {
                const auto value=style.visual()|faceBits(i);
                REQUIRE(s.draft.visual()==value && valid(s.draft));
                REQUIRE((GameView::encode(View::costume,s.draft)&GameView::valueMask)==value);
                REQUIRE(saveLooks(file.c_str(),s.draft) && readStartup(file.c_str(),fresh) && fresh==s.draft);
                s.saved=s.draft;s.action('G');REQUIRE(faceIndex(s.draft.visual())==i);
                s.action('R');REQUIRE(!faceIndex(s.draft.visual()));
                s.action('M');REQUIRE(s.draft.visual()==value);s.current=1;s.change(1);
            }
            REQUIRE(s.draft.visual()==style.visual());s.change(-1);REQUIRE(faceIndex(s.draft.visual())==5);
            for(unsigned i:{6u,7u}) {auto bad=style;bad.currentLook()|=faceBits(i);REQUIRE(!valid(bad));}
        }
        puts("PASS  Six portrait choices on each NPC, full-width save/load, draft, basic suit, original and personal look");
        REQUIRE(fs::remove(file));
        puts("PASS  Vanilla Sam on first install and version change, profiles retained, explicit same-release selection restored");
    }
    Menu a;
    a.file=file.c_str();a.log=silent;
    Looks snapshot;
    REQUIRE(readLooks(a.file,snapshot));
    const Bits normal=Looks{}.visual();
    for (int i=0;i<a.data.count();++i) {
        const auto e=a.data.entry(i);
        a.focus(i);a.key(VK_RIGHT);
        REQUIRE(valid(a.data.draft) && wcslen(a.data.label(i))>0 && wcslen(e.detail)>8);
        if (i==0) REQUIRE(a.data.count()==1 && a.data.deferred());
        if (e.mask==pack) REQUIRE((a.data.draft.porter^standard)==(pack|rack));
        else if (e.mask&gear) REQUIRE((a.data.draft.porter^standard)==e.mask);
        a.key(VK_ESCAPE);
        REQUIRE(a.data.draft==snapshot && state.look==normal);
    }
    {
        Session model;
        model.current=14;REQUIRE(model.entry(14).mask==pack);
        for (const int delta:{1,-1}) {
            model.draft=Looks{};
            model.current=14;model.change(delta);REQUIRE(!(model.draft.visual()&(pack|rack|extended)));
            model.current=5;model.change(delta);REQUIRE((model.draft.visual()&(pack|rack))==(pack|rack));
            model.current=14;model.change(delta);REQUIRE(!(model.draft.visual()&(pack|rack|extended)));
        }
        model.draft.porter=standard&~pack;
        REQUIRE(valid(model.draft) && model.draft.visual()==standard && !(model.draft.porter&pack));
        model.current=9;model.change(1);REQUIRE(model.draft.experimental() && model.draft.visual()==(standard&~pack));
        model.change(1);REQUIRE(model.draft.visual()==standard);
        model.current=14;model.change(1);REQUIRE(!(model.draft.visual()&(pack|rack|extended)));
        puts("PASS  Porter rack and backpack are exclusive by default, legacy profiles preserved with experimental override");
    }
    a.focus(3);REQUIRE(state.look&bagR);
    a.key(VK_RIGHT);REQUIRE(!(state.look&(bagL|bagR)));
    a.focus(4);a.key(VK_RIGHT);REQUIRE(state.look&hips);
    a.focus(3);a.key(VK_RIGHT);REQUIRE((state.look&bagL) && !(state.look&hips));
    a.focus(5);a.key(VK_RIGHT);REQUIRE((state.look&(rack|extended))==(rack|extended));
    a.key(VK_RIGHT);REQUIRE(!(state.look&(rack|extended)));
    a.key(VK_RIGHT);REQUIRE((state.look&(rack|extended))==rack);
    a.focus(6);a.key(VK_LEFT);REQUIRE(!(state.look&clips) && (state.look&shoulder));
    a.focus(7);a.key(VK_LEFT);REQUIRE(!(state.look&(clips|shoulder)));
    a.click(95,635);REQUIRE(state.look==gear);
    a.focus(8);REQUIRE(a.data.entry(a.data.current).field==Field::cargo);
    for (Bits expected:{arms,legs,arms|legs,Bits{}}) {
        a.key(VK_RIGHT);
        REQUIRE(state.look==(gear|expected));
    }
    a.focus(9);a.key(VK_RIGHT);REQUIRE(a.data.pageCount()==4);
    a.click(320,88);REQUIRE(a.scroll==a.data.start(2));
    a.click(180,top+rowHeight+10);REQUIRE(state.look==(gear&~bottle) && (state.look&scanner));
    a.click(180,top+rowHeight+10);REQUIRE(state.look==gear && a.scroll==a.data.start(2));
    a.click(440,88);REQUIRE(a.scroll==a.data.start(3));
    a.click(412,top+13);REQUIRE(state.look==(gear&~scanner) && (state.look&bottle));
    a.click(269,637);REQUIRE(state.look==standard && a.data.draft.preset==1 && !a.data.draft.experimental());
    a.key(VK_ESCAPE);
    a.focus(2);a.key(VK_LEFT);a.key(VK_RETURN);
    REQUIRE(readLooks(a.file,snapshot) && !(snapshot.visual()&hood));
    a.key(VK_RIGHT);a.key(VK_RETURN);
    REQUIRE(readLooks(a.file,snapshot) && snapshot.sam() && a.data.deferred());
    a.key(VK_LEFT);a.key('R');a.key(VK_RETURN);
    REQUIRE(readLooks(a.file,snapshot) && !snapshot.sam() && snapshot.visual()==normal);
    auto fail=snapshot;fail.porter|=bit(31);
    REQUIRE(!saveLooks(a.file,fail) && readLooks(a.file,fail) && fail==snapshot);
    HANDLE locked=CreateFileW(a.file,GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
    REQUIRE(locked!=INVALID_HANDLE_VALUE);
    a.focus(2);a.key(VK_RIGHT);a.key(VK_RETURN);
    REQUIRE(a.ioError && a.data.saved==snapshot);
    CloseHandle(locked);
    REQUIRE(readLooks(a.file,fail) && fail==snapshot);
    a.key(VK_ESCAPE);
    std::ofstream(file,std::ios::binary|std::ios::trunc)<<"[PorterEditor2]\r\n";
    REQUIRE(!readLooks(a.file,fail) && fail==snapshot);
    // Exact Test 6 presets. Preserve intentional user choices without recreating Vest.
    const auto legacy=dir/"old.ini";
    for (bool vest:{false,true}) {
        std::ofstream(legacy,std::ios::binary|std::ios::trunc)<<"[PorterEditor1]\r\nCharacter=Porter\r\nOutfit="
            <<(vest?"Vest":"Hood")<<"\r\nHood=073C3870\r\nVest=000DFEED\r\n";
        Looks imported;
        REQUIRE(readLegacy(legacy.c_str(),imported));
        Looks onUpdate;
        REQUIRE(readStartup(legacy.c_str(),onUpdate,true) && onUpdate.sam() && onUpdate.porter==imported.porter);
        REQUIRE(imported.porter==(vest?0xDFEEDu:0x673C3870u));
        REQUIRE(saveLooks(a.file,imported) && readLooks(a.file,fail) && fail==imported);
        REQUIRE(fs::file_size(legacy)==78);
    }
    std::ofstream(legacy,std::ios::binary|std::ios::trunc)
        <<"[PorterEditor1]\r\nCharacter=Porter\r\nOutfit=Vest\r\nHood=073C3870\r\nVest=000DFEFF\r\n";
    Looks stripped;
    REQUIRE(readLegacy(legacy.c_str(),stripped) && stripped.porter==gear);
    for (Bits before:{0x000DFEFFu,0x010DFEFFu,0x310DFEFFu}) {
        char input[256]{};
        sprintf_s(input,"[PorterEditor2]\r\nCharacter=Porter\r\nPorter=%08llX\r\n",before);
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<input;
        Looks migrated;
        REQUIRE(readLooks(a.file,migrated) && migrated.porter==(before&~bit(28)));
        REQUIRE(saveLooks(a.file,migrated) && readLooks(a.file,snapshot) && snapshot==migrated);
        sprintf_s(input,"[PorterEditor6]\r\nCharacter=Porter\r\nPorter=%016llX\r\nBandit=%016llX\r\nPorterExperimental=0\r\nBanditExperimental=0\r\nOriginal=0\r\n",before&~bit(28),armor::initial);
        std::ifstream saved(file,std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(saved)),std::istreambuf_iterator<char>());
        std::string expected(input);expected[13]='8';
        char extra[36]{};sprintf_s(extra,"Fragile=%016llX\r\n",story::initial);
        REQUIRE(bytes==expected+extra+"Build=" PORTER_PROFILE_BUILD "\r\n");
        saved.close();
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<input;
        Looks old6;REQUIRE(readLooks(a.file,old6) && old6==migrated);
        old6.figure=Figure::fragile;old6.fragile|=story::altSkin;REQUIRE(!valid(old6));
        old6.fragile|=story::bareHands|story::relaxed|story::strap|story::hideCollar;
        Looks back;REQUIRE(saveLooks(a.file,old6) && readLooks(a.file,back) && back==old6);
        old6.fragile|=bit(31);REQUIRE(!saveLooks(a.file,old6));
    }
    puts("PASS  Test 7 missing torso regression, old profiles and minimal look");
    a.focus(0);a.key(VK_LEFT);
    REQUIRE(a.data.draft.isBandit() && a.data.deferred() && state.look==normal);
    a.key('G');a.focus(9);a.key(VK_RIGHT);
    a.focus(11);a.key(VK_RIGHT);
    REQUIRE(a.data.draft.bandit==(gear|armor::chestPlate|armor::thighPlates) && state.look==normal);
    a.key(VK_RETURN);REQUIRE(readLooks(a.file,snapshot) && snapshot.isBandit() && snapshot.porter==(standard&~hood));
    REQUIRE(state.look==normal && snapshot==a.data.saved);
    Menu other;other.data={snapshot,snapshot,snapshot};other.file=a.file;other.log=silent;
    other.key('P');REQUIRE(state.look==(gear|armor::plates));
    other.click(201,Menu::armorY+10);REQUIRE(state.look==gear && other.data.draft.porter==(standard&~hood));
    other.key(VK_ESCAPE);REQUIRE(state.look==snapshot.bandit);
    other.focus(8);other.key(VK_RIGHT);
    REQUIRE(state.look==(snapshot.bandit|armor::helmet));
    other.key('G');REQUIRE(state.look==gear && other.data.draft.porter==(standard&~hood));
    other.key('R');REQUIRE(state.look==armor::initial);
    other.key(VK_ESCAPE);REQUIRE(state.look==snapshot.bandit);
    other.key(VK_RIGHT);REQUIRE(!other.data.draft.isBandit() && !other.data.draft.sam() && other.data.deferred());
    other.key('G');other.key(VK_RETURN);REQUIRE(state.look==snapshot.bandit);
    Looks switched;
    REQUIRE(readLooks(a.file,switched) && switched.porter==gear && switched.bandit==snapshot.bandit);
    switched.bandit|=bit(50);REQUIRE(!saveLooks(a.file,switched));
    {
        Menu ui;
        ui.file=a.file;ui.log=silent;
        Looks start=snapshot;
        start.figure=Figure::bandit;start.preset=true;
        ui.data={start,start,start};
        state.combined=true;state.bound=start.figure;state.choose(start);
        state.rejected=0;state.waiting=false;state.enabled=true;
        ui.viaTerminal=true;
        ui.key(VK_RIGHT);
        REQUIRE(ui.data.deferred() && state.request==Figure::bandit);
        ui.key(VK_ESCAPE);
        REQUIRE(!ui.data.deferred() && state.request==Figure::bandit && !state.ticket && !ui.viaTerminal);
        ui.key(VK_RIGHT);REQUIRE(ui.data.draft.isFragile());ui.key(VK_RIGHT);ui.key('M');ui.key(VK_RETURN);
        Looks stored;
        REQUIRE(readLooks(a.file,stored) && stored.figure==Figure::porter);
        REQUIRE(ui.data.deferred() && state.request==Figure::porter && state.bound==Figure::bandit);
        REQUIRE(!state.ticket); // A non-terminal save waits for a natural rebuild.
        REQUIRE(state.appearance(true)==armor::initial && state.appearance(false)==stored.visual());
        state.bound=Figure::porter;ui.onBound(state.bound.load());
        REQUIRE(!ui.data.deferred() && ui.data.running==stored);
        ui.key('G');REQUIRE(state.appearance(false)==gear && state.appearance(true)==armor::initial);
        ui.key(VK_ESCAPE);
        REQUIRE(state.appearance(false)==stored.visual());
        ui.viaTerminal=true;
        ui.key(VK_RETURN);REQUIRE(!state.ticket); // No character change.
        ui.viaTerminal=true;ui.file=nullptr;
        ui.key(VK_RIGHT);ui.key(VK_RETURN);
        REQUIRE(ui.ioError && !state.ticket && ui.viaTerminal && state.request==Figure::porter);
        ui.file=a.file;ui.key(VK_RETURN);
        REQUIRE(state.request==Figure::sam && state.ticket.exchange(0)!=0 && !ui.viaTerminal);
        state.bound=Figure::sam;ui.onBound(state.bound.load());
        ui.key(VK_RIGHT);ui.key('M');ui.key(VK_RETURN);
        REQUIRE(state.request==Figure::bandit && state.appearance(true)!=armor::initial);
        REQUIRE(state.appearance(true)==snapshot.visual() && state.appearance(false)==stored.visual());
        state.bound=Figure::bandit;ui.onBound(state.bound.load());
        REQUIRE(!ui.data.deferred() && ui.data.running.isBandit());
        state.combined=false;
        puts("PASS  Room switch from Bandit to Porter to Sam and back, per-body looks, save and cancel");
    }
    for (Bits old:{0x000DFEFFu,0x4FFD5EDFu,0x01FDFEFFu}) {
        char input[165]{};
        sprintf_s(input,"[PorterEditor3]\r\nCharacter=Bandit\r\nPorter=2C9D5EDF\r\nBandit=%08llX\r\n",old);
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<input;
        Looks migrated;
        REQUIRE(readLooks(a.file,migrated) && migrated.isBandit() && !migrated.experimental());
        REQUIRE(!(migrated.visual()&(arms|legs|armor::armBelts)) && (migrated.visual()&gear)==gear);
        if (old==gear) REQUIRE(migrated.visual()==gear);
        other.data={migrated,migrated,migrated};other.publish();
        REQUIRE(other.data.count()==23);
        for(int i=0;i<other.data.count();++i) REQUIRE(other.data.entry(i).field!=Field::cargo);
        other.click(200,top+7*other.rowStep()+9);
        REQUIRE(other.data.pageCount()==5 && other.data.count()==41 && other.data.draft.experimental());
        REQUIRE((state.look&(arms|legs|gear))==(old&(arms|legs|gear)));
        other.focus(8);other.key(VK_RIGHT);REQUIRE(state.look&armor::armBelts);
        other.focus(7);other.key(VK_LEFT);
        REQUIRE(state.look==migrated.visual() && other.data.count()==23);
        other.key(VK_RIGHT);other.key(VK_RETURN);
        REQUIRE(readLooks(a.file,snapshot) && snapshot.banditExperimental && !snapshot.porterExperimental);
        REQUIRE(snapshot.bandit&armor::armBelts);
    }
    puts("PASS  Test 9 migration, experimental opt-in and per-model choice retention");
    for (unsigned orig=0;orig<=4;++orig) {
        char input[200]{};
        sprintf_s(input,"[PorterEditor4]\r\nCharacter=Bandit\r\nPorter=2C9D5EDF\r\nBandit=01FFFEFF\r\nPorterExperimental=0\r\nBanditExperimental=0\r\nBanditBase=4\r\nOriginal=%u\r\n",orig);
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<input;
        Looks old;
        REQUIRE(readLooks(a.file,old) && old.bandit==(0x01FFFEFFu|armor::hipPlates|armor::details));
        REQUIRE(old.visual()==(orig?armor::initial:old.bandit));
        REQUIRE(old.porter==0x2C9D5EDF);
    }
    std::ofstream(file,std::ios::binary|std::ios::trunc)<<"[PorterEditor4]\r\nCharacter=Bandit\r\nPorter=2C9D5EDF\r\nBandit=8C0DFFFF\r\nPorterExperimental=0\r\nBanditExperimental=0\r\nBanditBase=2\r\nOriginal=0\r\n";
    Looks oldHood;
    REQUIRE(readLooks(a.file,oldHood) && oldHood.visual()==(armor::hoodSet|armor::offsetPouches|gear|rack|extended|armor::details));
    puts("PASS  Test 10 profile import, hip armor and alternate pouches preserved");
    other.data={snapshot,snapshot,snapshot};other.publish();
    const auto personal=snapshot.visual();
    other.click(272,635);
    REQUIRE(other.data.draft.preset && !other.data.draft.experimental());
    REQUIRE(state.look==armor::initial);
    other.key(VK_RETURN);
    Looks resume;
    REQUIRE(readLooks(a.file,resume) && resume.preset && resume.bandit==snapshot.bandit);
    other.data={resume,resume,resume};other.publish();
    other.click(412,634); REQUIRE(state.look==personal && other.data.draft.experimental());
    other.key(VK_ESCAPE);REQUIRE(state.look==armor::initial);
    other.focus(8);other.key(VK_RIGHT);
    REQUIRE((state.look&armor::helmet) && !(state.look&armor::hoodSet));
    other.focus(3);other.key(VK_RIGHT);
    REQUIRE((state.look&armor::hoodSet) && !(state.look&armor::helmet));
    other.key('P');REQUIRE((state.look&armor::plates)==armor::plates && !(state.look&armor::hoodSet));
    other.key('R');REQUIRE(state.look==armor::initial);
    other.key(VK_RIGHT);
    REQUIRE(other.data.draft.preset==1 && other.data.draft.visual()==normal && other.data.deferred());
    other.key('M');REQUIRE(other.data.draft.preset==0 && other.data.draft.porter==snapshot.porter);
    other.key(VK_LEFT);
    REQUIRE(other.data.draft.isBandit() && !other.data.draft.experimental() && other.data.draft.preset);
    other.key('M');REQUIRE(state.look==personal);
    other.key(VK_ESCAPE);REQUIRE(state.look==armor::initial);
    other.key('G');REQUIRE(state.look==gear);
    for (int i:{2,3,6,8,9,10,11,12,13}) {
        other.focus(i);other.key(VK_RIGHT);
        REQUIRE(state.look==(gear|(i==6?rack:other.data.entry(i).mask)));
        other.key(VK_LEFT);REQUIRE(state.look==gear);
    }
    other.focus(4);other.key(VK_RIGHT);other.focus(5);other.key(VK_RIGHT);
    REQUIRE(state.look==(gear|armor::pouches));
    other.focus(3);other.key(VK_RIGHT);
    REQUIRE(state.look==(gear|armor::pouches|armor::hoodSet));
    other.focus(4);other.key(VK_RIGHT);other.focus(5);other.key(VK_RIGHT);
    REQUIRE(state.look==(gear|armor::offsetPouches|armor::hoodSet));
    other.focus(2);other.key(VK_RIGHT);
    REQUIRE(state.look==(gear|armor::offsetPouches|armor::collar));
    other.focus(12);other.key(VK_RIGHT);other.key(VK_RETURN);
    REQUIRE(readLooks(a.file,resume) && resume.visual()==(gear|armor::offsetPouches|armor::collar|armor::hipPlates));
    other.focus(14);other.key(VK_RIGHT);
    REQUIRE((state.look&armor::front) && (state.look&armor::thighPlates));
    other.focus(11);other.key(VK_LEFT);
    REQUIRE(!(state.look&(armor::front|armor::thighPlates)));
    other.focus(14);other.key(VK_RIGHT);REQUIRE(state.look&armor::front);
    other.focus(15);other.key(VK_RIGHT);REQUIRE(state.look&armor::noTape);
    other.key('G');REQUIRE(state.look==gear);
    other.focus(4);other.key(VK_LEFT);REQUIRE(state.look==(gear|armor::leftGrenades));
    other.focus(5);other.key(VK_RIGHT);REQUIRE(state.look==(gear|armor::leftGrenades|armor::rightBag));
    other.key(VK_ESCAPE);
    for (Bits previous:{gear,gear|armor::front,gear|armor::collar}) {
        char text[200]{};
        sprintf_s(text,"[PorterEditor5]\r\nCharacter=Bandit\r\nPorter=000000002C9D5EDF\r\nBandit=%016llX\r\nPorterExperimental=0\r\nBanditExperimental=0\r\nOriginal=0\r\n",previous);
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<text;
        Looks old,roundTrip;
        REQUIRE(readLooks(a.file,old) && old.porter==0x2C9D5EDF);
        REQUIRE(old.visual()==(previous&armor::collar?previous|armor::details:gear));
        REQUIRE(saveLooks(a.file,old) && readLooks(a.file,roundTrip) && roundTrip==old);
    }
    puts("PASS  Test 11 import including latent leg grenades");
    puts("PASS  One original, separate armor, independent hood and pouch controls, 64-bit round trip");
    a.data=Session{};a.publish();
    a.key('P');REQUIRE(a.data.draft==Looks{} && state.look==normal);
    puts("PASS  Bandit switch, deferred edits, per-figure settings, cancel and independent reset");
    a.focus(11);a.key(VK_RIGHT);
    REQUIRE((state.look&vestRig) && (state.look&vestLarge) && !(state.look&(bagL|bagR)));
    a.focus(12);a.key(VK_RIGHT);a.focus(13);a.key(VK_RIGHT);a.key(VK_RETURN);
    REQUIRE(readLooks(a.file,resume) && (resume.visual()&vestBags)==(vestLarge|vestRight|vestLeft));
    a.focus(10);a.key(VK_LEFT);REQUIRE(!(state.look&(vestRig|vestBags)));
    a.focus(12);a.key(VK_RIGHT);a.focus(3);a.key(VK_RIGHT);
    REQUIRE((state.look&bagL) && !(state.look&(vestRig|vestBags)));
    a.data=Session{};a.publish();
    REQUIRE(fs::remove(legacy) && fs::remove(file) && fs::remove(dir));
    a.click(310,top+2*a.rowStep()+7);REQUIRE(!(state.look&hood));
    a.click(50,height-32);REQUIRE(state.look==normal);
    a.key(VK_END);REQUIRE(a.scroll==a.data.start(2));a.key(VK_HOME);REQUIRE(!a.scroll);
    makeFonts(a);
    state.porterActive=true;state.observed=standard;state.mismatch=0;
    state.signal[4]=3;state.signal[1]=2;
    for (auto& s:state.cargoSignals)s=2;
    REQUIRE(language::isGerman(ERROR_SUCCESS,4) && !language::isGerman(ERROR_FILE_NOT_FOUND,4));
    for(unsigned lang=0;lang<256;++lang) REQUIRE(language::isGerman(ERROR_SUCCESS,lang)==(lang==4));
    const bool previousCombined=state.combined;
    state.combined=true;
    for(bool de:{false,true}) {
    language::german=de;
    REQUIRE(!wcscmp(language::text(L"Gesicht und Augen"),de?L"Gesicht und Augen":L"Face and eyes"));
    for(const auto& entry:language::lines) REQUIRE(!wcscmp(language::text(entry.source.data()),de?entry.source.data():entry.english));
    for (auto figure:{Figure::sam,Figure::porter,Figure::bandit,Figure::fragile}) for (bool freeMode:{false,true}) {
    if (freeMode && (figure==Figure::sam || figure==Figure::fragile)) continue;
    Looks rendered;
    rendered.figure=figure;
    rendered.porterExperimental=rendered.banditExperimental=freeMode;
    a.data={rendered,rendered,rendered};a.publish();state.observed=rendered.visual();
    const int rows=a.data.count();
    for(int j=0;j<a.data.pageCount();++j) {
        a.click(tabX+tabArea*(2*j+1)/(2*a.data.pageCount()),85);
        REQUIRE(a.data.section()==j && a.scroll==a.data.start(j));
    }
    for (const auto [cw,ch]:std::array<std::pair<int,int>,8>{{{1280,720},{1920,1080},{2560,1440},
        {3840,2160},{3440,1440},{5120,1440},{800,600},{1024,768}}}) {
        auto l=fit(cw,ch);
        REQUIRE(l.x>0 && l.y>0 && l.w+l.x<cw && l.h+l.y<ch && l.w>395);
        auto dc=CreateCompatibleDC(nullptr);
        BITMAPINFO info{};auto& header=info.bmiHeader;
        header.biSize=sizeof header;header.biWidth=l.w;header.biHeight=l.h;
        header.biPlanes=1;header.biBitCount=32;header.biSizeImage=4*l.w*l.h;
        void* pixels{};
        auto image=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        REQUIRE(dc && image && pixels);
        auto old=SelectObject(dc,image);
        auto X=[&](int x) {return MulDiv(x,l.w,width);};
        auto Y=[&](int y) {return MulDiv(y,l.h,height);};
        if (rendered.sam()) {
            for(int k=0;k<3;++k) {
                const int x=l.localX(X(412)),y=l.localY(Y(Menu::choiceTop+Menu::choiceStep*k+15));
                REQUIRE(a.choiceHit(x,y)==k && a.choiceHit(x,y+38)<0);
                auto expected=rendered;expected.figure=Menu::choices[k];expected.preset=true;
                a.click(x,y);REQUIRE(a.data.draft==expected && a.data.saved==rendered);
                REQUIRE(a.choiceHit(x,y)==-1);
                a.key(VK_ESCAPE);REQUIRE(a.data.draft==rendered);
            }
        }
        for (int i=0;i<rows;++i) {
            a.focus(i);
            const auto x=l.localX(X(377)),y=l.localY(Y(top+a.rowStep()*(i-a.scroll)+14));
            REQUIRE(a.hit(x,y)==i);
            a.render(dc,l.w,l.h);GdiFlush();
            REQUIRE(GetPixel(dc,X(25),Y(top+a.rowStep()*(i-a.scroll)+4))==selected);
            const int savedDC=SaveDC(dc);
            SetMapMode(dc,MM_ANISOTROPIC);SetWindowExtEx(dc,width,height,nullptr);
            SetViewportExtEx(dc,l.w,l.h,nullptr);
            SelectObject(dc,a.fonts[3]);
            RECT heading{};
            DrawTextW(dc,language::text(L"Charaktereditor"),-1,&heading,DT_SINGLELINE|DT_CALCRECT|DT_NOPREFIX);
            REQUIRE(heading.right<=278);
            SelectObject(dc,a.fonts[0]);
            RECT desc{0,0,tabArea-6,0};
            const int lines=DrawTextW(dc,language::text(a.hintText()),-1,&desc,DT_NOPREFIX|DT_WORDBREAK|DT_CALCRECT);
            REQUIRE(lines>0 && lines<=top-tabY-tabH-12);
            if (!i) {
                a.padMode=true;
                RECT padText{0,0,tabArea-6,0};
                const auto hint=DrawTextW(dc,language::text(a.hintText()),-1,&padText,DT_NOPREFIX|DT_WORDBREAK|DT_CALCRECT);
                REQUIRE(hint>0 && hint<=top-tabY-tabH-12 && padText.right<=tabArea-6);
                a.padMode=false;
            }
            RECT value{};
            DrawTextW(dc,language::text(a.data.label(i)),-1,&value,DT_SINGLELINE|DT_CALCRECT|DT_NOPREFIX);
            REQUIRE(value.right<=143);
            SelectObject(dc,a.fonts[1]);
            RECT label{};
            DrawTextW(dc,language::text(a.data.entry(i).label),-1,&label,DT_SINGLELINE|DT_CALCRECT|DT_NOPREFIX);
            REQUIRE(label.right<=264);
            RestoreDC(dc,savedDC);
        }
        printf("PASS  %dx%d panel %dx%d, %d labels, explanations and click targets\n",cw,ch,l.w,l.h,rows);
        if (ch==1080 || (de && (ch==720 || ch==2160))) for (const int idx:{-4,-3,-2,-1,0,1,2,3,6,9,10,13,14,15,16,20,21,23}) {
            if(idx>=rows) continue;
            a.focus(std::max(0,idx));a.padMode=idx<0;
            a.actionFocus=idx==-4?Menu::ActionFocus::cancel:idx==-3?Menu::ActionFocus::save:Menu::ActionFocus::rows;
            a.choice=idx==-1 && rendered.sam()?1:-1;a.discard=idx==-2?VK_ESCAPE:0;
            a.render(dc,l.w,l.h);GdiFlush();
            a.actionFocus=Menu::ActionFocus::rows;a.padMode=false;a.choice=-1;a.discard=0;
            BITMAPFILEHEADER fh{};fh.bfType=0x4d42;fh.bfOffBits=sizeof fh+sizeof header;fh.bfSize=fh.bfOffBits+header.biSizeImage;
            auto dest=preview.parent_path()/((de?"release-":"release-en-")+std::string(name(rendered.figure))+(freeMode?"-Free-":"-")+std::to_string(ch)+"-"+std::to_string(idx)+".bmp");
            std::ofstream f(dest,std::ios::binary);
            f.write(reinterpret_cast<char*>(&fh),sizeof fh);
            f.write(reinterpret_cast<char*>(&header),sizeof header);
            REQUIRE(f.write(static_cast<char*>(pixels),header.biSizeImage));
        }
        SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);
    }
    }
    }
    state.combined=previousCombined;
    puts("PASS  DE and EN labels, descriptions and hit targets, 256 language IDs and missing setting");
    for (auto font:a.fonts) if(font) DeleteObject(font);
    // Exercise combinations created through the actual rows, not just raw masks.
    for (auto model:{Figure::porter,Figure::bandit}) {
        Session session;session.draft.figure=model;
        unsigned seed=2003;
        for (int n=0;n<25000;++n) {
            seed=seed*1664525u+1013904223u;
            session.current=1+int(seed%unsigned(session.count()-1));
            if (n%151==0) session.action('G');
            else if (n%173==0) session.action('P');
            else session.change(seed&0x10000?1:-1);
            REQUIRE(valid(session.draft) && session.current<session.count());
            const auto b=session.draft.visual();
            if (model==Figure::porter) {
                REQUIRE(session.draft.experimental() || !(b&rack) || (b&pack));
                REQUIRE(!(b&vestBags) || ((b&vestRig) && !(b&(bagL|bagR))));
            } else if (!session.draft.experimental()) {
                REQUIRE(!(b&(arms|legs|armor::armBelts)) && ((b|scanner)&gear)==gear);
                REQUIRE(!(b&armor::front) || (b&armor::thighPlates));
            }
        }
    }
    puts("PASS  50000 row changes, independent profiles, import, all-off, undo, locked file, bottle and scanner");
}
}
DWORD WINAPI fakeInput(DWORD index,XINPUT_STATE* packet) {
    if (index!=1 || !packet) return ERROR_DEVICE_NOT_CONNECTED;
    packet->dwPacketNumber=17;packet->Gamepad.wButtons=XINPUT_GAMEPAD_A;
    return ERROR_SUCCESS;
}
static unsigned motorCalls{};
static XINPUT_VIBRATION lastMotor{};
DWORD WINAPI fakeMotor(DWORD index,XINPUT_VIBRATION* data) {
    if (index!=1 || !data) return ERROR_DEVICE_NOT_CONNECTED;
    ++motorCalls;lastMotor=*data;return ERROR_SUCCESS;
}
void checkControls(const wchar_t* destination) {
    PadInput buttons;
    XINPUT_GAMEPAD p{};ULONGLONG t=4000;
    auto event=[&](int flags=0,unsigned delta=16) {
        p.wButtons=WORD(flags);t+=delta;
        return buttons.sample(p,t);
    };
    REQUIRE(!event(XINPUT_GAMEPAD_A).active() && !event().active() && buttons.ready);
    for (const auto [flag,key]:std::array<std::pair<int,int>,3>{{
        {XINPUT_GAMEPAD_A,VK_SPACE},{XINPUT_GAMEPAD_B,VK_ESCAPE},{XINPUT_GAMEPAD_START,VK_RETURN}}}) {
        REQUIRE(!event(flag).active() && !event(flag,600).active());
        REQUIRE(event().key==key && !event().active());
    }
    for (const auto [flag,key]:std::array<std::pair<int,int>,10>{{
        {XINPUT_GAMEPAD_X,'G'},{XINPUT_GAMEPAD_Y,'M'},{XINPUT_GAMEPAD_BACK,'P'},
        {XINPUT_GAMEPAD_RIGHT_SHOULDER,VK_NEXT},{XINPUT_GAMEPAD_LEFT_SHOULDER,VK_PRIOR},
        {XINPUT_GAMEPAD_LEFT_THUMB,'R'},{XINPUT_GAMEPAD_RIGHT_THUMB,VK_CLEAR},
        {XINPUT_GAMEPAD_DPAD_RIGHT,VK_RIGHT},{XINPUT_GAMEPAD_DPAD_LEFT,VK_LEFT},{XINPUT_GAMEPAD_DPAD_DOWN,VK_DOWN}}}) {
        REQUIRE(event(flag).key==key && !event(flag,350).active());
        REQUIRE(event(flag,100).key==(key==VK_DOWN?VK_DOWN:0));
        REQUIRE(!event().active());
    }
    p.sThumbLY=20000;REQUIRE(event().key==VK_UP);p.sThumbLY=0;
    p.sThumbRX=-9000;REQUIRE(!event().active());
    p.sThumbRX=-32768;p.sThumbRY=32767;auto move=event(0,500);
    REQUIRE(move.yaw>0 && move.yaw<.17f && move.pitch<0 && move.pitch>-.07f);
    p={};p.bRightTrigger=212;REQUIRE(event().zoom==1 && event(0,500).zoom==0);
    p.bRightTrigger=110;event();p.bRightTrigger=212;REQUIRE(!event().active());
    p={};event();p.bLeftTrigger=255;REQUIRE(event().zoom==-1);
    buttons={};REQUIRE(!event().active() && !buttons.ready);
    p={};event();REQUIRE(buttons.ready);
    auto dummy=reinterpret_cast<HWND>(static_cast<uintptr_t>(0x123456));
    void* slot=reinterpret_cast<void*>(&fakeInput);auto before=slot;
    PadPort port;
    REQUIRE(!port.acquire(nullptr,&fakeInput,dummy) && !port.acquire(&slot,&fakeInput,nullptr));
    REQUIRE(port.acquire(&slot,&fakeInput,dummy) && slot!=before && !port.acquire(&slot,&fakeInput,dummy));
    void* out=reinterpret_cast<void*>(&fakeMotor);auto initialMotor=out;
    REQUIRE(!port.attachMotor(nullptr,&fakeMotor) && !port.attachMotor(&slot,&fakeMotor));
    REQUIRE(port.attachMotor(&out,&fakeMotor) && out!=initialMotor);
    REQUIRE(port.poll(t,p) && p.wButtons==XINPUT_GAMEPAD_A);
    REQUIRE(port.stopResult()==ERROR_SUCCESS && motorCalls==1 && !lastMotor.wLeftMotorSpeed && !lastMotor.wRightMotorSpeed);
    for(int n=0;n<100;++n) REQUIRE(port.poll(t+n,p) && motorCalls==1);
    XINPUT_VIBRATION force{48000,60000};
    REQUIRE(PadPort::forwardMotor(fakeMotor,1,&force,true)==ERROR_SUCCESS);
    REQUIRE(!lastMotor.wLeftMotorSpeed && !lastMotor.wRightMotorSpeed && force.wLeftMotorSpeed==48000 && force.wRightMotorSpeed==60000);
    REQUIRE(PadPort::forwardMotor(fakeMotor,0,&force,false)==ERROR_DEVICE_NOT_CONNECTED);
    REQUIRE(reinterpret_cast<PadPort::Write>(out)(1,&force)==ERROR_SUCCESS);
    REQUIRE(lastMotor.wLeftMotorSpeed==48000 && lastMotor.wRightMotorSpeed==60000);
    XINPUT_STATE live{};
    auto read=reinterpret_cast<PadPort::Read>(slot);
    REQUIRE(read(1,&live)==ERROR_SUCCESS && live.Gamepad.wButtons==XINPUT_GAMEPAD_A && live.dwPacketNumber==17);
    REQUIRE(read(0,&live)==ERROR_DEVICE_NOT_CONNECTED);
    live.Gamepad.bRightTrigger=200;live.Gamepad.sThumbLY=20000;
    REQUIRE(PadPort::filter(ERROR_DEVICE_NOT_CONNECTED,&live,true)==ERROR_DEVICE_NOT_CONNECTED);
    REQUIRE(live.Gamepad.wButtons==XINPUT_GAMEPAD_A && live.Gamepad.sThumbLY==20000);
    REQUIRE(PadPort::filter(ERROR_SUCCESS,&live,true)==ERROR_SUCCESS && live.dwPacketNumber==17);
    REQUIRE(!live.Gamepad.wButtons && !live.Gamepad.bRightTrigger && !live.Gamepad.sThumbLY);
    REQUIRE(read(1,&live)==ERROR_SUCCESS && live.Gamepad.wButtons==XINPUT_GAMEPAD_A);
    port.release();REQUIRE(slot==before && out==initialMotor && !port.attached() && !port.motorAttached());
    REQUIRE(port.acquire(&slot,&fakeInput,dummy));
    REQUIRE(port.attachMotor(&out,&fakeMotor));out=nullptr;
    REQUIRE(port.poll(t,p) && !port.motorAttached() && !out);
    slot=nullptr;REQUIRE(!port.poll(t,p) && !slot && !port.attached());
    puts("PASS  One stop per connection, zero both motor speeds, preserve request and restore outside the preview");

    state.combined=true;state.confirmDiscard=state.autoCamera=true;
    state.view.enabled=true;state.view.alternate=0;state.bound=Figure::porter;
    auto& viewport=state.view.viewport;viewport.drag=viewport.closeup=true;
    auto pulse=[&](ULONGLONG now){state.view.pulse=(now<<2)|unsigned(View::costume);};
    Menu ui;ui.log=silent;ui.view=View::costume;ui.viaTerminal=true;
    Looks sam;sam.figure=Figure::sam;ui.data={sam,sam,sam};
    auto press=[&](int key){ui.controller({key});};
    press(VK_UP);REQUIRE(ui.onActions());press(VK_UP);REQUIRE(ui.choice==2);
    press(VK_DOWN);REQUIRE(ui.onActions());press(VK_DOWN);REQUIRE(ui.choice==-1 && !ui.onActions());
    press(VK_DOWN);press(VK_SPACE);
    REQUIRE(ui.padMode && ui.data.draft.figure==Figure::porter && ui.data.draft.preset && !ui.discard);
    press(VK_DOWN);REQUIRE(ui.frameAt && ui.plannedShot.zoom==3);
    const auto at=ui.frameAt;
    pulse(at);ui.applyFrame(at-1);REQUIRE(!viewport.zoom);
    ui.focus(5);ui.applyFrame(at);REQUIRE(viewport.zoom==3 && !ui.frameAt);
    ui.planFrame(at);pulse(at+260);ui.applyFrame(at+260);REQUIRE(!viewport.zoom && ui.yaw>3.f);
    ui.controller({0,1,.01f,.01f});REQUIRE(ui.manual && viewport.zoom==1 && ui.tilt>0);
    press(VK_UP);REQUIRE(!ui.frameAt);press(VK_CLEAR);
    REQUIRE(!ui.manual && !viewport.zoom && !ui.tilt && !ui.yaw);
    ui.focus(1);press(VK_RIGHT);const auto edit=ui.data.draft;
    REQUIRE(edit!=sam && !edit.preset && !ui.discard);
    press(VK_ESCAPE);REQUIRE(ui.discard && !ui.acceptDiscard);
    press(VK_RIGHT);press(VK_RETURN);REQUIRE(ui.discard && ui.acceptDiscard);
    press(VK_ESCAPE);REQUIRE(!ui.discard && ui.data.draft==edit);
    press('M');press(VK_SPACE);REQUIRE(!ui.discard && ui.data.draft==edit);
    press('R');ui.click(302,680);REQUIRE(ui.discard && ui.data.draft==edit);
    ui.click(32,420);REQUIRE(!ui.discard && ui.data.draft==edit);
    press('G');REQUIRE(ui.discard);ui.click(288,420);REQUIRE(!ui.discard && ui.data.draft!=edit);
    ui.focus(0);press(VK_RIGHT);REQUIRE(ui.discard);press(VK_RIGHT);press(VK_SPACE);
    REQUIRE(!ui.discard && ui.data.draft.sam() && ui.data.saved==sam);
    press(VK_RIGHT);REQUIRE(ui.data.draft.isBandit() && !ui.discard);
    press(VK_NEXT);REQUIRE(ui.data.section()==1);press(VK_PRIOR);REQUIRE(!ui.data.section());
    press(VK_RIGHT);REQUIRE(ui.data.draft.isFragile() && !ui.discard);
    ui.focus(5);ui.planFrame(at);REQUIRE(ui.plannedShot.zoom==2);
    ui.suspend();REQUIRE(ui.suspended && !ui.frameAt && !ui.padMode);
    ui.stopView("offline");REQUIRE(!ui.discard && !ui.usingGame());
    for (auto body:{Figure::sam,Figure::porter,Figure::bandit,Figure::fragile}) for (bool experimental:{false,true}) {
        Looks style;style.figure=body;
        style.porterExperimental=style.banditExperimental=experimental;
        Menu nav;nav.log=silent;nav.data={style,style,style};
        auto action=[&](int k){nav.controller({k});};
        for (int tab=0;tab<nav.data.pageCount();++tab) {
            nav.focus(nav.data.start(tab));
            action(VK_UP);REQUIRE(nav.actionFocus==Menu::ActionFocus::save && nav.padInput.stopRepeat);
            action(VK_LEFT);REQUIRE(nav.actionFocus==Menu::ActionFocus::cancel);
            action(VK_RIGHT);REQUIRE(nav.actionFocus==Menu::ActionFocus::save);
            action(VK_DOWN);REQUIRE(!nav.onActions() && nav.data.current==nav.data.start(tab) && nav.choice<0);
            if (body==Figure::sam) for (int n=0;n<3;++n) action(VK_DOWN);
            else nav.focus(nav.data.start(tab+1)-1);
            action(VK_DOWN);REQUIRE(nav.actionFocus==Menu::ActionFocus::save);
            action(VK_UP);REQUIRE(!nav.onActions() && nav.data.draft==style);
            REQUIRE(body==Figure::sam?nav.choice==2:nav.data.current==nav.data.start(tab+1)-1);
            nav.inputMode(false);
        }
        if (body==Figure::bandit) {
            nav.focus(nav.data.start(2));REQUIRE(nav.data.entry(nav.data.current).mask==armor::respirator);
            REQUIRE(!wcscmp(nav.data.label(nav.data.current),L"Filtermaske"));
            action(VK_SPACE);REQUIRE(!wcscmp(nav.data.label(nav.data.current),L"Stoffmaske"));
        }
    }
    {
        const auto path=fs::path(destination).parent_path()/"release-controller-save.ini";
        REQUIRE(!fs::exists(path));
        Menu save;save.log=silent;save.file=path.c_str();
        Looks baseLook;baseLook.figure=Figure::bandit;
        save.data={baseLook,baseLook,baseLook};save.viaTerminal=true;save.view=View::costume;
        save.focus(save.data.start(2));save.controller({VK_SPACE});
        const auto draft=save.data.draft;REQUIRE(draft!=baseLook);
        XINPUT_GAMEPAD input{};ULONGLONG tick=1000;
        auto feed=[&](WORD b){input.wButtons=b;save.controller(save.padInput.sample(input,tick+=500));};
        feed(0);feed(XINPUT_GAMEPAD_DPAD_UP);feed(XINPUT_GAMEPAD_DPAD_UP);
        REQUIRE(save.actionFocus==Menu::ActionFocus::save);
        feed(0);feed(XINPUT_GAMEPAD_DPAD_LEFT);feed(0);feed(XINPUT_GAMEPAD_A);feed(0);
        REQUIRE(save.discard && !fs::exists(path));
        feed(XINPUT_GAMEPAD_B);feed(0);
        REQUIRE(!save.discard && save.usingGame() && save.data.draft==draft);
        feed(XINPUT_GAMEPAD_DPAD_UP);feed(0);feed(XINPUT_GAMEPAD_A);
        REQUIRE(save.onActions() && !fs::exists(path));
        state.bound=Figure::bandit;
        feed(0);
        Looks loaded;REQUIRE(!save.usingGame() && save.data.saved==draft);
        REQUIRE(readStartup(path.c_str(),loaded) && loaded==draft);
        REQUIRE(fs::remove(path));
    }
    puts("PASS  D-pad reaches Save on every tab, A saves on release, retry after cancel, mask labels, saved outfit reloaded");
    state.autoCamera=state.confirmDiscard=false;
    // Independent backpack / scanner changes, incomplete cycles and re-equips.
    WearCycle attachments;attachments.enabled=true;
    constexpr auto both=rack|extended|faceBits(3);
    for (unsigned device=0;device<2;++device) {
        const auto serial=device+1;
        attachments.begin(serial);
        auto tick=[&](bool carry,bool complete=true){
            attachments.sample(device,BYTE(carry));attachments.sample(1-device,1);
            if (complete) attachments.sample(6,0);
            attachments.begin(serial);
            return attachments.apply(both,serial);
        };
        REQUIRE(tick(true)==both);
        for(int n=0;n<100;++n) {
            REQUIRE(tick(false,false)==both && tick(false)==both);
            REQUIRE(tick(false)==(device?both|scanner:faceBits(3)));
            REQUIRE(attachments.apply(both,serial+1)==both);
            REQUIRE(tick(true)==both);
        }
    }
    puts("PASS  200 independent field backpack / Odradek removal and re-equip cycles, unchanged face selection");
    puts("PASS  XInput neutral, release, reconnect, restore, camera priority, controller buttons and discard guard");
}

void checkPreview(const wchar_t* exe,const wchar_t* destination) {
    Menu ui;makeFonts(ui);ui.file=exe;
    const auto folder=std::filesystem::path(destination).parent_path();
    Preview pv; // Old software renderer is an offline geometry fixture only.
    ui.data.running.figure=Figure::porter;ui.data.draft.figure=Figure::bandit;
    REQUIRE(ui.data.deferred());
    const auto l=fit(1600,900);
    auto dc=CreateCompatibleDC(nullptr);
    BITMAPINFO info{};auto& h=info.bmiHeader;
    h.biSize=sizeof h;h.biWidth=l.w;h.biHeight=-l.h;h.biPlanes=1;h.biBitCount=32;
    h.biSizeImage=4*l.w*l.h;
    void* pixels=nullptr;
    HBITMAP bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    REQUIRE(dc && bmp && pixels);auto prev=SelectObject(dc,bmp);
    auto shot=[&](const char*) {
        REQUIRE(pv.update(exe,ui.data.draft,472,535) && !pv.image.empty());
        REQUIRE(pv.figure==ui.data.draft.figure && pv.look==ui.data.draft.visual());
    };
    ui.data.saved.figure=Figure::bandit;
    ui.focus(16);ui.data.action('G');pv.reset();shot("base");
    auto first=pv.image;
    REQUIRE(pv.baseRenders==1 && fixedModelPart(true,0) && fixedModelPart(false,3));
    REQUIRE(!fixedModelPart(true,84) && !fixedModelPart(true,17) && !fixedModelPart(false,60));
    ui.data.change(1);shot("mask");REQUIRE(pv.image!=first && pv.baseRenders==1);
    ui.data.action('G');shot("reset");REQUIRE(pv.image==first && pv.baseRenders==1);
    ui.data.action('G');pv.reset(true);shot("rear");
    pv.turn(-.8f);pv.scale(2.5f,.50f);shot("belts");
    ui.data.action('R');ui.focus(0);pv.reset();pv.turn(.38f);shot("original");
    auto unarmored=pv.image;
    REQUIRE(pv.baseRenders==4);
    ui.data.action('P');shot("armor");REQUIRE(pv.baseRenders==4 && pv.image!=unarmored);
    ui.data.action('R');shot("restore");REQUIRE(pv.baseRenders==4 && pv.image==unarmored);
    ui.data.draft=Looks{};pv.reset();pv.turn(-.20f);shot("porter");
    REQUIRE(pv.baseRenders==5);
    auto before=pv.image;pv.move(90,0,400,600);shot("side");REQUIRE(pv.image!=before);
    REQUIRE(pv.baseRenders==6);
    ui.data.running.figure=Figure::bandit;ui.data.draft=ui.data.saved;ui.data.action('G');
    ui.focus(16);ui.log=silent;pv.reset();shot("details");
    REQUIRE(pv.baseRenders==7 && pv.image==first);
    {
        Menu nativePanel;makeFonts(nativePanel);
        nativePanel.view=View::costume;state.combined=true;
        state.bound=Figure::porter;
        const auto a=fit(1600,900);
        REQUIRE(a.w==l.w && a.h==l.h && nativePanel.usingGame());
        nativePanel.render(dc,a.w,a.h);GdiFlush();
        BITMAPFILEHEADER fh{};fh.bfType=0x4d42;fh.bfOffBits=sizeof fh+sizeof h;fh.bfSize=fh.bfOffBits+h.biSizeImage;
        nativePanel.data.draft.figure=Figure::fragile;nativePanel.data.current=5;
        state.bound=Figure::fragile;
        nativePanel.render(dc,a.w,a.h);GdiFlush();
        std::ofstream f(folder/"release-native-panel.bmp",std::ios::binary);
        f.write(reinterpret_cast<char*>(&fh),sizeof fh);
        f.write(reinterpret_cast<char*>(&h),sizeof h);
        f.write(reinterpret_cast<char*>(pixels),h.biSizeImage);
        for (auto font:nativePanel.fonts) DeleteObject(font);
        state.combined=false;
    }
    puts("PASS  Fixed body and depth cache, camera changes, mask, armor and exact restore");
    HWND tool=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",nullptr,WS_POPUP,0,0,l.w,l.h,nullptr,nullptr,nullptr,nullptr);
    REQUIRE(tool);
    auto mouse=[&](UINT id,int x,int y) {ui.pointer(tool,id,0,MAKELPARAM(x,y));};
    constexpr int sw=0;
    REQUIRE(ui.data.current==16);
    mouse(WM_LBUTTONUP,sw+MulDiv(372,l.w-sw,width),MulDiv(top+14,l.h,height));
    REQUIRE(ui.data.draft.visual()==gear);
    mouse(WM_LBUTTONDOWN,sw+MulDiv(372,l.w-sw,width),MulDiv(top+14,l.h,height));
    mouse(WM_LBUTTONUP,sw+MulDiv(372,l.w-sw,width),MulDiv(top+14,l.h,height));
    REQUIRE(ui.data.draft.visual()==(gear|armor::respirator));
    // Entering the display area and releasing over a control is not a click.
    // Exercise the actual message handler on an invisible fixture window.
    SetWindowLongPtrW(tool,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(&ui));
    ui.shield=tool;
    auto retained=ui.data.draft;
    REQUIRE(windowProc(tool,WM_MOUSEACTIVATE,0,0)==MA_NOACTIVATEANDEAT && ui.data.draft==retained);
    ui.shield=nullptr;
    mouse(WM_LBUTTONDOWN,sw+MulDiv(372,l.w-sw,width),MulDiv(top+14,l.h,height));
    mouse(WM_LBUTTONUP,sw+MulDiv(372,l.w-sw,width),MulDiv(693,l.h,height));
    REQUIRE(ui.data.draft==retained && !ui.ioError);
    SetWindowLongPtrW(tool,GWLP_USERDATA,0);
    REQUIRE(DestroyWindow(tool));
    ui.data.draft.figure=Figure::sam;
    REQUIRE(fit(1600,900).w==l.w);
    REQUIRE(!pv.update(exe,ui.data.draft,200,200));
    SelectObject(dc,prev);DeleteObject(bmp);DeleteDC(dc);
    for (auto font:ui.fonts) DeleteObject(font);
    for (const auto fig:{Figure::porter,Figure::bandit}) {
        Looks view;view.figure=fig;view.preset=true;
        Preview p;
        REQUIRE(p.update(exe,view,920,1070));
        const auto still=p.image;
        p.drag=true;REQUIRE(p.update(exe,view,920,1070) && p.h<=540 && p.image!=still);
        p.drag=false;REQUIRE(p.update(exe,view,920,1070) && p.image==still);
        p.scrolling=true;p.scale(1.4f,.45f);
        REQUIRE(p.update(exe,view,920,1070) && p.h<=540);
        p.scrolling=false;REQUIRE(p.update(exe,view,920,1070) && p.h==1200);
        const auto zoomed=p.image;
        p.dirty=true;REQUIRE(p.update(exe,view,920,1070) && p.image==zoomed);
    }
    puts("PASS  Reduced work in motion and exact final frames for both NPCs");
    if (GetEnvironmentVariableW(L"PORTER_PREVIEW_BENCH",nullptr,0)) {
        using Clock=std::chrono::steady_clock;
        for (const auto fig:{Figure::porter,Figure::bandit}) {
            Looks view;view.figure=fig;view.preset=true;
            Preview p;
            for (auto hgt:{640,1200}) for (bool moving:{false,true}) {
                p.reset();p.drag=moving;
                int wid=hgt*9/10;
                REQUIRE(p.update(exe,view,wid,hgt));
                double t[65]{};
                for (auto& value:t) {
                    p.turn(.09f);
                    auto startTime=Clock::now();
                    REQUIRE(p.update(exe,view,wid,hgt));
                    value=std::chrono::duration<double,std::milli>(Clock::now()-startTime).count();
                }
                std::sort(std::begin(t),std::end(t));
                std::printf("ROTATE %s %s viewport=%d render=%dx%d median=%.2f ms p95=%.2f ms\n",
                    name(fig),moving?"moving":"full",hgt,p.w,p.h,t[32],t[61]);
            }
        }
    }
    puts("PASS  Offline geometry fixtures, original streams. Terminal panel, pointer and keyboard isolation");
}
int wmain(int argc,wchar_t** argv) {
    if (argc!=3) return 2;
    wchar_t env[1024]{};
    if (const DWORD len=GetEnvironmentVariableW(L"PORTER_TEST_LOOK",env,1024)) {
        REQUIRE(len<1024);
        Looks user;REQUIRE(readLooks(env,user));
        Looks started;REQUIRE(readStartup(env,started));
        REQUIRE(started.fragile==user.fragile && started.porter==user.porter && started.bandit==user.bandit);
        if (started.sam()) REQUIRE(!started.visual() && !started.preset);
        printf("PASS  Installed profile starts as %s with personal NPC looks retained\n",name(started.figure));
        const auto dest=fs::path(argv[2]).parent_path()/"upgrade-release.ini";
        REQUIRE(saveLooks(dest.c_str(),user));Looks restored;
        REQUIRE(readLooks(dest.c_str(),restored) && restored==user);
        REQUIRE(fs::remove(dest));puts("PASS  Installed profile import and round trip on a private copy");
    }
    offline(argv[1]);testUI(argv[2]);checkPreview(argv[1],argv[2]);checkControls(argv[2]);
}
