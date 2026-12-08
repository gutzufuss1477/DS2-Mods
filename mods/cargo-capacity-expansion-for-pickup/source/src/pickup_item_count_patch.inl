// Expand only the vanilla 160-item limit, owner kind 6, main slot 0.
// Preserve special smaller restrictions and unrelated/third-party limits.
static const QWORD RVA_ITEM_INIT = 0x0118623Full;
static const QWORD RVA_ITEM_COPY = 0x01195D16ull;
static const QWORD RVA_ITEM_SET = 0x01197A08ull;
static void add_item_sites(PatchPlan& p) {
    const BYTE init[] = {0x41,0x0F,0xB7,0x40,0x04};
    const BYTE copy[] = {0x0F,0xB7,0x41,0x26,0x66,0x89,0x42,0x26};
    const BYTE setter[] = {0x0F,0xB7,0x46,0x26,0x3B,0xF8};
    p.add(RVA_ITEM_INIT,init); p.add(RVA_ITEM_COPY,copy); p.add(RVA_ITEM_SET,setter);
}
static BOOL build_item_stub(CodeWriter& w, int kind, int maximum, BYTE* continuation) {
    if (kind == 0 || kind == 1) {
        if (kind == 0) w.bytes(0x41,0x0F,0xB7,0x40,0x04); // eax=description->max
        else w.bytes(0x0F,0xB7,0x41,0x26);              // eax=source->max
        w.bytes(0x9C,0x3D); w.u32(160);                  // preserve flags; cmp eax,160
        SIZE_T other_limit = w.branch(0x85);
        w.bytes(0x80,0x39,0x00);                         // main slot only
        SIZE_T other_slot = w.branch(0x85);
        if (kind == 0) w.bytes(0x80,0x7A,0x10,0x06);     // owner rdx
        else w.bytes(0x41,0x80,0x78,0x10,0x06);         // new owner r8
        SIZE_T other_owner = w.branch(0x85);
        w.bytes(0xB8); w.u32((DWORD)maximum);
        w.bind(other_limit); w.bind(other_slot); w.bind(other_owner);
        w.bytes(0x9D);
        if (kind == 1) w.bytes(0x66,0x89,0x42,0x26);     // original store
    } else {
        w.bytes(0x0F,0xB7,0x46,0x26,0x52);              // previous limit; save rdx
        w.bytes(0x81,0xFF); w.u32(160);                 // requested limit in edi
        SIZE_T other_limit = w.branch(0x85);
        w.bytes(0x80,0x3E,0x00);
        SIZE_T other_slot = w.branch(0x85);
        w.bytes(0x48,0x8B,0x56,0x08,0x48,0x85,0xD2);
        SIZE_T no_owner = w.branch(0x84);
        w.bytes(0x80,0x7A,0x10,0x06);
        SIZE_T other_owner = w.branch(0x85);
        w.bytes(0xBF); w.u32((DWORD)maximum);
        w.bind(other_limit); w.bind(other_slot); w.bind(no_owner); w.bind(other_owner);
        w.bytes(0x5A,0x3B,0xF8);                        // restore; original cmp edi,eax
        // Original continuation stores DI, then SETL CL under the native lock.
    }
    w.jump(continuation);
    return w.ok;
}
