#include "windows.h"

extern "C" void* memcpy(void* destination,const void* source,SIZE_T count){
    u8* out=(u8*)destination;
    const u8* in=(const u8*)source;
    for(SIZE_T i=0;i<count;i++)out[i]=in[i];
    return destination;
}

#define MOD_VERSION "1.1.0"
#define EXPECTED_TIMESTAMP 0x6A3DAE46u
#define EXPECTED_IMAGE_SIZE 0x0B292000u
#define SIGNATURE_SIZE 20u

static HMODULE g_self=0;
static HANDLE g_log=INVALID_HANDLE_VALUE;
static bool g_debugLog=false;

enum Feature : u32 {
    Proximity=1, Restricted=2, Whitelist=4, Slopes=8, UnevenGround=16, Obstacles=32
};

struct Edit{
    u32 feature;
    u8 offset;
    u8 value;
};

struct PatchDefinition{
    const char* name;
    u64 rva;
    u8 expected[SIGNATURE_SIZE];
    Edit edits[3];
};

struct PatchRuntime{
    const PatchDefinition* definition;
    u8* address;
    DWORD originalProtection;
    bool enabled;
    bool original;
    bool changedByUs;
    u8 desired[SIGNATURE_SIZE];
};

// RVAs identify the start of each signature. Edits are byte offsets within it.
static constexpr PatchDefinition SITES[]={
    {"NearbyFacility",0x01337820,
     {0x40,0x53,0x41,0x54,0x41,0x57,0x48,0x81,0xEC,0x10,0x04,0x00,0x00,0x48,0x8B,0x05,0xCC,0x1F,0x68,0x02},
     {{Proximity,0,0xC3}}},
    {"UnconstructableArea",0x01339AE0,
     {0x4C,0x8B,0xDC,0x49,0x89,0x5B,0x20,0x56,0x57,0x41,0x54,0x41,0x56,0x41,0x57,0x48,0x81,0xEC,0x30,0x03},
     {{Restricted,0,0xC3}}},
    {"PermittedArea",0x01336530,
     {0x48,0x89,0x5C,0x24,0x08,0x57,0x48,0x83,0xEC,0x40,0x48,0x8B,0x5A,0x08,0x48,0x8B,0xFA,0xE8,0x6A,0xA5},
     {{Whitelist,0,0xC3}}},
    // Take the existing success edges before the reason list and invalid flag are written.
    {"CheckGround",0x0133E2D7,
     {0x0F,0x4C,0xC1,0x85,0xC0,0x75,0x4E,0x8B,0x96,0x28,0x04,0x00,0x00,0x48,0x8D,0x8E,0x28,0x04,0x00,0x00},
     {{Slopes,5,0xEB}}},
    {"CheckCollisionPlayerToFacility",0x013376E8,
     {0xE8,0x13,0x9A,0x11,0x01,0x85,0xC0,0x74,0x58,0x8B,0x97,0xE8,0x03,0x00,0x00,0x48,0x8D,0x8F,0xE8,0x03},
     {{Obstacles,7,0xEB}}},
    // Compare the sampled height span with itself. JBE enters the normal alignment
    // path, leaving the no-samples branch and min/max heights intact.
    {"AroundOutTransform",0x01331E6C,
     {0xC5,0xFA,0x5A,0xC0,0xC5,0xF9,0x2F,0xC8,0x0F,0x86,0xD8,0x00,0x00,0x00,0xB9,0x30,0x00,0x00,0x00,0xC5},
     {{UnevenGround,7,0xC9}}},
    // Keep the cell evaluator and all its other results. The seven callers test
    // AL == 0x3B for success. Replace only obstacle (0x2A) and slope (0x2E).
    {"CellObstacle",0x0132C5AD,
     {0xB0,0x2A,0xE9,0x6F,0xFF,0xFF,0xFF,0xB0,0x26,0xE9,0x68,0xFF,0xFF,0xFF,0xB0,0x25,0xE9,0x61,0xFF,0xFF},
     {{Obstacles,1,0x3B}}},
    {"CellTerrain",0x0132C79E,
     {0xB8,0x2A,0x00,0x00,0x00,0xB9,0x2E,0x00,0x00,0x00,0x0F,0x44,0xC1,0xEB,0x02,0xB0,0x2A,0x48,0x8B,0x5C},
     {{Obstacles,1,0x3B},{Slopes,6,0x3B},{Obstacles,16,0x3B}}}
};
static constexpr u32 SITE_COUNT=sizeof(SITES)/sizeof(SITES[0]);

static constexpr bool validSites(){
    for(u32 i=0;i<SITE_COUNT;i++){
        const PatchDefinition& site=SITES[i];
        if(site.rva+SIGNATURE_SIZE>EXPECTED_IMAGE_SIZE)return false;
        for(u32 j=0;j<i;j++){
            if(site.rva<SITES[j].rva+SIGNATURE_SIZE && SITES[j].rva<site.rva+SIGNATURE_SIZE)return false;
        }
        u32 used=0;
        for(const Edit& edit:site.edits){
            if(!edit.feature)continue;
            if(edit.offset>=SIGNATURE_SIZE || (used&(1u<<edit.offset)))return false;
            used|=1u<<edit.offset;
        }
        if(!used)return false;
    }
    return true;
}
static_assert(validSites(),"invalid or overlapping construction patches");

static bool bytesEqual(const u8* left,const u8* right,u32 count){
    if(!left||!right)return false;
    for(u32 i=0;i<count;i++)if(left[i]!=right[i])return false;
    return true;
}

static u32 readU32(const u8* source){
    return (u32)source[0]|((u32)source[1]<<8)|((u32)source[2]<<16)|((u32)source[3]<<24);
}

static u16 readU16(const u8* source){
    return (u16)((u16)source[0]|((u16)source[1]<<8));
}

static void modulePath(WCHAR* out,const WCHAR* name){
    if(!out||!name)return;
    out[0]=0;
    DWORD length=GetModuleFileNameW(g_self,out,520);
    if(!length||length>=520){out[0]=0;return;}
    DWORD slash=0;
    for(DWORD i=0;i<length;i++)if(out[i]==L'\\'||out[i]==L'/')slash=i+1;
    DWORD j=0;
    while(name[j]&&slash+j+1<520){out[slash+j]=name[j];j++;}
    if(name[j]){out[0]=0;return;}
    out[slash+j]=0;
}

static WCHAR lowerAscii(WCHAR value){
    return value>=L'A'&&value<=L'Z'?(WCHAR)(value+(L'a'-L'A')):value;
}

static bool equalsInsensitive(const WCHAR* left,const WCHAR* right){
    if(!left||!right)return false;
    u32 i=0;
    while(left[i]&&right[i]){
        if(lowerAscii(left[i])!=lowerAscii(right[i]))return false;
        i++;
    }
    return left[i]==0&&right[i]==0;
}

static bool boolIni(const WCHAR* key,bool fallback){
    WCHAR path[520],value[32];
    modulePath(path,L"ds2_construction_anywhere.ini");
    if(!path[0])return fallback;
    value[0]=0;
    GetPrivateProfileStringW(L"ConstructionAnywhere",key,fallback?L"1":L"0",value,32,path);
    if(equalsInsensitive(value,L"1")||equalsInsensitive(value,L"true")||
       equalsInsensitive(value,L"yes")||equalsInsensitive(value,L"on"))return true;
    if(equalsInsensitive(value,L"0")||equalsInsensitive(value,L"false")||
       equalsInsensitive(value,L"no")||equalsInsensitive(value,L"off"))return false;
    return false;
}

static bool isDs2Process(HMODULE game){
    WCHAR path[520];
    DWORD length=GetModuleFileNameW(game,path,520);
    if(!length||length>=520)return false;
    DWORD start=0;
    for(DWORD i=0;i<length;i++)if(path[i]==L'\\'||path[i]==L'/')start=i+1;
    const WCHAR wanted[]=L"ds2.exe";
    DWORD j=0;
    while(wanted[j]){
        if(start+j>=length||lowerAscii(path[start+j])!=wanted[j])return false;
        j++;
    }
    return start+j==length;
}

static void logRaw(const char* text,DWORD length){
    if(!g_debugLog||g_log==INVALID_HANDLE_VALUE||!text||!length)return;
    DWORD written=0;
    WriteFile(g_log,text,length,&written,0);
    FlushFileBuffers(g_log);
}

static void openDebugLog(){
    if(!g_debugLog)return;
    WCHAR path[520];
    modulePath(path,L"ds2_construction_anywhere.log");
    if(!path[0])return;
    g_log=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    if(g_log!=INVALID_HANDLE_VALUE){
        const char header[]=
            "DS2 Construction Anywhere v" MOD_VERSION "\r\n"
            "Expected target: Steam PC 1.10.89.0\r\n"
            "Scope: selected construction, terrain and obstacle checks.\r\n";
        logRaw(header,(DWORD)(sizeof(header)-1));
    }
}

static void closeDebugLog(){
    if(g_log==INVALID_HANDLE_VALUE)return;
    FlushFileBuffers(g_log);
    CloseHandle(g_log);
    g_log=INVALID_HANDLE_VALUE;
}

static void logCritical(const char* text,DWORD length){
    if(g_log==INVALID_HANDLE_VALUE){
        g_debugLog=true;
        openDebugLog();
    }
    logRaw(text,length);
}

static bool readBuildMetadata(const u8* base,u32* timestamp,u32* imageSize){
    if(!base||!timestamp||!imageSize)return false;
    if(readU16(base)!=0x5A4Du)return false;
    u32 pe=readU32(base+0x3C);
    if(pe<0x40||pe>=0x2000||readU32(base+pe)!=0x00004550u)return false;
    if(readU16(base+pe+4)!=0x8664u)return false;
    if(readU16(base+pe+20)<0x00F0u||readU16(base+pe+24)!=0x020Bu)return false;
    *timestamp=readU32(base+pe+8);
    *imageSize=readU32(base+pe+0x50);
    return true;
}

static void logSite(const PatchDefinition* site){
    DWORD length=0;
    while(site->name[length])length++;
    logRaw(site->name,length);
    logRaw("\r\n",2);
}

static bool preflightSite(PatchRuntime* runtime,u8* base,u32 imageSize){
    if(!runtime||!runtime->definition||!base)return false;
    if(runtime->definition->rva+SIGNATURE_SIZE>(u64)imageSize)return false;
    runtime->address=base+runtime->definition->rva;
    if(bytesEqual(runtime->address,runtime->definition->expected,SIGNATURE_SIZE)){
        runtime->original=true;
        return true;
    }
    if(bytesEqual(runtime->address,runtime->desired,SIGNATURE_SIZE)){
        runtime->original=false;
        return true;
    }
    return false;
}

static void writeEdits(PatchRuntime* runtime,bool restoring){
    volatile u8* address=runtime->address;
    for(u32 i=0;i<SIGNATURE_SIZE;i++){
        const u8 original=runtime->definition->expected[i];
        if(runtime->desired[i]==original)continue;
        if(!restoring)address[i]=runtime->desired[i];
        else if(address[i]==runtime->desired[i])address[i]=original;
    }
}

static bool rollbackSite(PatchRuntime* runtime){
    if(!runtime||!runtime->changedByUs)return true;
    DWORD protectionBeforeRollback=0;
    if(!VirtualProtect(runtime->address,SIGNATURE_SIZE,PAGE_EXECUTE_READWRITE,&protectionBeforeRollback))return false;
    writeEdits(runtime,true);
    BOOL flushed=FlushInstructionCache(GetCurrentProcess(),runtime->address,SIGNATURE_SIZE);
    bool verified=bytesEqual(runtime->address,runtime->definition->expected,SIGNATURE_SIZE);
    DWORD ignored=0;
    BOOL restored=VirtualProtect(runtime->address,SIGNATURE_SIZE,runtime->originalProtection,&ignored);
    if(flushed&&verified&&restored){
        runtime->changedByUs=false;
        return true;
    }
    return false;
}

static bool rollbackAll(PatchRuntime* runtimes,u32 count){
    bool complete=true;
    for(u32 i=count;i>0;i--)if(!rollbackSite(&runtimes[i-1]))complete=false;
    return complete;
}

static bool applySites(u32 features,u8* base,u32 imageSize){
    PatchRuntime runtimes[SITE_COUNT];
    bool anyEnabled=false;
    for(u32 i=0;i<SITE_COUNT;i++){
        PatchRuntime& runtime=runtimes[i];
        runtime.definition=&SITES[i];
        runtime.enabled=false;
        runtime.changedByUs=false;
        memcpy(runtime.desired,SITES[i].expected,SIGNATURE_SIZE);
        for(const Edit& edit:SITES[i].edits){
            if(!(features&edit.feature))continue;
            runtime.desired[edit.offset]=edit.value;
            runtime.enabled=true;
        }
        if(!runtime.enabled)continue;
        anyEnabled=true;
        if(!preflightSite(&runtime,base,imageSize)){
            const char message[]="ERROR: no patches applied. Signature mismatch at ";
            logCritical(message,(DWORD)(sizeof(message)-1));
            logSite(runtime.definition);
            return false;
        }
        logSite(runtime.definition);
    }
    if(!anyEnabled){
        const char message[]="INFO: no construction checks were selected in the INI.\r\n";
        logRaw(message,(DWORD)(sizeof(message)-1));
        return true;
    }

    for(u32 i=0;i<SITE_COUNT;i++){
        PatchRuntime* runtime=&runtimes[i];
        if(!runtime->enabled||!runtime->original)continue;
        DWORD oldProtection=0;
        bool success=false;
        if(VirtualProtect(runtime->address,SIGNATURE_SIZE,PAGE_EXECUTE_READWRITE,&oldProtection)){
            runtime->originalProtection=oldProtection;
            // A second ASI may have raced the preflight. Never take ownership of its edits.
            if(bytesEqual(runtime->address,runtime->definition->expected,SIGNATURE_SIZE)){
                writeEdits(runtime,false);
                runtime->changedByUs=true;
                success=FlushInstructionCache(GetCurrentProcess(),runtime->address,SIGNATURE_SIZE)
                     && bytesEqual(runtime->address,runtime->desired,SIGNATURE_SIZE);
            }
            DWORD ignored=0;
            if(!VirtualProtect(runtime->address,SIGNATURE_SIZE,oldProtection,&ignored))success=false;
        }
        if(!success){
            const char message[]="ERROR: rolling back after write or verification failure at ";
            logCritical(message,(DWORD)(sizeof(message)-1));
            logSite(runtime->definition);
            if(!rollbackAll(runtimes,SITE_COUNT)){
                const char critical[]="CRITICAL: transaction rollback was incomplete; stop DS2.\r\n";
                logCritical(critical,(DWORD)(sizeof(critical)-1));
            }
            return false;
        }
    }

    const char message[]="ACTIVE: selected construction checks are bypassed.\r\n";
    logRaw(message,(DWORD)(sizeof(message)-1));
    return true;
}

static DWORD WINAPI worker(LPVOID){
    HMODULE game=GetModuleHandleW(0);
    if(!game||!isDs2Process(game))return 0;
    if(!boolIni(L"Enabled",true))return 0;

    u32 features=0;
    if(boolIni(L"RemoveProximityLimit",true))features|=Proximity;
    if(boolIni(L"AllowRestrictedAreas",true))features|=Restricted;
    if(boolIni(L"IgnorePermittedAreaWhitelist",false))features|=Whitelist;
    if(boolIni(L"AllowSteepSlopes",true))features|=Slopes;
    if(boolIni(L"AllowUnevenGround",true))features|=UnevenGround;
    if(boolIni(L"RemoveObstacleCheck",true))features|=Obstacles;
    g_debugLog=boolIni(L"DebugLog",false);
    openDebugLog();

    u8* base=(u8*)game;
    u32 timestamp=0,imageSize=0;
    if(!readBuildMetadata(base,&timestamp,&imageSize)){
        const char message[]="ERROR: could not read DS2.exe build metadata; no patch applied.\r\n";
        logCritical(message,(DWORD)(sizeof(message)-1));
        closeDebugLog();
        return 0;
    }
    if(timestamp!=EXPECTED_TIMESTAMP||imageSize!=EXPECTED_IMAGE_SIZE){
        const char message[]="ERROR: unsupported DS2.exe build; no patch applied.\r\n";
        logCritical(message,(DWORD)(sizeof(message)-1));
        closeDebugLog();
        return 0;
    }

    applySites(features,base,imageSize);
    closeDebugLog();
    return 0;
}

extern "C" __declspec(dllexport) BOOL WINAPI DllMain(HMODULE module,DWORD reason,LPVOID){
    if(reason==1){
        g_self=module;
        DisableThreadLibraryCalls(module);
        HANDLE thread=CreateThread(0,0,worker,0,0,0);
        if(thread)CloseHandle(thread);
    }
    return TRUE;
}
