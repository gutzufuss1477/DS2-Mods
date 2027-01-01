#include "game.h"
#include "identity.h"
#include "surface.h"
#include "input.h"
#include <atomic>
#include <chrono>
#include <cstdio>

namespace {
using namespace sky;
HMODULE module{};
volatile LONG started=0;
wchar_t logfile[1024]{};
void logLine(const char* line){
    auto handle=CreateFileW(logfile,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,
        OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(handle==INVALID_HANDLE_VALUE)return;
    DWORD n{};
    WriteFile(handle,line,static_cast<DWORD>(strlen(line)),&n,nullptr);
    WriteFile(handle,"\r\n",2,&n,nullptr);
    CloseHandle(handle);
}
struct Channel {
    SRWLOCK mutex=SRWLOCK_INIT;
    View live{};
    Request request{};
    Result result{};
    HWND foreground{};
    bool open=false,tracking=false;
};
Channel shared;
struct Lock {
    Lock(){AcquireSRWLockExclusive(&shared.mutex);}
    ~Lock(){ReleaseSRWLockExclusive(&shared.mutex);}
};
Engine engine;
using Update=void(*)(void*,Byte*);
Update original{};
std::atomic_flag inside=ATOMIC_FLAG_INIT;
uint64_t due{};
bool broken=false;
DWORD gameThread{};
Result guarded(unsigned mode,const Request& req,View& view,uint64_t now){
    __try{return engine.tick(mode,req,view,now);}
    __except(EXCEPTION_EXECUTE_HANDLER){return Result::error;}
}
void update(void* obj,Byte* frame){
    original(obj,frame);
    if(!frame||frame[0]==1||inside.test_and_set(std::memory_order_acquire))return;
    if(!gameThread)gameThread=GetCurrentThreadId();
    if(gameThread!=GetCurrentThreadId()){
        inside.clear(std::memory_order_release);return;
    }
    if(!broken&&TryAcquireSRWLockExclusive(&shared.mutex)){
        const auto now=GetTickCount64();
        if(!engine.wantsUpdate(shared.open,shared.tracking,shared.foreground,GetForegroundWindow())){
            if(shared.request.action!=Action::none){shared.request={};shared.result=Result::expired;}
            // A load can reuse allocator addresses. Discard any old history
            // when the normal simulation stops, including while hidden.
            if(engine.active){
                __try{
                    auto p=engine.object(rva::state,0x31f97a8);
                    if(!p||frame[0]==0||((read<uint64_t>(p,0x160)|read<uint64_t>(p,0x170))&
                        (bit(13)|bit(24)|bit(31)|bit(40)|bit(41))))engine.invalidate();
                }__except(EXCEPTION_EXECUTE_HANDLER){engine.invalidate();}
            }
            due=0;
        }else if(now>=due||shared.request.action!=Action::none||frame[0]!=2){
            Request req=shared.request;
            shared.request={};
            View view;
            auto code=guarded(frame[0],req,view,now);
            if(code==Result::error){
                broken=true;view={};view.fault=true;
            }
            if(code!=Result::none)shared.result=code;
            shared.live=view;
            shared.tracking=view.target>=0&&!view.reached&&view.elapsed<75000;
            due=now+100;
        }
        ReleaseSRWLockExclusive(&shared.mutex);
    }
    inside.clear(std::memory_order_release);
}
bool connect(Byte* base){
    if(!liveImage(base))return false;
    engine.base=base;engine.api=Api::bind(base);
    original=reinterpret_cast<Update>(base+rva::frame);
    auto slot=reinterpret_cast<void* volatile*>(base+rva::slot);
    DWORD old{},ignored{};
    if(!VirtualProtect(base+rva::slot,sizeof(void*),PAGE_READWRITE,&old))return false;
    auto before=InterlockedCompareExchangePointer(slot,reinterpret_cast<void*>(update),base+rva::frame);
    VirtualProtect(base+rva::slot,sizeof(void*),old,&ignored);
    return before==base+rva::frame;
}
LRESULT CALLBACK paint(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_NCHITTEST)return HTTRANSPARENT;
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(msg==WM_PAINT){
        PAINTSTRUCT ps{};
        HDC dc=BeginPaint(w,&ps);
        RECT r{};GetClientRect(w,&r);
        auto p=reinterpret_cast<Surface*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(p)p->draw(dc,r.right,r.bottom,ps.rcPaint);
        EndPaint(w,&ps);
        return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
bool down(int key){return (GetAsyncKeyState(key)&0x8000)!=0;}

struct Window {
    Surface surface{};
    Panel& panel=surface.panel;
    HWND overlay{},host{};
    HANDLE mouseWake{},limiter{};
    Press toggle,up,left,right,downKey,enter,reroll,back;
    PadPort padPort;
    PadCapture capture;
    Visibility visibility;
    Gate lastGate=Gate::waiting;
    uint64_t noticeUntil{},redraw{},nextAttach{},nextLanguage{};
    int lastSample=-2,lastTarget=-1,lastPlanRegion=0,lastPoint=-1;
    DayPlan lastPlan{};
    bool showing=false,mouseEnabled=true,mouseActive=false,padReported=false,lastReached=false;
    float sensitivity=.52f;
    bool updateLanguage(uint64_t now){
        nextLanguage=now+2000;
        const auto current=clientLanguage();
        if(panel.language==current&&overlay)return false;
        panel.language=current;
        if(overlay)SetWindowTextW(overlay,captions(current).title);
        logLine(current==Language::german?"Menu language | de":"Menu language | en");
        return true;
    }
    bool setup(){
        updateLanguage(GetTickCount64());
        WNDCLASSW wc{};
        wc.hInstance=module;wc.lpfnWndProc=paint;wc.lpszClassName=L"SkyPort.DS2.WeatherTime.05";
        if(!RegisterClassW(&wc))return false;
        overlay=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TRANSPARENT,
            wc.lpszClassName,captions(panel.language).title,WS_POPUP,0,0,width,height,nullptr,nullptr,module,nullptr);
        if(!overlay||!SetLayeredWindowAttributes(overlay,0,251,LWA_ALPHA))return false;
        SetWindowLongPtrW(overlay,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(&surface));
        if(mouseEnabled){
            mouseWake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
            limiter=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
        }
        return true;
    }
    ~Window(){
        if(mouseWake)CloseHandle(mouseWake);
        if(limiter)CloseHandle(limiter);
    }
    void wait(std::chrono::steady_clock::time_point frame){
        const bool wake=showing&&mouseActive&&mouseWake;
        const DWORD status=MsgWaitForMultipleObjectsEx(wake?1:0,wake?&mouseWake:nullptr,
            showing?8:32,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(!wake||status!=WAIT_OBJECT_0||!limiter)return;
        // Coalesce very high-rate mice without changing the system clock.
        using namespace std::chrono;
        const auto remainingDelay=microseconds(4000)-duration_cast<microseconds>(steady_clock::now()-frame);
        if(remainingDelay.count()>0){
            LARGE_INTEGER dueTime{};dueTime.QuadPart=-10*remainingDelay.count();
            if(SetWaitableTimer(limiter,&dueTime,0,nullptr,nullptr,FALSE))
                MsgWaitForMultipleObjectsEx(1,&limiter,8,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        }
    }

    void resume(bool fresh,Device device){
        updateLanguage(GetTickCount64());
        showing=true;
        if(fresh){
            panel.menu={};panel.device=device;
            panel.x=width/2;panel.y=height/2;
            lastTarget=-1;lastSample=-2;lastReached=false;
        }
        panel.live={};panel.result={};panel.pending=false;panel.away=false;
        surface.invalidate();
        up=left=right=downKey=enter=reroll=back={true,GetTickCount64()+360};
        toggle={true,0};
        lastGate=Gate::waiting;
        mouseActive=mouseEnabled&&MousePort::attach(host,sensitivity,panel.menu.flow,mouseWake);
        if(panel.device==Device::mouse)panel.device=Device::keyboard;
        padReported=padPort.attach(host,engine.base);
        const unsigned mask=padPort.enabled?capture.attach(host,engine.base):0;
        char message[128]{};
        sprintf_s(message,"%s | mouse=%s XInput=%s | filters WGI=%u Sce=%u XInput=%u",fresh?"Menu open":"Menu resumed",
            mouseActive?"ready":mouseEnabled?"unavailable":"off",
            padReported?"ready":padPort.enabled?"reader unavailable":"off",mask&1,(mask>>1)&1,(mask>>2)&1);
        logLine(message);
        nextAttach=GetTickCount64()+1000;
        redraw=noticeUntil=0;
        Lock lock;
        shared.open=true;shared.foreground=host;
        if(!shared.live.fault)shared.live={};
        shared.request={};shared.result=Result::none;
    }
    void deactivate(bool away){
        {
            Lock lock;
            shared.open=false;shared.request={};
            if(away){shared.tracking=false;shared.foreground=nullptr;}
        }
        MousePort::pause();mouseActive=false;
        capture.release();
        padPort.release();
        if(showing&&padPort.enabled){
            char message[128]{};
            sprintf_s(message,"Pad samples suppressed | WGI=%u Sce=%u XInput=%u",
                capture.count(0),capture.count(1),capture.count(2));
            logLine(message);
        }
        showing=false;
        if(away){
            visibility.next(false,false);
            panel.away=true;panel.pending=false;
            surface.refresh(overlay,true);
        }else{
            visibility.mode=Focus::closed;host=nullptr;
            ShowWindow(overlay,SW_HIDE);
        }
        logLine(away?"Menu visible | input paused":"Menu closed");
    }
    void report(const View& v,Result result){
        if(v.canWeather){
            const int index=v.plan.indexAt(v.minute);
            if(v.plan.count&&(v.region!=lastPlanRegion||v.plan!=lastPlan||index!=lastPoint||result==Result::started)){
                char line[256]{};
                sprintf_s(line,"Day plan | region=%d clock=%02d:%02d point=%d target=%d |",
                    v.region,v.minute/60,v.minute%60,index+1,int(v.plan.weather[index]));
                for(int i=0;i<v.plan.count;i++){
                    char item[20]{};
                    sprintf_s(item," %02d:%02d=%d",v.plan.times[i]/60,v.plan.times[i]%60,int(v.plan.weather[i]));
                    strcat_s(line,item);
                }
                logLine(line);
            }else if(!v.plan.count&&lastPlan.count&&v.region==lastPlanRegion)logLine("Day plan inactive");
            lastPlan=v.plan;lastPoint=index;lastPlanRegion=v.region;
        }
        if(v.target>=0&&(lastTarget!=v.target||lastSample!=v.local||lastReached!=v.reached||
            result==Result::forecast||result==Result::restored||result==Result::started)){
            char line[180]{};
            sprintf_s(line,"Weather | region=%d target=%d sample=%d matched=%d fast=%d elapsed_ms=%llu",
                v.region,v.target,v.local,int(v.reached),int(v.accelerated),v.elapsed);
            logLine(line);
        }
        lastTarget=v.target;lastSample=v.local;lastReached=v.reached;
    }
    void tick(int key){
        auto now=GetTickCount64();
        HWND fg=GetForegroundWindow();
        DWORD pid=0;
        GetWindowThreadProcessId(fg,&pid);
        RECT r{};
        if(host&&!IsWindow(host))deactivate(false);
        bool game=fg&&pid==GetCurrentProcessId()&&fg!=overlay&&!IsIconic(fg)&&
            !(GetWindowLongPtrW(fg,GWL_EXSTYLE)&WS_EX_TOOLWINDOW)&&
            GetClientRect(fg,&r)&&r.right>=480&&r.bottom>=360&&(!host||host==fg);
        if(!game){
            if(showing)deactivate(true);
            toggle.held=true;
            return;
        }
        if(showing)capture.refresh();
        const auto pad=padPort.poll(now,showing);
        const bool pressed=toggle.edge(down(key),now)&&!down(VK_MENU)&&!down(VK_CONTROL);
        const bool fresh=visibility.mode==Focus::closed;
        const auto mode=visibility.next(true,pressed||pad.toggle);
        if(mode==Focus::closed){
            if(showing)deactivate(false);
            View sample;
            {Lock lock;sample=shared.live;}
            report(sample,Result::none);
            return;
        }
        if(!showing){
            host=fg;resume(fresh,pad.toggle?Device::pad:Device::keyboard);
            return;
        }
        if(now>=nextAttach&&padPort.enabled&&!padPort.attached()){
            nextAttach=now+1000;
            if(padPort.attach(host,engine.base))logLine("XInput connected");
        }
        auto& p=panel;
        auto& m=p.menu;
        const View prior=p.live;
        const auto wasPending=p.pending;
        const auto oldDevice=p.device;
        const auto oldHover=p.hover();
        bool dirty=false;
        {
            Lock lock;
            now=GetTickCount64();
            p.live=shared.live;
            p.pending=shared.request.action!=Action::none;
            if(shared.result!=Result::none){
                p.result=shared.result;shared.result=Result::none;
                noticeUntil=now+2600;dirty=true;
            }
        }
        if(dirty){
            const char* messages[]={"idle","time readback OK","schedule written","schedule restored",
                "request expired","unavailable","forecast changed","disabled after failed game call","day plan started"};
            if(p.result==Result::started){
                m.flow=false;m.row=3;
                if(p.live.plan.count)m.own=p.live.plan;
            }
            char msg[160]{};
            sprintf_s(msg,"%s | minute=%d region=%d profile=%d sample=%d",messages[int(p.result)],
                p.live.minute,p.live.region,p.live.profile,p.live.local);
            logLine(msg);
        }
        if(now>=nextLanguage)dirty|=updateLanguage(now);
        if(now-p.live.stamp>550&&!p.live.fault)p.live={};
        if(lastGate!=p.live.gate){
            lastGate=p.live.gate;
            char msg[128]{};
            sprintf_s(msg,"State | %s region=%d profile=%d period=%.1f remaining=%.1f",gateName[int(lastGate)],
                p.live.region,p.live.profile,p.live.period,p.live.remaining);
            logLine(msg);dirty=true;
        }
        report(p.live,dirty?p.result:Result::none);
        m.init(p.live,static_cast<uint32_t>(now));
        if(now>=noticeUntil&&p.result!=Result::none){p.result=Result::none;dirty=true;}
        int dy=int(downKey.edge(down(VK_DOWN),now,true))-int(up.edge(down(VK_UP),now,true));
        int dx=int(right.edge(down(VK_RIGHT),now,true))-int(left.edge(down(VK_LEFT),now,true));
        bool apply=enter.edge(down(VK_RETURN),now),roll=reroll.edge(down(VK_NEXT),now);
        bool goBack=back.edge(down(VK_BACK),now),fine=down(VK_SHIFT);
        Command cmd=Command::none;
        MouseFrame mouse=mouseActive?MousePort::poll(m.flow):MouseFrame{};
        if(pad.any()){
            p.device=Device::pad;dx=pad.dx;dy=pad.dy;fine=pad.fine;
            apply=pad.accept;roll=pad.shuffle;goBack=pad.back;
        }else if(dx||dy||apply||roll||goBack)p.device=Device::keyboard;
        else if(mouseActive&&(mouse.moved||mouse.click||mouse.wheel||mouse.back)){
            cmd=p.interact(mouse,fine);
            dirty|=mouse.wheel!=0||oldHover!=p.hover();
        }
        dirty|=p.device!=oldDevice;
        if(dy||dx||roll){
            if(dy)m.move(dy);
            else if(dx)m.adjust(p.live,dx,fine);
            if(roll&&m.flow){
                if(m.onTime())m.remove();
                else if(m.section==-1)m.shuffle(p.live);
            }
            p.result=Result::none;dirty=true;
        }else if(goBack)cmd=Command::back;
        else if(apply)cmd=p.accept();

        if(cmd!=Command::none){
            p.result=Result::none;dirty=true;
            if(cmd==Command::close||(cmd==Command::back&&!m.flow)){deactivate(false);return;}
            if(cmd==Command::back)m.flow=false;
            if(cmd==Command::openFlow)m.openPlan(p.live);
            if(cmd==Command::previous||cmd==Command::next)m.adjust(p.live,cmd==Command::next?1:-1,fine);
            if(cmd==Command::shuffle)m.shuffle(p.live);
            if(cmd==Command::cycle)m.cycle(1);
            if(cmd==Command::add)m.add();
            if(cmd==Command::erase)m.remove();
            if(cmd==Command::apply&&!p.pending){
                const auto q=m.request(p.live,now);
                if(q.action!=Action::none){
                    Lock lock;
                    shared.request=q;p.pending=true;
                    if(q.action==Action::time)m.minute=q.minute;
                }else{
                    p.result=Result::unavailable;noticeUntil=now+2000;
                }
            }
        }
        const auto& v=p.live;
        dirty|=!redraw||wasPending!=p.pending||prior.minute!=v.minute||prior.local!=v.local||
            prior.special!=v.special||prior.region!=v.region||prior.fault!=v.fault||
            prior.canWeather!=v.canWeather||prior.canRestore!=v.canRestore||
            prior.target!=v.target||prior.reached!=v.reached||
            (v.target>=0&&!v.reached&&v.elapsed<=11000&&prior.elapsed/1000!=v.elapsed/1000)||
            prior.plan!=v.plan;
        const bool motion=mouse.moved&&p.device==Device::mouse;
        if(now<redraw){
            if(dirty||motion)surface.refresh(overlay,dirty);
            return;
        }
        redraw=now+180;
        POINT pos{};
        if(!ClientToScreen(host,&pos)){deactivate(true);return;}
        const int margin=std::max(10,int(r.bottom)/40);
        const int h=std::min({int(r.bottom)-margin*2,MulDiv(int(r.right)-2*margin,height,width),
            std::clamp(MulDiv(r.bottom,57,100),height,980)});
        const int w=MulDiv(h,width,height);
        const RECT dst={pos.x+margin,pos.y+(r.bottom-h)/2,pos.x+margin+w,pos.y+(r.bottom-h)/2+h};
        RECT current{};GetWindowRect(overlay,&current);
        if(!IsWindowVisible(overlay)||!EqualRect(&current,&dst)){
            SetWindowPos(overlay,HWND_TOPMOST,dst.left,dst.top,w,h,
                SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOOWNERZORDER);
            dirty=true;
        }
        if(dirty||motion)surface.refresh(overlay,dirty);
    }
};
DWORD WINAPI start(void*){
    wchar_t exe[1024]{},ini[1024]{};
    auto len=GetModuleFileNameW(nullptr,exe,1024);
    if(!len||len>=1024||!wcsrchr(exe,L'\\')||_wcsicmp(wcsrchr(exe,L'\\')+1,L"DS2.exe"))return 0;
    len=GetModuleFileNameW(module,ini,1024);
    if(!len||len>=1000||!wcsrchr(ini,L'\\'))return 0;
    wcsrchr(ini,L'\\')[1]=0;
    wcscpy_s(logfile,ini);wcscat_s(logfile,L"WeatherTime.log");
    wcscat_s(ini,L"WeatherTime.ini");
    if(GetPrivateProfileIntW(L"WeatherTime",L"Enabled",1,ini)!=1)return 0;
    logLine("WeatherTime 0.5.0 | DS2 Steam 1.10.89.0");
    if(!steamFile(exe)){logLine("OFF | unknown DS2.exe");return 0;}
    Window app{};
    auto setting=[&](const wchar_t* name,int fallback){
        return int(GetPrivateProfileIntW(L"WeatherTime",name,fallback,ini));};
    app.mouseEnabled=setting(L"Mouse",1)==1;
    app.sensitivity=std::clamp(setting(L"MouseSpeed",52),10,200)/100.f;
    app.padPort.enabled=setting(L"Gamepad",1)==1;
    engine.quick=setting(L"FastWeather",1)==1;
    GetPrivateProfileStringW(L"WeatherTime",L"MenuKey",L"F8",app.panel.key,16,ini);
    int hotkey=binding(app.panel.key);
    if(!hotkey){
        logLine("Invalid key, using F8");wcscpy_s(app.panel.key,L"F8");hotkey=VK_F8;
    }
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    ULONG_PTR token{};Gdiplus::GdiplusStartupInput startup;
    if(Gdiplus::GdiplusStartup(&token,&startup,nullptr)!=Gdiplus::Ok){
        logLine("OFF | GDI+ unavailable");return 0;
    }
    if(!app.setup()||!connect(reinterpret_cast<Byte*>(GetModuleHandleW(nullptr)))){
        logLine("OFF | overlay unavailable, conflicting frame slot or modified code");
        if(app.overlay)DestroyWindow(app.overlay);
        Gdiplus::GdiplusShutdown(token);return 0;
    }
    logLine("Ready | press configured MenuKey in free roam");
    app.toggle.held=down(hotkey);
    for(;;){
        MSG m{};
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){
            TranslateMessage(&m);DispatchMessageW(&m);
        }
        const auto frame=std::chrono::steady_clock::now();
        app.tick(hotkey);
        app.wait(frame);
    }
}
}
extern "C" __declspec(dllexport) void InitializeASI(){
    if(InterlockedCompareExchange(&started,1,0))return;
    wchar_t name[1024]{};
    const auto len=GetModuleFileNameW(nullptr,name,1024);
    if(!len||len>=1024||!wcsrchr(name,L'\\')||_wcsicmp(wcsrchr(name,L'\\')+1,L"DS2.exe"))return;
    HMODULE pinned{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&module),&pinned))return;
    HANDLE h=CreateThread(nullptr,0,start,nullptr,0,nullptr);
    if(h)CloseHandle(h);
}
BOOL WINAPI DllMain(HMODULE self,DWORD why,void*){
    if(why==DLL_PROCESS_ATTACH){module=self;InitializeASI();}
    return TRUE;
}
