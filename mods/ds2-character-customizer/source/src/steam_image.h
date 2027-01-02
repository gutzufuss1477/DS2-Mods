#pragma once
#include <windows.h>
#include <cstddef>

namespace wardrobe::steam_image {
// PE virtual section ranges for the single supported Steam executable.
// Recheck the mapping against its live headers before publishing any target.
inline constexpr DWORD size=0x0b292000;
struct Range {
    DWORD start,bytes;
    constexpr bool contains(DWORD offset,size_t length) const {
        return length && offset>=start && length<=bytes && offset-start<=bytes-length;
    }
};
inline constexpr Range image{0,size},text{0x1000,0x2c14e33},
    constants{0x2c16000,0xda0d5c},data{0x39b7000,0x6a32c98};
constexpr bool valid(DWORD rva,bool code) {
    return image.contains(rva,8) && (code?text.contains(rva,8):
        constants.contains(rva,8) || data.contains(rva,8));
}
struct Target {
    DWORD offset;
    consteval Target(DWORD rva,bool code):offset(rva) {
        if (!valid(rva,code)) throw "DS2 target outside expected PE section";
    }
};
consteval Target functionAt(DWORD rva) {return {rva,true};}
consteval Target dataAt(DWORD rva) {return {rva,false};}
}
