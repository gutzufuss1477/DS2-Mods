#pragma once
#include <windows.h>
#include <algorithm>
#include <iterator>
#include <string_view>
namespace wardrobe::language {
// WrittenLanguage is DS2's text setting. Read once before registering either UI.
// A missing or unknown value must use English, regardless of voice and OS.
inline bool german=false;
constexpr bool isGerman(LSTATUS status,DWORD value) noexcept {
    return status==ERROR_SUCCESS && value==4;
}
inline void init() noexcept {
    DWORD value=0,size=sizeof(value);
    const auto status=RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\KOJIMA PRODUCTIONS\\DEATH STRANDING 2 - ON THE BEACH",
        L"WrittenLanguage",RRF_RT_REG_DWORD,nullptr,&value,&size);
    german=isGerman(status,value);
}
inline const char* title() {return german?"Charaktereditor":"Character Editor";}
inline const char* subtitle() {return german?"Figur und sichtbare Ausrüstung auswählen.":"Choose a character and which gear to show.";}

// IDs and profiles are language independent. The existing immutable German
// labels are the keys. Only translate when drawing, including cached labels.
struct Line {std::wstring_view source;const wchar_t* english;};
inline constexpr Line lines[]={
#include "menu_strings.inc"
};
static_assert([]{
    for(size_t i=1;i<std::size(lines);++i)
        if (lines[i-1].source>=lines[i].source) return false;
    return true;
}());
inline const wchar_t* text(const wchar_t* s) noexcept {
    if (german || !s || !*s) return s;
    const std::wstring_view key(s);
    const auto it=std::lower_bound(std::begin(lines),std::end(lines),key,
        [](const Line& line,std::wstring_view value){return line.source<value;});
    return it!=std::end(lines) && it->source==key?it->english:s;
}
}
