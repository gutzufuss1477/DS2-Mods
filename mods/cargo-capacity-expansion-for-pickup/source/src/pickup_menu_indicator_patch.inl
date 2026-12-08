// Display-only denominators: never write slot limits or cargo/statistics data.
// The common details renderer supplies both the percentage and its circular gauge,
// including the game's signed loading/unloading preview delta.
static const QWORD RVA_MENU_CAPACITY = 0x01559D73ull;
static const QWORD RVA_MENU_LIST_CAPACITY = 0x0156A17Cull;
static void add_menu_sites(PatchPlan& p) {
    const BYTE detail[] = {0x0F,0xBF,0x4F,0x06,0xBB,0x01,0x00,0x00,0x00};
    const BYTE list[] = {0x0F,0xB7,0x70,0x20,0x0F,0xB7,0x78,0x22};
    p.add(RVA_MENU_CAPACITY,detail); p.add(RVA_MENU_LIST_CAPACITY,list);
}
static BOOL build_menu_stub(CodeWriter& w, BOOL list, int capacity, BYTE* continuation) {
    if (!list) {
        w.bytes(0x0F,0xBF,0x4F,0x06); // original signed denominator, stats in rdi
        w.bytes(0x9C);
        w.bytes(0x81,0xF9); w.u32(160);
        SIZE_T special_limit = w.branch(0x85);
        w.bytes(0x80,0x7F,0x1C,0x06); // stats owner kind: Pickup only
        SIZE_T other_owner = w.branch(0x85);
        w.bytes(0xB9); w.u32((DWORD)capacity);
        w.bind(special_limit); w.bind(other_owner);
        w.bytes(0x9D,0xBB); w.u32(1); // original mov ebx,1, preserving entry flags
    } else {
        w.bytes(0x0F,0xB7,0x70,0x20,0x0F,0xB7,0x78,0x22);
        w.bytes(0x9C,0x52); // preserve flags and rdx; rax is the live slot
        w.bytes(0x81,0xFF); w.u32(160);
        SIZE_T special_limit = w.branch(0x85);
        w.bytes(0x80,0x38,0x00);
        SIZE_T other_slot = w.branch(0x85);
        w.bytes(0x48,0x8B,0x50,0x08,0x48,0x85,0xD2);
        SIZE_T no_owner = w.branch(0x84);
        w.bytes(0x80,0x7A,0x10,0x06);
        SIZE_T other_owner = w.branch(0x85);
        w.bytes(0xBF); w.u32((DWORD)capacity);
        w.bind(special_limit); w.bind(other_slot); w.bind(no_owner); w.bind(other_owner);
        w.bytes(0x5A,0x9D);
    }
    w.jump(continuation);
    return w.ok;
}
