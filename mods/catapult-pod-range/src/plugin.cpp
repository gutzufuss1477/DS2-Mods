#include "range.h"
#include <cstdio>
#include <cwchar>
#include <iterator>
#include <cmath>

namespace {
HMODULE module;
volatile LONG started;

bool loadSettings(const wchar_t* path, pod::Settings& settings,unsigned& errorLine) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    char buffer[16384];
    LARGE_INTEGER size{};
    DWORD n = 0;
    const bool ok = GetFileSizeEx(file, &size) && size.QuadPart > 0 &&
        size.QuadPart <= static_cast<LONGLONG>(sizeof(buffer)) &&
        ReadFile(file, buffer, sizeof(buffer), &n, nullptr) && n == size.QuadPart;
    CloseHandle(file);
    return ok && pod::parse({buffer, n}, settings,&errorLine);
}

const char* message(pod::Status result, pod::Settings config, char (&detail)[128]) {
    using enum pod::Status;
    const auto metres=config.metres;
    const auto loading=config.loadRadius();
    switch (result) {
    case waiting: return "WAIT  Waiting for stable catapult resources.";
    case ready: return "READY  Image checks passed.";
    case pod::Status::active:
        sprintf_s(detail, "ACTIVE  range %u/%u m, loading %u/%u m, Sam max launch %.1f. Monitoring pod distance.",
                  metres, metres + 10, loading, loading + 16, config.launchSpeed());
        return detail;
    case inactive: return "OFF  Disabled or set to native 350 m.";
    case invalid: return "OFF  Check ds2_catapult_pod_range.ini. Missing or invalid settings.";
    case unsupported: return "OFF  Unsupported DS2.exe. Expected PC 1.10.89.0.";
    case conflict: return "STOP  Unexpected catapult code or settings. Check build and other mods.";
    case noMemory: return "OFF  Could not allocate nearby read-only range data.";
    case protection: return "STOP  Could not access a required code or resource page.";
    case rolledBack: return "OFF  Update failed. Previous values restored.";
    case critical: return "ERROR  Could not verify rollback or restore protection. Restart without mod.";
    }
    return "ERROR  Unknown state.";
}

void logLine(HANDLE log, const char* detail) {
    char line[256];
    const int length = sprintf_s(line, "Catapult Pod Range " POD_VERSION " | %s\r\n",detail);
    OutputDebugStringA(line);
    if (log != INVALID_HANDLE_VALUE) {
        DWORD written;
        WriteFile(log,line,static_cast<DWORD>(length),&written,nullptr);
    }
}

void reportEvents(HANDLE log) {
    const unsigned flags=pod::takeSteeringEvents();
    pod::MotionSample sample{};
    if (pod::takeMotion(sample)) {
        char line[180];
        sprintf_s(line,"MOTION  %s %s, %u updates/%.2f s, XY %.2f m, speed %.2f m/s, max dt %.1f ms, max deviation %.2f m/s.",
                  sample.sam?"Sam":"Cargo",sample.chute?"glide":"turn",sample.frames,sample.seconds,
                  sample.distance,sample.speed,sample.maxGap*1000,sample.maxChange);
        logLine(log,line);
    }
    if (!flags) return;
    static constexpr struct {unsigned bit; const char* line;} messages[] = {
        {pod::aimReady,"AIM  In-game trajectory samples available."},
        {pod::estimated,"AIM  Level-ground estimate, no valid terrain curve."},
        {pod::arcExhausted,"AIM  All 256 trajectory points used. Last point is not a confirmed impact."},
        {pod::cargoPower,"POWER  Cargo profile verified, 600 m launch settings."},
        {pod::samPower,"POWER  Sam profile verified, using configured range."},
        {pod::powerConflict,"WARNING  Could not switch launch profile. Stop cargo tests and check resources."},
        {pod::aimUnavailable,"AIM  No valid trajectory or launch vector for the profile."},
        {pod::overlayReady,"HUD  Profile window shown."},
        {pod::overlayRestored,"HUD  Profile raised above game again."},
        {pod::overlayFailed,"HUD  Profile window failed."},
        {pod::samFlight,"BODY  Sam pod resolved."},
        {pod::cargoFlight,"BODY  Cargo pod resolved."},
        {pod::samTurn,"TURN  Sam, direct in-flight steering."},
        {pod::cargoTurn,"TURN  Cargo, direct in-flight steering."},
        {pod::samGlide,"GLIDE  Sam, direct chute steering."},
        {pod::cargoGlide,"GLIDE  Cargo, direct chute steering."},
        {pod::guardActive,"GUARD  Outward cargo speed limited."},
        {pod::guardUnavailable,"SKIP  Cargo boundary missing player reference."},
        {pod::missingBody,"SKIP  No matching pod mover during flight."},
        {pod::steeringBlocked,"SKIP  Could not verify pod velocity."},
        {pod::tickFault,"SKIP  Action data unavailable during update."}
    };
    static unsigned warned{};
    for (const auto& message : messages) {
        if (!(flags & message.bit) || (warned & message.bit)) continue;
        logLine(log,message.line);
        if (message.bit==pod::tickFault || message.bit==pod::overlayFailed) warned|=message.bit;
    }
}

struct Flight {
    pod::Sample peak{};
    unsigned idle = 0;
    bool vectorLogged = false;
    void report(HANDLE log) const {
        char line[160];
        if (peak.samDistance>=0)
            sprintf_s(line,"OBSERVED  Peak XY %.1f m from launcher, at that sample %.1f m from Sam in 3D, height %+.1f m.",
                      peak.metres,peak.samDistance,peak.relativeHeight);
        else sprintf_s(line,"OBSERVED  Peak XY %.1f m from launcher. Sam position unavailable.",peak.metres);
        logLine(log,line);
    }
    void update(HANDLE log, pod::Sample sample) {
        char line[128];
        if (sample.launcher != peak.launcher || sample.pod != peak.pod ||
            (sample.metres < 8 && peak.metres > 25)) {
            if (peak.metres > 25 && idle < 20) report(log);
            peak = {};
            idle = 0;
            vectorLogged = false;
            // Ignore pre-existing distant entities until seen near their launcher.
            if (!sample.launcher || sample.metres > 80) return;
            peak.launcher = sample.launcher;
            peak.pod = sample.pod;
        }
        if (!peak.launcher) return;
        if (!vectorLogged && sample.launchSpeed > 0) {
            sprintf_s(line,"VECTOR  Stored pod speed %.1f m/s, elevation %.1f deg at %.1f m.",
                      sample.launchSpeed,sample.elevation,sample.metres);
            logLine(log,line);
            vectorLogged = true;
        }
        if (sample.metres > peak.metres + 0.1) {
            if (sample.metres - peak.metres > 100) { peak = {}; return; }
            if (sample.metres > 350 && peak.metres <= 350) {
                sprintf_s(line,"OVER 350  measured %.1f m from launcher.",sample.metres);
                logLine(log,line);
            } else if (static_cast<unsigned>(sample.metres / 100) >
                       static_cast<unsigned>(peak.metres / 100)) {
                sprintf_s(line,"FLIGHT  measured %.1f m from launcher.",sample.metres);
                logLine(log,line);
            }
            idle = 0;
            peak = sample;
        } else if (idle < 20 && ++idle == 20 && peak.metres > 25) {
            report(log);
        }
    }
};

struct Tracker {
    uintptr_t watched{};
    bool cargo{};
    ULONGLONG startedAt{}, checkedAt{};
    int last=-2,confirmed=-2;
    unsigned checkpoint{};
    void poll(HANDLE log,pod::Byte* image,const pod::Resources& r,bool logCargo,bool requireFlight,Flight& flight) {
        const auto now=GetTickCount64();
        bool cargoOnly{};
        if (const auto entity=pod::takeFlight(cargoOnly)) {
            *this={};
            watched=entity;
            cargo=cargoOnly && logCargo;
            startedAt=now;
            flight.update(log,{});
            flight={};
            pod::Profile aim{};
            if (pod::recentPreview(aim,cargoOnly)) {
                char detail[160];
                sprintf_s(detail,"TARGET  Last HUD %.1f m, %.2f deg, %s.",aim.metres,aim.angle,
                          aim.limited?"cargo boundary":aim.estimate?"level estimate":"game arc");
                logLine(log,detail);
            }
        }
        if ((!watched && requireFlight) || (watched && now-startedAt>120000)) { Sleep(300); return; }
        const auto sample=pod::observe(image,r,watched);
        flight.update(log,sample);
        if (cargo && now-checkedAt>=450) {
            checkedAt=now;
            const int count=pod::cargoCount(image,r,watched);
            const unsigned elapsed=static_cast<unsigned>((now-startedAt)/1000);
            const unsigned stage=elapsed>=60?4u:elapsed>=30?3u:elapsed>=15?2u:elapsed>=5?1u:0u;
            if (count==last && (confirmed!=count || stage!=checkpoint)) {
                char line[140];
                if (count<0) sprintf_s(line,"PACKAGES  +%u s, linked cargo count unavailable.",elapsed);
                else sprintf_s(line,"PACKAGES  +%u s, %d package(s) in the linked cargo pod.",elapsed,count);
                logLine(log,line);
                confirmed=count;
                checkpoint=stage;
            }
            last=count;
        }
        Sleep(sample.launcher?100:300);
    }
};

void run() {
    wchar_t path[32768];
    constexpr auto capacity = static_cast<DWORD>(std::size(path));
    DWORD n = GetModuleFileNameW(nullptr, path, capacity);
    if (!n || n >= capacity) return;
    const auto exe = std::wcsrchr(path, L'\\');
    if (!exe || _wcsicmp(exe + 1, L"DS2.exe") != 0) return;
    n = GetModuleFileNameW(module, path, capacity);
    if (!n || n >= capacity) return;
    auto slash = std::wcsrchr(path, L'\\');
    if (!slash) return;
    auto name = slash + 1;
    const size_t remaining = std::size(path) - (name - path);
    if (remaining < std::size(L"ds2_catapult_pod_range.ini")) return;
    wcscpy_s(name, remaining, L"ds2_catapult_pod_range.ini");
    pod::Settings settings{};
    unsigned errorLine=0;
    const bool configured = loadSettings(path,settings,errorLine);
    auto image = reinterpret_cast<pod::Byte*>(GetModuleHandleW(nullptr));
    wcscpy_s(name, remaining, L"ds2_catapult_pod_range.log");
    HANDLE log = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (!configured && errorLine) {
        char error[128];
        sprintf_s(error,"INI  Invalid, duplicate or unknown entry at line %u.",errorLine);
        logLine(log,error);
    }
    const float cargoDrag=settings.launchProfile(false).linearDamping();
    pod::Session state{};
    Flight flight{};
    Tracker tracker{};
    pod::Status last = pod::Status::ready;
    pod::Status lastPreview = pod::Status::ready;
    pod::Status lastDamping = pod::Status::ready;
    bool steeringChecked = false;
    bool tracking = false;
    for (;;) {
        const auto status = configured ? pod::sync(image,settings,state) : pod::Status::invalid;
        if (status != last) {
            char detail[128];
            logLine(log,message(status,settings,detail));
            last = status;
        }
        if (status == pod::Status::waiting) {
            lastDamping = lastPreview = pod::Status::ready;
            flight.update(log,{});
            tracker={};
            Sleep(500);
            continue;
        }
        if (status != pod::Status::active) {
            if (state.gatesInstalled)
                logLine(log,"STOP  Previous flight limits remain loaded. Restart DS2 without the mod.");
            break;
        }
        if (!steeringChecked) {
            const auto steering = pod::installSteering(image,settings);
            steeringChecked = true;
            if (steering == pod::Status::active) {
                tracking=settings.smoothSteering || settings.cargoGuard || settings.logCargo;
                logLine(log,settings.smoothSteering ?
                        "STEERING  Direct flight and glide control enabled for Sam and cargo." :
                        "STEERING  Native controls selected.");
                if (settings.smoothSteering) {
                    char line[100];
                    sprintf_s(line,"TURN RATE  %.2f deg/s, %.0f ms, dead zone %.2f.",settings.turnDegrees,
                              settings.turnResponseMs,settings.deadZone);
                    logLine(log,line);
                    sprintf_s(line,"CHUTE  Target %u m/s, acceleration %.1f m/s^2, %.0f ms.",
                              settings.glideSpeed,settings.acceleration,settings.glideResponseMs);
                    logLine(log,line);
                }
                if (settings.cargoGuard) {
                    char line[160];
                    sprintf_s(line,"CARGO  Outward brake near %u m horizontal, %u m spatial maximum from Sam.",
                              settings.guardRadius(),settings.cargoLimit);
                    logLine(log,line);
                } else logLine(log,"CARGO  Cargo brake disabled.");
                if (settings.splitLaunch()) {
                    char detail[160];
                    sprintf_s(detail,"PROFILES  Sam %u m (drag %.4f), cargo 600 m (drag %.4f). Switch during aim.",
                              settings.metres,settings.linearDamping(),cargoDrag);
                    logLine(log,detail);
                }
                if (settings.metres>740 && (!settings.cargoGuard || settings.cargoLimit>740))
                    logLine(log,"CAUTION  Experimental cargo range. Native cargo loss rules remain active.");
                if (settings.showPreview) pod::startPreview(module,settings);
            } else if (steering == pod::Status::inactive)
                logLine(log,"STEERING  Native controls selected.");
            else if (steering == pod::Status::critical)
                logLine(log,"ERROR  Steering patch could not be verified. Restart without mod.");
            else
                logLine(log,"STEERING  Action check failed. Direct control, cargo boundary and HUD unavailable.");
        }
        if (lastDamping != state.damping) {
            lastDamping = state.damping;
            if (state.damping == pod::Status::active) {
                char detail[128];
                if (settings.splitLaunch())
                    sprintf_s(detail,"DAMPING  Verified active profile on the dynamic pod body (native 0.300).");
                else sprintf_s(detail,"DAMPING  Verified pod LinearDamping=%.4f (native 0.300).",cargoDrag);
                logLine(log,detail);
            } else if (state.damping == pod::Status::waiting)
                logLine(log,"DAMPING  Waiting for the verified dynamic pod body.");
            else if (state.damping == pod::Status::critical)
                logLine(log,"ERROR  Could not restore pod damping. Restart without mod.");
            else
                logLine(log,"DAMPING  Could not verify reduced damping. Check for resource conflicts.");
        }
        if (lastPreview != state.preview) {
            lastPreview = state.preview;
            if (state.preview == pod::Status::active) {
                char line[140];
                sprintf_s(line,"PREVIEW  RGB %06X, width %.2f, brightness %.2f, target %.1f.",
                          settings.arcRGB,settings.arcWidth,settings.brightness,settings.targetSize);
                logLine(log,line);
            }
            else if (state.preview == pod::Status::inactive)
                logLine(log,"PREVIEW  Native visuals selected.");
            else if (state.preview == pod::Status::waiting)
                logLine(log,"PREVIEW  Waiting for the catapult aim arc.");
            else if (state.preview == pod::Status::critical)
                logLine(log,"ERROR  Could not restore preview settings. Restart without mod.");
            else
                logLine(log,"PREVIEW  Could not apply highlight. Check for resource conflicts.");
        }
        if ((state.preview == pod::Status::waiting && state.lastArc) ||
            (state.damping == pod::Status::waiting && state.lastBody)) {
            Sleep(100);
            continue;
        }
        for (unsigned j = 0; j < 10; ++j) {
            reportEvents(log);
            tracker.poll(log,image,state.previous,settings.logCargo,tracking,flight);
        }
    }
    if (log != INVALID_HANDLE_VALUE) CloseHandle(log);
}

DWORD WINAPI worker(void* reference) {
    run();
    FreeLibraryAndExitThread(static_cast<HMODULE>(reference), 0);
}
} // namespace

// Some loaders call InitializeASI as well as the process attach entry point.
extern "C" __declspec(dllexport) void InitializeASI() {
    if (InterlockedCompareExchange(&started, 1, 0) != 0) return;
    HMODULE reference{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(&module), &reference)) {
        InterlockedExchange(&started, 0);
        return;
    }
    HANDLE thread = CreateThread(nullptr, 0, worker, reference, 0, nullptr);
    if (thread) CloseHandle(thread);
    else {
        FreeLibrary(reference);
        InterlockedExchange(&started, 0);
    }
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        module = self;
        InitializeASI();
    }
    return TRUE;
}
