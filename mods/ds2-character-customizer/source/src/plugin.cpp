#include "overlay.h"
#include "editor.h"
#include "language.h"
#include <shlobj.h>
#include <atomic>
#include <cstdio>
#include <cwchar>

namespace {
using namespace porter;
using Wide=decltype(&CreateFileW);
using Narrow=decltype(&CreateFileA);
Wide previousW=CreateFileW;
Narrow previousA=CreateFileA;
wchar_t gameGraph[1024]{},trikeGraph[1024]{},trikeTable[1024]{},folder[1024]{},logFile[1024]{};
wchar_t gameTable[1024]{},packageFolder[1024]{};
Mode mode=Mode::invalid;
std::atomic<bool> applied{};
volatile LONG started{};
SRWLOCK mutex=SRWLOCK_INIT;

void record(const char* message) noexcept {
    File f(CreateFileW(logFile,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,
                       OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));
    if (f.h==INVALID_HANDLE_VALUE) return;
    DWORD n=0;
    WriteFile(f.h,message,static_cast<DWORD>(strlen(message)),&n,nullptr);
    WriteFile(f.h,"\r\n",2,&n,nullptr);
}
struct Exclusive {
    Exclusive() { AcquireSRWLockExclusive(&mutex); }
    ~Exclusive() { ReleaseSRWLockExclusive(&mutex); }
};

// Work from the exact file handle returned by the previous reader. This
// preserves a supported Reverse Trike graph regardless of load order.
HANDLE selectGraph(HANDLE original,DWORD access,DWORD share,LPSECURITY_ATTRIBUTES sec,
                   DWORD flags,HANDLE tpl) noexcept {
    if (original==INVALID_HANDLE_VALUE) return original;
    try {
        Exclusive lock;
        wchar_t path[1024]{};
        const Plan* choice{};
        {
            Mapping m(original);
            choice=choose(mode,m.data,m.size,wardrobe::state.scan.enabled);
            if (!choice) {record("PASS original | unknown graph or access mode");return original;}
            // The new graph references its own hash-named link table. Prepare
            // that dependency first, without redirecting any shared stream.
            const wchar_t* source=!strcmp(choice->profile,"Trike10") ? trikeTable : gameTable;
            File table(CreateFileW(source,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
                                   OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
            Mapping links(table.h);
            if (links.size!=choice->table.size || !digest(links.data,links.size,choice->table.source)) {
                record("PASS original | Source links mismatch");return original;
            }
            wchar_t linkPath[1024]{};
            if (!publish(packageFolder,choice->table,links,linkPath,true)) {
                record("PASS original | Private links could not be verified");return original;
            }
            if (!publish(folder,choice->graph,m,path,false)) {
                record("PASS original | private graph could not be verified");return original;
            }
        }
        // The plugin's own imports are untouched. Never call back into the
        // game's file path handlers for the generated file.
        HANDLE alternate=CreateFileW(path,access,share,sec,OPEN_EXISTING,flags,tpl);
        if (alternate==INVALID_HANDLE_VALUE) {
            record("PASS original | cache open failed");return original;
        }
        CloseHandle(original);
        if (!applied.exchange(true)) {
            char msg[150]{};
            if (mode==Mode::editor || mode==Mode::room || mode==Mode::swim)
                sprintf_s(msg,"GRAPH_OPEN | %s | %s | Sam, Bandit, Porter, Fragile, Soldier | links %.12s",
                          choice->profile,choice->outfit,choice->table.result);
            else sprintf_s(msg,"GRAPH_OPEN | %s | %s | Suit 39986:3 | NPC %s | 88+4 helpers | links %.12s",
                      choice->profile,choice->outfit,mode==Mode::bandit?"54101":"53284",choice->table.result);
            record(msg);
        }
        return alternate;
    } catch (...) {
        record("PASS original | exception during graph preparation");
        return original;
    }
}

HANDLE WINAPI openW(LPCWSTR path,DWORD access,DWORD share,LPSECURITY_ATTRIBUTES sec,
                    DWORD disp,DWORD flags,HANDLE tpl) {
    HANDLE file=previousW(path,access,share,sec,disp,flags,tpl);
    const DWORD error=GetLastError();
    if (transportRead(access,disp,flags) && targetPath(path,gameGraph,trikeGraph))
        file=selectGraph(file,access,share,sec,flags,tpl);
    SetLastError(error);
    return file;
}
HANDLE WINAPI openA(LPCSTR path,DWORD access,DWORD share,LPSECURITY_ATTRIBUTES sec,
                    DWORD disp,DWORD flags,HANDLE tpl) {
    HANDLE file=previousA(path,access,share,sec,disp,flags,tpl);
    const DWORD error=GetLastError();
    if (path && transportRead(access,disp,flags)) {
        constexpr char tail[]="streaming_graph.core";
        const size_t len=strlen(path);
        if (len>=sizeof(tail)-1 && !_stricmp(path+len-(sizeof(tail)-1),tail)) {
            wchar_t wide[1024]{};
            if (MultiByteToWideChar(CP_ACP,0,path,-1,wide,1024) && targetPath(wide,gameGraph,trikeGraph))
                file=selectGraph(file,access,share,sec,flags,tpl);
        }
    }
    SetLastError(error);
    return file;
}

// Only the game's CreateFileA/W imports, guarded by the full build digest.
// Leave any existing import chain in place and never patch OS libraries.
bool attach(BYTE* base) {
    auto a=reinterpret_cast<Narrow*>(base+0x2c16f00);
    auto w=reinterpret_cast<Wide*>(base+0x2c16f40);
    if (!*a || !*w || *a==openA || *w==openW) return false;
    previousA=*a;
    previousW=*w;
    DWORD old{},ignored{};
    if (!VirtualProtect(a,0x48,PAGE_READWRITE,&old)) return false;
    const auto swap=[](auto at,auto before,auto after) {
        return InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(at),
            reinterpret_cast<void*>(after),reinterpret_cast<void*>(before))==reinterpret_cast<void*>(before);
    };
    bool ok=swap(a,previousA,&openA);
    if (ok && !swap(w,previousW,&openW)) {
        swap(a,&openA,previousA);ok=false;
    }
    if (!VirtualProtect(a,0x48,old,&ignored)) {
        swap(a,&openA,previousA);
        swap(w,&openW,previousW);
        VirtualProtect(a,0x48,old,&ignored);
        ok=false;
    }
    return ok;
}
// Legacy profiles can carry FragileQuickShower=1 from 1.1.0.
// Always leave playback and the decision to skip to the player.
void configureRoom(wardrobe::RoomSkin& room,bool combined,const wchar_t* ini) {
    room.enabled=combined && GetPrivateProfileIntW(L"MaskedPorter",L"PrivateRoomSkin",0,ini)==1;
    room.swim=room.enabled && GetPrivateProfileIntW(L"MaskedPorter",L"FragileSwim",0,ini)==1;
    room.quickShower=false;
    room.traceShower=room.swim && GetPrivateProfileIntW(L"MaskedPorter",L"FragileDiagnostics",0,ini)==1;
}
#ifndef PORTER_TEST
HMODULE self{};
void init() {
    const auto host=GetModuleHandleW(nullptr);
    if (!host || GetModuleHandleW(L"DS2.exe")!=host) return;
    wchar_t exe[768]{},root[768]{},ini[1024]{},local[MAX_PATH]{},selector[1024]{};
    auto len=GetModuleFileNameW(host,exe,768);
    if (!len || len>=768 || !wcsrchr(exe,L'\\')) return;
    wcscpy_s(root,exe); *wcsrchr(root,L'\\')=0;
    len=GetModuleFileNameW(self,ini,1024);
    if (!len || len>=1024 || len<5 || _wcsicmp(ini+len-4,L".asi")) return;
    wcscpy_s(ini+len-4,5,L".log");wcscpy_s(logFile,ini);
    wcscpy_s(ini+len-4,5,L".ini");
    {
        File reset(CreateFileW(logFile,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));
    }
    record("DS2 Character Customizer " PORTER_DISPLAY_VERSION " | Steam 1.10.89.0");
    mode=settings(ini);
    if (mode==Mode::off) {record("OFF | Enabled=0");return;}
    if (mode==Mode::invalid) {record("OFF | Missing or invalid INI");return;}
    if (FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local))) {
        record("OFF | Local AppData unavailable");return;
    }
    swprintf_s(folder,L"%s\\DS2MaskedPorter",local);
    swprintf_s(trikeGraph,L"%s\\ReverseTrike\\Cache-1.10.89.0-10\\streaming_graph.core",local);
    swprintf_s(trikeTable,L"%s\\ReverseTrike\\Cache-1.10.89.0-10\\streaming_links.stream",local);
    swprintf_s(gameGraph,L"%s\\LocalCacheWinGame\\package\\streaming_graph.core",root);
    swprintf_s(gameTable,L"%s\\LocalCacheWinGame\\package\\streaming_links.stream",root);
    swprintf_s(packageFolder,L"%s\\LocalCacheWinGame\\package\\masked_porter",root);
    swprintf_s(selector,L"%s\\LocalCacheWinGame\\package\\masked_porter\\package.00.00.core",root);
    if (!verifyFile(selector,selectorHash,selectorSize)) {record("OFF | Missing or incorrect outfit package");return;}
    if (!verifyFile(exe,steamHash) || !verifyFile(gameTable,linkHash)) {record("OFF | Unsupported game or link table");return;}
    wchar_t looksPath[1024]{};
    swprintf_s(looksPath,L"%s\\MaskedPorter.characters.ini",root);
    wardrobe::language::init();
    record(wardrobe::language::german?"UI | de":"UI | en");
    wardrobe::Looks looks;
    const bool editor=GetPrivateProfileIntW(L"MaskedPorter",L"Editor",1,ini)!=0;
    if (editor) {
        if (GetFileAttributesW(looksPath)==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND) {
            wchar_t legacy[1024]{};
            swprintf_s(legacy,L"%s\\MaskedPorter.style.ini",root);
            const bool old=GetFileAttributesW(legacy)==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND;
            if (old) swprintf_s(legacy,L"%s\\MaskedPorter.look.ini",root);
            if (!wardrobe::readStartup(legacy,looks,old)) {
                record("OFF | Invalid or busy legacy profile");return;
            }
        } else if (!wardrobe::readStartup(looksPath,looks)) {
            record("OFF | Invalid or busy MaskedPorter.characters.ini");return;
        }
    }
    // Only Hood has both bags. Its slots 10 and 57 carry the exact same
    // skinned resources as Vest. Switch parts, never swap a live skeleton.
    const bool combined=editor && GetPrivateProfileIntW(L"MaskedPorter",L"RoomSwitch",0,ini)==1;
    if (editor && !combined && (looks.isFragile() || looks.isSoldier())) {record("OFF | Fragile or Soldier requires RoomSwitch=1");return;}
    if (editor) mode=combined?Mode::editor:looks.isBandit()?Mode::bandit:Mode::hood;
    configureRoom(wardrobe::state.room,combined,ini);
    if (wardrobe::state.room.swim && !verifySkin(packageFolder)) {
        record("OFF | Missing or incorrect Fragile skin stream");return;
    }
    if (wardrobe::state.room.enabled) mode=wardrobe::state.room.swim?Mode::swim:Mode::room;
    const bool useGraph=combined || !looks.sam();
    if (combined || (mode==Mode::bandit && !looks.sam())) {
        wchar_t parent[1024]{};
        if (swprintf_s(parent,L"%s\\LocalCacheWinGame\\package",root)<0 || !prepareLayers(parent,packageFolder)) {
            record("OFF | Outfit layers unavailable, check the H3 panel file and cache");return;
        }
        if (combined && GetPrivateProfileIntW(L"MaskedPorter",L"PorterScanner",0,ini)==1) {
            wardrobe::state.scan.enabled=prepareScanner(parent,packageFolder);
            record(wardrobe::state.scan.enabled?"ODRADEK | private head verified":"ODRADEK | resource unavailable, stock graph");
        } else if (combined) record("ODRADEK | stock scanner selected, no private head");
    }
    wardrobe::state.combined=combined;
    for (auto& worn:wardrobe::state.worn)
        worn.enabled=combined && GetPrivateProfileIntW(L"MaskedPorter",L"FollowEquipment",0,ini)==1;
    wardrobe::state.terminalSwitch=combined && GetPrivateProfileIntW(L"MaskedPorter",L"TerminalSwitch",0,ini)==1;
    wardrobe::state.view.enabled=combined && GetPrivateProfileIntW(L"MaskedPorter",L"NativePreview",0,ini)==1;
    wardrobe::state.terminal.back.enabled=combined && GetPrivateProfileIntW(L"MaskedPorter",L"TerminalReturn",0,ini)==1;
    wardrobe::state.terminal.enabled=wardrobe::state.view.enabled && GetPrivateProfileIntW(L"MaskedPorter",L"TerminalEntry",0,ini)==1;
    wardrobe::state.gamepad=GetPrivateProfileIntW(L"MaskedPorter",L"Gamepad",1,ini)==1;
    wardrobe::state.confirmDiscard=GetPrivateProfileIntW(L"MaskedPorter",L"ConfirmDiscard",1,ini)==1;
    auto& viewport=wardrobe::state.view.viewport;
    viewport.clean=GetPrivateProfileIntW(L"MaskedPorter",L"CleanView",0,ini)==1;
    viewport.closeup=GetPrivateProfileIntW(L"MaskedPorter",L"PortraitCamera",0,ini)==1;
    viewport.drag=GetPrivateProfileIntW(L"MaskedPorter",L"DragCamera",0,ini)==1;
    wardrobe::state.bound.store(looks.figure);
    wardrobe::state.privateLook[3].store(looks.effective(wardrobe::Figure::soldier));
    wardrobe::state.privateLook[2].store(looks.effective(wardrobe::Figure::fragile));
    wardrobe::state.privateLook[0].store(looks.effective(wardrobe::Figure::porter));
    wardrobe::state.privateLook[1].store(looks.effective(wardrobe::Figure::bandit));
    wardrobe::state.choose(looks);
    wardrobe::state.figure=looks.figure;
    wardrobe::state.look.store(looks.visual());
    HMODULE pinned{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&self),&pinned) ||
        (useGraph && !attach(reinterpret_cast<BYTE*>(host)))) {record("OFF | Reader unavailable");return;}
    if (!useGraph) record("SAM | Original game model");
    else record("READY | Waiting for streaming_graph.core");
    if (!editor) {record("EDITOR OFF | static outfit from INI");return;}
    if (combined) record("SWITCH | Waiting for natural Suit selection");
    if (looks.sam()) record("LOOK | Sam | original");
    else record(looks.isSoldier()?"LOOK | Soldier":looks.isFragile()?"LOOK | Fragile":looks.isBandit()?"LOOK | Bandit":"LOOK | Porter");
    if (wardrobe::state.terminalSwitch) record("REFRESH | terminal enabled");
    const auto status=wardrobe::install(reinterpret_cast<BYTE*>(host));
    if (status!=wardrobe::Status::active) {
        record(status==wardrobe::Status::conflict?"EDITOR OFF | conflicting or modified game code":
            status==wardrobe::Status::critical?"EDITOR OFF | restoration failed":"EDITOR OFF | hooks unavailable");
        return;
    }
    if (wardrobe::state.room.traceShower)
        record("DS2TRACE | v=1 event=ready profile=43774 cadenceMs=100");
    if (wardrobe::state.room.swim) record("SHOWER | Fragile H3 full scene");
    if (combined) record(wardrobe::state.view.enabled?"VIEW | native menu support enabled":"VIEW | terminal preview disabled");
    if (wardrobe::state.view.enabled) {
        record(viewport.clean?"VIEW | separate 2D pass enabled":"VIEW | stock 2D pass");
        record(wardrobe::state.terminal.back.enabled?"TERMINAL | return enabled":"TERMINAL | manual return");
        record(wardrobe::state.terminal.enabled?"TERMINAL | native row enabled":"TERMINAL | entry disabled");
        record(viewport.closeup?"CAMERA | continuous native FOV and pan enabled":"CAMERA | digital magnification fallback");
        record(viewport.drag?"VIEW | native drag enabled":"VIEW | original camera controls");
    }
    if (useGraph) {
        for (unsigned t=0;!applied.load();++t) {
            if (t==120) record("WAIT | No supported graph opened in first 60 seconds");
            Sleep(500);
        }
        wardrobe::state.enabled.store(true);
    }
    wardrobe::run(self,looksPath,looks,record);
}
DWORD WINAPI start(void* ref) {
    init();
    FreeLibraryAndExitThread(static_cast<HMODULE>(ref),0);
}
#endif
}
#ifndef PORTER_TEST
extern "C" __declspec(dllexport) void InitializeASI() {
    if (InterlockedCompareExchange(&started,1,0)) return;
    HMODULE hold{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&self),&hold)) return;
    HANDLE worker=CreateThread(nullptr,0,start,hold,0,nullptr);
    if (worker) CloseHandle(worker);
    else FreeLibrary(hold);
}
BOOL WINAPI DllMain(HINSTANCE dll,DWORD reason,void*) {
    if (reason==DLL_PROCESS_ATTACH) {self=dll;InitializeASI();}
    return TRUE;
}
#endif
