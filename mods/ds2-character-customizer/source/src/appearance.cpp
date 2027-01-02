#include "editor.h"
#include "telemetry.h"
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
Bits WearCycle::apply(Bits look,unsigned binding,bool soldier) const noexcept {
    if (!enabled || serial.load()!=binding) return look;
    const auto flags=stable.load();
    if (soldier) {
        // Only the full pack follows a drop. The independent belt stays worn.
        return (flags&3)==3 && infantry::get(look,infantry::back)==2?look&~infantry::back:look;
    }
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
struct Body {BYTE* owner; BYTE* art; const DWORD* names; bool vest;bool bandit;bool fragile=false;bool powered=false;bool soldier=false;
    unsigned wearIndex() const {return soldier?2u:unsigned(bandit);}
    Figure figure() const {return soldier?Figure::soldier:fragile?Figure::fragile:bandit?Figure::bandit:Figure::porter;}};
// The two custom boot names are unique to our private 39986:3. Never cache
// game pointers across updates, between the field and the menu, or on the UI thread.
Body identify(const BYTE* component) {
    if (!component || !state.enabled.load(std::memory_order_acquire)) return {};
    auto owner=at<BYTE*>(component,0x48);
    auto art=owner?at<BYTE*>(owner,0xd8):nullptr;
    auto resource=art?at<BYTE*>(art,0x30):nullptr;
    if (!resource) return {};
    const auto count=at<int>(resource,0x88);
    if (state.combined && count==infantry::count) {
        const auto keys=at<const DWORD*>(resource,0x90);
        if (!keys || std::memcmp(keys,infantry::keys,sizeof(infantry::keys))) return {};
        return {owner,art,keys,false,false,false,false,true};
    }
    if (state.combined && count==79) {
        const auto k=at<const DWORD*>(resource,0x90);
        if (!k || k[0]!=0x6d95b8dd || k[3]!=0x67d79dff || k[7]!=0x7b853be6 ||
            k[10]!=0x2270e1a8 || k[32]!=0x6637cc || k[60]!=0x5962629c || k[61]!=0x7436294f ||
            k[62]!=0x50986672 || k[63]!=0x5ad8906d) return {};
        return {owner,art,k,false,false,true};
    }
    // RC3 Porter and static Bandit both have 95 controllers. Check
    // the private body markers before using the extended indices.
    if (count!=76 && count!=95 && count!=suitCount(true)) return {};
    auto keys=at<const DWORD*>(resource,0x90);
    if (!keys) return {};
    const bool bandit=state.combined?(count==suitCount(true) ||
        (count==95 && keys[0]==0x6d95b8dd)):state.figure==Figure::bandit;
    const bool powered=state.combined && count==suitCount(bandit);
    if ((!state.combined && state.figure==Figure::sam) || (!powered && count!=(bandit?95:76))) return {};
    if (bandit) {
        // Private collar + both stock body markers. Excludes the unmodified enemy.
        if (!keys || keys[0]!=0x6d95b8dd || keys[35]!=0x7b853be6 || keys[52]!=0x28674334 ||
            keys[53]!=0x7b4e9f2f || keys[80]!=0x26ceabe0) return {};
        return {owner,art,keys,false,true,false,powered};
    }
    if (!keys || keys[0]!=0x6646223d || keys[1]!=0x636429bd || keys[2]!=0x6d95b8dd ||
        keys[5]!=0x72ed2e09 || keys[6]!=0x4ecb5641) return {};
    bool vest=keys[9]==0x396b9dd1;
    if (!vest && (keys[9]!=0x2e17b874 || keys[12]!=0x396b9dd1)) return {};
    return {owner,art,keys,vest,false,false,powered};
}
struct Part {unsigned slot; Bits flag; DWORD hoodKey,vestKey;};
constexpr Part parts[]={
    // Editor/Hood alone has these local aliases. 1.0's boot slots (0/12)
    // stay protected. Static Vest uses other geometry at both indices.
    {8,thighStraps,0x353a946a,0},{22,foldedHood,0x32baf632,0},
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
// expose it through a gear flag. Only the guarded coat exchange can retire it.
static_assert([] {
    for (const auto& p:parts)
        if (p.slot==0 || p.slot==2 || p.slot==3 || p.slot==12 || p.slot==39 ||
            (p.slot==9 && p.vestKey)) return false;
    return true;
}());
// 3106:6 pairs each torso with a hand collar. 2542:187 also suppresses
// the default collar alone. Keep slot 10 (boots and harness), hair and face intact.
// No writes to the sixteen physics controllers or the lookup-only tail.
constexpr Part soldierParts[]={
    {0,infantry::head,infantry::keys[0],0},
    {1,infantry::allowed,infantry::keys[1],0},
    {2,infantry::allowed,infantry::keys[2],0},
    {16,infantry::jacket,infantry::keys[16],0},
    {17,infantry::vest,infantry::keys[17],0},
    {18,infantry::trousers,infantry::keys[18],0},
    {19,infantry::vest,infantry::keys[19],0},
    {20,infantry::jacket,infantry::keys[20],0},
    {21,infantry::jacket,infantry::keys[21],0},
    {22,infantry::jacket,infantry::keys[22],0},
    {23,infantry::trousers,infantry::keys[23],0},
    {24,infantry::jacket,infantry::keys[24],0},
    {28,infantry::trousers,infantry::keys[28],0},
    {29,infantry::trousers,infantry::keys[29],0},
    {30,infantry::scarf,infantry::keys[30],0},
    {31,infantry::scarf,infantry::keys[31],0},
    {32,infantry::scarf,infantry::keys[32],0},
    {33,infantry::scarf,infantry::keys[33],0},
    {34,infantry::scarf,infantry::keys[34],0},
    {35,infantry::jacket,infantry::keys[35],0},
    {36,infantry::vest,infantry::keys[36],0},
    {37,infantry::head,infantry::keys[37],0},
    {38,infantry::patches,infantry::keys[38],0},
    {39,infantry::head,infantry::keys[39],0},
    {40,infantry::scarf,infantry::keys[40],0},
    {41,infantry::back,infantry::keys[41],0},
    {42,infantry::back,infantry::keys[42],0}
};
constexpr Part fragileParts[]={
    {0,story::relaxed,0x6d95b8dd,0},{2,story::relaxed,0x7ae92fa8,0},
    {8,story::relaxed,0x0cb2d927,0},{9,story::relaxed,0x025fdbb7,0},
    {1,story::bareHands,0x37d113d0,0},{13,story::bareHands,0x1ab6690a,0},
    {6,story::bareHands,0x46135d90,0},{32,story::bareHands,0x006637cc,0},
    {11,story::strap,0x28a39102,0},{14,story::altSkin,0x6cc6df42,0},
    {3,story::wetHair,0x67d79dff,0},{61,story::wetHair,0x7436294f,0},{62,story::wetHair,0x50986672,0},{63,story::wetHair,0x5ad8906d,0}
};
bool storyVisible(const Part& p,Bits look,bool room) {
    if ((p.slot==2 || p.slot==8) && (look&story::hideCollar)) return false;
    // Use the same dry hair and children everywhere. Only the field
    // and editor need the supplementary nape detail.
    if (p.slot==3 || p.slot==61) return !(look&story::wetHair) && (p.slot==3 || !room);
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
void mark(std::atomic<Bits>& bits,Bits b);
// The stock 53297 variation references 53284 slots 22,11,8. In our combined
// graph these hold the folded hood, animation parent and thigh straps.
// coat_links.py restores their mesh + bounds pairs at 31,32,33 respectively.
struct CoatRoot { unsigned slot; DWORD key; };
constexpr CoatRoot coatRoots[]={
    {3,0x4967be10}, {23,0x3cc45148}, {24,0x6ebda870}, {25,0x2b855e97},
    {31,0x4f151dc6}, {32,0x0c496803}, {33,0x605363ae}
};
static_assert([] {
    for (auto r:coatRoots) {
        if (r.slot==0 || r.slot==2 || r.slot==12 || r.slot==39) return false;
        for (auto p:parts) if (r.slot==p.slot) return false;
    }
    return true;
}());
struct CoatExchange {
    BYTE* node[std::size(coatRoots)]{};
    bool inspect(const Body& b,BYTE* table,int count) {
        // Only the verified combined Porter. Every root is a leaf of the
        // same model. Reject duplicate indices, including aliases of boots.
        for (size_t i=0;i<std::size(coatRoots);++i) {
            const auto [slot,key]=coatRoots[i];
            auto c=table+slot*0x30;
            const auto p=at<const BYTE*>(c,0);
            if (b.names[slot]!=key || !p || at<DWORD>(p,0xd0)!=key || at<BYTE*>(c,8)!=b.owner ||
                at<BYTE*>(c,0x10) || at<int>(c,0x18) || c[0x2c]>1 || c[0x2d]>1) return false;
            const int mesh=at<int>(c,0x28);
            if (mesh<0 || mesh>=count) return false;
            for (unsigned j=0;j<61;++j)
                if (j!=slot && at<int>(table+0x30*j,0x28)==mesh) return false;
            node[i]=c;
        }
        return true;
    }
    bool apply(BYTE* model,Bits look) const {
        const bool on=(look&raincoat)!=0;
        bool writing=false;
        auto matches=[&](unsigned i,bool v) {
            return node[i][0x2c]==BYTE(v) && node[i][0x2d]==BYTE(v);
        };
        auto set=[&](unsigned i,bool v) {
            if (node[i][0x2c]==BYTE(v)) return;
            if (!writing) {state.native.begin(model,1);writing=true;}
            state.native.part(node[i],BYTE(v));
        };
        auto pieces=[&](bool v) {
            for (unsigned i=1;i<=4;++i) set(i,v);
            for (unsigned i=1;i<=4;++i) if (!matches(i,v)) return false;
            return true;
        };
        // Never remove a torso on a pending request alone. At all times
        // retain either the complete replacement or the original jacket.
        bool ok=false;
        if (on && pieces(true)) {
            set(0,false);
            ok=matches(0,false);
        }
        if (!ok) {
            set(0,true);
            if (matches(0,true)) ok=pieces(false) && !on;
        }
        const bool bag=on && ok && (look&bagR);
        const bool back=on && ok && (look&vestRig);
        set(5,bag);
        set(6,back);
        if (writing) {state.native.end(model);mark(state.changed,raincoat);}
        return ok && matches(5,bag) && matches(6,back) && matches(0,!on) &&
               matches(1,on) && matches(2,on) && matches(3,on) && matches(4,on);
    }
};

Bits controls(const Part& p,bool bandit) {
    if (bandit && p.slot>=41 && p.slot<=48) return p.flag|armor::noTape;
    if (!bandit && (p.slot==4 || p.slot==57 || p.slot==58)) return hips|vestRig|bagL|bagR|waistMode;
    if (!bandit && (p.slot==17 || p.slot==18)) return hips|pouchMode;
    if (!bandit && p.flag==headset) return headset|hood|autoHood|foldedHood;
    if (bandit && p.flag==armor::helmet) return armor::helmet|armor::hoodSet|armor::collar|autoHood;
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
        if (p.flag==armor::helmet && !equipment::uncovered(look,true)) return false;
    } else {
        // Coat sleeves already include the arm straps. Cargo still follows
        // the user's arms flag. The coat has its own cross-body strap.
        if ((look&raincoat) && (p.slot==9 || p.slot==10 || p.slot==20 || p.slot==21)) return false;
        if (p.slot==4 || p.slot==57 || p.slot==58) return (equipment::waistSlot(look)&bit(p.slot))!=0;
        if (p.slot==17 && (look&innerOnly)) return false;
        if (p.slot==18 && (look&outerOnly)) return false;
        if (p.flag==headset && !equipment::uncovered(look,false)) return false;
    }
    // 27 and 28 are two poses of the same metal support.
    return (look&p.flag) && !(p.slot==(bandit?30u:28u) && (look&extended));
}
void mark(std::atomic<Bits>& bits,Bits b) {
    if ((bits.load(std::memory_order_relaxed)&b)!=b) bits.fetch_or(b,std::memory_order_relaxed);
}
BYTE filter(BYTE* manager,unsigned id,BYTE visible,bool fieldEntity=false) {
    if (id>19 || (!(gear&bit(id)) && !(fieldEntity && visible && state.combined))) return visible;
    const auto body=identify(manager);
    if (!body.art) return visible;
    const bool room=state.room.matches(body.figure());
    const bool managed=(gear&bit(id))!=0;
    const bool blocked=managed && (room || (state.appearance(body.figure())&bit(id))!=0);
    if (!room && fieldEntity && !body.fragile && state.worn[body.wearIndex()].enabled &&
        (!state.sceneClass || at<uintptr_t>(body.owner,0)!=state.sceneClass)) {
        auto& wear=state.worn[body.wearIndex()];
        if (managed) wear.sample(id,visible);
        const auto frame=wear.stable.load(std::memory_order_relaxed)&3;
        if (visible && (frame==1 || frame==3))
            state.noteRoute(body.figure(),frame==3?1:0,id,id==0 || !blocked);
    }
    if (!managed) return visible;
    const unsigned char decision=!visible?1:blocked?3:2;
    state.signal[id].store(decision,std::memory_order_relaxed);
    if (!room && id==19 && !body.fragile && !body.soldier && state.sceneClass && at<uintptr_t>(body.owner,0)!=state.sceneClass)
        state.exoState[body.bandit].store(decision,std::memory_order_relaxed);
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
            const auto actor=(view&GameView::isSoldier)?Figure::soldier:
                (view&GameView::isFragile)?Figure::fragile:(view&GameView::isBandit)?Figure::bandit:Figure::porter;
            state.noteRoute(actor,2,i,show!=0);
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
    if (!bandit) {
        if (slot==3) return !(look&raincoat);
        if (slot==23 || slot==24 || slot==25 || slot==31) return (look&raincoat)!=0;
        if (slot==32) return (look&(raincoat|bagR))==(raincoat|bagR);
        if (slot==33) return (look&(raincoat|vestRig))==(raincoat|vestRig);
    }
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
// Field equipment slot 1 is the *arm's visibility component*, not the head.
// Validate both cached component links against the current owners. Do not retain
// the entity, create a new attachment, or alter scan, light or sound events.
unsigned syncScanner(BYTE* manager,BYTE* visibility,BYTE show) {
    auto& v=state.scan;
    const auto lookup=state.cylinder.lookup;
    if (!manager || !visibility || !state.combined || !state.enabled ||
        !lookup || !v.armType || !v.bodyType) return 1;
    auto player=at<BYTE*>(manager,0x48);
    if (!player || player!=at<BYTE*>(manager,0xb78) ||
        (state.sceneClass && at<uintptr_t>(player,0)==state.sceneClass)) return 2;
    const auto b=identify(manager);
    const bool porter=b.powered && !b.vest && b.figure()==Figure::porter;
    auto previous=v.hidden.load(std::memory_order_relaxed);
    const bool selected=porter && (state.appearance(Figure::porter)&(scanner|npcHead))==npcHead;
    const bool want=selected && show && !state.room.matches(Figure::porter);
    // Ignore a failed handoff for this validated head until a change of
    // mode or head. Transient arm visibility changes must not force retries.
    const bool cleared=!selected && v.rejected.load(std::memory_order_relaxed);
    if (cleared) v.rejected.store(0,std::memory_order_relaxed);
    if (!want && !previous) return cleared?14:0;
    const auto ref=at<BYTE*>(manager,0x78);
    if (!ref || at<BYTE*>(visibility,0x48)!=ref-0x20) return 3;
    const auto arm=at<BYTE*>(manager,0xb90);
    if (!arm || lookup(ref+0x80,v.armType)!=arm || at<BYTE*>(arm,0x48)!=ref-0x20) return 4;
    auto component=at<BYTE*>(arm,0xf8);
    auto head=component?at<BYTE*>(component,0x48):nullptr;
    if (!head || lookup(head+0xa0,v.bodyType)!=component) return 5;
    auto art=at<BYTE*>(head,0xd8);
    auto model=at<BYTE*>(head,0xc8);
    auto resource=art?at<BYTE*>(art,0x30):nullptr;
    auto table=art?at<BYTE*>(art,0x58):nullptr;
    if (!resource || !table || !model || at<BYTE*>(model,0x48)!=head ||
        at<int>(art,0x50)!=12 || at<int>(resource,0x88)!=12 ||
        at<int>(model,0x58)<7 || at<int>(model,0x58)>8 || !at<BYTE*>(model,0x60)) return 6;
    constexpr DWORD keys[]{0x6f9932b4,0x40708198,0x27e59bb3,0x68faff46,0x1c3444d3,0x034fb93f,0x4f7613ad,
                           0x73797394,0x0869fc9c,0x1b390f68,0x69528c6b,0x4ff36b83};
    auto names=at<const DWORD*>(resource,0x90);
    const auto ctl=[table](unsigned i){return table+i*0x30;};
    const auto mask=[&](int offset,unsigned start,unsigned count){
        unsigned value=0;
        for (unsigned i=0;i<count;++i) value|=unsigned(ctl(start+i)[offset])<<i;
        return value;
    };
    auto gate=ctl(7);
    auto links=at<BYTE* const*>(gate,0x20);
    auto child=at<BYTE*>(ctl(8),8);
    if (!names || !links || !child || child==head || at<int>(gate,0x18)!=4 ||
        at<int>(gate,0x28)>=0) return 7;
    unsigned meshes[2]{};
    for (unsigned i=0;i<12;++i) {
        auto row=ctl(i);
        auto node=at<const BYTE*>(row,0);
        if (!node || names[i]!=keys[i] || at<DWORD>(node,0xd0)!=keys[i] ||
            at<BYTE*>(row,8)!=(i<8?head:child) || row[0x2c]>1 || row[0x2d]>1 ||
            at<BYTE*>(row,0x10)!=(i<8?nullptr:gate) || (i!=7 && at<int>(row,0x18))) return 8;
        if (i==7) continue;
        if (i>=8 && row!=links[0] && row!=links[1] && row!=links[2] && row!=links[3]) return 9;
        auto& seen=meshes[i>=8];
        const auto mesh=at<unsigned>(row,0x28);
        if (mesh>=(i>=8?4u:unsigned(at<int>(model,0x58))) || (seen&(1u<<mesh))) return 10;
        seen|=1u<<mesh;
    }
    auto cover=at<BYTE*>(child,0xc8);
    if (!cover || at<BYTE*>(cover,0x48)!=child || !at<BYTE*>(cover,0x60) ||
        at<int>(cover,0x58)!=4 || cover==model) return 11;
    const Bits token=(Bits(uintptr_t(table))^(Bits(uintptr_t(head))<<9)^(Bits(uintptr_t(player))<<17))<<7;
    const bool rejected=v.rejected.load(std::memory_order_relaxed)==(token|1);
    if (want && rejected && !previous) return 15;
    const unsigned owned=(previous&~Bits(127))==token?unsigned(previous&127):0;
    const unsigned active=mask(0x2c,0,7);
    const auto roots=[&](unsigned change,BYTE value){
        if (!change) return;
        state.native.begin(model,1);
        for (unsigned i=0;i<7;++i) if (change&(1u<<i)) state.native.part(ctl(i),value);
        state.native.end(model);
    };
    const auto gateOn=[&](BYTE value){
        if (gate[0x2c]==value && gate[0x2d]==value &&
            mask(0x2d,8,4)==(value?15u:0u)) return;
        state.native.begin(cover,1);
        if (value) {
            for (unsigned i=8;i<12;++i) if (!ctl(i)[0x2c]) state.native.part(ctl(i),1);
        }
        state.native.part(gate,value);
        state.native.end(cover);
    };
    // Read back all four NPC parts before suppressing even one player root.
    // Never fabricate a visible scanner if the native head is completely off.
    unsigned rollback=owned;
    if (want && !rejected && (active || owned)) {
        gateOn(1);
        if (gate[0x2c] && gate[0x2d] && mask(0x2d,8,4)==15) {
            roots(active,0);
            rollback|=active;
            if (!mask(0x2c,0,7) && !mask(0x2d,0,7)) {
                v.rejected.store(0,std::memory_order_relaxed);
                if (!owned) ++v.switches;
                v.hidden.store(token|rollback,std::memory_order_relaxed);
                return 12;
            }
        }
        v.rejected.store(token|1,std::memory_order_relaxed);
        ++v.failures;
    }
    roots(rollback&~mask(0x2c,0,7),1);
    const auto pending=rollback&~(mask(0x2c,0,7)&mask(0x2d,0,7));
    if (!pending) gateOn(0);
    const bool stuck=gate[0x2c] || gate[0x2d] || mask(0x2d,8,4);
    v.hidden.store(pending?token|pending:stuck?token:0,std::memory_order_relaxed);
    if (pending || stuck) return 13;
    if (owned) ++v.restores;
    return !want?14:(rejected||active||owned)?15:16;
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
    if (key==1 && state.scan.enabled && reason && *reason==0x4f95cc78) {
        const unsigned status=syncScanner(manager,static_cast<BYTE*>(entity),visible);
        if (status && state.scan.report.load(std::memory_order_relaxed)!=status)
            state.scan.report.store(status,std::memory_order_relaxed);
    }
    state.native.entity(entity,visible,reason);
}
void onSlot(const BYTE* slot,BYTE visible,DWORD reason,BYTE* manager) {
    const auto body=slot && *slot>=4 && *slot<=7 && reason==0x07ed221b?identify(manager):Body{};
    const bool room=body.art && state.room.matches(body.figure());
    if (!room && slot && *slot==4 && reason==0x07ed221b) updateCylinder(manager,body);
    if (body.art) {
        if (!room && *slot==4 && !body.fragile && state.worn[body.wearIndex()].enabled &&
            (!state.sceneClass || at<uintptr_t>(body.owner,0)!=state.sceneClass))
            state.worn[body.wearIndex()].begin(state.selections.load());
        const bool show=!room && (state.appearance(body.figure())&(*slot<6?arms:legs));
        state.cargoSignals[*slot-4].store(!visible?1:show?2:3,std::memory_order_relaxed);
        if (!show) visible=0;
    } else if (slot && (*slot==15 || *slot==17)) visible=filter(manager,*slot==15?6u:19u,visible);
    state.native.slot(slot,visible,reason);
}
namespace {
BYTE* const* editorUnits(const BYTE* variant,int originalSize) noexcept {
    if (!variant) return nullptr;
    const auto valid=[&](const BYTE* unit,DWORD key,int size) {
        if (!unit || at<DWORD>(unit,0x20)!=key) return false;
        auto art=at<const BYTE*>(unit,0x28);
        return art && at<int>(art,0x88)==size;
    };
    // The same five references used by the independent archive round trip.
    auto units=at<int>(variant,0x28)==5?at<BYTE* const*>(variant,0x30):nullptr;
    if (!units || !valid(units[0],0x397d961c,originalSize) ||
        !valid(units[1],0x1b7204ff,suitCount(true)) || !valid(units[2],0x346d2555,suitCount(false)) ||
        !valid(units[3],0x05e326cb,79) || !valid(units[4],infantry::unitKey,infantry::count)) return nullptr;
    return units;
}
BYTE* const* suitUnits(const BYTE* variant) noexcept {return editorUnits(variant,164);}
// The room owns its own Body (40439:1). The other three references are held
// by the room graph, including when booting directly into a room save.
BYTE* roomBody(BYTE* original,const BYTE* variant) noexcept {
    auto& room=state.room;
    const auto finish=[&](BYTE* body,Figure skin,unsigned reason) {
        room.observed=0;
        room.mismatch=0;
        room.guard=reason;
        room.active=skin;
        ++room.visits;
        return body;
    };
    const auto saved=state.request.load(std::memory_order_acquire);
    if (saved==Figure::sam) return finish(original,Figure::sam,0);
    if (!state.enabled || !original || !variant || variant[0x20]!=2 || !unitIndex(saved))
        return finish(original,Figure::sam,1);
    auto units=editorUnits(variant,85);
    if (!units || original!=units[0] || at<int>(original,0x38)!=0)
        return finish(original,Figure::sam,2);
    auto keys=at<const DWORD*>(at<const BYTE*>(original,0x28),0x90);
    if (!keys || keys[0]!=0x7b853be6 || keys[6]!=0x6d95b8dd || keys[84]!=0x6b34cea0)
        return finish(original,Figure::sam,3);
    // DS2 1.10.89.0 resolves these five controllers on its PrivateRoom
    // branch before our first visibility update. Never accept a partial set.
    constexpr DWORD required[]={0x7b853be6,0x0c496803,0x29c63061,0x14e3a140,0x6f02f3f9};
    // In Fragile's 79-part layout slots 62 and 63 belong to the wet
    // haircut. Her face follows them, even with dry hair selected.
    constexpr unsigned slots[][5]={{35,64,90,66,67},{40,32,70,34,35},{7,47,64,49,50},{72,57,73,59,60}};
    auto target=units[unitIndex(saved)];
    const auto roomKeys=at<const DWORD*>(at<const BYTE*>(target,0x28),0x90);
    if (!roomKeys) return finish(original,Figure::sam,4);
    for (unsigned i=0;i<std::size(required);++i)
        if (roomKeys[slots[unitIndex(saved)-1][i]]!=required[i]) return finish(original,Figure::sam,4);
    if (saved!=state.request.load()) return finish(original,Figure::sam,5);
    return finish(target,saved,0);
}
bool settled() noexcept {
    return state.enabled.load() && state.combined && state.terminalSwitch &&
        state.selections.load()!=0 && !state.rejected.load() && !state.waiting.load() &&
        state.lastType[0].load()==0 && state.lastType[1].load()==0;
}
// Called only on the game's locked equal-type branch. The old resource must
// be the private Suit. Ref handles can survive release with their flags clear.
unsigned checkStream(const BYTE* stream,int phase=0) noexcept {
    if (!stream || at<int>(stream,0x68)!=phase || stream[0x6c] || stream[0x6d]) return 1;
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

// This comparison runs only in the post-bind wait with the game lock held.
// Let the engine finish the transition itself. Never touch its timer, handles,
// readiness flags or global background loading. New work still goes through
// the ordinary idle branch and all its independent validation.
extern "C" float suitWait(const BYTE* stream,float seconds) noexcept {
    constexpr float stock=120.f;
    const unsigned seq=state.ownBind.load();
    if (!seq || seq!=state.selections.load() || !settled() || state.publishing || !state.view.enabled ||
        !(seconds>=0.f && seconds<=stock)) return stock;
    auto& v=state.view;
    const auto now=GetTickCount64();
    auto ticket=state.ticket.load();
    const auto want=v.intent.load();
    const auto bound=state.bound.load();
    const auto next=state.request.load();
    const bool save=ticket && now<(ticket>>3) && (ticket&7)==unsigned(next) && next!=bound;
    const bool preview=want && ((want>>3)&3)==unsigned(View::costume) && now>=(want>>5) &&
        want!=v.tried.load() && (want&7)!=GameView::code(v.shown());
    const bool restore=!want && !ticket && v.alternate && v.tried;
    if (!(save || preview || restore) || v.claim || v.recent(now,600)!=View::costume) return stock;
    if (checkStream(stream,3)) return stock;
    ++state.postCalls;
    state.postWaitMs=unsigned(seconds*1000.f);
    // Sam has no NPC part report. For him use the dual bind plus menu ticks.
    if ((!state.postSeen && v.shown()!=Figure::sam) || v.frames[1].load()-state.postFrames.load()<12 ||
        now<state.selectedAt.load()+850 || (seconds<.45f && now<state.selectedAt.load()+1800) ||
        state.ownBind!=seq ||
        state.publishing || v.intent!=want || state.ticket!=ticket) return stock;
    ++state.postReady;
    // The menu can pause world time even while the preview keeps rendering.
    return -1.f;
}

bool State::armRefresh(ULONGLONG now) noexcept {
    const auto target=request.load();
    if (!settled() || target==bound.load()) return false;
    ticket.store(((now+refreshWindow)<<3)|static_cast<unsigned>(target));
    return true;
}

// The editor publishes a ticket only after committing the profile. The game
// thread consumes it once, even on a failed check. Never write a fake type,
// release references, log to disk or wait for the editor under the game lock.
extern "C" bool shouldRefresh(const BYTE* stream) noexcept {
    if (state.publishing.load()) return false;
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
        // A postponed save must not lock all subsequent previews. A scene
        // claim pins the first actor to the live field unit in chooseBody.
        if (!settled()) return false;
        const unsigned guard=checkStream(stream);
        if (v.intent.load()!=want || state.ticket.load() || state.publishing.load()) return false;
        v.tried=want;
        if (guard) {v.refused=guard;return false;}
        v.claim=want?want:state.request.load()!=state.bound.load()?GameView::restoreOnly:0;
        if (state.publishing.load() || state.ticket.load() || v.intent.load()!=want) {
            v.claim=0;return false;
        }
        state.ownNext.store(state.selections.load()+1);
        state.issuedFor.store(state.selections.load()+1);
        return true;
    }
    const auto target=state.request.load();
    unsigned reason=GetTickCount64()>=(ticket>>3)?9u:
        !settled() || (ticket&7)!=static_cast<unsigned>(target) || target==state.bound.load()?10u:
        checkStream(stream);
    if (!state.ticket.compare_exchange_strong(ticket,0)) return false;
    if (reason) {state.declined.store(reason);return false;}
    // This refresh will restore both actors. Never issue a competing
    // scene restore between accepting the save and binding its first unit.
    state.view.claim=0;
    if (!state.view.intent.load()) state.view.tried=0;
    state.ownNext.store(state.selections.load()+1);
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

// Separate variant 43774 owns both the original and a complete, dressed
// alternate unit. Never reuse the room's live skeleton or its part table.
static bool swimLayout(const BYTE* art) noexcept {
    if (!art || at<int>(art,0x88)!=44) return false;
    const auto keys=at<const DWORD*>(art,0x90);
    return keys && keys[0]==0x3695aafb && keys[1]==0x64658de4 && keys[3]==0x14e3a140 &&
        keys[6]==0x75aaaebe && keys[7]==0x1e42aa9b && keys[8]==0x7b853be6 &&
        keys[26]==0x6f02f3f9 && keys[27]==0x61d42441 && keys[28]==0x07290984 &&
        keys[29]==0x29c63061;
}
static BYTE* showerBody(BYTE* original,const BYTE* variant,bool fromRoom) noexcept {
    auto& room=state.room;
    const auto finish=[&](BYTE* unit,unsigned guard){
        if (guard || !room.showerActive.load()) room.fade.reset();
        room.showerGuard=guard;room.showerSeen=0;room.showerActive=guard==0;
        room.waterHair=0;
        ++room.showers;
        return unit;
    };
    if (!fromRoom || !state.enabled || !room.enabled || !room.swim ||
        state.request.load()!=Figure::fragile) return finish(original,1);
    if (!original || !variant || variant[0x20]!=5 || at<int>(variant,0x28)!=2)
        return finish(original,2);
    auto units=at<BYTE* const*>(variant,0x30);
    if (!units || units[0]!=original || at<DWORD>(original,0x20)!=0x397d961c ||
        at<int>(original,0x38)!=0) return finish(original,3);
    const auto art=at<const BYTE*>(original,0x28);
    const auto keys=art && at<int>(art,0x88)==84?at<const DWORD*>(art,0x90):nullptr;
    if (!keys || keys[0]!=0x06f5a578 || keys[3]!=0x1e42aa9b || keys[83]!=0x6b34cea0)
        return finish(original,4);
    const auto alt=units[1];
    if (!alt || at<DWORD>(alt,0x20)!=0x250b839f || at<int>(alt,0x38)!=0 ||
        !swimLayout(at<const BYTE*>(alt,0x28))) return finish(original,5);
    return finish(alt,0);
}
// Called after DS2 resolved a real Body. DS2 keeps the original type and
// stream handles. A standalone type 5 request must always keep its original.
extern "C" BYTE* chooseBody(BYTE* original,const BYTE* variant,unsigned type) noexcept {
    if (!state.combined) return original;
    const auto sceneClaim=state.view.claim.load();
    // A save has priority over an earlier preview callback. A claim pins
    // the field only while it still owns the current preview or its restore.
    const bool previewOnly=sceneClaim && !state.publishing.load() && !state.ticket.load() &&
        (sceneClaim==GameView::restoreOnly || sceneClaim==state.view.intent.load());
    if (!previewOnly || type!=0) state.ticket.store(0);
    if (!previewOnly || sceneClaim==GameView::restoreOnly) state.view.claim=0;
    if (state.view.alternate.exchange(0)) ++state.view.returned;
    const bool fromRoom=state.room.swim && state.room.active.load()==Figure::fragile &&
                        state.room.guard.load()==0 && (state.room.observed.load()&1u)!=0 &&
                        !state.room.mismatch.load();
    if (type!=5 && state.room.showerActive.exchange(false)) state.room.fade.reset();
    if (state.room.enabled && type!=2) state.room.active=Figure::sam;
    if (type!=0 || !original || !variant) {
        state.ownNext=0;state.ownBind=0;
        state.view.claim=0;
        if (type==5 && state.room.swim)
            return showerBody(original,variant,fromRoom || state.room.showerActive.load());
        return type==2 && state.room.enabled?roomBody(original,variant):original;
    }
    auto units=suitUnits(variant);
    if (!units || units[0]!=original) {
        state.view.claim=0;
        ++state.rejected;
        return original;
    }
    const auto pick=previewOnly?state.bound.load():state.request.load(std::memory_order_acquire);
    const bool same=pick==state.bound.load() && state.selections.load() && state.lastType[0]==0 && state.lastType[1]==0;
    const unsigned index=unitIndex(pick);
    state.selectedAt.store(GetTickCount64());
    state.bound.store(pick);
    state.waiting.store(!same && pick!=Figure::sam);
    const unsigned seq=state.selections.fetch_add(1,std::memory_order_release)+1;
    state.ownBind=0;
    if (state.ownNext.exchange(0)==seq && state.view.enabled) {
        state.postFrames=state.view.frames[1].load();
        state.postSeen=false;
        state.ownBind=seq;
    }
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
    // 39987:1455 has 53 controllers, but 17,18,30,33,45 are grouping
    // nodes. Only the 48 mesh or physics entries receive model indices.
    if (!art || !model || at<BYTE*>(model,0x48)!=owner || !at<BYTE*>(model,0x60) ||
        at<int>(art,0x50)!=164 || at<int>(model,0x58)!=48) return;
    auto data=at<const BYTE*>(art,0x30);
    auto table=at<BYTE*>(art,0x58);
    if (!data || !table || at<int>(data,0x88)!=164) return;
    auto keys=at<const DWORD*>(data,0x90);
    auto root=table+18*0x30;
    if (!keys || keys[17]!=0x7b853be6 || keys[18]!=0x0c496803 || keys[19]!=0x6d95b8dd ||
        at<BYTE*>(root,8)!=owner || at<BYTE*>(root,0x10) || !root[0x2c] || !root[0x2d]) return;
    // Two grouping nodes precede the feet. The native setter accepts the
    // controller itself, so only the model index check uses the offset.
    constexpr DWORD feet[]{0x4ecb5641,0x75fafed9,0x49dc8691,0x72ed2e09};
    for (int i=0;i<4;++i) {
        auto c=table+(24+i)*0x30;
        auto node=at<const BYTE*>(c,0);
        if (keys[24+i]!=feet[i] || !node || at<DWORD>(node,0xd0)!=feet[i] ||
            at<BYTE*>(c,8)!=owner || at<BYTE*>(c,0x10)!=root || at<int>(c,0x18) ||
            at<int>(c,0x28)!=22+i || c[0x2c] || c[0x2d]) return;
    }
    state.native.begin(model,1);
    state.native.part(table+24*0x30,1);
    state.native.part(table+27*0x30,1);
    state.native.end(model);
    v.samFeet.store(table[24*0x30+0x2d] && table[27*0x30+0x2d]?1u:2u);
}
}
// Steam 1.10.89.0, ea8660 adds/removes the "Rain" request after DS2's
// exposure / shelter delay. An animation latch (+2e98) can outlive it.
// Read the bounded list on the owning component's update thread only.
static Bits followHood(const BYTE* component,bool bandit,Bits requested) noexcept {
    const auto phase=at<unsigned>(component,0x2d08);
    const auto next=at<unsigned>(component,0x2d0c);
    const auto raised=at<BYTE>(component,0x2e98);
    const auto type=at<BYTE>(component,0x2d02);
    const auto count=at<unsigned>(component,0x2d10);
    const auto blocked=at<unsigned>(component,0x2d30);
    bool known=type==0 && phase<=3 && next<=3 && raised<=1 && count<=64 && blocked<=64;
    bool rain=false;
    if (known && count) {
        const auto list=at<const DWORD*>(component,0x2d18);
        const auto capacity=at<unsigned>(component,0x2d14);
        known=list && !(uintptr_t(list)&3) && count<=capacity && capacity<=1024;
        if (known) for (unsigned i=0;i<count;++i)
            if (list[i]==0x3d517664) {rain=true;break;}
    }
    const bool up=rain && !blocked;
    const unsigned trace=known?0x80000000u|phase|(next<<2)|(raised<<4)|(unsigned(rain)<<5)|
        (count<<6)|(blocked<<13):1u;
    state.hoodTrace[bandit].store(trace,std::memory_order_relaxed);
    state.hoodState[bandit].store(!known?3u:up?2u:1u,std::memory_order_relaxed);
    if (!known || up) return requested;
    return bandit?(requested&~armor::hoodSet)|armor::collar:(requested&~hood)|foldedHood;
}

// The nine native children keep their individual equipment requests. Only
// change the private meshless parent. Validate every recursive edge first.
static unsigned syncSkeleton(const Body& b,BYTE* table,bool allow) {
    constexpr int n=int(std::size(exoKeys));
    const int first=exoStart(b.bandit),slot=b.bandit?68:36;
    auto gate=table+slot*0x30;
    auto node=at<const BYTE*>(gate,0);
    if (b.names[slot]!=privateKey(exoKeys[0]) || !node || at<DWORD>(node,0xd0)!=b.names[slot] ||
        at<BYTE*>(gate,8)!=b.owner || at<BYTE*>(gate,0x10) || at<int>(gate,0x28)>=0 ||
        gate[0x2c]>1 || gate[0x2d]>1) return 1;
    auto links=at<BYTE* const*>(gate,0x20);
    if (at<int>(gate,0x18)!=n || !links) return 2;
    auto firstChild=table+first*0x30;
    auto owner=at<BYTE*>(firstChild,8);
    if (!owner || owner==b.owner) return 3;
    auto model=at<BYTE*>(owner,0xc8);
    if (!model || at<BYTE*>(model,0x48)!=owner || !at<BYTE*>(model,0x60)) return 4;
    const int count=at<int>(model,0x58);
    if (count<n || count>1024) return 4;
    unsigned requested=0,shown=0;
    int meshes[n]{};
    for (int i=0;i<n;++i) {
        auto part=firstChild+i*0x30;
        auto resource=at<const BYTE*>(part,0);
        if (!resource || b.names[first+i]!=exoKeys[i] || at<DWORD>(resource,0xd0)!=exoKeys[i] ||
            at<BYTE*>(part,8)!=owner || at<BYTE*>(part,0x10)!=gate ||
            at<int>(part,0x18) || part[0x2c]>1 || part[0x2d]>1) return 5;
        int j=0;
        while (j<n && links[j]!=part) ++j;
        if (j==n) return 6;
        const auto mesh=meshes[i]=at<int>(part,0x28);
        if (mesh<0 || mesh>=count) return 7;
        for (int k=0;k<i;++k) if (meshes[k]==mesh) return 7;
        requested|=unsigned(part[0x2c])<<i;
        shown|=unsigned(part[0x2d])<<i;
    }
    if (gate[0x2c]!=BYTE(allow) || gate[0x2d]!=BYTE(allow) || shown!=(allow?requested:0u)) {
        state.native.begin(model,1);
        // A show pass skips unrequested children. Clear stale ones first.
        if (allow && (shown&~requested)) state.native.part(gate,0);
        state.native.part(gate,BYTE(allow));
        state.native.end(model);
        shown=0;
        for (int i=0;i<n;++i) shown|=unsigned(firstChild[i*0x30+0x2d])<<i;
    }
    return 0x80000000u|(unsigned(allow)<<18)|(requested<<9)|shown;
}
// Normal rain hoods on Steam 1.10.89.0 use ClothA, animation slot 1.
// DS2 drives the clip, the warning and the pneumatic sounds. Only show
// the rebound NPC fabric between the two original NPC poses.
static unsigned animatedHood(const Body& b,const BYTE* component,BYTE* table,
                             bool automatic,Bits& look) {
    const int slot=b.bandit?16:11;
    auto gate=table+slot*0x30;
    const auto parent=at<const BYTE*>(gate,0);
    if (b.names[slot]!=privateKey(rainKeys[8]) || !parent || at<DWORD>(parent,0xd0)!=b.names[slot] ||
        at<BYTE*>(gate,8)!=b.owner || at<BYTE*>(gate,0x10) || at<int>(gate,0x28)>=0 ||
        gate[0x2c]>1 || gate[0x2d]>1) return 1;

    const auto phase=at<unsigned>(component,0x2d08);
    const auto step=at<unsigned>(component,0x2d44);
    const Bits up=b.bandit?armor::hoodSet:hood,down=b.bandit?armor::collar:foldedHood;
    const int baseIndex=suitCount(b.bandit)-10;
    auto clothParts=table+baseIndex*0x30;
    const bool opening=phase==1;
    bool moving=false,preparing=false;
    unsigned stage=automatic && (opening || phase==3)?6u:0u;
    if (automatic && (opening || phase==3) && at<unsigned>(component,0x2d0c)==phase &&
        at<BYTE>(component,0x2d02)==0 && at<BYTE>(component,0x2d52)==1 &&
        at<int>(b.art,0x88)==4) {
        const auto slots=at<const BYTE* const*>(b.art,0x90);
        const auto animator=slots?slots[1]:nullptr;
        const auto clip=at<const BYTE*>(component,opening?0x2d60:0x2d70);
        stage=7;
        if (animator && clip && at<BYTE>(animator,0x188)==1) {
            stage=1;
            // A native warning precedes both moves by 1.5 seconds. Keep
            // the starting pose, bounded even if playback stalls.
            const float delay=at<float>(component,0x2d40);
            const float elapsed=at<float>(component,0x2d4c);
            preparing=step<=1 && delay>=0 && delay<1.8f;
            moving=step==2 && at<const BYTE*>(animator,0x130)==clip && animator[0x148]==1 &&
                   elapsed>=0 && elapsed<0.85f && delay>=0 && delay<2.65f;
            if (step==2 && !moving && animator[0x148]==1) stage=8;
            if (preparing) stage=2;
            if (moving) stage=opening?3:4;
        }
    }
    // Validate every edge of the graph traversed by the native setter.
    // The four top-level parts share a private meshless parent.
    constexpr int parents[]={-1,0,-1,2,2,-1,5,5,-1,8};
    const auto owner=at<BYTE*>(clothParts,8);
    if (!owner || owner==b.owner) return 2;
    const auto model=at<BYTE*>(owner,0xc8);
    if (!model || at<BYTE*>(model,0x48)!=owner || !at<BYTE*>(model,0x60)) return 3;
    const int count=at<int>(model,0x58);
    if (count<10 || count>1024) return 3;
    int meshes[10]{};
    unsigned shown=0;
    for (int i=0;i<10;++i) {
        auto ctl=clothParts+i*0x30;
        const auto node=at<const BYTE*>(ctl,0);
        if (!node || b.names[baseIndex+i]!=rainKeys[i] || at<DWORD>(node,0xd0)!=rainKeys[i] ||
            at<BYTE*>(ctl,8)!=owner || ctl[0x2c]>1 || ctl[0x2d]>1) return 4;
        const int mesh=meshes[i]=at<int>(ctl,0x28);
        if (mesh<0 || mesh>=count) return 5;
        for (int j=0;j<i;++j) if (meshes[j]==mesh) return 5;
        const int p=parents[i];
        const auto root=p<0?gate:clothParts+p*0x30;
        const int n=p<0?4:p==2 || p==5?2:1;
        const auto children=at<BYTE* const*>(root,0x20);
        if (at<BYTE*>(ctl,0x10)!=root || at<int>(root,0x18)!=n ||
            !children || (p>=0 && at<int>(ctl,0x18))) return 6;
        int j=0;
        while (j<n && children[j]!=ctl) ++j;
        if (j==n) return 6;
        shown|=unsigned(ctl[0x2d])<<i;
    }
    if (gate[0x2c]!=BYTE(moving) || gate[0x2d]!=BYTE(moving) || shown!=(moving?1u:0u)) {
        state.native.begin(model,1);
        if (gate[0x2c] || gate[0x2d] || shown) state.native.part(gate,0);
        if (moving) {
            // Sam's trim is a default-on child of the animated surface.
            for (const int i:{1,2,5,8}) if (clothParts[i*0x30+0x2c]) state.native.part(clothParts+i*0x30,0);
            if (!clothParts[0x2c]) state.native.part(clothParts,1);
            state.native.part(gate,1);
            if (!clothParts[0x2d] || clothParts[0x30+0x2d]) {
                state.native.part(gate,0);moving=false;stage=5;
            }
        }
        state.native.end(model);
    }
    if (moving) look&=~(up|down);
    else if (preparing) look=(look&~(up|down))|(opening?down:up);
    return 0x80000000u|stage;
}

// Same live handle checks as SequenceComponent::IsOverridingCamera.
// Read only inside DS2 callbacks, never from the window thread.
static DWORD showerKey(const BYTE* sequence,int& length) noexcept {
    auto parent=at<const BYTE*>(sequence,0x468);
    auto handle=at<const BYTE*>(parent?parent-0x20:sequence,0x68);
    if (!handle || !(at<Bits>(handle,8)&(Bits{1}<<59))) return 0;
    auto entry=at<const BYTE*>(handle,0);
    auto resource=entry?at<const BYTE*>(entry,0x20):nullptr;
    if (!resource) return 0;
    length=at<int>(resource,0x100);
    return at<DWORD>(resource,0xb8);
}

// DS2 calls this check on an active SkipSequenceEvent after its own eligibility
// checks. Returning true uses the same per-event completion path that the game
// uses to continue a skip. Never stop a sequence, queue a global skip or send keys.
bool onShowerSkip(BYTE* event) {
    auto& room=state.room;
    if (room.continueSkip(event)) return true;
    if (!room.quickShower || !room.swim || !room.enabled || !room.showerActive.load() ||
        !state.enabled || state.request.load()!=Figure::fragile || room.showerGuard.load() ||
        !room.showerSeen.load() || !room.fade.coveredVisit.load()) return false;
    const auto resource=at<const BYTE*>(event,0x38);
    const auto sequence=at<const BYTE*>(event,0x40);
    // All seven stock shower events span the whole shot, use EndOfSequence,
    // allow continued skipping and fade to black without a loading screen.
    if (!resource || !sequence || at<int>(resource,0x20)!=0 || resource[0x30]!=1 ||
        at<int>(resource,0x34)!=0 || resource[0x38] || resource[0x39] ||
        resource[0x40]!=1 || resource[0x41]!=1 || sequence[0x338]) return false;
    int length=0;
    const auto key=showerKey(sequence,length);
    const int frame=at<int>(sequence,0x34c);
    if (length!=at<int>(resource,0x28) || frame>=at<int>(sequence,0x33c) ||
        !room.fade.shorten(key,length,frame,GetTickCount64())) return false;
    room.quickFrame.store(unsigned(frame));
    ++room.quickRequests;
    return true;
}

static void observeShower(const BYTE* sequence,const BYTE* wetBinding,ULONGLONG now) noexcept {
    int length=0;
    DWORD key=sequence?showerKey(sequence,length):0;
    const int current=sequence?at<int>(sequence,0x34c):-1;
    if (state.room.traceShower)
        diag::publish(state.room.showers.load(),key,length,current,now,wetBinding!=nullptr);
    // The linked sequence can expose a parent resource during startup.
    // Only actor 2816:50 belongs to the hands take. Check its full UUID
    // as well as its duration since 2816:47 also runs for 765 frames.
    if (!ShowerFade::mainShot(key,length) && wetBinding) {
        constexpr BYTE actorId[]={0x5e,0xc6,0x4a,0x26,0xee,0xfe,0x49,0x98,0xa4,0x72,0xc5,0xfa,0x5d,0x7f,0x32,0x7a};
        auto resource=at<const BYTE*>(wetBinding,0x38);
        if (resource && at<int>(resource,0x28)==765 && !std::memcmp(resource+0x10,actorId,sizeof actorId)) {
            key=ShowerFade::hands;length=765;
        }
    }
    state.room.fade.observe(key,length,current,now,wetBinding!=nullptr);
}
// 2816:25 spawns the separate wet hair model 2817:10 for the shower.
// At this call site DS2 has resolved the entity for the sequence. Work
// only on its own live controllers. Never cache the actor or change the
// streaming resource, which two other scene groups can also reference.
void onActorBind(BYTE* instance,BYTE* actor) {
    auto& room=state.room;
    room.bindActor(instance,actor);
    if (!actor || !instance || !room.swim || !room.showerActive.load() ||
        !state.enabled || state.request.load()!=Figure::fragile ||
        at<const BYTE*>(instance,0x50)!=actor+0x20) return;
    auto art=at<const BYTE*>(actor,0xd8);
    auto res=art?at<const BYTE*>(art,0x30):nullptr;
    if (!res || at<int>(res,0x88)!=5) return;
    const auto keys=at<const DWORD*>(res,0x90);
    constexpr DWORD wet[]={0x14e3a140,0x338b09cc,0x0fad7184,0x017c9149,0x548e8163};
    if (!keys || std::memcmp(keys,wet,sizeof(wet))) return;
    room.waterHair=3;
    if (at<int>(art,0x50)!=5 || !state.native.begin || !state.native.end || !state.native.part) return;
    const auto table=at<BYTE*>(art,0x58);
    const auto model=at<BYTE*>(actor,0xc8);
    if (!table || !model || at<BYTE*>(model,0x48)!=actor || !at<BYTE*>(model,0x60)) return;
    const int count=at<int>(model,0x58);
    if (count<5 || count>1024) return;
    room.waterHair=4;
    const auto links=at<BYTE* const*>(table,0x20);
    if (!links) return;
    unsigned seen=0;
    for (int i=0;i<5;++i) {
        auto row=table+i*0x30;
        const auto part=at<const BYTE*>(row,0);
        const int index=at<int>(row,0x28);
        if (!part || at<DWORD>(part,0xd0)!=wet[i] || at<BYTE*>(row,8)!=actor ||
            at<BYTE*>(row,0x10)!=(i?table:nullptr) || at<int>(row,0x18)!=(i?0:4) ||
            index<0 || index>=count) return;
        if (i) for (int k=1;k<5;++k) if (links[i-1]==table+k*0x30) seen|=1u<<k;
    }
    if (seen!=30 || !room.showerActive.load() || state.request.load()!=Figure::fragile) return;
    observeShower(at<const BYTE*>(instance,0x40),instance,GetTickCount64());
    state.native.begin(model,1);
    state.native.part(table,0);
    state.native.end(model);
    room.waterHair=9;
}

void onModel(BYTE* component) {
    state.native.step(component);
    const auto now=GetTickCount64(),last=state.lastUpdate.exchange(now);
    if (last && now>last+250) state.gap.store(now-last);
    state.updates.fetch_add(1,std::memory_order_relaxed);
    const auto b=identify(component);
    state.porterActive.store(b.art!=nullptr,std::memory_order_relaxed);
    if (state.room.showerActive.load() && component && component[0x50]==5) {
        auto owner=at<BYTE*>(component,0x48);
        const auto art=owner?at<const BYTE*>(owner,0xd8):nullptr;
        if (state.enabled && state.room.swim && state.request.load()==Figure::fragile &&
            art && swimLayout(at<const BYTE*>(art,0x30))) {
            state.room.showerSeen=1;
            auto& room=state.room;
            if (room.sequenceType && state.cylinder.lookup && room.fade.opacity.load()<255) {
                auto link=state.cylinder.lookup(owner+0xa0,room.sequenceType);
                if (link && at<const BYTE*>(link,0x48)==owner)
                    observeShower(at<const BYTE*>(link,0x50),nullptr,now);
            }
            unsigned waiting=0;
            state.room.waterHair.compare_exchange_strong(waiting,1);
        }
        return;
    }
    if (!b.art) {previewSamFeet(component);return;}
    state.recognized.fetch_add(1,std::memory_order_relaxed);
    // Observation only. A tick is not evidence a frame was presented.
    const bool inScene=state.sceneClass && at<uintptr_t>(b.owner,0)==state.sceneClass;
    if (inScene)
        state.sceneTicks.fetch_add(1,std::memory_order_relaxed);
    else state.otherTicks.fetch_add(1,std::memory_order_relaxed);
    // The two model controllers are bound sequentially. Read this actor's
    // own DSPlayerModelControlComponent type, not the last global route.
    const bool room=state.room.matches(b.figure()) && component[0x50]==2;
    const auto sceneDraft=inScene && !room?state.view.current(b.figure()):0;
    const auto field=state.appearance(b.figure());
    const auto requested=room?roomOutfit(b.figure(),field):sceneDraft?(sceneDraft&GameView::valueMask):field;
    auto resolved=!room && !inScene && !b.fragile?
        state.worn[b.wearIndex()].apply(requested,state.selections.load(),b.soldier):requested;
    if (!inScene && state.combined && state.sceneClass && !b.fragile && !b.soldier && !b.vest &&
        (resolved&autoHood) && (resolved&(b.bandit?armor::hoodSet:hood)))
        resolved=followHood(component,b.bandit,resolved);
    auto model=at<BYTE*>(b.owner,0xc8);
    auto table=at<BYTE*>(b.art,0x58);
    if (!model || at<BYTE*>(model,0x48)!=b.owner || !table ||
        (b.soldier?at<int>(b.art,0x50)!=infantry::count:b.fragile?at<int>(b.art,0x50)!=79:b.powered?
            at<int>(b.art,0x50)!=suitCount(b.bandit):at<int>(b.art,0x50)<exoStart(b.bandit)) || !at<BYTE*>(model,0x60)) {
        mark(state.issues,1);return;
    }
    const auto count=at<int>(model,0x58);
    if (count<1 || count>1024) {mark(state.issues,2);return;}
    auto look=resolved;
    // Two passes avoid partially applying a selection to a loading model.
    const auto active=b.soldier?soldierParts:b.fragile?fragileParts:b.bandit?banditParts:parts;
    const auto visible=[&](const Part& p){return b.soldier?infantry::visible(p.slot,look):b.fragile?storyVisible(p,look,room):desired(p,look,b.bandit);};
    const auto affected=[&](const Part& p) -> Bits {
        if (b.soldier) return p.flag;
        if (!b.fragile) return controls(p,b.bandit);
        if (p.slot==6 || p.slot==14) return story::bareHands|story::altSkin;
        if (p.slot==13 || p.slot==32) return story::bracelet|story::bareHands;
        if (p.slot==2 || p.slot==8) return story::relaxed|story::hideCollar;
        return p.flag;
    };
    const size_t size=b.soldier?std::size(soldierParts):b.fragile?std::size(fragileParts):b.bandit?std::size(banditParts):std::size(parts);
    static_assert(std::size(soldierParts)<=std::size(banditParts));
    BYTE* todo[std::size(banditParts)]{};
    Bits diffs=0;
    // The stock 54084 variants pair the facial balaclava with removal
    // of 49/54/59. Its controller belongs to the facial cover model.
    BYTE* cover=nullptr;BYTE* faceModel=nullptr;
    unsigned faceCheck=1;
    const int faceBase=b.powered?90:81,maskSlot=faceBase+3;
    if (b.bandit && at<int>(b.art,0x50)==(b.powered?suitCount(true):95) && b.names[maskSlot]==0x73e4ac5c && b.names[faceBase]==0x29c63061) {
        faceCheck=2;
        auto candidate=table+maskSlot*0x30;
        auto parent=table+faceBase*0x30;
        auto node=at<BYTE*>(candidate,0);
        auto owner=at<BYTE*>(candidate,8);
        if (node && at<DWORD>(node,0xd0)==b.names[maskSlot] && owner && owner==at<BYTE*>(parent,8)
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
    if (b.bandit && (!cover || !at<BYTE*>(table+faceBase*0x30,0x2d))) look|=armor::respirator;
    for (size_t i=0;i<size;++i) {
        const auto& p=active[i];
        const DWORD key=b.vest?p.vestKey:b.powered?privateKey(p.hoodKey):p.hoodKey;
        if (!key) continue;
        auto ctl=table+p.slot*0x30;
        const auto resource=at<BYTE*>(ctl,0);
        if (b.names[p.slot]!=key || !resource || at<DWORD>(resource,0xd0)!=key) {
            mark(state.issues,4);return;
        }
        const bool cord=b.fragile && p.slot==11;
        const bool dry=b.fragile && p.slot==3;
        if (at<BYTE*>(ctl,8)!=b.owner || at<BYTE*>(ctl,0x10) || at<int>(ctl,0x18)!=(dry?2:cord?1:0)) {
            mark(state.issues,8);return;
        }
        const int mesh=at<int>(ctl,0x28);
        if (mesh<0 || mesh>=count) {mark(state.issues,16);return;}
        if (dry) {
            auto links=at<BYTE* const*>(ctl,0x20);
            if (!links || links[0]==links[1]) {mark(state.issues,8);return;}
            for (int k=0;k<2;++k) {
                auto child=links[k];
                const DWORD name=child==table+4*0x30?0x2715b201:child==table+5*0x30?0x003fc664:0;
                if (!name || !at<const BYTE*>(child,0) || at<DWORD>(at<const BYTE*>(child,0),0xd0)!=name ||
                    at<BYTE*>(child,8)!=b.owner || at<BYTE*>(child,0x10)!=ctl || at<int>(child,0x18) ||
                    at<int>(child,0x28)<0 || at<int>(child,0x28)>=count) {mark(state.issues,8);return;}
            }
        }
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
    }
    // No visibility calls until the whole main model has been checked.
    const bool coatModel=b.powered && b.figure()==Figure::porter && !b.vest;
    CoatExchange coat;
    if (coatModel && !coat.inspect(b,table,count)) {
        mark(state.issues,8);
        if (sceneDraft) state.view.failures.store(raincoat);
        return;
    }
    const bool coatFailed=coatModel?!coat.apply(model,look):
        b.figure()==Figure::porter && (look&raincoat);
    if (coatFailed) {
        // Use the geometry that survived a refused write to choose straps.
        // A missing optional bag must not put the jacket's sleeves on top.
        if (coatModel && !coat.node[0][0x2d]) look|=raincoat;
        else look&=~raincoat;
    }
    if (b.powered) {
        const bool automatic=!inScene && state.sceneClass && !b.vest && (requested&autoHood) &&
            (requested&(b.bandit?armor::hoodSet:hood)) && state.hoodState[b.bandit]!=3;
        const auto status=animatedHood(b,component,table,automatic,resolved);
        const Bits hoodParts=b.bandit?armor::hoodSet|armor::collar:hood|foldedHood;
        const Bits headParts=hoodParts|(b.bandit?armor::helmet:headset);
        resolved=equipment::duringMotion(resolved,b.bandit,status);
        look=(look&~headParts)|(resolved&headParts);
        if (!inScene) state.hoodMotion[b.bandit].store(status,std::memory_order_relaxed);
    }
    for (size_t i=0;i<size;++i) {
        const auto& p=active[i];
        if (b.vest && !p.vestKey) continue;
        auto ctl=table+p.slot*0x30;
        const bool cord=b.fragile && p.slot==11;
        // A fresh instance can still show the pendant although its parent is
        // hidden. Reapply the parent once in this case, never write the child.
        const bool stalePendant=cord && !visible(p) && at<BYTE>(table+12*0x30,0x2d);
        const bool strayHair=b.fragile && p.slot==3 && !visible(p) &&
            (table[4*0x30+0x2d] || table[5*0x30+0x2d]);
        if (strayHair || stalePendant || at<BYTE>(ctl,0x2c)!=static_cast<BYTE>(visible(p))) {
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
    if (!room && state.combined && state.bound.load()==b.figure() &&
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
    if (b.powered) {
        const bool allow=!room && ((inScene && !sceneDraft) || !(look&exo));
        state.exoCover[inScene][b.bandit].store(syncSkeleton(b,table,allow),std::memory_order_relaxed);
    }
    // Read back the effective controller bit. This is not a pixel test.
    if (b.bandit && (look&armor::respirator)) setCover(0);
    Bits failures=(resolved^look)|(coatFailed?raincoat:0);
    if (!b.fragile && !b.soldier) {
        const auto pair=faceIndex(look);
        const auto status=selectFace(table,b.names,b.bandit,at<int>(b.art,0x50),pair,!b.bandit && (look&splitEyes));
        state.pairReport[inScene].store((b.bandit?0x200:0x100)|((pair+1)<<4)|status,std::memory_order_relaxed);
        if (!b.bandit && (status>=9 || ((look&splitEyes) && status!=1))) failures|=splitEyes;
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
    if (room) {
        if (failures) mark(state.room.mismatch,failures);
        const unsigned flag=inScene?2u:1u;
        if (!(state.room.observed.load()&flag)) state.room.observed.fetch_or(flag);
        return;
    }
    if (inScene && !failures && state.ownBind && state.view.shown()==b.figure()) state.postSeen=true;
    if (sceneDraft) {
        state.view.latest.store(requested);
        if (!failures) {
            state.view.observedBody.store(GameView::code(b.figure()));
        }
        state.view.failures.store(failures);
        ++state.view.updates;
        return;
    }
    // Read-only diagnostics. The preview can change the binding before the
    // game has provided the next field model. Label samples by actual owner.
    if (b.fragile && b.names[4]==0x2715b201 && b.names[5]==0x003fc664 &&
        b.names[65]==0x14aaa35d && b.names[66]==0x2178f8ec) {
        unsigned hair=0;
        constexpr unsigned slots[]={3,4,5,65,66,62,63,61}; // Stock, face, wet, nape detail.
        for (unsigned i=0;i<std::size(slots);++i) {
            const BYTE* h=table+slots[i]*0x30;
            if (at<BYTE>(h,0x2c)) hair|=1u<<i;
            if (at<BYTE>(h,0x2d)) hair|=256u<<i;
        }
        state.hairState.store(0x10000u|hair,std::memory_order_relaxed);
    }
    state.sampledFigure.store(b.figure(),std::memory_order_relaxed);
    state.observed.store(requested,std::memory_order_relaxed);
    state.mismatch.store(failures,std::memory_order_relaxed);
    state.samples.fetch_add(1,std::memory_order_release);
}
}
