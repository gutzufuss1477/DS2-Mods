#include "portable_manifest.hpp"
struct CacheFile {WCHAR original[2048],cache[2048];const char* sourceHash;const char* cacheHash;};
CacheFile CacheFiles[2]={};
WCHAR cacheFolder[2048]={};
HANDLE cachePins[2]={},sourcePins[2]={};
bool pathJoin(WCHAR*out,const WCHAR*folder,const WCHAR*name){
 u32 n=0;for(;folder[n];++n){if(n>=1800)return false;out[n]=folder[n];}
 for(u32 j=0;name[j];++j){if(n>=2047)return false;out[n++]=name[j];}out[n]=0;return true;
}
bool moduleFolder(HMODULE module,WCHAR*out){u32 n=GetModuleFileNameW(module,out,1800);if(!n||n>=1800)return false;
 while(n&&out[n-1]!=L'\\'&&out[n-1]!=L'/')--n;out[n]=0;return n!=0;}
bool portablePaths(){
 // Host serializes resource preparation; avoid large startup stack frames.
 static WCHAR folder[2048],game[2048],package[2048];
 if(!moduleFolder(selfModule,folder)||!moduleFolder(nullptr,game)||!pathJoin(cacheFolder,folder,L"atlas_chiral\\")||
    !pathJoin(package,game,L"LocalCacheWinGame\\package\\"))return false;
 for(u32 i=0;i<2;++i){auto&f=CacheFiles[i];f.sourceHash=PortableFiles[i].originalHash;f.cacheHash=PortableFiles[i].resultHash;
  if(!pathJoin(f.original,package,PortableFiles[i].name)||!pathJoin(f.cache,cacheFolder,i?L"links-v1.cache":L"geometry-v1.cache"))return false;}
 return true;
}
bool ensureCacheDirectory(){
 CreateDirectoryW(cacheFolder,nullptr);
 DWORD attributes=GetFileAttributesW(cacheFolder);
 return attributes!=0xffffffffu&&(attributes&0x10)!=0&&(attributes&0x400)==0;
}
HANDLE createCacheWorkFile(const WCHAR* folder){
 // CREATE_NEW gives each builder exclusive ownership, including after a crash.
 constexpr DWORD createNew=1, readWriteDelete=0xc0010000u;
 constexpr WCHAR hex[]=L"0123456789abcdef";
 WCHAR name[]=L"atlas-00000000-00.building";
 DWORD process=GetCurrentProcessId();
 for(unsigned i=0;i<8;++i)name[6+i]=hex[(process>>(28-4*i))&15];
 static WCHAR path[2048]; // Cache preparation is serialized by the host.
 for(unsigned slot=0;slot<256;++slot){
  name[15]=hex[slot>>4];name[16]=hex[slot&15];
  if(!pathJoin(path,folder,name))return InvalidHandle;
  HANDLE file=CreateFileW(path,readWriteDelete,0,nullptr,createNew,0x80,nullptr);
  if(file!=InvalidHandle)return file;
  DWORD error=GetLastError();
  if(error!=80&&error!=183)return InvalidHandle;
 }
 return InvalidHandle;
}
void discardCacheWorkFile(HANDLE file){
 // FileDispositionInfo addresses the open file, even if another builder is active.
 unsigned char remove=1;
 SetFileInformationByHandle(file,4,&remove,sizeof(remove));
 CloseHandle(file);
}
bool publishCacheWorkFile(HANDLE file,const WCHAR*target,const char*expected){
 char digest[65];
 if(!FlushFileBuffers(file)||!hashOpenFile(file,digest)||!sameDigest(digest,expected))return false;
 // Windows FILE_RENAME_INFO. Keep the verified file open until the rename completes.
 struct RenameInfo {DWORD flags;HANDLE directory;DWORD bytes;WCHAR name[2048];};
 static_assert(__builtin_offsetof(RenameInfo,name)==20);
 static RenameInfo rename; // The host serializes cache preparation.
 rename.flags=1;rename.directory=nullptr;
 unsigned length=0;
 while(length<2048&&target[length]){rename.name[length]=target[length];++length;}
 if(length==0||length==2048)return false;
 rename.name[length]=0;
 rename.bytes=length*sizeof(WCHAR);
 return SetFileInformationByHandle(file,3,&rename,sizeof(rename))!=0;
}
const EmbeddedPayload* validatedEmbedded(const WCHAR*name,const char*expected){
 const auto*p=findEmbeddedPayload(name);
 if(!p||!p->data||!p->size||!sameDigest(p->sha256,expected))return nullptr;
 craft::Sha256 hash;hash.update(p->data,p->size);u8 bytes[32];hash.finish(bytes);
 char digest[65];constexpr char hex[]="0123456789abcdef";
 for(u32 i=0;i<32;++i){digest[2*i]=hex[bytes[i]>>4];digest[2*i+1]=hex[bytes[i]&15];}digest[64]=0;
 return sameDigest(digest,expected)?p:nullptr;
}
bool buildPortableFile(u32 index){
 const auto&spec=PortableFiles[index];auto&f=CacheFiles[index];char hash[65];
 sourcePins[index]=CreateFileW(f.original,0x80000000u,1,nullptr,3,0x80,nullptr);
 if(sourcePins[index]==InvalidHandle||!hashOpenFile(sourcePins[index],hash)||!sameDigest(hash,spec.originalHash))return false;
 cachePins[index]=CreateFileW(f.cache,0x80000000u,1,nullptr,3,0x80,nullptr);
 if(cachePins[index]!=InvalidHandle&&hashOpenFile(cachePins[index],hash)&&sameDigest(hash,spec.resultHash))return true;
 if(cachePins[index]!=InvalidHandle)CloseHandle(cachePins[index]);cachePins[index]=nullptr;
 // Own temporary file only. Original archives are never opened for writing.
 HANDLE output=createCacheWorkFile(cacheFolder);if(output==InvalidHandle)return false;
 u8*block=(u8*)VirtualAlloc(nullptr,1024*1024,0x3000,4);bool ok=block!=nullptr;u64 total=0;
 log("CHIRAL_CACHE_BUILD: reconstructing own cache from unchanged original + embedded assets.");
 for(u32 i=0;i<spec.count&&ok;++i){const auto&s=spec.segments[i];HANDLE input=sourcePins[index];const u8*embedded=nullptr;
  if(s.name){const auto*p=validatedEmbedded(s.name,s.hash);
   ok=p&&s.offset<=p->size&&s.length<=p->size-s.offset;if(ok)embedded=p->data+s.offset;}
  else if(ok)ok=SetFilePointerEx(input,(long long)s.offset,nullptr,0)!=0;
  for(u64 left=s.length;left&&ok;){u32 chunk=left>1024*1024?1024*1024:u32(left),got=0,wrote=0;
   const u8*data=block;
   if(embedded)data=embedded+(s.length-left);
   else ok=ReadFile(input,block,chunk,&got,nullptr)&&got==chunk;
   if(ok)ok=WriteFile(output,data,chunk,&wrote,nullptr)&&wrote==chunk;
   left-=chunk;total+=chunk;}
 }
 if(block)VirtualFree(block,0,0x8000);
 if(!ok||total!=spec.resultSize||!publishCacheWorkFile(output,f.cache,spec.resultHash)){
  discardCacheWorkFile(output);return false;
 }
 CloseHandle(output);
 cachePins[index]=CreateFileW(f.cache,0x80000000u,1,nullptr,3,0x80,nullptr);
 return cachePins[index]!=InvalidHandle&&hashOpenFile(cachePins[index],hash)&&sameDigest(hash,spec.resultHash);
}
void closeCachePins(){for(auto&h:cachePins){if(h&&h!=InvalidHandle)CloseHandle(h);h=nullptr;}
 for(auto&h:sourcePins){if(h&&h!=InvalidHandle)CloseHandle(h);h=nullptr;}}
bool preparePortable(){
 if(!portablePaths()||!ensureCacheDirectory())return false;
 for(u32 i=0;i<2;++i)if(!buildPortableFile(i)){closeCachePins();return false;}
 log("CHIRAL_PORTABLE_CACHE_READY: native originals and own cache verified; no host hash dependency.");return true;
}
