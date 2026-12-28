#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <cstdint>
#include <cstring>
#include <intrin.h>
#include <MinHook.h>
using Byte=std::uint8_t;
using addr=std::uintptr_t;
using Handoff=void (__fastcall*)(void*, Byte);
constexpr addr entry=0x1011c10;
constexpr addr mount=0xf9a614, resumeBike=0x10097c2, equipment=0x1081ca3;
enum class Choice { native, keep, transferred, missing, unknown, unreadable };

template<typename T> inline T field(const void* obj, size_t pos) noexcept {
    T result{};
    memcpy(&result,static_cast<const Byte*>(obj)+pos,sizeof(T));
    return result;
}
// Inspect only the ride state. Do not write inventory, slot flags, player transforms or save data.
inline Choice selectHandoff(const void* ride,Byte quiet,addr caller) noexcept {
    if(!((caller==mount && quiet==0) || (caller==resumeBike && quiet==1) ||
         (caller==equipment && quiet==0))) return Choice::unknown;
    if(!ride) return Choice::missing;
    __try {
        if(field<unsigned>(ride,0x2a0)!=2u) return Choice::native;
        if(field<Byte>(ride,0x470)) return Choice::transferred;
        auto eq=field<void*>(ride,0x98);
        if(!eq || !field<void*>(ride,0x30) || !field<void*>(eq,0xb50)) return Choice::missing;
        return Choice::keep;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return Choice::unreadable; }
}
template<size_t N> inline bool equalBytes(const Byte* p,const Byte (&expected)[N]) noexcept {
    return memcmp(p,expected,N)==0;
}
inline bool matches(const Byte* base) noexcept {
    __try {
        auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 || dos->e_lfanew>0x100000)return false;
        auto nt=reinterpret_cast<const IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
        if(nt->Signature!=IMAGE_NT_SIGNATURE || nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64 ||
           nt->FileHeader.TimeDateStamp!=0x6a3dae46 || nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
           nt->OptionalHeader.SizeOfImage!=0xb292000) return false;
        constexpr Byte start[]={0x4c,0x8b,0xdc,0x49,0x89,0x5b,0x18,0x49,0x89,0x73,0x20,0x57,0x48,0x81,0xec,0x70,1,0,0,0x48,0x8b,0x81,0x20,0x02,0,0};
        constexpr Byte bike[]={0x83,0xf8,2,0x0f,0x85,0x95,0,0,0,0x48,0x8b,0x83,0x98,0,0,0,0x48,0x8b,0x90,0x50,0x0b,0,0};
        constexpr Byte helper[]={0x41,0xb8,0xe9,0x4e,0x2d,0x62};
        constexpr Byte transfer[]={0xe8,0xd9,0xa9,0xf2,0xff,0x88,0x83,0x70,4,0,0};
        constexpr Byte dismount[]={0x4c,0x8b,0xdc,0x53,0x48,0x81,0xec,0x70,1,0,0,0x80,0xb9,0x70,4,0,0,0};
        constexpr Byte a[]={0xe8,0xfc,0x75,0x07,0};
        constexpr Byte b[]={0xe8,0x4e,0x84,0,0};
        constexpr Byte c[]={0xe8,0x6d,0xff,0xf8,0xff};
        return equalBytes(base+entry,start) && equalBytes(base+0x1011ddf,bike) &&
           equalBytes(base+0x1011e3d,helper) && equalBytes(base+0x1011e72,transfer) &&
           equalBytes(base+0x10107f0,dismount) && equalBytes(base+mount-5,a) &&
           equalBytes(base+resumeBike-5,b) && equalBytes(base+equipment-5,c);
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
inline MH_STATUS attach(Handoff site,Handoff hook,Handoff &original) noexcept {
    auto status=MH_Initialize();
    if(status!=MH_OK)return status;
    LPVOID trampoline=nullptr;
    status=MH_CreateHook(reinterpret_cast<LPVOID>(site),reinterpret_cast<LPVOID>(hook),&trampoline);
    if(status!=MH_OK)return status;
    original=reinterpret_cast<Handoff>(trampoline);
    return MH_EnableHook(reinterpret_cast<LPVOID>(site));
}
