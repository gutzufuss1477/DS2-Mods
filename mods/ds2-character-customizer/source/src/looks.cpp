#include "editor.h"
#include <cstdio>
#include <cwchar>
#include <cstring>

namespace wardrobe {
namespace {
constexpr Bits test7Jacket=bit(28);
bool validOld(Bits b) {
    return !(b&~(gear|oldParts)) && (!(b&pod) || (b&pod)==pod) && !((b&bagL) && (b&(hips|bagR)));
}
int serialize(char (&buf)[256],const Looks& s,int version=12,const char* build=PORTER_PROFILE_BUILD) {
    char storyLine[104]{};
    if (version>=9) sprintf_s(storyLine,"Fragile=%016llX\r\nSoldier=%016llX\r\nBuild=%s\r\n",s.fragile,s.soldier,build);
    else if (version==8) sprintf_s(storyLine,"Fragile=%016llX\r\nBuild=%s\r\n",s.fragile,build);
    else if (version==7) sprintf_s(storyLine,"Fragile=%016llX\r\n",s.fragile);
    return sprintf_s(buf,"[PorterEditor%d]\r\nCharacter=%s\r\nPorter=%016llX\r\nBandit=%016llX\r\n"
                     "PorterExperimental=%u\r\nBanditExperimental=%u\r\nOriginal=%u\r\n%s",
                     version,name(s.figure),s.porter,s.bandit,unsigned(s.porterExperimental),unsigned(s.banditExperimental),
                     unsigned(s.preset),storyLine);
}
bool load(const wchar_t* path,Looks& out,bool legacy,bool startup=false) {
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if (f==INVALID_HANDLE_VALUE) {
        if (GetLastError()!=ERROR_FILE_NOT_FOUND) return false;
        if (startup) {out=Looks{};out.figure=Figure::sam;}
        return true;
    }
    char build[24]{};
    char buf[256]{},who[8]{},base[8]{},expected[256]{};
    DWORD n{};
    bool ok=ReadFile(f,buf,sizeof(buf),&n,nullptr)!=FALSE;
    CloseHandle(f);
    if (!ok || !n || n>=sizeof(buf)) return false;
    Looks snap;
    int size=0;
    if (legacy) {
        Bits a{},b{};
        if (sscanf_s(buf,"[PorterEditor1]\r\nCharacter=%7[A-Za-z]\r\nOutfit=%7[A-Za-z]\r\nHood=%8llX\r\nVest=%8llX",
            who,8u,base,8u,&a,&b)!=4 || !validOld(a) || !validOld(b) || (b&bagL)) return false;
        snap.figure=!strcmp(who,"Sam")?Figure::sam:Figure::porter;const bool vest=!strcmp(base,"Vest");
        size=sprintf_s(expected,"[PorterEditor1]\r\nCharacter=%s\r\nOutfit=%s\r\nHood=%08llX\r\nVest=%08llX\r\n",
            name(snap.figure),vest?"Vest":"Hood",a,b);
        snap.porter=vest?b:a;
        // Keep a previously stripped outfit stripped, including with only a bottle enabled.
        if (snap.porter&oldParts) snap.porter|=clips;
        if (snap.porter&arms) snap.porter|=legs;
    } else if (strncmp(buf,"[PorterEditor2]",15)==0) {
        if (sscanf_s(buf,"[PorterEditor2]\r\nCharacter=%7[A-Za-z]\r\nPorter=%8llX",who,8u,&snap.porter)!=2)
            return false;
        snap.figure=!strcmp(who,"Sam")?Figure::sam:Figure::porter;
        size=sprintf_s(expected,"[PorterEditor2]\r\nCharacter=%s\r\nPorter=%08llX\r\n",name(snap.figure),snap.porter);
        // Match the old file byte for byte, then discard its jacket choice.
        snap.porter&=~test7Jacket;
    } else {
        const bool test9=strncmp(buf,"[PorterEditor3]",15)==0;
        const bool test10=strncmp(buf,"[PorterEditor4]",15)==0;
        const bool seven=strncmp(buf,"[PorterEditor7]",15)==0;
        const bool eight=strncmp(buf,"[PorterEditor8]",15)==0;
        const bool twelve=strncmp(buf,"[PorterEditor12]",16)==0;
        const bool eleven=twelve || strncmp(buf,"[PorterEditor11]",16)==0;
        const bool ten=eleven || strncmp(buf,"[PorterEditor10]",16)==0;
        const bool nine=ten || strncmp(buf,"[PorterEditor9]",15)==0;
        if (nine) {
            const auto row=strstr(buf,"\r\nSoldier=");
            if (!row || sscanf_s(row,"\r\nSoldier=%16llX",&snap.soldier)!=1) return false;
        }
        if (eight || nine) {
            const auto row=strstr(buf,"\r\nBuild=");
            if (!row || sscanf_s(row,"\r\nBuild=%23[0-9.]",build,24u)!=1) return false;
        }
        const bool test11=strncmp(buf,"[PorterEditor5]",15)==0;
        unsigned pe{},be{},oldType{},original{};
        if (test9) {
            if (sscanf_s(buf,"[PorterEditor3]\r\nCharacter=%7[A-Za-z]\r\nPorter=%8llX\r\nBandit=%8llX",
                         who,8u,&snap.porter,&snap.bandit)!=3 || (snap.bandit&armor::extras)) return false;
        } else if (test10) {
            if (sscanf_s(buf,"[PorterEditor4]\r\nCharacter=%7[A-Za-z]\r\nPorter=%8llX\r\nBandit=%8llX\r\n"
                         "PorterExperimental=%1u\r\nBanditExperimental=%1u\r\nBanditBase=%1u\r\nOriginal=%1u",
                         who,8u,&snap.porter,&snap.bandit,&pe,&be,&oldType,&original)!=7 ||
                         oldType<1 || oldType>4) return false;
        } else if (sscanf_s(buf,"[PorterEditor%*2[0123456789]]\r\nCharacter=%7[A-Za-z]\r\nPorter=%16llX\r\nBandit=%16llX\r\n"
                         "PorterExperimental=%1u\r\nBanditExperimental=%1u\r\nOriginal=%1u",
                         who,8u,&snap.porter,&snap.bandit,&pe,&be,&original)!=6) return false;
        if (seven || eight || nine) {
            const auto row=strstr(buf,"\r\nFragile=");
            if (!row || sscanf_s(row,"\r\nFragile=%16llX",&snap.fragile)!=1) return false;
        }
        snap.figure=nine && !strcmp(who,"Soldier")?Figure::soldier:(seven || eight || nine) && !strcmp(who,"Fragile")?Figure::fragile:!strcmp(who,"Sam")?Figure::sam:!strcmp(who,"Bandit")?Figure::bandit:Figure::porter;
        if (pe>1 || be>1 || original>(snap.sam()?0u:test10 && snap.isBandit()?4u:1u)) return false;
        snap.porterExperimental=pe!=0;snap.banditExperimental=be!=0;snap.preset=original!=0;
        if (test9) {
            size=sprintf_s(expected,"[PorterEditor3]\r\nCharacter=%s\r\nPorter=%08llX\r\nBandit=%08llX\r\n",
                           name(snap.figure),snap.porter,snap.bandit);
            if (snap.bandit&(armor::plates|rack)) snap.bandit|=armor::collar|armor::pouches;
        } else if (test10) {
            size=sprintf_s(expected,"[PorterEditor4]\r\nCharacter=%s\r\nPorter=%08llX\r\nBandit=%08llX\r\n"
                           "PorterExperimental=%u\r\nBanditExperimental=%u\r\nBanditBase=%u\r\nOriginal=%u\r\n",
                           name(snap.figure),snap.porter,snap.bandit,pe,be,oldType,original);
            // The old toggle implicitly changed the bags on a hooded character.
            if (snap.bandit&armor::leftBag)
                snap.bandit=(snap.bandit&~armor::pouches)|((snap.bandit&armor::hoodSet)?armor::offsetPouches:armor::pouches);
        } else size=serialize(expected,snap,twelve?12:eleven?11:ten?10:nine?9:eight?8:seven?7:test11?5:6,build);
        if (test9 || test10 || test11) {
            if (snap.bandit&armor::details) return false;
            // Preserve the previous fixed kit on dressed profiles. G stays stripped.
            // Hidden leg grenades (no plates) can remain set in a Test 11 file.
            if (snap.effective(Figure::bandit)&~(gear|arms|legs|armor::noTape))
                snap.bandit|=armor::details;
            if (!snap.banditExperimental) snap.bandit|=scanner;
        }
        if ((test9 || test10) && (snap.bandit&armor::thighPlates)) snap.bandit|=armor::hipPlates;
    }
    // Validate old records against their own schema, before accepting new
    // combinations. Keep the exact serialized-byte check for every version.
    const bool hasHeadSchema=strncmp(buf,"[PorterEditor12]",16)==0;
    if (!hasHeadSchema && (snap.porter&npcHead)) return false;
    const bool hasCoatSchema=hasHeadSchema || strncmp(buf,"[PorterEditor11]",16)==0;
    if (!hasCoatSchema && (snap.porter&raincoat)) return false;
    const bool oldSchema=!hasCoatSchema && strncmp(buf,"[PorterEditor10]",16)!=0;
    if (oldSchema) {
        const auto head=snap.porter&headwear;
        if ((snap.porter&porterV10) || (snap.bandit&roomDetails) || (head&(head-1)) ||
            ((snap.bandit&armor::helmet) && ((snap.bandit&autoHood) ||
             (!snap.banditExperimental && (snap.bandit&armor::hoodSet))))) return false;
    }
    if (!valid(snap) || size!=static_cast<int>(n) || memcmp(expected,buf,n)) return false;
    // A clean install or different release starts on vanilla Sam. Import
    // the custom outfits verbatim. Only an explicit save opts into resuming
    // a character on subsequent launches of this release.
    if (startup && (!hasHeadSchema || strcmp(build,PORTER_PROFILE_BUILD))) {
        snap.figure=Figure::sam;snap.preset=false;
    }
    out=snap;return true;
}
}
bool valid(const Looks& s) {
    const auto b=s.porter;
    return faceIndex(b)<6 && faceIndex(s.bandit)<6 &&
           (!(b&autoHood) || (b&hood)) &&
           (!(s.bandit&autoHood) || (s.bandit&armor::hoodSet)) &&
           (s.sam() || s.isBandit() || s.isSoldier() || s.isFragile() || s.figure==Figure::porter) &&
           (s.soldier&gear)==gear && infantry::valid(s.soldier&~gear) &&
           !(s.sam() && s.preset) && (s.fragile&gear)==gear && !(s.fragile&~story::allowed) &&
           (!(s.fragile&story::altSkin) || (s.fragile&story::bareHands)) &&
           !((s.bandit&armor::leftBag) && (s.bandit&armor::leftGrenades)) &&
           !((s.bandit&armor::rightBag) && (s.bandit&armor::rightExtra)) &&
           !((s.bandit&armor::hoodSet) && (s.bandit&armor::collar)) &&
           !(b&~all) && (b&(scanner|npcHead))!=(scanner|npcHead) && validOld(b&(gear|oldParts)) && (!(b&extended) || (b&rack)) &&
           (!(b&pouchMode) || ((b&hips) && (b&pouchMode)!=pouchMode)) &&
           (b&waistMode)!=waistMode && !((b&hood) && (b&foldedHood)) && !((b&vestLarge) && (b&vestSmall)) &&
           (!(b&vestBags) || (b&vestRig)) && (!(b&vestRig) || !(b&(bagL|bagR))) &&
           !(s.bandit&~armor::allowed) && validOld(s.bandit&gear) &&
           (!(s.bandit&extended) || (s.bandit&rack));
}
bool readStartup(const wchar_t* path,Looks& out,bool legacy) {return load(path,out,legacy,true);}
bool readLooks(const wchar_t* path,Looks& out) {return load(path,out,false);}
bool readLegacy(const wchar_t* path,Looks& out) {return load(path,out,true);}
bool saveLooks(const wchar_t* path,const Looks& s) {
    if (!valid(s) || !path || wcslen(path)>1000) return false;
    wchar_t tmp[1040]{};
    swprintf_s(tmp,L"%s.%lu.%llu.tmp",path,GetCurrentProcessId(),GetTickCount64());
    char data[256]{};
    const auto size=static_cast<DWORD>(serialize(data,s));
    HANDLE f=CreateFileW(tmp,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (f==INVALID_HANDLE_VALUE) return false;
    DWORD n{};
    const bool ok=WriteFile(f,data,size,&n,nullptr) && n==size && FlushFileBuffers(f);
    CloseHandle(f);
    Looks check;
    if (ok && readLooks(tmp,check) && check==s &&
        MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(tmp);
    return false;
}
void Session::action(int key) {
    if (draft.sam()) return;
    if (key=='R' || key=='M') {
        const auto target=draft.figure;
        draft=saved;
        draft.figure=target;
        draft.preset=key=='R';
        current=0;
        return;
    }
    if (key=='P' && !draft.isBandit()) return;
    draft.customize();
    auto& b=draft.currentLook();
    if (key=='G') b=baseOutfit(draft.figure,b);
    if (key=='P') {
        if ((b&armor::plates)==armor::plates) b&=~armor::plates;
        else b|=armor::plates;
    }
}
void Session::change(int delta) {
    if (current<0 || current>=count()) return;
    const auto e=entry(current);
    if (draft.figure==Figure::porter && e.mask==clips && (draft.visual()&raincoat)) return;
    if (e.field==Field::tape && !(draft.visual()&(armor::plates&~armor::helmet))) return;
    auto cycle=[&](int value){return (value+(delta<0?2:1))%3;};
    if (e.field==Field::character) {
        const int total=state.combined?5:3;
        const auto target=static_cast<Figure>((static_cast<int>(draft.figure)+(delta<0?total-1:1))%total);
        selectFigure(target);
        return;
    }
    draft.customize();
    auto& b=draft.currentLook();
    if (draft.isSoldier()) {
        b=infantry::change(b,e.mask,delta);
        return;
    }
    if (draft.isFragile()) {
        b=story::wearable(b);
        if (e.mask==story::relaxed) {
            b^=story::relaxed;
            if (b&story::relaxed) b&=~story::hideCollar;
        } else if (e.mask==story::hideCollar) {
            b=story::wearable(b^story::hideCollar);
        } else if (e.mask==story::bareHands) {
            constexpr Bits variants[]={0,story::bareHands,story::bareHands|story::altSkin};
            const int which=(b&story::altSkin)?2:(b&story::bareHands)?1:0;
            b=(b&~variants[2])|variants[(which+(delta<0?2:1))%3];
        } else b^=e.mask;
        return;
    }
    switch (e.field) {
    case Field::character:break;
    case Field::portrait:
        b=(b&~faceMask)|faceBits((faceIndex(b)+(delta<0?5u:1u))%6);
        break;
    case Field::experimental:
        if (draft.isBandit()) {
            draft.banditExperimental=!draft.banditExperimental;
        }
        else draft.porterExperimental=!draft.porterExperimental;
        break;
    case Field::head: {
        constexpr Bits choices[]={0,hood,hood|autoHood,foldedHood};
        const int i=b&autoHood?2:b&hood?1:b&foldedHood?3:0;
        b=(b&~(hood|foldedHood|autoHood))|choices[(i+(delta<0?3:1))%4];
        break;
    }
    case Field::hipBags: {
        constexpr Bits choices[]={0,hips,hips|innerOnly,hips|outerOnly};
        const int i=b&innerOnly?2:b&outerOnly?3:b&hips?1:0;
        b=(b&~(hips|pouchMode))|choices[(i+(delta<0?3:1))%4];
        if (b&hips) b&=~bagL;
        break;
    }
    case Field::waist: {
        const int next=cycle(b&waistOn?1:b&waistOff?2:0);
        b=(b&~waistMode)|(next==1?waistOn:next==2?waistOff:0);
        break;
    }
    case Field::shoulders: {
        const int next=cycle(equipment::pinned(b)?(b&shoulder?1:2):0);
        b=(b&~(shoulder|manualShoulders))|(next?manualShoulders:0)|
            ((next==1 || (!next && (b&arms)))?shoulder:0);
        break;
    }
    case Field::leftLeg:case Field::rightLeg:case Field::vestCenter: {
        const bool left=e.field==Field::leftLeg,vest=e.field==Field::vestCenter;
        const Bits first=vest?vestLarge:left?armor::leftBag:armor::rightBag;
        const Bits second=vest?vestSmall:left?armor::leftGrenades:armor::rightExtra;
        const int i=cycle(b&first?1:b&second?2:0);
        b=(b&~e.mask)|(i==1?first:i==2?second:0);
        break;
    }
    case Field::tape: {
        if (b&(armor::plates&~armor::helmet)) b^=armor::noTape;
        break;
    }
    case Field::cargo: {
        const int position=(b&arms)?((b&legs)?3:1):((b&legs)?2:0);
        const int next=(position+(delta<0?3:1))%4;
        if (!draft.isBandit()) {
            if (equipment::pinned(b)) b|=manualShoulders;
            else b=(b&~shoulder)|((next&1)?shoulder:0);
        }
        b=(b&~(arms|legs)) | ((next&1)?arms:0u) | ((next&2)?legs:0u);
        break;
    }
    case Field::bag: {
        const int i=(b&raincoat)?((b&bagR)?0:2):cycle((b&bagL)?1:(b&bagR)?2:0);
        b&=~(bagL|bagR);
        if (i==1) b=(b&~(hips|pouchMode))|bagL;
        if (i==2) b|=bagR;
        if (i) b&=~(vestRig|vestBags);
        break;
    }
    case Field::frame: {
        const int i=cycle((b&extended)?2:(b&rack)?1:0);
        b&=~(rack|extended);
        if (i) b|=rack;
        if (i==2) b|=extended;
        if (i && !draft.experimental()) b|=pack;
        break;
    }
    case Field::switchPart:
        if (draft.figure==Figure::porter && e.mask==scanner) {
            const int next=state.scan.enabled?cycle(b&scanner?2:b&npcHead?1:0):((b&scanner)?0:2);
            b=(b&~(scanner|npcHead))|(next==2?scanner:next==1?npcHead:0);
            break;
        }
        if (draft.isBandit() && e.mask==armor::rig) {
            b=(b&armor::rig)?b&~armor::rig:b|armor::rig;
            break;
        }
        if (draft.isBandit() && e.mask==armor::hoodSet) {
            const int next=cycle(b&autoHood?2:b&armor::hoodSet?1:0);
            b&=~(armor::hoodSet|autoHood);
            if (next) {
                b=(b&~armor::collar)|armor::hoodSet;
                if (next==2) b|=autoHood;
            }
            break;
        }
        // The last explicitly enabled back piece wins. Old profiles may
        // still store both choices. Keep them valid and edit the visible value.
        if (e.mask==pack && !draft.experimental() && !draft.isBandit() && (b&rack))
            b&=~(rack|extended|pack);
        else if (draft.isBandit() && e.mask==armor::front && !draft.experimental() && !(b&armor::thighPlates))
            b|=armor::front;
        else b^=e.mask;
        if (draft.isBandit() && (b&e.mask)) {
            if (e.mask==armor::collar) b&=~(armor::hoodSet|autoHood);
            if (e.mask==armor::front && !draft.experimental()) b|=armor::thighPlates;
        }
        if (!draft.isBandit() && e.mask==vestRig && !(b&vestRig)) b&=~vestBags;
        break;
    }
    if (!draft.isBandit()) {
        if (b&vestBags) b|=vestRig;
        if (b&vestRig) b&=~(bagL|bagR);
    }
}
const wchar_t* Session::label(int i) const {
    if (i<0 || i>=count()) return L"";
    const auto e=entry(i);const auto b=draft.visual();
    if (draft.isBandit() && !draft.experimental() && e.mask==armor::helmet &&
        !draft.preset && (draft.bandit&armor::helmet) && !(b&armor::helmet)) return L"Bei Kapuze aus";
    if (draft.figure==Figure::porter) {
        if (e.mask==scanner && state.scan.enabled && (b&npcHead)) return L"Porter (Test)";
        if (e.mask==raincoat) return b&raincoat?L"Regenmantel":L"Original";
        if (b&raincoat) {
            if (e.mask==clips) return L"Nur mit Jacke";
            if (e.field==Field::bag && (draft.porter&bagL)) return L"Links pausiert";
        }
    }
    if (e.mask==splitEyes) return b&splitEyes?L"Zwei Öffnungen":L"Original";
    if (e.mask==roomDetails) return b&roomDetails?L"Mit Zubehör":L"Grundanzug";
    if ((draft.isBandit() && e.mask==armor::helmet && (b&armor::helmet) && (b&autoHood)) ||
        (draft.figure==Figure::porter && e.mask==headset && (b&headset) && (b&hood)))
        return b&autoHood?L"Nur trocken":L"Bei Kapuze aus";
    if (draft.isBandit() && e.mask==armor::hoodSet && (b&autoHood)) return L"Automatisch";
    if (draft.isBandit() && e.mask==armor::respirator)
        return b&armor::respirator?L"Filtermaske":L"Stoffmaske";
    if (draft.isSoldier()) {
        if (!i) return L"Soldat";
        static constexpr const wchar_t* uniforms[]={L"Original",L"1 / 12",L"2 / 12",L"3 / 12",L"4 / 12",
            L"5 / 12",L"6 / 12",L"7 / 12",L"8 / 12",L"9 / 12",L"10 / 12",L"11 / 12",L"12 / 12",L"Individuell"};
        if (!e.mask) return uniforms[infantry::variant(b)];
        const auto n=infantry::get(b,e.mask);
        static constexpr const wchar_t* hats[]={L"Helm",L"Kappe",L"Strickmütze"};
        static constexpr const wchar_t* coats[]={L"1 / 6",L"2 / 6",L"3 / 6",L"4 / 6",L"5 / 6",L"6 / 6"};
        static constexpr const wchar_t* pants[]={L"1 / 4",L"2 / 4",L"3 / 4",L"4 / 4"};
        static constexpr const wchar_t* vests[]={L"Keine Weste",L"1 / 3",L"2 / 3",L"3 / 3"};
        static constexpr const wchar_t* kits[]={L"Gurtzeug",L"Gurtzeug",L"Rucksack"};
        if (e.mask==infantry::head) return hats[n];
        if (e.mask==infantry::jacket) return coats[n];
        if (e.mask==infantry::trousers) return pants[n];
        if (e.mask==infantry::vest) return vests[n];
        if (e.mask==infantry::back) return kits[n];
        return n?L"Sichtbar":L"Ausgeblendet";
    }
    if (draft.isFragile()) {
        if (i==0) return L"Fragile";
        if (e.mask==story::wetHair) return b&e.mask?L"Nasses Kurzhaar":L"Kurzhaar";
        if (e.mask==story::hideCollar) return b&e.mask?L"Ausgeblendet":L"Sichtbar";
        if (e.mask==story::relaxed) return b&e.mask?L"Offen":L"Geschlossen";
        if (e.mask==story::bareHands) return b&story::altSkin?L"Ohne · Variante 2":b&e.mask?L"Ohne · Variante 1":L"Handschuhe";
    }
    switch(e.field) {
    case Field::portrait: {
        constexpr const wchar_t* pairs[]={L"1 / 6 · Original",L"2 / 6",L"3 / 6",L"4 / 6",L"5 / 6",L"6 / 6"};
        const auto idx=faceIndex(b);
        return pairs[idx<6?idx:0];
    }
    case Field::character: return draft.sam()?L"Sam":draft.isBandit()?L"Bandit":L"Maskierter Porter";
    case Field::head: return b&autoHood?L"Kapuze · Auto":b&foldedHood?L"Kapuze unten":b&hood?L"Kapuze oben":L"Ausgeblendet";
    case Field::hipBags: return b&innerOnly?L"Nur innen":b&outerOnly?L"Nur außen":b&hips?L"Beide":L"Ausgeblendet";
    case Field::waist: return b&waistOn?L"Sichtbar":b&waistOff?L"Ausgeblendet":L"Mit Taschen";
    case Field::shoulders: return !equipment::pinned(b)?L"Mit Armhaltern":b&shoulder?L"Sichtbar":L"Ausgeblendet";
    case Field::leftLeg: return b&armor::leftGrenades?L"4 Granaten":b&armor::leftBag?L"Doppeltasche":L"Ausgeblendet";
    case Field::rightLeg: return b&armor::rightExtra?L"Mit Zusatztasche":b&armor::rightBag?L"Doppeltasche":L"Ausgeblendet";
    case Field::vestCenter: return b&vestLarge?L"Groß":b&vestSmall?L"Klein":L"Ausgeblendet";
    case Field::tape: return !(b&(armor::plates&~armor::helmet))?L"Keine Platten":b&armor::noTape?L"Ausgeblendet":L"Sichtbar";
    case Field::experimental:return draft.experimental()?L"Aktiv":L"Aus";
    case Field::cargo: return (b&arms)?((b&legs)?L"Arme und Beine":L"Nur Arme"):
                           ((b&legs)?L"Nur Beine":L"Ausgeblendet");
    case Field::bag: return b&bagL?L"Links getragen":b&bagR?L"Rechts getragen":L"Keine Tasche";
    case Field::frame: return b&extended?L"Ausgeklappt":b&rack?L"Eingeklappt":L"Ausgeblendet";
    default:
        if (e.mask&gear) return b&e.mask?L"Ausgeblendet":L"Wie im Spiel";
        return b&e.mask?L"Sichtbar":L"Ausgeblendet";
    }
}
}
