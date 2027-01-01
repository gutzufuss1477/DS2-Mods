#include "editor.h"
#include "telemetry.h"
#include "framing.h"
#include "pad.h"
#include "language.h"
#include "zoom.h"
#include <windowsx.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cmath>

namespace wardrobe {
namespace {
constexpr int width=536,height=734,top=166,rowHeight=43;
constexpr int tabX=19,tabArea=498,tabY=65,tabH=42;
constexpr COLORREF base=RGB(9,19,30),panel=RGB(18,35,49),selected=RGB(19,65,86),
    white=RGB(234,245,253),blue=RGB(112,224,250),sub=RGB(166,191,208),warn=RGB(255,205,129);
constexpr const wchar_t* pageNames[]={L"Outfit",L"Trageweste",L"Ausrüstung",L"Zubehör"};
constexpr const wchar_t* banditPageNames[]={L"Outfit",L"Panzerung",L"Details",L"Geräte",L"Zubehör"};
struct Layout {
    int x,y,w,h;
    int localX(int mx) const {return MulDiv(mx,width,w);}
    int localY(int my) const {return MulDiv(my,height,h);}
};
Layout fit(int cw,int ch) {
    // Client pixels in the actual game window. Keep a narrow panel on
    // ultrawide monitors, clamp it on small and portrait windows.
    const int margin=std::max(8,ch/50);
    const int hLimit=std::min(ch-margin*2,std::max(655,MulDiv(ch,77,100)));
    const int w=std::max(1,std::min(cw-2*margin,MulDiv(hLimit,width,height)));
    const int h=std::max(1,MulDiv(w,height,width));
    return {margin,(ch-h)/2,w,h};
}
struct Menu {
    Session data{};
    HWND game{},win{},shield{},pad{};
    LiveZoom lens{};
    bool orbiting{};
    void updateLens() {
        if (!dragEnabled() || !shield || !game || lens.blocked || lens.crop.scale<=1.) {
            if (lens.handle || lens.crop.scale>1.) lens.reset();
            return;
        }
        POINT origin{};
        const bool fresh=state.view.viewport.active() && win && GetForegroundWindow()==win;
        if (!fresh) {lens.reset();return;}
        if (!ClientToScreen(game,&origin) || !lens.update(game,shield,origin)) {
            lens.reset();lens.blocked=true;
            if (log) log("VIEW | zoom unavailable, full view restored");
            if (pad) InvalidateRect(pad,nullptr,FALSE);
        }
    }
    int wheelRemainder{};
    void nativeWheel(int delta) {
        if (!canPortrait()) return;
        auto& p=state.view.viewport;
        if ((wheelRemainder<0 && delta>0) || (wheelRemainder>0 && delta<0)) wheelRemainder=0;
        wheelRemainder+=std::clamp(delta,-8*WHEEL_DELTA,8*WHEEL_DELTA);
        const int steps=wheelRemainder/WHEEL_DELTA;
        wheelRemainder%=WHEEL_DELTA;
        if (!steps) return;
        manualCamera();
        const auto next=unsigned(std::clamp(int(p.zoom.load())+steps,0,int(std::size(p.shots))-1));
        if (next==p.zoom.exchange(next)) return;
        if (pad) InvalidateRect(pad,nullptr,FALSE);
        if (log) {
            char report[72]{};
            sprintf_s(report,"CAMERA | zoom step=%u request=%u",next,unsigned(p.shots[next]));
            log(report);
        }
    }
    bool wheelScene(POINT pt,int delta) {
        if (!dragEnabled() || !game || !ScreenToClient(game,&pt) || !PtInRect(&lens.area,pt)) return false;
        if (canPortrait()) {nativeWheel(delta);return true;}
        if (lens.blocked || orbiting || lens.panning) return true;
        const auto& r=lens.area;
        lens.crop.wheel(delta,double(pt.x-r.left)/(r.right-r.left),double(pt.y-r.top)/(r.bottom-r.top));
        updateLens();
        if (pad) InvalidateRect(pad,nullptr,FALSE);
        if (log) {
            char info[80]{};
            sprintf_s(info,"VIEW | zoom=%d active=%d",int(lens.crop.scale*100+.5),int(lens.handle!=nullptr));
            log(info);
        }
        return true;
    }
    int padDown=-1;
    POINT orbitPos{};
    float yaw{},tilt{},startYaw{},startTilt{};
    void endDrag() {
        orbiting=false;lens.panning=false;padDown=-1;
        const HWND capture=GetCapture();
        if (capture && (capture==shield || capture==pad)) ReleaseCapture();
    }
    void pauseViewport() {
        endDrag();
        lens.reset();lens.blocked=false;wheelRemainder=0;
        state.view.viewport.release();
        if (pad) ShowWindow(pad,SW_HIDE);
        yaw=0;tilt=0;
    }
    bool dragEnabled() const {return usingGame() && state.view.viewport.drag;}
    bool canPortrait() const {
        return view==View::costume && dragEnabled() && state.view.viewport.closeup;
    }
    void resetFraming() {
        endDrag();lens.reset();manual=false;frameAt=0;
        if (yaw!=0.f || tilt!=0.f) turn(0,0);
        state.view.viewport.zoom=0;wheelRemainder=0;
        if (pad) InvalidateRect(pad,nullptr,FALSE);
    }
    void turn(float horizontal,float vertical) {
        if (!dragEnabled()) return;
        yaw=std::remainder(horizontal,6.2831853f);
        tilt=std::clamp(vertical,-.65f,.65f);
        state.view.viewport.rotate(int(std::lround(yaw*1000.f)),int(std::lround(tilt*1000.f)));
    }
    void dragScene(UINT m,WPARAM keys,int x,int y,int h) {
        if (m==WM_CANCELMODE || m==WM_CAPTURECHANGED) {orbiting=false;lens.panning=false;padDown=-1;return;}
        if (discard || !dragEnabled() || h<=0) return;
        if (m==WM_LBUTTONDOWN || m==WM_MBUTTONDOWN) inputMode(false);
        if (m==WM_MBUTTONDOWN) {
            resetFraming();
            return;
        }
        if (m==WM_RBUTTONDOWN && !orbiting && lens.handle && PtInRect(&lens.area,{x,y})) {
            lens.start({x,y});SetCapture(shield);return;
        }
        if (lens.panning) {
            if (m==WM_MOUSEMOVE && (keys&MK_RBUTTON)) {lens.pan({x,y});updateLens();}
            else if (m==WM_RBUTTONUP || !(keys&MK_RBUTTON)) endDrag();
            return;
        }
        if (m==WM_LBUTTONDOWN) {
            manualCamera();orbitPos={x,y};startYaw=yaw;startTilt=tilt;orbiting=true;
            if (shield) SetCapture(shield);
        } else if (orbiting && (m==WM_MOUSEMOVE || m==WM_LBUTTONUP)) {
            if (m==WM_MOUSEMOVE && !(keys&MK_LBUTTON)) {endDrag();return;}
            const auto nextYaw=startYaw-(x-orbitPos.x)*6.2831853f/h;
            const auto nextTilt=startTilt+(y-orbitPos.y)*2.0f/h;
            if (std::remainder(nextYaw,6.2831853f)!=yaw || std::clamp(nextTilt,-.65f,.65f)!=tilt)
                turn(nextYaw,nextTilt);
            if (m==WM_LBUTTONUP) endDrag();
        }
    }
    static constexpr int padWidth=350,padHeight=36;
    static int padHit(int x,int y) {
        if (y<0 || y>=padHeight || x<0 || x>=padWidth) return -1;
        return x>=257?1:x>=164 && x<253?0:-1;
    }
    void drawPad(HWND w) const {
        PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);
        RECT size{};GetClientRect(w,&size);
        auto saved=SaveDC(dc);
        SetMapMode(dc,MM_ANISOTROPIC);SetWindowExtEx(dc,padWidth,padHeight,nullptr);
        SetViewportExtEx(dc,size.right,size.bottom,nullptr);
        SetBkMode(dc,TRANSPARENT);SelectObject(dc,fonts[0]);
        wchar_t zoomText[32]{};
        if (canPortrait()) {
            constexpr const wchar_t* labels[]={L"Mausrad · Zoom",L"Torso · Reset",L"Schultern · Reset",L"Kopf · Reset"};
            wcscpy_s(zoomText,padMode && !state.view.viewport.zoom?L"LT / RT · Zoom":labels[std::min(3u,state.view.viewport.zoom.load())]);
        }
        else if (lens.blocked) wcscpy_s(zoomText,L"Ziehen zum Drehen");
        else if (lens.handle) swprintf_s(zoomText,L"%d %%  ·  Reset",int(lens.crop.scale*100+.5));
        else wcscpy_s(zoomText,L"Mausrad · Zoom");
        for (int i=0;i<3;++i) {
            RECT r{i==0?0:i==1?164:257,0,i==0?164:i==1?257:padWidth,padHeight};
            auto brush=CreateSolidBrush(i?selected:base);
            FillRect(dc,&r,brush);DeleteObject(brush);
            if (i) {r.left+=2;r.right-=2;}
            SetTextColor(dc,i?white:blue);
            DrawTextW(dc,language::text(i==0?zoomText:i==1?L"Vorne":L"Hinten"),-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        }
        RestoreDC(dc,saved);EndPaint(w,&ps);
    }
    Figure lastShown{},lastFigure{};
    bool late{};
    unsigned shownUpdates{},lastReported{};
    const wchar_t* file{};
    void(*log)(const char*) noexcept{};
    HFONT fonts[4]{};
    bool ioError{},viaTerminal{};
    unsigned terminalVisit{};
    int finishKey{};
    bool suspended{};
    ULONGLONG resumeBy{};
    unsigned resumeFrame{},suspendVisit{};
    void suspend() {
        if (suspended || !usingGame()) return;
        releasePort();frameAt=0;
        suspended=true;resumeBy=0;suspendVisit=state.terminal.back.visit.load();
        endDrag();pressed=false;finishKey=0;
        state.view.viewport.motion=0;lens.reset();
        if (pad) ShowWindow(pad,SW_HIDE);
        if (shield) ShowWindow(shield,SW_HIDE);
        if (win) ShowWindow(win,SW_HIDE);
        log("VIEW | suspended, draft retained");
    }
    enum class Resume {wait,restore,discard};
    Resume checkResume(ULONGLONG now,bool foreground) {
        auto& v=state.view;
        if (!suspended || !usingGame() || !state.enabled || !v.enabled ||
            suspendVisit!=state.terminal.back.visit.load()) return Resume::discard;
        const auto pageNow=v.recent(now);
        if (pageNow!=View::none && pageNow!=view) return Resume::discard;
        if (usingGame()) v.viewport.renew(view,now);
        if (!foreground) {resumeBy=0;return Resume::wait;}
        const auto frames=v.frames[view==View::costume?1:0].load();
        if (!resumeBy) {resumeBy=now+2300;resumeFrame=frames;}
        if (now>=resumeBy) return Resume::discard;
        return frames!=resumeFrame && pageNow==view && !state.lastType[0] && !state.lastType[1]?
            Resume::restore:Resume::wait;
    }
    void returnFocus(ULONGLONG now,bool foreground) {
        const auto action=checkResume(now,foreground);
        if (action==Resume::wait) return;
        if (action==Resume::restore && place(win,true) &&
            (SetForegroundWindow(win) || GetForegroundWindow()==win)) {
            suspended=false;checkBy=now+3600;switchGrace=now+3600;
            SetFocus(win);publish();cover();log("VIEW | resumed, draft retained");
            return;
        }
        log("VIEW | suspended menu no longer available");done(false);
    }
    View view=View::none;
    ULONGLONG checkBy{},reportAt{},switchGrace{};
    unsigned normalStart{};
    void afterView(ULONGLONG now) {
        if (!reportAt || now<reportAt) return;
        char msg[140]{};
        sprintf_s(msg,"VIEW | after close menuTicks=%u showGear=%05X showCargo=%u",
            state.sceneTicks.load()-normalStart,state.view.normalGear.load(),state.view.normalCargo.load());
        reportAt=0;log(msg);
    }
    unsigned startUpdates{};
    bool usingGame() const {return view!=View::none;}
    bool matches() const {return state.view.shown()==data.draft.figure;}
    bool freshOutfit(ULONGLONG now) const {
        const auto& v=state.view;
        return v.frames[1].load()!=v.terminalFrame.load() && v.recent(now)==View::costume;
    }
    bool readyForOutfit(ULONGLONG now) const {
        return freshOutfit(now) && state.view.enabled && state.combined && state.enabled.load() &&
            !state.lastType[0].load() && !state.lastType[1].load() && !state.waiting.load() &&
            !state.rejected.load() && state.selections.load() && !state.ticket.load();
    }
    void startView(ULONGLONG now) {
        auto& v=state.view;
        view=View::none;late=false;
        if (!readyForOutfit(now)) return;
        reportAt=0;switchGrace=0;v.draft.store(0);v.held=0;v.observedBody=0;v.select(View::none,Figure::sam,now);
        view=View::costume;
        {
            auto& p=v.viewport;
            p.release();p.lastParam=0;p.nearFrames=0;p.nearSeen=0;p.hidden=0;p.samples=0;p.requests=0;p.applied=0;p.invalid=0;
            v.parts=0;v.matches=0;v.packages=0;v.failures=0;v.latest=0;
            startUpdates=v.updates.load();checkBy=now+3600;
            lastReported=0;lastShown=v.shown();lastFigure=data.draft.figure;shownUpdates=startUpdates;
        }
    }
    void stopView(const char* reason) {
        releasePort();discard=0;choice=-1;frameAt=0;manual=false;acceptDiscard=false;
        suspended=false;resumeBy=0;
        pauseViewport();
        if (shield) ShowWindow(shield,SW_HIDE);
        auto& v=state.view;
        v.select(View::none,Figure::sam,0);
        if (view!=View::none) {
            v.normalGear=0;v.normalCargo=0;
            normalStart=state.sceneTicks.load();reportAt=GetTickCount64()+700;
        }
        v.draft.store(0);v.held=0;
        if (view!=View::none) {
            char msg[240]{};
            sprintf_s(msg,"VIEW | %s %s updates=%u gearChecks=%u hidden=%05X cargo=%u look=%llX drift=%llX",
                view==View::cargo?"cargo":"costume",reason,v.updates.load()-startUpdates,
                v.matches.load(),v.parts.load(),v.packages.load(),v.latest.load(),v.failures.load());
            log(msg);
            auto& p=v.viewport;
            sprintf_s(msg,"VIEW | viewport roots=%u camera=%u drag=%u applied=%u invalid=%u",
                p.hidden.load(),p.samples.load(),p.requests.load(),p.applied.load(),p.invalid.load());
            log(msg);
            if (view==View::costume && p.closeup) {
                sprintf_s(msg,"CAMERA | outfit last=%u zoom requests=%u observed=%u",
                    p.lastParam.load(),p.nearFrames.load(),p.nearSeen.load());
                log(msg);
            }
        }
        view=View::none;
    }
    void checkView(ULONGLONG now) {
        if (view==View::none) return;
        const auto& v=state.view;
        const bool expired=v.recent(now,1200)!=view || state.lastType[1].load()!=0 ||
            state.lastType[0].load()!=0 || state.bound.load()!=data.running.figure;
        // A suit reload may briefly suspend the entire menu. Do not close
        // during that pause. Filtering still requires an actual recent tick.
        if (expired && now<switchGrace && v.recent(now,1200)==View::none &&
            state.lastType[0].load()==0 && state.lastType[1].load()==0 &&
            state.bound.load()==data.running.figure) return;
        if (expired) {
            log("VIEW | game menu ended");
            done(false);return;
        }
        if (!usingGame()) return;
        if (auto sample=state.view.observedBody.exchange(0);sample && sample!=lastReported) {
            lastReported=sample;
            char note[128]{};
            sprintf_s(note,"VIEW | model=%s field=%s updates=%u",name(static_cast<Figure>(sample-1)),
                name(state.bound.load()),v.updates.load()-startUpdates);
            log(note);
        }
        if (lastShown!=v.shown()) {
            lastShown=v.shown();shownUpdates=v.updates.load();checkBy=now+2400;
            late=false;refresh();
        }
        const bool slow=now>=checkBy && (!matches() || (!data.draft.sam() && v.updates.load()==shownUpdates));
        if (slow!=late) {
            late=slow;refresh();
            log(late?"VIEW | no matching model yet, panel retained":"VIEW | model resumed");
        }
    }
    void reportScene(const char* event) const {
        if (!win || !state.sceneClass) return;
        char note[144]{};
        sprintf_s(note,"SCENE | %s | menuBinds=%u menuTicks=%u otherTicks=%u",event,
            state.sceneBinds.load(),state.sceneTicks.load(),state.otherTicks.load());
        log(note);
    }
    bool direct() const {return (viaTerminal || usingGame()) && state.terminalSwitch && state.combined;}
    int scroll{};
    void position() {scroll=data.start(data.section());}
    void refresh() {
        position();
        if (win) InvalidateRect(win,nullptr,FALSE);
    }
    void onBound(Figure bound) {
        if (data.saved.figure==bound) data.running=data.saved;
        else if (data.running.figure!=bound) {
            data.running=data.saved;
            data.running.figure=bound;
            data.running.preset=false;
        }
        refresh();
    }
    void publish() {
        if (view!=View::none) {
            // Keep native preview edits off the field body and out of the profile.
            auto& v=state.view;
            const auto now=GetTickCount64();
            if (data.draft.figure!=lastFigure) {
                if (lens.handle) {endDrag();lens.reset();if(pad)InvalidateRect(pad,nullptr,FALSE);}
                lastFigure=data.draft.figure;switchGrace=now+6000;checkBy=now+3600;late=false;shownUpdates=v.updates.load();
            }
            const auto previous=v.draft.load();
            const auto shown=v.shown();
            if (!usingGame() || shown==Figure::sam) v.held=0;
            else if (GameView::matchesBody(previous,shown)) v.held=previous;
            v.draft.store(usingGame()?GameView::encode(view,data.draft):0);
            v.select(usingGame() && state.terminalSwitch?view:View::none,data.draft.figure,now);
        } else if (state.combined) {
            // Never preview an unsaved different body on a live component.
            if (!data.running.sam() && data.running.figure==state.bound.load())
                state.privateLook[profileIndex(data.running.figure)].store(data.preview(),std::memory_order_release);
        } else state.look.store(data.preview(),std::memory_order_release);
        refresh();
    }
    void focus(int index) {
        int next=(index+data.count())%data.count();
        if (next==data.current) return;
        data.current=next;refresh();
    }
    unsigned exitOwner(bool explicitExit,ULONGLONG now) const {
        return explicitExit && viaTerminal && view==View::costume && freshOutfit(now) ?
            terminalVisit : 0u;
    }
    void done(bool save,bool explicitExit=false) {
        pressed=false;finishKey=0;
        if (save && !saveLooks(file,data.draft)) {
            ioError=true;log("EDITOR | save failed, previous selection retained");refresh();return;
        }
        const bool attempt=save && direct() && data.draft.figure!=state.bound.load();
        const auto owner=exitOwner(explicitExit,GetTickCount64());
        terminalVisit=0;
        if (owner && usingGame()) state.terminal.back.fadeUntil=GetTickCount64()+1200;
        stopView(save?"saved":"cancelled");
        reportScene("terminal close");
        viaTerminal=false;
        if (save) {
            data.saved=data.draft;
            if (state.combined) state.choose(data.saved);
            if (!data.deferred()) data.running=data.saved;
            char msg[180]{};
            sprintf_s(msg,"EDITOR | saved %s | Porter=%08llX Bandit=%08llX | original=%u experimental=%u visible=%08llX pending=%u",
                name(data.saved.figure),data.saved.porter,data.saved.bandit,unsigned(data.saved.preset),
                unsigned(data.saved.experimental()),data.saved.visual(),unsigned(data.deferred()));
            log(msg);
        } else log("EDITOR | cancelled");
        data.cancel();ioError=false;publish();
        if (win) {
            const bool active=GetForegroundWindow()==win;
            ShowWindow(win,SW_HIDE);
            if (active && IsWindow(game)) SetForegroundWindow(game);
        }
        if (attempt) {
            if (state.armRefresh(GetTickCount64())) {
                char note[100]{};
                sprintf_s(note,"REFRESH | armed target=%s",name(data.saved.figure));
                log(note);
            } else log("REFRESH | deferred, regular suit unavailable");
        }
        if (owner) {
            if (game && GetForegroundWindow()==game && state.terminal.back.request(owner,GetTickCount64()))
                log("TERMINAL | return requested");
            else state.terminal.back.fadeUntil=0;
        }
    }
    void switchTab(int i) {
        const int count=data.pageCount();
        if (!data.draft.sam()) focus(data.start((i+count)%count));
    }
    void change(int action) {
        const Bits before=data.draft.visual();
        if (action=='P' || action=='G' || action=='R' || action=='M') data.action(action);
        else data.change(action==VK_LEFT?-1:1);
        if (data.current==0 && (action==VK_LEFT || action==VK_RIGHT || action==VK_SPACE)) resetFraming();
        ioError=false;publish();
        char msg[195]{};
        sprintf_s(msg,"EDIT | %s | row=%d | changed=%08llX | look=%08llX",
            action=='P'?"armor":action=='G'?"basic":action=='R'?"original":action=='M'?"personal":"select",data.current,
            before^data.draft.visual(),data.draft.visual());
        log(msg);
    }
    PadPort port;
    PadInput padInput{};
    bool padMode{},connected{},attempted{},manual{};
    int choice=-1,discard{};
    bool acceptDiscard{};
    Shot plannedShot{};
    ULONGLONG frameAt{};
    void inputMode(bool controller) {
        if (controller==padMode) return;
        if (controller && log) log("PAD | first controller action");
        padMode=controller;choice=-1;actionFocus=ActionFocus::rows;
        refresh();
        if (pad) InvalidateRect(pad,nullptr,FALSE);
    }
    void releasePort() {
        port.release();padInput={};connected=false;attempted=false;
        inputMode(false);
    }
    void manualCamera() {manual=true;frameAt=0;}
    void planFrame(ULONGLONG now) {
        if (!state.autoCamera || !viaTerminal || !canPortrait() || manual || discard) return;
        plannedShot=shotFor(data.draft.figure,data.entry(data.current),data.draft.visual());
        frameAt=now+260;
    }
    void applyFrame(ULONGLONG now) {
        if (!frameAt || now<frameAt) return;
        if (manual || discard || suspended || !canPortrait() || !viaTerminal || now-frameAt>1200) {
            frameAt=0;return;
        }
        if (!matches() || state.view.recent(now)!=View::costume) return;
        frameAt=0;
        const float orientation=plannedShot.back?3.14159265f:0.f;
        if (plannedShot.zoom!=state.view.viewport.zoom.exchange(plannedShot.zoom) && pad) InvalidateRect(pad,nullptr,FALSE);
        if (yaw!=orientation || tilt!=0.f) turn(orientation,0.f);
    }
    void resolve(bool confirm) {
        const int action=discard;
        discard=0;acceptDiscard=false;pressed=false;finishKey=0;
        if (confirm && action) execute(action);
        else refresh();
    }
    bool losesEdits(int k) const {
        if (!state.confirmDiscard || !viaTerminal || data.draft==data.saved) return false;
        if (k==VK_ESCAPE) return true;
        if (data.draft.sam() || data.draft.preset) return false;
        // Changing only the selected figure or recalling an existing look
        // never destroys an edited outfit. Ignore those two fields.
        auto profile=data.draft;
        profile.figure=data.saved.figure;profile.preset=data.saved.preset;
        if (profile==data.saved) return false;
        if (k=='G') {
            auto next=data;next.action('G');
            return next.draft!=data.draft;
        }
        return k=='M' || k=='R' || (!data.current && (k==VK_LEFT || k==VK_RIGHT || k==VK_SPACE));
    }
    void key(int k) {
        if (discard) {
            if (k==VK_ESCAPE) resolve(false);
            else if (k==VK_LEFT || k==VK_RIGHT) {acceptDiscard=k==VK_RIGHT;refresh();}
            else if (k==VK_RETURN || k==VK_SPACE) resolve(acceptDiscard);
            return;
        }
        if (losesEdits(k)) {
            endDrag();frameAt=0;pressed=false;finishKey=0;
            discard=k;acceptDiscard=false;refresh();return;
        }
        execute(k);
    }
    enum class ActionFocus { rows, cancel, save };
    ActionFocus actionFocus=ActionFocus::rows;
    bool onActions() const {return actionFocus!=ActionFocus::rows;}
    bool moveController(int k) {
        const bool sam=data.draft.sam() && state.combined;
        if (onActions()) {
            if (k==VK_LEFT || k==VK_RIGHT) {
                actionFocus=k==VK_LEFT?ActionFocus::cancel:ActionFocus::save;
                refresh();return true;
            }
            if (k==VK_SPACE) {
                const bool save=actionFocus==ActionFocus::save;
                if (log) log(save?"PAD | save button A":"PAD | cancel button A");
                actionFocus=ActionFocus::rows;
                key(save?VK_RETURN:VK_ESCAPE);
                return true;
            }
            if (k==VK_UP || k==VK_DOWN) {
                actionFocus=ActionFocus::rows;
                padInput.stopRepeat=true;
                if (sam) choice=k==VK_UP?int(std::size(choices))-1:-1;
                else {
                    const int tab=data.section();
                    focus(k==VK_UP?data.start(tab+1)-1:data.start(tab));
                    planFrame(GetTickCount64());
                }
                refresh();return true;
            }
        }
        if (k!=VK_UP && k!=VK_DOWN) return false;
        // Put the action row in the focus order on every tab. Stop held
        // repeats at this boundary, and never mutate the last edited value.
        const bool end=sam?(k==VK_UP?choice<0:choice==int(std::size(choices))-1):
            (k==VK_UP?data.current==data.start(data.section()):data.current+1==data.start(data.section()+1));
        if (end) {
            choice=-1;actionFocus=ActionFocus::save;
            padInput.stopRepeat=true;frameAt=0;
            refresh();return true;
        }
        if (sam) {
            choice+=k==VK_UP?-1:1;
            refresh();return true;
        }
        return false;
    }
    void controller(const PadEvent& e) {
        if (!e.active() || pressed || orbiting || lens.panning || padDown>=0 || finishKey) return;
        inputMode(true);
        if (discard) {
            if (e.key!=VK_RETURN) key(e.key);
            return;
        }
        if (moveController(e.key)) return;
        if (data.draft.sam() && state.combined && e.key==VK_SPACE && choice>=0) {
            click(tabX+10,choiceTop+choice*choiceStep+10);return;
        }
        if (e.key==VK_CLEAR) {resetFraming();return;}
        if (e.key=='P' && !armorAction()) return;
        if (e.key) {
            if (e.key==VK_RETURN && log) log("PAD | save shortcut Menu");
            actionFocus=ActionFocus::rows;choice=-1;key(e.key);return;
        }
        if (e.zoom) nativeWheel(e.zoom*WHEEL_DELTA);
        if (e.yaw || e.pitch) {manualCamera();turn(yaw+e.yaw,tilt+e.pitch);}
    }
    void controls(ULONGLONG now) {
        if (!viaTerminal || suspended || !win || !IsWindowVisible(win) || GetForegroundWindow()!=win ||
            view!=View::costume || !state.enabled || terminalVisit!=state.terminal.back.visit.load() ||
            state.view.recent(now,1200)!=View::costume) {
            if (attempted) releasePort();
            return;
        }
        applyFrame(now);
        if (!state.gamepad) return;
        if (!attempted) {
            attempted=true;
            log(port.open(win)?"PAD | terminal XInput ready":"PAD | XInput unavailable, mouse and keys only");
        }
        if (!port.attached()) return;
        XINPUT_GAMEPAD value{};
        if (!port.poll(now,value)) {
            if (connected) {
                connected=false;padInput={};inputMode(false);
                log("PAD | disconnected");
            }
            return;
        }
        if (!connected) {
            connected=true;log("PAD | connected, waiting for neutral");
            log(!port.motorAttached()?"PAD | motor path unavailable":port.stopResult()==ERROR_SUCCESS?
                "PAD | motors stopped, preview quiet":"PAD | motor stop failed");
        }
        controller(padInput.sample(value,now));
    }
    void execute(int k) {
        switch(k) {
        case VK_UP:focus(data.current-1);break;
        case VK_DOWN:focus(data.current+1);break;
        case VK_HOME:focus(0);break;
        case VK_END:focus(data.count()-1);break;
        case VK_PRIOR:switchTab(data.section()-1);break;
        case VK_TAB:case VK_NEXT:switchTab(data.section()+1);break;
        case VK_LEFT:case VK_RIGHT:case VK_SPACE:case 'G':case 'R':case 'M':case 'P':change(k);break;
        case VK_RETURN:done(true,true);break;
        case VK_ESCAPE:done(false,true);break;
        default:return;
        }
        if (k!=VK_RETURN && k!=VK_ESCAPE) planFrame(GetTickCount64());
    }
    // Sam has no gear settings. Offer direct choices here without cycling
    // through (and loading) unrelated models. Same draft rules as the arrows.
    static constexpr Figure choices[]={Figure::porter,Figure::bandit,Figure::fragile};
    static constexpr int choiceTop=276,choiceStep=58,choiceHeight=50;
    int choiceHit(int x,int y) const {
        if (!data.draft.sam() || !state.combined || x<tabX || x>=tabX+tabArea || y<choiceTop) return -1;
        const int k=(y-choiceTop)/choiceStep;
        return k<int(std::size(choices)) && (y-choiceTop)%choiceStep<choiceHeight?k:-1;
    }
    static constexpr int armorY=top+8*rowHeight+12;
    static constexpr int rowStep() {return rowHeight;}
    bool armorAction() const {
        return data.draft.isBandit() && (data.section()==1 || (!data.section() && !data.draft.experimental()));
    }
    int hit(int x,int y) const {
        if (x<tabX || x>=tabX+tabArea || y<top) return -1;
        const int i=scroll+(y-top)/rowStep();
        return i<data.start(data.section()+1)?i:-1;
    }
    void click(int x,int y) {
        if (discard) {
            if (y>=390 && y<436) {
                if (x>=19 && x<262) resolve(false);
                if (x>=274 && x<517) resolve(true);
            }
            return;
        }
        if (x<tabX || x>=tabX+tabArea) return;
        if (const auto k=choiceHit(x,y);k>=0) {
            choice=-1;data.selectFigure(choices[k]);resetFraming();ioError=false;publish();
            return;
        }
        const int i=hit(x,y);
        if (i>=0) {focus(i);key(x>=300 && x<340?VK_LEFT:VK_RIGHT);}
        else if (armorAction() && y>=armorY && y<armorY+40) key('P');
        else if (y>=tabY && y<tabY+tabH) {switchTab((x-tabX)*data.pageCount()/tabArea);planFrame(GetTickCount64());}
        else if (y>=620 && y<657 && !data.draft.sam()) {
            if (x<181) key('G');
            if (x>=187 && x<349) key('R');
            if (x>=355) key('M');
        } else if (y>=670 && y<716) {
            if (x<262) key(VK_ESCAPE);
            if (x>=274) key(VK_RETURN);
        }
    }
    const wchar_t* hintText() const {
        const auto row=data.entry(data.current);
        if (ioError) return L"Profil konnte nicht gespeichert werden. Der Entwurf bleibt erhalten.";
        if (late) return padMode?L"Vorschau lädt noch. B zum Abbrechen.":L"Vorschau lädt noch. Esc zum Abbrechen.";
        if (onActions()) return L"Links / Rechts · Auswählen    A · Bestätigen    Oben / Unten · Zurück zur Liste";
        if (padMode && !discard && row.field==Field::character)
            return L"Steuerkreuz · Auswahl    A · Ändern    LB/RB · Seite\nRS · Drehen    LT/RT · Zoom    RS drücken · Reset";
        if (row.field==Field::character) {
            if (data.draft.sam()) return L"Sam trägt seine normale Ausrüstung. Wähle eine Figur für die Vorschau.";
            if (data.deferred() && !direct()) return L"Speichern und den Privatraum betreten und verlassen, um die Figur zu wechseln.";
            return L"Ziehen zum Drehen, Mausrad zum Zoomen. Enter übernimmt die Figur. M lädt deinen Look.";
        }
        if (row.field==Field::experimental && data.draft.experimental())
            return L"Freie Kombinationen sind aktiv. Teile können sich überschneiden oder schweben.";
        if (row.field==Field::tape && !(data.draft.visual()&(armor::plates&~armor::helmet)))
            return L"Zuerst eine Platte einblenden";
        if (row.field==Field::head) {
            const auto look=data.draft.visual();
            if (look&autoHood) return L"Die Kapuze geht bei Regen hoch und im Trockenen runter. Im Editor bleibt sie oben.";
            if (look&foldedHood) return L"Die Kapuze liegt im Nacken. Die Maske bleibt auf. Drehe die Figur für einen Blick von hinten.";
            if (look&hood) return L"Die Kapuze bleibt oben. Mit „Kapuze · Auto“ reagiert sie auf Regen.";
        }
        if (data.draft.isBandit() && (data.draft.visual()&autoHood)) {
            if (row.mask==armor::hoodSet) return L"Die Automatik wechselt im Spiel zwischen Kragen und Kapuze. Im Editor ist die Kapuze oben.";
            if (row.mask==armor::collar) return L"Die Automatik zeigt den Kragen bei abgelegter Kapuze. Ein fester Kragen beendet die Automatik.";
        }
        return row.detail;
    }
    void draw(HDC dc) const {
        auto rect=[&](int x,int y,int w,int h,COLORREF c) {
            RECT box{x,y,x+w,y+h};SetDCBrushColor(dc,c);FillRect(dc,&box,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        };
        auto text=[&](int x,int y,int w,int h,const wchar_t* s,int font,COLORREF color,UINT align=DT_LEFT) {
            RECT box{x,y,x+w,y+h};SelectObject(dc,fonts[font]);SetTextColor(dc,color);
            DrawTextW(dc,language::text(s),-1,&box,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|align);
        };
        const int saved=SaveDC(dc);SetBkMode(dc,TRANSPARENT);
        rect(0,0,width,height,base);rect(0,0,width,3,blue);
        const int idx=data.current,tab=data.section();
        const bool sam=data.draft.sam(),bandit=data.draft.isBandit(),freeMode=data.draft.experimental();
        const bool dirty=discard || data.draft!=data.saved;
        const bool loading=late || (usingGame() && !matches());
        const auto status=ioError?L"Speichern fehlgeschlagen":loading?L"Vorschau lädt …":
            dirty?L"Ungespeichert":L"Gespeichert";
        text(19,10,282,48,L"Charaktereditor",3,white);
        text(300,15,216,38,status,0,ioError || dirty?warn:blue,DT_RIGHT);
        if (discard) {
            rect(19,253,498,118,panel);
            const auto question=discard==VK_ESCAPE?L"Editor schließen?":discard=='G'?L"Zum Grundanzug wechseln?":
                discard=='R'?L"Original laden?":discard=='M'?L"Deinen gespeicherten Look laden?":L"Figur wechseln?";
            text(26,267,484,38,question,1,white,DT_CENTER);
            text(26,309,484,42,L"Die aktuellen Änderungen gehen dabei verloren.",0,sub,DT_CENTER);
            rect(19,390,243,46,acceptDiscard?panel:blue);
            rect(274,390,243,46,acceptDiscard?warn:panel);
            text(19,390,243,46,L"Weiter bearbeiten",1,acceptDiscard?white:base,DT_CENTER);
            text(274,390,243,46,L"Verwerfen",1,acceptDiscard?base:white,DT_CENTER);
            text(19,454,498,40,padMode?L"Links / Rechts wählen    A bestätigen    B zurück":
                L"Links / Rechts wählen    Enter bestätigen    Esc zurück",0,sub,DT_CENTER);
            RestoreDC(dc,saved);return;
        }
        const auto names=bandit?banditPageNames:pageNames;
        const int pages=data.pageCount();
        for (int i=0;i<pages;++i) {
            const int x=tabX+(i*tabArea+pages-1)/pages;
            const int w=tabX+((i+1)*tabArea+pages-1)/pages-x;
            rect(x,tabY,w-2,tabH,tab==i?selected:panel);
            if (tab==i) rect(x,tabY+tabH-3,w-2,3,blue);
            text(x,tabY,w-2,tabH,names[i],pages==5?0:1,i==tab?blue:sub,DT_CENTER);
        }
        // Reserve two lines so neither the rows nor hit targets move when hovering.
        RECT help{tabX+3,tabY+tabH+8,tabX+tabArea-3,top-4};
        SelectObject(dc,fonts[0]);
        SetTextColor(dc,ioError || late || (freeMode && data.entry(idx).field==Field::experimental)?warn:sub);
        DrawTextW(dc,language::text(hintText()),-1,&help,DT_WORDBREAK|DT_NOPREFIX);
        const int line=rowStep();
        for (int i=scroll;i<data.start(tab+1);++i) {
            const int y=top+(i-scroll)*line;
            const bool active=i==idx && choice<0 && !onActions();
            if (active || !((i-scroll)%2)) rect(tabX,y,tabArea,line-2,active?selected:panel);
            if (active) rect(tabX,y,3,line-2,blue);
            const auto row=data.entry(i);
            text(32,y,264,line-2,row.label,active?1:2,white);
            const auto arrows=active?blue:RGB(100,155,178);
            text(300,y,40,line-2,L"‹",1,arrows,DT_CENTER);
            text(477,y,40,line-2,L"›",1,arrows,DT_CENTER);
            const auto value=data.label(i);
            const bool hidden=!wcscmp(value,L"Ausgeblendet") || !wcscmp(value,L"Aus") || !wcscmp(value,L"Keine Tasche");
            text(337,y,143,line-2,value,0,row.field==Field::experimental && freeMode?warn:active?blue:hidden?sub:white,DT_CENTER);
        }
        if (armorAction()) {
            const bool full=(data.draft.visual()&armor::plates)==armor::plates;
            rect(tabX,armorY,tabArea,40,selected);
            text(tabX,armorY,tabArea,40,padMode?(full?L"View   Alle sechs Panzerteile ausblenden":L"View   Alle sechs Panzerteile einblenden"):full?L"P   Alle sechs Panzerteile ausblenden":L"P   Alle sechs Panzerteile einblenden",0,blue,DT_CENTER);
        }
        if (sam && state.combined) {
            constexpr const wchar_t* labels[]={L"Maskierter Porter",L"Bandit",L"Fragile"};
            static_assert(std::size(labels)==std::size(choices));
            text(19,229,498,34,L"Figur auswählen",1,blue);
            for (int i=0;i<int(std::size(choices));++i) {
                const int y=choiceTop+i*choiceStep;
                rect(tabX,y,tabArea,choiceHeight,choice==i?selected:panel);
                if (choice==i) rect(tabX,y,3,choiceHeight,blue);
                text(34,y,314,choiceHeight,labels[i],2,white);
                text(356,y,141,choiceHeight,choice==i?L"A   Ansehen":L"Ansehen  ›",0,blue,DT_RIGHT);
            }
            text(19,459,498,34,L"Deine anderen Figuren behalten ihre Looks.",0,sub);
        }
        rect(19,607,498,1,selected);
        if (!sam) {
            rect(19,620,162,37,panel);rect(187,620,162,37,panel);rect(355,620,162,37,panel);
            text(19,620,162,37,padMode?L"X   Grundanzug":L"G   Grundanzug",0,white,DT_CENTER);
            text(187,620,162,37,padMode?L"LS   Original":L"R   Original",0,white,DT_CENTER);
            text(355,620,162,37,padMode?L"Y   Mein Look":L"M   Mein Look",0,white,DT_CENTER);
        }
        const bool cancelSelected=actionFocus==ActionFocus::cancel;
        const bool saveSelected=actionFocus==ActionFocus::save;
        rect(19,670,243,46,cancelSelected?blue:selected);
        rect(274,670,243,46,!padMode || saveSelected?blue:selected);
        text(19,670,243,46,cancelSelected?L"A   Abbrechen":padMode?L"B   Abbrechen":L"Esc   Abbrechen",
             1,cancelSelected?base:white,DT_CENTER);
        text(274,670,243,46,saveSelected?L"A   Speichern":padMode?L"↓   Speichern":L"Enter   Speichern",
             1,!padMode || saveSelected?base:white,DT_CENTER);
        RestoreDC(dc,saved);
    }
    void render(HDC dc,int w,int h) const {
        // Map the layout into the destination before rasterizing fonts and
        // geometry. No 1x bitmap is enlarged on UHD or high-DPI monitors.
        int saved=SaveDC(dc);
        SetMapMode(dc,MM_ANISOTROPIC);
        SetWindowExtEx(dc,width,height,nullptr);
        SetViewportExtEx(dc,w,h,nullptr);
        draw(dc);
        RestoreDC(dc,saved);
    }
    POINT press{};
    bool pressed{};
    void pointer(HWND wnd,UINT m,WPARAM k,LPARAM l) {
        RECT r{};GetClientRect(wnd,&r);
        if (r.right<=0 || r.bottom<=0) return;
        if (m==WM_LBUTTONDOWN || m==WM_MOUSEWHEEL) inputMode(false);
        if (m==WM_MOUSEWHEEL) {
            key(GET_WHEEL_DELTA_WPARAM(k)>0?VK_UP:VK_DOWN);
            return;
        }
        const int x=MulDiv(GET_X_LPARAM(l),width,r.right);
        const int y=MulDiv(GET_Y_LPARAM(l),height,r.bottom);
        if (m==WM_LBUTTONDOWN) {press={x,y};pressed=true;}
        if (m==WM_LBUTTONUP && pressed) {
            pressed=false;
            if (std::abs(press.x-x)<12 && std::abs(press.y-y)<12) click(x,y);
        }
        else if (m==WM_MOUSEMOVE && !discard && !padMode) if (const int i=hit(x,y);i>=0) focus(i);
    }
    // The input window never takes keyboard focus. Only the native preview uses its drag coordinates.
    void cover() {
        if (!shield) return;
        RECT r{};POINT pos{};
        if (!usingGame() || !IsWindowVisible(win) || IsIconic(game) ||
            GetForegroundWindow()!=win || !GetClientRect(game,&r) || !ClientToScreen(game,&pos)) {
            ShowWindow(shield,SW_HIDE);
            if (pad) ShowWindow(pad,SW_HIDE);
            lens.reset();state.view.viewport.lease=0;return;
        }
        if (usingGame()) state.view.viewport.renew(view,GetTickCount64());
        const auto layout=fit(r.right,r.bottom);
        lens.area={layout.x+layout.w,0,r.right,r.bottom};
        HWND above=win;
        if (pad && dragEnabled()) {
            const auto a=fit(r.right,r.bottom);
            const int start=a.x+a.w+8;
            const int remaining=int(r.right)-start-8;
            const int w=std::min(MulDiv(a.h,padWidth,height),remaining);
            const int h=MulDiv(w,padHeight,padWidth);
            if (w>=190 && h>0) {
                SetWindowPos(pad,win,pos.x+start+(remaining-w)/2,pos.y+r.bottom-h-std::max(4,int(r.bottom)/100),
                    w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
                above=pad;
            } else ShowWindow(pad,SW_HIDE);
        } else if (pad) ShowWindow(pad,SW_HIDE);
        RECT prior{};
        if (!(IsWindowVisible(shield) && GetWindow(shield,GW_HWNDPREV)==above && GetWindowRect(shield,&prior)
            && prior.left==pos.x && prior.top==pos.y && prior.right==pos.x+r.right && prior.bottom==pos.y+r.bottom))
            SetWindowPos(shield,above,pos.x,pos.y,r.right,r.bottom,SWP_NOACTIVATE|SWP_SHOWWINDOW);
        updateLens();
    }
    void paint(HWND hwnd) {
        PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd,&ps);
        RECT r{};GetClientRect(hwnd,&r);
        int w=r.right,h=r.bottom;
        if (w>0 && h>0) {
            HDC back=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,w,h);
            if (back && bitmap) {
                auto old=SelectObject(back,bitmap);render(back,w,h);
                BitBlt(dc,0,0,w,h,back,0,0,SRCCOPY);SelectObject(back,old);
            } else render(dc,w,h);
            if (bitmap) DeleteObject(bitmap);
            if (back) DeleteDC(back);
        }
        EndPaint(hwnd,&ps);
    }
    bool place(HWND target,bool opening) const {
        RECT r{};POINT p{};
        if (!game || IsIconic(game) || !GetClientRect(game,&r) || r.right<320 || r.bottom<280 ||
            !ClientToScreen(game,&p)) return false;
        auto a=fit(r.right,r.bottom);
        RECT old{};
        if (!opening && GetWindowRect(target,&old) && old.left==p.x+a.x && old.top==p.y+a.y &&
            old.right-old.left==a.w && old.bottom-old.top==a.h) return true;
        return SetWindowPos(target,HWND_TOP,p.x+a.x,p.y+a.y,a.w,a.h,
                            SWP_NOACTIVATE|(opening?SWP_SHOWWINDOW:SWP_NOZORDER))!=FALSE;
    }
    bool show(HWND owner,unsigned visit) {
        if (!visit || visit!=state.terminal.back.visit.load() || !state.terminal.enabled || suspended) return false;
        game=owner;ioError=false;data.cancel();
        startView(GetTickCount64());
        if (view!=View::costume || visit!=state.terminal.back.visit.load()) {
            stopView("stale");return false;
        }
        viaTerminal=true;terminalVisit=visit;
        finishKey=0;pressed=false;publish();
        if (!place(win,true) || (!SetForegroundWindow(win) && GetForegroundWindow()!=win)) {
            done(false);log("EDITOR | focus unavailable");return false;
        }
        SetFocus(win);log("EDITOR | open");
        cover();reportScene("terminal open");
        InvalidateRect(win,nullptr,FALSE);
        return true;
    }
};
LRESULT CALLBACK windowProc(HWND w,UINT m,WPARAM k,LPARAM l) {
    if (m==WM_NCCREATE) {
        auto ptr=reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams;
        SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(ptr));
    }
    auto app=reinterpret_cast<Menu*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if (!app) return DefWindowProcW(w,m,k,l);
    if (m==WM_MOUSEWHEEL && app->discard) return 0;
    if (m==WM_MOUSEWHEEL) app->inputMode(false);
    if (m==WM_MOUSEWHEEL && app->wheelScene({GET_X_LPARAM(l),GET_Y_LPARAM(l)},GET_WHEEL_DELTA_WPARAM(k))) return 0;
    if (w==app->lens.window) {
        if (m==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
        if (m==WM_NCHITTEST) return HTTRANSPARENT;
        return DefWindowProcW(w,m,k,l);
    }
    if (w==app->pad) {
        if (m==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
        if (m==WM_PAINT) {app->drawPad(w);return 0;}
        if (m==WM_CAPTURECHANGED || m==WM_CANCELMODE) {app->padDown=-1;return 0;}
        if (m==WM_LBUTTONDOWN || m==WM_LBUTTONUP) {
            if (app->discard) return 0;
            app->inputMode(false);
            RECT r{};GetClientRect(w,&r);
            const int x=MulDiv(GET_X_LPARAM(l),Menu::padWidth,r.right);
            const int y=MulDiv(GET_Y_LPARAM(l),Menu::padHeight,r.bottom);
            const int i=x>=0 && x<160 && y>=0 && y<Menu::padHeight?
                ((app->lens.handle || app->canPortrait())?2:-1):Menu::padHit(x,y);
            if (m==WM_LBUTTONDOWN) {app->padDown=i;SetCapture(w);}
            else {
                if (i==2 && app->padDown==2) app->resetFraming();
                else if (i>=0 && i==app->padDown) {app->manualCamera();app->turn(i?3.14159265f:0.f,0.f);}
                app->endDrag();
            }
            return 0;
        }
        return DefWindowProcW(w,m,k,l);
    }
    if (w==app->shield) {
        if (m==WM_MOUSEACTIVATE) return app->dragEnabled()?MA_NOACTIVATE:MA_NOACTIVATEANDEAT;
        if (m==WM_LBUTTONDOWN || m==WM_LBUTTONUP || m==WM_RBUTTONDOWN || m==WM_RBUTTONUP || m==WM_MBUTTONDOWN || m==WM_MOUSEMOVE || m==WM_CAPTURECHANGED || m==WM_CANCELMODE) {
            RECT r{};GetClientRect(w,&r);
            app->dragScene(m,k,GET_X_LPARAM(l),GET_Y_LPARAM(l),r.bottom);return 0;
        }
        if (m==WM_SETCURSOR && app->dragEnabled()) {
            SetCursor(LoadCursorW(nullptr,app->lens.panning?IDC_SIZEALL:app->orbiting?IDC_SIZEWE:IDC_HAND));return TRUE;
        }
        if (m==WM_PAINT) {
            PAINTSTRUCT ps{};const auto dc=BeginPaint(w,&ps);
            FillRect(dc,&ps.rcPaint,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            EndPaint(w,&ps);return 0;
        }
        return DefWindowProcW(w,m,k,l);
    }
    if (m==WM_ERASEBKGND) return 1;
    if (m==WM_PAINT) {app->paint(w);return 0;}
    if (w==app->win) {
        switch (m) {
        case WM_CLOSE:if (app->viaTerminal && !app->suspended) app->key(VK_ESCAPE);else app->done(false);return 0;
        case WM_ACTIVATE:
            if (LOWORD(k)==WA_INACTIVE) {
                app->pressed=false;app->finishKey=0;
            }
            return 0;
        case WM_KEYUP:
            if (app->finishKey && app->finishKey==int(k)) {
                app->finishKey=0;
                if (IsWindowVisible(w) && GetForegroundWindow()==w) app->key(int(k));
                return 0;
            }
            break;
        case WM_KEYDOWN:
            app->inputMode(false);
            // Let go before returning focus. Never send a synthetic Esc or
            // let a held confirm reopen the selected terminal row.
            if (app->terminalVisit && (k==VK_RETURN || k==VK_ESCAPE)) {
                if (!(l&0x40000000)) app->finishKey=int(k);
                return 0;
            }
            if (!(l&0x40000000) || k==VK_UP || k==VK_DOWN) app->key(static_cast<int>(k));
            return 0;
        case WM_MOUSEWHEEL:case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_LBUTTONUP:
            app->pointer(w,m,k,l);return 0;
        case WM_SIZE:case WM_DPICHANGED:InvalidateRect(w,nullptr,FALSE);return 0;
        }
    }
    return DefWindowProcW(w,m,k,l);
}
void makeFonts(Menu& ui) {
    constexpr int sizes[]={16,18,18,30};
    for (int i=0;i<4;++i)
        ui.fonts[i]=CreateFontW(-sizes[i],0,0,0,i==1 || i==3?FW_SEMIBOLD:FW_NORMAL,FALSE,FALSE,FALSE,
            DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
}
}
void run(HMODULE instance,const wchar_t* file,Looks init,void(*log)(const char*) noexcept) {
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Menu app;
    app.file=file;app.log=log;app.data={init,init,init};
    WNDCLASSW wc{};wc.lpfnWndProc=windowProc;wc.hInstance=instance;
    wc.lpszClassName=L"MaskedPorter.Appearance.10";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if (!RegisterClassW(&wc)) {log("EDITOR | window class unavailable");return;}
    makeFonts(app);
    auto create=[&](DWORD extra) {
        return CreateWindowExW(WS_EX_TOOLWINDOW|extra,wc.lpszClassName,L"Masked Porter",WS_POPUP,
                                0,0,width,height,nullptr,nullptr,instance,&app);
    };
    app.win=create(0);
    app.pad=create(WS_EX_NOACTIVATE);
    app.lens.window=create(WS_EX_NOACTIVATE);
    app.shield=create(WS_EX_NOACTIVATE|WS_EX_LAYERED);
    if (app.shield && !SetLayeredWindowAttributes(app.shield,0,1,LWA_ALPHA)) {
        DestroyWindow(app.shield);app.shield=nullptr;
    }
    if (!app.win || !app.shield) {
        log("EDITOR | input windows unavailable");
    } else log("EDITOR | ready | terminal entry only");
    diag::Reporter telemetry;
    unsigned prevCreate=0,lastRoutes[2]{},lastUnknown=0;
    ULONGLONG nextLog=0;
    unsigned lastStage=0,priorPick=0,priorReject=0;
    unsigned priorRoom=0,priorRoomActors=0,priorShowers=0,priorSwimSeen=0,priorWaterHair=0;
    Bits priorRoomDiff=0;
    ULONGLONG priorReady=0;
    Bits lastSeen=0,lastBlocked=0,lastChanges=0,lastIssues=0;
    unsigned pendingVisit=0;
    ULONGLONG nextLayout=0,pending=0;
    unsigned prevSwaps=0,prevReturns=0;
    unsigned lastBuilt=0,lastResolved=0,lastOpened=0,lastObserved=0;
    Bits lastModel=~Bits{},lastMismatch=~Bits{};
    Figure lastFigure=Figure::sam;unsigned lastHair=0;
    unsigned lastCargo=0,lastFace=0;
    while (app.win && app.shield) {
        MSG msg{};
        while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        const auto t=GetTickCount64();
        HWND fg=GetForegroundWindow();
        DWORD pid{};GetWindowThreadProcessId(fg,&pid);
        bool playing=fg && fg!=app.win && pid==GetCurrentProcessId() &&
            !IsIconic(fg) && IsWindowVisible(fg) && !(GetWindowLongPtrW(fg,GWL_EXSTYLE)&WS_EX_TOOLWINDOW);
        if (const auto issued=state.issuedFor.exchange(0)) {
            char note[100]{};
            sprintf_s(note,"REFRESH | issued n=%u",issued);log(note);
        }
        if (const auto reason=state.declined.exchange(0)) {
            char note[100]{};
            sprintf_s(note,"REFRESH | deferred guard=%u",reason);log(note);
        }
        if (state.room.enabled) {
            const auto visit=state.room.visits.load(),actors=state.room.observed.load();
            const auto showers=state.room.showers.load(),seen=state.room.showerSeen.load();
            const auto wetHair=state.room.waterHair.load();
            if (state.room.traceShower)
                telemetry.report(t,showers,state.room.showerActive.load(),seen,wetHair,state.room.showerGuard.load(),
                                 diag::observation.load(std::memory_order_relaxed),log);
            if (showers && (priorShowers!=showers || priorSwimSeen!=seen || priorWaterHair!=wetHair)) {
                char note[100]{};
                const auto guard=state.room.showerGuard.load();
                sprintf_s(note,"SHOWER | n=%u body=%s guard=%u confirmed=%u waterHair=%u",showers,
                          guard?"Sam":"Fragile",guard,seen,wetHair);
                log(note);priorShowers=showers;priorSwimSeen=seen;priorWaterHair=wetHair;
            }
            const auto diff=state.room.mismatch.load();
            if (visit && (visit!=priorRoom || actors!=priorRoomActors || diff!=priorRoomDiff)) {
                char note[144]{};
                sprintf_s(note,"ROOM | n=%u body=%s guard=%u actors=%u mismatch=%llX",visit,
                          name(state.room.active.load()),state.room.guard.load(),actors,diff);
                log(note);
                priorRoom=visit;priorRoomActors=actors;priorRoomDiff=diff;
            }
        }
        const auto count=state.selections.load(std::memory_order_acquire);
        if (count!=priorPick) {
            const auto bound=state.bound.load();
            app.onBound(bound);
            char note[112]{};
            sprintf_s(note,"SWITCH | n=%u body=%s ms=%llu",count,name(bound),state.selectedAt.load());
            log(note);priorPick=count;
            app.reportScene("body selection");
        }
        const auto rejected=state.rejected.load();
        if (rejected!=priorReject) {
            log("SWITCH | unexpected Suit layout, kept original Body");
            priorReject=rejected;
        }
        const auto controllerTime=state.readyAt.load();
        if (controllerTime!=priorReady) {
            char note[112]{};
            sprintf_s(note,"TIME | NPC controllers ready ms=%llu",controllerTime);log(note);priorReady=controllerTime;
        }
        if (const auto gap=state.gap.exchange(0)) {
            char note[112]{};
            sprintf_s(note,"TIME | model update gap=%llu ms=%llu",gap,state.lastUpdate.load());log(note);
        }
        app.afterView(t);
        for (unsigned scene=0;scene<2;++scene) {
            static unsigned lastPair[2]{};
            const auto sample=state.pairReport[scene].load();
            if (sample && sample!=lastPair[scene]) {
                lastPair[scene]=sample;
                char note[96]{};
                sprintf_s(note,"PAIR | %s %s pair=%u check=%u",scene?"menu":"field",
                    sample&0x200?"Bandit":"Porter",(sample>>4)&15,sample&15);log(note);
            }
        }
        for (unsigned actor=0;actor<2;++actor) {
            static unsigned lastCover[2][2]{},lastTrace[2]{};
            for (unsigned scene=0;scene<2;++scene) {
                const auto report=state.exoCover[scene][actor].load();
                if (!report || lastCover[scene][actor]==report) continue;
                lastCover[scene][actor]=report;
                char line[128]{};
                sprintf_s(line,"EXO | %s %s | stage=%u allow=%u request=%03X shown=%03X",
                    scene?"menu":"field",actor?"Bandit":"Porter",report>>31?0u:report,
                    (report>>18)&1,(report>>9)&511,report&511);
                log(line);
            }
            const auto trace=state.hoodTrace[actor].load();
            if (trace && lastTrace[actor]!=trace) {
                lastTrace[actor]=trace;
                char line[128]{};
                sprintf_s(line,"HOOD | %s valid=%u phase=%u next=%u latch=%u rain=%u requests=%u blocks=%u",
                    actor?"Bandit":"Porter",trace>>31,trace&3,(trace>>2)&3,(trace>>4)&1,
                    (trace>>5)&1,(trace>>6)&127,(trace>>13)&127);
                log(line);
            }
            static unsigned lastExo[2]{};
            const unsigned exoReport=state.exoState[actor].load();
            if (exoReport && lastExo[actor]!=exoReport) {
                lastExo[actor]=exoReport;
                char line[96]{};
                sprintf_s(line,"EXO | field %s | slot 17 %s",actor?"Bandit":"Porter",
                    exoReport==1?"hidden by game":exoReport==2?"allowed":"hidden by outfit");
                log(line);
            }
            static unsigned lastMotion[2]{};
            const auto motion=state.hoodMotion[actor].load();
            if (motion && lastMotion[actor]!=motion) {
                lastMotion[actor]=motion;
                char line[128]{};
                const char* labels[]{"rest","native","warning","opening","closing","fallback",
                    "other slot","missing clip","mismatch or timeout"};
                const unsigned index=motion&0xff;
                sprintf_s(line,"HOOD | %s ClothA=%s guard=%u",actor?"Bandit":"Porter",
                    (motion>>31) && index<std::size(labels)?labels[index]:"pending",motion>>31?0u:motion);
                log(line);
            }
            static unsigned lastHood[2]{};
            const unsigned hoodReport=state.hoodState[actor].load();
            if (hoodReport && lastHood[actor]!=hoodReport) {
                lastHood[actor]=hoodReport;
                char line[96]{};
                sprintf_s(line,"HOOD | field %s | %s",actor?"Bandit":"Porter",
                    hoodReport==1?"down":hoodReport==2?"up":"unconfirmed, keeping preset");
                log(line);
            }
            static unsigned lastWear[2]{};
            const auto sample=state.worn[actor].stable.load();
            if (sample!=lastWear[actor] && (sample&3)!=2 && (sample>>2)!=2) {
                lastWear[actor]=sample;
                char note[96]{};
                sprintf_s(note,"WEAR | %s frame=%u mount=%u (1 present, 3 hidden)",actor?"Bandit":"Porter",sample&3,sample>>2);log(note);
            }
        }
        static unsigned lastFeet{};
        const auto feet=state.view.samFeet.load();
        if (feet!=lastFeet && feet) {
            lastFeet=feet;
            log(feet==1?"VIEW | Sam preview feet restored":"VIEW | Sam preview feet pending");
        }
        static unsigned lastCylinder{};
        const auto cylinder=state.cylinder.report.load();
        if (cylinder && cylinder!=lastCylinder) {
            lastCylinder=cylinder;
            constexpr const char* report[]{"idle","attachment pending","parent pending","model pending",
                "unexpected parts","readback pending","belt hidden","released"};
            char note[96]{};
            sprintf_s(note,"PACK | chiral cylinder: %s",report[cylinder]);
            log(note);
        }
        if (auto code=state.terminal.back.result.exchange(0)) {
            log(code==1?"TERMINAL | outfit cancel dispatched":
                code==2?"TERMINAL | return skipped, expired or inactive":
                code==3?"TERMINAL | return skipped, different page":
                "TERMINAL | return skipped, transition in progress");
        }
        if (app.suspended) {
            if (!IsWindow(app.game)) app.done(false);
            else app.returnFocus(t,playing && fg==app.game);
            playing=false;
        }
        if (app.usingGame() && IsWindowVisible(app.win) && GetForegroundWindow()!=app.win) {
            if (fg==app.game && playing) {
                if (!SetForegroundWindow(app.win) && GetForegroundWindow()!=app.win) {
                    log("VIEW | could not recover focus");app.done(false);
                } else app.cover();
            } else if (fg || IsIconic(app.game)) {
                app.suspend();
            }
        }
        const bool editorReady=state.terminal.enabled && state.view.enabled && state.enabled && state.combined;
        state.canOpen.store(editorReady && !pending && !app.suspended && playing && !IsWindowVisible(app.win));
        if (const auto visit=state.openFromTerminal.exchange(0);visit && editorReady && playing &&
            !app.suspended && !IsWindowVisible(app.win) && visit==state.terminal.back.visit.load()) {
            pending=t+5500;pendingVisit=visit;
            log("TERMINAL | waiting for native outfit");
        }
        if (pending) {
            if (!editorReady || !playing || IsWindowVisible(app.win) || pendingVisit!=state.terminal.back.visit.load() || t>=pending) {
                pending=0;
                log("TERMINAL | cancelled pending open, no current outfit");
            } else if (!(GetAsyncKeyState(VK_RETURN)&0x8000) && !(GetAsyncKeyState(VK_LBUTTON)&0x8000) &&
                       app.readyForOutfit(t)) {
                pending=0;
                log(app.show(fg,pendingVisit)?"TERMINAL | outfit editor open":"TERMINAL | editor unavailable");
            }
        }
        const auto swaps=state.view.swaps.load(),returns=state.view.returned.load();
        const auto refused=state.view.refused.exchange(0),bindError=state.view.bindFailure.exchange(0);
        if (swaps!=prevSwaps || returns!=prevReturns || refused || bindError) {
            char info[170]{};
            sprintf_s(info,"VIEW | selection menu=%s field=%s switches=%u resets=%u guard=%u bind=%u",
                name(state.view.shown()),name(state.bound.load()),swaps,returns,refused,bindError);
            log(info);prevSwaps=swaps;prevReturns=returns;
        }
        if (t>=nextLayout) {
            nextLayout=t+240;
            if (IsWindowVisible(app.win)) {
                app.checkView(t);
                if (IsWindowVisible(app.win)) {app.place(app.win,false);app.cover();}
            }
        }
        app.controls(GetTickCount64());
        // The editor thread owns formatting and file IO. Game callbacks only
        // forward the native operation and retain small numeric samples.
        for (unsigned path=0;path<2;++path) {
            unsigned long long history=state.trace.history[path].exchange(0,std::memory_order_acquire);
            char note[112]{};
            if (history) {
                char types[17]{};
                int start=16;
                while (history) {
                    types[--start]=char('0'+(history&15)-1);
                    history>>=4;
                }
                sprintf_s(note,"ROUTE | model path=%c | types=%s",int('A'+path),types+start);
                log(note);
                SYSTEMTIME local{};
                GetLocalTime(&local);
                sprintf_s(note,"TIME | bind path=%c ms=%llu logged=%02u:%02u:%02u.%03u",int('A'+path),
                          state.bindAt[path].load(),unsigned(local.wHour),unsigned(local.wMinute),
                          unsigned(local.wSecond),unsigned(local.wMilliseconds));
                log(note);
            }
            const auto row=(path?state.trace.facility:state.trace.create).load(std::memory_order_acquire);
            if (row && lastRoutes[path]!=row) {
                sprintf_s(note,"ROUTE | %s index=%u id=%02X visible=%02X observed=%02X",
                          path?"Facility":"Create",(row>>8)&255u,(row>>16)&255u,row&63u,row>>24);
                log(note);
                lastRoutes[path]=row;
            }
        }
        if (t>=nextLog) {
            const auto unknown=state.trace.unexpected.load();
            if (unknown!=lastUnknown) {
                char note[64]{};
                sprintf_s(note,"ROUTE | unexpected=%u",unknown);
                log(note);
                lastUnknown=unknown;
            }
            const auto sample=state.createSample.load(std::memory_order_acquire);
            if (sample && sample!=prevCreate) {
                char note[110]{};
                sprintf_s(note,"TERMINAL | Create row=%u | candidates=%02X | costume listed=%u",
                          (sample>>8)&255u,sample&63u,unsigned(bool(sample&8u)));
                log(note);prevCreate=sample;
            }
            const auto model=state.observed.load(),drift=state.mismatch.load();
            const auto faceNow=state.faceStatus.load();
            if (faceNow && lastFace!=faceNow) {
                const char* const status[]={"idle","table","parent","model","waiting","respirator","cloth"};
                if (faceNow<std::size(status)) {
                    char faceLine[92]{};
                    sprintf_s(faceLine,"FACE | Bandit | %s",status[faceNow]);log(faceLine);
                }
                lastFace=faceNow;
            }
            unsigned cargo=0;
            for (int i=0;i<4;++i) cargo|=static_cast<unsigned>(state.cargoSignals[i].load())<<(i*4);
            if (cargo!=lastCargo) {
                char cargoLog[120]{};
                sprintf_s(cargoLog,"CARGO | arm R=%u L=%u | thigh R=%u L=%u | 1=game hide 2=allow 3=editor hide",
                         cargo&15,(cargo>>4)&15,(cargo>>8)&15,(cargo>>12)&15);
                log(cargoLog);lastCargo=cargo;
            }
            const auto built=state.terminal.built.load(),resolved=state.terminal.resolved.load(),opened=state.terminal.opened.load();
            const auto observed=state.terminal.observed.load();
            if (observed!=lastObserved || built!=lastBuilt || resolved!=lastResolved || opened!=lastOpened) {
                char rowLine[130]{};
                sprintf_s(rowLine,"TERMINAL | rows=%u built=%u resolved=%u opened=%u source=%06X",state.terminal.rows.load(),built,resolved,opened,observed);
                log(rowLine);lastObserved=observed;lastBuilt=built;lastResolved=resolved;lastOpened=opened;
            }
            const auto sampled=state.sampledFigure.load();
            const auto hair=state.hairState.load();
            if (sampled==Figure::fragile && hair && lastHair!=hair) {
                char hairLine[92]{};
                sprintf_s(hairLine,"HAIR | Fragile slots=3,4,5,65,66,62,63,61 requested=%02X visible=%02X",hair&255,(hair>>8)&255);
                log(hairLine);lastHair=hair;
            }
            if (state.samples.load() && (lastFigure!=sampled || lastModel!=model || lastMismatch!=drift)) {
                lastFigure=sampled;
                char report[172]{};
                sprintf_s(report,"MODEL | %s | look=%08llX mismatch=%08llX | rack=%u extended=%u",
                    name(sampled),model,drift,unsigned(!!(model&rack)),unsigned(!!(model&extended)));
                log(report);lastModel=model;lastMismatch=drift;
            }
            nextLog=t+1000;
            auto changes=state.changed.load(),issues=state.issues.load(),seen=state.seen.load(),blocked=state.blocked.load();
            const auto updates=state.updates.load(),matched=state.recognized.load(),ready=state.bodies.load();
            unsigned stage=ready?3u:matched?2u:updates?1u:0u;
            if (lastStage!=stage || lastSeen!=seen || lastBlocked!=blocked || lastChanges!=changes || lastIssues!=issues) {
                char line[180]{};
                sprintf_s(line,"LOOK | calls=%u matched=%u ready=%u changes=%08llX guard=%llX gear=%05llX hidden=%05llX",
                          updates,matched,ready,changes,issues,seen,blocked);
                log(line);
                lastStage=stage;lastSeen=seen;lastBlocked=blocked;lastChanges=changes;lastIssues=issues;
            }
        }
        MsgWaitForMultipleObjects(0,nullptr,FALSE,playing && state.room.showerActive.load()?10:app.port.attached()?16:playing?32:90,QS_ALLINPUT);
    }
    state.canOpen.store(false);
    app.stopView("shutdown");
    if (app.lens.window) DestroyWindow(app.lens.window);
    if (app.pad) DestroyWindow(app.pad);
    if (app.shield) DestroyWindow(app.shield);
    if (app.win) DestroyWindow(app.win);
    for (auto font:app.fonts) if (font) DeleteObject(font);
    UnregisterClassW(wc.lpszClassName,instance);
}
}
