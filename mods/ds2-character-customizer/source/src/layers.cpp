#include "overlay.h"
#include "swimfit.h"
#include "nape.h"
#include <algorithm>
#include <cstring>
#include <cwchar>
#include <cmath>
#include <cstdint>
#include <numeric>

namespace porter {
namespace {
struct SourceChunk {unsigned file; unsigned long long offset; DWORD packed,dst,size;};
struct Piece {int src; DWORD size;};
struct HoodRange {DWORD offset,count;};
#include "layers.h"
#include "rainfit.h"
// Decode one bounded LZ4 block. The generated plan selects exactly the
// required local chunks, and the final private file must match its digest.
bool decode(const std::vector<BYTE>& input,BYTE* output,size_t size) {
    size_t src=0,dst=0;
    auto length=[&](size_t n) {
        if (n==15) {
            for (;;) {
                if (src==input.size()) return size+1;
                BYTE b=input[src++];n+=b;
                if (b!=255) break;
            }
        }
        return n;
    };
    while (src<input.size()) {
        BYTE token=input[src++];
        size_t n=length(token>>4);
        if (n>size-dst || n>input.size()-src) return false;
        std::memcpy(output+dst,input.data()+src,n);
        dst+=n;src+=n;
        if (src==input.size()) return dst==size;
        if (input.size()-src<2) return false;
        auto distance=size_t(input[src])+(size_t(input[src+1])<<8);src+=2;
        if (!distance || distance>dst) return false;
        n=length(token&15)+4;
        if (n>size-dst) return false;
        while (n--) {output[dst]=output[dst-distance];++dst;}
    }
    return false;
}
bool assemble(const wchar_t* parent,const wchar_t* dir,std::vector<BYTE>& output) {
    constexpr DWORD block=262144;
    std::vector<BYTE> pool(std::size(chunks)*block);
    for (const auto& c:chunks) {
        wchar_t filename[1200]{};
        if (swprintf_s(filename,L"%s\\package.42.%02u.core.stream",parent,c.file)<0) return false;
        File f(CreateFileW(filename,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr));
        LARGE_INTEGER at{};at.QuadPart=c.offset;
        std::vector<BYTE> packed(c.packed);
        DWORD bytes{};
        if (f.h==INVALID_HANDLE_VALUE || !SetFilePointerEx(f.h,at,nullptr,FILE_BEGIN) ||
            !ReadFile(f.h,packed.data(),c.packed,&bytes,nullptr) || bytes!=c.packed ||
            c.dst+c.size>pool.size() || !decode(packed,pool.data()+c.dst,c.size)) return false;
    }
    std::vector<BYTE> stream;stream.reserve(unpackedSize);
    for (const auto& piece:pieces) {
        if (piece.size>unpackedSize-stream.size()) return false;
        if (piece.src==-1) stream.insert(stream.end(),piece.size,0);
        else {
            const bool stitch=piece.src<0;
            const size_t offset=stitch?-piece.src-2:piece.src;
            const auto* input=stitch?seams:pool.data();
            if (offset+piece.size>(stitch?sizeof seams:pool.size())) return false;
            stream.insert(stream.end(),input+offset,input+offset+piece.size);
        }
    }
    if (stream.size()!=12901986 || !rainfit::bindHoods(pool,stream)) return false;
    const auto gather=[&](const auto& recipe,swim::Bytes& dst) {
        for (const auto& piece:recipe) {
            if (piece.src<0 || size_t(piece.src)+piece.size>pool.size()) return false;
            dst.insert(dst.end(),pool.data()+piece.src,pool.data()+piece.src+piece.size);
        }
        return true;
    };
    swim::Bytes hair;
    swim::Panel underlayer;
    if (!gather(napeGuide,hair) || !makeNape(hair,underlayer)) return false;
    underlayer.emit(stream);
    // Append the four fitted H3 panels to the layers reconstructed from the game.
    // Hash the same mapping that is copied. Never fall back to the old panel layout.
    wchar_t path[1200]{};
    if (swprintf_s(path,L"%s\\%s",dir,panelsName)<0) return false;
    File file(CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
    Mapping panels(file.h);
    if (!panels.data || panels.size!=7011770 || !digest(panels.data,panels.size,
        "2a9eeea6d725cecc069770e407e17fcb63078c320ae6effeb5f9f90aa6aabfe7")) return false;
    stream.insert(stream.end(),panels.data,panels.data+panels.size);
    if (stream.size()!=unpackedSize) return false;
    constexpr DWORD count=(unpackedSize+block-1)/block;
    constexpr DWORD header=32+32*count;
    output.assign(header,0);
    output.reserve(layerSize);
    auto put=[&](size_t pos,DWORD n){std::memcpy(output.data()+pos,&n,sizeof n);};
    put(0,0x52415344);put(4,0x10003);put(8,count);put(12,header);put(16,unpackedSize);
    std::memcpy(output.data()+24,"PADDING*",8);
    for (DWORD i=0;i<count;++i) {
        const DWORD pos=i*block,len=(std::min)(block,unpackedSize-pos),entry=32+i*32;
        if (len<15) return false;
        put(entry,pos);put(entry+8,static_cast<DWORD>(output.size()));put(entry+16,len);
        put(entry+20,len+2+(len-15)/255);output[entry+24]=3;
        std::memset(output.data()+entry+25,0x55,7);
        output.push_back(0xf0);output.insert(output.end(),(len-15)/255,255);
        output.push_back(static_cast<BYTE>((len-15)%255));
        output.insert(output.end(),stream.data()+pos,stream.data()+pos+len);
    }
    return output.size()==layerSize && digest(output.data(),layerSize,layerHash);
}
}
bool readBlock(const wchar_t* filename,unsigned long long start,DWORD size,BYTE* dst,DWORD n) {
    File f(CreateFileW(filename,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr));
    LARGE_INTEGER at{};at.QuadPart=start;
    DWORD got{};
    std::vector<BYTE> data(size);
    return f.h!=INVALID_HANDLE_VALUE && SetFilePointerEx(f.h,at,nullptr,FILE_BEGIN) &&
        ReadFile(f.h,data.data(),size,&got,nullptr) && got==size && decode(data,dst,n);
}
bool fillStitches(BYTE* dst,DWORD size) {
    if (size>sizeof seams) return false;
    std::memcpy(dst,seams,size);return true;
}
bool verifySkin(const wchar_t* dir) {
    wchar_t path[1200]{};
    return swprintf_s(path,L"%s\\%s",dir,skinName)>=0 &&
        verifyFile(path,"c82c1f03f5504322f3426844ba7f0c188730810d7d4b4e2278c3dfb285ca1a42",11206660);
}
namespace {
bool preparePrivate(const wchar_t* parent,const wchar_t* dir,bool scanner) try {
    const auto& plan=scannerRecipe();
    const auto hash=scanner?plan.result:layerHash;
    const DWORD size=scanner?plan.length:layerSize;
    DWORD attr=GetFileAttributesW(dir);
    if ((attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))!=FILE_ATTRIBUTE_DIRECTORY) return false;
    wchar_t filename[1200]{},temp[1200]{};
    if (swprintf_s(filename,L"%s\\%hs.%s",dir,hash,scanner?L"core":L"stream")<0 ||
        swprintf_s(temp,L"%s\\%hs-%lu-%llu.partial",dir,hash,GetCurrentProcessId(),GetTickCount64())<0) return false;
    if (GetFileAttributesW(filename)!=INVALID_FILE_ATTRIBUTES) return verifyFile(filename,hash,size);
    std::vector<BYTE> output;
    if (scanner) {
        wchar_t path[1200]{};
        if (swprintf_s(path,L"%s\\package.00.00.core",parent)<0) return false;
        std::vector<BYTE> src(plan.size);
        if (!readBlock(path,63834048,46443,src.data(),plan.size) ||
            !transform(plan,src.data(),plan.size,output)) return false;
    } else if (!assemble(parent,dir,output)) return false;
    bool done=false;
    {
        File f(CreateFileW(temp,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
        if (f.h==INVALID_HANDLE_VALUE) return false;
        DWORD written{};
        done=WriteFile(f.h,output.data(),size,&written,nullptr) && written==size && FlushFileBuffers(f.h);
    }
    if (!done || !MoveFileW(temp,filename)) DeleteFileW(temp);
    return done && verifyFile(filename,hash,size);
} catch (...) {return false;}
}
bool prepareLayers(const wchar_t* parent,const wchar_t* dir) {return preparePrivate(parent,dir,false);}
bool prepareScanner(const wchar_t* parent,const wchar_t* dir) {return preparePrivate(parent,dir,true);}
}
