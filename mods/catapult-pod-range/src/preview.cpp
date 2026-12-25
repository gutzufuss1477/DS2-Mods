#include "range.h"
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <numbers>
#include <bit>
#include <cstring>

namespace pod {
namespace {
Settings display{};
SRWLOCK frameLock = SRWLOCK_INIT;
Profile latest{};
ULONGLONG timestamp{};
ULONGLONG lastValid{};
ULONGLONG lastAim{};
constexpr wchar_t className[]=L"DS2.CatapultPodRange.Profile.05";
constexpr float width=436, height=166;
template<class T> T read(const Byte* p,size_t off) {
    return *reinterpret_cast<const T*>(p+off);
}
bool valid(const Byte* p) {
    const auto x=reinterpret_cast<uintptr_t>(p);
    return x>=0x10000 && x<0x00007fffffff0000ull && !(x&7);
}
bool build(Profile& view,const Point* points,unsigned count) {
    if (!points || count<2 || count>256) return false;
    const auto origin=points[0];
    float previous=0;
    for (unsigned j=0;j<count;++j) {
        const auto p=points[j];
        const auto dist=static_cast<float>(std::hypot(p.x-origin.x,p.y-origin.y));
        const auto z=static_cast<float>(p.z-origin.z);
        if (!(dist>=previous-0.25f && dist<2500 && std::abs(z)<2000) ||
            dist-previous>40) return false;
        view.along[j]=dist;
        view.up[j]=z;
        previous=dist;
    }
    if (previous<2) return false;
    view.metres=previous;
    view.height=view.up[count-1];
    view.count=count;
    return true;
}

// Past the brake the unmodified ballistic path is no longer a landing
// prediction. End the line at the first intersection with either limit.
void markBoundary(Profile& view) {
    if (!view.cargo || !view.guardRadius) return;
    const auto inside=[&](float x,float z) {
        return x<=view.guardRadius && std::hypot(x,z)<=view.spatialLimit;
    };
    for (unsigned j=1;j<view.count;++j) {
        if (inside(view.along[j],view.up[j])) continue;
        const auto x=[&](float t){return std::lerp(view.along[j-1],view.along[j],t);};
        const auto z=[&](float t){return std::lerp(view.up[j-1],view.up[j],t);};
        float lo=0,hi=1;
        for (unsigned k=0;k<18;++k) {
            const float t=(lo+hi)*0.5f;
            if (inside(x(t),z(t))) lo=t; else hi=t;
        }
        view.metres=view.along[j]=x(lo);
        view.height=view.up[j]=z(lo);
        view.count=j+1;
        view.limited=true;
        break;
    }
}
} // namespace

bool makeProfile(Profile& view,const Point* points,unsigned count,Movement velocity,
                 float drag,unsigned limit,bool cargo) {
    view={};
    const float speed=std::hypot(velocity.x,velocity.y);
    if (!(speed>0.1f && speed<200 && std::abs(velocity.z)<200)) return false;
    view.cargo=cargo;
    view.angle=std::atan2(velocity.z,speed)*180/std::numbers::pi_v<float>;
    view.limit=limit;
    // 0x1FA44EE gives the solver a 256-point buffer. Without a hit the
    // initial point plus 255 full steps also look like a valid curve.
    // A hit on the final step is indistinguishable, so be conservative.
    view.exhausted=count==256;
    if (!view.exhausted && build(view,points,count)) return true;
    // No reliable collision sample. Label the fallback explicitly and use
    // the same-height solution only when there is an upward launch angle.
    if (!(drag>0 && drag<1 && velocity.z>0.1f)) return false;
    view.estimate=true;
    constexpr double g=9.81;
    const auto horizontal=[=](double t) {return speed*(-std::expm1(-drag*t))/drag;};
    const auto z=[=](double t) {return (velocity.z+g/drag)*(-std::expm1(-drag*t))/drag-g*t/drag;};
    double low=0,high=60;
    for (int j=0;j<32;++j) {
        const double t=(low+high)*0.5;
        if (z(t)>0) low=t; else high=t;
    }
    view.count=81;
    for (unsigned j=0;j<view.count;++j) {
        const double t=high*j/(view.count-1);
        view.along[j]=static_cast<float>(horizontal(t));
        view.up[j]=static_cast<float>(z(t));
    }
    view.height=0;
    view.metres=view.along[view.count-1];
    return view.metres>2 && view.metres<2500;
}

// Read only on the action update thread. No game pointer is published to UI.
bool readPreview(Byte* image,Byte* action,Profile& view,float drag,const Settings& config) {
    if (read<DWORD>(action,0x198)!=2) return false;
    auto ref=read<Byte*>(action,0x328);
    if (!valid(ref)) return false;
    auto predictor=ref-0x20;
    if (read<Byte*>(predictor,0)!=image+0x33b1878) return false;
    Movement velocity{};
    std::memcpy(&velocity,predictor+0x50,sizeof(velocity));
    const auto arc=read<Byte*>(predictor,0x60);
    const Point* points=nullptr;
    unsigned count=0;
    if (predictor[0x69] && valid(arc) && read<Byte*>(arc,0)==image+0x3392878 &&
        read<Byte*>(arc,0x48)==read<Byte*>(predictor,0x48)) {
        const auto resource=read<Byte*>(arc,0x30);
        if (config.highVisibility && valid(resource) && read<Byte*>(resource,0)==image+0x33934b8 &&
            read<float>(resource,0xa0)==config.targetSize) {
            // The renderer reads the instance size at 0x1DA1C96.
            auto size=reinterpret_cast<volatile LONG*>(arc+0xa0);
            InterlockedCompareExchange(size,std::bit_cast<LONG>(config.targetSize),std::bit_cast<LONG>(10.0f));
        }
        count=read<unsigned>(arc,0x50);
        auto array=read<Byte*>(arc,0x58);
        if (valid(array)) points=reinterpret_cast<const Point*>(array);
    }
    const bool cargo=action[0x19c]==0;
    if (!makeProfile(view,points,count,velocity,drag,config.launchProfile(!cargo).metres,cargo)) return false;
    view.guardRadius=config.guardRadius();
    view.spatialLimit=config.cargoLimit;
    view.curveRGB=config.arcRGB;
    markBoundary(view);
    return true;
}

void publishPreview(const Profile& view) {
    if (!TryAcquireSRWLockExclusive(&frameLock)) return;
    timestamp=GetTickCount64();
    if (view.count>=2 || view.cargo!=latest.cargo || !lastValid || timestamp-lastValid>120) {
        latest=view;
        lastValid=view.count>=2?timestamp:0;
        lastAim=lastValid;
    }
    ReleaseSRWLockExclusive(&frameLock);
}

void endPreview(bool cargo) {
    if (!TryAcquireSRWLockExclusive(&frameLock)) return;
    if (latest.cargo==cargo) timestamp=lastValid=0;
    ReleaseSRWLockExclusive(&frameLock);
}

ULONGLONG currentPreview(Profile& view) {
    AcquireSRWLockShared(&frameLock);
    const auto updated=timestamp;
    if (updated) view=latest;
    ReleaseSRWLockShared(&frameLock);
    return updated;
}

bool recentPreview(Profile& view,bool cargo) {
    AcquireSRWLockShared(&frameLock);
    const bool found=lastAim && GetTickCount64()-lastAim<2000 && latest.cargo==cargo;
    if (found) view=latest;
    ReleaseSRWLockShared(&frameLock);
    return found;
}

void drawPreview(HDC dc,int w,int h,const Profile& view,bool de) {
    using namespace Gdiplus;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.ScaleTransform(static_cast<float>(w)/width,static_cast<float>(h)/height);
    const Color gold(0xff000000u|view.curveRGB), white(243,248,250), cyan(89,224,241), muted(179,203,214);
    const Color ink(9,20,30);
    g.Clear(ink);
    if (view.count>256) return;
    const bool outside=view.limited;
    const auto mark=outside?Color(255,156,71):cyan;
    SolidBrush strip(mark);
    g.FillRectangle(&strip,0,0,4,166);
    FontFamily family(L"Segoe UI");
    const auto label=[&](const wchar_t* text,float size,float x,float y,Color color,bool bold=false) {
        Font font(&family,size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
        SolidBrush brush(color);
        g.DrawString(text,-1,&font,PointF(x,y),&brush);
    };
    wchar_t txt[96]{};
    label(outside?(de?L"BIS ZUR FRACHTGRENZE":L"TO CARGO BOUNDARY"):
          view.estimate?(de?L"SCHÄTZUNG · EBENE":L"LEVEL ESTIMATE"):
                        (de?L"FLUGVORSCHAU":L"FLIGHT PREVIEW"),13,15,10,mark,true);
    if (view.count<2) {
        label(view.cargo?(de?L"FRACHT":L"CARGO"):L"SAM",13,365,10,muted,true);
        label(de?L"Kein Landepunkt":L"No landing point",25,14,47,white,true);
        label(de?L"Ändere den Zielwinkel leicht.":L"Adjust the launch angle slightly.",16,15,94,muted);
        return;
    }
    swprintf_s(txt,L"%.0f m",view.metres);
    label(txt,34,12,26,white,true);
    swprintf_s(txt,L"%.1f°",view.angle);
    label(txt,20,173,38,muted);
    if (outside) {
        label(de?L"Mit Bremse":L"Brake enabled",14,285,43,mark,true);
    } else if (!view.estimate) {
        swprintf_s(txt,de?L"Höhe  %+.0f m":L"Height  %+.0f m",view.height);
        label(txt,14,285,43,white,true);
    }
    if (outside) {
        swprintf_s(txt,L"LIMIT  %u m",view.guardRadius);
        label(txt,13,268,10,mark,true);
    }
    else label(view.cargo?(de?L"FRACHT":L"CARGO"):L"SAM",13,365,10,muted,true);
    constexpr float left=22,right=413,top=80,bottom=146;
    float low=0,high=3;
    for (unsigned j=0;j<view.count;++j) {
        low=std::min(low,view.up[j]);
        high=std::max(high,view.up[j]);
    }
    const float baseline=bottom+low*(bottom-top)/(high-low);
    const float span=std::max(static_cast<float>(view.limit),view.metres);
    PointF curve[256]{};
    Pen grid(Color(44,65,77),1);
    for (int j=0;j<=4;++j) {
        const float x=left+(right-left)*static_cast<float>(j)/4;
        g.DrawLine(&grid,x,top-5,x,bottom+6);
    }
    g.DrawLine(&grid,left,baseline,right,baseline);
    for (unsigned j=0;j<view.count;++j)
        curve[j]={left+view.along[j]*(right-left)/span,baseline-view.up[j]*(bottom-top)/(high-low)};
    Pen arc(gold,3.4f);
    if (view.estimate) arc.SetDashStyle(DashStyleDash);
    arc.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    g.DrawLines(&arc,curve,static_cast<int>(view.count));
    SolidBrush origin(white),fill(ink);
    g.FillEllipse(&origin,left-4,baseline-4,8.0f,8.0f);
    const auto last=curve[view.count-1];
    Pen circle(mark,2.8f);
    g.FillEllipse(&fill,last.X-8,last.Y-8,16.0f,16.0f);
    g.DrawEllipse(&circle,last.X-8,last.Y-8,16.0f,16.0f);
    g.FillEllipse(&strip,last.X-3,last.Y-3,6.0f,6.0f);
}

RECT panelRect(RECT area,const Settings& config) {
    const int w=area.right-area.left,h=area.bottom-area.top;
    const int requested=MulDiv(std::clamp(h,800,2200),static_cast<int>(config.hudScale),100);
    const int size=std::min({requested,w*1080/436,h*1080/166});
    const int pw=MulDiv(size,436,1080),ph=MulDiv(size,166,1080);
    const int x=area.left+std::min(w-pw,MulDiv(w,static_cast<int>(config.hudX),100));
    const int y=area.top+std::min(h-ph,MulDiv(h,static_cast<int>(config.hudY),100));
    return {x,y,x+pw,y+ph};
}

bool ensurePreviewWindow(HWND panel,HWND gameWindow) {
    const bool shown=IsWindowVisible(panel)!=FALSE;
    bool raise=!shown || !(GetWindowLongW(panel,GWL_EXSTYLE)&WS_EX_TOPMOST);
    // DS2 can be raised over the layered window even with fresh samples.
    // Check the real window flags, including after Alt+Tab or resizing.
    if (!raise && (GetWindowLongW(gameWindow,GWL_EXSTYLE)&WS_EX_TOPMOST)) {
        HWND above=panel;
        for (unsigned j=0;j<32 && (above=GetWindow(above,GW_HWNDPREV))!=nullptr;++j) {
            if (above==gameWindow) { raise=true; break; }
        }
    }
    if (!raise) return true;
    constexpr UINT flags=SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_NOOWNERZORDER|SWP_NOSENDCHANGING;
    if (!SetWindowPos(panel,HWND_TOPMOST,0,0,0,0,flags|SWP_SHOWWINDOW) ||
        !IsWindowVisible(panel) || !(GetWindowLongW(panel,GWL_EXSTYLE)&WS_EX_TOPMOST)) return false;
    noteEvent(shown?overlayRestored:overlayReady);
    return true;
}

namespace {
DWORD WINAPI runPreview(void* arg) {
    const auto module=static_cast<HMODULE>(arg);
    Gdiplus::GdiplusStartupInput startup;
    ULONG_PTR token{};
    if (Gdiplus::GdiplusStartup(&token,&startup,nullptr)!=Gdiplus::Ok) {
        noteEvent(overlayFailed);
        return 1;
    }
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW wc{};
    wc.hInstance=module;
    wc.lpfnWndProc=DefWindowProcW;
    wc.lpszClassName=className;
    if (!RegisterClassW(&wc)) { noteEvent(overlayFailed); Gdiplus::GdiplusShutdown(token); return 1; }
    HWND panel=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_TOPMOST,
        className,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,module,nullptr);
    if (!panel) { noteEvent(overlayFailed); Gdiplus::GdiplusShutdown(token); return 1; }
    const bool german=display.language==1 || (display.language==0 &&
                      PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_GERMAN);
    ULONGLONG last=0;
    RECT previous{};
    for (;;) {
        MSG msg{};
        while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
            if (msg.message==WM_QUIT) {
                DestroyWindow(panel);
                Gdiplus::GdiplusShutdown(token);
                return 0;
            }
            DispatchMessageW(&msg);
        }
        Profile view{};
        const auto updated=currentPreview(view);
        HWND window=GetForegroundWindow();
        DWORD pid{};
        RECT area{};
        POINT origin{};
        if (!updated || GetTickCount64()-updated>450 || !window || window==panel ||
            !GetWindowThreadProcessId(window,&pid) || pid!=GetCurrentProcessId() ||
            IsIconic(window) || !GetClientRect(window,&area) || !ClientToScreen(window,&origin) ||
            area.right<640 || area.bottom<400) {
            if (IsWindowVisible(panel)) ShowWindow(panel,SW_HIDE);
            last=0;
            Sleep(50);
            continue;
        }
        OffsetRect(&area,origin.x,origin.y);
        if (updated==last && EqualRect(&previous,&area)) {
            if (!ensurePreviewWindow(panel,window)) noteEvent(overlayFailed);
            Sleep(16);
            continue;
        }
        const RECT box=panelRect(area,display);
        SIZE dim{box.right-box.left,box.bottom-box.top};
        POINT dest{box.left,box.top};
        HDC desktop=GetDC(nullptr);
        HDC buffer=CreateCompatibleDC(desktop);
        HBITMAP bitmap=CreateCompatibleBitmap(desktop,dim.cx,dim.cy);
        HGDIOBJ old=bitmap?SelectObject(buffer,bitmap):nullptr;
        if (old) {
            drawPreview(buffer,dim.cx,dim.cy,view,german);
            POINT src{};
            BLENDFUNCTION blend{AC_SRC_OVER,0,static_cast<BYTE>((display.hudOpacity*255+50)/100),0};
            if (UpdateLayeredWindow(panel,desktop,&dest,&dim,buffer,&src,0,&blend,ULW_ALPHA)) {
                if (window==GetForegroundWindow() && !ensurePreviewWindow(panel,window)) noteEvent(overlayFailed);
                last=updated;
                previous=area;
            } else noteEvent(overlayFailed);
            SelectObject(buffer,old);
        }
        if (bitmap) DeleteObject(bitmap);
        if (buffer) DeleteDC(buffer);
        if (desktop) ReleaseDC(nullptr,desktop);
        Sleep(30);
    }
}
} // namespace

void startPreview(HMODULE module,const Settings& config) {
    display=config;
    HANDLE thread=CreateThread(nullptr,0,runPreview,module,0,nullptr);
    if (thread) CloseHandle(thread);
    else noteEvent(overlayFailed);
}
} // namespace pod
