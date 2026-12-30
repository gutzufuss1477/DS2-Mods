#pragma once
#include "guard.h"
#include "paths.h"
#include <cwchar>
#include <cstdio>
#include <atomic>
#include <iterator>
void report(const char* name,unsigned type,unsigned count=0) noexcept;
namespace view {
#include "identity.h"
wchar_t originals[count][1024]{}, cache[count][1024]{};
using Wide=decltype(&CreateFileW);
using Narrow=decltype(&CreateFileA);
Wide wide=&CreateFileW;
Narrow narrow=&CreateFileA;
std::atomic<unsigned> seen{0};
std::atomic<bool> failed{false};
bool paths(const wchar_t* exe,bool verify) {
    const auto slash=wcsrchr(exe,L'\\');
    if(!slash || (slash-exe)>780)return false;
    for(unsigned i=0;i<count;++i) {
        if(swprintf_s(originals[i],L"%.*s\\LocalCacheWinGame\\package\\%s",int(slash-exe),exe,names[i])<0 ||
           swprintf_s(cache[i],L"%s%s",cacheDir,names[i])<0)return false;
        for(auto& c:cache[i])if(c==L'/')c=L'\\';
        if(wcslen(cache[i])>=MAX_PATH || wcslen(originals[i])>=MAX_PATH)return false;
        if(verify)for(auto p:{originals[i],cache[i]}){
            WIN32_FILE_ATTRIBUTE_DATA attr{};
            if(!GetFileAttributesExW(p,GetFileExInfoStandard,&attr) || attr.nFileSizeHigh ||
               (attr.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) ||
               attr.nFileSizeLow!=sizes[p==cache[i]][i])return false;
        }
    }
    return true;
}
#include "cache.inl"
HANDLE WINAPI openW(LPCWSTR,DWORD,DWORD,LPSECURITY_ATTRIBUTES,DWORD,DWORD,HANDLE);
#include "compose.inl"
inline bool readAccess(DWORD access,DWORD disp,DWORD flags) {
    constexpr DWORD reads=GENERIC_READ|READ_CONTROL|SYNCHRONIZE|FILE_READ_DATA|FILE_READ_ATTRIBUTES|FILE_READ_EA;
    return disp==OPEN_EXISTING && !(access&~reads) && !(flags&FILE_FLAG_DELETE_ON_CLOSE);
}
int lookup(const wchar_t* path) {
    if(!path || !*path)return -1;
    if(!wcsncmp(path,L"\\\\?\\",4))path+=4;
    const auto length=wcslen(path);
    if(length>=6 && !_wcsicmp(path+length-6,L".cache"))return composition::alias(path);
    if(length>=1024 || length<18)return -1;
    for(unsigned i=0;i<count;++i) {
        const auto tail=wcslen(names[i]);
        if(length<tail || _wcsicmp(path+length-tail,names[i]))continue;
        wchar_t rel[256]{};
        swprintf_s(rel,L"LocalCacheWinGame\\package\\%s",names[i]);
        if(!_wcsicmp(path,rel)||(!wcsncmp(path,L".\\",2)&&!_wcsicmp(path+2,rel)))return static_cast<int>(i);
        wchar_t canonical[1024];
        const auto n=GetFullPathNameW(path,1024,canonical,nullptr);
        if(n && n<1024 && !_wcsicmp(canonical,originals[i]))return static_cast<int>(i);
    }
    return -1;
}
// DS2 1.10.89.0 archive token request, immediately before the game chooses
// between IDStorageFactory::OpenFile and its own ordinary read-only file path.
constexpr addr packageSite=0x2810b40;
using ArchiveOpen=unsigned (__fastcall*)(void*,const wchar_t*);
ArchiveOpen gameOpen=nullptr;
std::atomic<unsigned> attempts{0}, hits{0}, badPaths{0};
bool archiveVersion(const Byte* base) noexcept {
    constexpr Byte site[]={0x48,0x89,0x5c,0x24,0x18,0x55,0x56,0x57,0x41,0x56,0x41,0x57,0x48,0x8d,0xac,0x24,0x90,0xfb,0xff,0xff,0x48,0x81,0xec,0x70};
    constexpr Byte fromPackage[]={0xe8,0xfe,0x2c,0x79,0,0x8b,0xd8,0x48,0x8d,0x4c,0x24,0x40,0x85,0xc0};
    constexpr Byte dsOpen1[]={0x4c,0x8d,0x05,0x6e,0xe9,0xc4,0,0xff,0x50,0x20};
    constexpr Byte dsOpen2[]={0x4c,0x8d,0x05,0xa6,0xe7,0xc4,0,0xff,0x50,0x20};
    return equalBytes(base+packageSite,site) && equalBytes(base+0x207de3d,fromPackage)
        && equalBytes(base+0x2810da3,dsOpen1) && equalBytes(base+0x2810f6b,dsOpen2);
}
unsigned __fastcall archive(void* manager,const wchar_t* name){
    attempts.fetch_add(1,std::memory_order_relaxed);
    const int i=lookup(name);
    if(i<0){
        if(name){
            const auto n=wcslen(name);
            for(const auto* suffix:names){
                const auto len=wcslen(suffix);
                if(n>=len && !_wcsicmp(name+n-len,suffix))++badPaths;
            }
        }
        return gameOpen(manager,name);
    }
    const auto path=composition::resolve(unsigned(i));
    if(!path)return gameOpen(manager,name);
    ++hits;
    const unsigned token=gameOpen(manager,path);
    if(token)seen.fetch_or(1u<<i);
    else failed.store(true);
    return token;
}
HANDLE redirected(int idx,const wchar_t* path,DWORD access,DWORD share,LPSECURITY_ATTRIBUTES sec,DWORD disp,DWORD flags,HANDLE tpl){
    const auto h=wide(path,access,share,sec,disp,flags,tpl);
    if(h==INVALID_HANDLE_VALUE)failed.store(true);
    else seen.fetch_or(1u<<idx);
    return h;
}
HANDLE WINAPI openW(LPCWSTR path,DWORD a,DWORD s,LPSECURITY_ATTRIBUTES sec,DWORD d,DWORD f,HANDLE tpl){
    if(!composition::probing&&readAccess(a,d,f)){
        const int i=lookup(path);
        if(i>=0)if(const auto target=composition::resolve(unsigned(i)))return redirected(i,target,a,s,sec,d,f,tpl);
    }
    return wide(path,a,s,sec,d,f,tpl);
}
HANDLE WINAPI openA(LPCSTR path,DWORD a,DWORD s,LPSECURITY_ATTRIBUTES sec,DWORD d,DWORD f,HANDLE tpl){
    if(!composition::probing&&path && readAccess(a,d,f)){
        wchar_t buf[1024];
        if(MultiByteToWideChar(CP_ACP,0,path,-1,buf,1024)){
            const int i=lookup(buf);
            if(i>=0)if(const auto target=composition::resolve(unsigned(i)))return redirected(i,target,a,s,sec,d,f,tpl);
        }
    }
    return narrow(path,a,s,sec,d,f,tpl);
}
// Only the two verified DS2 import slots for opening the four cache files.
// Pass all unrelated calls on to the previous handler, including any other mod.
bool publish(Byte* base) {
    auto a=reinterpret_cast<Narrow*>(base+0x2c16f00);
    auto w=reinterpret_cast<Wide*>(base+0x2c16f40);
    if(!*a || !*w || *a==&openA || *w==&openW)return false;
    narrow=*a;wide=*w;
    DWORD was=0,next=0;
    if(!VirtualProtect(a,0x48,PAGE_READWRITE,&was))return false;
    *a=&openA;*w=&openW;
    if(VirtualProtect(a,0x48,was,&next))return true;
    *a=narrow;*w=wide;
    VirtualProtect(a,0x48,was,&next);
    return false;
}
}
