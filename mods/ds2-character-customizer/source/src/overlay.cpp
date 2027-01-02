#include "overlay.h"
#include <bcrypt.h>
#include <cstring>
#include <cwchar>

namespace porter {
#include "scanner_plans.h"
const Change& scannerRecipe() noexcept {return scanCore;}

Mode settings(const wchar_t* file) {
    wchar_t value[24]{};
    GetPrivateProfileStringW(L"MaskedPorter",L"Enabled",L"",value,24,file);
    if (!wcscmp(value,L"0")) return Mode::off;
    if (wcscmp(value,L"1")) return Mode::invalid;
    GetPrivateProfileStringW(L"MaskedPorter",L"Outfit",L"",value,24,file);
    if (!_wcsicmp(value,L"Hood")) return Mode::hood;
    if (!_wcsicmp(value,L"Vest")) return Mode::vest;
    if (!_wcsicmp(value,L"Bandit")) return Mode::bandit;
    return Mode::invalid;
}
bool digest(const BYTE* data,DWORD size,const char* expected) {
    BYTE hash[32]{};
    if (!data || !size || !expected || strlen(expected)!=64 ||
        BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,const_cast<BYTE*>(data),size,hash,32)<0) return false;
    const char hex[]="0123456789abcdef";
    for (size_t i=0;i<32;++i)
        if (hex[hash[i]>>4]!=expected[2*i] || hex[hash[i]&15]!=expected[2*i+1]) return false;
    return true;
}
Mapping::Mapping(HANDLE file) {
    LARGE_INTEGER n{};
    if (file==INVALID_HANDLE_VALUE || !GetFileSizeEx(file,&n) || n.QuadPart<=0 ||
        n.QuadPart>160*1024*1024) return;
    File map(CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr));
    if (!map.h) return;
    data=static_cast<const BYTE*>(MapViewOfFile(map.h,FILE_MAP_READ,0,0,0));
    if (data) size=n.LowPart;
}
bool verifyFile(const wchar_t* path,const char* expected,DWORD length) {
    File f(CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr));
    Mapping m(f.h);
    return m.data && (!length || length==m.size) && digest(m.data,m.size,expected);
}
const Plan* choose(Mode mode,const BYTE* data,DWORD size,bool withScanner) {
    if (mode!=Mode::hood && mode!=Mode::vest && mode!=Mode::bandit &&
        mode!=Mode::editor && mode!=Mode::room && mode!=Mode::swim) return nullptr;
    const char* outfit=mode==Mode::swim?"Swim":mode==Mode::room?"Room":mode==Mode::editor?"Editor":
        mode==Mode::bandit?"Bandit":mode==Mode::vest?"Vest":"Hood";
    if (withScanner) {
        for (const auto& p:scanPlans) {
            if (p.graph.size==size && !strcmp(p.outfit,outfit) &&
                digest(data,size,p.graph.source)) return &p;
        }
        return nullptr;
    }
    for (const auto& p:plans) {
        if (p.graph.size==size && !strcmp(p.outfit,outfit) &&
            digest(data,size,p.graph.source)) return &p;
    }
    return nullptr;
}
bool transform(const Change& plan,const BYTE* data,DWORD size,std::vector<BYTE>& dst) {
    if (size!=plan.size || !data || plan.length<=size || plan.length-size>editCapacity ||
        !digest(data,size,plan.source)) return false;
    dst.clear();
    dst.reserve(plan.length);
    DWORD pos=0;
    for (const auto& e:plan.edits) {
        if (!e.pos && !e.skip && !e.length) continue;
        if (e.pos<pos || e.pos>size || e.skip>size-e.pos || e.length>sizeof(e.bytes)) return false;
        dst.insert(dst.end(),data+pos,data+e.pos);
        dst.insert(dst.end(),e.bytes,e.bytes+e.length);
        pos=e.pos+e.skip;
    }
    dst.insert(dst.end(),data+pos,data+size);
    return dst.size()==plan.length && digest(dst.data(),plan.length,plan.result);
}

// Write only inside the private directory. Never replace an existing cache entry.
bool publish(const wchar_t* folder,const Change& plan,const Mapping& src,wchar_t (&path)[1024],bool table) {
    if (!table && !CreateDirectoryW(folder,nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) return false;
    const DWORD attrs=GetFileAttributesW(folder);
    if ((attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))!=FILE_ATTRIBUTE_DIRECTORY) return false;
    if (swprintf_s(path,L"%s\\%hs.%s",folder,plan.result,table?L"stream":L"core")<0) return false;
    if (GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES)
        return verifyFile(path,plan.result,plan.length);
    std::vector<BYTE> output;
    if (!transform(plan,src.data,src.size,output)) return false;
    wchar_t temp[1024]{};
    if (swprintf_s(temp,L"%s\\%lu-%llu.partial",folder,GetCurrentProcessId(),GetTickCount64())<0) return false;
    bool ok=false;
    {
        File next(CreateFileW(temp,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
        if (next.h==INVALID_HANDLE_VALUE) return false;
        DWORD written=0;
        ok=WriteFile(next.h,output.data(),plan.length,&written,nullptr) && written==plan.length &&
           FlushFileBuffers(next.h);
    }
    if (!ok || !MoveFileW(temp,path)) DeleteFileW(temp);
    return ok && verifyFile(path,plan.result,plan.length);
}
bool transportRead(DWORD access,DWORD disp,DWORD flags) {
    constexpr DWORD reads=GENERIC_READ|READ_CONTROL|SYNCHRONIZE|FILE_READ_DATA|FILE_READ_ATTRIBUTES|FILE_READ_EA;
    return disp==OPEN_EXISTING && (access&(GENERIC_READ|FILE_READ_DATA)) &&
        !(access&~reads) && !(flags&(FILE_FLAG_DELETE_ON_CLOSE|FILE_FLAG_OPEN_REPARSE_POINT));
}
bool targetPath(const wchar_t* path,const wchar_t* game,const wchar_t* trike) {
    if (!path || !*path) return false;
    if (!wcsncmp(path,L"\\\\?\\",4)) path+=4;
    constexpr wchar_t tail[]=L"streaming_graph.core";
    const auto n=wcslen(path);
    if (n<sizeof(tail)/sizeof(wchar_t)-1 || n>=1024 ||
        _wcsicmp(path+n-(sizeof(tail)/sizeof(wchar_t)-1),tail)) return false;
    wchar_t full[1024]{},normalized[1024]{};
    wcscpy_s(normalized,path);
    for(auto& c:normalized) if(c==L'/') c=L'\\';
    if (!_wcsicmp(normalized,L"LocalCacheWinGame\\package\\streaming_graph.core") ||
        !_wcsicmp(normalized,L".\\LocalCacheWinGame\\package\\streaming_graph.core")) return true;
    const auto len=GetFullPathNameW(normalized,1024,full,nullptr);
    if (!len || len>=1024) return false;
    for(const auto known:{game,trike}) {
        if (!*known) continue;
        const auto count=GetFullPathNameW(known,1024,normalized,nullptr);
        if (count && count<1024 && !_wcsicmp(full,normalized)) return true;
    }
    return false;
}
}
