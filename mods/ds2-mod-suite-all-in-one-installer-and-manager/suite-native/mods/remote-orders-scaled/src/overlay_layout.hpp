#pragma once
// One unit is 1/1080 of the original size. Zero selects the current client height.
namespace ds2layout {
constexpr int base = 1080;
constexpr int clamp(int v,int low,int high) { return v<low?low:(v>high?high:v); }
constexpr int px(int value,int scale) { return (value*scale+base/2)/base; }
inline bool blank(wchar_t ch) { return ch==L' '||ch==L'\t'||ch==L'\r'||ch==L'\n'; }
inline bool end(const wchar_t* p) {
    while(blank(*p)) ++p;
    return !*p || *p==L';' || *p==L'#';
}
inline bool token(const wchar_t* p,const wchar_t* s) {
    while(*s) {
        wchar_t ch=*p++;
        if(ch>=L'A' && ch<=L'Z') ch+=L'a'-L'A';
        if(ch!=*s++) return false;
    }
    return end(p);
}
inline int parse(const wchar_t* p) {
    if(!p) return 0;
    while(blank(*p)) ++p;
    if(token(p,L"auto")) return 0;
    if(token(p,L"1080p")) return 1080;
    if(token(p,L"1440p")) return 1440;
    if(token(p,L"2160p") || token(p,L"4k")) return 2160;
    int whole=0,frac=0,den=1;
    bool digits=false;
    while(*p>=L'0' && *p<=L'9') {
        digits=true;
        whole=clamp(whole*10+(*p++-L'0'),0,3);
    }
    if(*p==L'.'||*p==L',') {
        ++p;
        if(*p<L'0'||*p>L'9') return 0;
        while(*p>=L'0' && *p<=L'9') {
            if(den<1000000) { frac=frac*10+(*p-L'0'); den*=10; }
            ++p;
            digits=true;
        }
    }
    if(!digits||!end(p)) return 0;
    return clamp(whole*base+(frac*base+den/2)/den,810,2700);
}
struct Panel { int scale,x,y,width,height; };
inline Panel layout(int w,int h,int requested,unsigned shown,int total) {
    if(w<640||h<360) return {};
    if(shown>10) shown=10;
    const int rows=(static_cast<int>(shown)+1)/2;
    int panelHeight=66+rows*24;
    if(shown && total>static_cast<int>(shown)) panelHeight+=30;
    if(panelHeight<120) panelHeight=120;
    int s=clamp(requested?requested:h,810,2700);
    // Fit small or portrait windows even when a large preset is selected.
    if(px(448,s)+px(12,s)>w) s=clamp(w*base/461,810,s);
    if(px(88+panelHeight+12,s)>h) s=clamp(h*base/(89+panelHeight+12),810,s);
    const int width=px(420,s);
    return {s,w-width-px(28,s),px(88,s),width,px(panelHeight,s)};
}
}
