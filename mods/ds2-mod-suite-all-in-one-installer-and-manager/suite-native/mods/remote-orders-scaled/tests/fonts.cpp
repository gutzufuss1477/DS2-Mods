#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cstdio>
#include "../src/overlay_layout.hpp"
static HFONT g_headingFont=nullptr, g_rowFont=nullptr, g_smallFont=nullptr;
static int paintScale=0;
static auto pCreateFontW=CreateFontW;
static auto pDeleteObject=DeleteObject;
static HFONT OverlayFont(int size,int weight,int scale){
    return pCreateFontW(-ds2layout::px(size,scale),0,0,0,weight,0,0,0,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
}
static void ReleaseOverlayFonts(){
    if(g_headingFont) pDeleteObject(g_headingFont);
    if(g_rowFont) pDeleteObject(g_rowFont);
    if(g_smallFont) pDeleteObject(g_smallFont);
    g_headingFont=g_rowFont=g_smallFont=0;
    paintScale=0;
}
static bool PrepareOverlayFonts(int scale){
    if(scale==paintScale && g_headingFont && g_rowFont && g_smallFont) return true;
    HFONT heading=OverlayFont(18,FW_MEDIUM,scale);
    HFONT row=OverlayFont(14,FW_MEDIUM,scale);
    HFONT small=OverlayFont(12,FW_NORMAL,scale);
    if(!heading||!row||!small){
        if(heading) pDeleteObject(heading);
        if(row) pDeleteObject(row);
        if(small) pDeleteObject(small);
        return false;
    }
    ReleaseOverlayFonts();
    g_headingFont=heading; g_rowFont=row; g_smallFont=small;
    paintScale=scale;
    return true;
}

static void check(HDC d, HFONT handle, int logical, int limit, int scale) {
    const auto prev=SelectObject(d,handle);
    assert(prev!=nullptr);
    LOGFONTW f{};
    assert(GetObjectW(handle,sizeof(f),&f)==sizeof(f));
    assert(f.lfHeight==-ds2layout::px(logical,scale));
    TEXTMETRICW m{};
    assert(GetTextMetricsW(d,&m));
    int room=ds2layout::px(limit,scale);
    if(logical==18) room=ds2layout::px(34,scale)-ds2layout::px(6,scale);
    if(logical==12) room=ds2layout::px(54,scale)-ds2layout::px(34,scale);
    assert(m.tmHeight<=room);
    SelectObject(d,prev);
}
int main(){
    auto dc=CreateCompatibleDC(nullptr);
    assert(dc!=nullptr);

    int runs=0;
    for(int size=810;size<=2700;++size) {
        assert(PrepareOverlayFonts(size));
        auto before=g_rowFont;
        assert(PrepareOverlayFonts(size));
        assert(g_rowFont==before);
        check(dc,g_headingFont,18,28,size);
        check(dc,g_rowFont,14,22,size);
        check(dc,g_smallFont,12,20,size);
        ++runs;
    }
    ReleaseOverlayFonts();
    ReleaseOverlayFonts();
    assert(!g_headingFont && !g_rowFont && !g_smallFont && !paintScale);
    DeleteDC(dc);
    std::printf("PASS %d Windows GDI font sets, three sizes, resize, reuse and cleanup\n",runs);
}
