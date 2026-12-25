#pragma once
#include <windows.h>
#include <cstdint>
#include <string_view>

namespace pod {
using Byte = unsigned char;
inline constexpr float podDamping = 0.18f;
inline constexpr unsigned defaultGlideSpeed = 24;
inline constexpr unsigned autoCargoRange = 600;
struct Settings {
    bool enabled = false;
    unsigned metres = 350;
    bool highVisibility = true;
    bool smoothSteering = true;
    bool cargoGuard = true;
    unsigned glideSpeed = defaultGlideSpeed;
    unsigned cargoLimit = 740;
    float launch = 0, drag = 0;
    float turnDegrees = 94.54f, turnResponseMs = 85;
    float acceleration = 100, glideResponseMs = 105, deadZone = 0.14f;
    bool showPreview = true;
    float arcWidth = 1.25f, targetSize = 20, brightness = 3;
    unsigned arcRGB = 0xffe818, hudScale = 100, hudOpacity = 96;
    unsigned hudX = 4, hudY = 12, language = 0;
    bool logMotion = true, logCargo = true;
    bool singleRange = false;
    bool splitLaunch() const { return singleRange && metres>autoCargoRange; }
    Settings launchProfile(bool sam) const;
    float launchSpeed() const;
    float linearDamping() const;
    unsigned loadRadius() const;
    unsigned guardRadius() const;
};

bool parse(std::string_view file, Settings& out, unsigned* errorLine=nullptr);

enum class Status {
    inactive, invalid, unsupported, conflict, noMemory, protection, rolledBack,
    critical, active, waiting, ready
};

// image is a loaded PE image in this process. No other process is opened.
Status install(Byte* image, Settings settings);
Status preflight(Byte* image, Settings settings);
Byte* allocateNearby(const Byte* code);

struct Resources {
    Byte *root{}, *manager{}, *launcher{}, *shell{};
    bool operator==(const Resources&) const = default;
};
struct Session {
    Resources previous{};
    bool gatesInstalled = false;
    Byte* lastArc{};
    Status preview = Status::inactive;
    Byte* lastBody{};
    Status damping = Status::waiting;
};
struct Sample {
    uintptr_t launcher{}, pod{};
    double metres{};
    double launchSpeed{}, elevation{};
    double samDistance{-1}, relativeHeight{};
};
Status sync(Byte* image, Settings settings, Session& state);
Status selectLaunch(Byte* image,const Settings& config,bool sam);
Sample observe(Byte* image, const Resources& resources,uintptr_t watched=0);
int cargoCount(Byte* image,const Resources& resources,uintptr_t watched);
uintptr_t takeFlight(bool& cargo);

struct alignas(16) Movement { float x{}, y{}, z{}, w{}; };
struct Point { double x{},y{},z{}; };
bool playerOffset(Byte* image,Byte* pod,Point& d);
struct Profile {
    float metres{},height{},angle{};
    float along[256]{},up[256]{};
    unsigned count{},limit{};
    bool estimate{},cargo{},limited{},exhausted{};
    unsigned guardRadius{},spatialLimit{},curveRGB=0xffe818;
};
bool makeProfile(Profile& view, const Point* points, unsigned count, Movement velocity,
                 float damping, unsigned limit, bool cargo);
bool readPreview(Byte* image,Byte* action,Profile& view,float damping,const Settings& config);
void publishPreview(const Profile& view);
void endPreview(bool cargo);
ULONGLONG currentPreview(Profile& view);
bool recentPreview(Profile& view,bool cargo);
bool ensurePreviewWindow(HWND panel,HWND gameWindow);
void startPreview(HMODULE module,const Settings& config);
RECT panelRect(RECT area,const Settings& config);
void drawPreview(HDC dc,int width,int height,const Profile& view,bool german);
enum FlightEvent : unsigned {
    cargoTurn=1, samTurn=2, cargoGlide=4, samGlide=8, guardActive=16,
    missingBody=32, aimReady=64, estimated=128, overlayReady=256, overlayFailed=512,
    tickFault=1024, cargoFlight=2048, samFlight=4096, steeringBlocked=8192,
    aimUnavailable=16384, guardUnavailable=32768, overlayRestored=65536,
    cargoPower=131072, samPower=262144, powerConflict=524288, arcExhausted=1048576
};
struct Steering {
    float yawRate{};
    bool braking{};
    bool update(Movement& velocity, Movement axes, Movement right, bool chute, float dt,
                const Settings& config=Settings{});
};
bool containCargo(Movement& velocity, Point relative, unsigned range, float dt,unsigned limit=740);
struct Pod {
    Byte* entity{};
    Byte* mover{};
    bool chute{};
};
struct MotionSample {
    unsigned frames{};
    bool sam{},chute{};
    float seconds{},maxGap{},speed{},maxChange{},distance{};
};
bool takeMotion(MotionSample& sample);
using ReadVelocity = Movement* (*)(Byte*,Movement*);
using SetVelocity = void (*)(Byte*,const Movement*);
void processAction(Byte* action,float dt,ReadVelocity getVelocity,SetVelocity setVelocity);
Pod activePod(Byte* image,Byte* action);
Status installSteering(Byte* image, Settings settings);
void setDamping(float value);
void noteEvent(unsigned bits);
unsigned takeSteeringEvents();
}
