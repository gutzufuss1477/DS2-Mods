#include "platform.hpp"
#include "config.hpp"
#include "baseline.hpp"
#include "visibility.hpp"

constexpr u32 ImageSize=0x0B292000;
constexpr u32 Timestamp=0x6A3DAE46;
constexpr u32 CallRva=0xB3DC22;
constexpr u32 AtomicRva=CallRva-2;
constexpr u32 CookieRva=0x2AC7EA0;
constexpr u64 OriginalWord=0xC501F8A279E8CC33ull;
static u8* g_base=nullptr;
static volatile long g_enabled=0;
static u8* g_relay=nullptr;
static u64 g_patchWord=0;
static wchar_t g_iniPath[1024]={};
static wchar_t g_logPath[1024]={};
static Handle g_module=nullptr;
static Handle g_mutex=nullptr;
static volatile long g_reported[5]={};
static volatile long g_crystalReported=0;
extern "C" {
    void (*g_original_cookie)(u64)=nullptr;
    void backpack_visibility_epilogue();
}

static void log_text(const char* message,bool create=false) {
#ifdef BACKPACK_VISIBILITY_TEST
    (void)message;(void)create;
#else
    if(!g_logPath[0])return;
    Handle file=CreateFileW(g_logPath,create?0x40000000:4,3,nullptr,create?2:4,0x80,nullptr);
    if(file==(Handle)(s64)-1)return;
    u32 length=0,written=0;while(message[length])++length;
    WriteFile(file,message,length,&written,nullptr);CloseHandle(file);
#endif
}
extern "C" void backpack_visibility_after_update(u8* exitCursor) {
    if(!_InterlockedCompareExchange(&g_enabled,0,0)||!g_base||!exitCursor)return;
    u8* info=exitCursor;
    s32 context=visibility::context(g_base,info);
    // Only compare candidate addresses until matched to a freshly resolved
    // local info. Never dereference an unvalidated interior/native cursor.
    if(context<0&&(u64)exitCursor>=0x5450) {
        info=(u8*)((u64)exitCursor-0x5450);
        context=visibility::context(g_base,info);
    }
    if(context<0)return;
    const auto counts=visibility::hide_attachments(g_base,info);
    if(counts.meshes&&_InterlockedCompareExchange(&g_reported[context],1,0)==0) {
        static const char* messages[]={
            "LOCAL_BACKPACK_0=RENDER_HIDE_REACHED\r\n",
            "LOCAL_BACKPACK_1=RENDER_HIDE_REACHED\r\n",
            "LOCAL_BACKPACK_2=RENDER_HIDE_REACHED\r\n",
            "EQUIPMENT_PREVIEW=RENDER_HIDE_REACHED\r\n",
            "GAMEPLAY_BACKPACK=RENDER_HIDE_REACHED\r\n"};
        log_text(messages[context]);
    }
    if(counts.crystals&&_InterlockedCompareExchange(&g_crystalReported,1,0)==0)
        log_text("CHIRAL_CRYSTAL_CONTAINER=RENDER_HIDE_REACHED\r\n");
}
static bool paths() {
    wchar_t path[1024];
    const u32 count=GetModuleFileNameW(g_module,path,1024);
    if(!count||count>=1024)return false;
    u32 prefix=count;
    while(prefix&&path[prefix-1]!=L'\\'&&path[prefix-1]!=L'/')--prefix;
    if(!prefix||prefix+64>=1024)return false;
    for(u32 i=0;i<prefix;++i)g_iniPath[i]=g_logPath[i]=path[i];
    constexpr wchar_t ini[]=L"DS2_BackpackVisibility.ini";
    constexpr wchar_t log[]=L"DS2_BackpackVisibility.log";
    for(u32 i=0;i<sizeof(ini)/sizeof(*ini);++i)g_iniPath[prefix+i]=ini[i];
    for(u32 i=0;i<sizeof(log)/sizeof(*log);++i)g_logPath[prefix+i]=log[i];
    return true;
}
static int read_config() {
    wchar_t value[32];
    const u32 count=GetPrivateProfileStringW(L"BackpackVisibility",
        L"HideAttachmentsAndCrystalContainer",L"1",value,32,g_iniPath);
    return count==31?-1:parse_switch(value);
}
static bool validate_pe(u8* base) {
    if(!base||at<u16>(base,0)!=0x5A4D)return false;
    const u32 pe=at<u32>(base,0x3C);
    if(pe<0x40||pe>0x1000)return false;
    return at<u32>(base,pe)==0x4550&&at<u16>(base,pe+4)==0x8664&&
        at<u16>(base,pe+24)==0x20B&&at<u32>(base,pe+8)==Timestamp&&
        at<u32>(base,pe+0x50)==ImageSize;
}
static bool find_image() {
    u8* main=(u8*)GetModuleHandleW(nullptr);
    if(validate_pe(main)){g_base=main;return true;}
    // Support the same separately mapped image layout as the main Backpack ASI.
    for(u64 addr=0x10000;addr<0x7FFFFFFF0000ull;) {
        MemoryInfo memory={};
        if(!VirtualQuery((void*)addr,&memory,sizeof(memory)))break;
        const u64 next=(u64)memory.base+memory.size;
        if(next<=addr)break;
        if(memory.base==memory.allocationBase&&memory.state==0x1000&&
           !(memory.protect&0x101)&&(memory.protect&0xEE)&&memory.size>=0x2000&&
           validate_pe((u8*)memory.base)) {
            g_base=(u8*)memory.base;return true;
        }
        addr=next;
    }
    return false;
}
static bool validate_context() {
    for(const auto& sig:Signatures)
        if(!equal_bytes(g_base+sig.rva,sig.bytes,sig.size))return false;
    return true;
}
static bool rel32_fits(const u8* destination) {
    const s64 distance=(s64)(u64)destination-(s64)(u64)(g_base+CallRva+5);
    return distance>=-2147483648ll&&distance<=2147483647ll;
}
static bool finalize_relay(u8* relay) {
    if(!relay)return false;
    if(!rel32_fits(relay)){VirtualFree(relay,0,0x8000);return false;}
    const u8 jump[]={0xFF,0x25,0,0,0,0};
    copy_bytes(relay,jump,6);
    const u64 target=(u64)&backpack_visibility_epilogue;
    copy_bytes(relay+6,&target,8);
    u32 previous=0;
    if(!VirtualProtect(relay,0x1000,0x20,&previous)||
       !FlushInstructionCache(GetCurrentProcess(),relay,14)) {
        VirtualFree(relay,0,0x8000);return false;
    }
    g_relay=relay;return true;
}
static bool prepare_relay() {
    const u64 aligned=((u64)g_base+CallRva)&~0xFFFFull;
    const u64 first=((u64)g_base+ImageSize+0xFFFF)&~0xFFFFull;
    if(finalize_relay((u8*)VirtualAlloc((void*)first,0x1000,0x3000,4)))return true;
    for(u64 delta=0x10000;delta<=0x7FFF0000;delta+=0x10000) {
        const u64 candidates[]={aligned+delta,aligned>delta?aligned-delta:0};
        for(u64 candidate:candidates) {
            if(!candidate||candidate==first)continue;
            if(finalize_relay((u8*)VirtualAlloc((void*)candidate,0x1000,0x3000,4)))return true;
        }
    }
    return false;
}
// The unchanged E8 opcode and its displacement fit inside one aligned qword.
// CAS prevents a torn call target. Both the old target and the prebuilt relay
// stay executable; a concurrent invocation can safely use either instruction.
static bool exchange_patch(u64 expected,u64 replacement) {
    u8* address=g_base+AtomicRva;
    if((u64)address&7)return false;
    u32 previous=0;
    if(!VirtualProtect(address,8,0x40,&previous))return false;
    const bool changed=(u64)_InterlockedCompareExchange64((volatile s64*)address,
        (s64)replacement,(s64)expected)==expected;
    bool ok=changed&&FlushInstructionCache(GetCurrentProcess(),address,8);
    u32 ignored=0;
    const bool protectionRestored=VirtualProtect(address,8,previous,&ignored)!=0;
    return ok&&protectionRestored;
}
static bool install_patch() {
    if(!g_relay||!rel32_fits(g_relay))return false;
    const s32 displacement=(s32)((s64)(u64)g_relay-(s64)(u64)(g_base+CallRva+5));
    g_patchWord=OriginalWord;
    copy_bytes((u8*)&g_patchWord+3,&displacement,4);
    return exchange_patch(OriginalWord,g_patchWord);
}
static bool restore_patch() {
    if(at<u64>(g_base,AtomicRva)==OriginalWord)return true;
    return exchange_patch(g_patchWord,OriginalWord);
}
static u32 __stdcall worker(void*) {
    if(!paths())return 1;
    log_text("DS2 Backpack Visibility Add-on 1.0.0\r\n"
             "target=DS2.exe 1.10.89.0\r\n",true);
    const int enabled=read_config();
    if(enabled<0){log_text("status=INVALID_INI_NO_PATCHES\r\n");return 2;}
    if(!enabled){log_text("status=DISABLED_NO_PATCHES\r\n");return 0;}
    Sleep(1200);
    for(u32 attempt=0;attempt<30&&!find_image();++attempt)Sleep(1000);
    if(!g_base){log_text("status=UNSUPPORTED_IMAGE_NO_PATCHES\r\n");return 3;}
    if(!validate_context()){log_text("status=SIGNATURE_OR_CONFLICT_REJECTED_NO_PATCHES\r\n");return 4;}
    if(!prepare_relay()){log_text("status=RELAY_FAILED_NO_PATCHES\r\n");return 5;}
    Handle pinned=nullptr;
    if(!GetModuleHandleExW(5,(const wchar_t*)&worker,&pinned)) {
        VirtualFree(g_relay,0,0x8000);g_relay=nullptr;
        log_text("status=PIN_FAILED_NO_PATCHES\r\n");return 6;
    }
    g_original_cookie=(void (*)(u64))(g_base+CookieRva);
    // All state is prepared before publishing the one aligned call update.
    _InterlockedCompareExchange(&g_enabled,1,0);
    if(!install_patch()) {
        _InterlockedCompareExchange(&g_enabled,0,1);
        log_text(restore_patch()?"status=INSTALL_FAILED_RESTORED\r\n":
                                "status=INSTALL_FAILED_ROLLBACK_INCOMPLETE\r\n");
        return 7;
    }
    log_text("status=PATCH_APPLIED\r\n"
             "HideAttachmentsAndCrystalContainer=1\r\n"
             "scope=LOCAL_MODULES_NATIVE_CHARMS_CHIRAL_CONTAINER\r\n"
             "config_reload=GAME_RESTART\r\n");
    return 0;
}
#ifndef BACKPACK_VISIBILITY_TEST
extern "C" int __stdcall DllMain(Handle module,u32 reason,void*) {
    if(reason!=1)return 1;
    g_module=module;DisableThreadLibraryCalls(module);
    g_mutex=CreateMutexW(nullptr,0,L"Local\\DS2_BackpackVisibility_Addon_v1");
    if(!g_mutex||GetLastError()==183)return 1;
    Handle thread=CreateThread(nullptr,0,worker,nullptr,0,nullptr);
    if(thread)CloseHandle(thread);
    return 1;
}
#endif
