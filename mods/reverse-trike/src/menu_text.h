#pragma once
// Read DS2's own text language once at startup. No registry writes.
// ELanguage on Steam 1.10.89.0 uses 4 for German. Unreadable or new
// languages default to English, independent of voice or Windows locale.
namespace menuText {
inline bool german=false;
constexpr bool selectGerman(LSTATUS status,DWORD value) noexcept {
    return status==ERROR_SUCCESS && value==4;
}
inline void init() noexcept {
    DWORD value=0,size=sizeof(value);
    LSTATUS status=RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\KOJIMA PRODUCTIONS\\DEATH STRANDING 2 - ON THE BEACH",
        L"WrittenLanguage",RRF_RT_REG_DWORD,nullptr,&value,&size);
    german=selectGerman(status,value);
}
inline const char* description(unsigned kind) noexcept {
    switch(kind){
    case 1:return german?
        "Elektrisches Dreirad mit zwei seitlichen Gepäckträgern. Sam behält seinen Rucksack während der Fahrt.":
        "Electric trike with two side racks. Sam keeps his backpack on while riding.";
    case 2:return german?
        "Dreirad mit zwei seitlichen Gepäckträgern und fest montierter Ladefläche am Heck für zusätzliche Fracht.":
        "Electric trike with two side racks and a fixed rear carrier for extra cargo.";
    case 3:return german?
        "Offener Sportwagen mit Heckträgern. Die Hauptfarbe gilt für die Karosserie, die Zweitfarbe für vordere Kotflügel und Felgen.":
        "Open-top sports car with rear racks. The main color covers the body. The second color covers the front fenders and rims.";
    default:return "";
    }
}
inline const char* receipt(unsigned kind) noexcept {
    switch(kind){
    case 1:return german?"Reverse Trike hergestellt.":"Reverse Trike fabricated.";
    case 2:return german?"Reverse Trike: Transporter hergestellt.":"Reverse Trike: Transporter fabricated.";
    case 3:return german?"Roadster hergestellt.":"Roadster fabricated.";
    default:return "";
    }
}
}
