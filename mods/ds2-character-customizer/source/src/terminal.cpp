#include "editor.h"
#include "language.h"
#include <cstring>

namespace wardrobe {
namespace {
template<class T> T field(const void* ptr,unsigned offset) noexcept {
    T value;
    std::memcpy(&value,static_cast<const BYTE*>(ptr)+offset,sizeof(value));
    return value;
}
constexpr DWORD itemKey=0x1c852373,titleKey=0x5b7420e9,descriptionKey=0x7c250562;
constexpr BYTE costume=0x24;
constexpr unsigned firstCreate=0x21,createSize=6;
struct Snapshot { Bits key{};int count{}; };
// Status 1..4 suppress a row. Preserve locked rows in the count but never
// offer the editor if Customize Look or its parent is unavailable.
Snapshot capture(const BYTE* source) {
    Snapshot s;
    if (!source || !state.enabled.load() || !state.combined || !state.view.enabled ||
        source[0x20+costume] || source[0x20+0x16]) return s;
    const auto primary=field<int>(source,0x7c);
    if (primary<0 || primary>=40 ||
        state.native.focus(const_cast<BYTE*>(source),primary,0,0x21)!=0x16) return s;
    s.key=Bits(primary+1)<<48;
    for (unsigned i=0;i<createSize;++i) {
        const auto code=source[0x20+firstCreate+i];
        s.key|=Bits(code)<<(i*8);
        if (code==0 || code>=5) ++s.count;
    }
    return s;
}
// The native tree allocates its strings and keeps references as needed.
// Only the private item receives new text. No localized resource is changed.
bool label(BYTE* tree,BYTE* node,const char* text) {
    auto& api=state.terminal;
    const char* value{};
    api.makeString(&value,text);
    if (value) {
        api.setString(tree,node,&value);
        api.dropString(&value);
        return true;
    }
    return false;
}
}
bool OutfitExit::covering(ULONGLONG now) noexcept {
    auto deadline=fadeUntil.load();
    if (!deadline) return false;
    if (now>=deadline) {
        fadeUntil.compare_exchange_strong(deadline,0);
        return false;
    }
    // Do not hold the camera, block input, hide a dialog, or cover the next
    // game screen if the outfit page has already stopped updating.
    return state.enabled && enabled &&
        state.view.recent(now,70)==View::costume;
}
bool OutfitExit::request(unsigned owner,ULONGLONG now) noexcept {
    if (!enabled || !cancel || !owner || owner!=visit.load() || !state.enabled.load() ||
        state.view.recent(now,500)!=View::costume) return false;
    Bits empty=0;
    return pending.compare_exchange_strong(empty,(Bits(DWORD(now))<<32)|owner);
}
void OutfitExit::tick(BYTE* menu,ULONGLONG now) noexcept {
    auto job=pending.load();
    if (!job) return;
    // A previous UI event must not close a subsequent game menu, including
    // another copy of the outfit page. Allow time for a committed suit switch.
    auto finish=[&](unsigned code) {
        if (!pending.compare_exchange_strong(job,0)) return false;
        fadeUntil=code==1?now+550:0;
        result.store(code);
        return true;
    };
    auto& v=state.view;
    const DWORD age=DWORD(now)-DWORD(job>>32);
    if (!enabled || !rootSlot || !cancel || !state.enabled.load() || !v.enabled ||
        !menu || field<uintptr_t>(menu,0)!=v.menuClass[1] || !field<BYTE*>(menu,0xb0) ||
        DWORD(job)!=visit.load() || age>1200 || v.draft || v.intent) {
        finish(2);return;
    }
    // This is the same registry chain used by the game's cancel handler.
    const auto slot=field<BYTE*>(rootSlot,0);
    const auto ui=slot?field<BYTE*>(slot,0):nullptr;
    const auto manager=ui?field<BYTE*>(ui,0x19b8):nullptr;
    if (!manager || manager[0x66]!=0x2e) {finish(3);return;}
    const int depth=field<int>(manager,0x50);
    if (depth<1 || depth>16 || manager[0x30+2*(depth-1)]!=0x2e ||
        manager[0x136] || manager[0x122] || manager[0x123] ||
        field<int>(manager,0x7c)!=0 || field<int>(manager,0x88)!=0) {
        finish(4);return;
    }
    if (state.ticket || v.claim || v.alternate) return;
    if (finish(1)) cancel(menu);
}
bool Terminal::matches(const void* data,int index) const {
    if (!enabled || !data || index<1 || index>6 || identity.load()!=reinterpret_cast<uintptr_t>(data)) return false;
    const auto snap=capture(static_cast<const BYTE*>(data));
    return snap.key && snap.count==index && stamp.load()==snap.key &&
           identity.load()==reinterpret_cast<uintptr_t>(data);
}
BYTE finishList(BYTE* tree,BYTE* parent,DWORD* key,int count) {
    auto& api=state.terminal;
    api.identity.store(0);
    if (api.enabled && tree && parent && key && *key==itemKey && count>=1 && count<=6) {
        // This call belongs only to the secondary list in 1415061b0.
        auto owner=tree-0x20;
        auto src=field<BYTE*>(owner,0xd8);
        if (src) api.observed.store((unsigned(count)<<16)|(unsigned(src[0x36])<<8)|src[0x44]);
        const auto snap=capture(src);
        if (snap.key && snap.count==count && field<BYTE*>(owner,0xb8)) {
            auto row=api.child(tree,parent,key,count);
            if (row) {
                // Supply the stock row builder with a real, enabled costume
                // descriptor. Its icon and input affordances remain native.
                const char* empty=api.empty;
                api.fill(owner,row,costume,&empty,1);
                auto title=titleKey,desc=descriptionKey;
                auto a=api.child(tree,row,&title,0);
                auto b=api.child(tree,row,&desc,0);
                if (a && b && a!=b && label(tree,a,language::title()) &&
                    label(tree,b,language::subtitle())) {
                    api.stamp.store(snap.key);
                    api.identity.store(reinterpret_cast<uintptr_t>(src));
                    api.rows.store(count+1);
                    ++api.built;
                    return api.trim(tree,parent,key,count+1);
                }
            }
        }
    }
    api.rows.store(0);
    return api.trim(tree,parent,key,count);
}
}
