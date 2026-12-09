#pragma once
// Return -1 on malformed input. Never turn a typo into an enabled patch.
inline int parse_switch(const wchar_t* text) {
    while(*text==L' '||*text==L'\t')++text;
    if(*text!=L'0'&&*text!=L'1')return -1;
    const int value=*text++-L'0';
    while(*text==L' '||*text==L'\t')++text;
    return *text==0?value:-1;
}
