#include "editor.h"
#include <cstring>
namespace wardrobe {
State state;
// The final equipment visibility call is conditional on the attachment
// parent. Absence alone is ambiguous until other slots were actually visited.
// 0 unknown, 1 present, 2 missing once, 3 missing twice, per device.
void WearCycle::begin(unsigned binding) noexcept {
    const auto seen=pending.exchange(0);
    if (serial.exchange(binding)!=binding) {stable=0;return;}
    if (!(seen&4)) return; // no independent evidence of a full pass
    unsigned previous=stable.load(),next=0;
    for (unsigned i=0;i<2;++i) {
        const auto old=(previous>>(i*2))&3u;
        const auto status=(seen&(1u<<i))?1u:(old>=2?3u:2u);
        next|=status<<(i*2);
    }
    stable.store(next);
}
void WearCycle::sample(unsigned slot,BYTE show) noexcept {
    if (slot>1) {
        if (!(pending.load()&4)) pending.fetch_or(4);
    } else if (show) pending.fetch_or(1u<<slot);
}
Bits WearCycle::apply(Bits look,unsigned binding) const noexcept {
    if (!enabled || serial.load()!=binding) return look;
    const auto flags=stable.load();
    if ((flags&3)==3) look&=~(rack|extended);
    if (((flags>>2)&3)==3) look|=scanner;
    return look;
}
namespace {
template<class T> T at(const BYTE* addr,size_t offset) noexcept {
    T val;
    std::memcpy(&val,addr+offset,sizeof val);
    return val;
}
struct Body {BYTE* owner; BYTE* art; const DWORD* names; bool vest;bool bandit;bool fragile=false;
    Figure figure() const {return fragile?Figure::fragile:bandit?Figure::bandit:Figure::porter;}};
// The two custom boot names are unique to our private 39986:3. Never cache
// game pointers across updates, between the field and the menu, or on the UI thread.
Body identify(const BYTE* component) {
    if (!component || !state.enabled.load(std::memory_order_acquire)) return {};
    auto owner=at<BYTE*>(component,0x48);
    auto art=owner?at<BYTE*>(owner,0xd8):nullptr;
    auto resource=art?at<BYTE*>(art,0x30):nullptr;
    if (!resource) return {};
    const auto count=at<int>(resource,0x88);
    if (state.combined && count==77) {
        const auto k=at<const DWORD*>(resource,0x90);
        if (!k || k[0]!=0x6d95b8dd || k[3]!=0x67d79dff || k[7]!=0x7b853be6 ||
            k[10]!=0x2270e1a8 || k[32]!=0x6637cc || k[60]!=0x5962629c || k[61]!=0x7436294f) return {};
        return {owner,art,k,false,false,true};
    }
    const bool bandit=state.combined?count==95:state.figure==Figure::bandit;
    if ((!state.combined && state.figure==Figure::sam) || count!=(bandit?95:76)) return {};
    auto keys=at<const DWORD*>(resource,0x90);
    if (bandit) {
        // Private collar + both stock body markers. Excludes the unmodified enemy.
        if (!keys || keys[0]!=0x6d95b8dd || keys[35]!=0x7b853be6 || keys[52]!=0x28674334 ||
            keys[53]!=0x7b4e9f2f || keys[80]!=0x26ceabe0) return {};
        return {owner,art,keys,false,true};
    }
    if (!keys || keys[0]!=0x6646223d || keys[1]!=0x636429bd || keys[2]!=0x6d95b8dd ||
        keys[5]!=0x72ed2e09 || keys[6]!=0x4ecb5641) return {};
    bool vest=keys[9]==0x396b9dd1;
    if (!vest && (keys[9]!=0x2e17b874 || keys[12]!=0x396b9dd1)) return {};
    return {owner,art,keys,vest,false};
}
struct Part {unsigned slot; Bits flag; DWORD hoodKey,vestKey;};
constexpr Part parts[]={
    {7,vestRig,0x0fe66545,0x0fe66545},
    {13,vestLarge,0x4b51236d,0x4b51236d},{14,vestRight,0x77bf415e,0x77bf415e},
    {15,vestLeft,0x27596d87,0x27596d87},{16,vestSmall,0x1a7a61e0,0x1a7a61e0},
    {37,porterHat,0x11783c3e,0x4225024c},{38,headset,0x3b9973b8,0x32baf632},
    {1,hood,0x636429bd,0x636429bd},
    {4,bagL,0x17b20ff4,0x17b20ff4},
    {9,bagL,0x2e17b874,0}, // Slot 9 contains a boot in Vest. Never toggle it.
    {10,bagR,0x506236fc,0x3d474b80},
    {57,bagR,0x4225024c,0x45954ff1},
    {17,hips,0x5fd067d7,0x3cc45148},
    {18,hips,0x5f220c54,0x6ebda870},
    {58,hips,0x37feccf2,0x68d93105},
    {19,shoulder,0x1e3869a3,0x1e3869a3},
    {20,arms,0x0c6ac6cd,0x0c6ac6cd},
    {21,clips,0x0ea2322f,0x0ea2322f},
    {60,scanner,0x234481d5,0x234481d5},
    {26,rack,0x3d20b822,0x3d20b822},
    {27,extended,0x1a143749,0x4f151dc6},
    {28,rack,0x303f1a91,0x303f1a91}
};
// Root 3 (53284:1899) carries the torso and both upper sleeves. Never
// pass any required body part to the model visibility setter.
static_assert([] {
    for (const auto& p:parts)
        if (p.slot==0 || p.slot==2 || p.slot==3 || p.slot==12 || p.slot==39 ||
            (p.slot==9 && p.vestKey)) return false;
    return true;
}());
// 3106:6 pairs each torso with a hand collar. 2542:187 also suppresses
// the default collar alone. Keep slot 10 (boots and harness), hair and face intact.
constexpr Part fragileParts[]={
    {0,story::relaxed,0x6d95b8dd,0},{2,story::relaxed,0x7ae92fa8,0},
    {8,story::relaxed,0x0cb2d927,0},{9,story::relaxed,0x025fdbb7,0},
    {1,story::bareHands,0x37d113d0,0},{13,story::bareHands,0x1ab6690a,0},
    {6,story::bareHands,0x46135d90,0},{32,story::bareHands,0x006637cc,0},
    {11,story::strap,0x28a39102,0},{14,story::altSkin,0x6cc6df42,0}
};
bool storyVisible(const Part& p,Bits look) {
    if ((p.slot==2 || p.slot==8) && (look&story::hideCollar)) return false;
    if (p.slot==6) return (look&story::bareHands) && !(look&story::altSkin);
    if (p.slot==13 || p.slot==32) return (look&story::bracelet) && bool(look&story::bareHands)==(p.slot==32);
    const bool primary=p.slot==0 || p.slot==2 || p.slot==1;
    return bool(look&p.flag)!=primary;
}
constexpr Part banditParts[]={
    {59,armor::respirator,0x1df08be3,0},
    {49,armor::respirator,0x5164645d,0},{54,armor::respirator,0x5ffc247f,0},
    {13,armor::rearBag,0x0fe66545,0},{64,armor::rearBag,0x0c496803,0},
    {80,armor::harness,0x26ceabe0,0},{58,armor::harness,0x4f151dc6,0},
    {18,armor::wrist,0x77bf415e,0},{65,armor::wrist,0x605363ae,0},
    {14,armor::beltLeft,0x353a946a,0},{15,armor::beltRight,0x506236fc,0},
    {69,armor::beltRight,0x11783c3e,0},{70,armor::beltLeft,0x3b9973b8,0},
    {17,scanner,0x4b51236d,0},
    {25,armor::hipPlates,0x27596d87,0},{33,armor::hipPlates,0x1a7a61e0,0},
    {42,armor::hipPlates,0x6ebda870,0},{48,armor::hipPlates,0x2b855e97,0},
    {56,armor::hoodSet,0x1a143749,0},{71,armor::rightExtra,0x4225024c,0},
    {76,armor::leftGrenades,0x3cc45148,0},{77,armor::front,0x7717712d,0},
    {36,armor::armBelts,0x5962629c,0},
    {28,armor::armBelts,0x336b84e4,0},{52,armor::collar,0x28674334,0},
    {62,armor::rightBag,0x0b1a033c,0},{63,armor::leftBag,0x7971803f,0},
    {27,armor::helmet,0x3ea07920,0},{78,armor::helmet,0x054f687b,0},{79,armor::helmet,0x3edeb9fb,0},
    {19,armor::chestPlate,0x42328808,0},{41,armor::chestPlate,0x36047ed2,0},
    {20,armor::chestPlate,0x4239f8f8,0},{21,armor::pauldrons,0x2309f8ff,0},
    {23,armor::pauldrons,0x30590b0b,0},{26,armor::chestPlate,0x181bf352,0},
    {43,armor::pauldrons,0x573f0e25,0},{46,armor::pauldrons,0x446ffdd1,0},
    {22,armor::thighPlates,0x05a81f17,0},{24,armor::thighPlates,0x51627bfc,0},
    {45,armor::thighPlates,0x719ee9cd,0},{47,armor::thighPlates,0x25548d26,0},
    {32,armor::groin,0x16f8ece3,0},{44,armor::groin,0x62ce1a39,0},
    {29,rack,0x3d20b822,0},{30,rack,0x303f1a91,0},{31,extended,0x6fdc789d,0}
};
static_assert([] {
    for (const auto& p:banditParts)
        if (p.slot==0 || p.slot==50 || p.slot==51 || p.slot==53 || (p.slot==59 && p.flag!=armor::respirator) || p.slot>=81) return false;
    return true;
}());
static_assert(std::size(banditParts)>=std::size(parts));
Bits controls(const Part& p,bool bandit) {
    if (bandit && p.slot>=41 && p.slot<=48) return p.flag|armor::noTape;
    if (!bandit && p.slot==58) return hips|vestRig;
    return p.flag;
}
bool desired(const Part& p,Bits look,bool bandit) {
    // Unlike the outfit flags, scanner is a hide bit. Porter 60 and Bandit 17 are the
    // independent left shoulder mounts next to HLP_Odradek, not the front clip.
    if (p.flag==scanner) return !(look&scanner);
    if (bandit) {
        // The long spanning faces in 36 are disabled in every stock variant.
        if (p.slot==36) return false;
        if (p.slot>=41 && p.slot<=48 && (look&armor::noTape)) return false;
    } else if (p.slot==58) return (look&(hips|vestRig))!=0;
    // 27 and 28 are two poses of the same metal support.
    return (look&p.flag) && !(p.slot==(bandit?30u:28u) && (look&extended));
}
void mark(std::atomic<Bits>& bits,Bits b) {
    if ((bits.load(std::memory_order_relaxed)&b)!=b) bits.fetch_or(b,std::memory_order_relaxed);
}
BYTE filter(BYTE* manager,unsigned id,BYTE visible,bool fieldEntity=false) {
    if (id>19 || !(gear&bit(id))) return visible;
    const auto body=identify(manager);
    if (!body.art) return visible;
    if (fieldEntity && !body.fragile && state.worn[body.bandit].enabled &&
        (!state.sceneClass || at<uintptr_t>(body.owner,0)!=state.sceneClass))
        state.worn[body.bandit].sample(id,visible);
    const bool blocked=(state.appearance(body.figure())&bit(id))!=0;
    state.signal[id].store(!visible?1:blocked?3:2,std::memory_order_relaxed);
    if (!visible) return visible;
    mark(state.seen,bit(id));
    if (!blocked) return visible;
    mark(state.blocked,bit(id));
    return 0;
}
const Part* modelPart(bool bandit,unsigned slot) {
    const Part* rows=bandit?banditParts:parts;
    const auto count=bandit?std::size(banditParts):std::size(parts);
    for (size_t i=0;i<count;++i) if (rows[i].slot==slot) return &rows[i];
    return nullptr;
}
}
namespace {
void pulseView(BYTE* menu,View mode) noexcept {
    auto& v=state.view;
    const unsigned i=static_cast<unsigned>(mode)-1;
    if (!menu || !v.enabled || !state.enabled.load() ||
        at<uintptr_t>(menu,0)!=v.menuClass[i]) return;
    v.frames[i].fetch_add(1,std::memory_order_relaxed);
    v.pulse.store((GetTickCount64()<<2)|static_cast<unsigned>(mode));
}
Bits sceneLook(const BYTE* manager) noexcept {
    auto& v=state.view;
    if (!manager || !v.filtering() || at<uintptr_t>(manager,0)!=v.equipmentClass) return 0;
    const auto body=identify(manager);
    if (!body.art || at<uintptr_t>(body.owner,0)!=state.sceneClass) return 0;
    return v.current(body.figure());
}
}
Figure GameView::shown() const noexcept {
    const auto alt=alternate.load();
    return alt?static_cast<Figure>(alt-1):state.bound.load();
}
Bits GameView::current(Figure body) const noexcept {
    // Keep the previous outfit while the new model streams. Never apply the
    // new flags to the previous NPC or momentarily expose the full inventory.
    auto value=draft.load();
    if (intent.load() && !matchesBody(value,body)) value=held.load();
    if (!matchesBody(value,body) || !state.combined ||
        !state.enabled.load() || shown()!=body ||
        state.lastType[0].load()!=0 || state.lastType[1].load()!=0 || state.rejected.load() ||
        state.waiting.load() || state.ticket.load()) return 0;
    const auto source=static_cast<View>(value>>60);
    return source!=View::none && recent(GetTickCount64(),1200)==source?value:0;
}
void onCargoTick(BYTE* menu,float delta) {
    if (state.terminal.back.pending || state.terminal.back.fadeUntil) state.terminal.back.invalidate();
    pulseView(menu,View::cargo);
    state.view.step[0](menu,delta);
}
void onCostumeTick(BYTE* menu,float delta) {
    pulseView(menu,View::costume);
    state.view.step[1](menu,delta);
    if (state.terminal.back.pending) state.terminal.back.tick(menu,GetTickCount64());
}
// Only the menu's regular 19-slot visibility loop and its show-cargo pass.
// Reuse each original reason. A normal tick re-evaluates it on editor exit.
// Never toggle the inventory itself or force a native hidden object on.
void onSceneEquipment(void* item,BYTE show,const DWORD* tag,uintptr_t packed) {
    const unsigned i=unsigned(packed&255);
    if (show && item && tag && *tag==0x19b2eb39 && i<19) {
        const Bits view=sceneLook(reinterpret_cast<const BYTE*>(packed>>8));
        if (view) {
            state.view.matches.fetch_add(1,std::memory_order_relaxed);
            if (!(gear&bit(i)) || (view&bit(i))) {
                state.view.parts.fetch_or(1u<<i,std::memory_order_relaxed);
                show=0;
            }
        } else if (!state.view.filtering()) {
            state.view.normalGear.fetch_or(1u<<i,std::memory_order_relaxed);
        }
    }
    state.native.entity(item,show,tag);
}
void onSceneCargo(const BYTE* item,BYTE show,DWORD tag,BYTE* manager) {
    if (show && item && tag==0x2fdde102 && sceneLook(manager)) {
        state.view.packages.fetch_add(1,std::memory_order_relaxed);
        show=0;
    } else if (item && show && tag==0x2fdde102 && !state.view.filtering())
        state.view.normalCargo.fetch_add(1,std::memory_order_relaxed);
    state.view.children(item,show,tag);
}

bool fixedModelPart(bool bandit,unsigned slot) {
    return !(bandit && slot==84) && !modelPart(bandit,slot);
}
bool modelVisible(bool bandit,unsigned slot,Bits look) {
    if (bandit && slot==84) return !(look&armor::respirator);
    const Part* part=modelPart(bandit,slot);
    return !part || desired(*part,look,bandit);
}
namespace {
// The player transfers 31126:186 from the backpack to the belt on a real drop.
// Do not modify the parent, physics, crystal count or *any* equipment slot.
// Only touch the three independent parts of 48092:1 on the live field actor.
void updateCylinder(BYTE* manager,const Body& body) {
    auto& view=state.cylinder;
    const auto previous=view.hidden.load(std::memory_order_relaxed);
    if (!manager || !view.lookup || (!body.art && !previous)) return;
    auto ref=at<BYTE*>(manager,0x58);
    if (!ref) return;
    const BYTE dropped=at<BYTE>(manager,0xc2b);
    if (dropped>1 || (!dropped && !previous)) return;
    auto player=at<BYTE*>(manager,0x48);
    if (!player || player!=at<BYTE*>(manager,0xb78) ||
        (state.sceneClass && at<uintptr_t>(player,0)==state.sceneClass)) return;
    const bool hide=dropped && body.art && body.owner==player;
    auto backpack=view.lookup(ref+0x80,view.type);
    if (!backpack || at<BYTE*>(backpack,0x48)!=ref-0x20 ||
        at<BYTE>(backpack,0x214)!=1-dropped) {view.report=1;return;}
    auto item=at<BYTE*>(backpack,0x2b8);
    if (!item || at<BYTE*>(item,0x80)!=(dropped?player:ref-0x20)) {view.report=2;return;}
    auto art=at<BYTE*>(item,0xd8);
    auto model=at<BYTE*>(item,0xc8);
    auto resource=art?at<BYTE*>(art,0x30):nullptr;
    auto table=art?at<BYTE*>(art,0x58):nullptr;
    if (!resource || !table || !model || at<BYTE*>(model,0x48)!=item ||
        at<int>(model,0x58)!=3 || !at<BYTE*>(model,0x60) ||
        at<int>(resource,0x88)!=3 || at<int>(art,0x50)!=3) {view.report=3;return;}
    const auto names=at<const DWORD*>(resource,0x90);
    constexpr DWORD keys[]{0x6f9932b4,0x2c0e9d2b,0x0d5d4878};
    unsigned active=0,meshes=0;
    for (unsigned i=0;i<3;++i) {
        auto ctl=table+i*0x30;
        const auto node=at<const BYTE*>(ctl,0);
        const auto index=at<unsigned>(ctl,0x28);
        if (!names || names[i]!=keys[i] || !node || at<DWORD>(node,0xd0)!=keys[i] ||
            at<BYTE*>(ctl,8)!=item || at<BYTE*>(ctl,0x10) || at<int>(ctl,0x18) ||
            index>=3 || (meshes&(1u<<index)) || ctl[0x2c]>1) {view.report=4;return;}
        meshes|=1u<<index;
        active|=unsigned(ctl[0x2c])<<i;
    }
    // Read the live graph again on pickup. Never copy a mask to a new object.
    const Bits token=reinterpret_cast<uintptr_t>(table)<<3;
    const unsigned owned=(previous&~Bits(7))==token?unsigned(previous&7):0;
    const unsigned change=hide?active:(owned&~active);
    if (change) {
        state.native.begin(model,1);
        for (unsigned i=0;i<3;++i) if (change&(1u<<i))
            state.native.part(table+i*0x30,static_cast<BYTE>(!hide));
        state.native.end(model);
    }
    unsigned now=0;
    for (unsigned i=0;i<3;++i) now|=unsigned(table[i*0x30+0x2c])<<i;
    const unsigned pending=(owned|change)&~now;
    const Bits next=pending?(token|pending):0;
    if (next!=previous) view.hidden.store(next,std::memory_order_relaxed);
    const unsigned status=(hide?now:pending)?5:hide?6:7;
    if (view.report.load(std::memory_order_relaxed)!=status) view.report.store(status,std::memory_order_relaxed);
}
}
void onEntity(void* entity,BYTE visible,const DWORD* reason,uintptr_t packed) {
    const auto key=static_cast<unsigned>(packed&255);
    auto manager=reinterpret_cast<BYTE*>(packed>>8);
    // The game removes the attachment request on drop, but keeps the final
    // equipment request on the ground entity. Never hide a pack on the latter.
    if (reason && *reason==0x2cd5c102) {
        if (key==0 && manager && !at<BYTE>(manager,0xc2b))
            visible=filter(manager,0,visible);
    } else if (key<19) {
        const auto filtered=filter(manager,key,visible,true);
        if (key!=0) visible=filtered; // Slot 0 is only a wear sample here.
    }
    state.native.entity(entity,visible,reason);
}
void onSlot(const BYTE* slot,BYTE visible,DWORD reason,BYTE* manager) {
    const auto body=slot && *slot>=4 && *slot<=7 && reason==0x07ed221b?identify(manager):Body{};
    if (slot && *slot==4 && reason==0x07ed221b) updateCylinder(manager,body);
    if (body.art) {
        if (*slot==4 && !body.fragile && state.worn[body.bandit].enabled &&
            (!state.sceneClass || at<uintptr_t>(body.owner,0)!=state.sceneClass))
            state.worn[body.bandit].begin(state.selections.load());
        const auto show=state.appearance(body.figure())&(*slot<6?arms:legs);
        state.cargoSignals[*slot-4].store(!visible?1:show?2:3,std::memory_order_relaxed);
        if (!show) visible=0;
    } else if (slot && (*slot==15 || *slot==17)) visible=filter(manager,*slot==15?6u:19u,visible);
    state.native.slot(slot,visible,reason);
}
namespace {
BYTE* const* suitUnits(const BYTE* variant) noexcept {
    if (!variant) return nullptr;
    const auto valid=[&](const BYTE* unit,DWORD key,int size) {
        if (!unit || at<DWORD>(unit,0x20)!=key) return false;
        auto art=at<const BYTE*>(unit,0x28);
        return art && at<int>(art,0x88)==size;
    };
    // The same four references used by the independent archive round trip.
    auto units=at<int>(variant,0x28)==4?at<BYTE* const*>(variant,0x30):nullptr;
    if (!units || !valid(units[0],0x397d961c,164) ||
        !valid(units[1],0x1b7204ff,95) || !valid(units[2],0x346d2555,76) ||
        !valid(units[3],0x05e326cb,77)) return nullptr;
    return units;
}
bool settled() noexcept {
    return state.enabled.load() && state.combined && state.terminalSwitch &&
        state.selections.load()!=0 && !state.rejected.load() && !state.waiting.load() &&
        state.lastType[0].load()==0 && state.lastType[1].load()==0;
}
// Called only on the game's locked equal-type branch. The old resource must
// be the private Suit. Ref handles can survive release with their flags clear.
unsigned checkStream(const BYTE* stream) noexcept {
    if (!stream || at<int>(stream,0x68)!=0 || stream[0x6c] || stream[0x6d]) return 1;
    if (stream[0x6e]!=9 || stream[0x70]!=9 || stream[0x9d]) return 2;
    if (!at<const BYTE*>(stream,0x48) || !at<const BYTE*>(stream,0x58)) return 3;
    auto pending=at<const BYTE*>(stream,0x80);
    if (pending && (at<Bits>(pending,8)&bit(59))) return 4;
    auto resource=at<const BYTE*>(stream,0x30);
    auto defs=resource && at<int>(resource,0x20)==9?at<const BYTE*>(resource,0x28):nullptr;
    if (!defs) return 5;
    for (unsigned i=0;i<9;++i) if (defs[i*0x20+8]!=i) return 5;
    auto source=at<const BYTE*>(defs,0x18);
    auto active=at<const BYTE*>(stream,0x78);
    if (!source || !active || !(at<Bits>(active,8)&bit(59))) return 6;
    const auto entry=at<const BYTE*>(active,0);
    if (!entry || entry!=at<const BYTE*>(source,0)) return 7;
    if (!suitUnits(at<const BYTE*>(entry,0x20))) return 8;
    return 0;
}
}

bool State::armRefresh(ULONGLONG now) noexcept {
    const auto target=request.load();
    if (!settled() || target==bound.load()) return false;
    ticket.store(((now+15000)<<2)|static_cast<unsigned>(target));
    return true;
}

// The editor publishes a ticket only after committing the profile. The game
// thread consumes it once, even on a failed check. Never write a fake type,
// release references, log to disk or wait for the editor under the game lock.
extern "C" bool shouldRefresh(const BYTE* stream) noexcept {
    auto ticket=state.ticket.load();
    if (!ticket) {
        auto& v=state.view;
        if (!v.enabled) return false;
        const Bits want=v.intent.load();
        if (want==v.tried.load()) return false;
        const auto now=GetTickCount64();
        if (want && (now<(want>>5) || v.recent(now,650)!=static_cast<View>((want>>3)&3))) return false;
        const auto destination=want?static_cast<Figure>((want&7)-1):state.bound.load();
        if (destination==v.shown()) {v.tried=want;return false;}
        // Do not let an uncommitted preview apply a postponed field switch.
        if (!settled() || state.request.load()!=state.bound.load()) return false;
        const unsigned guard=checkStream(stream);
        if (v.intent.load()!=want || state.ticket.load()) return false;
        v.tried=want;
        if (guard) {v.refused=guard;return false;}
        v.claim=want;
        state.issuedFor.store(state.selections.load()+1);
        return true;
    }
    const auto target=state.request.load();
    unsigned reason=GetTickCount64()>=(ticket>>2)?9u:
        !settled() || (ticket&3)!=static_cast<unsigned>(target) || target==state.bound.load()?10u:
        checkStream(stream);
    if (!state.ticket.compare_exchange_strong(ticket,0)) return false;
    if (reason) {state.declined.store(reason);return false;}
    state.view.claim=0;
    state.issuedFor.store(state.selections.load()+1);
    return true;
}

// At the second native art bind, the first actor has already received both its
// art and camouflage. Never modify the shared unit array or retain its pointers.
extern "C" BYTE* chooseSceneUnit(const BYTE* owner,const BYTE* art,const BYTE* camo,const BYTE* stream) noexcept {
    auto& v=state.view;
    const auto choice=v.claim.exchange(0);
    if (!choice || !v.enabled || !state.enabled.load() || !state.combined ||
        choice!=v.intent.load() || v.recent(GetTickCount64(),900)!=static_cast<View>((choice>>3)&3)) return nullptr;
    auto refuse=[&](unsigned why)->BYTE* {v.bindFailure=why;return nullptr;};
    if (!stream || !owner || !state.sceneClass || at<uintptr_t>(owner,0)!=state.sceneClass ||
        stream[0x6c] || at<int>(stream,0x68)!=2) return refuse(1);
    auto handle=at<const BYTE*>(stream,0x80);
    if (!handle || !(at<Bits>(handle,8)&bit(59))) return refuse(2);
    auto entry=at<const BYTE*>(handle,0);
    auto units=entry?suitUnits(at<const BYTE*>(entry,0x20)):nullptr;
    if (!units) return refuse(3);
    auto unit=[&](Figure f){return units[unitIndex(f)];};
    auto main=unit(state.bound.load());
    if (main+0x38!=camo || at<const BYTE*>(main,0x28)!=art) return refuse(4);
    const auto target=static_cast<Figure>((choice&7)-1);
    if (target==state.bound.load() || choice!=v.intent.load()) return nullptr;
    v.alternate=GameView::code(target);
    ++v.swaps;
    return unit(target);
}

// Called only after DS2 resolved a real Body. Leave cutscenes, PrivateRoom,
// other player states and every unrelated one-unit variant entirely alone.
extern "C" BYTE* chooseBody(BYTE* original,const BYTE* variant,unsigned type) noexcept {
    if (!state.combined) return original;
    state.ticket.store(0);
    if (state.view.alternate.exchange(0)) ++state.view.returned;
    if (type!=0 || !original || !variant) {state.view.claim=0;return original;}
    auto units=suitUnits(variant);
    if (!units || units[0]!=original) {
        state.view.claim=0;
        ++state.rejected;
        return original;
    }
    const auto pick=state.request.load(std::memory_order_acquire);
    const bool same=pick==state.bound.load() && state.selections.load() && state.lastType[0]==0 && state.lastType[1]==0;
    const unsigned index=unitIndex(pick);
    state.selectedAt.store(GetTickCount64());
    state.bound.store(pick);
    state.waiting.store(!same && pick!=Figure::sam);
    state.selections.fetch_add(1,std::memory_order_release);
    return units[index];
}
// Keep plain click/confirm and every other native item on the original path.
// Only the registered extra row owns an editor visit. Native entries always
// reach their original handler, independent of keyboard modifiers.
void onConfirm(void* menu,unsigned id) {
    auto& t=state.terminal;
    t.back.invalidate();
    const bool custom=t.selected.exchange(false);
    if (custom && t.enabled && menu && id==0x24) {
        const auto source=at<const BYTE*>(static_cast<const BYTE*>(menu),0xb0);
        if (!source || !t.matches(source,at<int>(source,0x80)) || !state.canOpen.load() ||
            !state.view.enabled || !state.enabled || !state.combined) return;
        state.view.terminalFrame=state.view.frames[1].load();
        state.openFromTerminal.store(t.back.visit.load());
        ++t.opened;
    }
    state.accept(menu,id);
}
// Return only a valid stock ID to the game, including on the extra row.
BYTE onSecond(void* src,int index,BYTE first,BYTE last) {
    const BYTE native=state.native.focus(src,index,first,last);
    const bool create=first==0x21 && last==0x27;
    const bool editorRow=create && native==0 && state.terminal.matches(src,index);
    state.terminal.selected.store(editorRow);
    if (editorRow) {
        ++state.terminal.resolved;
        return 0x24;
    }
    if (src && (first==0x21 || first==0x27))
        state.trace.selection(static_cast<const BYTE*>(src)+0x20+first,index,first,last,native);
    return native;
}
void onMainType(BYTE* component,BYTE type) {
    state.native.bind(component,type);
    state.ticket.store(0);
    state.lastType[0].store(type);
    state.bindAt[0].store(GetTickCount64());
    state.trace.model(0,type);
}
void onParallelType(BYTE* component,BYTE type) {
    state.native.bind(component,type);
    if (state.sceneClass && component) {
        const auto owner=at<const BYTE*>(component,0x48);
        if (owner && at<uintptr_t>(owner,0)==state.sceneClass) ++state.sceneBinds;
    }
    state.ticket.store(0);
    state.lastType[1].store(type);
    state.bindAt[1].store(GetTickCount64());
    state.trace.model(1,type);
}
BYTE onFocus(void* src,int index,BYTE first,BYTE last) {
    BYTE value=state.native.focus(src,index,first,last);
    state.terminal.selected.store(false);
    // The original caller resolves the first list before opening Create.
    // Observe its six secondary status bytes only for a valid top-level
    // selection. No input capture, list writes or action dispatch.
    if (src && value==0x16 && first==0 && last==0x21 && index>=0 && index<40) {
        const auto choices=static_cast<const BYTE*>(src)+0x20+0x21;
        unsigned mask=0;
        for (unsigned i=0;i<6;++i)
            if (choices[i]==0 || choices[i]>4) mask|=1u<<i;
        state.createSample.store(0x10000u|(static_cast<unsigned>(index)<<8)|mask,std::memory_order_release);
    }
    state.menus.fetch_add(1,std::memory_order_relaxed);
    return value;
}
namespace {
// When the field actor is an NPC, a preview-only return to Sam may inherit
// a hidden pair of feet. Stock Suit 39987 has two pairs below controller 18.
// Leave all native choices alone unless both pairs are completely off.
void previewSamFeet(BYTE* component) noexcept {
    auto& v=state.view;
    constexpr auto sam=GameView::code(Figure::sam);
    if (!component || !state.enabled || !state.combined || !state.terminalSwitch ||
        v.alternate.load()!=sam || (v.intent.load()&31)!=((unsigned(View::costume)<<3)|sam) ||
        state.bound==Figure::sam || v.draft || state.waiting || state.ticket || state.rejected ||
        state.lastType[0] || state.lastType[1] || !state.sceneClass ||
        v.recent(GetTickCount64())!=View::costume) return;
    auto owner=at<BYTE*>(component,0x48);
    if (!owner || at<uintptr_t>(owner,0)!=state.sceneClass) return;
    auto art=at<BYTE*>(owner,0xd8);
    auto model=at<BYTE*>(owner,0xc8);
    if (!art || !model || at<BYTE*>(model,0x48)!=owner || !at<BYTE*>(model,0x60) ||
        at<int>(art,0x50)!=164 || at<int>(model,0x58)!=53) return;
    auto data=at<const BYTE*>(art,0x30);
    auto table=at<BYTE*>(art,0x58);
    if (!data || !table || at<int>(data,0x88)!=164) return;
    auto keys=at<const DWORD*>(data,0x90);
    auto root=table+18*0x30;
    if (!keys || keys[17]!=0x7b853be6 || keys[18]!=0x0c496803 || keys[19]!=0x6d95b8dd ||
        at<BYTE*>(root,8)!=owner || !root[0x2d]) return;
    constexpr DWORD feet[]{0x4ecb5641,0x75fafed9,0x49dc8691,0x72ed2e09};
    for (int i=0;i<4;++i) {
        auto c=table+(24+i)*0x30;
        auto node=at<const BYTE*>(c,0);
        if (keys[24+i]!=feet[i] || !node || at<DWORD>(node,0xd0)!=feet[i] ||
            at<BYTE*>(c,8)!=owner || at<BYTE*>(c,0x10)!=root || at<int>(c,0x18) ||
            at<int>(c,0x28)!=24+i || c[0x2c] || c[0x2d]) return;
    }
    state.native.begin(model,1);
    state.native.part(table+24*0x30,1);
    state.native.part(table+27*0x30,1);
    state.native.end(model);
    v.samFeet.store(table[24*0x30+0x2d] && table[27*0x30+0x2d]?1u:2u);
}
}
void onModel(BYTE* component) {
    state.native.step(component);
    const auto now=GetTickCount64(),last=state.lastUpdate.exchange(now);
    if (last && now>last+250) state.gap.store(now-last);
    state.updates.fetch_add(1,std::memory_order_relaxed);
    const auto b=identify(component);
    state.porterActive.store(b.art!=nullptr,std::memory_order_relaxed);
    if (!b.art) {previewSamFeet(component);return;}
    state.recognized.fetch_add(1,std::memory_order_relaxed);
    // Observation only. A tick is not evidence a frame was presented.
    const bool inScene=state.sceneClass && at<uintptr_t>(b.owner,0)==state.sceneClass;
    if (inScene)
        state.sceneTicks.fetch_add(1,std::memory_order_relaxed);
    else state.otherTicks.fetch_add(1,std::memory_order_relaxed);
    const auto sceneDraft=inScene?state.view.current(b.figure()):0;
    const auto requested=sceneDraft?(sceneDraft&GameView::valueMask):state.appearance(b.figure());
    const auto resolved=!inScene && !b.fragile?
        state.worn[b.bandit].apply(requested,state.selections.load()):requested;
    auto look=resolved;
    auto model=at<BYTE*>(b.owner,0xc8);
    auto table=at<BYTE*>(b.art,0x58);
    if (!model || at<BYTE*>(model,0x48)!=b.owner || !table ||
        (b.fragile?at<int>(b.art,0x50)!=77:at<int>(b.art,0x50)<(b.bandit?81:61)) || !at<BYTE*>(model,0x60)) {
        mark(state.issues,1);return;
    }
    const auto count=at<int>(model,0x58);
    if (count<1 || count>1024) {mark(state.issues,2);return;}
    // Two passes avoid partially applying a selection to a loading model.
    const auto active=b.fragile?fragileParts:b.bandit?banditParts:parts;
    const auto visible=[&](const Part& p){return b.fragile?storyVisible(p,look):desired(p,look,b.bandit);};
    const auto affected=[&](const Part& p) -> Bits {
        if (!b.fragile) return controls(p,b.bandit);
        if (p.slot==6 || p.slot==14) return story::bareHands|story::altSkin;
        if (p.slot==13 || p.slot==32) return story::bracelet|story::bareHands;
        if (p.slot==2 || p.slot==8) return story::relaxed|story::hideCollar;
        return p.flag;
    };
    const size_t size=b.fragile?std::size(fragileParts):b.bandit?std::size(banditParts):std::size(parts);
    BYTE* todo[std::size(banditParts)]{};
    Bits diffs=0;
    // The stock 54084 variants pair the facial balaclava with removal
    // of 49/54/59. Its controller belongs to the facial cover model.
    BYTE* cover=nullptr;BYTE* faceModel=nullptr;
    unsigned faceCheck=1;
    if (b.bandit && at<int>(b.art,0x50)==95 && b.names[84]==0x73e4ac5c && b.names[81]==0x29c63061) {
        faceCheck=2;
        auto candidate=table+84*0x30;
        auto parent=table+81*0x30;
        auto node=at<BYTE*>(candidate,0);
        auto owner=at<BYTE*>(candidate,8);
        if (node && at<DWORD>(node,0xd0)==b.names[84] && owner && owner==at<BYTE*>(parent,8)
            && at<BYTE*>(candidate,0x10)==parent && !at<int>(candidate,0x18)
            && (!at<BYTE*>(parent,0x10) || at<BYTE*>(parent,0x10)==table+35*0x30)) {
            faceCheck=3;
            auto m=at<BYTE*>(owner,0xc8);
            const int index=at<int>(candidate,0x28);
            if (m && at<BYTE*>(m,0x48)==owner && at<BYTE*>(m,0x60) && index>=0 &&
                index<at<int>(m,0x58) && at<int>(m,0x58)<=1024) {
                faceCheck=4;cover=candidate;faceModel=m;
            }
        }
    }
    // Validate all main slots before changing either model. If a face is
    // still loading, keep the complete original respirator and retry.
    if (b.bandit && (!cover || !at<BYTE*>(table+81*0x30,0x2d))) look|=armor::respirator;
    for (size_t i=0;i<size;++i) {
        const auto& p=active[i];
        const DWORD key=b.vest?p.vestKey:p.hoodKey;
        if (!key) continue;
        auto ctl=table+p.slot*0x30;
        const auto resource=at<BYTE*>(ctl,0);
        if (b.names[p.slot]!=key || !resource || at<DWORD>(resource,0xd0)!=key) {
            mark(state.issues,4);return;
        }
        const bool cord=b.fragile && p.slot==11;
        if (at<BYTE*>(ctl,8)!=b.owner || at<BYTE*>(ctl,0x10) || at<int>(ctl,0x18)!=(cord?1:0)) {
            mark(state.issues,8);return;
        }
        const int mesh=at<int>(ctl,0x28);
        if (mesh<0 || mesh>=count) {mark(state.issues,16);return;}
        if (cord) {
            // The native setter recurses through the children array. The one
            // permitted edge is 11 -> 12 on the same main model.
            const auto links=at<BYTE* const*>(ctl,0x20);
            const auto child=table+12*0x30;
            const auto node=at<const BYTE*>(child,0);
            if (!links || links[0]!=child || !node || b.names[12]!=0x045a9cf56 ||
                at<DWORD>(node,0xd0)!=b.names[12] || at<const BYTE*>(child,8)!=b.owner ||
                at<const BYTE*>(child,0x10)!=ctl || at<int>(child,0x18) ||
                at<int>(child,0x28)<0 || at<int>(child,0x28)>=count) {
                mark(state.issues,8);return;
            }
        }
        // A fresh instance can still show the pendant although its parent is
        // hidden. Reapply the parent once in this case, never write the child.
        const bool stalePendant=cord && !visible(p) && at<BYTE>(table+12*0x30,0x2d);
        if (stalePendant || at<BYTE>(ctl,0x2c)!=static_cast<BYTE>(visible(p))) {
            todo[i]=ctl;diffs|=affected(p);
        }
    }
    const auto setCover=[&](BYTE show) {
        if (!cover || (at<BYTE>(cover,0x2c)==show && at<BYTE>(cover,0x2d)==show)) return;
        state.native.begin(faceModel,1);
        state.native.part(cover,show);
        state.native.end(faceModel);
        mark(state.changed,armor::respirator);
    };
    if (b.bandit && !(look&armor::respirator)) {
        setCover(1);
        if (!cover || !at<BYTE>(cover,0x2d)) {
            look|=armor::respirator;
            for (size_t i=0;i<size;++i) if (active[i].flag==armor::respirator) {
                auto ctl=table+active[i].slot*0x30;
                todo[i]=at<BYTE>(ctl,0x2c)?nullptr:ctl;
                if (todo[i]) diffs|=armor::respirator;
            }
        }
    }
    state.bodies.fetch_add(1,std::memory_order_relaxed);
    if (state.combined && state.bound.load()==b.figure() &&
        state.waiting.exchange(false)) state.readyAt.store(GetTickCount64());
    if (diffs) {
        // Batch changes on the original update thread. Hide before showing
        // so an attachment never switches through both poses at once.
        state.native.begin(model,1);
        for (BYTE v:{BYTE(0),BYTE(1)}) for (size_t i=0;i<size;++i)
            if (todo[i] && static_cast<BYTE>(visible(active[i]))==v) state.native.part(todo[i],v);
        state.native.end(model);
        mark(state.changed,diffs);
    }
    // Read back the effective controller bit. This is not a pixel test.
    if (b.bandit && (look&armor::respirator)) setCover(0);
    Bits failures=resolved^look;
    if (!b.fragile) {
        const auto pair=faceIndex(look);
        const auto status=selectFace(table,b.names,b.bandit,at<int>(b.art,0x50),pair);
        state.pairReport[inScene].store((b.bandit?0x200:0x100)|((pair+1)<<4)|status,std::memory_order_relaxed);
        if (pair && status!=1) failures|=faceMask;
    }
    if (cover && bool(at<BYTE>(cover,0x2d))==bool(look&armor::respirator)) failures|=armor::respirator;
    for (size_t i=0;i<size;++i) {
        const auto& p=active[i];
        if (b.vest && !p.vestKey) continue;
        if (at<BYTE>(table+p.slot*0x30,0x2d)!=static_cast<BYTE>(visible(p)))
            failures|=affected(p);
    }
    if (b.bandit) {
        if (cover && !(failures&armor::respirator))
            faceCheck=(look&armor::respirator)?5:6;
        state.faceStatus.store(faceCheck,std::memory_order_relaxed);
    }
    if (b.fragile && bool(at<BYTE>(table+12*0x30,0x2d))!=bool(look&story::strap))
        failures|=story::strap;
    if (sceneDraft) {
        state.view.latest.store(requested);
        if (!failures) state.view.observedBody.store(GameView::code(b.figure()));
        state.view.failures.store(failures);
        ++state.view.updates;
        return;
    }
    // Read-only diagnostics. The preview can change the binding before the
    // game has provided the next field model. Label samples by actual owner.
    if (b.fragile && b.names[4]==0x2715b201 && b.names[5]==0x003fc664 &&
        b.names[63]==0x14aaa35d && b.names[64]==0x2178f8ec) {
        unsigned hair=0;
        constexpr unsigned slots[]={3,4,5,63,64}; // Top, detail, fringe, hairline and nape.
        for (unsigned i=0;i<std::size(slots);++i) {
            const BYTE* h=table+slots[i]*0x30;
            if (at<BYTE>(h,0x2c)) hair|=1u<<i;
            if (at<BYTE>(h,0x2d)) hair|=32u<<i;
        }
        state.hairState.store(0x400u|hair,std::memory_order_relaxed);
    }
    state.sampledFigure.store(b.figure(),std::memory_order_relaxed);
    state.observed.store(requested,std::memory_order_relaxed);
    state.mismatch.store(failures,std::memory_order_relaxed);
    state.samples.fetch_add(1,std::memory_order_release);
}
}
