#pragma once
#include <windows.h>
#include <array>
#include <atomic>
#include "routes.h"
#include "shower.h"
#include "soldier.h"
#include <cstdint>

namespace wardrobe {
using Bits=std::uint64_t;
// Only the combined suits carry the native skeleton between body and face.
// Earlier selectors used six of its names as placeholders for outfit parts.
inline constexpr DWORD exoKeys[]={
    0x7b7e6305,0x4446ca82,0x3b9973b8,0x07328812,0x32baf632,
    0x17c3be65,0x11783c3e,0x4225024c,0x68d93105};
constexpr int exoStart(bool bandit) {return bandit?81:61;}
constexpr int suitCount(bool bandit) {return bandit?114:95;}
// Private ClothA layer after the face. Only the first slot carries NPC fabric.
inline constexpr DWORD rainKeys[]={
    0x0fe66545,0x3aaaebbf,0x353a946a,0x49a843fd,0x544b6bbc,
    0x506236fc,0x167c3cd7,0x3e1acc15,0x6acecbdf,0x2ff63e8a};
constexpr DWORD privateKey(DWORD key) noexcept {
    switch (key) {
    case 0x0fe66545:return 0x19a83077;
    case 0x353a946a:return 0x78934080;
    case 0x506236fc:return 0x5634ed2e;
    case 0x6acecbdf:return 0x45641eda;
    case 0x7b7e6305:return 0x12f2b880;
    case 0x3b9973b8:return 0x34535f68;
    case 0x32baf632:return 0x55682f9f;
    case 0x11783c3e:return 0x791090b8;
    case 0x4225024c:return 0x3545e3ed;
    case 0x68d93105:return 0x472e60ee;
    default:return key;
    }
}
constexpr Bits bit(unsigned n) {return Bits{1}<<n;}
// A set bit means "hide" for equipment. The body bits are independent of inventory.
constexpr Bits pack=bit(0), scanner=bit(1), pod=bit(2)|bit(3), bottle=bit(4),
    boots=bit(5), spare=bit(6), ring=bit(7), doll=bit(9), ammo=bit(10),
    cap=bit(11), face=bit(12), gloves=bit(13), holder=bit(14), pistol=bit(15),
    harmonica=bit(16), balloon=bit(18), exo=bit(19);
constexpr Bits gear=pack|scanner|pod|bottle|boots|spare|ring|doll|ammo|cap|face|
    gloves|holder|pistol|harmonica|balloon|exo;
constexpr Bits hood=bit(20), bagL=bit(21), bagR=bit(22), hips=bit(23),
    shoulder=bit(24), arms=bit(25), rack=bit(26);
// Bit 28 is reserved for compatibility with Test 7 files. The jacket is required.
constexpr Bits extended=bit(27),clips=bit(29);
constexpr Bits oldParts=hood|bagL|bagR|hips|shoulder|arms|rack;
constexpr Bits legs=bit(30);
constexpr Bits vestRig=bit(32),vestLarge=bit(33),vestSmall=bit(34),vestLeft=bit(35),vestRight=bit(36),
    porterHat=bit(37),headset=bit(38);
// Each body owns its flags. 39/40 are porter-only here. The shared auto
// flag is meaningful only with the raised hood for the respective body.
constexpr Bits thighStraps=bit(39),foldedHood=bit(40),autoHood=bit(46);
constexpr Bits vestBags=vestLarge|vestSmall|vestLeft|vestRight,headwear=hood|porterHat|headset|foldedHood;
// One face and its native eye child. Zero is the original 54107:8/9.
constexpr Bits faceMask=Bits(7)<<43;
constexpr unsigned faceIndex(Bits b) {return unsigned((b&faceMask)>>43);}
constexpr Bits faceBits(unsigned i) {return Bits(i)<<43;}
// Per-character preferences. Slots 41 and 42 are free on Porter only.
constexpr Bits waistOn=bit(41),waistOff=bit(42),waistMode=waistOn|waistOff;
constexpr Bits roomDetails=bit(47),manualShoulders=bit(48),splitEyes=bit(49);
// The original hips bit alone continues to mean both pouches.
constexpr Bits innerOnly=bit(50),outerOnly=bit(51),pouchMode=innerOnly|outerOnly;
constexpr Bits porterV10=pouchMode|waistMode|roomDetails|manualShoulders|splitEyes;
constexpr Bits raincoat=bit(52),npcHead=bit(53);
constexpr Bits all=npcHead|raincoat|porterV10|thighStraps|autoHood|faceMask|gear|oldParts|extended|clips|legs|vestRig|vestBags|headwear;
// Porter 545:20 uses the right-hand bag. Keep the mask and fixed footwear.
constexpr Bits standard=hood|shoulder|arms|legs|rack|bagR|clips|(gear&~scanner);
// Only the loaded figure's flags are passed to its validated controller table.
namespace armor {
constexpr Bits helmet=bit(20),chestPlate=bit(21),pauldrons=bit(22),thighPlates=bit(23),groin=bit(24);
constexpr Bits hipPlates=bit(32),leftGrenades=bit(33),rightBag=bit(34),rightExtra=bit(35),noTape=bit(36);
constexpr Bits plates=helmet|chestPlate|pauldrons|thighPlates|groin|hipPlates;
constexpr Bits armBelts=bit(28),collar=bit(29),leftBag=bit(31);
constexpr Bits pouches=leftBag|rightBag,offsetPouches=leftGrenades|rightExtra;
constexpr Bits hoodSet=bit(8),front=bit(17);
constexpr Bits extras=armBelts|collar|pouches|offsetPouches|hoodSet|front|noTape;
constexpr Bits respirator=bit(37),rearBag=bit(38),harness=bit(39),beltLeft=bit(40),beltRight=bit(41),wrist=bit(42);
constexpr Bits details=respirator|rearBag|harness|beltLeft|beltRight|wrist;
constexpr Bits rig=harness|rearBag|beltLeft|beltRight;
constexpr Bits allowed=roomDetails|autoHood|faceMask|gear|plates|arms|legs|rack|extended|extras|details;
constexpr Bits initial=(gear&~scanner)|rack|extended|collar|pouches|details;
}
constexpr Bits porterGear=pack|scanner|bottle|spare|exo;
enum class Figure { porter,sam,bandit,fragile,soldier };
namespace story {
    constexpr Bits relaxed=bit(20),bareHands=bit(21),strap=bit(22),bracelet=bit(23),hideCollar=bit(24),altSkin=bit(25),wetHair=bit(26);
    constexpr Bits initial=gear|bracelet;
    constexpr Bits allowed=initial|relaxed|bareHands|strap|hideCollar|altSkin|wetHair;
    constexpr Bits basic=gear|hideCollar;
    // Old profiles may request both an open neckline and no collar. Slot 9
    // lacks the neck panel that slot 0 supplies. Preserve the user's hide choice.
    constexpr Bits wearable(Bits b) {return b&hideCollar?b&~relaxed:b;}
}
constexpr unsigned profileIndex(Figure f) {return f==Figure::soldier?3:f==Figure::fragile?2:f==Figure::bandit?1:0;}
constexpr unsigned unitIndex(Figure f) {return f==Figure::soldier?4:f==Figure::fragile?3:f==Figure::bandit?1:f==Figure::porter?2:0;}
constexpr const char* name(Figure f) {return f==Figure::soldier?"Soldier":f==Figure::fragile?"Fragile":f==Figure::sam?"Sam":f==Figure::bandit?"Bandit":"Porter";}
namespace equipment {
// Preserve legacy mixed configurations, including a deliberate missing
// shoulder fitting. The explicit flag pins a choice even when it agrees.
constexpr bool pinned(Bits b) {
    return (b&manualShoulders) || bool(b&arms)!=bool(b&shoulder);
}
constexpr Bits waistSlot(Bits b) {
    if (b&waistOff) return 0;
    if (b&bagL) return bit(4);
    if (b&bagR) return bit(57);
    return b&(hips|vestRig|waistOn)?bit(58):0;
}
constexpr Bits protectedRig(Bits b) {return b&armor::rig?b|armor::rig:b;}
// A hat can stay under the hood. For an automatic hood, only restore the
// headset or helmet after the folded piece is back and motion has ended.
constexpr bool uncovered(Bits resolved,bool bandit) {
    if (resolved&autoHood) return (resolved&(bandit?armor::collar:foldedHood))!=0;
    // Manual helmet + fixed hood is an explicit experimental combination.
    return bandit || !(resolved&hood);
}
constexpr Bits duringMotion(Bits look,bool bandit,unsigned status) {
    if ((look&autoHood) && status>=0x80000002u && status<=0x80000004u)
        look&=~(bandit?armor::helmet:headset);
    return look;
}
}
struct Looks {
    Figure figure=Figure::porter;
    Bits porter=standard;
    Bits bandit=armor::initial;
    bool porterExperimental{},banditExperimental{};
    bool preset{}; // True selects the character's original without overwriting the personal look.
    Bits fragile=story::initial;
    Bits soldier=gear|infantry::variants[0];
    bool operator==(const Looks&) const = default;
    bool sam() const {return figure==Figure::sam;}
    bool isBandit() const {return figure==Figure::bandit;}
    bool isSoldier() const {return figure==Figure::soldier;}
    bool isFragile() const {return figure==Figure::fragile;}
    Bits initial() const {return isSoldier()?(gear|infantry::variants[0]):isFragile()?story::initial:isBandit()?armor::initial:standard;}
    bool experimental() const {return !preset && !isSoldier() && !isFragile() && (isBandit()?banditExperimental:!sam() && porterExperimental);}
    Bits effective(Figure model) const {
        if (model==figure && preset && !sam()) return initial();
        if (model==Figure::soldier) return soldier;
        if (model==Figure::fragile) return story::wearable(fragile);
        if (model==Figure::bandit) {
            if (banditExperimental) return bandit;
            auto b=(bandit|(gear&~(scanner|exo)))&~(arms|legs|armor::armBelts);
            if (!(b&armor::thighPlates)) b&=~armor::front;
            // Keep the helmet preference across off -> raised -> automatic.
            if ((b&armor::hoodSet) && !(b&autoHood)) b&=~armor::helmet;
            return equipment::protectedRig(b);
        }
        if (model==Figure::porter) {
            auto b=porterExperimental?porter:porter|(gear&~porterGear)|((porter&rack)?pack:0);
            // 53297 only has a right-hand strap and no radio. Keep the
            // original preferences intact when switching back to the jacket.
            if (b&raincoat) b&=~(clips|bagL);
            return b;
        }
        return 0;
    }
    Bits visual() const {return effective(figure);}
    Bits& currentLook() {return isSoldier()?soldier:isFragile()?fragile:isBandit()?bandit:porter;}
    void customize() {
        if (!preset || sam()) return;
        currentLook()=initial();
        if (isBandit()) banditExperimental=false;
        else if (figure==Figure::porter) porterExperimental=false;
        preset=0;
    }
};
bool valid(const Looks&);
bool readLooks(const wchar_t*,Looks&);
bool readStartup(const wchar_t*,Looks&,bool legacy=false);
bool readLegacy(const wchar_t*,Looks&);
bool saveLooks(const wchar_t*,const Looks&);
enum class Field { character,switchPart,bag,frame,cargo,experimental,leftLeg,rightLeg,head,vestCenter,tape,portrait,waist,hipBags,shoulders };
struct Entry {const wchar_t* label; Field field; Bits mask; const wchar_t* detail;};
inline constexpr Entry portraitChoice{L"Gesicht und Augen",Field::portrait,faceMask,L"Die Maske gehört zum Kopf. Mit dem Mausrad kannst du die Augen aus der Nähe vergleichen."};
inline constexpr Entry entries[]={
    {L"Charakter",Field::character,0,L"Wähle eine Figur mit den Pfeilen. M lädt deinen gespeicherten Look."},
    {L"Kapuze",Field::head,hood|autoHood|foldedHood,L"Bei Regen geht die automatische Kapuze hoch. Die Schirmmütze bleibt darunter."},
    {L"Umhängetasche",Field::bag,bagL|bagR,L"Große Tasche mit diagonalem Gurt. Ersetzt die Trageweste. Seiten gelten aus Sicht der Figur."},
    {L"Hüfttaschen links",Field::hipBags,hips,L"Nur innen lässt mehr Platz für die Hand. Die Taschen ersetzen die linke Umhängetasche."},
    {L"Rückengestell mit Bügel",Field::frame,rack|extended,L"Ersetzt Sams Rucksack im normalen Modus. Beim Ablegen des Rucksacks verschwindet das Gestell am Körper."},
    {L"Modul am Brustgurt",Field::switchPart,clips,L"Aufsatz und Kabel vorne am linken Gurt. Die Schultergurte gehören fest zur Jacke."},
    {L"Schulteraufsätze",Field::shoulders,shoulder,L"Folgt den Armhaltern oder bleibt unabhängig davon sichtbar oder ausgeblendet."},
    {L"Halter und Fracht",Field::cargo,arms|legs,L"Armhalter und Pakete an Armen und Beinen. Gewicht und Inventar bleiben gleich. Fracht in der Hand bleibt sichtbar."},
    {L"Rucksack von Sam",Field::switchPart,pack,L"Wie im Spiel zeigt Sams angelegten Rucksack. Im normalen Modus weicht dafür das NPC-Gestell."},
    {L"Trinkflasche",Field::switchPart,bottle,L"Die Flasche an der linken Taille. Die gelben Hüfttaschen gehören zum Porter-Outfit."},
    {L"Dollman am Gürtel",Field::switchPart,doll,L"Dollman hängt links unter der Tasche. Als Werkzeug in der Hand bleibt er nutzbar."},
    {L"Pistolenholster",Field::switchPart,pistol,L"Das Holster an der rechten Hüfte. Die darin getragene Waffe kann separat erscheinen."},
    {L"Handschuhe von Sam",Field::switchPart,gloves,L"Zusätzliche Kampf- oder Kletterhandschuhe. Die Hände des Porters bleiben sichtbar."},
    {L"Stiefel von Sam",Field::switchPart,boots,L"Nur die zusätzlich angelegten Schuhe. Die festen Porter-Stiefel bleiben immer am Körper."},
    {L"Ersatzstiefel",Field::switchPart,spare,L"Das Ersatzpaar an der Stiefelklammer hinten links. Dieser Schalter betrifft keine getragenen Stiefel."},
    {L"Exoskelett",Field::switchPart,exo,L"Zeigt nur Sams ausgerüstetes Exoskelett im Spiel. Die Tragehilfe bleibt beim Ausblenden aktiv."},
    {L"BB und Kapsel",Field::switchPart,pod,L"Die Kapsel vor der Brust und ihr Inhalt werden zusammen gefiltert. Kabel können separat erscheinen."},
    {L"Odradek und Halter",Field::switchPart,scanner,L"Sams Scanner mit NPC-Halterung. Die Halterung folgt der Spielanzeige. Scannen bleibt auch ausgeblendet möglich."},
    {L"Mütze oder Kappe",Field::switchPart,cap,L"Sams angelegte Kopfbedeckung. Für die Stoffkapuze des Porters wechsle zu Outfit."},
    {L"Brille oder Zusatzmaske",Field::switchPart,face,L"Aufgesetzte Brillen und Masken von Sam. Die schwarze Porter-Maske gehört zum Kopf."},
    {L"Ringterminal",Field::switchPart,ring,L"Das Terminal an Sams rechter Hand. Das Menü und die Funktionen bleiben verfügbar."},
    {L"Munitionshalter",Field::switchPart,ammo,L"Der Munitionshalter rechts an der Taille. Der Munitionsvorrat ändert sich nicht."},
    {L"Bumeranghalter",Field::switchPart,holder,L"Die Halterung rechts oben am Brustgurt. Der Bumerang bleibt als Werkzeug verfügbar."},
    {L"Mundharmonika",Field::switchPart,harmonica,L"Das Instrument links am Kragen. Ob es gerade erscheint, hängt auch von der Aktion ab."},
    {L"Aufblasbarer Kragen",Field::switchPart,balloon,L"Die aufblasbaren Polster am Hals von Sam. Die Stoffkapuze des Porters ist separat wählbar."}
};
inline constexpr Entry strapsEntry{L"Oberschenkelriemen",Field::switchPart,thighStraps,L"Riemen an beiden Beinen des Porters. Die Halter, die Fracht und die Stiefel bleiben unverändert."};
inline constexpr Entry experiment={L"Experimentell",Field::experimental,0,L"Zusätzliche Kombinationen freischalten. Teile können sich überschneiden oder in der Luft hängen."};
inline constexpr Entry vestOptions[]={
    {L"Trageweste",Field::switchPart,vestRig,L"Träger für die Brusttaschen. Ersetzt die Umhängetasche. Ablegen entfernt alle Westentaschen."},
    {L"Brusttasche vorne",Field::vestCenter,vestLarge|vestSmall,L"Große Tasche in der Mitte oder kleine links der Mitte. Aktiviert die Trageweste."},
    {L"Doppeltasche links",Field::switchPart,vestLeft,L"Zwei Taschen links an den Rippen. Aktiviert die Trageweste."},
    {L"Doppeltasche rechts",Field::switchPart,vestRight,L"Zwei Taschen rechts an den Rippen. Aktiviert die Trageweste."}
};
inline constexpr Entry roomChoice{L"Privatraum",Field::switchPart,roomDetails,L"Optional auch im Zimmer Taschen und Gurte tragen. Fracht und Panzerung bleiben draußen."};
inline constexpr Entry porterMain[]={
    entries[0],portraitChoice,entries[1],
    {L"Sturmhaube",Field::switchPart,splitEyes,L"Ein gemeinsamer Augenausschnitt oder zwei einzelne Öffnungen. Die Augen bleiben gleich."},
    {L"Schirmmütze",Field::switchPart,porterHat,L"Bleibt auch unter der Kapuze sichtbar. Lässt sich mit Kopfhörern kombinieren."},
    {L"Kopfhörer",Field::switchPart,headset,L"Bei hochgezogener Kapuze verschwinden die Kopfhörer. Deine Auswahl bleibt erhalten."},
    entries[2],entries[3],
    {L"Jacke",Field::switchPart,raincoat,L"Der Regenmantel hat eigene Ärmel. Linke Umhängetasche und Brustmodul pausieren. Die Kapuze bleibt frei wählbar."},
    experiment
};
inline constexpr Entry porterDetails[]={
    vestOptions[0],vestOptions[1],vestOptions[2],vestOptions[3],entries[5],
    {L"Hüftplatten",Field::waist,waistMode,L"„Mit Taschen“ zeigt die Sechsecke nur zusammen mit Taschen oder Weste."},
    entries[6],entries[7],strapsEntry,
    {L"Privatraum",Field::switchPart,roomDetails,L"Mit Zubehör bleiben Weste, Brusttasche und Gurte sichtbar. Hüft- und Doppeltaschen bleiben draußen."}
};
inline constexpr Entry banditExperiment={L"Experimentell",Field::experimental,0,L"Fracht am Körper, Armriemen und Sams Ausrüstung freischalten. Fracht kann die Panzerung durchdringen."};
inline constexpr Entry banditOutfit[]={
    {L"Charakter",Field::character,0,L"Wähle eine Figur mit den Pfeilen. M lädt deinen gespeicherten Look."},
    {L"Kragen",Field::switchPart,armor::collar,L"Stoffkragen am Nacken. Beim Einblenden ersetzt er die Kapuze."},
    {L"Kapuze",Field::switchPart,armor::hoodSet,L"Die Kapuze ersetzt den Kragen. Bei Automatik geht sie bei Regen hoch."},
    {L"Linker Oberschenkel",Field::leftLeg,armor::leftBag|armor::leftGrenades,L"Außen am linken Bein. Zwei Taschen oder vier Granaten im Halter. Nur die Optik ändert sich."},
    {L"Rechter Oberschenkel",Field::rightLeg,armor::rightBag|armor::rightExtra,L"Zwei Taschen rechts außen. Die zweite Ausführung hat eine weitere kleine Tasche vorne."},
    {L"Rückengestell mit Bügel",Field::frame,rack|extended,L"Rahmen mit klappbarem Bügel. Beim Ablegen des Rucksacks verschwindet das Gestell am Körper."},
    banditExperiment,
    {L"Armriemen und Halter",Field::switchPart,armor::armBelts,L"Riemen und kleine Halter an beiden Oberarmen. Bei gespannten Bändern zur Hüfte ausblenden."},
    {L"Fracht am Körper",Field::cargo,arms|legs,L"Pakete an Armen und Beinen in der Spielwelt. Das Frachtmenü zeigt die Beladung weiterhin an."},
};
inline constexpr Entry banditArmor[]={
    {L"Helm und Visier",Field::switchPart,armor::helmet,L"Bei automatischer Kapuze setzt der Bandit den Helm im Trockenen wieder auf."},
    {L"Brustpanzer",Field::switchPart,armor::chestPlate,L"Die äußere Platte mit den beiden seitlichen Verbindungen. Die flache Weste findest du unter Details."},
    {L"Schulterpanzer",Field::switchPart,armor::pauldrons,L"Die großen Schulterplatten. Die kleinen Armriemen gibt es nur unter Experimentell."},
    {L"Beinpanzer",Field::switchPart,armor::thighPlates,L"Platten vorne an den Oberschenkeln. Die seitlichen Taschen findest du unter Outfit."},
    {L"Hüftpanzer",Field::switchPart,armor::hipPlates,L"Die beiden seitlichen Platten unter dem Gürtel. Der mittlere Beckenschutz bleibt separat einstellbar."},
    {L"Beckenschutz",Field::switchPart,armor::groin,L"Die mittlere Platte direkt unter dem Gürtel. Die beiden seitlichen Platten gehören zum Hüftpanzer."},
    {L"Granaten am Beinpanzer",Field::switchPart,armor::front,L"Drei Granaten vorne links. Im normalen Modus nur mit Beinpanzer sichtbar. Keine zusätzliche Munition."},
    {L"Markierungsstreifen",Field::tape,armor::noTape,L"Streifen auf Brust-, Schulter-, Hüft- und Beinplatten sowie Beckenschutz. Nur auf sichtbaren Platten."}
};
inline constexpr Entry banditDetails[]={
    {L"Atemmaske",Field::switchPart,armor::respirator,L"Mit Filter und Schlauch oder mit Stoffmaske über Mund und Nase. Die Augen bleiben sichtbar."},
    {L"Brustweste",Field::switchPart,armor::harness,L"Flache Weste mit Gurten und Verschlüssen. Der äußere Brustpanzer ist separat wählbar."},
    {L"Gürteltasche links",Field::switchPart,armor::beltLeft,L"Kleine Tasche vorne links mit beiden seitlichen Gurtenden. Beintaschen unter Outfit."},
    {L"Gürteltasche rechts",Field::switchPart,armor::beltRight,L"Kleine Tasche vorne rechts mit beiden seitlichen Gurtenden. Beintaschen unter Outfit."},
    {L"Fach am Unterarm",Field::switchPart,armor::wrist,L"Fach mit Abdeckung am linken Unterarm. Die Handschuhe bleiben am Anzug."},
    {L"Rückentasche",Field::switchPart,armor::rearBag,L"Tasche mit Trageriemen hinten am Gesäß. Das Rückengestell unter Outfit bleibt unverändert."},
    {L"Odradek und Halter",Field::switchPart,scanner,L"Sams Scanner mit NPC-Halterung. Die Halterung folgt der Spielanzeige. Scannen bleibt auch ausgeblendet möglich."}
};
inline constexpr Entry safeDetails[]={
    banditDetails[0],
    {L"Gurtzeug mit Taschen",Field::switchPart,armor::rig,L"Weste, Gürtel- und Rückentaschen bleiben zusammen. Einzeln nur unter Experimentell."},
    banditDetails[4],banditDetails[6],entries[15],roomChoice
};
static_assert(std::size(porterMain)<=10 && std::size(porterDetails)<=10 &&
              std::size(banditDetails)+1<=10 && std::size(safeDetails)<=10);
constexpr Entry sharedGear(int i,bool bandit) {
    Entry e=entries[i];
    if (!bandit) return e;
    if (e.mask==pack) e.detail=L"Sams angelegter Rucksack. Er kann sich mit dem Gestell des Banditen überschneiden.";
    if (e.mask==boots) e.detail=L"Zusätzliche Schuhe von Sam. Der Bandit behält sein festes Paar Stiefel.";
    if (e.mask==gloves) e.detail=L"Zusätzliche Handschuhe von Sam. Die Hände des Banditen bleiben erhalten.";
    if (e.mask==bottle) e.detail=L"Sams Trinkflasche an der Taille. Die Taschen am Bein findest du unter Outfit.";
    if (e.mask==doll) e.detail=L"Dollman an der linken Hüfte. Als Werkzeug bleibt er nutzbar.";
    if (e.mask==cap) e.detail=L"Sams Kopfbedeckung. Den Banditenhelm findest du unter Panzerung.";
    if (e.mask==face) e.detail=L"Sams Brille oder Maske. Die Atemmaske des Banditen findest du unter Details.";
    if (e.mask==balloon) e.detail=L"Aufblasbare Polster von Sam am Hals. Den Kragen des Banditen findest du unter Outfit.";
    return e;
}
inline constexpr Entry soldierOutfit[]={
    entries[0],
    {L"Uniform",Field::switchPart,0,L"Original oder eine von zwölf Spielvarianten. Ein Wechsel ersetzt alle Teile der Uniform."},
    {L"Kopfbedeckung",Field::switchPart,infantry::head,L"Helm, Kappe oder Strickmütze. Der Kopf bleibt gleich."},
    {L"Jacke",Field::switchPart,infantry::jacket,L"Der Schal folgt dem Schnitt. Jacken 2 und 5 haben ein separates Schulterteil."},
    {L"Hose",Field::switchPart,infantry::trousers,L"Vier Hosen zur Auswahl. Die Stiefel gehören zum Grundkörper."},
    {L"Weste",Field::switchPart,infantry::vest,L"Drei Westen zur Auswahl. Ohne Weste bleibt die Jacke sichtbar."},
    {L"Schal",Field::switchPart,infantry::scarf,L"Verwendet den passenden Schal zur aktuellen Jacke."},
    {L"Rückenausrüstung",Field::switchPart,infantry::back,L"Das Gurtzeug deckt den Rücken ab. Beim Absetzen ersetzt es den Rucksack."},
    {L"Schulterteil",Field::switchPart,infantry::patches,L"Dieses Teil passt zu Jacke 2 und 5."}
};
inline constexpr Entry fragileOutfit[]={
    banditOutfit[0],
    {L"Oberteil",Field::switchPart,story::relaxed,L"Das offene Oberteil braucht den Handkragen. Beim Wechsel wird er automatisch eingeblendet."},
    {L"Hände",Field::switchPart,story::bareHands,L"Wähle Handschuhe oder eine von zwei Hautvarianten. Das Armband passt sich automatisch an."},
    {L"Armband links",Field::switchPart,story::bracelet,L"Schmales Band am linken Handgelenk. Die Form passt sich der Handvariante an."},
    {L"Kordel rechts",Field::switchPart,story::strap,L"Hängt an der rechten Hüfte bis zum Oberschenkel. Die Kordel und ihr Anhänger wechseln zusammen."},
    {L"Hände auf den Schultern",Field::switchPart,story::hideCollar,L"Beim Ausblenden wechselt Fragile zum geschlossenen Oberteil. Die Handschuhe bleiben unverändert."},
    {L"Frisur",Field::switchPart,story::wetHair,L"Fragiles kurze Haare im trockenen oder nassen Look. Die Dusche verwendet ein separates Modell."}
};
struct Session {
    Looks running{},saved{},draft{};
    int current{};
    bool deferred() const {return draft.figure!=running.figure;}
    int pageCount() const {return draft.sam() || draft.isSoldier() || draft.isFragile()?1:draft.isBandit()?(draft.experimental()?5:3):draft.experimental()?4:3;}
    int start(int tab) const {
        if (!tab) return 0;
        if (draft.sam()) return 1;
        if (draft.isSoldier()) return int(std::size(soldierOutfit))-int(!infantry::hasPatches(draft.visual()));
        if (draft.isFragile()) return int(std::size(fragileOutfit));
        if (draft.isBandit()) {
            const int first=draft.experimental()?10:8;
            if (tab==1) return first;
            const int detail=first+int(std::size(banditArmor));
            if (tab==2) return detail;
            if (!draft.experimental()) return detail+int(std::size(safeDetails));
            return detail+int(std::size(banditDetails))+1+(tab==3?0:tab==4?9:16);
        }
        const int mainEnd=int(std::size(porterMain));
        const int detailEnd=mainEnd+int(std::size(porterDetails));
        if (tab==1) return mainEnd;
        if (tab==2) return detailEnd;
        return detailEnd+(tab==3?(draft.experimental()?10:6):18);
    }
    int count() const {return start(pageCount());}
    int section() const {
        int tab=0;
        while (tab+1<pageCount() && current>=start(tab+1)) ++tab;
        return tab;
    }
    Entry entry(int i) const {
        if (draft.isSoldier()) return soldierOutfit[i];
        if (draft.isFragile()) return fragileOutfit[i];
        if (i<start(1)) {
            if (!draft.isBandit()) return porterMain[i];
            return i==1?portraitChoice:banditOutfit[i?i-1:0];
        }
        if (draft.isBandit()) {
            if (i<start(2)) return banditArmor[i-start(1)];
            if (i<start(3)) {
                const int n=i-start(2);
                if (!draft.experimental()) return safeDetails[n];
                return n==int(std::size(banditDetails))?roomChoice:banditDetails[n];
            }
            // Scanner lives in Details in both modes.
            return sharedGear(i-start(3)+(i<start(4)?8:9),true);
        }
        if (i<start(2)) return porterDetails[i-start(1)];
        constexpr int basic[]={8,9,14,17,15};
        const auto rackRow=start(3)-1;
        if (i==rackRow) return entries[4];
        return draft.experimental()?sharedGear(i-start(2)+8-int(i>rackRow),false):entries[basic[i-start(2)]];
    }
    void selectFigure(Figure target) {
        draft=saved;
        draft.figure=target;
        draft.preset=!draft.sam();
        current=0;
    }
    void change(int delta);
    void action(int key);
    Bits preview() const {return deferred()?(saved.figure==running.figure?saved:running).visual():draft.visual();}
    void cancel(){draft=saved;current=0;}
    const wchar_t* label(int index) const;
};
using Visibility=void(*)(void*,BYTE,const DWORD*);
using Baggage=void(*)(const BYTE*,BYTE,DWORD);
using NativeStep=void(*)(BYTE*);
using SetPart=void(*)(BYTE*,BYTE);
using BeginChange=void(*)(BYTE*,DWORD);
using Focus=BYTE(*)(void*,int,BYTE,BYTE);
using BindType=void(*)(BYTE*,BYTE);
struct Native {Visibility entity; Baggage slot; NativeStep step; SetPart part; Focus focus;
    BeginChange begin; NativeStep end; BindType bind;};
using AcceptAction=void(*)(void*,unsigned);
// Menu ticks identify the existing 3D view. They never open a menu.
enum class View : unsigned { none,cargo,costume };
using ViewTick=void(*)(BYTE*,float);
// Two optional consumers. No widget, actor or camera pointers survive a callback.
struct Viewport {
    using Draw=void(*)(BYTE*,int,const void*);
    using GetCamera=BYTE*(*)();
    using SetAngles=void(*)(BYTE*,float,float,float,DWORD,int);
    using BlendIn=void(*)(BYTE*,BYTE,BYTE,float,float,DWORD);
    using BlendOut=void(*)(BYTE*,BYTE,float,DWORD);
    BlendIn blendIn{};
    BlendOut blendOut{};
    Draw draw{};
    GetCamera camera{};
    SetAngles angles{};
    uintptr_t cameraClass{};
    bool clean{},drag{},closeup{};
    static constexpr WORD outfitFull=283;
    std::atomic<Bits> framing{};
    std::atomic<ULONGLONG> restoreBy{};
    std::atomic<unsigned> collisions{};
    std::atomic<unsigned> nearFrames{},nearSeen{},lastParam{};
    std::atomic<Bits> lease{},motion{};
    std::atomic<unsigned> hidden{},samples{},requests{},applied{},invalid{};
    std::atomic<unsigned> epoch{1};
    // Accessed by the native camera callback only.
    unsigned originId{};
    float homePitch{},homeYaw{};
    bool active() const noexcept;
    void release() noexcept {
        const auto previous=lease.exchange(0);
        if ((previous&3)==unsigned(View::costume) && framing.load())
            restoreBy=GetTickCount64()+1000;
        motion=0;framing=0;++epoch;
    }
    void renew(View source,ULONGLONG now) noexcept {
        lease=source==View::none?0:((now+650)<<2)|static_cast<unsigned>(source);
    }
    void rotate(int yaw,int pitch) noexcept;
};
inline constexpr DWORD widgetCall=0x235cff6,drawWidget=0x2355a40,camCall=0xeeaf48,
    getCamera=0xda1300,setAngles=0xf2a9f0,camTable=0x324f718;
void onWidget(BYTE*,int,const void*);
BYTE* onCamera(BYTE*);
inline constexpr DWORD blendInCall=0xeebb40,blendOutCall=0xeebb5a,blendInTarget=0xf1e650,blendOutTarget=0xf1e730;
void onBlendIn(BYTE*,BYTE,BYTE,float,float,DWORD);
void onBlendOut(BYTE*,BYTE,float,DWORD);
struct GameView {
    Viewport viewport{};
    bool enabled{};
    uintptr_t equipmentClass{},menuClass[2]{};
    ViewTick step[2]{};
    Baggage children{};
    std::atomic<Bits> pulse{},draft{},held{};
    std::atomic<unsigned> observedBody{};
    std::atomic<unsigned> frames[2]{},parts{},packages{},matches{},updates{};
    std::atomic<Bits> latest{},failures{};
    std::atomic<unsigned> normalGear{},normalCargo{},samFeet{};
    static constexpr Bits signature=bit(59),isBandit=bit(58),isFragile=bit(57),isSoldier=bit(56),valueMask=bit(54)-1;
    static constexpr Bits marker(Figure f) {
        return f==Figure::soldier?isSoldier:f==Figure::fragile?isFragile:f==Figure::bandit?isBandit:0;
    }
    static bool matchesBody(Bits value,Figure f) {
        return f!=Figure::sam && (value&(signature|isSoldier|isFragile|isBandit))==(signature|marker(f));
    }
    static_assert(((all|armor::allowed|story::allowed|infantry::allowed)&~valueMask)==0);
    static Bits encode(View kind,const Looks& style) noexcept {
        return kind==View::none || style.sam()?0:
            (static_cast<Bits>(kind)<<60)|signature|marker(style.figure)|style.visual();
    }
    View recent(ULONGLONG now,ULONGLONG window=450) const noexcept {
        const Bits p=pulse.load();
        // The game may publish its tick just after the UI sampled the clock.
        return enabled && p && (p>>2)<=now+50 && (p>>2)+window>=now?
            static_cast<View>(p&3):View::none;
    }
    // Menu-only request. A change of body is debounced independently of gear edits.
    // Zero means the original field binding. Only numbers cross the thread boundary.
    // Reserved claim for restoring the scene to the live actor when a saved
    // switch is still pending. Real claims always include a menu kind and time.
    static constexpr Bits restoreOnly=7;
    std::atomic<Bits> intent{},tried{},claim{};
    std::atomic<unsigned> alternate{},swaps{},returned{},refused{},bindFailure{};
    std::atomic<unsigned> terminalFrame{};
    static constexpr unsigned code(Figure f) noexcept {return 1u+static_cast<unsigned>(f);}
    Figure shown() const noexcept;
    bool filtering() const noexcept {return draft.load() || (intent.load() && held.load());}
    void select(View source,Figure target,ULONGLONG now) noexcept {
        if (source==View::none) {intent.store(0);return;}
        const Bits id=(static_cast<Bits>(source)<<3)|code(target);
        if ((intent.load()&31)!=id) intent.store(((now+420)<<5)|id);
    }
    Bits current(Figure body) const noexcept;
    Bits current(bool bandit) const noexcept {return current(bandit?Figure::bandit:Figure::porter);}
};
inline constexpr DWORD sceneArtCall=0xe6227a,artBinding=0x130310;
extern "C" void sceneArtRelay();
extern "C" BYTE* sceneArtReturn;
extern "C" BYTE* chooseSceneUnit(const BYTE*,const BYTE*,const BYTE*,const BYTE*) noexcept;
inline constexpr DWORD sceneEntityCall=0xeedadb,sceneCargoCall=0xeedcbb,childVisibility=0x11999c0;
inline constexpr DWORD cargoTable=0x32cd9e8,costumeTable=0x32c0280,
    sceneTable=0x324ef08,equipmentTable=0x324f020,cargoStep=0x156d930,costumeStep=0x1496ee0;
void onCargoTick(BYTE*,float);
void onCostumeTick(BYTE*,float);
unsigned selectFace(BYTE*,const DWORD*,bool,int,unsigned,bool split=false);
void onSceneEquipment(void*,BYTE,const DWORD*,uintptr_t);
void onSceneCargo(const BYTE*,BYTE,DWORD,BYTE*);
inline constexpr DWORD listFinishCall=0x15066af,trimList=0x232b810;
// Native DSUICostumeCustomizeMenuFunction_OnPressCancel. Use the live
// instance exclusively in the costume tick. Only a visit number crosses threads.
inline constexpr DWORD outfitCancel=0x1498720,uiRegistry=0x623ebf8;
struct OutfitExit {
    using Cancel=void(*)(BYTE*);
    Cancel cancel{};
    const BYTE* rootSlot{}; // address of a slot in the executable
    bool enabled{};
    std::atomic<unsigned> visit{1},result{};
    std::atomic<Bits> pending{},fadeUntil{};
    void invalidate() noexcept { ++visit;pending.store(0);fadeUntil=0; }
    bool covering(ULONGLONG now) noexcept;
    bool request(unsigned owner,ULONGLONG now) noexcept;
    void tick(BYTE* menu,ULONGLONG now) noexcept;
};
struct Terminal {
    OutfitExit back{};
    using Trim=BYTE(*)(BYTE*,BYTE*,DWORD*,int);
    using Child=BYTE*(*)(BYTE*,BYTE*,DWORD*,int);
    using Fill=void(*)(BYTE*,BYTE*,BYTE,const char**,BYTE);
    using MakeString=const char**(*)(const char**,const char*);
    using DropString=void(*)(const char**);
    using SetString=BYTE(*)(BYTE*,BYTE*,const char**);
    Trim trim{};Child child{};Fill fill{};
    MakeString makeString{};DropString dropString{};SetString setString{};
    const char* empty{};
    bool enabled{};
    // Identity only. No cached source is ever dereferenced.
    std::atomic<uintptr_t> identity{};
    std::atomic<Bits> stamp{};
    std::atomic<unsigned> built{},opened{},rows{},resolved{},observed{};
    std::atomic<bool> selected{};
    bool matches(const void*,int) const;
};
BYTE finishList(BYTE*,BYTE*,DWORD*,int);
// The field update visits cargo slot 4 before its attached-entity loop.
// Collect the original requests, never the result of our own visibility filter.
struct WearCycle {
    bool enabled{};
    std::atomic<unsigned> pending{},stable{},serial{};
    void begin(unsigned binding) noexcept;
    void sample(unsigned slot,BYTE show) noexcept;
    Bits apply(Bits look,unsigned binding,bool soldier=false) const noexcept;
};
struct ScannerView {
    bool enabled{};
    const BYTE* armType{};
    const BYTE* bodyType{};
    // Packed identity token and seven root requests. Never dereference across callbacks.
    std::atomic<Bits> hidden{},rejected{};
    std::atomic<unsigned> report{},switches{},restores{},failures{};
};
struct CylinderView {
    using Lookup=BYTE*(*)(BYTE*,const BYTE*);
    Lookup lookup{};
    const BYTE* type{};
    // Equality token plus only those parts hidden by us. Never dereference a saved address.
    std::atomic<Bits> hidden{};
    std::atomic<unsigned> report{};
};
constexpr Bits baseOutfit(Figure f,Bits field) noexcept {
    if (f==Figure::soldier) return infantry::basic(field);
    return f==Figure::fragile?(story::basic|(field&story::wetHair)):gear|(field&faceMask);
}
// Opt in to attached cloth and small accessories. Never propagate inventory,
// weather, hard armor, cargo or the backpack into the room-only model.
constexpr Bits roomOutfit(Figure f,Bits field) noexcept {
    const Bits base=baseOutfit(f,field)|(f==Figure::porter?(field&splitEyes):0);
    if (!(field&roomDetails)) return base;
    if (f==Figure::porter) {
        // Seated forearms cross the left hip and both side pouches on the vest.
        // Keep the selected center pouch and straps only on the room copy of the vest.
        constexpr Bits roomVest=vestRig|vestLarge|vestSmall;
        Bits room=base|(field&(clips|bagL|bagR|waistMode|thighStraps|roomVest));
        // Preserve automatic waist plates even when only the hip pouches enabled them.
        if (equipment::waistSlot(field) && !equipment::waistSlot(room)) room|=waistOn;
        return room;
    }
    if (f==Figure::bandit)
        return base|equipment::protectedRig(field&(armor::rig|armor::wrist|armor::pouches));
    return base;
}
// Room selections are transient. No resource pointers survive the game call.
struct RoomSkin {
    bool enabled{};
    bool swim{};
    bool quickShower{};
    bool traceShower{};
    using ContinueSkip=bool(*)(BYTE*);
    ContinueSkip continueSkip{};
    std::atomic<unsigned> quickRequests{},quickFrame{};
    ShowerFade fade{};
    const BYTE* sequenceType{};
    std::atomic<unsigned> showers{},showerGuard{},showerSeen{};
    using ActorBind=void(*)(BYTE*,BYTE*);
    ActorBind bindActor{};
    std::atomic<unsigned> waterHair{};
    std::atomic<bool> showerActive{};
    std::atomic<Figure> active{Figure::sam};
    std::atomic<unsigned> visits{},guard{},observed{};
    std::atomic<Bits> mismatch{};
    bool matches(Figure f) const noexcept {
        return enabled && f!=Figure::sam && active.load()==f;
    }
};
struct State {
    RoomSkin room{};
    CylinderView cylinder{};
    ScannerView scan{};
    WearCycle worn[3]{};
    // Unique positive requests, low 19 bits in, next 19 forwarded to DS2.
    // Buckets: attached, detached, editor. No item references or per-frame I/O.
    std::atomic<Bits> routes[4][3]{};
    void noteRoute(Figure actor,unsigned bucket,unsigned slot,bool forwarded) noexcept {
        if (actor==Figure::sam || bucket>=3 || slot>=19) return;
        auto& recorded=routes[profileIndex(actor)][bucket];
        const Bits pair=bit(slot)|(forwarded?bit(19+slot):0);
        if ((recorded.load(std::memory_order_relaxed)&pair)!=pair)
            recorded.fetch_or(pair,std::memory_order_relaxed);
    }
    Terminal terminal{};
    GameView view{};
    // Written once at startup. Select only at an engine-initiated Suit rebuild.
    bool combined{},terminalSwitch{},gamepad{},confirmDiscard{};
    // A short-lived ticket for one idle Suit refresh. No game pointers cross threads.
    std::atomic<unsigned> lastType[2]{9u,9u};
    std::atomic<ULONGLONG> ticket{};
    std::atomic<bool> publishing{};
    std::atomic<unsigned> issuedFor{},declined{};
    // Static image address only. Never retain a live player or menu object.
    uintptr_t sceneClass{};
    std::atomic<unsigned> sceneTicks{},otherTicks{},sceneBinds{};
    // Let the stock 120-second post-bind wait finish even on an unrecognised route.
    static constexpr ULONGLONG refreshWindow=135000;
    std::atomic<unsigned> ownNext{},ownBind{},postFrames{},postCalls{},postReady{},postWaitMs{};
    std::atomic<bool> postSeen{};
    bool armRefresh(ULONGLONG now) noexcept;
    void expireRefresh(ULONGLONG now) noexcept {
        auto job=ticket.load();
        if (job && now>=(job>>3) && ticket.compare_exchange_strong(job,0)) declined=9;
    }
    // A new, confirmed visit supersedes an unconsumed idle request. Preserve
    // the saved target even if the user closes the new preview without saving.
    void newVisit() noexcept {
        ticket.store(0);
        view.claim.store(0);
        view.tried.store(0);
    }
    std::atomic<Figure> request{Figure::sam},bound{Figure::sam};
    std::atomic<Bits> privateLook[4]{};
    std::atomic<unsigned> selections{},rejected{},openFromTerminal{};
    std::atomic<unsigned long long> selectedAt{},readyAt{},bindAt[2]{},lastUpdate{},gap{};
    std::atomic<bool> waiting{},canOpen{};
    AcceptAction accept{};
    Bits appearance(bool bandit) const {return appearance(bandit?Figure::bandit:Figure::porter);}
    Bits appearance(Figure f) const {
        return combined?privateLook[profileIndex(f)].load(std::memory_order_acquire):look.load(std::memory_order_acquire);
    }
    void choose(const Looks& settings) {
        ticket.store(0);
        if (!settings.sam()) privateLook[profileIndex(settings.figure)].store(settings.visual(),std::memory_order_release);
        request.store(settings.figure,std::memory_order_release);
    }
    // Close the draft and publish the saved actor before releasing focus,
    // logging or making any other call that can let DS2 rebuild the suit.
    bool finishVisit(const Looks* saved,bool direct,ULONGLONG now) noexcept {
        publishing.store(true);
        view.select(View::none,Figure::sam,0);
        view.claim.store(0);
        if (saved) choose(*saved);
        const bool armed=direct && armRefresh(now);
        if (armed) view.tried.store(0);
        publishing.store(false);
        return armed;
    }
    Native native{};
    RouteTrace trace{};
    std::atomic<Bits> look{},seen{},blocked{},changed{},issues{};
    std::atomic<unsigned> faceStatus{},pairReport[2]{};
    std::atomic<unsigned> menus{},updates{},recognized{},bodies{};
    // Six visibility flags from the existing Create submenu. No UI pointers retained.
    std::atomic<unsigned> createSample{};
    std::atomic<bool> enabled{};
    Figure figure=Figure::porter; // Set once, before enabling callbacks.
    // Last native request by equipment slot. 0 unknown, 1 hidden by game,
    // 2 allowed by filter, 3 suppressed. Never implies renderer visibility.
    std::array<std::atomic<unsigned char>,20> signal{};
    std::atomic<Bits> observed{},mismatch{};
    std::atomic<Figure> sampledFigure{Figure::sam};
    std::atomic<unsigned> hairState{},hoodState[2]{},exoState[2]{};
    std::atomic<unsigned> hoodTrace[2]{},hoodMotion[2]{},exoCover[2][2]{};
    std::atomic<unsigned> samples{};
    std::atomic<bool> porterActive{};
    std::array<std::atomic<unsigned char>,4> cargoSignals{};

};
extern State state;
extern "C" BYTE* chooseBody(BYTE* original,const BYTE* variant,unsigned type) noexcept;
extern "C" void suitRelay();
extern "C" BYTE* suitReturn;
extern "C" bool shouldRefresh(const BYTE*) noexcept;
extern "C" void equalRelay();
inline constexpr DWORD suitTimer=0xe620a5;
extern "C" float suitWait(const BYTE* stream,float seconds) noexcept;
extern "C" void timerRelay();
extern "C" BYTE* equalReturn;
extern "C" BYTE* refreshReturn;
// Last opcode byte of the six-byte JE. Only its displacement is replaceable.
inline constexpr DWORD suitEqual=0xe624b9,equalResume=0xe625b3,refreshResume=0xe624be;
void onConfirm(void*,unsigned);
inline constexpr DWORD bodyJump=0xe62440,bodyResume=0xe62212,confirmJump=0x15105df,confirmAction=0x15105f0;
bool fixedModelPart(bool bandit,unsigned slot);
bool modelVisible(bool bandit,unsigned slot,Bits look);
inline constexpr DWORD sequenceComponentType=0x421c9d0;
inline constexpr DWORD actorBindCall=0x41ef63,actorBindTarget=0x40de50;
inline constexpr DWORD showerSkipCall=0x820805,continueSkipTarget=0x46ada0;
bool onShowerSkip(BYTE* event);
void onActorBind(BYTE*,BYTE*);
void onModel(BYTE*);
void onMainType(BYTE*,BYTE);
void onParallelType(BYTE*,BYTE);
BYTE onSecond(void*,int,BYTE,BYTE);
inline constexpr DWORD secondaryLookup=0x1505c85,mainTypeCall=0xe62240,parallelTypeCall=0xe622a3,bindType=0xec3b60;
void onEntity(void*,BYTE,const DWORD*,uintptr_t);
void onSlot(const BYTE*,BYTE,DWORD,BYTE*);
BYTE onFocus(void*,int,BYTE,BYTE);
inline constexpr DWORD packParentCall=0xf6f031,findComponent=0x11ffa0,backpackType=0x435d5a0;
inline constexpr DWORD eventCall=0xf6f135, exoCall=0xf6ec55, spareCall=0xf6ec78, modelCall=0xec3d03,
    focusCall=0x15103ca, itemCall=0x15104e3, entitySetter=0x1cc7e30,slotSetter=0x1194520,
    modelStep=0xec44d0,setPart=0x3478e0,terminalFocus=0x1505a60,
    beginChange=0x22a610,endChange=0x22a680,
    rightArmCall=0xf6eba2,leftArmCall=0xf6ebbe,rightWaistCall=0xf6ebe3,leftWaistCall=0xf6ebff;
enum class Status {unsupported,conflict,failed,critical,active};
Status install(BYTE* image,decltype(&FlushInstructionCache) flush=FlushInstructionCache);
void run(HMODULE,const wchar_t*,Looks,void(*log)(const char*) noexcept);
}
