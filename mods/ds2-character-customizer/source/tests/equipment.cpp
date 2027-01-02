#include "editor.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

using namespace wardrobe;
namespace fs=std::filesystem;
namespace {
#define CHECK(expr) do {if (!(expr)) {std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#expr);std::exit(1);}} while(false)

void find(Session& s,Bits mask) {
    int found=0;
    for (int i=1;i<s.count();++i) if (s.entry(i).mask==mask) {
        s.current=i;
        ++found;
    }
    CHECK(found==1);
}

void matrix() {
    unsigned count=0,transitions=0;
    for (Bits bag:{Bits{},bagL,bagR}) for (Bits extra:{Bits{},vestRig,hips,hips|innerOnly,hips|outerOnly,
                                                 hips|vestRig,hips|vestRig|innerOnly,hips|vestRig|outerOnly})
    for (Bits head:{Bits{},hood,foldedHood,hood|autoHood})
    for (Bits hat:{Bits{},porterHat,headset,porterHat|headset})
    for (Bits waist:{Bits{},waistOn,waistOff}) for (bool exp:{true,false})
    for (Bits outfit:{Bits{},raincoat}) for (Bits mask:{Bits{},splitEyes}) for (unsigned pair=0;pair<6;++pair) {
        Session s;
        const Bits raw=gear|outfit|bag|extra|head|hat|waist|mask|faceBits(pair);
        s.draft.porter=raw;
        s.draft.porterExperimental=exp;
        const bool incompatible=(bag && (extra&vestRig)) || (bag==bagL && (extra&hips));
        CHECK(valid(s.draft)!=incompatible);
        if (incompatible) continue;
        ++count;
        auto b=s.draft.visual();
        const auto activeBag=outfit?bag&~bagL:bag;
        CHECK(b==(raw&~(outfit?bagL:0)));
        CHECK((GameView::encode(View::costume,s.draft)&GameView::valueMask)==b);
        auto seen=[&](unsigned i){return modelVisible(false,i,b);};
        const bool plates=waist==waistOn || (!waist && (activeBag || extra));
        CHECK(unsigned(seen(4))+unsigned(seen(57))+unsigned(seen(58))==unsigned(plates));
        CHECK(seen(4)==(plates && activeBag==bagL));
        CHECK(seen(57)==(plates && bag==bagR));
        CHECK(seen(58)==(plates && !activeBag));
        CHECK(seen(9)==(activeBag==bagL) && seen(10)==(!outfit && bag==bagR));
        CHECK(seen(17)==((extra&hips) && !(extra&innerOnly)));
        CHECK(seen(18)==((extra&hips) && !(extra&outerOnly)));
        CHECK(seen(37)==bool(hat&porterHat) && seen(38)==((hat&headset)&&!(head&hood)));
        for (int i=1;i<s.count();++i) for (int delta:{-1,1}) {
            auto trial=s;trial.current=i;
            const auto e=trial.entry(i);
            trial.change(delta);
            CHECK(valid(trial.draft) && trial.current<trial.count());
            CHECK(trial.draft.fragile==s.draft.fragile && trial.draft.soldier==s.draft.soldier);
            CHECK(trial.draft.bandit==s.draft.bandit && !trial.draft.banditExperimental);
            if (e.mask==raincoat) CHECK(trial.draft.porter==(raw^raincoat));
            if (e.field==Field::head) CHECK((trial.draft.porter&(porterHat|headset))==hat);
            if (e.field==Field::waist) CHECK(!((trial.draft.porter^raw)&~waistMode));
            if (e.field==Field::hipBags && (trial.draft.porter&hips)) CHECK(!(trial.draft.porter&bagL));
            if (e.field==Field::cargo) CHECK(bool(trial.draft.porter&shoulder)==bool(trial.draft.porter&arms));
            if (e.field!=Field::portrait) CHECK(faceIndex(trial.draft.porter)==pair);
            ++transitions;
        }
        const auto room=roomOutfit(Figure::porter,b|roomDetails|rack|arms|shoulder|legs);
        CHECK((room&gear)==gear && !(room&(rack|arms|legs|shoulder|headwear|autoHood)));
        CHECK(!(room&(hips|pouchMode)) && !modelVisible(false,17,room) && !modelVisible(false,18,room));
        CHECK((room&(bagL|bagR|vestRig|splitEyes|faceMask))==(activeBag|(extra&vestRig)|mask|faceBits(pair)));
        for (int slot:{4,57,58}) CHECK(modelVisible(false,slot,room)==seen(slot));
        CHECK(s.draft.visual()==b && s.draft.porter==raw);
        CHECK(roomOutfit(Figure::porter,b)==(gear|mask|faceBits(pair)));
    }
    CHECK(count==29952 && transitions==1857024);
    std::puts("PASS  Porter room hides hip pouches, same plates and untouched field look");
    std::printf("PASS %u Porter outfits, %u edits, at most one waist pair\n",count,transitions);
}

void controls() {
    state.scan.enabled=true;
    for (bool exp:{false,true}) for (bool coat:{false,true}) for (int dir:{1,-1}) {
        Session s;s.draft.porterExperimental=exp;
        if (coat) s.draft.porter|=raincoat;
        const auto baseline=s.draft.porter;
        find(s,scanner);
        constexpr Bits choices[]{0,npcHead,scanner};
        for (int n=0;n<=6;++n) {
            const auto choice=choices[(n*dir+6)%3];
            CHECK(s.draft.porter==(baseline|choice) && valid(s.draft));
            CHECK(s.draft.visual()==((baseline|choice)&~(coat?clips:Bits(0))));
            CHECK(!wcscmp(s.label(s.current),choice==scanner?L"Ausgeblendet":choice==npcHead?L"Porter (Test)":L"Wie im Spiel"));
            CHECK(!(roomOutfit(Figure::porter,s.draft.visual())&npcHead));
            s.change(dir);
        }
    }
    state.scan.enabled=false;
    Session fallback;fallback.draft.porter|=npcHead;find(fallback,scanner);
    CHECK(!wcscmp(fallback.label(fallback.current),L"Wie im Spiel"));
    fallback.change(1);CHECK(fallback.draft.porter==(standard|scanner));
    fallback.change(1);CHECK(fallback.draft.porter==standard);
    for (int dir:{1,-1}) {
        Session s;s.action('G');find(s,hips);
        const Bits values[]={0,hips,hips|innerOnly,hips|outerOnly};
        for (int i=0;i<5;++i) {
            CHECK(s.draft.porter==(gear|values[(dir*i+8)%4]));
            s.change(dir);
        }
    }
    for (int dir:{1,-1}) {
        Session s;s.draft.porter=(standard&~bagR)|bagL|autoHood;
        const auto prefs=s.draft.porter;
        find(s,raincoat);s.change(dir);
        CHECK(!(s.draft.visual()&(bagL|clips)) && (s.draft.visual()&autoHood));
        find(s,clips);s.change(dir);CHECK(s.draft.porter==(prefs|raincoat));
        find(s,raincoat);s.change(dir);CHECK(s.draft.porter==prefs && s.draft.visual()==prefs);
        s.change(dir);find(s,bagL|bagR);s.change(dir);
        CHECK((s.draft.visual()&(bagL|bagR))==bagR);
        s.change(dir);CHECK(!(s.draft.visual()&(bagL|bagR)));
        s.saved=s.draft;s.action('G');CHECK(s.draft.visual()==gear);
        s.action('R');CHECK(s.draft.visual()==standard);
        s.action('M');CHECK(s.draft.visual()&raincoat);
    }
    for (unsigned combo=0;combo<16;++combo) {
        const Bits raw=(combo&1?armor::harness:0)|(combo&2?armor::rearBag:0)|
                       (combo&4?armor::beltLeft:0)|(combo&8?armor::beltRight:0);
        Session s;s.draft.figure=Figure::bandit;s.draft.bandit=gear|raw;
        CHECK(s.draft.visual()==(gear|(combo?armor::rig:0)));
        CHECK(roomOutfit(Figure::bandit,s.draft.bandit|roomDetails|armor::plates)==s.draft.visual());
        s.current=7;s.change(1);
        CHECK(s.draft.experimental() && s.draft.visual()==(gear|raw));
        s.change(-1);CHECK(s.draft.bandit==(gear|raw));
        find(s,armor::rig);s.change(1);
        CHECK(s.draft.bandit==(gear|(combo?0:armor::rig)));
        s.change(-1);CHECK(s.draft.bandit==(gear|(combo?armor::rig:0)));
    }
    for (int dir:{-1,1}) for (bool exp:{false,true}) {
        Session s;s.draft.figure=Figure::bandit;s.draft.banditExperimental=exp;
        s.action('G');find(s,armor::helmet);s.change(dir);
        find(s,armor::hoodSet);
        for (int i=0;i<3;++i) {
            s.change(dir);
            CHECK(valid(s.draft) && (s.draft.bandit&armor::helmet));
            auto b=s.draft.visual();
            if (b&autoHood) {
                CHECK(!modelVisible(true,27,b) && (b&armor::helmet));
                CHECK(modelVisible(true,27,(b&~armor::hoodSet)|armor::collar));
            }
        }
        CHECK(s.draft.bandit==(gear|armor::helmet));
    }
    for (bool arm:{true,false}) for (bool fit:{true,false}) {
        Session s;s.draft.porter=gear|(arm?arms:0)|(fit?shoulder:0);
        find(s,arms|legs);
        for (int i=0;i<4;++i) {
            s.change(1);
            CHECK(bool(s.draft.porter&shoulder)==(arm==fit?bool(s.draft.porter&arms):fit));
        }
        find(s,shoulder);
        for (int i=0;i<3 && equipment::pinned(s.draft.porter);++i) s.change(1);
        CHECK(!equipment::pinned(s.draft.porter));
        for (int i=0;i<3;++i) s.change(1);
        CHECK(!equipment::pinned(s.draft.porter));
    }
    for (auto f:{Figure::sam,Figure::fragile,Figure::soldier})
        CHECK(roomOutfit(f,gear|roomDetails|story::wetHair)==baseOutfit(f,gear|roomDetails|story::wetHair));
    std::puts("PASS harness groups, old overrides, helmet first, both directions, private rooms");
}

void profiles() {
    auto path=fs::current_path()/("equipment-"+std::to_string(GetCurrentProcessId()));
    CHECK(fs::create_directory(path));
    const auto file=path/"profile.ini";
    // The public 1.1.0 writer used PorterEditor8 and stored no Soldier.
    // Exercise all four original actors, both experimental flags, each
    // face and both personal / original modes before writing a new profile.
    unsigned importedCount=0;
    for (auto actor:{Figure::sam,Figure::porter,Figure::bandit,Figure::fragile})
    for (unsigned flags=0;flags<8;++flags) for (unsigned faceNo=0;faceNo<6;++faceNo) {
        if (actor==Figure::sam && (flags&4)) continue;
        Looks source;
        source.figure=actor;source.preset=(flags&4)!=0;
        source.porterExperimental=(flags&1)!=0;source.banditExperimental=(flags&2)!=0;
        source.porter=standard|faceBits(faceNo)|autoHood|hips;
        source.bandit=(armor::initial&~armor::beltLeft)|faceBits(5-faceNo);
        source.fragile=story::initial|story::wetHair|story::bareHands|story::altSkin;
        char v8[256]{};
        sprintf_s(v8,"[PorterEditor8]\r\nCharacter=%s\r\nPorter=%016llX\r\nBandit=%016llX\r\n"
            "PorterExperimental=%u\r\nBanditExperimental=%u\r\nOriginal=%u\r\nFragile=%016llX\r\nBuild=1.1.0\r\n",
            name(actor),source.porter,source.bandit,flags&1,(flags>>1)&1,flags>>2,source.fragile);
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<v8;
        Looks user;
        CHECK(readLooks(file.c_str(),user) && user==source);
        auto expected=source;expected.figure=Figure::sam;expected.preset=false;
        CHECK(readStartup(file.c_str(),user) && user==expected);
        CHECK(readLooks(file.c_str(),user) && user==source);
        CHECK(saveLooks(file.c_str(),source) && readStartup(file.c_str(),user) && user==source);
        ++importedCount;
    }
    CHECK(importedCount==168);
    std::puts("PASS 168 public 1.1.0 profiles, all actors, experimental flags, faces, Sam upgrade and reload");
    Looks old;
    old.figure=Figure::soldier;old.soldier=infantry::variants[4]|gear;
    old.fragile=story::initial|story::wetHair|story::bareHands|story::altSkin;
    old.porter=(standard&~(hood|shoulder))|headset|hips|faceBits(4);
    old.bandit=(armor::initial&~armor::rearBag)|faceBits(5);
    auto v9=[&](const Looks& l) {
        char text[256]{};
        sprintf_s(text,"[PorterEditor9]\r\nCharacter=Soldier\r\nPorter=%016llX\r\nBandit=%016llX\r\n"
            "PorterExperimental=0\r\nBanditExperimental=0\r\nOriginal=0\r\n"
            "Fragile=%016llX\r\nSoldier=%016llX\r\nBuild=1.2.0.1\r\n",l.porter,l.bandit,l.fragile,l.soldier);
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<text;
    };
    Looks restored;
    v9(old);
    CHECK(readLooks(file.c_str(),restored) && restored==old);
    auto migrated=old;migrated.figure=Figure::sam;
    CHECK(readStartup(file.c_str(),restored) && restored==migrated);
    for (Bits illegal:{waistOn,waistOff,splitEyes,innerOnly,outerOnly,manualShoulders,roomDetails,hood,porterHat}) {
        auto bad=old;bad.porter|=illegal;v9(bad);
        CHECK(!readStartup(file.c_str(),restored) && restored==migrated);
    }
    for (Bits wrong:{waistMode,pouchMode,npcHead|scanner,bit(54),bit(63),hood|foldedHood}) {
        auto bad=old;bad.porter|=wrong;CHECK(!valid(bad));
    }
    Looks badPouch;badPouch.porter=gear|innerOnly;CHECK(!valid(badPouch));
    auto current=migrated;
    current.porter|=innerOnly|roomDetails|manualShoulders|splitEyes|waistOn|porterHat|hood|autoHood;
    current.bandit=(current.bandit&~armor::collar)|armor::helmet|armor::hoodSet|autoHood|roomDetails;
    current.figure=Figure::porter;
    CHECK(saveLooks(file.c_str(),current));
    {
        std::ifstream input(file,std::ios::binary);
        std::string v10{std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>()};
        input.close();v10.replace(13,2,"10");
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<v10;
        CHECK(readLooks(file.c_str(),restored) && restored==current);
        auto imported=current;imported.figure=Figure::sam;
        CHECK(readStartup(file.c_str(),restored) && restored==imported);
    }
    current.porter|=raincoat;
    CHECK(saveLooks(file.c_str(),current));
    {
        std::ifstream input(file,std::ios::binary);
        std::string v11{std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>()};
        input.close();v11.replace(13,2,"11");
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<v11;
        CHECK(readLooks(file.c_str(),restored) && restored==current);
        auto imported=current;imported.figure=Figure::sam;
        CHECK(readStartup(file.c_str(),restored) && restored==imported);
    }
    current.porter|=npcHead;
    for (auto f:{Figure::porter,Figure::bandit,Figure::fragile,Figure::soldier,Figure::sam}) {
        current.figure=f;
        CHECK(saveLooks(file.c_str(),current) && readStartup(file.c_str(),restored) && restored==current);
    }
    std::ifstream stream(file,std::ios::binary);
    std::string bytes{std::istreambuf_iterator<char>(stream),std::istreambuf_iterator<char>()};
    stream.close();
    CHECK(bytes.starts_with("[PorterEditor12]"));
    {
        HANDLE reader=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        CHECK(reader!=INVALID_HANDLE_VALUE);
        auto change=current;change.figure=Figure::bandit;
        CHECK(!saveLooks(file.c_str(),change));
        CHECK(CloseHandle(reader) && readLooks(file.c_str(),restored) && restored==current);
        for (const auto& child:fs::directory_iterator(path)) CHECK(child.path()==file);
    }
    for (size_t length=0;length<bytes.size();++length) {
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<bytes.substr(0,length);
        CHECK(!readStartup(file.c_str(),restored) && restored==current);
    }
    std::puts("PASS locked profile replacement preserves original, truncated profiles rejected at every byte");
    for (auto bad:{bytes.substr(0,bytes.size()-1),bytes+'X',std::string(bytes).replace(13,2,"10"),std::string(bytes).replace(13,2,"11"),std::string(bytes).replace(13,2,"13")}) {
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<bad;
        CHECK(!readLooks(file.c_str(),restored) && restored==current);
    }
    CHECK(fs::remove(file) && fs::remove(path));
    std::puts("PASS v9 import, Sam on upgrade, v11 coat import, v12 scanner all characters, legacy and malformed-record rejection");
}
}
int main() {
    matrix();
    controls();
    profiles();
}
