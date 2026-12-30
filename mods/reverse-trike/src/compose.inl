// Inside namespace view. One immutable decision for all Win32 and storage readers.
// Defer until the game's first relevant open, so the other mod can finish setting
// up its own storage/caches. Never initialize the other mod from DllMain.
namespace composition {
using builder::Handle;
struct File { DWORD bytes; Byte hash[32]; };
struct Slice { DWORD source,offset,length; }; // 0 prior, 1 Garage, 2 little-endian u32
struct Profile {
    const wchar_t* id;
    File graph,links,resultGraph,resultLinks;
    const Slice* plan;
    unsigned length;
};
#include "garage_profiles.h"
Wide* liveSlot=nullptr;
thread_local bool probing=false;
wchar_t craftGraph[2048]{},craftLinks[3][1024]{};
wchar_t combined[2][MAX_PATH]{};
Handle pins[2];
const Profile* selected=nullptr;
unsigned recreated=0;
INIT_ONCE once=INIT_ONCE_STATIC_INIT;
bool usable=false;

// When Crafting was loaded after us its wrapper may already have translated the
// canonical file into its own cache. Match only this process and exact paths.
void aliases(const wchar_t* exe){
    const auto end=wcsrchr(exe,L'\\');
    if(!end || end-exe>780)return;
    wchar_t temp[1800]{};
    const DWORD n=GetTempPathW(DWORD(std::size(temp)),temp);
    if(n && n<std::size(temp))
        StringCchPrintfW(craftGraph,std::size(craftGraph),L"%sDS2_Crafting_VGraph_%lu_v1923_bootaddon.cache",
                         temp,GetCurrentProcessId());
    constexpr const wchar_t* tags[]={L"native",L"chiral",L"exoskeleton"};
    for(unsigned i=0;i<3;++i)
        StringCchPrintfW(craftLinks[i],std::size(craftLinks[i]),
            L"%.*s\\ds2_crafting_story_cache\\links-%s-v1.cache",int(end-exe),exe,tags[i]);
}
int alias(const wchar_t* path){
    if(!path||!*path)return -1;
    if(!wcsncmp(path,L"\\\\?\\",4))path+=4;
    if(*craftGraph && !_wcsicmp(path,craftGraph))return 0;
    for(const auto& s:craftLinks)if(*s&&!_wcsicmp(path,s))return 1;
    return -1;
}
bool writeBytes(HANDLE f,const Byte* data,DWORD bytes){
    DWORD sent=0;
    return WriteFile(f,data,bytes,&sent,nullptr)&&sent==bytes;
}
bool copyPart(HANDLE from,DWORD bytes,DWORD off,DWORD n,HANDLE to,Byte* buf){
    if(off>bytes||n>bytes-off||!builder::seek(from,off))return false;
    while(n){
        const DWORD m=n<builder::chunk?n:builder::chunk;
        if(!builder::transfer(from,buf,m)||!writeBytes(to,buf,m))return false;
        n-=m;
    }
    return true;
}
bool compose(const Profile& p,unsigned i,HANDLE peer,HANDLE garage,HANDLE dest,Byte* buf){
    if(i==1){
        const DWORD old=sizes[0][1],n=sizes[1][1]-old;
        return p.links.bytes+n==p.resultLinks.bytes &&
               copyPart(peer,p.links.bytes,0,p.links.bytes,dest,buf)&&
               copyPart(garage,sizes[1][1],old,n,dest,buf);
    }
    DWORD left=p.resultGraph.bytes;
    for(unsigned j=0;j<p.length;++j){
        const auto& s=p.plan[j];
        if(!s.length||s.length>left)return false;
        left-=s.length;
        if(s.source==2){
            if(s.length!=4||!writeBytes(dest,reinterpret_cast<const Byte*>(&s.offset),4))return false;
        }else if(s.source>1||!copyPart(s.source?garage:peer,s.source?sizes[1][0]:p.graph.bytes,
                                      s.offset,s.length,dest,buf))return false;
    }
    return !left;
}
bool output(const Profile& p,unsigned i,HANDLE peer,BCRYPT_ALG_HANDLE alg,Byte* buf){
    auto path=combined[i];
    if(FAILED(StringCchPrintfW(path,MAX_PATH,L"%sEG101-%s-%u.cache",cacheDir,p.id,i))||
       !portable::regular(path,true))return false;
    const auto& want=i?p.resultLinks:p.resultGraph;
    auto& pin=pins[i];
    pin.h=builder::openRead(path);
    if(pin&&builder::matchesFile(alg,buf,pin.h,want.bytes,want.hash))return true;
    pin.close();
    Handle src(builder::openRead(cache[i]));
    if(!src||!builder::matchesFile(alg,buf,src.h,sizes[1][i],builder::expected[i][1]))return false;
    wchar_t tmp[MAX_PATH]{};
    if(FAILED(StringCchPrintfW(tmp,MAX_PATH,L"%s.%lu.%llu.partial",path,GetCurrentProcessId(),GetTickCount64())))return false;
    Handle file(CreateFileW(tmp,GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    if(!file)return false;
    const bool ok=compose(p,i,peer,src.h,file.h,buf)&&FlushFileBuffers(file.h)&&
                  builder::matchesFile(alg,buf,file.h,want.bytes,want.hash);
    file.close();
    if(!ok||!portable::regular(path,true)||
       !MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(tmp);return false;
    }
    pin.h=builder::openRead(path);
    recreated|=1u<<i;
    return pin&&builder::matchesFile(alg,buf,pin.h,want.bytes,want.hash);
}
Wide prior(){
    const auto f=liveSlot?*liveSlot:nullptr;
    return f&&f!=&openW?f:wide;
}
bool prepare(){
    const auto open=prior();
    if(!open||open==&openW)return false;
    // Query the actual graph and links through the same handler. A stale
    // cache on disk, an INI or a DLL name alone cannot select a profile.
    probing=true;
    Handle graph(open(originals[0],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
    Handle links(open(originals[1],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
    probing=false;
    builder::Provider provider;builder::Buffer tmp;
    auto alg=provider.alg;auto buf=tmp.data;
    if(!graph||!links||!alg||!buf||prior()!=open){
        report("compat_open_failed",unsigned(bool(graph)),unsigned(bool(links)));return false;
    }
    if(builder::matchesFile(alg,buf,graph.h,sizes[0][0],builder::expected[0][0])&&
       builder::matchesFile(alg,buf,links.h,sizes[0][1],builder::expected[1][0])){
        report("garage_standalone",1);return true;
    }
    for(const auto& p:profiles){
        if(!builder::matchesFile(alg,buf,graph.h,p.graph.bytes,p.graph.hash)||
           !builder::matchesFile(alg,buf,links.h,p.links.bytes,p.links.hash))continue;
        const auto profile=unsigned(&p-profiles)+1;
        for(unsigned i=0;i<2;++i){
            if(!output(p,i,i?links.h:graph.h,alg,buf)){
                report("compat_cache_failed",profile,i);return false;
            }
        }
        if(prior()!=open)return false;
        selected=&p;report("crafting_merged",profile,recreated);return true;
    }
    report("compat_unknown_pair",GetFileSize(graph.h,nullptr),GetFileSize(links.h,nullptr));
    return false;
}
BOOL CALLBACK initialize(PINIT_ONCE,PVOID,PVOID*){
    usable=prepare();
    if(!usable){
        pins[0].close();pins[1].close();
        failed.store(true);report("garage_bypassed",1);
    }
    return TRUE;
}
const wchar_t* resolve(unsigned i){
    if(i>=count||probing||!builder::ready()||
       !InitOnceExecuteOnce(&once,initialize,nullptr,nullptr)||!usable)return nullptr;
    return selected&&i<2?combined[i]:cache[i];
}
}
