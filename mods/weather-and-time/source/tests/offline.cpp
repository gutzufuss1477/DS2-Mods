#include "game.h"
#include "identity.h"
#include "surface.h"
#include "input.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <filesystem>

using namespace sky;
namespace {
int checks{};
#define CHECK(expr) do{++checks;if(!(expr)){std::fprintf(stderr,"Check failed at %d: %s\n",__LINE__,#expr);std::exit(1);}}while(false)
template<class T>void put(Byte* data,size_t at,T v){memcpy(data+at,&v,sizeof v);}
int calls{},hourCalls{};
float current=18.25f;
uint16_t where=7;
uint8_t simulatedWeather=1;
Byte *record{};
bool fail=false;
void apply(uint8_t target,int a,int b,int c,int d,int e,int f,int g,int h){
    CHECK(target==where);
    ++calls;
    if(fail)return;
    const int slots[]{a,b,c,d,e,f,g,h};
    for(int i=0;i<8;i++){
        CHECK(slots[i]>=0&&slots[i]<=3);
        record[12+i]=static_cast<Byte>(slots[i]);
    }
}
void renderPreview(const Panel& p,const std::wstring& path,int scale){
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    Gdiplus::Bitmap bmp(width*scale,height*scale,PixelFormat32bppPARGB);
    {
        Gdiplus::Graphics g(&bmp);p.paint(g,width*scale,height*scale);
        CHECK(g.GetLastStatus()==Gdiplus::Ok);
    }
    CHECK(bmp.Save(path.c_str(),&png)==Gdiplus::Ok);
}
void save(const Panel& panel,const std::wstring& path,int scale){
    Panel preview=panel;
    preview.language=Language::german;
    renderPreview(preview,path,scale);
    preview.language=Language::english;
    renderPreview(preview,path.substr(0,path.size()-4)+L"_EN.png",scale);
}
void languageTests(){
    constexpr auto de=Language::german,en=Language::english;
    for(DWORD value=0;value<256;++value)
        CHECK(selectLanguage(ERROR_SUCCESS,value)==(value==4?de:en));
    CHECK(selectLanguage(ERROR_SUCCESS,MAXDWORD)==en);
    for(LSTATUS error:{ERROR_FILE_NOT_FOUND,ERROR_ACCESS_DENIED,ERROR_INVALID_DATA,ERROR_MORE_DATA})
        CHECK(selectLanguage(error,4)==en);
    const auto& german=captions(de);
    const auto& english=captions(en);
    CHECK(!wcscmp(german.title,L"Wetter & Zeit")&&!wcscmp(english.title,L"Weather & Time"));
    CHECK(!wcscmp(german.names[2],L"Zeitregen")&&!wcscmp(english.names[2],L"Timefall"));
    CHECK(!wcscmp(english.startPlan,L"Start schedule")&&!wcscmp(german.startPlan,L"Plan starten"));
    for(auto key:{L"F8",L"F24",L"Z",L"Pos1",L"Insert",L"Ende",L"Delete",L"Entf"}){
        CHECK(binding(english.displayKey(key))==binding(key));
        CHECK(binding(german.displayKey(key))==binding(key));
    }
    CHECK(!wcscmp(english.displayKey(L"Einfg"),L"Insert")&&!wcscmp(german.displayKey(L"Home"),L"Pos1"));
    auto formats=[](const wchar_t* format){
        std::wstring spec;
        for(;*format;++format)if(*format==L'%'){
            spec+=*format++;
            while(*format&&wcschr(L"0123456789l",*format))spec+=*format++;
            CHECK(*format&&wcschr(L"sdu",*format));spec+=*format;
        }
        return spec;
    };
    for(auto field:{&Captions::close,&Captions::region,&Captions::regionTime,&Captions::plannedNow,
            &Captions::constant,&Captions::nextChange,&Captions::restored,&Captions::confirmed,
            &Captions::inProgress,&Captions::unconfirmed})
        CHECK(formats(english.*field)==formats(german.*field));
    for(auto lang:{de,en}){
        const auto& ui=captions(lang);
        for(auto label:ui.labels)CHECK(label&&*label);
        for(auto label:ui.names)CHECK(label&&*label);
        for(auto label:ui.presetName)CHECK(label&&*label);
        Panel p;p.language=lang;p.live.minute=360;p.live.canWeather=true;p.live.region=50;
        p.live.stamp=1;p.menu.init(p.live,15);p.menu.openPlan(p.live);
        auto plan=p.menu.request(p.live,10);
        CHECK(plan.action==Action::plan&&plan.plan.valid());
        CHECK(plan.plan.weather[plan.plan.indexAt(360)]==0&&plan.plan.weather[plan.plan.indexAt(480)]==2);
        Gdiplus::Bitmap frame(width,height,PixelFormat32bppPARGB);
        for(int i=0;i<14;++i){
            p.menu.section=-1;p.menu.adjust(p.live,1,false);
            Gdiplus::Graphics g(&frame);p.paint(g,width,height);
            CHECK(g.GetLastStatus()==Gdiplus::Ok);
        }
        p.menu.flow=false;p.live.target=2;p.live.local=1;
        for(int i=0;i<8;++i){
            p.menu.preset=i;p.result=static_cast<Result>(i);
            p.live.special=1u<<(i%4);
            Gdiplus::Graphics g(&frame);p.paint(g,width,height);
            CHECK(g.GetLastStatus()==Gdiplus::Ok);
        }
    }
    std::printf("DS2 text setting selects %s. Both menus tested.\n",clientLanguage()==de?"German":"English");
}
void menuTests(){
    CHECK(binding(L"F8")==VK_F8&&binding(L"f24")==VK_F24&&binding(L"F1")==VK_F1);
    CHECK(binding(L"Einfg")==VK_INSERT&&binding(L"End")==VK_END&&binding(L"p")=='P');
    for(auto s:{L"",L"F00",L"F25",L"Ctrl+F2",L"F999",L"F2!",L"Enter"})CHECK(!binding(s));
    Menu menu;
    menu.minute=1439;menu.change(1,true);CHECK(menu.minute==0);
    menu.change(-1,false);CHECK(menu.minute==1425);
    menu.move(-1);CHECK(menu.row==4);menu.move(1);CHECK(!menu.row);
    View v;v.stamp=10;v.minute=0;v.canWeather=true;v.canRestore=false;
    CHECK(menu.request(v,12).action==Action::none);
    menu.init(v,934);CHECK(menu.request(v,12).action==Action::time);
    CHECK(menu.request(v,461).action==Action::none);
    menu.move(1);
    for(int i=0;i<8;++i){CHECK(menu.request(v,12).minute==presetHour[menu.preset]*60);menu.change(1,false);}
    menu.move(1);CHECK(menu.direct==0);menu.change(-1,false);CHECK(menu.direct==3);
    menu.row=4;CHECK(menu.request(v,11).action==Action::none);
    for(int i:{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,19,20,21,24,30,31,32,38,40,41,58})
        CHECK(blocked(bit(i),0));
    for(int i:{64,67,72,73,77,81,83})CHECK(blocked(0,bit(i)));
    CHECK(!blocked(bit(33),bit(68)));
}

DWORD WINAPI fakePad(DWORD,XINPUT_STATE* p){
    p->Gamepad.wButtons=XINPUT_GAMEPAD_A;return ERROR_SUCCESS;
}
void inputTests(){
    Visibility state;
    CHECK(state.next(false,true)==Focus::closed);
    CHECK(state.next(true,true)==Focus::visible);
    CHECK(state.next(false,false)==Focus::away);
    CHECK(state.next(false,true)==Focus::away);
    CHECK(state.next(true,false)==Focus::visible);
    CHECK(state.next(true,true)==Focus::closed);
    Panel p;p.live.minute=300;p.live.stamp=1;p.live.canWeather=true;
    p.menu.init(p.live,777);
    for(int i=0;i<4;i++){
        for(int x:{16+106*i,65+106*i,117+106*i}){
            for(int y:{333,363,406}){
                CHECK(p.interact({x,y,0,true,true},false)==Command::apply);
                Request q=p.menu.request(p.live,10);
                CHECK(q.action==Action::direct);
                for(auto j:q.slots)CHECK(j==i);
            }
        }
    }
    CHECK(p.interact({225,62,0,true,true},false)==Command::none);
    CHECK(p.interact({120,204,0,true,true},false)==Command::previous);
    CHECK(p.menu.row==0);
    CHECK(p.interact({340,264,0,true,true},false)==Command::next);
    CHECK(p.interact({397,264,0,true,true},false)==Command::apply);
    CHECK(p.menu.row==1);
    auto t=p.menu.minute;
    CHECK(p.interact({125,215,1,true,false},false)==Command::none&&p.menu.minute==t+15);
    CHECK(p.interact({125,215,-1,true,false},true)==Command::none&&p.menu.minute==t+14);
    CHECK(p.interact({80,444,0,true,true},false)==Command::openFlow);
    p.menu.openPlan(p.live);
    CHECK(p.menu.draft.count==2&&p.menu.draft.valid());
    CHECK(p.menu.draft.times[0]==360&&p.menu.draft.times[1]==480);
    CHECK(p.menu.draft.weather[0]==0&&p.menu.draft.weather[1]==2);
    CHECK(p.interact({290,104,0,true,true},false)==Command::next&&p.menu.section==-1);
    CHECK(p.interact({350,104,0,true,true},false)==Command::shuffle);
    CHECK(p.interact({94,169,1,true,false},false)==Command::none&&p.menu.draft.times[0]==375);
    CHECK(p.interact({94,169,-1,true,false},true)==Command::none&&p.menu.draft.times[0]==374);
    CHECK(p.interact({280,169,1,true,false},false)==Command::none&&p.menu.draft.weather[0]==1);
    CHECK(p.interact({190,230,0,true,true},false)==Command::add);
    p.menu.add();CHECK(p.menu.draft.count==3&&p.menu.draft.times[2]==600);
    CHECK(p.interact({410,230,0,true,true},false)==Command::erase);
    p.menu.remove();CHECK(p.menu.draft.count==2);
    CHECK(p.interact({393,447,0,true,true},false)==Command::apply);
    CHECK(p.menu.request(p.live,10).action==Action::plan);
    p.menu.move(1);CHECK(p.menu.section==-1);
    p.menu.move(1);CHECK(p.menu.onTime()&&p.accept()==Command::cycle);
    p.menu.move(1);p.menu.adjust(p.live,1,false);
    CHECK(p.menu.draft.times[1]==495);p.menu.cycle(-1);
    CHECK(p.menu.draft.weather[1]==1);
    p.menu.move(1);CHECK(p.accept()==Command::add);
    for(int i=2;i<8;i++)p.menu.add();
    p.menu.add();CHECK(p.menu.draft.count==8&&p.menu.draft.valid());
    for(int i=0;i<8;i++){
        int y=165+33*i;
        CHECK(p.interact({40,y,0,true,true},false)==Command::previous&&p.menu.section==i);
        CHECK(p.interact({152,y,0,true,true},false)==Command::next);
        CHECK(p.interact({231,y,0,true,true},false)==Command::cycle);
        CHECK(p.interact({410,y,0,true,true},false)==Command::erase);
    }
    p.menu.move(1);CHECK(p.accept()==Command::apply);
    p.menu.draft.times[2]=p.menu.draft.times[3];
    CHECK(!p.menu.draft.valid()&&p.menu.request(p.live,10).action==Action::none);
    p.menu.section=0;
    for(int i=0;i<8;i++)p.menu.remove();
    CHECK(p.menu.draft.count==1&&p.menu.draft.valid());
    CHECK(p.interact({88,447,0,true,true},false)==Command::back);
    p.menu.flow=false;
    CHECK(p.interact({340,441,0,true,true},false)==Command::apply);
    CHECK(p.menu.request(p.live,10).action==Action::none);
    p.live.canRestore=true;CHECK(p.menu.request(p.live,10).action==Action::restore);
    CHECK(p.interact({380,29,0,true,true},false)==Command::close);
    CHECK(p.interact({0,0,0,false,false,true},false)==Command::back);
    Pointer mouse;RAWMOUSE input{};
    input.lLastX=-160;input.lLastY=80;input.usButtonFlags=RI_MOUSE_LEFT_BUTTON_DOWN;
    mouse.feed(input,1,false);CHECK(!mouse.drain().click);
    input={};input.usButtonFlags=RI_MOUSE_LEFT_BUTTON_UP;
    mouse.feed(input,1,false);auto click=mouse.drain();
    CHECK(click.click&&click.x==66&&click.y==364);
    CHECK(p.interact(click,false)==Command::apply&&p.menu.direct==0);
    CHECK(!mouse.drain().click);
    input.usButtonFlags=RI_MOUSE_LEFT_BUTTON_DOWN;
    mouse.feed(input,1,false);input.usButtonFlags=RI_MOUSE_LEFT_BUTTON_UP;input.lLastX=107;
    mouse.feed(input,1,false);CHECK(!mouse.drain().click);
    input={};input.usButtonFlags=RI_MOUSE_WHEEL;input.usButtonData=60;
    mouse.feed(input,1,false);CHECK(mouse.drain().wheel==0);
    mouse.feed(input,1,false);CHECK(mouse.drain().wheel==1);
    input={};input.lLastX=40000;input.lLastY=-40000;
    mouse.feed(input,.5f,false);auto edge=mouse.drain();
    CHECK(edge.x==width-1&&edge.y==0);
    PadKeys keys;XINPUT_GAMEPAD pad{};
    CHECK(!keys.sample(pad,1,false).any());
    pad.wButtons=PadKeys::chord;CHECK(!keys.sample(pad,3,false).any());
    CHECK(!keys.sample(pad,502,false).any());CHECK(keys.sample(pad,503,false).toggle);
    CHECK(!keys.sample(pad,1300,true).any());
    pad.wButtons=XINPUT_GAMEPAD_A;CHECK(!keys.sample(pad,1301,true).any());
    pad={};CHECK(!keys.sample(pad,1302,true).any());
    pad.wButtons=XINPUT_GAMEPAD_A;CHECK(keys.sample(pad,1303,true).accept);
    CHECK(!keys.sample(pad,2300,true).accept);
    pad.wButtons=XINPUT_GAMEPAD_B;CHECK(!keys.sample(pad,2400,true).back);
    pad={};CHECK(keys.sample(pad,2450,true).back);
    pad.sThumbLY=-18000;CHECK(keys.sample(pad,2500,true).dy==1);
    CHECK(!keys.sample(pad,2700,true).any());
    CHECK(keys.sample(pad,2860,true).dy==1);
    pad={};pad.wButtons=XINPUT_GAMEPAD_DPAD_RIGHT|XINPUT_GAMEPAD_LEFT_SHOULDER;
    auto key=keys.sample(pad,2900,true);CHECK(key.dx==1&&key.fine);
    pad={};pad.sThumbLX=-5000;CHECK(!keys.sample(pad,3100,true).any());
    pad.wButtons=PadKeys::chord;
    CHECK(!keys.sample(pad,3120,true).any());
    CHECK(!keys.sample(pad,3620,true).any());
    pad.wButtons=XINPUT_GAMEPAD_LEFT_THUMB;
    CHECK(!keys.sample(pad,3630,true).any());
    pad={};CHECK(keys.sample(pad,3640,true).toggle);
    CHECK(!keys.sample(pad,3650,false).any());
    PadPort port;
    auto address=reinterpret_cast<void*>(fakePad);
    void* volatile slot=address;
    HWND stub=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    CHECK(stub!=nullptr);
    CHECK(port.acquire(&slot,&fakePad,stub)&&slot!=address&&port.attached());
    XINPUT_STATE result{};
    CHECK(reinterpret_cast<decltype(&fakePad)>(slot)(0,&result)==ERROR_SUCCESS);
    CHECK(result.Gamepad.wButtons==XINPUT_GAMEPAD_A); // no focus, so original input survives
    port.release();CHECK(slot==address);
    CHECK(port.acquire(&slot,&fakePad,stub));slot=nullptr;port.release();CHECK(!slot);
    CHECK(MousePort::attach(stub,.52f,false));MousePort::pause();
    CHECK(IsWindow(stub));DestroyWindow(stub);
}
void surfaceTests(){
    Surface s;
    auto& p=s.panel;
    p.device=Device::mouse;p.x=35;p.y=340;
    HDC dest=CreateCompatibleDC(nullptr);
    auto output=CreateBitmap(width,height,1,32,nullptr);
    CHECK(output&&dest);
    auto old=SelectObject(dest,output);
    RECT whole{0,0,width,height};
    CHECK(s.draw(dest,width,height,whole));
    auto tip=GetPixel(dest,39,348);
    CHECK(tip!=CLR_INVALID&&GetRValue(tip)>195);
    for(int i=0;i<128;++i){
        p.x=58+(i%40);
        RECT region{20,332,127,395};
        CHECK(!s.draw(dest,width,height,region));
        CHECK(GetPixel(dest,39,348)!=tip);
        CHECK(GetPixel(dest,p.x+4,348)==tip);
    }
    p.away=true;s.invalidate();
    CHECK(s.draw(dest,width,height,whole));
    CHECK(p.hover()==Hit{}&&GetPixel(dest,p.x+4,348)!=tip);
    SelectObject(dest,old);DeleteObject(output);DeleteDC(dest);
}
void padCaptureTests(Byte* base){
    std::array<BYTE,0x200> data;
    data.fill(0xaa);data[0x79]=1;
    const auto before=data;
    PadCapture::neutral(data.data());
    for(size_t i=0;i<data.size();++i){
        auto expected=before[i];
        if(i==0x78)expected=0;
        if(i>=0x80&&i<0xf8)expected=i%4==0?1:0;
        if(i>=0xf8&&i<0x134)expected=0;
        if(i>=0x134&&i<0x13c)expected=1;
        CHECK(data[i]==expected);
    }
    HWND stub=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    CHECK(stub);
    CHECK(PadCapture::active(stub,stub,999,1000));
    CHECK(!PadCapture::active(stub,stub,1000,1000));
    CHECK(!PadCapture::active(stub,nullptr,20,1000));
    CHECK(!PadCapture::active(nullptr,nullptr,20,1000));
    PadCapture filter;
    CHECK(filter.attach(stub,base)==7);
    const auto now=GetTickCount64();
    const auto neutral=data;
    for(unsigned i=0;i<3;++i){
        data=before;
        constexpr uint64_t marker=0x89abcdef01234501ull;
        CHECK(PadCapture::finish(i,data.data(),marker,nullptr,now)==marker&&data==before);
        CHECK(PadCapture::finish(i,data.data(),marker,stub,now+600)==marker&&data==before);
        data[0x79]=0;
        CHECK(PadCapture::finish(i,data.data(),0,stub,now)==0&&data[0x78]==before[0x78]);
        data=before;
        CHECK(PadCapture::finish(i,data.data(),marker,stub,now)==marker&&data==neutral);
        CHECK(filter.count(i)==1);
    }
    for(auto& b:PadCapture::backends)CHECK(read<Byte*>(base,b.slot)!=base+b.entry);
    filter.refresh();filter.release();
    data=before;
    CHECK(PadCapture::finish(0,data.data(),1,stub,now)==1&&data==before);
    for(auto& b:PadCapture::backends)CHECK(read<Byte*>(base,b.slot)==base+b.entry);
    const auto& wgi=PadCapture::backends[0];
    const auto& sce=PadCapture::backends[1];
    put(base,wgi.slot,base);
    CHECK(filter.attach(stub,base)==6);
    put(base,sce.slot,base);
    filter.release();
    CHECK(read<Byte*>(base,wgi.slot)==base&&read<Byte*>(base,sce.slot)==base);
    put(base,wgi.slot,base+wgi.entry);put(base,sce.slot,base+sce.entry);
    base[wgi.entry]^=1;
    CHECK(filter.attach(stub,base)==6);
    filter.release();base[wgi.entry]^=1;
    base[0xd6a190]^=1;
    CHECK(!filter.attach(stub,base));base[0xd6a190]^=1;
    DestroyWindow(stub);
}
void dayPlanTests(){
    DayPlan example{2,{360,480},{0,2}};
    CHECK(example.valid());
    for(int minute=0;minute<1440;++minute){
        const bool sunny=minute>=360&&minute<480;
        CHECK(example.indexAt(minute)==(sunny?0:1));
        CHECK(example.nextAfter(minute)==(sunny?1:0));
    }
    DayPlan unordered{4,{1200,700,0,719},{3,2,0,1}};
    CHECK(unordered.valid());
    CHECK(unordered.weather[unordered.indexAt(719)]==1);
    CHECK(unordered.weather[unordered.nextAfter(1420)]==0);
    unordered.sort();
    for(int minute=0;minute<1440;++minute){
        const int index=minute<700?0:minute<719?1:minute<1200?2:3;
        CHECK(unordered.indexAt(minute)==index&&unordered.nextAfter(minute)==(index+1)%4);
    }
    unordered.times[0]=-1;CHECK(!unordered.valid());
    unordered.times[0]=1440;CHECK(!unordered.valid());
    unordered.times[0]=700;CHECK(!unordered.valid());
    unordered.times[0]=60;unordered.weather[1]=4;CHECK(!unordered.valid());
    unordered.count=9;CHECK(!unordered.valid());
    unordered.count=0;CHECK(!unordered.valid());
    unordered.count=1;CHECK(unordered.valid()&&unordered.indexAt(55)==0&&unordered.nextAfter(60)==-1);
}
void transitionTests(){
    View sample;sample.region=50;sample.profile=4;sample.canWeather=true;sample.local=2;
    sample.stamp=100;sample.slots.fill(0);
    Transition t;t.begin(sample,true);
    sample.stamp=12500;t.observe(sample);
    CHECK(!sample.reached&&sample.target==0&&sample.elapsed==12400);
    sample.local=0;sample.stamp=13000;t.observe(sample);CHECK(!sample.reached);
    sample.local=1;sample.stamp=13100;t.observe(sample);CHECK(!sample.reached);
    sample.local=0;sample.stamp=13200;t.observe(sample);CHECK(!sample.reached);
    sample.stamp=13500;t.observe(sample);CHECK(sample.reached);
    sample.local=2;sample.stamp=13900;t.observe(sample);CHECK(!sample.reached);
    sample.region=51;t.observe(sample);CHECK(t.target==-1);
    t.begin(sample,false);sample.slots[0]=2;t.observe(sample);CHECK(t.target==-1);
}

void testImage(Byte* base,const wchar_t* file){
    CHECK(steamFile(file));
    FILE* in{};
    CHECK(_wfopen_s(&in,file,L"rb")==0&&in);
    CHECK(fread(base,1,4096,in)==4096);
    auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(base+reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    CHECK(nt->OptionalHeader.SizeOfImage==0xb292000&&nt->FileHeader.TimeDateStamp==0x6a3dae46);
    auto sec=IMAGE_FIRST_SECTION(nt);
    for(int i=0;i<nt->FileHeader.NumberOfSections;i++){
        CHECK(fseek(in,sec[i].PointerToRawData,SEEK_SET)==0);
        CHECK(fread(base+sec[i].VirtualAddress,1,sec[i].SizeOfRawData,in)==sec[i].SizeOfRawData);
    }
    fclose(in);
    // Only read data from the file. No executable mappings and no game code run.
    for(size_t p:{rva::slot-8,rva::slot,rva::slot+8})
        put(base,p,base+(read<uint64_t>(base,p)-nt->OptionalHeader.ImageBase));
    for(const auto& b:PadCapture::backends){
        CHECK(read<uint64_t>(base,b.slot)==nt->OptionalHeader.ImageBase+b.entry);
        put(base,b.slot,base+b.entry);
    }
    padCaptureTests(base);
    CHECK(liveImage(base));
    base[rva::set]^=1;CHECK(!liveImage(base));base[rva::set]^=1;
    put(base,rva::slot,base);CHECK(!liveImage(base));
    put(base,rva::slot,base+rva::frame);
    const char* types[]={"Rainy","Cloudy","Average","RainyOnly","CloudyOnly","HeavyRainOnly","SunnyOnly",
        "RainyNotHeavyRain","AverageNotHeavyRain","RainyForMule","AverageForMule","CloudyForMule",
        "RainyNotHeavyRainForMule","AverageNotHeavyRainForMule","Invalid(NotChange)"};
    for(int i=0;i<15;i++){
        auto e=base+0x2e76fc0+i*48;
        auto id=read<unsigned>(e,0);CHECK(id<15);
        CHECK(!strcmp(reinterpret_cast<const char*>(base+(read<uint64_t>(e,8)-nt->OptionalHeader.ImageBase)),types[id]));
    }
    for(auto off:{0x623f958,0x6281f68})put<Byte*>(base,off,nullptr);
}
void simulate(Byte* base,const std::wstring& dir){
    Byte state[0x1a0]{},manager[0x76e0]{},map[0x930]{},clock[0x100]{},game[0x100]{};
    Byte registry[0x50]{},list[8]{},sam[0x680]{},level[16]{};
    auto object=[&](size_t global,Byte* p,size_t table){put(base,global,p);put(p,0,base+table);};
    object(rva::state,state,0x31f97a8);object(rva::module,game,0x318a6e0);
    object(rva::players,registry,0x318a938);object(rva::weather,manager,0x33a64d8);
    put(game,0x58,clock);put(registry,0x38,1);put(registry,0x40,list);
    put(list,0,sam);put(manager,0x7250,map);put(manager,0x6b10,map);
    put(manager,0x48,512);put(manager,0x4c,512);put(map,0x20,128);put(map,0x24,128);put(map,0x80,list);
    put(manager,0x58,bit(7));put(manager,0x68c0,2);put(manager,0x68c8,50.f);put(manager,0x68d4,600.f);
    record=manager+0x8c0+(128+7)*0x60;
    put(record,0,2);put(record,4,30.f);put(record,8,18630.f);
    const Slots initial{1,1,2,3,2,1,1,2};put(record,12,initial);
    Engine e;e.base=base;e.api={[](){return current;},[](float t){
        ++hourCalls;
        const float seconds=(t<current?(24.f-current)+t:t-current)*3600.f;
        current+=seconds/3600.f;
        if(current>=24.f)current-=24.f;
    },
        [](){return where;},[](void*,const double*,float)->uint8_t{return simulatedWeather;},apply};
    Panel panel;auto& v=panel.live;auto& m=panel.menu;
    auto poll=[&](unsigned mode=2){return e.tick(mode,{},v,1000);};
    CHECK(poll()==Result::none&&v.minute==1095&&v.canWeather&&v.region==7&&!v.canRestore);
    CHECK(v.period==600&&v.remaining==580);
    put(manager,0x68d0,470.f);poll();
    CHECK(v.remaining==420);
    CHECK(v.weights[2][1]==.5f);
    put(base,0x623f958,level);level[8]=1;level[9]=5;
    poll();CHECK(v.weights[2][1]==.3f);
    level[9]=3;poll();CHECK(v.weights[2][1]==.5f);
    m.init(v,456);m.row=2;m.direct=0;
    v.target=0;v.elapsed=1600;v.canRestore=true;panel.device=Device::mouse;panel.x=94;panel.y=381;
    save(panel,dir+L"/Vorschau.png",2);
    panel.device=Device::pad;m.direct=3;v.target=3;v.reached=true;v.local=3;
    v.minute=80;save(panel,dir+L"/Nacht.png",1);
    panel.device=Device::keyboard;
    v={};save(panel,dir+L"/Gesperrt.png",1);poll();
    m.row=3;
    CHECK(m.request(v,1001).action==Action::none);
    m.openPlan(v);const auto example=m.draft;
    v.minute=360;v.local=0;panel.device=Device::mouse;panel.x=264;panel.y=446;
    save(panel,dir+L"/Verlauf.png",1);
    panel.away=true;save(panel,dir+L"/Pausiert.png",1);panel.away=false;
    panel.device=Device::pad;
    m.section=-1;
    unsigned used=0;
    for(int i=0;i<14;i++){
        m.adjust(v,1,false);
        auto id=order[m.profileIndex];used|=1u<<id;
        CHECK(valid(v.weights[id]));
        for(unsigned salt=0;salt<50;salt++){
            m.seed=salt;m.shuffle(v);
            auto q=m.request(v,1001);
            CHECK(q.action==Action::plan&&q.plan==m.draft&&q.plan.valid());
            for(int j=0;j<8;++j){
                CHECK(q.plan.times[j]==j*180);
                CHECK(q.plan.weather[j]<4&&v.weights[id][q.plan.weather[j]]>0);
            }
        }
        if(i==0)save(panel,dir+L"/Bearbeiten.png",1);
    }
    CHECK(used==0x3fff);
    m.adjust(v,1,false);
    CHECK(m.profileIndex==-1&&m.draft==example&&calls==0&&v.slots==initial);
    m.row=0;m.flow=false;
    for(int i=0;i<1440;i++){
        current=23.9999f;
        m.minute=i;auto q=m.request(v,1001);
        CHECK(e.tick(2,q,v,1001)==Result::clock&&v.minute==i);
    }
    CHECK(hourCalls==1440&&calls==0);
    m.row=2;m.direct=0;
    auto q=m.request(v,1020);
    CHECK(e.tick(2,q,v,1400)==Result::expired);
    CHECK(e.tick(3,q,v,1040)==Result::unavailable);
    put(state,0x178,bit(77));CHECK(e.tick(2,q,v,1040)==Result::unavailable);
    put(state,0x178,0ull);put(state,0x170,bit(24));
    CHECK(e.tick(2,q,v,1040)==Result::unavailable);put(state,0x170,0ull);
    CHECK(e.tick(2,q,v,1040)==Result::expired);poll();
    q=m.request(v,1020);where=0;CHECK(e.tick(2,q,v,1040)==Result::unavailable);
    where=64;CHECK(e.tick(2,q,v,1040)==Result::unavailable);where=7;
    put(manager,0x68c0,4);CHECK(e.tick(2,{},v,1040)==Result::none&&!v.canWeather);
    put(manager,0x68c0,2);poll();q=m.request(v,1020);
    manager[0x6b54]=1;CHECK(e.tick(2,q,v,1040)==Result::unavailable);
    manager[0x6b54]=0;put(record,8,100.f);poll();CHECK(!v.canWeather);
    put(record,8,18630.f);put(record,0,9);CHECK(e.tick(2,q,v,1040)==Result::changed);
    put(record,0,2);
    put(record,8,18630.f);record[12]=2;CHECK(e.tick(2,q,v,1040)==Result::changed);
    record[12]=1;poll();CHECK(calls==0);
    CHECK(e.tick(2,q,v,1040)==Result::forecast&&calls==1&&v.canRestore);
    CHECK(read<Slots>(record,12)==Slots{}&&read<int>(record,0)==2);
    CHECK(v.target==0&&v.local==1&&!v.reached&&v.accelerated);
    CHECK(manager[0x6b44]==1&&manager[0x6b45]==1);
    CHECK(read<float>(manager,0x68c8)==50.f&&read<float>(manager,0x68d4)==600.f);
    manager[0x6b44]=0;manager[0x6b45]=0;
    CHECK(e.tick(2,{},v,1041)==Result::none&&v.target==0&&!v.reached);
    CHECK(!manager[0x6b44]&&!manager[0x6b45]);
    CHECK(e.tick(2,m.request(v,1042),v,1043)==Result::forecast&&calls==1&&v.accelerated);
    manager[0x6b44]=0;
    m.direct=3;
    CHECK(e.tick(2,m.request(v,1050),v,1060)==Result::forecast&&calls==2);
    CHECK(manager[0x6b44]==0&&manager[0x6b45]==1&&!v.accelerated&&v.target==3);
    manager[0x6b45]=0;
    m.row=4;CHECK(e.tick(2,m.request(v,1070),v,1080)==Result::restored);
    CHECK(v.slots==initial&&!v.canRestore);
    e.quick=false;
    m.row=2;CHECK(e.tick(2,m.request(v,1090),v,1100)==Result::forecast);
    CHECK(!manager[0x6b44]&&!manager[0x6b45]&&!v.accelerated);e.quick=true;
    put(record,4,631.f);put(manager,0x68c8,641.f);record[19]=0;
    poll();CHECK(v.canRestore);m.row=4;
    CHECK(e.tick(2,m.request(v,1100),v,1110)==Result::restored);
    const Slots shifted{1,2,3,2,1,1,2,0};CHECK(v.slots==shifted);
    // A direct choice is superseded by the schedule, which remains active
    // both during clock setters and when the game advances without the UI.
    m.row=0;m.minute=360;CHECK(e.tick(2,m.request(v,1120),v,1130)==Result::clock);
    m.openPlan(v);m.section=m.startRow();
    auto startPlan=m.request(v,1131);
    CHECK(startPlan.plan==example);
    HWND host=reinterpret_cast<HWND>(&e);
    CHECK(!e.wantsUpdate(false,false,host,host)&&e.wantsUpdate(true,false,host,host));
    auto malformed=startPlan;malformed.plan.times[0]=480;
    CHECK(e.tick(2,malformed,v,1132)==Result::unavailable&&!e.planned);
    CHECK(e.tick(2,startPlan,v,1133)==Result::started);
    CHECK(e.wantsUpdate(false,false,host,host)&&!e.wantsUpdate(false,false,host,nullptr));
    CHECK(!e.wantsUpdate(true,false,nullptr,nullptr)&&!e.wantsUpdate(true,true,host,nullptr));
    CHECK(e.planned==bit(7)&&v.plan==example&&v.slots[0]==0&&v.slots[1]==0&&v.target==0);
    CHECK(v.minute==360&&v.accelerated);
    manager[0x6b44]=manager[0x6b45]=0;
    int before=calls;
    m.row=0;m.flow=false;m.minute=479;
    CHECK(e.tick(2,m.request(v,1134),v,1135)==Result::clock&&v.slots[0]==0&&calls==before);
    m.minute=480;
    CHECK(e.tick(2,m.request(v,1136),v,1137)==Result::clock&&v.minute==480);
    CHECK(calls==before+1&&v.target==2&&v.accelerated&&v.slots[0]==2&&v.slots[1]==2);
    CHECK(read<float>(manager,0x68c8)==641.f&&read<float>(manager,0x68d4)==600.f);
    CHECK(read<float>(record,4)==631.f&&read<float>(record,8)==18630.f);
    for(int i=2;i<8;i++)CHECK(v.slots[i]==shifted[i]);
    manager[0x6b44]=manager[0x6b45]=0;
    panel.device=Device::pad;v.local=2;
    save(panel,dir+L"/Aktiv.png",1);
    m.openPlan(v);CHECK(m.draft==example);m.flow=false;m.row=0;
    for(int i=0;i<100;i++)CHECK(poll()==Result::none&&calls==before+1);
    // Simulated day rollover, several skipped changes and backwards jumps.
    current=23.5f;poll();CHECK(calls==before+1&&v.slots[0]==2);
    current=.5f;poll();CHECK(calls==before+1&&v.slots[0]==2);
    current=6;poll();CHECK(calls==before+2&&v.slots[0]==0);
    current=8;poll();CHECK(calls==before+3&&v.slots[0]==2);
    m.minute=360;CHECK(e.tick(2,m.request(v,1005),v,1010)==Result::clock&&v.slots[0]==0);
    simulatedWeather=0;manager[0x6b44]=manager[0x6b45]=0;
    m.minute=480;CHECK(e.tick(2,m.request(v,1012),v,1013)==Result::clock&&v.slots[0]==2);
    CHECK(v.minute==480&&v.local==0&&v.target==2&&v.accelerated);
    simulatedWeather=2;manager[0x6b44]=manager[0x6b45]=0;
    CHECK(e.tick(2,{},v,1200)==Result::none&&!v.reached);
    CHECK(e.tick(2,{},v,1510)==Result::none&&v.reached&&v.local==2);
    simulatedWeather=1;
    CHECK(calls==before+5);
    current=6.5f;manager[0x6b54]=1;poll();
    CHECK(v.plan==example&&!v.canWeather&&calls==before+5);
    manager[0x6b54]=0;poll(3);CHECK(calls==before+5&&e.planned==bit(7));
    poll();CHECK(v.slots[0]==0&&calls==before+6);
    where=8;poll();CHECK(!v.plan.count&&calls==before+6);
    where=7;poll();CHECK(v.plan==example&&calls==before+6);
    m.row=4;CHECK(e.tick(2,m.request(v,1002),v,1012)==Result::restored);
    CHECK(v.slots==shifted&&!v.plan.count&&!e.planned);
    CHECK(!e.wantsUpdate(false,false,host,host));
    auto restart=[&](){
        poll();m.openPlan(v);m.draft=example;
        CHECK(e.tick(2,m.request(v,1002),v,1012)==Result::started);
        m.flow=false;
    };
    restart();
    m.row=2;m.direct=3;CHECK(e.tick(2,m.request(v,1013),v,1014)==Result::forecast&&!e.planned);
    current=8;poll();CHECK(!v.plan.count&&v.slots[0]==3);
    restart();before=calls;
    current=7;put(state,0x160,bit(13));poll();CHECK(!e.planned);
    put(state,0x160,0ull);poll();CHECK(!v.plan.count&&calls==before);
    restart();before=calls;
    record[12]=1;poll();CHECK(!v.plan.count&&!e.planned&&calls==before&&!v.canRestore);
    restart();before=calls;
    // Native timer moved one step. Renew the lead-in only once.
    put(record,4,1232.f);put(manager,0x68c8,1242.f);
    for(int j=0;j<7;++j)record[12+j]=record[13+j];
    record[19]=1;record[13]=1;
    poll();CHECK(v.plan==example&&v.slots[0]==0&&v.slots[1]==0&&calls==before+1);
    poll();CHECK(calls==before+1);
    put(record,0,8);poll();CHECK(!e.planned&&!v.plan.count);
    put(record,0,2);record[12]=1;poll();
    // Exercise the example with F8 closed for longer than the previous
    // 75-second observation limit, then skip two points with one change.
    current=6;restart();before=calls;
    manager[0x6b44]=manager[0x6b45]=0;
    CHECK(e.tick(2,{},v,101020)==Result::none&&v.target==-1&&e.wantsUpdate(false,false,host,host));
    current=8;manager[0x6b44]=1;
    CHECK(e.tick(2,{},v,102000)==Result::none&&v.slots[0]==2&&calls==before+1);
    CHECK(!v.accelerated&&manager[0x6b44]==1&&manager[0x6b45]==0);
    manager[0x6b44]=0;
    CHECK(e.tick(2,{},v,102100)==Result::none&&v.accelerated&&manager[0x6b45]==1);
    manager[0x6b44]=manager[0x6b45]=0;
    CHECK(e.tick(2,{},v,102200)==Result::none&&!manager[0x6b45]&&calls==before+1);
    m.openPlan(v);m.draft={4,{720,0,480,360},{3,1,2,0}};
    CHECK(e.tick(2,m.request(v,102210),v,102220)==Result::started);
    CHECK(v.plan.times[0]==0&&v.plan.times[3]==720&&v.slots[0]==2);
    m.flow=false;m.row=1;m.preset=0;
    CHECK(e.tick(2,m.request(v,102240),v,102250)==Result::clock&&v.slots[0]==1&&v.minute==0);
    m.preset=4;before=calls;
    CHECK(e.tick(2,m.request(v,102260),v,102270)==Result::clock&&v.slots[0]==3&&v.minute==720);
    CHECK(calls==before+1);
    CHECK(e.tick(0,{},v,102280)==Result::none&&!e.planned);
    poll();
    fail=true;m.row=2;m.direct=0;
    CHECK(e.tick(2,m.request(v,1150),v,1160)==Result::error);
}
}
int wmain(int argc,wchar_t** argv){
    CHECK(argc==4);
    auto mod=LoadLibraryW(argv[1]);CHECK(mod!=nullptr);
    CHECK(GetProcAddress(mod,"InitializeASI")!=nullptr);
    CHECK(FreeLibrary(mod));CHECK(!steamFile(argv[1]));
    ULONG_PTR token{};Gdiplus::GdiplusStartupInput startup;
    CHECK(Gdiplus::GdiplusStartup(&token,&startup,nullptr)==Gdiplus::Ok);
    languageTests();menuTests();inputTests();dayPlanTests();transitionTests();surfaceTests();
    std::vector<Byte> image(0xb292000);
    testImage(image.data(),argv[2]);simulate(image.data(),argv[3]);
    Gdiplus::GdiplusShutdown(token);
    std::printf("%d checks passed, no game launched.\n",checks);
    return 0;
}
