#pragma once
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")
// Dense set of SHA-256 identities. No vehicle data, names or save paths in this file.
// Every snapshot remains addressable when the player loads an older manual save.
namespace records {
using Digest=std::array<Byte,32>;
struct Header{
    char magic[8];unsigned version,count;Digest check;
};
static_assert(sizeof(Header)==48);
constexpr unsigned limit=16384;
struct Book{Header header;Digest hashes[limit];};
Book book{};
SRWLOCK fileLock=SRWLOCK_INIT;
BCRYPT_ALG_HANDLE algorithm{};
std::atomic<bool> usable{false};
wchar_t file[1024]{},next[1024]{};
HANDLE lease=INVALID_HANDLE_VALUE;
Digest digest(const void* data,unsigned bytes){
    Digest h{};
    if(!algorithm||BCryptHash(algorithm,nullptr,0,(PUCHAR)data,bytes,h.data(),32)<0)return {};
    return h;
}
bool store(){
    auto bytes=book.header.count*32u;
    book.header.check=digest(book.hashes,bytes);
    if(book.header.check==Digest{})return false;
    HANDLE tmp=CreateFileW(next,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(tmp==INVALID_HANDLE_VALUE)return false;
    DWORD n=DWORD(sizeof(Header)+bytes),sent{};
    bool ok=WriteFile(tmp,&book,n,&sent,nullptr)&&sent==n&&FlushFileBuffers(tmp);
    CloseHandle(tmp);
    if(ok)ok=MoveFileExW(next,file,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
    if(!ok)DeleteFileW(next);
    return ok;
}
bool load(const wchar_t* path){
    if(!algorithm&&BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
    if(wcscpy_s(file,path)||swprintf_s(next,L"%s.%lu.new",path,GetCurrentProcessId())<0)return false;
    wchar_t held[1024];
    if(swprintf_s(held,L"%s.lock",path)<0)return false;
    lease=CreateFileW(held,GENERIC_READ|GENERIC_WRITE|DELETE,0,nullptr,CREATE_NEW,
                      FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    if(lease==INVALID_HANDLE_VALUE)return false;
    const char magic[8]={'R','T','1','8','S','E','T',0};
    HANDLE h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE){
        if(GetLastError()!=ERROR_FILE_NOT_FOUND)return false;
        book.header={};
        memcpy(book.header.magic,magic,8);
        book.header.version=1;
        return store();
    }
    BY_HANDLE_FILE_INFORMATION info{};DWORD bytes=0;
    bool ok=GetFileInformationByHandle(h,&info)&&!info.nFileSizeHigh&&info.nFileSizeLow<=sizeof(Book)&&
        !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))&&
        ReadFile(h,&book,info.nFileSizeLow,&bytes,nullptr)&&bytes==info.nFileSizeLow;
    CloseHandle(h);
    if(!ok || bytes<sizeof(Header)||memcmp(book.header.magic,magic,8)||book.header.version!=1||
        book.header.count>limit || bytes!=sizeof(Header)+32u*book.header.count)return false;
    return book.header.check!=Digest{} && book.header.check==digest(book.hashes,book.header.count*32u);
}
bool contains(const Digest& h){
    if(h==Digest{}||!usable.load())return false;
    AcquireSRWLockShared(&fileLock);
    const auto end=book.hashes+book.header.count;
    bool hit=std::find(book.hashes,end,h)!=end;
    ReleaseSRWLockShared(&fileLock);
    return hit;
}
// The original v1 file stays readable. For a transporter only the
// domain-separated key is stored. v0.9 maps such an entry to the stock bike.
enum class Kind:Byte{Stock,Standard,Transporter,Roadster,Conflict};
Digest roadKey(const Digest& h){
    if(h==Digest{})return {};
    Byte data[40]={'C','A','S','P',1,0,0,0};
    memcpy(data+8,h.data(),32);
    return digest(data,sizeof(data));
}
Digest transporterKey(const Digest& h){
    if(h==Digest{})return {};
    Byte data[40]={'H','I','T','C',1,0,0,0};
    memcpy(data+8,h.data(),32);
    return digest(data,sizeof(data));
}
Kind variant(const Digest& h){
    if(h==Digest{}||!usable.load())return Kind::Stock;
    auto alt=transporterKey(h);
    const auto road=roadKey(h);
    if(alt==Digest{}||alt==h||road==Digest{}||road==h||road==alt)return Kind::Conflict;
    AcquireSRWLockShared(&fileLock);
    const auto end=book.hashes+book.header.count;
    const bool normal=std::find(book.hashes,end,h)!=end;
    const bool carrier=std::find(book.hashes,end,alt)!=end;
    const bool car=std::find(book.hashes,end,road)!=end;
    ReleaseSRWLockShared(&fileLock);
    if(int(normal)+int(carrier)+int(car)>1)return Kind::Conflict;
    if(car)return Kind::Roadster;
    return normal?Kind::Standard:carrier?Kind::Transporter:Kind::Stock;
}
bool setVariant(const Digest& h,Kind kind){
    if(h==Digest{}||!usable.load())return false;
    const auto alt=transporterKey(h);
    const auto road=roadKey(h);
    if(alt==Digest{}||alt==h||road==Digest{}||road==h||road==alt||kind==Kind::Conflict)return false;
    AcquireSRWLockExclusive(&fileLock);
    if(!usable.load()){ReleaseSRWLockExclusive(&fileLock);return false;}
    auto& n=book.header.count;
    auto end=book.hashes+n;
    auto plain=std::find(book.hashes,end,h);
    auto trailer=std::find(book.hashes,end,alt);
    auto car=std::find(book.hashes,end,road);
    if(int(plain!=end)+int(trailer!=end)+int(car!=end)>1){ReleaseSRWLockExclusive(&fileLock);return false;}
    auto found=plain!=end?plain:trailer!=end?trailer:car;
    const auto& desired=kind==Kind::Roadster?road:kind==Kind::Transporter?alt:h;
    bool ok=true;
    if(kind==Kind::Stock){
        if(found!=end){*found=book.hashes[--n];ok=store();}
    }else if(found==end){
        if(n==limit)ok=false;
        else {book.hashes[n++]=desired;ok=store();}
    }else if(*found!=desired){
        *found=desired;ok=store();
    }
    if(!ok){usable.store(false);report("metadata_unavailable",n);}
    ReleaseSRWLockExclusive(&fileLock);
    return ok;
}
bool set(const Digest& h,bool addon){
    return setVariant(h,addon?Kind::Standard:Kind::Stock);
}
bool canBuild(){
    if(!usable.load())return false;
    AcquireSRWLockShared(&fileLock);
    const bool space=book.header.count+8<limit;
    ReleaseSRWLockShared(&fileLock);
    return space;
}
Digest garage(const void* row,addr manager,const void* snapshot=nullptr) noexcept {
    if(!row||!manager)return {};
    const auto offset=reinterpret_cast<addr>(row)-(manager+8);
    if(offset>=0x50000 || offset%0x50)return {};
    __try{
        // Garage pool: 4096 slots at manager+8, 0x50 bytes each. The slot,
        // terminal and time identify a snapshot, not a permanent vehicle.
        // Renew the key around the native garage transitions in vehicles.inl.
        if(snapshot)row=snapshot; // Pool offset is always derived from the real row.
        const auto cfg=field<Byte>(row,8)&0x3f;
        if((cfg!=0x12&&cfg!=0x11) || field<Byte>(row,0x28)==4)return {};
        const auto terminal=field<addr>(row,0),stamp=field<addr>(row,0x30);
        if(!terminal||terminal==~addr(0)||!stamp)return {};
        const addr key[]={cfg==0x11?0x4341535047415247ull:0x5254474152414745ull,terminal,stamp,offset/0x50};
        return digest(key,sizeof(key));
    }__except(EXCEPTION_EXECUTE_HANDLER){return {};}
}
Digest world(const void* row) noexcept {
    if(!row)return {};
    __try{
        // This is a completed native world record, never a save file.
        const auto type=field<addr>(row,0x50)>>56;
        if((type!=13&&type!=14)||field<Byte>(row,0x62)!=1)return {};
        Byte key[0xb1];key[0]=0x57;memcpy(key+1,row,0xb0);
        return digest(key,sizeof(key));
    }__except(EXCEPTION_EXECUTE_HANDLER){return {};}
}
}
