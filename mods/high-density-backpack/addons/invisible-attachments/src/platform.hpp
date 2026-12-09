#pragma once
using u8 = unsigned char;
using u16 = unsigned short;
using u32 = unsigned int;
using s32 = int;
using u64 = unsigned long long;
using s64 = long long;
using Handle = void*;
struct MemoryInfo {
    void* base; void* allocationBase; u32 allocationProtect, padding;
    u64 size; u32 state, protect, type, padding2;
};
extern "C" {
__declspec(dllimport) Handle __stdcall GetModuleHandleW(const wchar_t*);
__declspec(dllimport) int __stdcall GetModuleHandleExW(u32,const wchar_t*,Handle*);
__declspec(dllimport) u32 __stdcall GetModuleFileNameW(Handle,wchar_t*,u32);
__declspec(dllimport) int __stdcall DisableThreadLibraryCalls(Handle);
__declspec(dllimport) Handle __stdcall CreateThread(void*,u64,u32 (__stdcall *)(void*),void*,u32,u32*);
__declspec(dllimport) Handle __stdcall CreateMutexW(void*,int,const wchar_t*);
__declspec(dllimport) int __stdcall CloseHandle(Handle);
__declspec(dllimport) u32 __stdcall GetLastError();
__declspec(dllimport) void __stdcall Sleep(u32);
__declspec(dllimport) Handle __stdcall GetCurrentProcess();
__declspec(dllimport) void* __stdcall VirtualAlloc(void*,u64,u32,u32);
__declspec(dllimport) int __stdcall VirtualFree(void*,u64,u32);
__declspec(dllimport) int __stdcall VirtualProtect(void*,u64,u32,u32*);
__declspec(dllimport) u64 __stdcall VirtualQuery(const void*,MemoryInfo*,u64);
__declspec(dllimport) int __stdcall FlushInstructionCache(Handle,const void*,u64);
__declspec(dllimport) Handle __stdcall CreateFileW(const wchar_t*,u32,u32,void*,u32,u32,Handle);
__declspec(dllimport) int __stdcall WriteFile(Handle,const void*,u32,u32*,void*);
__declspec(dllimport) u32 __stdcall GetPrivateProfileStringW(const wchar_t*,const wchar_t*,const wchar_t*,wchar_t*,u32,const wchar_t*);
long _InterlockedCompareExchange(volatile long*,long,long);
long long _InterlockedCompareExchange64(volatile long long*,long long,long long);
}
#pragma intrinsic(_InterlockedCompareExchange)
#pragma intrinsic(_InterlockedCompareExchange64)
inline void copy_bytes(void* dst,const void* src,u32 size) {
    auto* d=(u8*)dst;auto* s=(const u8*)src;
    for(u32 i=0;i<size;++i)d[i]=s[i];
}
inline bool equal_bytes(const void* a,const void* b,u32 size) {
    auto* x=(const u8*)a;auto* y=(const u8*)b;
    for(u32 i=0;i<size;++i)if(x[i]!=y[i])return false;
    return true;
}
template<class T> inline T at(const void* p,u32 offset) {return *(const T*)((const u8*)p+offset);}
