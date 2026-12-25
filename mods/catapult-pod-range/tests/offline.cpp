#include "range.h"
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <cmath>
#include <numbers>
#include <thread>

using pod::Byte;
using pod::Settings;
using pod::Status;

#define CHECK(test) do { if (!(test)) { \
    std::fprintf(stderr, "FAIL line %d: %s (Win32 %lu)\n", __LINE__, #test, GetLastError()); \
    std::exit(1); } } while (false)

static void checkSettingsAndLoader(const wchar_t* asi, const wchar_t* ini) {
    std::ifstream file(std::filesystem::path(ini), std::ios::binary);
    CHECK(file.good());
    std::string text{std::istreambuf_iterator<char>(file), {}};
    Settings s{};
    CHECK(pod::parse(text, s) && s.enabled && s.metres == 600 && s.highVisibility && s.smoothSteering && s.cargoGuard);
    CHECK(s.glideSpeed==24 && s.guardRadius()==600 && s.cargoLimit==600 && s.showPreview);
    CHECK(s.launchSpeed()>144 && s.launchSpeed()<144.1f && s.linearDamping()==0.18f);
    CHECK(s.arcRGB==0xFFE818 && s.logMotion && s.logCargo && s.hudScale==100 && s.language==0);
    CHECK(std::count(text.begin(),text.end(),'=')==1);
    const std::string single="[CatapultPodRange]\r\nRangeMeters=";
    float priorDrag=1.0f,priorSpeed=0.0f;
    for (unsigned metres=350;metres<=1500;++metres) {
        CHECK(pod::parse(single+std::to_string(metres),s));
        CHECK(s.metres==metres && s.enabled && s.cargoGuard && s.smoothSteering);
        CHECK(s.showPreview && s.highVisibility && s.glideSpeed==24 && s.logCargo);
        if (metres==350) {
            CHECK(pod::preflight(nullptr,s)==Status::inactive);
            continue;
        }
        CHECK(s.cargoLimit==600 && s.guardRadius()==std::min(600u,metres+3));
        CHECK(s.launchProfile(true).metres==metres && s.launchProfile(false).metres==std::min(600u,metres));
        CHECK(s.splitLaunch()==(metres>600));
        CHECK(s.guardRadius()<=metres+3 && s.loadRadius()==metres+128);
        const auto drag=s.linearDamping(),speed=s.launchSpeed();
        CHECK(drag>0 && drag<=priorDrag && speed>=priorSpeed && speed<=150.0f);
        priorDrag=drag;
        priorSpeed=speed;
    }
    CHECK(s.guardRadius()==600 && s.launchSpeed()==150 && s.linearDamping()==0.0307f);
    for (const auto bad : {"","349","1501","850m","750.5","-1","999999999999"}) {
        CHECK(!pod::parse(single+bad,s));
    }
    CHECK(!pod::parse(single+"600\nRangeMeters=900",s));
    CHECK(pod::parse(single+"900\nEnabled=0",s) && !s.enabled);
    std::puts("PASS: single setting, all 1151 whole metres, automatic speed, damping, cargo brake and native off");
    const std::string prefix="[CatapultPodRange]\nEnabled=1\nRangeMeters=1500\n";
    unsigned err=0;
    for (const auto bad : {"AirTurnDegrees=181","AirResponseMs=0","DeadZone=0.51","GlideResponseMs=999",
         "CargoLimitMeters=1501","CargoLimitMeters=349","LaunchSpeed=151","LaunchSpeed=1","LaunchSpeed=nan",
         "LinearDamping=0.005","LinearDamping=inf","ArcWidth=1,5","ArcColor=FFFFFG","ArcColor=FFFFFFF",
         "HudScale=0","HudOpacity=5","HudX=-1","HudY=101","HudLanguage=fr","ArcBrightness=0",
         "TargetSize=500","ShowPreview=2","LogMotion=yes","GlideAcceleration=0"}) {
        CHECK(!pod::parse(prefix+bad,s,&err) && err==4);
    }
    CHECK(pod::parse(prefix+"CargoLimitMeters=1500 ; test\nLaunchSpeed=140.5\nLinearDamping=0.041\n"
        "AirTurnDegrees=0\nAirResponseMs=200\nGlideSpeed=50\nGlideAcceleration=150\nGlideResponseMs=90\n"
        "DeadZone=0.4\nHighVisibility=0\nShowPreview=1\nArcColor=33CCff\nArcWidth=0.8\nTargetSize=12\n"
        "ArcBrightness=2\nHudX=100\nHudY=100\nHudScale=160\nHudOpacity=65\nHudLanguage=de\nLogMotion=0",s,&err));
    CHECK(!err && s.launchSpeed()==140.5f && s.linearDamping()==0.041f && s.guardRadius()==1500);
    CHECK(s.showPreview && !s.highVisibility && s.arcRGB==0x33ccff && s.arcWidth==0.8f && s.targetSize==12);
    CHECK(s.brightness==2 && s.language==1 && s.hudOpacity==65 && !s.logMotion);
    CHECK(!s.turnDegrees && s.turnResponseMs==200 && s.glideResponseMs==90 && s.deadZone==0.4f);
    CHECK(s.acceleration==150 && s.glideSpeed==50 && s.loadRadius()==1628);
    const auto box=pod::panelRect({-640,10,0,410},s);
    CHECK(box.left>=-640 && box.top>=10 && box.right==0 && box.bottom==410);
    CHECK(pod::parse(prefix+"HighVisibility=0\n",s) && !s.showPreview && s.guardRadius()==740);
    CHECK(pod::parse(prefix+"CargoGuard=0\n",s) && s.guardRadius()==0 && s.loadRadius()==1510);
    std::puts("PASS: all INI overrides, old INI defaults, bounds, bad inputs and INI line reporting");
    CHECK(!pod::parse(text+"\nGlideSpeed=14",s));
    for (const auto value : {"","4","51","20.5","24m","-1","4294967297"}) {
        CHECK(!pod::parse(std::string("[CatapultPodRange]\nEnabled=1\nRangeMeters=600\nGlideSpeed=")+value,s));
    }
    CHECK(pod::parse("[CatapultPodRange]\nEnabled=1\nRangeMeters=600\nGlideSpeed=35",s) && s.glideSpeed==35);
    CHECK(!pod::parse(text + "\nCargoGuard=0",s));
    CHECK(!pod::parse("[CatapultPodRange]\nEnabled=1\nRangeMeters=600\nCargoGuard=2",s));
    CHECK(pod::parse("[CatapultPodRange]\nEnabled=1\nRangeMeters=600\nCargoGuard=0",s) && !s.cargoGuard);
    CHECK(pod::parse("[CatapultPodRange]\nEnabled=1\nRangeMeters=600\nHighVisibility=0\nSmoothSteering=0", s));
    CHECK(!s.highVisibility && !s.smoothSteering && s.cargoGuard && s.glideSpeed==24);
    CHECK(pod::parse("\xEF\xBB\xBF[CatapultPodRange]\r\n Enabled = 0\r\nRangeMeters=1000", s));
    CHECK(!s.enabled && s.metres == 1000 && s.highVisibility && s.smoothSteering);
    CHECK(!pod::parse(text + "\nSmoothSteering=0", s));
    CHECK(!pod::parse(text + "\nHighVisibility=1", s));
    CHECK(!pod::parse("[CatapultPodRange]\nEnabled=1\nRangeMeters=600\nSmoothSteering=2", s));
    CHECK(!pod::parse("[CatapultPodRange]\nEnabled=1\nRangeMeters=600\nHighVisibility=-1", s));
    CHECK(pod::parse("[CatapultPodRange]\nRangeMeters=350\nEnabled=1", s) && s.metres == 350);
    CHECK(pod::parse(text + "\nEnabled=0", s) && !s.enabled);
    CHECK(!pod::parse(text + "\nEnabled=0\nEnabled=1",s));
    CHECK(!pod::parse(text + "\nRangeMeters=351", s));
    CHECK(!pod::parse(text + "\nOther=1", s));
    CHECK(!pod::parse(text + '\0', s));
    CHECK(!pod::parse("[CatapultPodRange]\nEnabled=1\n", s));
    CHECK(!pod::parse("[CatapultPodRange]\nEnabled=2\nRangeMeters=600", s));
    CHECK(!pod::parse("[Wrong]\nEnabled=1\nRangeMeters=600", s));
    for (const char* value : {"", "349", "1501", "-400", "600m", "600.1", "4294967297", "+500"}) {
        CHECK(!pod::parse(std::string("[CatapultPodRange]\nEnabled=1\nRangeMeters=") + value, s));
    }
    HMODULE plugin = LoadLibraryW(asi);
    CHECK(plugin);
    auto init = GetProcAddress(plugin, "InitializeASI");
    CHECK(init);
    // The non-game host should be ignored, even when both loader paths fire.
    using Init = void (*)();
    Init start;
    std::memcpy(&start, &init, sizeof(start));
    start();
    start();
    CHECK(FreeLibrary(plugin));
    for (int i = 0; i < 200 && GetModuleHandleW(asi); ++i) Sleep(10);
    CHECK(!GetModuleHandleW(asi));
    std::puts("PASS: bundled INI, bounds, malformed inputs, ASI load/initialize/unload");
}

constexpr size_t pageSize = 4096;
constexpr DWORD codePage = 0x1092000;
constexpr DWORD first = 0x1092185, second = 0x1092195;
constexpr DWORD dataPage = 0x3462000;

static DWORD protection(const void* address) {
    MEMORY_BASIC_INFORMATION info{};
    CHECK(VirtualQuery(address, &info, sizeof(info)));
    return info.Protect;
}

static const float* operand(const Byte* instruction) {
    CHECK(!std::memcmp(instruction, "\xc5\xf8\x2f\x25", 4));
    int32_t displacement;
    std::memcpy(&displacement, instruction + 4, 4);
    return reinterpret_cast<const float*>(
        reinterpret_cast<intptr_t>(instruction) + 8 + displacement);
}

static void checkGates(const Byte* copy, const Byte* original, unsigned metres) {
    const auto a = operand(copy + first);
    const auto b = operand(copy + second);
    CHECK(protection(a) == PAGE_READONLY && protection(b) == PAGE_READONLY);
    CHECK(reinterpret_cast<const Byte*>(a) != copy + 0x34623f8);
    CHECK(reinterpret_cast<const Byte*>(b) != copy + 0x346240c);
    const float r = static_cast<float>(metres);
    CHECK(*a == r*r && *b == (r+10)*(r+10));
    // Reconstruct the two strict 'above' decisions from the redirected operands.
    const auto decisions = [a,b](float x, float y) {
        const float d2 = x*x + y*y;
        return (d2 > *a ? 1 : 0) | (d2 > *b ? 2 : 0);
    };
    CHECK(decisions(350, 0) == 0);
    CHECK(decisions(0, r) == 0);
    CHECK(decisions(r + 0.25f, 0) == 1);
    CHECK(decisions(0, r + 10) == 1);
    CHECK(decisions(r + 10.25f, 0) == 3);
    if (metres == 600) {
        CHECK(decisions(360, 480) == 0);
        CHECK(decisions(400, 0) == 0 && decisions(550, 0) == 0);
    }
    CHECK(protection(copy + codePage) == PAGE_EXECUTE_READ);
    CHECK(!std::memcmp(copy + dataPage, original + dataPage, pageSize));
    for (DWORD i = codePage; i < codePage + pageSize; ++i) {
        if ((i >= first+4 && i < first+8) || (i >= second+4 && i < second+8)) continue;
        CHECK(copy[i] == original[i]);
    }
    std::printf("PASS: %u/%u m, decoded %.0f/%.0f, neighbours, shared data and RX intact\n",
                metres, metres+10, *a, *b);
}

template<typename T>
static T& at(Byte* p, size_t offset) { return *reinterpret_cast<T*>(p + offset); }

// Integrate the damped motion in the same increments as DS2's preview.
// Level ground, 28 degree shot, no terrain, steering or parachute.
static double freeFlight(double speed, double damping, double degrees=28.0) {
    constexpr double dt = 0.0667333, g = 9.81;
    const double angle = degrees*std::numbers::pi/180.0;
    double vx = speed*std::cos(angle), vz = speed*std::sin(angle);
    double x = 0, z = 0;
    const double decay = std::exp(-dt*damping);
    for (unsigned j = 1; j < 256; ++j) {
        const double dx = vx*(1-decay)/damping;
        const double dz = (vz+g/damping)*(1-decay)/damping-g*dt/damping;
        if (z+dz <= 0) return x-dx*z/dz;
        x += dx;
        z += dz;
        vx *= decay;
        vz = (vz+g/damping)*decay-g/damping;
    }
    return -1;
}

static void checkResources(Byte* copy, const Byte* original) {
    for (DWORD rva : {0x1094000ul,0x1268000ul,0x1311000ul,0x623e000ul,
                      0x3286000ul,0x3280000ul,0x3282000ul,0x3293000ul,0x3292000ul,0x33c8000ul,
                      0x33b0000ul,0x3393000ul,0x33c5000ul,0x6d1000ul}) {
        CHECK(VirtualAlloc(copy+rva,pageSize,MEM_COMMIT,PAGE_READWRITE));
        if (rva != 0x623e000) std::memcpy(copy+rva, original+rva, pageSize);
    }
    auto table = [copy](DWORD rva,DWORD a,DWORD b) {
        at<Byte*>(copy,rva) = copy+a;
        at<Byte*>(copy,rva+8) = copy+b;
        return copy+rva;
    };
    alignas(16) Byte root[256]{}, manager[256]{}, facility[64]{}, other[64]{};
    alignas(16) Byte launcher[0x900]{}, shell[0x800]{}, replacement[0x900]{};
    at<Byte*>(root,0) = table(0x3286cc8,0x12426c0,0x12596b0);
    at<Byte*>(root,0x28) = manager;
    at<Byte*>(manager,0) = table(0x3280940,0x12426b0,0x1274280);
    at<Byte*>(manager,0x48) = facility;
    at<Byte*>(manager,0x90) = other;
    at<Byte*>(facility,0) = at<Byte*>(other,0) = table(0x32827c8,0x1242690,0x291c50);
    at<Byte*>(facility,0x30) = launcher;
    at<Byte*>(other,0x30) = shell;
    at<Byte*>(launcher,0) = table(0x3293488,0x1311e70,0x1311ff0);
    at<Byte*>(shell,0) = table(0x32928b0,0x1312110,0x1312200);
    at<DWORD>(launcher,0x2c)=3;
    at<DWORD>(shell,0x2c)=1;
    at<float>(launcher,0x768)=30;
    at<float>(launcher,0x76c)=at<float>(launcher,0x770)=110;
    at<float>(launcher,0x774)=at<float>(launcher,0x778)=350;
    at<float>(launcher,0x77c)=12;
    at<float>(launcher,0x79c)=42;
    at<float>(launcher,0x4d4)=360;
    at<float>(launcher,0x4d8)=376;
    at<float>(shell,0x4d4)=256;
    at<float>(shell,0x4d8)=260;
    at<DWORD>(launcher,0x4e4)=450;
    std::memcpy(replacement,launcher,sizeof(launcher));

    DWORD old;
    CHECK(VirtualProtect(copy+codePage,pageSize,PAGE_READWRITE,&old));
    std::memcpy(copy+codePage,original+codePage,pageSize);
    CHECK(VirtualProtect(copy+codePage,pageSize,PAGE_EXECUTE_READ,&old));
    pod::Session state{};
    const Settings s{true,600};
    CHECK(pod::sync(copy,s,state) == Status::waiting);
    at<Byte*>(copy,0x623ead8)=root;
    CHECK(pod::sync(copy,{false,600},state) == Status::inactive);
    CHECK(pod::sync(copy,{true,350},state) == Status::inactive);
    copy[0x109408d]^=1;
    CHECK(pod::sync(copy,s,state) == Status::conflict);
    copy[0x109408d]^=1;
    at<Byte*>(other,0x30)=launcher;
    CHECK(pod::sync(copy,s,state) == Status::waiting);
    at<Byte*>(other,0x30)=shell;
    CHECK(pod::sync(copy,s,state) == Status::waiting);
    at<float>(launcher,0x77c)=99;
    CHECK(pod::sync(copy,s,state) == Status::conflict);
    CHECK(at<float>(shell,0x4d8)==260 && at<float>(launcher,0x774)==350);
    CHECK(!std::memcmp(copy+codePage,original+codePage,pageSize));
    at<float>(launcher,0x77c)=12;
    CHECK(pod::sync(copy,s,state) == Status::active);
    CHECK(pod::sync(copy,s,state) == Status::active);
    CHECK(state.gatesInstalled);
    checkGates(copy,original,600);
    CHECK(at<float>(launcher,0x4d4)==728 && at<float>(launcher,0x4d8)==744);
    CHECK(at<float>(shell,0x4d4)==728 && at<float>(shell,0x4d8)==744);
    CHECK(at<float>(launcher,0x774)==600 && at<float>(launcher,0x778)==600);
    const float speed=at<float>(launcher,0x76c);
    CHECK(speed>144 && speed<145 && speed==at<float>(launcher,0x770));
    CHECK(std::abs(at<float>(launcher,0x77c)*80/12+30-speed)<0.001f);
    CHECK(at<float>(launcher,0x768)==30 && at<DWORD>(launcher,0x4e4)==450);
    at<Byte*>(facility,0x30)=replacement;
    CHECK(pod::sync(copy,s,state) == Status::waiting);
    CHECK(pod::sync(copy,s,state) == Status::active);
    CHECK(!std::memcmp(replacement,launcher,sizeof(launcher)));
    std::printf("PASS: stable resource check, conflicts, reloading, both levels %.2f and streaming radii\n",speed);

    alignas(16) Byte throwable[0x60]{}, components[9*8]{}, arc[0xe0]{}, unrelated[0xe0]{};
    at<Byte*>(replacement,0x760)=throwable;
    at<Byte*>(throwable,0)=table(0x33b01d0,0x1f9a3e0,0x1fa3e00);
    at<DWORD>(throwable,0x48)=9;
    at<Byte*>(throwable,0x50)=components;
    at<Byte*>(components,4*8)=arc;
    at<Byte*>(arc,0)=table(0x33934b8,0x1d9fe20,0x1da2820);
    std::memcpy(arc+0x10,"\xcf\x27\x67\xc0\x72\x0e\x11\xed\xaa\x08\xb4\x96\x91\x17\xa4\x78",16);
    at<float>(arc,0x48)=5001;
    at<float>(arc,0x4c)=0.1f;
    at<DWORD>(arc,0x54)=0xff999999;
    at<float>(arc,0x58)=0.6f;
    at<float>(arc,0x5c)=300;
    at<float>(arc,0x88)=1;
    at<float>(arc,0xa0)=6;
    at<float>(arc,0xbc)=1;
    std::memcpy(unrelated,arc,sizeof(arc));
    at<Byte*>(components,5*8)=unrelated;
    CHECK(pod::sync(copy,{true,600,false,true},state)==Status::active && state.preview==Status::inactive);
    arc[0x17]^=1;
    CHECK(pod::sync(copy,s,state)==Status::active && state.preview==Status::waiting);
    CHECK(!state.lastArc);
    arc[0x17]^=1;
    CHECK(pod::sync(copy,s,state)==Status::active && state.preview==Status::waiting);
    at<float>(arc,0xbc)=4;
    CHECK(pod::sync(copy,s,state)==Status::active && state.preview==Status::conflict);
    at<float>(arc,0xbc)=1;
    CHECK(!std::memcmp(arc,unrelated,sizeof(arc)));
    CHECK(pod::sync(copy,s,state)==Status::active && state.preview==Status::active);
    CHECK(pod::sync(copy,s,state)==Status::active && state.preview==Status::active);
    CHECK(at<float>(arc,0x4c)==1.25f && at<DWORD>(arc,0x54)==0xff18e8ff);
    CHECK(at<float>(arc,0x5c)==1200 && at<float>(arc,0x88)==3);
    CHECK(at<float>(arc,0xa0)==20 && at<float>(arc,0xbc)==3);
    CHECK(at<float>(arc,0x48)==5001 && at<float>(arc,0x58)==0.6f);
    CHECK(at<float>(unrelated,0x4c)==0.1f && at<DWORD>(unrelated,0x54)==0xff999999);
    std::puts("PASS: unique arc, yellow RGBA, width, fade, marker, opt-out and independent conflicts");

    alignas(16) Byte model[0xd0]{}, art[0xb0]{}, mainModel[0xa0]{}, mover[0x110]{};
    alignas(16) Byte parts[9*8]{}, empty[0x100]{}, dynamic[0x100]{}, keyed[0x100]{};
    alignas(16) Byte physics[0xc0]{}, otherBody[0xc0]{}, reloaded[0xc0]{};
    at<Byte*>(components,0)=model;
    at<Byte*>(components,8)=mover;
    at<Byte*>(components,16)=art;
    at<Byte*>(mover,0)=table(0x33c5228,0x1fcd080,0x1fa2cd0);
    at<Byte*>(copy,0x33c5268)=copy+0xa37b00;
    at<Byte*>(model,0x60)=art;
    at<Byte*>(art,0x20)=mainModel;
    at<DWORD>(mainModel,0x38)=9;
    at<Byte*>(mainModel,0x40)=parts;
    for (size_t i=0; i<7; ++i) at<Byte*>(parts,i*8)=empty;
    at<Byte*>(parts,7*8)=dynamic;
    at<Byte*>(parts,8*8)=keyed;
    at<Byte*>(dynamic,0x40)=physics;
    at<Byte*>(keyed,0x40)=otherBody;
    dynamic[0x48]=1;
    keyed[0x48]=2;
    std::memcpy(dynamic+0x10,"\x83\xa9\x86\x83\xab\xfa\x42\x5f\xa6\xe4\x03\x1b\xb5\x22\x39\x75",16);
    std::memcpy(physics+0x10,"\x87\x2f\x0f\x5e\xb5\x4d\x4a\xb2\xab\x75\xc6\x2f\xc3\xd7\x74\xc8",16);
    at<float>(physics,0x64)=30;
    at<float>(physics,0x74)=0.30f;
    at<float>(physics,0x78)=2;
    at<float>(physics,0x88)=1;
    at<float>(physics,0xa4)=150;
    std::memcpy(reloaded,physics,sizeof(physics));
    std::memcpy(otherBody,physics,sizeof(physics));
    const auto checkDamping = [&](Status expected) {
        CHECK(pod::sync(copy,s,state)==Status::active && state.damping==expected);
        CHECK(state.preview==Status::active);
    };
    copy[0x6d1a06]^=1;
    checkDamping(Status::conflict);
    copy[0x6d1a06]^=1;
    for (Byte* field : {dynamic+0x10,physics+0x1f,physics+0x88,dynamic+0x48,mover+0xe0}) {
        *field^=1;
        checkDamping(Status::waiting);
        CHECK(!state.lastBody);
        *field^=1;
    }
    at<Byte*>(parts,0)=keyed;
    checkDamping(Status::waiting);
    CHECK(!state.lastBody);
    at<Byte*>(parts,0)=empty;
    checkDamping(Status::waiting);
    CHECK(state.lastBody==physics && !std::memcmp(physics,otherBody,sizeof(physics)));
    at<float>(physics,0x74)=0.25f;
    checkDamping(Status::conflict);
    CHECK(at<float>(physics,0x74)==0.25f);
    at<float>(physics,0x74)=0.30f;
    checkDamping(Status::active);
    checkDamping(Status::active);
    CHECK(at<float>(physics,0x74)==0.18f && at<float>(otherBody,0x74)==0.30f);
    CHECK(!std::memcmp(physics,otherBody,0x74));
    CHECK(!std::memcmp(physics+0x78,otherBody+0x78,sizeof(physics)-0x78));
    at<Byte*>(dynamic,0x40)=reloaded;
    at<DWORD>(model,0x28)=1;
    at<Byte*>(model,0x30)=parts+7*8;
    checkDamping(Status::waiting);
    CHECK(at<float>(reloaded,0x74)==0.30f);
    CHECK(pod::sync(copy,{true,600,false,true},state)==Status::active);
    CHECK(state.damping==Status::active && state.preview==Status::inactive);
    CHECK(at<float>(reloaded,0x74)==0.18f);
    const auto prior = freeFlight(speed,at<float>(otherBody,0x74));
    const auto tuned = freeFlight(speed,at<float>(reloaded,0x74));
    CHECK(prior>400 && prior<401 && tuned>601 && tuned<603);
    std::printf("PASS: dynamic body isolation, UUID, reload, conflicts, 28 deg model %.2f -> %.2f m\n",prior,tuned);

    // Simulate a clean resource reload with independent user overrides.
    CHECK(VirtualProtect(copy+codePage,pageSize,PAGE_READWRITE,&old));
    std::memcpy(copy+codePage,original+codePage,pageSize);
    CHECK(VirtualProtect(copy+codePage,pageSize,PAGE_EXECUTE_READ,&old));
    at<float>(replacement,0x4d4)=360;
    at<float>(replacement,0x4d8)=376;
    at<float>(shell,0x4d4)=256;
    at<float>(shell,0x4d8)=260;
    at<float>(replacement,0x774)=at<float>(replacement,0x778)=350;
    at<float>(replacement,0x76c)=at<float>(replacement,0x770)=110;
    at<float>(replacement,0x77c)=12;
    at<float>(reloaded,0x74)=0.30f;
    std::memcpy(arc,unrelated,sizeof(arc));
    Settings custom{true,1500};
    custom.cargoLimit=1500;
    custom.launch=148.5f;
    custom.drag=0.035f;
    custom.arcRGB=0x12ab34;
    custom.arcWidth=1.8f;
    custom.brightness=2.5f;
    custom.targetSize=32;
    pod::Session next{};
    CHECK(pod::sync(copy,custom,next)==Status::waiting);
    CHECK(pod::sync(copy,custom,next)==Status::active);
    CHECK(pod::sync(copy,custom,next)==Status::active);
    checkGates(copy,original,1500);
    CHECK(next.damping==Status::active && next.preview==Status::active);
    CHECK(at<float>(shell,0x4d4)==1628 && at<float>(replacement,0x4d8)==1644);
    CHECK(at<float>(replacement,0x76c)==148.5f && at<float>(replacement,0x770)==148.5f);
    CHECK(at<float>(replacement,0x774)==1500 && at<float>(replacement,0x778)==1500);
    CHECK(at<float>(reloaded,0x74)==0.035f && at<float>(reloaded,0xa4)==150);
    CHECK(at<float>(arc,0x4c)==1.8f && at<float>(arc,0xbc)==2.5f && at<float>(arc,0xa0)==32);
    CHECK(at<DWORD>(arc,0x54)==0xff34ab12 && at<float>(arc,0x5c)==3000);
    std::puts("PASS: custom launch, drag, color, load radii and marker at 1500 m");

    CHECK(pod::selectLaunch(copy,custom,false)==Status::inactive);
    Settings split{};
    CHECK(pod::parse("[CatapultPodRange]\nRangeMeters=1500",split));
    at<float>(replacement,0x76c)=at<float>(replacement,0x770)=110;
    at<float>(replacement,0x77c)=12;
    at<float>(reloaded,0x74)=0.30f;
    std::memcpy(arc,unrelated,sizeof(arc));
    CHECK(pod::sync(copy,split,next)==Status::active && next.damping==Status::active);
    const float shortSpeed=split.launchProfile(false).launchSpeed();
    CHECK(at<float>(replacement,0x76c)==shortSpeed && at<float>(reloaded,0x74)==0.18f);
    at<float>(reloaded,0x74)=0.2f;
    CHECK(pod::selectLaunch(copy,split,true)==Status::conflict);
    CHECK(at<float>(replacement,0x76c)==shortSpeed && at<float>(reloaded,0x74)==0.2f);
    at<float>(reloaded,0x74)=0.18f;
    at<Byte*>(dynamic,0x40)=physics;
    CHECK(pod::selectLaunch(copy,split,true)==Status::waiting);
    at<Byte*>(dynamic,0x40)=reloaded;
    for (bool sam : {true,true,false,true,false}) {
        CHECK(pod::selectLaunch(copy,split,sam)==Status::active);
        const auto power=split.launchProfile(sam);
        CHECK(at<float>(replacement,0x76c)==power.launchSpeed() && at<float>(replacement,0x770)==power.launchSpeed());
        CHECK(at<float>(replacement,0x77c)==12.0f*(power.launchSpeed()-30.0f)/80.0f);
        CHECK(at<float>(reloaded,0x74)==power.linearDamping());
        CHECK(pod::sync(copy,split,next)==Status::active && next.damping==Status::active);
        CHECK(at<float>(reloaded,0x74)==power.linearDamping());
        checkGates(copy,original,1500);
    }
    std::puts("PASS: automatic Sam/cargo switching, changed body and conflicting drag, gates unchanged");

    alignas(16) Byte entries[48]{}, object[0x450]{}, entity[0x530]{};
    at<Byte*>(root,0xf0)=entries;
    at<DWORD>(root,0xfc)=2;
    at<Byte*>(entries,24)=object;
    at<DWORD>(entries,32)=at<DWORD>(object,0x70)=42;
    at<DWORD>(entries,40)=1;
    at<Byte*>(object,0)=copy+0x3283e08;
    at<WORD>(object,0x28)=0x0e05;
    at<Byte*>(object,0x448)=entity+0x20;
    at<Byte*>(entity,0)=table(0x33c8728,0x1f9a3f0,0x1fea8f0);
    at<double>(object,0xf0)=120;
    at<double>(object,0xf8)=200;
    at<double>(entity,0xe8)=360;
    at<double>(entity,0xf0)=520;
    at<double>(entity,0xf8)=1000;
    CHECK(pod::observe(copy,state.previous).metres==400.0);
    const auto token=reinterpret_cast<uintptr_t>(entity);
    CHECK(!pod::observe(copy,state.previous,token+8).launcher);
    CHECK(pod::observe(copy,state.previous,token).metres==400.0);
    CHECK(VirtualAlloc(copy+0x623d000,pageSize,MEM_COMMIT,PAGE_READWRITE));
    alignas(16) Byte sys[0x60]{},players[8]{},player[0x670]{};
    at<Byte*>(copy,0x623df40)=sys;
    at<unsigned>(sys,0x38)=1;
    at<Byte*>(sys,0x40)=players;
    at<Byte*>(players,0)=player;
    at<pod::Point>(player,0x650)={120,200,700};
    const auto spatial=pod::observe(copy,state.previous,token);
    CHECK(spatial.metres==400 && spatial.samDistance==500 && spatial.relativeHeight==300);
    at<Byte*>(copy,0x623df40)=nullptr;
    alignas(16) Byte podShell[0x508]{},info[16]{},carrier[0x60]{},bay[0x1d0]{},stacks[24]{};
    alignas(16) Byte stack[3][0x120]{},links[3][16]{},bags[6][16]{};
    at<Byte*>(entries,0)=podShell;
    at<DWORD>(entries,16)=1;
    at<DWORD>(entries,8)=at<DWORD>(podShell,0x70)=100;
    at<Byte*>(podShell,0)=copy+0x3287030;
    at<WORD>(podShell,0x28)=0xe0e;
    at<uintptr_t>(podShell,0x4e8)=token+0x20;
    at<Byte*>(podShell,0xa0)=info;
    at<Byte*>(info,0)=copy+0x3287928;
    at<Byte*>(podShell,0x260)=carrier;
    at<uint64_t>(info,8)=at<uint64_t>(carrier,0x18)=0x1f00000000000001ull;
    at<unsigned>(carrier,0x28)=1;
    at<Byte*>(carrier,0x30)=bay;
    at<Byte*>(bay,8)=carrier;
    CHECK(pod::cargoCount(copy,state.previous,token)==0);
    at<unsigned>(bay,0x10)=3;
    at<Byte*>(bay,0x18)=stacks;
    for (int j=0;j<3;++j) {
        at<Byte*>(stacks,8*j)=stack[j];
        at<unsigned>(stack[j],0x108)=2;
        at<Byte*>(stack[j],0x110)=links[j];
        for (int m=0;m<2;++m) {
            at<Byte*>(links[j],8*m)=bags[2*j+m];
            at<Byte*>(bags[2*j+m],0)=copy+0x327da68;
        }
    }
    CHECK(pod::cargoCount(copy,state.previous,token)==6);
    CHECK(pod::cargoCount(copy,state.previous,token+8)==-1);
    for (Byte* field : {podShell+0x28,carrier+0x18,carrier+0x48,info+8,bags[3]+0}) {
        *field^=1;
        CHECK(pod::cargoCount(copy,state.previous,token)==-1);
        *field^=1;
    }
    std::puts("PASS: selected flight only, 3x2 packages, empty, wrong links, unsupported and nested cargo");
    at<double>(entity,0xe8)=124;
    at<double>(entity,0xf0)=203;
    at<float>(entity,0x500)=60;
    at<float>(entity,0x504)=80;
    at<float>(entity,0x508)=100;
    const auto early = pod::observe(copy,state.previous);
    CHECK(early.metres==5 && std::abs(early.launchSpeed-std::sqrt(20000.0))<0.001);
    CHECK(std::abs(early.elevation-45)<0.001);
    at<float>(entity,0x500)=NAN;
    CHECK(pod::observe(copy,state.previous).launchSpeed==0);
    at<Byte*>(object,0x448)=nullptr;
    CHECK(!pod::observe(copy,state.previous).launcher);
    std::puts("PASS: independent XY measurement on synthetic launcher/pod (240 x 320 = 400 m)");
}

static void checkDynamics() {
    using pod::Movement;
    for (const auto metres : {600u,760u,900u,1300u,1500u}) {
        Settings automatic{};
        CHECK(pod::parse("[CatapultPodRange]\nRangeMeters="+std::to_string(metres),automatic));
        const auto cargo=automatic.launchProfile(false);
        CHECK(cargo.linearDamping()==0.18f && cargo.launchSpeed()==Settings(true,600).launchSpeed());
        for (int fps : {30,60,120,240}) {
            const float dt=1.0f/fps;
            for (const double angle : {19.8,21.0,28.0,31.5,42.0}) {
                const double theta=angle*std::numbers::pi/180;
                const double k=cargo.linearDamping(),decay=std::exp(-k*dt);
                Movement v{static_cast<float>(cargo.launchSpeed()*std::cos(theta)),0,
                           static_cast<float>(cargo.launchSpeed()*std::sin(theta))};
                pod::Point position{2,0,4};
                for (int j=0;j<fps*30 && position.z>=0;++j) {
                    const float vertical=v.z;
                    pod::containCargo(v,position,automatic.metres,dt,automatic.cargoLimit);
                    CHECK(v.z==vertical);
                    position.x+=v.x*(1-decay)/k;
                    position.z+=(v.z+9.81/k)*(1-decay)/k-9.81*dt/k;
                    v.x=static_cast<float>(v.x*decay);
                    v.z=static_cast<float>((v.z+9.81/k)*decay-9.81/k);
                    CHECK(std::hypot(position.x,position.z)<600.01);
                }
                CHECK(position.z<0 && position.x>400);
            }
        }
    }
    std::puts("PASS: 100 automatic cargo flights with altitude and the 600 m brake, 30-240 Hz");
    for (const auto m : {351u,500u,600u,740u,900u,1000u,1250u,1500u}) {
        Settings c{true,m};
        const auto distance=freeFlight(c.launchSpeed(),c.linearDamping(),30);
        CHECK(c.launchSpeed()<=150 && c.linearDamping()>=0.02f && c.linearDamping()<0.30f);
        CHECK(std::abs(distance-m)<1.0);
        std::printf("PASS: %u m auto, %.2f m/s, damping %.4f, 30 deg simulation %.2f m\n",
                    m,c.launchSpeed(),c.linearDamping(),distance);
    }
    for (unsigned ceiling : {600u,740u,1000u,1500u}) {
        for (float dt : {1/30.0f,1/60.0f,1/240.0f,0.25f}) {
            double radius=ceiling-100.0;
            pod::Movement v{149,0,0};
            for (int j=0;j<static_cast<int>(6/dt);++j) {
                pod::containCargo(v,{radius,0,0},1500,dt,ceiling);
                radius+=dt*v.x;
                CHECK(radius<ceiling+0.001);
            }
            CHECK(radius>ceiling-0.05);
            v={50,6,-5};
            CHECK(pod::containCargo(v,{radius,0,100},1500,dt,ceiling) && v.x<0 && v.y==6 && v.z==-5);
        }
    }
    Settings weak{true,600};
    weak.turnDegrees=0;
    weak.deadZone=0.4f;
    weak.acceleration=20;
    pod::Movement limited{0,100,3};
    pod::Steering custom{};
    CHECK(!custom.update(limited,{1,0},{1,0},false,0.1f,weak) && limited.x==0);
    limited={};
    CHECK(!custom.update(limited,{0.3f,0},{1,0},true,0.1f,weak));
    CHECK(custom.update(limited,{1,0},{1,0},true,0.1f,weak) && std::abs(limited.x-2)<0.001f);
    std::puts("PASS: 3D cargo limits, different frame times, steering options");
    for (int fps : {30,60,120,240}) {
        const float dt=1.0f/static_cast<float>(fps);
        pod::Steering steer{};
        Movement v{0,100,17,5};
        CHECK(!steer.update(v,{0.1f,0},{1,0},false,dt));
        CHECK(!steer.update(v,{NAN,0},{1,0},false,dt));
        CHECK(!steer.update(v,{1,0},{1,0},false,0));
        for (int j=0;j<fps/2;++j) {
            const auto before=v;
            CHECK(steer.update(v,{1,0},{1,0},false,dt));
            CHECK(v.x>before.x && v.y<before.y);
            CHECK(std::hypot(v.x-before.x,v.y-before.y)<166*dt);
            CHECK(std::abs(std::hypot(v.x,v.y)-100)<0.003f && v.z==17 && v.w==5);
        }
        CHECK(v.x>62 && v.x<67);
        for (int j=0;j<fps;++j) steer.update(v,{},{1,0},false,dt);
        CHECK(steer.yawRate==0 && v.x>72 && v.x<75);
        v={0,0,-5,7};
        CHECK(!steer.update(v,{0,0},{1,0},true,dt));
        auto step=[&](float x,float y) {
            const auto before=v;
            steer.update(v,{x,y},{1,0},true,dt);
            CHECK(std::hypot(v.x-before.x,v.y-before.y)<=100.01f*dt);
            CHECK(v.z==-5 && v.w==7);
        };
        for (int j=0;j<fps;++j) {
            const auto before=v;
            step(1,0);
            CHECK(v.x>=before.x && v.y==0 && v.x<=24);
        }
        CHECK(v.x>23.95f);
        const float cruise=v.x;
        for (int j=0;j<fps;++j) step(-1,0);
        CHECK(v.x< -23.9f);
        for (int j=0;j<fps;++j) step(0,0);
        CHECK(!steer.braking && v.x==0 && v.y==0);
        for (int j=0;j<fps;++j) steer.update(v,{0,0.57f},{0,1},true,dt);
        CHECK(v.x< -11.9f && v.x>=-12.01f && v.y==0);
        // Compare responses against a synthetic horizontal drag load.
        // It approximates the old steady speed, not DS2's chute equations.
        v={0,0,-5,7};
        float prior=0;
        const float drag=std::exp(-3.8f*dt);
        for (int j=0;j<fps*2;++j) {
            prior=(prior+std::min(46.0f*dt,(14-prior)*(1-std::exp(-dt/0.16f))))*drag;
            step(1,0);
            v.x*=drag;
        }
        CHECK(v.x>prior*1.85f && v.x<24 && v.x>15);
        std::printf("PASS: %d Hz synthetic drag %.2f -> %.2f m/s\n",fps,prior,v.x);
        v={};
        for (int j=0;j<fps;++j) steer.update(v,{1,0},{1,0},true,dt,Settings{true,600,true,true,true,5});
        CHECK(v.x<=5 && v.x>4.99f);
        double x=580;
        bool hit=false;
        for (int j=0;j<fps*4;++j) {
            v={35,0,-4,1};
            hit|=pod::containCargo(v,{x,0,0},600,dt);
            x+=v.x*dt;
            CHECK(x<=603.001 && v.z==-4 && v.w==1);
        }
        CHECK(hit && x>602.8);
        v={-14,3,-4};
        CHECK(!pod::containCargo(v,{603,0,0},600,dt));
        v={14,6,-4};
        CHECK(!pod::containCargo(v,{200,0,70},600,dt));
        CHECK(pod::containCargo(v,{740,0,100},1000,dt) && v.y==6 && v.z==-4 && v.x<0);
        std::printf("PASS: %d Hz turn, glide %.2f m/s, release, analog, cargo guard %.2f m\n",fps,cruise,x);
    }
}

static void render(const pod::Profile& view,const char* file) {
    Gdiplus::GdiplusStartupInput start;
    ULONG_PTR token{};
    CHECK(Gdiplus::GdiplusStartup(&token,&start,nullptr)==Gdiplus::Ok);
    HDC dc=CreateCompatibleDC(nullptr);
    CHECK(dc);
    BITMAPINFO info{};
    auto& h=info.bmiHeader;
    h.biSize=sizeof(h);
    h.biWidth=654;
    h.biHeight=249;
    h.biBitCount=32;
    h.biPlanes=1;
    h.biCompression=BI_RGB;
    void* pixels{};
    HBITMAP bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    CHECK(bmp && pixels);
    const auto old=SelectObject(dc,bmp);
    CHECK(old);
    pod::drawPreview(dc,h.biWidth,h.biHeight,view,true);
    GdiFlush();
    const DWORD bytes=h.biWidth*h.biHeight*4;
    BITMAPFILEHEADER hdr{};
    hdr.bfType=0x4d42;
    hdr.bfOffBits=sizeof(hdr)+sizeof(h);
    hdr.bfSize=hdr.bfOffBits+bytes;
    std::ofstream dest(file,std::ios::binary);
    dest.write(reinterpret_cast<const char*>(&hdr),sizeof(hdr));
    dest.write(reinterpret_cast<const char*>(&h),sizeof(h));
    dest.write(static_cast<const char*>(pixels),bytes);
    CHECK(dest.good());
    SelectObject(dc,old);
    DeleteObject(bmp);
    DeleteDC(dc);
    Gdiplus::GdiplusShutdown(token);
}

static void checkPreview(Byte* copy,Byte* action) {
    alignas(16) Byte predictor[0x88]{},arc[0xb0]{},resource[0xb0]{};
    pod::Point points[]={{100,100,100},{110,100,107},{120,115,96}};
    pod::Profile view{};
    at<DWORD>(action,0x198)=2;
    at<Byte*>(action,0x328)=predictor+0x20;
    at<Byte*>(predictor,0)=copy+0x33b1878;
    at<pod::Movement>(predictor,0x50)={127.16f,0,67.6f};
    auto read=[&]{return pod::readPreview(copy,action,view,pod::podDamping,Settings{true,600});};
    CHECK(read() && view.estimate && view.cargo && view.metres>601 && view.metres<603);
    CHECK(view.angle>27.9f && view.angle<28.1f);
    render(view,"preview-test.bmp");
    pod::Point full[81]{};
    for (unsigned j=0;j<81;++j) full[j]={view.along[j]*0.94,0,view.up[j]+j*0.25};
    at<Byte*>(predictor,0x60)=arc;
    predictor[0x69]=1;
    at<Byte*>(arc,0)=copy+0x3392878;
    at<Byte*>(arc,0x30)=resource;
    at<Byte*>(resource,0)=copy+0x33934b8;
    at<float>(resource,0xa0)=20;
    at<float>(arc,0xa0)=10;
    at<DWORD>(arc,0x50)=3;
    at<pod::Point*>(arc,0x58)=points;
    CHECK(read() && !view.estimate && view.metres==25 && view.height==-4);
    CHECK(at<float>(arc,0xa0)==20);
    action[0x19c]=1;
    at<pod::Point*>(arc,0x58)=full;
    at<DWORD>(arc,0x50)=81;
    CHECK(read() && !view.estimate && !view.cargo && view.metres>564 && view.metres<568);
    render(view,"preview-arc.bmp");
    Settings longRange{};
    CHECK(pod::parse("[CatapultPodRange]\nRangeMeters=1300",longRange));
    pod::Point path[256]{};
    constexpr double k=0.049,g=9.81;
    const double angle=21.3*std::numbers::pi/180;
    const float vx=static_cast<float>(137.7*std::cos(angle)),vz=static_cast<float>(137.7*std::sin(angle));
    for (unsigned j=0;j<256;++j) {
        const auto t=j*0.0667333,step=-std::expm1(-k*t)/k;
        path[j]={vx*step,0,(vz+g/k)*step-g*t/k};
    }
    CHECK(path[255].x>1400 && path[255].z<-350);
    CHECK(pod::makeProfile(view,path,142,{vx,0,vz},0.049f,1300,false) && !view.estimate);
    const float terrain=view.metres;
    CHECK(pod::makeProfile(view,path,256,{vx,0,vz},0.049f,1300,false));
    CHECK(view.estimate && view.exhausted && std::abs(view.metres-terrain)<10 && view.metres>970 && view.metres<974);
    std::printf("PASS: terrain %.1f m, exhausted arc %.1f m, fallback %.1f m\n",terrain,path[255].x,view.metres);
    render(view,"preview-estimate.bmp");
    at<pod::Point*>(arc,0x58)=path;
    at<DWORD>(arc,0x50)=142;
    at<pod::Movement>(predictor,0x50)={vx,0,vz};
    action[0x19c]=0;
    CHECK(pod::readPreview(copy,action,view,0.049f,longRange));
    CHECK(view.cargo && view.limited && view.count<142 && view.limit==600);
    CHECK(view.metres<600 && std::abs(std::hypot(view.metres,view.height)-600)<0.01);
    render(view,"preview-limit.bmp");
    pod::publishPreview(view);
    pod::endPreview(true);
    CHECK(!pod::currentPreview(view) && pod::recentPreview(view,true) && !pod::recentPreview(view,false));
    action[0x19c]=1;
    CHECK(pod::readPreview(copy,action,view,0.049f,longRange));
    CHECK(!view.cargo && !view.limited && view.metres==terrain && view.limit==1300);
    at<pod::Movement>(predictor,0x50)={127.16f,0,67.6f};
    at<pod::Point*>(arc,0x58)=full;
    at<DWORD>(arc,0x50)=81;
    full[2].z=NAN;
    CHECK(read() && view.estimate);
    at<DWORD>(arc,0x50)=999;
    CHECK(read() && view.estimate);
    at<float>(predictor,0x50)=NAN;
    CHECK(!read());
    at<DWORD>(action,0x198)=3;
    CHECK(!read());
    std::puts("PASS: profile samples, invalid paths, level estimate, marker size and GDI+ render");
    at<DWORD>(action,0x198)=2;
    at<float>(predictor,0x50)=127.16f;
    pod::processAction(action,0.03f,nullptr,nullptr);
    CHECK(pod::currentPreview(view) && view.count>0);
    at<float>(predictor,0x50)=0;
    pod::processAction(action,0.03f,nullptr,nullptr);
    CHECK(pod::currentPreview(view) && view.count>0);
    Sleep(180);
    pod::processAction(action,0.03f,nullptr,nullptr);
    CHECK(pod::currentPreview(view) && !view.count);
    render(view,"preview-wait.bmp");
    at<float>(predictor,0x50)=127.16f;
    pod::processAction(action,0.03f,nullptr,nullptr);
    CHECK(pod::currentPreview(view) && view.count>0);
    at<DWORD>(action,0x198)=0;
    pod::processAction(action,0.03f,nullptr,nullptr);
    CHECK(!pod::currentPreview(view));
    pod::takeSteeringEvents();
    // Use a transparent offscreen window to reproduce a demotion without
    // disturbing the foreground application or opening a visible test UI.
    const auto style=WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TRANSPARENT;
    HWND panel=CreateWindowExW(style,L"STATIC",L"",WS_POPUP,-32000,-32000,2,2,nullptr,nullptr,
                               GetModuleHandleW(nullptr),nullptr);
    CHECK(panel && SetLayeredWindowAttributes(panel,0,0,LWA_ALPHA));
    HWND host=GetDesktopWindow();
    CHECK(pod::ensurePreviewWindow(panel,host));
    CHECK(pod::takeSteeringEvents()==pod::overlayReady);
    CHECK(SetWindowPos(panel,HWND_NOTOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE));
    CHECK(!(GetWindowLongW(panel,GWL_EXSTYLE)&WS_EX_TOPMOST));
    CHECK(pod::ensurePreviewWindow(panel,host));
    CHECK(pod::takeSteeringEvents()==pod::overlayRestored && IsWindowVisible(panel));
    CHECK((GetWindowLongW(panel,GWL_EXSTYLE)&WS_EX_TOPMOST) && GetForegroundWindow()!=panel);
    CHECK(pod::ensurePreviewWindow(panel,host) && !pod::takeSteeringEvents());
    CHECK(DestroyWindow(panel));
    std::puts("PASS: aim gaps, no stale distance, exit, demotion and HUD restoration without activation");
}

static void checkSteering(Byte* copy, const Byte* original) {
    for (DWORD rva : {0x108f000ul,0x1091000ul,0x1093000ul,0xe40000ul,0x3261000ul,
                      0x33c6000ul,0xa35000ul,0x190000ul,0x1fd0000ul}) {
        CHECK(VirtualAlloc(copy+rva,pageSize,MEM_COMMIT,PAGE_READWRITE));
        std::memcpy(copy+rva,original+rva,pageSize);
    }
    const auto header=reinterpret_cast<const IMAGE_NT_HEADERS64*>(original+
        reinterpret_cast<const IMAGE_DOS_HEADER*>(original)->e_lfanew);
    auto relocate=[&](DWORD slot,DWORD rva) {
        auto value=at<uintptr_t>(copy,slot);
        CHECK(value==header->OptionalHeader.ImageBase+rva || value==reinterpret_cast<uintptr_t>(original+rva));
        at<Byte*>(copy,slot)=copy+rva;
    };
    relocate(0x3261ae8,0x108fd70);
    relocate(0x33c6478,0xa35b10);
    relocate(0x33c6480,0xa35b50);
    const Settings s{true,600};
    Settings noHook{true,600,false,false,false};
    noHook.showPreview=false;
    noHook.logCargo=false;
    CHECK(pod::installSteering(copy,noHook)==Status::inactive);
    CHECK(pod::installSteering(copy,{true,350})==Status::inactive);
    CHECK(pod::installSteering(copy,{false,600})==Status::inactive);
    for (DWORD rva : {0x108fd9bul,0x109002ful,0x1090e9ful,0x1091b95ul,0x1091bfeul,0x1091c4ful,
                      0x1093041ul,0x109310ful,0x1093187ul,0xe400f0ul,0xa35b10ul,0xa35b50ul,
                      0x1901d0ul,0x3261ae8ul,0x33c6478ul,0x33c6480ul,0x1fd061aul,0x1fd0698ul}) {
        copy[rva]^=1;
        CHECK(pod::installSteering(copy,s)==Status::conflict);
        copy[rva]^=1;
    }
    DWORD old;
    CHECK(VirtualProtect(copy+0x3261000,pageSize,PAGE_READONLY,&old));
    CHECK(pod::installSteering(copy,s)==Status::active);
    CHECK(pod::installSteering(copy,s)==Status::conflict);
    CHECK(protection(copy+0x3261ae8)==PAGE_READONLY);
    CHECK(at<Byte*>(copy,0x3261ae8)!=copy+0x108fd70);
    CHECK(!std::memcmp(copy+0x1093000,original+0x1093000,pageSize));
    CHECK(!std::memcmp(copy+0xa35000,original+0xa35000,pageSize));
    std::puts("PASS: action slot, velocity functions, 18 conflict cases, native code intact");
    alignas(16) Byte action[0x360]{},root[0x90]{},states[16]{},objects[24]{},record[16]{};
    alignas(16) Byte entity[0xb90]{},launcher[0x450]{},behavior[0x98]{},mover[0x140]{},parts[16]{};
    at<Byte*>(copy,0x623ead8)=root;
    at<Byte*>(root,0)=copy+0x3286cc8;
    at<Byte*>(root,0x58)=states;
    at<Byte*>(root,0x48)=objects;
    at<Byte*>(states,8)=record;
    at<Byte*>(objects,16)=launcher;
    at<uint64_t>(record,8)=0x1f00000000000000ull | (2ull<<41);
    at<Byte*>(action,0)=copy+0x3261a78;
    at<uint64_t>(action,0x318)=1ull<<41;
    at<Byte*>(launcher,0)=copy+0x3283e08;
    at<WORD>(launcher,0x28)=0x0e05;
    at<Byte*>(launcher,0x448)=entity+0x20;
    at<Byte*>(entity,0)=copy+0x33c8728;
    at<Byte*>(entity,0xb80)=behavior;
    at<Byte*>(entity,0xa8)=parts;
    at<unsigned>(entity,0xb0)=2;
    at<Byte*>(parts,8)=mover;
    at<Byte*>(mover,0)=copy+0x33c63b0;
    at<Byte*>(mover,0x48)=entity;
    at<Byte*>(behavior,0)=copy+0x33c5878;
    CHECK(!pod::activePod(copy,action).mover);
    at<DWORD>(action,0x198)=3;
    for (unsigned i : {0u,1u}) {
        action[0x19c]=static_cast<Byte>(i);
        behavior[0x78]=0;
        CHECK(pod::activePod(copy,action).mover==mover && !pod::activePod(copy,action).chute);
        behavior[0x78]=1;
        CHECK(pod::activePod(copy,action).entity==entity && pod::activePod(copy,action).chute);
        for (Byte* field : {entity,entity+0x558,mover,mover+0x48,behavior+0x79,record+15,launcher+0x28}) {
            *field^=1;
            CHECK(!pod::activePod(copy,action).mover);
            *field^=1;
        }
    }
    std::puts("PASS: active Sam/cargo, launcher reference, chute, ended and wrong owner");
    CHECK(VirtualAlloc(copy+0x623d000,pageSize,MEM_COMMIT,PAGE_READWRITE));
    alignas(16) Byte controls[0x7360]{},systemData[0x60]{},players[8]{},player[0x670]{};
    at<Byte*>(entity,0xc0)=parts;
    CHECK(!pod::activePod(copy,action).mover);
    at<Byte*>(entity,0xc0)=mover;
    at<Byte*>(action,0xa0)=controls;
    at<Byte*>(copy,0x623df40)=systemData;
    at<unsigned>(systemData,0x38)=1;
    at<Byte*>(systemData,0x40)=players;
    at<Byte*>(players,0)=player;
    auto get=[](Byte* body,pod::Movement* value) {
        *value=at<pod::Movement>(body,0x130);
        return value;
    };
    auto set=[](Byte* body,const pod::Movement* value) {
        at<pod::Movement>(body,0x130)=*value;
    };
    constexpr float dt=1.0f/60;
    auto& timer=at<float>(action,0x1d8);
    auto& v=at<pod::Movement>(mover,0x130);
    auto& pos=at<pod::Point>(entity,0xe8);
    at<pod::Movement>(entity,0x500)={0,100,20,0};
    auto step=[&] {
        pod::processAction(action,dt,get,set);
        pos.x+=v.x*dt;
        pos.y+=v.y*dt;
        pos.z+=v.z*dt;
    };
    for (unsigned i : {0u,1u}) {
        action[0x19c]=static_cast<Byte>(i);
        behavior[0x78]=0;
        pos={};
        v={0,100,20,1};
        timer=0;
        controls[0x7358]=1;
        at<float>(controls,0x3184)=1;
        step();
        CHECK(v.x==0 && timer==0);
        bool isCargo{};
        CHECK(pod::takeFlight(isCargo)==reinterpret_cast<uintptr_t>(entity) && isCargo==(i==0));
        controls[0x7358]=0;
        for (int j=0;j<31;++j) {
            if (j%4==1) std::thread(step).join(); else step();
            CHECK(timer>=0.1f && timer<0.3f && v.z==20);
            timer+=dt;
        }
        CHECK(v.x>60 && v.x<70);
        pod::MotionSample m{};
        CHECK(pod::takeMotion(m) && m.sam==(i!=0) && !m.chute && m.frames==31);
        CHECK(m.distance>45 && m.distance<51 && m.maxChange==0);
        CHECK(pod::takeSteeringEvents()==(i?(pod::samFlight|pod::samTurn):(pod::cargoFlight|pod::cargoTurn)));
        behavior[0x78]=1;
        v={0,0,-5,1};
        for (int j=0;j<61;++j) {
            if (j%3==0) std::thread(step).join(); else step();
            CHECK(timer>=0.1f && timer<0.3f && v.z==-5);
            timer+=dt;
        }
        CHECK(pod::takeMotion(m) && m.sam==(i!=0) && m.chute && m.maxChange==0);
        CHECK(m.distance>11.8f && m.distance<12.1f && v.x>23.95f);
        CHECK(pod::takeSteeringEvents()==(i?pod::samGlide:pod::cargoGlide));
        pos={603,0,0};
        step();
        CHECK(i?v.x>23.95f:v.x==0);
        CHECK(pod::takeSteeringEvents()==(i?0u:pod::guardActive));
        at<DWORD>(action,0x198)=0;
        step();
        at<DWORD>(action,0x198)=3;
    }
    std::puts("PASS: synthetic action updates, both modes, disabled inputs, timer, motion and cargo-only limit");
    action[0x19c]=0;
    checkDynamics();
    checkPreview(copy,action);
}

static void checkImage(const wchar_t* path) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    CHECK(file != INVALID_HANDLE_VALUE);
    HANDLE mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE,
                                        0, 0, nullptr);
    CHECK(mapping);
    auto original = static_cast<const Byte*>(MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0));
    CHECK(original);
    const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(original);
    const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(original + dos->e_lfanew);
    CHECK(nt->OptionalHeader.SizeOfImage == 0xb292000);
    // Copy only the relevant pages into private memory. No game code is executed.
    auto copy = static_cast<Byte*>(VirtualAlloc(nullptr, 0xb292000, MEM_RESERVE, PAGE_NOACCESS));
    CHECK(copy);
    for (DWORD rva : {0ul, 0x1090000ul, codePage, dataPage}) {
        CHECK(VirtualAlloc(copy + rva, pageSize, MEM_COMMIT, PAGE_READWRITE));
        std::memcpy(copy + rva, original + rva, pageSize);
    }
    CHECK(*operand(copy + first) == 122500.0f && *operand(copy + second) == 129600.0f);
    auto header = reinterpret_cast<IMAGE_NT_HEADERS64*>(copy + dos->e_lfanew);
    CHECK(pod::install(copy, {false,600}) == Status::inactive);
    CHECK(pod::install(copy, {true,350}) == Status::inactive);
    CHECK(pod::install(copy, {true,1501}) == Status::invalid);
    header->FileHeader.TimeDateStamp ^= 1;
    CHECK(pod::install(copy, {true,600}) == Status::unsupported);
    header->FileHeader.TimeDateStamp ^= 1;
    for (DWORD rva : {first, second+4, 0x1090135ul, 0x1090272ul, 0x10903b2ul, 0x34623f8ul, 0x346240cul}) {
        copy[rva] ^= 1;
        CHECK(pod::install(copy, {true,600}) == Status::conflict);
        copy[rva] ^= 1;
        CHECK(!std::memcmp(copy + codePage, original + codePage, pageSize));
    }
    std::puts("PASS: disabled, native, invalid, wrong build, tampered code and shared constants");
    DWORD old;
    CHECK(VirtualProtect(copy + dataPage, pageSize, PAGE_NOACCESS, &old));
    CHECK(pod::install(copy, {true,600}) == Status::unsupported);
    CHECK(!std::memcmp(copy + codePage, original + codePage, pageSize));
    CHECK(VirtualProtect(copy + dataPage, pageSize, PAGE_READONLY, &old));
    for (unsigned metres : {351u, 600u, 777u, 1000u, 1500u}) {
        CHECK(VirtualProtect(copy + codePage, pageSize, PAGE_READWRITE, &old));
        std::memcpy(copy + codePage, original + codePage, pageSize);
        CHECK(VirtualProtect(copy + codePage, pageSize, PAGE_EXECUTE_READ, &old));
        const auto result = pod::install(copy, {true,metres});
        if (result != Status::active) std::printf("Unexpected status %d\n", static_cast<int>(result));
        CHECK(result == Status::active);
        CHECK(pod::install(copy, {true,700}) == Status::conflict);
        checkGates(copy, original, metres);
    }
    checkResources(copy,original);
    checkSteering(copy,original);
    CHECK(VirtualFree(copy, 0, MEM_RELEASE));
    CHECK(UnmapViewOfFile(original));
    CloseHandle(mapping);
    CloseHandle(file);
}

int wmain(int argc, wchar_t** argv) {
    std::setvbuf(stdout,nullptr,_IONBF,0);
    CHECK(argc == 3);
    if (!std::wcscmp(argv[1], L"--image")) checkImage(argv[2]);
    else checkSettingsAndLoader(argv[1], argv[2]);
    return 0;
}
