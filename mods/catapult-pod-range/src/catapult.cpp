#include "range.h"
#include <bit>
#include <cmath>
#include <cstring>
#include <numbers>

namespace pod {
namespace {
constexpr DWORD rootSlot = 0x623EAD8;
constexpr Byte managerLoad[] = {
    0x48,0x8b,0x05,0x7c,0xe8,0x1a,0x05,0x4c,0x89,0xbc,0x24,0x50,0x47,0x02,0,0x48,0x8b,0x48,0x28
};
constexpr Byte velocity[] = {
    0xc5,0xfa,0x59,0x8b,0x7c,0x07,0,0,0xc5,0x72,0x58,0x83,0x68,0x07,0,0,
    0x7f,0x0a,0xc5,0xfa,0x10,0x83,0x6c,0x07,0,0,0xeb,0x08,0xc5,0xfa,0x10,0x83,0x70,0x07,0,0,
    0xc5,0x3a,0x5d,0xc8,0xc5,0x7a,0x11,0x8f,0xa0,0x01,0,0
};
constexpr Byte distanceDefaults[] = {
    0xc7,0x83,0x74,0x07,0,0,0,0,0xaf,0x43,0xc7,0x83,0x78,0x07,0,0,0,0,0xaf,0x43
};
constexpr Byte loadIn[] = {0x48,0x8b,0x40,0x30,0xc5,0xfa,0x10,0xb0,0xd4,4,0,0};
constexpr Byte loadOut[] = {0xc5,0xfa,0x10,0xb8,0xd8,4,0,0};

template<typename T> T get(const Byte* p, size_t offset) {
    return *reinterpret_cast<const volatile T*>(p + offset);
}
Byte* ptr(const Byte* p, size_t offset) { return get<Byte*>(p, offset); }
bool valid(const Byte* p) {
    const auto a = reinterpret_cast<uintptr_t>(p);
    return a >= 0x10000 && a < 0x00007FFFFFFF0000ull && !(a & 7);
}
bool typed(const Byte* image, const Byte* p, DWORD table, DWORD first, DWORD second) {
    return valid(p) && ptr(p,0) == image+table &&
           ptr(image,table) == image+first && ptr(image,table+8) == image+second;
}

// Only the two verified slots in DSConstructionManagerConfig are eligible.
// Resources can be absent at startup and replaced across world transitions.
Resources resolve(Byte* image) {
    Resources r{};
    r.root = ptr(image, rootSlot);
    if (!typed(image,r.root,0x3286cc8,0x12426c0,0x12596b0)) return {};
    r.manager = ptr(r.root,0x28);
    if (!typed(image,r.manager,0x3280940,0x12426b0,0x1274280)) return {};
    auto launcher = ptr(r.manager,0x48);
    auto shell = ptr(r.manager,0x90);
    if (!typed(image,launcher,0x32827c8,0x1242690,0x291c50) ||
        !typed(image,shell,0x32827c8,0x1242690,0x291c50)) return {};
    r.launcher = ptr(launcher,0x30);
    r.shell = ptr(shell,0x30);
    if (!typed(image,r.launcher,0x3293488,0x1311e70,0x1311ff0) ||
        !typed(image,r.shell,0x32928b0,0x1312110,0x1312200) ||
        get<DWORD>(r.launcher,0x2c) != 3 || get<DWORD>(r.shell,0x2c) != 1 ||
        get<float>(r.launcher,0x768) != 30.0f ||
        get<float>(r.launcher,0x79c) != 42.0f) return {};
    return r;
}

Byte* podComponents(Byte* image, const Resources& r) {
    auto resource = ptr(r.launcher,0x760);
    if (!typed(image,resource,0x33b01d0,0x1f9a3e0,0x1fa3e00) ||
        get<DWORD>(resource,0x48) != 9) return nullptr;
    auto components = ptr(resource,0x50);
    return valid(components) ? components : nullptr;
}

// Match the first physics reference in the model, as DS2 does at 0x6D5700.
// A second, keyframed part is present on the same pod. Never edit that part.
Byte* flightBody(Byte* image, const Resources& r) {
    constexpr Byte dynamicPart[] = {
        0x83,0xa9,0x86,0x83,0xab,0xfa,0x42,0x5f,0xa6,0xe4,0x03,0x1b,0xb5,0x22,0x39,0x75
    };
    constexpr Byte collision[] = {
        0x87,0x2f,0x0f,0x5e,0xb5,0x4d,0x4a,0xb2,0xab,0x75,0xc6,0x2f,0xc3,0xd7,0x74,0xc8
    };
    auto components = podComponents(image,r);
    if (!components) return nullptr;
    auto mover = ptr(components,8);
    if (!typed(image,mover,0x33c5228,0x1fcd080,0x1fa2cd0) ||
        get<Byte>(mover,0xe0) != 0 || ptr(image,0x33c5268) != image+0xa37b00) return nullptr;
    auto model = ptr(components,0);
    if (!valid(model)) return nullptr;
    auto art = ptr(model,0x60);
    if (!valid(art) || art != ptr(components,16)) return nullptr;
    auto main = ptr(art,0x20);
    if (!valid(main)) return nullptr;
    // ModelPartResources is normally empty. Use expanded parts only after
    // checking the direct list, including when DS2 has populated it at load.
    for (unsigned list=0; list<2; ++list) {
        const Byte* table = list == 0 ? model+0x28 : main+0x38;
        const auto n = get<DWORD>(table,0);
        if (!n) continue;
        auto parts = ptr(table,8);
        if (!valid(parts) || n > 64) return nullptr;
        for (DWORD j=0; j<n; ++j) {
            auto part = ptr(parts,j*sizeof(Byte*));
            if (!valid(part)) return nullptr;
            auto body = ptr(part,0x40);
            if (!body) continue;
            if (!valid(body) || get<Byte>(part,0x48) != 1 ||
                std::memcmp(part+0x10,dynamicPart,sizeof(dynamicPart)) ||
                std::memcmp(body+0x10,collision,sizeof(collision)) ||
                get<float>(body,0x64) != 30.0f || get<float>(body,0x78) != 2.0f ||
                get<float>(body,0x88) != 1.0f || get<float>(body,0xa4) != 150.0f)
                return nullptr;
            return body;
        }
    }
    return nullptr;
}

// Other weapons have the same arc type and sometimes identical defaults.
Byte* aimArc(Byte* image, const Resources& r) {
    constexpr Byte uuid[] = {
        0xcf,0x27,0x67,0xc0,0x72,0x0e,0x11,0xed,0xaa,0x08,0xb4,0x96,0x91,0x17,0xa4,0x78
    };
    auto components = podComponents(image,r);
    if (!components) return nullptr;
    auto arc = ptr(components,4*sizeof(Byte*));
    if (!typed(image,arc,0x33934b8,0x1d9fe20,0x1da2820) ||
        std::memcmp(arc+0x10,uuid,sizeof(uuid)) ||
        get<float>(arc,0x48) != 5001.0f || get<float>(arc,0x58) != 0.6f) return nullptr;
    return arc;
}

struct Field {
    Byte* object;
    DWORD offset;
    LONG native, desired;
    bool changed = false;
    Field(Byte* p, DWORD off, float from, float to) : object(p), offset(off),
        native(std::bit_cast<LONG>(from)), desired(std::bit_cast<LONG>(to)) {}
    // Packed RGBA values can be NaNs when interpreted as floats.
    static Field color(Byte* p, DWORD off, DWORD from, DWORD to) {
        Field field(p,off,0,0);
        field.native = std::bit_cast<LONG>(from);
        field.desired = std::bit_cast<LONG>(to);
        return field;
    }
    bool writable() const {
        MEMORY_BASIC_INFORMATION m{};
        return VirtualQuery(object+offset,&m,sizeof(m)) && m.State == MEM_COMMIT &&
               m.Protect == PAGE_READWRITE;
    }
    LONG current() const { return get<LONG>(object,offset); }
    bool exchange(LONG expected, LONG value) const {
        auto address = reinterpret_cast<volatile LONG*>(object+offset);
        return InterlockedCompareExchange(address,value,expected) == expected;
    }
};

// Do not catch faults from an unrelated function. Only stale resource reads
// and conditional writes can fail here during a level change.
int resourceFault(DWORD code) {
    return code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_IN_PAGE_ERROR ?
        EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}

struct Child {
    Byte* object{};
    Byte* (*lookup)(Byte*,const Resources&){};
};
bool sameObjects(Byte* image, const Resources& r, Child child) {
    return resolve(image) == r && (!child.lookup || child.lookup(image,r) == child.object);
}

template<size_t count>
Status apply(Byte* image, const Resources& r, Field (&fields)[count], Child child = {}) {
    __try {
        bool pending = false;
        for (auto& field : fields) {
            const auto value = field.current();
            if (value == field.desired) continue;
            if (value != field.native) return Status::conflict;
            if (!field.writable()) return Status::protection;
            pending = true;
        }
        if (pending) {
            for (auto& field : fields) {
                if (field.current() == field.desired) continue;
                if (!sameObjects(image,r,child) || !field.exchange(field.native,field.desired))
                    return Status::rolledBack;
                field.changed = true;
            }
        }
        if (!sameObjects(image,r,child)) return Status::rolledBack;
        for (auto& field : fields) {
            if (field.current() != field.desired) return Status::rolledBack;
        }
    } __except(resourceFault(GetExceptionCode())) { return Status::rolledBack; }
    return Status::active;
}

template<size_t count>
bool undo(Byte* image, const Resources& r, Field (&fields)[count], Child child = {}) {
    __try {
        bool ok = true;
        for (size_t j = count; j > 0; --j) {
            auto& field = fields[j-1];
            if (!field.changed) continue;
            if (!sameObjects(image,r,child)) return false;
            if (!field.exchange(field.desired,field.native)) ok = false;
        }
        return ok;
    } __except(resourceFault(GetExceptionCode())) { return false; }
}

Status tuneDamping(Byte* image, const Resources& r, Session& state,float drag) {
    constexpr Byte solver[] = {
        0xc4,0xc1,0x7a,0x10,0x58,0x74,0xc5,0xf8,0x59,0xd1,
        0xc4,0xc2,0x79,0x18,0x88,0x88,0,0,0
    };
    Byte* body = nullptr;
    __try {
        if (std::memcmp(image+0x6d1a06,solver,sizeof(solver))) return Status::conflict;
        body = flightBody(image,r);
    } __except(resourceFault(GetExceptionCode())) { body = nullptr; }
    if (!body || body != state.lastBody) {
        state.lastBody = body;
        return Status::waiting;
    }
    Field fields[] = {{body,0x74,0.30f,drag}};
    const Child child{body,flightBody};
    auto status = apply(image,r,fields,child);
    if (status != Status::active && !undo(image,r,fields,child)) return Status::critical;
    return status;
}

Status highlight(Byte* image, const Resources& r, const Settings& cfg, Session& state) {
    Byte* arc = nullptr;
    __try { arc = aimArc(image,r); }
    __except(resourceFault(GetExceptionCode())) { arc = nullptr; }
    if (!arc || arc != state.lastArc) {
        state.lastArc = arc;
        return Status::waiting;
    }
    // RGBA bytes FF E8 18 FF. Leave the game's trajectory solver, depth,
    // near fade and white impact marker texture intact.
    const DWORD color=0xff000000u | ((cfg.arcRGB&255u)<<16) | (cfg.arcRGB&0xff00u) | (cfg.arcRGB>>16);
    Field fields[] = {
        {arc,0x4c,0.1f,cfg.arcWidth}, Field::color(arc,0x54,0xff999999,color),
        {arc,0x5c,300,static_cast<float>(cfg.metres)*2}, {arc,0x88,1,cfg.targetSize*0.15f},
        {arc,0xa0,6,cfg.targetSize}, {arc,0xbc,1,cfg.brightness}
    };
    const Child child{arc,aimArc};
    auto status = apply(image,r,fields,child);
    if (status != Status::active && !undo(image,r,fields,child)) return Status::critical;
    return status;
}
// The two modes share the same launcher and dynamic pod resources. Only
// switch on a verified aiming action. Never switch during a flight or
// change the shared baggage rules. Start with the shorter profile.
SRWLOCK profileLock=SRWLOCK_INIT;
struct LaunchState {
    bool sam{};
    Resources verified{};
    Byte* body{};
} profile;

float chargeSlope(float maximum) {
    return 12.0f * (maximum - 30.0f) / (110.0f - 30.0f);
}

Status syncLocked(Byte* image,Settings settings,Session& state,const Settings& power) {
    if (!state.gatesInstalled) {
        auto checked = preflight(image,settings);
        if (checked != Status::ready) return checked;
    }
    Resources r{};
    __try {
        if (!state.gatesInstalled &&
            (std::memcmp(image+0x1090255,managerLoad,sizeof(managerLoad)) ||
             std::memcmp(image+0x109408d,velocity,sizeof(velocity)) ||
             std::memcmp(image+0x1311ed7,distanceDefaults,sizeof(distanceDefaults)) ||
             std::memcmp(image+0x1268031,loadIn,sizeof(loadIn)) ||
             std::memcmp(image+0x126806c,loadOut,sizeof(loadOut)))) return Status::conflict;
        r = resolve(image);
    } __except(resourceFault(GetExceptionCode())) {
        state.previous = {};
        state.lastArc = state.lastBody = nullptr;
        state.preview = state.damping = Status::waiting;
        return Status::waiting;
    }
    if (!r.root || state.previous != r) {
        state.previous = r;
        state.lastArc = state.lastBody = nullptr;
        state.preview = state.damping = Status::waiting;
        return Status::waiting;
    }
    const float range = static_cast<float>(settings.metres);
    const float maximum = power.launchSpeed();
    const float slope = chargeSlope(maximum);
    const float load = static_cast<float>(settings.loadRadius());
    Field fields[] = {
        {r.shell,0x4d8,260,load+16}, {r.shell,0x4d4,256,load},
        {r.launcher,0x4d8,376,load+16}, {r.launcher,0x4d4,360,load},
        {r.launcher,0x774,350,range}, {r.launcher,0x778,350,range},
        {r.launcher,0x76c,110,maximum}, {r.launcher,0x770,110,maximum},
        {r.launcher,0x77c,12,slope}
    };
    auto result = apply(image,r,fields);
    if (result == Status::active && !state.gatesInstalled) {
        result = install(image,settings);
        state.gatesInstalled = result == Status::active;
    }
    if (result != Status::active && !undo(image,r,fields)) return Status::critical;
    if (result == Status::active && state.damping != Status::critical)
        state.damping = tuneDamping(image,r,state,power.linearDamping());
    if (result == Status::active && state.preview != Status::critical) {
        state.preview = settings.highVisibility ? highlight(image,r,settings,state) : Status::inactive;
    }
    return result;
}
} // namespace

Status sync(Byte* image,Settings settings,Session& state) {
    AcquireSRWLockExclusive(&profileLock);
    const auto power=settings.launchProfile(profile.sam);
    const auto status=syncLocked(image,settings,state,power);
    const bool ready=status==Status::active && state.damping==Status::active;
    profile.verified=ready && settings.splitLaunch()?state.previous:Resources{};
    profile.body=profile.verified.root?state.lastBody:nullptr;
    setDamping(ready?power.linearDamping():0.30f);
    ReleaseSRWLockExclusive(&profileLock);
    return status;
}

Status selectLaunch(Byte* image,const Settings& config,bool sam) {
    if (!config.splitLaunch()) return Status::inactive;
    if (!TryAcquireSRWLockExclusive(&profileLock)) return Status::waiting;
    __try {
        if (!profile.body) return Status::waiting;
        if (profile.sam==sam) return Status::active;
        const auto& r=profile.verified;
        const auto before=config.launchProfile(profile.sam);
        const auto after=config.launchProfile(sam);
        const auto speed=before.launchSpeed(),target=after.launchSpeed();
        const float drag=after.linearDamping();
        Field fields[]={
            {r.launcher,0x76c,speed,target}, {r.launcher,0x770,speed,target},
            {r.launcher,0x77c,chargeSlope(speed),chargeSlope(target)},
            {profile.body,0x74,before.linearDamping(),drag}
        };
        const Child child{profile.body,flightBody};
        // Require the previous complete profile, not a partially matching
        // configuration from another mod or a replaced physics resource.
        __try {
            if (!sameObjects(image,r,child)) return Status::waiting;
            for (const auto& field:fields)
                if (field.current()!=field.native) return Status::conflict;
        } __except(resourceFault(GetExceptionCode())) { return Status::waiting; }
        const auto status=apply(image,r,fields,child);
        if (status!=Status::active)
            return undo(image,r,fields,child)?status:Status::critical;
        profile.sam=sam;
        setDamping(drag);
        return Status::active;
    } __finally { ReleaseSRWLockExclusive(&profileLock); }
}

// Independent check of displacement from the fixed launcher. No game
// coordinates, handles or identifiers are written to the log.
Sample observe(Byte* image, const Resources& r,uintptr_t watched) {
    __try {
        if (!r.root || resolve(image) != r) return {};
        Byte* entries = ptr(r.root,0xf0);
        const DWORD capacity = get<DWORD>(r.root,0xfc);
        if (!valid(entries) || capacity > 32768) return {};
        for (DWORD j = 0; j < capacity; ++j) {
            auto entry = entries + j*24;
            if (!get<DWORD>(entry,0x10)) continue;
            auto launcher = ptr(entry,0);
            if (!valid(launcher) || ptr(launcher,0) != image+0x3283e08 ||
                get<WORD>(launcher,0x28) != 0x0e05 ||
                get<DWORD>(launcher,0x70) != get<DWORD>(entry,8)) continue;
            auto reference = ptr(launcher,0x448);
            if (!valid(reference)) continue;
            auto entity = reference-0x20;
            if (watched && reinterpret_cast<uintptr_t>(entity)!=watched) continue;
            if (!typed(image,entity,0x33c8728,0x1f9a3f0,0x1fea8f0)) continue;
            double dx = get<double>(entity,0xe8) - get<double>(launcher,0xf0);
            double dy = get<double>(entity,0xf0) - get<double>(launcher,0xf8);
            const double distance = std::sqrt(dx*dx + dy*dy);
            if (!(distance >= 0 && distance < 3000)) continue;
            Sample sample{reinterpret_cast<uintptr_t>(launcher),reinterpret_cast<uintptr_t>(entity),distance};
            Point delta{};
            if (playerOffset(image,entity,delta)) {
                sample.samDistance=std::hypot(delta.x,delta.y,delta.z);
                sample.relativeHeight=delta.z;
            }
            // 0x131482B hands off the vector. 0x1FF19BE stores it on the
            // throwable. Some paths clear it, so never infer a missing speed.
            if (distance <= 80) {
                const double vx = get<float>(entity,0x500);
                const double vy = get<float>(entity,0x504);
                const double vz = get<float>(entity,0x508);
                const double xy = std::sqrt(vx*vx + vy*vy);
                const double speed = std::sqrt(xy*xy + vz*vz);
                if (speed >= 1 && speed <= 200 && xy > 0) {
                    sample.launchSpeed = speed;
                    sample.elevation = std::atan2(vz,xy)*180.0/std::numbers::pi;
                }
            }
            if (ptr(launcher,0x448) != reference || ptr(entry,0) != launcher ||
                ptr(r.root,0xf0) != entries) continue;
            return sample;
        }
    } __except(resourceFault(GetExceptionCode())) { return {}; }
    return {};
}

// Read-only snapshot of the cargo carrier selected by 0x131973A.
// Follow 0x1198B41 and 0x1194332. Unknown/nested or changing layouts
// yield -1, never an inferred empty pod. No global baggage settings change.
int cargoCount(Byte* image,const Resources& r,uintptr_t watched) {
    if (!watched || !r.root) return -1;
    __try {
        if (resolve(image)!=r) return -1;
        auto entries=ptr(r.root,0xf0);
        const auto n=get<DWORD>(r.root,0xfc);
        if (!valid(entries) || n>32768) return -1;
        for (unsigned j=0;j<n;++j) {
            auto entry=entries+24*j;
            if (!get<DWORD>(entry,16)) continue;
            auto shell=ptr(entry,0);
            if (!valid(shell) || ptr(shell,0)!=image+0x3287030 ||
                get<WORD>(shell,0x28)!=0x0e0e || get<DWORD>(shell,0x70)!=get<DWORD>(entry,8) ||
                get<uintptr_t>(shell,0x4e8)!=watched+0x20) continue;
            auto info=ptr(shell,0xa0);
            auto carrier=ptr(shell,0x258);
            if (!carrier) carrier=ptr(shell,0x260);
            if (!valid(info) || ptr(info,0)!=image+0x3287928 || !valid(carrier) ||
                get<uint64_t>(info,8)!=get<uint64_t>(carrier,0x18) || get<unsigned>(carrier,0x48) ||
                get<unsigned>(carrier,0x28)!=1) return -1;
            auto bay=ptr(carrier,0x30);
            if (!valid(bay) || ptr(bay,8)!=carrier) return -1;
            const auto stacks=get<unsigned>(bay,0x10);
            auto list=ptr(bay,0x18);
            if (stacks>128 || (stacks && !valid(list))) return -1;
            int total=0;
            for (unsigned k=0;k<stacks;++k) {
                auto stack=ptr(list,8*k);
                if (!valid(stack)) return -1;
                const auto size=get<unsigned>(stack,0x108);
                auto items=ptr(stack,0x110);
                if (!size || size>128 || !valid(items)) return -1;
                for (unsigned m=0;m<size;++m) {
                    auto bag=ptr(items,8*m);
                    if (!valid(bag) || ptr(bag,0)!=image+0x327da68) return -1;
                    ++total;
                }
                if (get<unsigned>(stack,0x108)!=size || ptr(stack,0x110)!=items) return -1;
            }
            if (ptr(r.root,0xf0)!=entries || ptr(entry,0)!=shell || ptr(shell,0xa0)!=info ||
                get<uintptr_t>(shell,0x4e8)!=watched+0x20 || ptr(carrier,0x30)!=bay ||
                get<unsigned>(bay,0x10)!=stacks || ptr(bay,0x18)!=list) return -1;
            return total;
        }
    } __except(resourceFault(GetExceptionCode())) { return -1; }
    return -1;
}
} // namespace pod
