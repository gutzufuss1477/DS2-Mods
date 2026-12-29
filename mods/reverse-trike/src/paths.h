#pragma once
#include <shlobj.h>
#include <bcrypt.h>
#include <strsafe.h>
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"bcrypt.lib")

// Only the DS2 executable and the current user's Local AppData are inputs.
// Never resolve assets against the process working directory.
wchar_t logName[MAX_PATH]{},cacheDir[MAX_PATH]{},registryName[MAX_PATH]{};
namespace portable {
HMODULE module{};
wchar_t game[MAX_PATH]{};
wchar_t home[MAX_PATH]{};
bool directory(const wchar_t* path) {
    if(!CreateDirectoryW(path,nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    const DWORD flags=GetFileAttributesW(path);
    return flags!=INVALID_FILE_ATTRIBUTES && (flags&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))==FILE_ATTRIBUTE_DIRECTORY;
}
bool locations(const wchar_t* exe,const wchar_t* local) {
    if(!local || !*local || !exe || !*exe || FAILED(StringCchCopyW(game,MAX_PATH,exe)))return false;
    if(FAILED(StringCchPrintfW(home,MAX_PATH,L"%s\\ReverseTrike",local))||!directory(home))return false;
    if(FAILED(StringCchPrintfW(logName,MAX_PATH,L"%s\\ReverseTrike.log",home))||
       FAILED(StringCchPrintfW(registryName,MAX_PATH,L"%s\\ReverseTrike.instances",home))||
       FAILED(StringCchPrintfW(cacheDir,MAX_PATH,L"%s\\Cache-1.10.89.0-10",home))||
       !directory(cacheDir))return false;
    return SUCCEEDED(StringCchCatW(cacheDir,MAX_PATH,L"\\"));
}
bool localPaths(const wchar_t* exe) {
    wchar_t local[MAX_PATH]{};
    return SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local))
        && locations(exe,local);
}
bool regular(const wchar_t* file,bool missingOK){
    const DWORD attr=GetFileAttributesW(file);
    if(attr==INVALID_FILE_ATTRIBUTES)return missingOK && GetLastError()==ERROR_FILE_NOT_FOUND;
    return !(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
bool oldModule(const wchar_t* exe){
    const auto slash=wcsrchr(exe,L'\\');
    if(!slash)return true;
    wchar_t path[MAX_PATH]{};
    return GetModuleHandleW(L"DS2Trike14.asi") ||
        FAILED(StringCchPrintfW(path,MAX_PATH,L"%.*s\\DS2Trike14.asi",int(slash-exe),exe)) ||
        GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES;
}
}
