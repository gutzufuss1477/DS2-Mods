#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <cwchar>
#include <initializer_list>
#define PICKUP_TESTING
#include "../src/pickup_cargo_capacity_patch.cpp"

struct Registers { QWORD r[14]; QWORD flags; QWORD before_sp; QWORD after_sp; };
extern "C" void RunHook(Registers*,void*);
static unsigned long long checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); std::exit(1); } } while(0)
static Registers seed() {
    Registers r = {};
    for (int i=0;i<14;++i) r.r[i]=0xABCDEF0011223300ull+(QWORD)i*0x100;
    r.flags=0xAD7;
    return r;
}
static void preserved(const Registers& before,const Registers& after,unsigned changed,BOOL flags) {
    for(int i=0;i<14;++i) if (!(changed&(1u<<i))) CHECK(before.r[i]==after.r[i]);
    CHECK(after.before_sp==after.after_sp);
    if(flags) CHECK((before.flags&0x8C5)==(after.flags&0x8C5));
}
static void put16(BYTE* p,unsigned v) { p[0]=(BYTE)v; p[1]=(BYTE)(v>>8); }
static unsigned get16(const BYTE* p) { return p[0]|(unsigned)p[1]<<8; }
static void original_sites(const PatchPlan& p,BYTE* base) {
    for(int i=0;i<p.count;++i) CHECK(patch_bytes(base+p.sites[i].rva,p.sites[i].original,p.sites[i].size));
}
static void free_cave(PatchPlan& p) {
    if(p.cave) CHECK(VirtualFree(p.cave,0,0x8000u));
    p.cave=0;
}
static unsigned normalized(unsigned areas,unsigned usable,unsigned count,unsigned limit) {
    unsigned volume=(areas*10+usable-1)/usable;
    unsigned items=limit ? (count*10+limit-1)/limit : 0;
    unsigned used=volume>items?volume:items;
    return used>10?10:used;
}
static void check_menu(BYTE* base, unsigned capacity) {
    BYTE stats[0x24]={},slot[0x80]={},owner[0x30]={};
    *(BYTE**)(slot+8)=owner;
    for(unsigned type: {1u,4u,5u,6u,7u,11u,16u})
    for(unsigned limit: {0u,1u,159u,160u,161u,320u,480u,65535u}) {
        stats[0x1c]=(BYTE)type; owner[0x10]=(BYTE)type;
        put16(stats+6,limit); put16(slot+0x22,limit);
        for(unsigned count: {0u,1u,160u,240u,303u,480u,481u}) {
            put16(stats,count); put16(slot+0x20,count);
            // The renderer retains its signed transfer preview; our hook only
            // changes the denominator, not the numerator or pending delta.
            put16(stats+2,0xffffu);
            BYTE saved_stats[sizeof(stats)]; std::memcpy(saved_stats,stats,sizeof(stats));
            Registers before=seed(),after; before.r[5]=(QWORD)stats;
            after=before; RunHook(&after,base+RVA_MENU_CAPACITY);
            unsigned expected=type==6&&limit==160?capacity:(unsigned)(int)(short)limit;
            CHECK(after.r[1]==expected); CHECK(after.r[3]==1);
            preserved(before,after,(1u<<1)|(1u<<3),1);
            CHECK(std::memcmp(stats,saved_stats,sizeof(stats))==0);
            if(type==6&&limit==160) {
                CHECK((unsigned)(100.0f*(float)count/(float)after.r[1])==count*100/capacity);
                if(count==303&&capacity==480) CHECK((unsigned)(100.0f*count/after.r[1])==63);
                // Loading +16 and unloading -16 use the same effective capacity.
                for(int delta: {-16,0,16}) {
                    float ratio=((int)count+delta)/(float)after.r[1];
                    CHECK(ratio==((int)count+delta)/(float)capacity);
                }
            }
            for(unsigned kind: {0u,1u}) for(unsigned has_owner: {0u,1u}) {
                slot[0]=(BYTE)kind; *(BYTE**)(slot+8)=has_owner?owner:0;
                BYTE saved_slot[sizeof(slot)];std::memcpy(saved_slot,slot,sizeof(slot));
                before=seed();before.r[0]=(QWORD)slot;
                after=before;RunHook(&after,base+RVA_MENU_LIST_CAPACITY);
                unsigned maximum=type==6&&kind==0&&has_owner&&limit==160?capacity:limit;
                CHECK(after.r[4]==count);CHECK(after.r[5]==maximum);
                preserved(before,after,(1u<<4)|(1u<<5),1);
                CHECK(std::memcmp(saved_slot,slot,sizeof(slot))==0);
            }
        }
    }
}

static const wchar_t* fake_module_path;
static DWORD fake_path_result;
static DWORD fake_module_name(HMODULE, LPWSTR out, DWORD capacity) {
    if (fake_path_result == 0 || fake_path_result >= capacity) {
        for (DWORD i = 0; i < capacity; ++i) out[i] = L'X';
        return fake_path_result;
    }
    for (DWORD i = 0; i <= fake_path_result; ++i) out[i] = fake_module_path[i];
    return fake_path_result;
}

static void path_regression() {
    fake_module_path = L"D:\\Games\\DS2\\PickupCargoCapacity.asi";
    fake_path_result = (DWORD)wlen2(fake_module_path);
    set_paths(fake_module_name);
    CHECK(std::wcscmp(g_ini, L"D:\\Games\\DS2\\PickupCargoCapacity.ini") == 0);
    CHECK(std::wcscmp(g_status, L"D:\\Games\\DS2\\PickupCargoCapacity_STATUS.txt") == 0);
    fake_path_result = 0;
    set_paths(fake_module_name);
    CHECK(g_ini[0] == 0 && g_status[0] == 0);
    fake_path_result = MAX_PATH_W;
    set_paths(fake_module_name);
    CHECK(g_ini[0] == 0 && g_status[0] == 0);
    fake_module_path = L"PickupCargoCapacity.asi";
    fake_path_result = (DWORD)wlen2(fake_module_path);
    set_paths(fake_module_name);
    CHECK(g_ini[0] == 0 && g_status[0] == 0);
    wchar_t long_path[MAX_PATH_W] = {};
    long_path[0] = L'D'; long_path[1] = L':'; long_path[2] = L'\\';
    for (DWORD i = 3; i < MAX_PATH_W - 10; ++i) long_path[i] = L'x';
    long_path[MAX_PATH_W - 10] = L'\\';
    long_path[MAX_PATH_W - 9] = L'm';
    long_path[MAX_PATH_W - 8] = 0;
    fake_module_path = long_path;
    fake_path_result = (DWORD)wlen2(long_path);
    set_paths(fake_module_name);
    CHECK(g_ini[0] == 0 && g_status[0] == 0);
    fake_module_path = L"D:\\Games\\DS2\\PickupCargoCapacity.asi";
    fake_path_result = (DWORD)wlen2(fake_module_path);
    set_paths(fake_module_name);
    CHECK(std::wcscmp(g_ini, L"D:\\Games\\DS2\\PickupCargoCapacity.ini") == 0);
    fake_module_path = L"\\\\server\\share\\DS2\\PickupCargoCapacity.asi";
    fake_path_result = (DWORD)wlen2(fake_module_path);
    CHECK(set_paths(fake_module_name));
    CHECK(std::wcscmp(g_ini, L"\\\\server\\share\\DS2\\PickupCargoCapacity.ini") == 0);
    fake_module_path = L"D:PickupCargoCapacity.asi";
    fake_path_result = (DWORD)wlen2(fake_module_path);
    CHECK(!set_paths(fake_module_name));
    CHECK(g_ini[0] == 0 && g_status[0] == 0);
    std::puts("PASS: failed, truncated and relative module paths never produce INI or log destinations");
}

int main() {
    path_regression();
    static_assert(sizeof(Registers)==0x88,"Assembly register layout");
    CHECK(capacity_units(INT_MIN)==160);
    CHECK(capacity_units(INT_MAX)==480);
    CHECK(capacity_units(479)==464);
    CHECK(cargo_items(0,320)==320);
    CHECK(cargo_items(INT_MIN,320)==160);
    CHECK(cargo_items(INT_MAX,320)==480);
    const SIZE_T image_size=0x02200000;
    BYTE* base=(BYTE*)VirtualAlloc(0,image_size,0x3000u,PAGE_EXECUTE_READWRITE);
    CHECK(base!=0);

    // Validate every site before any write, then inject failures both before
    // writes and after bytes have been copied. All coordinated changes roll back.
    PatchPlan transaction;
    define_plan(transaction,480,480,1);
    CHECK(transaction.count==11);
    original_sites(transaction,base);
    CHECK(validate_plan(transaction,base,image_size));
    CHECK(!validate_plan(transaction,base,RVA_ITEM_INIT));
    for(int bad=0;bad<transaction.count;++bad) {
        base[transaction.sites[bad].rva]^=1;
        CHECK(!validate_plan(transaction,base,image_size));
        base[transaction.sites[bad].rva]^=1;
    }
    CHECK(prepare_cave(transaction,base,480,480));
    for(int after=0;after<2;++after) for(int fail=0;fail<transaction.count;++fail) {
        original_sites(transaction,base);
        g_test_write_call=0; g_test_fail_write=fail; g_test_fail_after_copy=after;
        BOOL rollback=0;
        CHECK(!apply_plan(transaction,base,&rollback));
        CHECK(rollback);
        g_test_fail_write=-1;
        CHECK(validate_plan(transaction,base,image_size));
    }
    g_test_fail_after_copy=0;
    free_cave(transaction);
    std::puts("PASS preflight: all eleven mismatches and 22 rollback failures");

    for(int capacity=160;capacity<=480;capacity+=16) {
        PatchPlan p;
        define_plan(p,capacity,capacity,1);
        original_sites(p,base);
        CHECK(prepare_cave(p,base,capacity,capacity));
        BOOL rollback=0;
        CHECK(apply_plan(p,base,&rollback));

        // Replace ONLY the synthetic continuation with RET, so the actual live
        // hook bytes execute but no original game code is executed.
        for(int i=4;i<p.count;++i) {
            BYTE end[]={0xC3};
            CHECK(patch_bytes(base+p.sites[i].rva+p.sites[i].size,end,1));
        }
        check_menu(base,(unsigned)capacity);
        BYTE owner[0x30]={},slot[0x80]={},destination[0x80]={},description[0x70]={};
        *(BYTE**)(slot+8)=owner;
        const unsigned native_limits[]={0,1,159,160,161,320,480,65535};
        if(capacity>160) {
            // Init/copy/set: exact owner+slot+baseline filtering; real register,
            // flags, stack and memory checks across all emitted configurations.
            for(int type: {5,6,7}) for(int kind: {0,1}) for(unsigned limit:native_limits) {
                owner[0x10]=(BYTE)type; slot[0]=(BYTE)kind;
                description[0]=(BYTE)kind; put16(description+4,limit); put16(slot+0x26,limit);
                unsigned expected=type==6&&kind==0&&limit==160?(unsigned)capacity:limit;
                Registers before=seed(),after;
                before.r[1]=(QWORD)slot; before.r[2]=(QWORD)owner; before.r[6]=(QWORD)description;
                after=before; RunHook(&after,base+RVA_ITEM_INIT);
                CHECK(after.r[0]==expected); preserved(before,after,1,1);
                CHECK(get16(slot+0x26)==limit); CHECK(get16(description+4)==limit);
                before=seed(); before.r[1]=(QWORD)slot; before.r[2]=(QWORD)destination; before.r[6]=(QWORD)owner;
                after=before; RunHook(&after,base+RVA_ITEM_COPY);
                CHECK(after.r[0]==expected); CHECK(get16(destination+0x26)==expected);
                CHECK(get16(slot+0x26)==limit); preserved(before,after,1,1);

                // Execute the native store+SETL after the hook as well.
                const BYTE setter_end[]={0x66,0x89,0x7E,0x26,0x0F,0x9C,0xC1,0xC3};
                CHECK(patch_bytes(base+RVA_ITEM_SET+6,setter_end,sizeof(setter_end)));
                for(unsigned previous: {160u,320u,480u}) {
                    put16(slot+0x26,previous);
                    before=seed(); before.r[4]=(QWORD)slot; before.r[5]=limit;
                    after=before; RunHook(&after,base+RVA_ITEM_SET);
                    CHECK(after.r[0]==previous); CHECK(after.r[5]==expected);
                    CHECK(get16(slot+0x26)==expected);
                    CHECK((after.r[1]&0xFF)==(expected<previous));
                    CHECK((after.r[1]&~0xFFull)==(before.r[1]&~0xFFull));
                    preserved(before,after,(1u<<0)|(1u<<1)|(1u<<5),0);
                }
            }
        }

        // Same display value from both hooks; independent piece/area limits,
        // half/full/overfull, zero denominator and the 160->161 boundary.
        const unsigned counts[]={0,1,159,160,161,239,240,319,320,479,480,481,65535};
        const unsigned limits[]={0,1,159,160,320,480,65535};
        owner[0x10]=6; slot[0]=0;
        for(unsigned limit:limits) for(unsigned count:counts)
        for(unsigned areas=0;areas<=(unsigned)capacity/16+1;++areas) for(unsigned full: {0u,1u}) {
            put16(slot+0x24,count); put16(slot+0x26,limit);
            slot[0x37]=(BYTE)areas; slot[0x36]=(BYTE)full;
            BYTE saved[sizeof(slot)]; std::memcpy(saved,slot,sizeof(slot));
            unsigned expect=normalized(areas,capacity/16,count,limit);
            Registers before=seed(),after;
            before.r[0]=(QWORD)slot;
            after=before; RunHook(&after,base+RVA_INDICATOR_5BARS);
            CHECK(after.r[1]==expect); preserved(before,after,1u<<1,0);
            CHECK(((after.flags>>6)&1)==(expect==0));
            CHECK((after.flags&0x881)==0); // TEST clears carry, sign (0..10), overflow
            after=before; RunHook(&after,base+RVA_INDICATOR_FLOAT);
            CHECK(after.r[4]==expect);
            CHECK(after.r[12]==(full||(limit&&count>=limit)));
            preserved(before,after,(1u<<4)|(1u<<12),1);
            CHECK(std::memcmp(saved,slot,sizeof(slot))==0);
        }
        for(int type: {5,6,7}) for(int kind: {0,1}) {
            if(type==6&&kind==0) continue;
            owner[0x10]=(BYTE)type; slot[0]=(BYTE)kind;
            slot[0x37]=23; slot[0x36]=0; put16(slot+0x24,480); put16(slot+0x26,160);
            Registers before=seed(),after; before.r[0]=(QWORD)slot;
            after=before; RunHook(&after,base+RVA_INDICATOR_5BARS);
            CHECK(after.r[1]==23); preserved(before,after,1u<<1,0);
            after=before; RunHook(&after,base+RVA_INDICATOR_FLOAT);
            CHECK(after.r[4]==23&&after.r[12]==0);
            preserved(before,after,(1u<<4)|(1u<<12),1);
        }
        original_sites(p,base);
        free_cave(p);
    }
    PatchPlan legacy;
    define_plan(legacy,320,160,0,0);
    CHECK(legacy.count==4);
    CHECK(prepare_cave(legacy,base,320,160));
    CHECK(legacy.cave==0);
    PatchPlan no_menu;
    define_plan(no_menu,480,480,1,0);
    CHECK(no_menu.count==9);
    CHECK(VirtualFree(base,0,0x8000u));
    std::printf("PASS %llu checks: 21 capacity settings; actual x64 item, rear and menu-display hooks\n",checks);
    std::puts("No game was launched or attached. In-game testing remains required.");
    return 0;
}
