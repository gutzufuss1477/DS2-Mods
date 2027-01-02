#pragma once
#include <cstdint>

// Independent fields in the player's appearance word. No arm/leg cargo,
// face, hood or Sam equipment bits are reused for soldier choices.
namespace wardrobe::infantry {
using Word=std::uint64_t;
constexpr Word head=3ull<<32, jacket=7ull<<34, trousers=3ull<<37,
    vest=3ull<<39, back=3ull<<20, scarf=1ull<<22, patches=1ull<<23;
constexpr Word allowed=head|jacket|trousers|vest|back|scarf|patches;
constexpr unsigned get(Word b,Word mask) {return unsigned((b&mask)/(mask&(~mask+1)));}
constexpr Word value(unsigned n,Word mask) {return n*(mask&(~mask+1));}
constexpr bool hasPatches(Word b) {return get(b,jacket)==1 || get(b,jacket)==4;}
constexpr bool valid(Word b) {
    return !(b&~allowed) && get(b,head)<3 && get(b,jacket)<6 && get(b,back)<3 &&
        (!(b&patches) || hasPatches(b));
}
// Stock 41976 plus the twelve game combinations in catalog order. The
// scarf always follows the cut of the jacket, even for a custom outfit.
constexpr Word set(unsigned h,unsigned j,unsigned p,unsigned v,unsigned kit) {
    const Word b=value(h,head)|value(j,jacket)|value(p,trousers)|value(v,vest)|value(kit,back);
    return b|scarf|(hasPatches(b)?patches:0);
}
constexpr Word variants[]={
    set(0,0,0,1,1)&~scarf,
    set(1,2,2,1,1),set(0,1,1,2,1),set(1,2,2,2,2),set(0,0,3,1,1),
    set(0,3,3,2,1),set(1,2,2,3,2),set(0,4,0,1,1),set(0,4,0,2,1),
    set(2,5,0,1,1),set(1,2,2,1,2),set(0,1,1,1,1),set(0,3,3,1,1)
};
constexpr unsigned variant(Word b) {
    for (unsigned i=0;i<13;++i) if (variants[i]==(b&allowed)) return i;
    return 13;
}
constexpr Word basic(Word b) {return b&~(vest|back|scarf|patches);}
constexpr Word change(Word b,Word mask,int delta) {
    // The old value 0 exposed the ribs. Preserve old saves and route both
    // 0 and 1 to the stock compact harness. Always offer two distinct choices.
    if (mask==back) return (b&~back)|value(get(b,back)==2?1:2,back);
    if (!mask) {
        const auto i=variant(b);
        const unsigned next=i==13?(delta<0?12:0):(i+(delta<0?12:1))%13;
        return (b&~allowed)|variants[next];
    }
    const unsigned n=mask==jacket?6:mask==trousers || mask==vest?4:
        mask==scarf || mask==patches?2:3;
    b=(b&~mask)|value((get(b,mask)+(delta<0?n-1:1))%n,mask);
    return hasPatches(b)?b:b&~patches;
}
constexpr bool visible(unsigned i,Word b) {
    constexpr unsigned heads[]={0,37,39},coats[]={24,16,20,21,22,35},pants[]={18,23,28,29},
        inserts[]={99,17,19,36},scarves[]={34,30,31,32,33,40},packs[]={42,42,41};
    if (!valid(b&allowed) || i>=43) return false;
    return i==1 || i==2 || i==heads[get(b,head)] || i==coats[get(b,jacket)] ||
        i==pants[get(b,trousers)] || i==inserts[get(b,vest)] ||
        ((b&scarf) && i==scarves[get(b,jacket)]) || (i==38 && (b&patches)) || i==packs[get(b,back)];
}
constexpr unsigned unitKey=0x1ca7eac4;
constexpr unsigned keys[]={
    0x3ea07920,0x21d6e665,0x334cebce,0x6555f7cc,0x5fb4a74e,0x1b39648a,0x2da4463a,
    0x66af3fb3,0x530ad47e,0x5200232f,0x6a114c83,0x5ebe501f,0x5842da7b,0x241fd467,
    0x178717ba,0x64ff16f9,0x412768cd,0x42328808,0x1a6a555d,0x30590b0b,0x52779b39,
    0x201c183a,0x74d67cd1,0x6801d65e,0x06bdffd2,0x6f24a2c4,0x5f4b5506,0x6ca31401,
    0x7b5125aa,0x093aa6a9,0x2121d63b,0x327125cf,0x401aa6cc,0x14d0c227,0x66bb4124,
    0x15ed0c26,0x2309f8ff,0x6da783d1,0x739d6e79,0x1cc1953d,0x75ebb2d0,0x0790de5e,
    0x75fb5d5d,0x0fe66545,0x353a946a,0x506236fc,0x6acecbdf,0x4b51236d,0x77bf415e,
    0x27596d87,0x1a7a61e0,0x3cc45148,0x6ebda870,0x2b855e97,0x1a143749,0x57d3a347,
    0x4f151dc6,0x0c496803,0x605363ae,0x14e3a140,0x6f02f3f9,0x7b7e6305,0x11783c3e,
    0x3b9973b8,0x4225024c,0x32baf632,0x68d93105,0x4ecb5641,0x72ed2e09,0x03ee7604,
    0x6d95b8dd,0x5962629c,0x7b853be6,0x29c63061,0x58278006,0x3b68948c,0x7f0732fb
};
constexpr int count=77;
static_assert(sizeof(keys)/sizeof(keys[0])==count);
}
