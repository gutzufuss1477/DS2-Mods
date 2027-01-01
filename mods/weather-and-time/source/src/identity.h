#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <cstring>
namespace sky {
inline bool steamFile(const wchar_t* path){
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
        OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    constexpr unsigned char expected[]={
        0xbf,0x3d,0x1c,0x66,0x55,0x45,0x93,0x0b,0xc8,0x50,0xd8,0xf5,0xdf,0x48,0x6f,0x73,
        0x95,0x88,0x5b,0xb7,0x29,0xd4,0xfd,0x40,0x8f,0xdb,0x03,0x39,0x0d,0xe0,0x76,0x5b};
    std::array<unsigned char,65536> buffer;
    unsigned char digest[32]{};
    BCRYPT_HASH_HANDLE hash{};
    LARGE_INTEGER size{};
    bool ok=GetFileSizeEx(file,&size)&&size.QuadPart==117851944 &&
        BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&hash,nullptr,0,nullptr,0,0)==0;
    while(ok){
        DWORD n=0;
        if(!ReadFile(file,buffer.data(),static_cast<DWORD>(buffer.size()),&n,nullptr)){ok=false;break;}
        if(!n)break;
        ok=BCryptHashData(hash,buffer.data(),n,0)==0;
    }
    ok=ok&&BCryptFinishHash(hash,digest,sizeof digest,0)==0&&!memcmp(digest,expected,sizeof digest);
    if(hash)BCryptDestroyHash(hash);
    CloseHandle(file);
    return ok;
}
}
