#pragma once
#include "editor.h"
#include <cstdio>

namespace wardrobe {
// On the menu thread only. No keyboard focus, mouse capture or topmost window.
struct FadeWindow {
    HWND window{};
    HINSTANCE module{};
    HWND target{};
    unsigned previous{};
    bool visible{};
    static constexpr auto name=L"MaskedPorter.Fragile.Shower";
    static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM k,LPARAM l) {
        if (m==WM_NCHITTEST) return HTTRANSPARENT;
        if (m==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
        if (m==WM_PAINT) {
            PAINTSTRUCT ps{};
            const auto dc=BeginPaint(w,&ps);
            FillRect(dc,&ps.rcPaint,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            EndPaint(w,&ps);
            return 0;
        }
        return DefWindowProcW(w,m,k,l);
    }
    bool create(HINSTANCE instance) {
        WNDCLASSW wc{};
        wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=name;
        wc.hbrBackground=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        if (!RegisterClassW(&wc)) return false;
        module=instance;
        window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TRANSPARENT,
            name,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,module,nullptr);
        return window!=nullptr;
    }
    ~FadeWindow() {
        if (window) DestroyWindow(window);
        if (module) UnregisterClassW(name,module);
    }
    void hide() {
        if (visible) ShowWindow(window,SW_HIDE);
        previous=0;visible=false;
    }
    void draw(HWND game,unsigned alpha) {
        if (!alpha || !game || !window || GetForegroundWindow()!=game || !IsWindowVisible(game) || IsIconic(game)) {
            hide();return;
        }
        place(game,alpha);
    }
    void place(HWND game,unsigned alpha) {
        RECT area{},before{};
        POINT origin{};
        if (!GetClientRect(game,&area) || area.right<1 || area.bottom<1 || !ClientToScreen(game,&origin)) {
            hide();return;
        }
        const bool position=!visible || !GetWindowRect(window,&before) ||
            before.left!=origin.x || before.top!=origin.y ||
            before.right-before.left!=area.right || before.bottom-before.top!=area.bottom;
        if (previous!=alpha && !SetLayeredWindowAttributes(window,0,static_cast<BYTE>(alpha),LWA_ALPHA)) {
            hide();return;
        }
        previous=alpha;
        if (position) {
            if (!SetWindowPos(window,HWND_TOP,origin.x,origin.y,area.right,area.bottom,
                    SWP_NOACTIVATE|SWP_SHOWWINDOW)) {hide();return;}
            visible=true;
            RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_ERASE);
        }
    }
    void tick(HWND foreground,ULONGLONG now,void(*log)(const char*) noexcept) {
        auto& room=state.room;
        const auto start=room.fade.start.load();
        const bool active=start && room.showerActive.load() && room.swim && room.enabled &&
            state.enabled && state.request.load()==Figure::fragile && !room.showerGuard.load();
        if (active && !target && foreground) target=foreground;
        const unsigned alpha=active?room.fade.alpha(now):0;
        draw(target==foreground?target:nullptr,alpha);
        const bool opaque=active && alpha==255 && visible;
        room.fade.presented(start,now,opaque);
        if (opaque && !blackAt) blackAt=now;
        if (const auto requested=room.quickRequests.load();requested!=lastRequest) {
            char line[112]{};
            sprintf_s(line,"SHOWER | quick request=%u frame=%u afterBlackMs=%llu",
                requested,room.quickFrame.load(),blackAt?now-blackAt:0ull);
            log(line);lastRequest=requested;
        }
        if (active && report!=start) {
            report=start;covered=false;expired=false;
        }
        if (active && alpha==255 && !covered) {
            char note[148]{};
            sprintf_s(note,"SHOWER | blackout take=%08X frame=%u elapsed=%llu visible=%u",
                room.fade.shot.load(),room.fade.frame.load(),now-start,unsigned(visible));
            log(note);covered=true;
        }
        if (active && now>=start+ShowerFade::timeout && !expired) {
            log("SHOWER | blackout timeout, picture restored");expired=true;
        }
        if (!active && report) {
            char line[120]{};
            sprintf_s(line,"SHOWER | blackout ended elapsedMs=%llu sinceBlackMs=%llu",
                now-report,blackAt?now-blackAt:0ull);
            log(line);report=0;blackAt=0;target=nullptr;
        }
    }
    ULONGLONG report{},blackAt{};
    unsigned lastRequest{};
    bool covered{},expired{};
};
} // namespace wardrobe
