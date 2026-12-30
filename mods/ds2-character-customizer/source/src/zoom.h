#pragma once
#include <dwmapi.h>
#include <algorithm>
#include <cmath>
#pragma comment(lib, "dwmapi.lib")

namespace wardrobe {
// Normalized crop of the live DS2 scene. Coordinates never include the
// editor, another window, another application or the desktop.
struct Crop {
    double left{},top{},scale=1.;
    void move(double x,double y) {
        const double edge=1.-1./scale;
        left=std::clamp(x,0.,edge);
        top=std::clamp(y,0.,edge);
    }
    void wheel(int delta,double x,double y) {
        const double before=1./scale;
        scale=std::clamp(scale*std::pow(1.16,delta/double(WHEEL_DELTA)),1.,2.5);
        if (scale<1.0001) scale=1.;
        const double shift=before-1./scale;
        move(left+std::clamp(x,0.,1.)*shift,top+std::clamp(y,0.,1.)*shift);
    }
    RECT rect(const RECT& area) const {
        const auto w=area.right-area.left,h=area.bottom-area.top;
        const auto x=area.left+std::lround(left*w),y=area.top+std::lround(top*h);
        return {x,y,std::min(area.right,x+std::max(1L,std::lround(w/scale))),
                    std::min(area.bottom,y+std::max(1L,std::lround(h/scale)))};
    }
};
struct LiveZoom {
    HWND window{},source{};
    HTHUMBNAIL handle{};
    Crop crop{};
    RECT area{},last{};
    bool panning{},blocked{};
    POINT anchor{};
    double x{},y{};
    void reset() {
        if (window && IsWindowVisible(window)) ShowWindow(window,SW_HIDE);
        if (handle) DwmUnregisterThumbnail(handle);
        handle=nullptr;source=nullptr;crop={};panning=false;last={};
    }
    void start(POINT pt) {
        panning=true;anchor=pt;x=crop.left;y=crop.top;
    }
    void pan(POINT pt) {
        if (panning) crop.move(x-(pt.x-anchor.x)/(crop.scale*(area.right-area.left)),
                                y-(pt.y-anchor.y)/(crop.scale*(area.bottom-area.top)));
    }
    // DWM composites only the game's window. Nothing is copied back to the CPU.
    // Keep the transparent input surface and the controls above the crop.
    bool update(HWND game,HWND shield,POINT pos) {
        const int w=area.right-area.left,h=area.bottom-area.top;
        if (crop.scale<=1.) {reset();return true;}
        if (!window || !game || !shield || w<80 || h<80 || IsIconic(game)) return false;
        DWORD pid{};
        if (!GetWindowThreadProcessId(game,&pid) || pid!=GetCurrentProcessId()) return false;
        if (!handle) {
            if (FAILED(DwmRegisterThumbnail(window,game,&handle))) return false;
            source=game;
        }
        SIZE src{};RECT bounds{};
        if (game!=source || !GetWindowRect(game,&bounds) || FAILED(DwmQueryThumbnailSourceSize(handle,&src)) ||
            src.cx<=0 || src.cy<=0) return false;
        auto clip=crop.rect(area);
        OffsetRect(&clip,pos.x-bounds.left,pos.y-bounds.top);
        if (clip.left<0 || clip.top<0 || clip.right>src.cx || clip.bottom>src.cy) return false;
        RECT target=area;
        OffsetRect(&target,pos.x,pos.y);
        RECT prev{};
        if (!GetWindowRect(window,&prev) || !EqualRect(&prev,&target) || GetWindow(window,GW_HWNDPREV)!=shield) {
            if (!SetWindowPos(window,shield,target.left,target.top,w,h,SWP_NOACTIVATE)) return false;
            last={};
        }
        if (!EqualRect(&last,&clip)) {
            DWM_THUMBNAIL_PROPERTIES props{};
            props.dwFlags=DWM_TNP_RECTDESTINATION|DWM_TNP_RECTSOURCE|DWM_TNP_VISIBLE|DWM_TNP_OPACITY;
            props.rcDestination={0,0,w,h};props.rcSource=clip;props.fVisible=TRUE;props.opacity=255;
            if (FAILED(DwmUpdateThumbnailProperties(handle,&props))) return false;
            last=clip;
        }
        if (!IsWindowVisible(window)) ShowWindow(window,SW_SHOWNA);
        return true;
    }
};
}
