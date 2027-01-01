// Link the production worker into a test DLL. All writes go to a synthetic buffer.
// Use the real Windows INI API with a temporary path supplied by the test.
#define GetModuleHandleW fixtureModule
#define GetModuleFileNameW fixturePath
#define VirtualProtect fixtureProtect
#define FlushInstructionCache fixtureFlush
#include "../src/construction_anywhere.cpp"

static u8* image;
static LPCWSTR configPath;
static u32 failMode, failAt, protects, flushes;
static bool wrongHost;
static int writable;

extern "C" BOOL WINAPI fixtureEntry(HMODULE self,DWORD,LPVOID){
    g_self=self;
    return TRUE;
}

extern "C" HMODULE WINAPI fixtureModule(LPCWSTR){return image;}
extern "C" DWORD WINAPI fixturePath(HMODULE module,LPWSTR out,DWORD count){
    LPCWSTR src=module==g_self?configPath:(wrongHost?L"host.exe":L"DS2.exe");
    DWORD i=0;
    while(i<count && src[i]){
        out[i]=src[i];
        ++i;
    }
    if(i<count)out[i]=0;
    return i;
}

extern "C" BOOL WINAPI fixtureProtect(LPVOID address,SIZE_T size,DWORD mode,DWORD* before){
    if(size!=SIGNATURE_SIZE)return 0;
    if(mode==PAGE_EXECUTE_READWRITE){
        ++protects;
        if(failMode==1 && protects==failAt)return 0;
        if(failMode==4 && protects==failAt)((u8*)address)[0]^=0x80;
        *before=writable?PAGE_EXECUTE_READWRITE:0x20;
        writable=1;
    }else{
        if(failMode==3 && protects==failAt){failMode=0;return 0;}
        if(mode!=0x20)return 0;
        *before=PAGE_EXECUTE_READWRITE;
        writable=0;
    }
    return TRUE;
}

extern "C" BOOL WINAPI fixtureFlush(HANDLE,LPCVOID address,SIZE_T size){
    ++flushes;
    if(!writable || size!=SIGNATURE_SIZE)return 0;
    if(failMode==6 && flushes==failAt)((u8*)address)[1]=0xEE;
    return !(failMode==2 && flushes==failAt);
}

extern "C" __declspec(dllexport) u32 runFixture(u8* data,LPCWSTR path,u32 mode,u32 at){
    image=data;
    configPath=path;
    wrongHost=mode==5;
    failMode=mode;
    failAt=at;
    protects=flushes=0;
    writable=0;
    g_debugLog=false;
    worker(0);
    return writable?0xFFFFFFFFu:protects;
}
