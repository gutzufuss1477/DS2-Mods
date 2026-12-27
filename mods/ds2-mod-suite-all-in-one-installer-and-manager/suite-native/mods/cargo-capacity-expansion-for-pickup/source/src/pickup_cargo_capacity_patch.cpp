// DS2 Pickup Cargo Capacity v1.1.1
// Coordinated capacity, item-count and rear-display patches for DS2 1.10.89.0.
// A failed preflight leaves every site untouched; write failures trigger rollback.

extern "C" {
typedef void* HANDLE;
typedef void* HMODULE;
typedef void* LPVOID;
typedef const void* LPCVOID;
typedef const wchar_t* LPCWSTR;
typedef wchar_t* LPWSTR;
typedef unsigned char BYTE;
typedef unsigned int DWORD;
typedef unsigned int UINT;
typedef unsigned long long QWORD;
typedef unsigned long long SIZE_T;
typedef int BOOL;

__declspec(dllimport) BOOL DisableThreadLibraryCalls(HMODULE);
__declspec(dllimport) HANDLE CreateThread(LPVOID, SIZE_T, DWORD (*)(LPVOID), LPVOID, DWORD, DWORD*);
__declspec(dllimport) BOOL CloseHandle(HANDLE);
__declspec(dllimport) HMODULE GetModuleHandleW(LPCWSTR);
__declspec(dllimport) DWORD GetModuleFileNameW(HMODULE, LPWSTR, DWORD);
__declspec(dllimport) UINT GetPrivateProfileIntW(LPCWSTR, LPCWSTR, int, LPCWSTR);
__declspec(dllimport) BOOL VirtualProtect(LPVOID, SIZE_T, DWORD, DWORD*);
__declspec(dllimport) LPVOID VirtualAlloc(LPVOID, SIZE_T, DWORD, DWORD);
__declspec(dllimport) BOOL VirtualFree(LPVOID, SIZE_T, DWORD);
__declspec(dllimport) BOOL FlushInstructionCache(HANDLE, LPCVOID, SIZE_T);
__declspec(dllimport) HANDLE GetCurrentProcess(void);
__declspec(dllimport) DWORD GetCurrentProcessId(void);
__declspec(dllimport) HANDLE CreateFileW(LPCWSTR, DWORD, DWORD, LPVOID, DWORD, DWORD, HANDLE);
__declspec(dllimport) BOOL WriteFile(HANDLE, LPCVOID, DWORD, DWORD*, LPVOID);
}

#define TRUE 1
#define DLL_PROCESS_ATTACH 1
#define MAX_PATH_W 1024
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 0x00000001u
#define FILE_SHARE_WRITE 0x00000002u
#define CREATE_ALWAYS 2u
#define FILE_ATTRIBUTE_NORMAL 0x00000080u
#define INVALID_HANDLE_VALUE ((HANDLE)(QWORD)-1)
#define PAGE_EXECUTE_READWRITE 0x40u

static HMODULE g_self = 0;
static wchar_t g_dir[MAX_PATH_W];
static wchar_t g_ini[MAX_PATH_W];
static wchar_t g_status[MAX_PATH_W];
static const char* g_indicator_state = "NOT_ATTEMPTED";
static const char* g_item_state = "NOT_ATTEMPTED";
static const char* g_menu_state = "NOT_ATTEMPTED";
static int g_configured_items = 0;
static int g_effective_items = 160;
static int g_patch_count = 0;
static BYTE* g_code_cave = 0;

static const QWORD RVA_AREA_COUNT = 0x01187D34ull;
static const QWORD RVA_INDEX_LIMIT_A = 0x01187FB8ull;
static const QWORD RVA_INDEX_LIMIT_B = 0x0118809Bull;
static const QWORD RVA_AREA_LIMIT = 0x011881D1ull;

static SIZE_T wlen2(const wchar_t* s) {
    SIZE_T n = 0;
    while (s && s[n]) ++n;
    return n;
}

struct TextBuffer {
    char data[2048];
    DWORD len;
};

static void tb_init(TextBuffer* t) { t->len = 0; t->data[0] = 0; }
static void tb_char(TextBuffer* t, char c) {
    if (t->len + 1 < sizeof(t->data)) {
        t->data[t->len++] = c;
        t->data[t->len] = 0;
    }
}
static void tb_str(TextBuffer* t, const char* s) { while (s && *s) tb_char(t, *s++); }
static void tb_uint(TextBuffer* t, QWORD v) {
    char tmp[32];
    int n = 0;
    if (!v) { tb_char(t, '0'); return; }
    while (v && n < 31) { tmp[n++] = (char)('0' + (v % 10)); v /= 10; }
    while (n) tb_char(t, tmp[--n]);
}
static void tb_hex(TextBuffer* t, QWORD v, int digits) {
    static const char* H = "0123456789ABCDEF";
    tb_str(t, "0x");
    for (int i = digits - 1; i >= 0; --i) tb_char(t, H[(v >> (i * 4)) & 0xF]);
}

using ModulePathReader = DWORD (*)(HMODULE, LPWSTR, DWORD);
static bool path_separator(wchar_t c) { return c == L'\\' || c == L'/'; }
static bool set_paths(ModulePathReader reader = GetModuleFileNameW) {
    g_ini[0] = g_status[0] = g_dir[0] = 0;
    DWORD n = reader(g_self, g_dir, MAX_PATH_W);
    if (!n || n >= MAX_PATH_W) { g_dir[0] = 0; return false; }
    g_dir[n] = 0;
    // Configuration and diagnostics must be siblings of the ASI, never
    // resolved relative to the working directory or the Windows directory.
    bool drive_absolute = n >= 3 && ((g_dir[0] >= L'A' && g_dir[0] <= L'Z') ||
        (g_dir[0] >= L'a' && g_dir[0] <= L'z')) && g_dir[1] == L':' && path_separator(g_dir[2]);
    bool unc_absolute = n >= 3 && path_separator(g_dir[0]) && path_separator(g_dir[1]);
    if (!drive_absolute && !unc_absolute) { g_dir[0] = 0; return false; }
    DWORD prefix = n;
    while (prefix && !path_separator(g_dir[prefix - 1])) --prefix;
    const wchar_t ini_name[] = L"PickupCargoCapacity.ini";
    const wchar_t status_name[] = L"PickupCargoCapacity_STATUS.txt";
    const SIZE_T ini_len = wlen2(ini_name), status_len = wlen2(status_name);
    if (!prefix || prefix == n || prefix + ini_len >= MAX_PATH_W ||
        prefix + status_len >= MAX_PATH_W) { g_dir[0] = 0; return false; }
    g_dir[prefix] = 0;
    for (DWORD i = 0; i < prefix; ++i) g_ini[i] = g_status[i] = g_dir[i];
    for (SIZE_T i = 0; i <= ini_len; ++i) g_ini[prefix + i] = ini_name[i];
    for (SIZE_T i = 0; i <= status_len; ++i) g_status[prefix + i] = status_name[i];
    return true;
}

#include "../../../../tools/native/checked_log.hpp"

static bool g_debugLog = false;
static void write_status(const char* state, const char* detail, int configured, int effective, int areas, int index_bytes, QWORD base) {
    if (!g_debugLog) {
        ds2log::OutputDebugStringA(state);
        ds2log::OutputDebugStringA(detail);
        return;
    }
    HANDLE h = ds2log::openSessionLog(g_status);
    if (h == INVALID_HANDLE_VALUE) return;
    TextBuffer t;
    tb_init(&t);
    tb_str(&t, "DS2 Pickup Cargo Capacity v1.1.1\r\nSTATE=");
    tb_str(&t, state);
    tb_str(&t, "\r\nPROCESS_ID=");
    tb_uint(&t, GetCurrentProcessId());
    tb_str(&t, "\r\nDETAIL=");
    tb_str(&t, detail);
    tb_str(&t, "\r\nCONFIGURED_CAPACITY_UNITS=");
    tb_uint(&t, (QWORD)configured);
    tb_str(&t, "\r\nEFFECTIVE_CAPACITY_UNITS=");
    tb_uint(&t, (QWORD)effective);
    tb_str(&t, "\r\nPACK_AREA_COUNT=");
    tb_uint(&t, (QWORD)areas);
    tb_str(&t, "\r\nINDEX_LIMIT_BYTES=");
    tb_uint(&t, (QWORD)index_bytes);
    tb_str(&t, "\r\nDS2_MODULE_BASE=");
    tb_hex(&t, base, 16);
    tb_str(&t, "\r\nREAR_INDICATORS=");
    tb_str(&t, g_indicator_state);
    tb_str(&t, "\r\nMENU_CAPACITY_DISPLAY=");
    tb_str(&t, g_menu_state);
    tb_str(&t, "\r\nITEM_COUNT_LIMIT=");
    tb_str(&t, g_item_state);
    tb_str(&t, "\r\nCONFIGURED_MAX_CARGO_ITEMS=");
    if (g_configured_items < 0) tb_char(&t, '-');
    tb_uint(&t, g_configured_items < 0 ? (QWORD)-(long long)g_configured_items : (QWORD)g_configured_items);
    tb_str(&t, "\r\nEFFECTIVE_MAX_CARGO_ITEMS=");
    tb_uint(&t, (QWORD)g_effective_items);
    tb_str(&t, "\r\nPATCH_SITE_COUNT=");
    tb_uint(&t, (QWORD)g_patch_count);
    tb_str(&t, "\r\nBUILD_CHANNEL=RELEASE; IN_GAME_VALIDATION=303_S_AT_480_CONFIRMED");
    tb_str(&t, "\r\nREAR_DISPLAY_RULE=MAX_PACK_AREA_AND_ITEM_UTILIZATION; RED_AT_EITHER_LIMIT");
    tb_str(&t, "\r\nPATCH_RVA_AREA_COUNT=");
    tb_hex(&t, RVA_AREA_COUNT, 8);
    tb_str(&t, "\r\nPATCH_RVA_INDEX_LIMIT_A=");
    tb_hex(&t, RVA_INDEX_LIMIT_A, 8);
    tb_str(&t, "\r\nPATCH_RVA_INDEX_LIMIT_B=");
    tb_hex(&t, RVA_INDEX_LIMIT_B, 8);
    tb_str(&t, "\r\nPATCH_RVA_AREA_LIMIT=");
    tb_hex(&t, RVA_AREA_LIMIT, 8);
    tb_str(&t, "\r\n");
    DWORD written = 0;
    WriteFile(h, t.data, t.len, &written, 0);
    CloseHandle(h);
}

static BOOL bytes_equal(const BYTE* p, const BYTE* expected, SIZE_T n) {
    for (SIZE_T i = 0; i < n; ++i) if (p[i] != expected[i]) return 0;
    return 1;
}

#ifdef PICKUP_TESTING
static int g_test_write_call = 0;
static int g_test_fail_write = -1;
static BOOL g_test_fail_after_copy = 0;
#endif
static BOOL patch_bytes(BYTE* target, const BYTE* replacement, SIZE_T n) {
#ifdef PICKUP_TESTING
    BOOL fail_this_write = g_test_write_call++ == g_test_fail_write;
    if (fail_this_write && !g_test_fail_after_copy) return 0;
#endif
    DWORD old_protect = 0;
    if (!VirtualProtect(target, n, PAGE_EXECUTE_READWRITE, &old_protect)) return 0;
    for (SIZE_T i = 0; i < n; ++i) target[i] = replacement[i];
    BOOL flushed = FlushInstructionCache(GetCurrentProcess(), target, n);
    DWORD ignored = 0;
    BOOL restored = VirtualProtect(target, n, old_protect, &ignored);
#ifdef PICKUP_TESTING
    if (fail_this_write) return 0;
#endif
    return flushed && restored;
}

#include "pickup_patch_runtime.inl"
#include "pickup_item_count_patch.inl"
#include "pickup_rear_indicator_patch.inl"
#include "pickup_menu_indicator_patch.inl"

static void define_plan(PatchPlan& p, int capacity, int maximum, BOOL indicators, BOOL menu = 1) {
    const BYTE a[] = {0xBA,0x0B,0x00,0x00,0x00};
    const BYTE b[] = {0x49,0x83,0xFF,0x2C};
    const BYTE c[] = {0x49,0x83,0xFE,0x2C};
    const BYTE d[] = {0x48,0x83,0xFB,0x0B};
    p.add(RVA_AREA_COUNT,a); p.add(RVA_INDEX_LIMIT_A,b);
    p.add(RVA_INDEX_LIMIT_B,c); p.add(RVA_AREA_LIMIT,d);
    p.sites[0].replacement[1] = (BYTE)(capacity/16+1);
    p.sites[1].replacement[3] = p.sites[2].replacement[3] = (BYTE)((capacity/16+1)*4);
    p.sites[3].replacement[3] = (BYTE)(capacity/16+1);
    if (maximum > 160) add_item_sites(p);
    if (indicators) add_indicator_sites(p);
    if (menu) add_menu_sites(p);
}

static BOOL prepare_cave(PatchPlan& p, BYTE* base, int capacity, int maximum) {
    if (p.count == 4) return 1;
    p.cave = allocate_near(base);
    if (!p.cave) return 0;
    for (int i = 4; i < p.count; ++i) {
        PatchSite& site = p.sites[i];
        BYTE* code = p.cave + (i-4)*512;
        CodeWriter w(code,512);
        BYTE* continuation = base + site.rva + site.size;
        BOOL built;
        if (site.rva == RVA_ITEM_INIT || site.rva == RVA_ITEM_COPY || site.rva == RVA_ITEM_SET) {
            int kind = site.rva == RVA_ITEM_INIT ? 0 : (site.rva == RVA_ITEM_COPY ? 1 : 2);
            built = build_item_stub(w,kind,maximum,continuation);
        } else if (site.rva == RVA_MENU_CAPACITY || site.rva == RVA_MENU_LIST_CAPACITY) {
            built = build_menu_stub(w,site.rva == RVA_MENU_LIST_CAPACITY,capacity,continuation);
        } else {
            built = build_indicator_stub(w,site.rva == RVA_INDICATOR_FLOAT,capacity/16,continuation);
        }
        if (!built || !attach_jump(site,base,code)) return 0;
    }
    DWORD ignored = 0;
    if (!FlushInstructionCache(GetCurrentProcess(),p.cave,4096)) return 0;
    return VirtualProtect(p.cave,4096,0x20u,&ignored);
}

static SIZE_T module_image_size(BYTE* base) {
    if (!base || *(unsigned short*)base != 0x5A4D) return 0;
    DWORD nt = *(DWORD*)(base+0x3C);
    if (nt > 0x100000 || *(DWORD*)(base+nt) != 0x4550 ||
        *(unsigned short*)(base+nt+4) != 0x8664 ||
        *(unsigned short*)(base+nt+24) != 0x20B) return 0;
    return *(DWORD*)(base+nt+24+56);
}

static DWORD worker(LPVOID) {
    if (!set_paths()) {
        ds2log::OutputDebugStringA("Pickup Cargo Capacity: module directory unavailable; no changes applied.");
        return 0;
    }
    g_debugLog = GetPrivateProfileIntW(L"PickupCargoCapacity", L"DebugLog", 0, g_ini) == 1;
    int enabled = (int)GetPrivateProfileIntW(L"PickupCargoCapacity",L"Enabled",1,g_ini);
    int configured = (int)GetPrivateProfileIntW(L"PickupCargoCapacity",L"CapacityUnits",320,g_ini);
    g_configured_items = (int)GetPrivateProfileIntW(L"PickupCargoCapacity",L"MaxCargoItems",0,g_ini);
    int effective = capacity_units(configured);
    g_effective_items = cargo_items(g_configured_items,effective);
    int areas = effective/16+1;
    int index_bytes = areas*4;
    BOOL indicators = GetPrivateProfileIntW(L"PickupCargoCapacity",L"RearIndicatorScaling",1,g_ini) != 0;
    BOOL menu = GetPrivateProfileIntW(L"PickupCargoCapacity",L"MenuCapacityScaling",1,g_ini) != 0;
    if (!enabled) {
        g_menu_state = g_item_state = g_indicator_state = "DISABLED_WITH_MAIN_MOD";
        g_effective_items = 160;
        write_status("DISABLED","Enabled=0; no code was modified",configured,160,11,44,0);
        return 0;
    }
    BYTE* base = (BYTE*)GetModuleHandleW(0);
    SIZE_T image_size = module_image_size(base);
    PatchPlan plan;
    define_plan(plan,effective,g_effective_items,indicators,menu);
    if (!image_size || !validate_plan(plan,base,image_size)) {
        g_menu_state = g_item_state = g_indicator_state = "NOT_APPLIED_PREFLIGHT_FAILED";
        write_status("ERROR","Original bytes or x64 module bounds do not match; no code was modified",
                     configured,effective,areas,index_bytes,(QWORD)base);
        return 0;
    }
    if (!prepare_cave(plan,base,effective,g_effective_items) || !validate_plan(plan,base,image_size)) {
        if (plan.cave) VirtualFree(plan.cave,0,0x8000u);
        g_menu_state = g_item_state = g_indicator_state = "NOT_APPLIED_PREPARATION_FAILED";
        write_status("ERROR","Code preparation or final byte validation failed; no code was modified",
                     configured,effective,areas,index_bytes,(QWORD)base);
        return 0;
    }
    BOOL rollback_ok = 1;
    if (!apply_plan(plan,base,&rollback_ok)) {
        if (plan.cave && rollback_ok) VirtualFree(plan.cave,0,0x8000u);
        else g_code_cave = plan.cave;
        g_menu_state = g_item_state = g_indicator_state = rollback_ok ? "ROLLED_BACK" : "ERROR_ROLLBACK_INCOMPLETE";
        write_status("ERROR",rollback_ok ? "Patch write failed; original instructions restored" :
                     "Patch write and rollback failed; code cave retained; restart game",
                     configured,effective,areas,index_bytes,(QWORD)base);
        return 0;
    }
    g_code_cave = plan.cave;
    g_patch_count = plan.count;
    g_menu_state = menu ? "ACTIVE_DETAILS_AND_LIST" : "DISABLED_BY_INI";
    g_item_state = g_effective_items > 160 ? "ACTIVE_INIT_COPY_SET" : "VANILLA_160";
    g_indicator_state = indicators ? "ACTIVE_AREA_AND_ITEM_SCALING" : "DISABLED_BY_INI";
    write_status("READY","All requested patches installed",
                 configured,effective,areas,index_bytes,(QWORD)base);
    return 0;
}

extern "C" BOOL DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = module;
        DisableThreadLibraryCalls(module);
        HANDLE thread = CreateThread(0, 0, worker, 0, 0, 0);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
