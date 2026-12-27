// Steam 1.10.89.0, per-item damage routine. See TEST_PLAN.md for the call paths.
namespace truck_cargo {
constexpr UINT32 entry = 0x12333F0;
constexpr UINT32 site = 0x1233560;
constexpr UINT32 resume = 0x1233653;
constexpr UINT32 earlyExit = 0x1235D89;
constexpr UINT32 end = 0x1235DA7;

// Replace the first flag check with an equivalent shorter test and a truck exit.
// The game already set r13b from item->slot->carrier->type, or 0 for no slot.
// This is the carrier enum, not the slot enum (e.g. slot 6 is a waist slot).
// Both short branches reuse existing conditional jumps with ZF still intact.
// EAX is overwritten on both continuing paths. Byte 16 is unchanged.
constexpr BYTE original[16] = {
    0xD1,0xE8,0xBA,0x01,0x00,0x00,0x00,0x84,0xC2,0x0F,0x85,0xE4,0x00,0x00,0x00,0xC1
};
constexpr BYTE protectedCargo[16] = {
    0x41,0x80,0xFD,0x06,      // cmp r13b, Truck
    0x74,0x21,                // je  0x1233587 -> je earlyExit
    0xBA,0x01,0x00,0x00,0x00, // mov edx, 1
    0xA8,0x02,                // test al, 2
    0x75,0x05,                // jne 0x1233574 -> jne resume
    0xC1                      // original shr ecx, 20 starts here
};
static_assert(site % 16 == 0);

enum class Result { Off, Active, Mismatch, Denied, Conflict, PageError };

static const char* describe(Result r) {
    switch (r) {
    case Result::Off: return "Truck Cargo Protection: OFF";
    case Result::Active: return "Truck Cargo Protection: ACTIVE";
    case Result::Mismatch: return "Truck Cargo Protection: SKIPPED (build or damage code mismatch).";
    case Result::Denied: return "Truck Cargo Protection: SKIPPED (page access denied).";
    case Result::Conflict: return "Truck Cargo Protection: SKIPPED (code changed during startup).";
    default: return "Truck Cargo Protection: ERROR restoring code page or flushing cache. Restart DS2.";
    }
}

static bool matches_build(const BYTE* base) {
    if (!readable_range(base, 0x1000) || *(const WORD*)base != 0x5A4D ||
        *(const UINT32*)(base + 0x3C) != 0x1C0) return false;
    const BYTE* pe = base + 0x1C0;
    if (*(const UINT32*)pe != 0x4550 || *(const WORD*)(pe + 4) != 0x8664 ||
        *(const UINT32*)(pe + 8) != 0x6A3DAE46 || *(const WORD*)(pe + 24) != 0x20B ||
        *(const UINT32*)(pe + 80) != 0xB292000) return false;
    if (!readable_range(base + entry, end - entry)) return false;

    // FNV-1a over the carrier read, original tests, branch destinations and
    // exit sequence. No relocated pointers in these ranges on this build.
    UINT64 check = 14695981039346656037ULL;
    for (UINT32 i = entry; i < resume + 0x1D; ++i)
        check = (check ^ base[i]) * 1099511628211ULL;
    for (UINT32 i = earlyExit; i < end; ++i)
        check = (check ^ base[i]) * 1099511628211ULL;
    return check == 0x220A7B32F8631061ULL;
}

static Result install(BYTE* base, bool enabled) {
    if (!enabled) return Result::Off;
    if (((UINT64)base & 15) || !matches_build(base)) return Result::Mismatch;
    BYTE* code = base + site;
    MEMORY_BASIC_INFORMATION_X64 mbi = {};
    if (!VirtualQuery(code, &mbi, sizeof(mbi)) || mbi.AllocationBase != base ||
        mbi.Protect != PAGE_EXECUTE_READ) return Result::Denied;

    alignas(16) INT64 expected[2], replacement[2];
    memcpy(expected, original, sizeof(expected));
    memcpy(replacement, protectedCargo, sizeof(replacement));
    DWORD prior = 0, ignored = 0;
    if (!VirtualProtect(code, sizeof(original), PAGE_EXECUTE_READWRITE, &prior))
        return Result::Denied;
    // One aligned compare/exchange at startup. Never overwrite a competing edit.
    const bool changed = _InterlockedCompareExchange128(
        (volatile INT64*)code, replacement[1], replacement[0], expected) != 0;
    const BOOL restored = VirtualProtect(code, sizeof(original), prior, &ignored);
    const bool flushed = !changed || FlushInstructionCache(GetCurrentProcess(), code, sizeof(original));
    if (!restored || !flushed) return Result::PageError;
    return changed ? Result::Active : Result::Conflict;
}
} // namespace truck_cargo
