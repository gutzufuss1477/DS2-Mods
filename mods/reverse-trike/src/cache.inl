// Included inside namespace view. Cache files are rebuilt only in our
// profile directory. Every original is opened for reading only.
namespace builder {
#include "expected.h"
struct Handle{
    HANDLE h;
    explicit Handle(HANDLE v=INVALID_HANDLE_VALUE):h(v){}
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    explicit operator bool()const{return h && h!=INVALID_HANDLE_VALUE;}
    void close(){if(*this)CloseHandle(h);h=INVALID_HANDLE_VALUE;}
    ~Handle(){close();}
};
struct Provider{
    BCRYPT_ALG_HANDLE alg{};
    Provider(){if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)alg=nullptr;}
    ~Provider(){if(alg)BCryptCloseAlgorithmProvider(alg,0);}
};
constexpr DWORD chunk=1024*1024;
struct Buffer{
    Byte* data=static_cast<Byte*>(VirtualAlloc(nullptr,chunk,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    ~Buffer(){if(data)VirtualFree(data,0,MEM_RELEASE);}
};
bool transfer(HANDLE h,Byte* p,DWORD n){
    DWORD done{};
    return ReadFile(h,p,n,&done,nullptr) && done==n;
}
bool seek(HANDLE h,DWORD offset){
    LARGE_INTEGER p{};p.QuadPart=offset;
    return SetFilePointerEx(h,p,nullptr,FILE_BEGIN)!=FALSE;
}
HANDLE openRead(const wchar_t* path){
    return CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
        FILE_FLAG_SEQUENTIAL_SCAN|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
}
bool matchesFile(BCRYPT_ALG_HANDLE alg,Byte* data,HANDLE file,DWORD bytes,const Byte* digest){
    BY_HANDLE_FILE_INFORMATION info{};
    if(!GetFileInformationByHandle(file,&info) || info.nFileSizeHigh || info.nFileSizeLow!=bytes ||
       (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) || !seek(file,0))return false;
    BCRYPT_HASH_HANDLE hash{};
    if(BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)<0)return false;
    bool good=true;
    while(bytes){
        const DWORD n=bytes<chunk?bytes:chunk;
        if(!transfer(file,data,n)||BCryptHashData(hash,data,n,0)<0){good=false;break;}
        bytes-=n;
    }
    Byte result[32]{};
    good=good && BCryptFinishHash(hash,result,32,0)>=0 && !memcmp(result,digest,32);
    BCryptDestroyHash(hash);
    return good;
}
bool verifyGame(){
    Provider provider;Buffer buf;Handle source(openRead(portable::game));
    return provider.alg && buf.data && source && matchesFile(provider.alg,buf.data,source.h,117851944,gameHash);
}
struct Patch{const Byte* data{};DWORD bytes{};};
bool unpackResource(unsigned i,BCRYPT_ALG_HANDLE alg,Patch& p){
    const auto mod=portable::module;
    if(!mod || i>=count)return false;
    auto resource=FindResourceW(mod,MAKEINTRESOURCEW(201u+i),MAKEINTRESOURCEW(10));
    if(!resource)return false;
    const auto block=LoadResource(mod,resource);
    if(!block)return false;
    p.data=static_cast<const Byte*>(LockResource(block));
    p.bytes=SizeofResource(mod,resource);
    Byte check[32]{};
    return p.data && p.bytes && BCryptHash(alg,nullptr,0,const_cast<Byte*>(p.data),p.bytes,check,32)>=0 &&
        !memcmp(check,expected[i][2],32);
}
// Little-endian (offset, size) pairs. UINT32_MAX means "read literal
// bytes from this resource". Other offsets are confined to the source.
bool reconstruct(const Patch& p,HANDLE src,DWORD srcLength,HANDLE out,DWORD remaining,Byte* buf){
    const Byte* cur=p.data;
    DWORD left=p.bytes;
    while(left){
        if(left<8)return false;
        DWORD offset=field<DWORD>(cur,0),n=field<DWORD>(cur,4);
        cur+=8;left-=8;
        if(!n || n>remaining)return false;
        remaining-=n;
        const bool literal=offset==MAXDWORD;
        if(literal){if(n>left)return false;}
        else if(offset>srcLength || n>srcLength-offset || !seek(src,offset))return false;
        while(n){
            const DWORD amount=n<chunk?n:chunk;
            if(!literal && !transfer(src,buf,amount))return false;
            DWORD sent=0;
            if(!WriteFile(out,literal?cur:buf,amount,&sent,nullptr)||sent!=amount)return false;
            if(literal){cur+=amount;left-=amount;}
            n-=amount;
        }
    }
    return remaining==0;
}
unsigned rebuilt{};
bool build(unsigned i,HANDLE source,const Patch& patch,BCRYPT_ALG_HANDLE alg,Byte* buf){
    wchar_t tmp[MAX_PATH]{};
    if(FAILED(StringCchPrintfW(tmp,MAX_PATH,L"%s.%lu.%llu.partial",cache[i],GetCurrentProcessId(),GetTickCount64())))return false;
    Handle file(CreateFileW(tmp,GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    if(!file)return false;
    const bool verified=reconstruct(patch,source,sizes[0][i],file.h,sizes[1][i],buf) &&
        FlushFileBuffers(file.h) && matchesFile(alg,buf,file.h,sizes[1][i],expected[i][1]);
    file.close();
    if(!verified || !portable::regular(cache[i],true) ||
        !MoveFileExW(tmp,cache[i],MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING)){
        DeleteFileW(tmp);return false;
    }
    rebuilt|=1u<<i;
    return true;
}
bool prepare(){
    rebuilt=0;
    Provider provider;Buffer buf;
    if(!provider.alg || !buf.data)return false;
    // The instance registry holds an exclusive lease across the session.
    // Verify ALL four inputs before publishing any repaired files.
    Handle files[count];Patch patches[count]{};
    unsigned missing=0;
    for(unsigned i=0;i<count;i++){
        files[i].h=openRead(originals[i]);
        if(!files[i] || !matchesFile(provider.alg,buf.data,files[i].h,sizes[0][i],expected[i][0])){
            report("unsupported_archive",i,0);return false;
        }
        if(!portable::regular(cache[i],true)){report("unsafe_cache_path",i,0);return false;}
        Handle existing(openRead(cache[i]));
        if(existing && matchesFile(provider.alg,buf.data,existing.h,sizes[1][i],expected[i][1]))continue;
        if(!unpackResource(i,provider.alg,patches[i])){report("resource_failed",i,0);return false;}
        missing|=1u<<i;
    }
    for(unsigned i=0;i<count;i++)if(missing&(1u<<i)){
        if(!build(i,files[i].h,patches[i],provider.alg,buf.data)){report("cache_write_failed",i,GetLastError());return false;}
    }
    return true;
}
INIT_ONCE once=INIT_ONCE_STATIC_INIT;
std::atomic<bool> complete{false};
BOOL CALLBACK initialize(PINIT_ONCE,PVOID,PVOID*){
    const ULONGLONG start=GetTickCount64();
    const bool ok=prepare();
    if(!ok)failed.store(true);
    complete.store(ok);
    report(ok?(rebuilt?"cache_built":"cache_verified"):"cache_disabled",rebuilt,unsigned(GetTickCount64()-start));
    // Never retry in this game session. Final handles must use a single view.
    return TRUE;
}
bool ready(){
    return InitOnceExecuteOnce(&once,initialize,nullptr,nullptr) && complete.load();
}
}
