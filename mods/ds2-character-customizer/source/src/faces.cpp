#include "editor.h"
#include <cstring>

namespace wardrobe {
namespace {
template<class T> T read(const BYTE* ptr,unsigned offset) noexcept {
    T value;std::memcpy(&value,ptr+offset,sizeof(value));return value;
}
// Face controller indices differ between 53284:2352 and 54101:1806.
// Each native parent owns precisely one eye controller, at the next index.
// Bandit 84 is the cloth mask. Porter 62/63 belong to the face covering.
struct Pair { unsigned porter,bandit;DWORD skin,eyes; };
constexpr Pair pairs[]={
    {64,82,0x58278006,0x3b68948c},{66,85,0x0639ad23,0x6f4ef177},
    {68,87,0x74522e20,0x1d257274},{70,89,0x20984acb,0x49ef169f},
    {72,91,0x52f3c9c8,0x3b84959c},{74,93,0x41a33a3c,0x28d46668}
};
constexpr unsigned stride=0x30;
bool showing(const BYTE* part) {return part[0x2c]==1 && part[0x2d]==1;}
bool hidden(const BYTE* part) {return !part[0x2c] && !part[0x2d];}
}
// Work on the owning model update thread. Return 1 on agreement, 2..8 for
// diagnostic stages. Mask validation and rollback use 9 and 10. No model pointer or view instance survives the call.
unsigned selectFace(BYTE* table,const DWORD* keys,bool bandit,int count,unsigned target,bool split) {
    const unsigned shift=count==suitCount(bandit)?9u:0u;
    const unsigned base=(bandit?81u:61u)+shift;
    if (count!=int(base)+(bandit?14:15)+(shift?10:0) || target>=std::size(pairs) || keys[base]!=0x29c63061) return 2;
    auto root=table+base*stride;
    auto owner=read<BYTE*>(root,8);
    auto parent=read<BYTE*>(root,0x10);
    if (!owner || !showing(root) || (parent &&
        (parent!=table+(bandit?35:40)*stride || read<BYTE*>(parent,0x10) || !showing(parent)))) return 3;
    auto model=read<BYTE*>(owner,0xc8);
    if (!model || read<BYTE*>(model,0x48)!=owner || !read<BYTE*>(model,0x60)) return 4;
    const int meshes=read<int>(model,0x58);
    if (meshes<12 || meshes>1024) return 4;
    bool used[1024]{};
    for (unsigned i=base+(bandit?3u:1u);i<=base+(bandit?3u:2u);++i) {
        auto mask=table+i*stride;
        if (read<BYTE*>(mask,8)!=owner) continue;
        const auto mesh=read<int>(mask,0x28);
        if (mesh>=0 && mesh<meshes) used[mesh]=true;
    }
    BYTE* skin[6]{};
    bool aligned=true;
    for (unsigned i=0;i<std::size(pairs);++i) {
        const auto& p=pairs[i];
        const unsigned index=(bandit?p.bandit:p.porter)+shift;
        auto part=skin[i]=table+index*stride;
        for (unsigned j=0;j<2;++j) {
            auto ctl=part+j*stride;
            auto node=read<BYTE*>(ctl,0);
            auto mesh=read<int>(ctl,0x28);
            const auto key=j?p.eyes:p.skin;
            if (!node || keys[index+j]!=key || read<DWORD>(node,0xd0)!=key ||
                read<BYTE*>(ctl,8)!=owner || mesh<0 || mesh>=meshes || used[mesh]) return 5;
            used[mesh]=true;
            if (read<BYTE*>(ctl,0x10)!=(j?part:root) || read<int>(ctl,0x18)!=(j?0:1) ||
                ctl[0x2c]>1 || ctl[0x2d]>1) return 6;
            aligned&=i==target?showing(ctl):hidden(ctl);
        }
        auto children=read<BYTE* const*>(part,0x20);
        if (!children || children[0]!=part+stride) return 6;
    }
    // 53284:2352 slots 1 and 2. Only change the two validated leaves.
    // Validate before any write. A failed swap must keep the old cover.
    auto& api=state.native;
    if (!bandit && (split || (keys[base+1]==0x1a232368 && !hidden(root+stride)))) {
        constexpr DWORD names[]={0x1a232368,0x7801aa51};
        auto alt=root+stride;
        auto original=alt+stride;
        if (read<int>(alt,0x28)==read<int>(original,0x28)) return 9;
        for (int j=0;j<2;++j) {
            auto part=alt+j*stride;
            const auto node=read<BYTE*>(part,0);
            const int mesh=read<int>(part,0x28);
            if (keys[base+1+j]!=names[j] || !node || read<DWORD>(node,0xd0)!=names[j] ||
                read<BYTE*>(part,8)!=owner || read<BYTE*>(part,0x10)!=root ||
                read<int>(part,0x18)!=0 || mesh<0 || mesh>=meshes ||
                part[0x2c]>1 || part[0x2d]>1) return 9;
        }
        auto wanted=split?alt:original;
        auto previous=split?original:alt;
        if (!showing(wanted) || !hidden(previous)) {
            api.begin(model,1);
            if (!showing(wanted)) api.part(wanted,1);
            if (showing(wanted) && !hidden(previous)) api.part(previous,0);
            if (!showing(wanted) || !hidden(previous)) {
                if (!showing(previous)) api.part(previous,1);
                if (showing(previous) && !hidden(wanted)) api.part(wanted,0);
                api.end(model);
                return 10;
            }
            api.end(model);
            state.changed.fetch_or(splitEyes,std::memory_order_relaxed);
        }
    }
    if (aligned) return 1;
    auto next=skin[target];
    const bool hadSkin=next[0x2c]!=0,hadEyes=next[stride+0x2c]!=0;
    api.begin(model,1);
    // Enable the replacement first. Both parts must be effective before
    // removing any existing face. Never change the root here.
    if (!showing(next)) api.part(next,1);
    if (showing(next) && !showing(next+stride)) api.part(next+stride,1);
    if (!showing(next) || !showing(next+stride)) {
        if (!hadEyes && !hidden(next+stride)) api.part(next+stride,0);
        if (!hadSkin && !hidden(next)) api.part(next,0);
        api.end(model);
        return 7;
    }
    for (auto old:skin) if (old!=next) {
        if (!hidden(old+stride)) api.part(old+stride,0);
        if (!hidden(old)) api.part(old,0);
    }
    api.end(model);
    for (auto p:skin) if (p==next?(!showing(p)||!showing(p+stride)):(!hidden(p)||!hidden(p+stride))) return 8;
    state.changed.fetch_or(faceMask,std::memory_order_relaxed);
    return 1;
}
}
