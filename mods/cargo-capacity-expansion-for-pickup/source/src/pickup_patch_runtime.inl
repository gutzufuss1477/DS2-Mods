// Position-independent x64 emitters; no calls or allocations in live hooks.
struct CodeWriter {
    BYTE* data; SIZE_T used; SIZE_T capacity; BOOL ok;
    CodeWriter(BYTE* p, SIZE_T size) : data(p), used(0), capacity(size), ok(1) {}
    template<typename... T> void bytes(T... values) {
        const BYTE block[] = { (BYTE)values... };
        for (SIZE_T i = 0; i < sizeof(block); ++i) {
            if (used >= capacity) { ok = 0; return; }
            data[used++] = block[i];
        }
    }
    void u32(DWORD v) { bytes(v, v >> 8, v >> 16, v >> 24); }
    SIZE_T branch(BYTE condition) {
        bytes(0x0F, condition); SIZE_T offset = used; u32(0); return offset;
    }
    void bind(SIZE_T offset) {
        if (offset + 4 > used) { ok = 0; return; }
        DWORD delta = (DWORD)(used - offset - 4);
        for (int i = 0; i < 4; ++i) data[offset+i] = (BYTE)(delta >> (8*i));
    }
    void jump(BYTE* destination) {
        long long delta = (long long)(QWORD)destination - (long long)(QWORD)(data+used+5);
        if (delta < -2147483648LL || delta > 2147483647LL) { ok = 0; return; }
        bytes(0xE9); u32((DWORD)delta);
    }
};
struct PatchSite {
    QWORD rva; SIZE_T size; BYTE original[16]; BYTE replacement[16];
};
struct PatchPlan {
    PatchSite sites[11]; int count; BYTE* cave; BOOL ok;
    PatchPlan() : count(0), cave(0), ok(1) {}
    template<SIZE_T N> void add(QWORD rva, const BYTE (&expected)[N]) {
        static_assert(N <= 16, "Patch length");
        if (count >= 11) { ok = 0; return; }
        PatchSite& s = sites[count++]; s.rva = rva; s.size = N;
        for (SIZE_T i = 0; i < N; ++i) s.original[i] = s.replacement[i] = expected[i];
    }
};
static BYTE* allocate_near(BYTE* base) {
    const QWORD begin = ((QWORD)base + 0x0C000000ull + 0xFFFFull) & ~0xFFFFull;
    for (QWORD step = 0; step < 4096; ++step) {
        BYTE* p = (BYTE*)VirtualAlloc((LPVOID)(begin+step*0x10000ull),4096,0x3000u,0x04u);
        if (p) return p;
    }
    return 0;
}
static BOOL validate_plan(const PatchPlan& plan, BYTE* base, SIZE_T image_size) {
    if (!plan.ok) return 0;
    for (int i = 0; i < plan.count; ++i) {
        const PatchSite& s = plan.sites[i];
        if (s.rva > image_size || s.size > image_size-s.rva ||
            !bytes_equal(base+s.rva,s.original,s.size)) return 0;
    }
    return 1;
}
static BOOL attach_jump(PatchSite& s, BYTE* base, BYTE* destination) {
    long long delta = (long long)(QWORD)destination - (long long)(QWORD)(base+s.rva+5);
    if (s.size < 5 || delta < -2147483648LL || delta > 2147483647LL) return 0;
    s.replacement[0] = 0xE9;
    for (int i = 0; i < 4; ++i) s.replacement[i+1] = (BYTE)((DWORD)delta >> (8*i));
    for (SIZE_T i = 5; i < s.size; ++i) s.replacement[i] = 0x90;
    return 1;
}
// Roll back even the failed site: its bytes may have been copied before failure.
// The caller retains executable caves if any rollback write fails.
static BOOL apply_plan(PatchPlan& plan, BYTE* base, BOOL* rollback_ok) {
    *rollback_ok = 1;
    for (int i = 0; i < plan.count; ++i) {
        PatchSite& s = plan.sites[i];
        if (!patch_bytes(base+s.rva,s.replacement,s.size)) {
            for (int j = i; j >= 0; --j) {
                PatchSite& old = plan.sites[j];
                if (!patch_bytes(base+old.rva,old.original,old.size)) *rollback_ok = 0;
            }
            return 0;
        }
    }
    return 1;
}
static int capacity_units(int v) {
    if (v < 160) v = 160;
    if (v > 480) v = 480;
    return v/16*16;
}
static int cargo_items(int v, int capacity) {
    if (v == 0) return capacity;
    if (v < 160) return 160;
    if (v > 480) return 480;
    return v;
}
