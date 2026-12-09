#define BACKPACK_VISIBILITY_TEST
#include "../src/addon.cpp"
#define CHECK(x) do{if(!(x))return __LINE__;}while(0)

extern "C" {
    u32 cookie_calls=0,cookie_errors=0;
    u64 expected_cookie=0x12345678ABCull;
    int invoke_native_fixture(void*,u8*);
    void cookie_stub(u64);
}
static u8 manager[0x4600],component[0x5AC0],previewComponent[0x5AC0],npc[0x5AC0];
static u8 owner[0x400],previewOwner[0x400],previewEquipment[0x3D0],subspace[0x60];
static u8 playerRegistry[0x60],playerEntry[0x80],playerActor[0x200],playerEquipment[0x100];
static u8* playerEntries[2];
static u8 entities[38][0x400],models[38][0xC0],nodes[38][0x60];
static u8 renderer[0x100],renderTable[76*0x140],infoSnapshot[0x56F8];
static u8 previewLogical[0x120];
static u32 renderCalls=0,shadowCalls=0,findCalls=0;
static bool allowPreview=true,allowPlayer=true;

template<class T>static void put(void* dst,u32 offset,T value){*(T*)((u8*)dst+offset)=value;}
static void clear(void* dst,u32 size){auto* p=(u8*)dst;for(u32 i=0;i<size;++i)p[i]=0;}
static u8* find_stub(u8* components,const u8* type) {
    ++findCalls;
    if(components==owner+0xA0&&type==g_base+visibility::BackpackTypeRva)return component;
    if(components==previewOwner+0xA0&&type==g_base+visibility::BackpackTypeRva)return previewComponent;
    if(allowPreview&&components==previewOwner+0x80&&type==g_base+0x4355C00)return previewEquipment;
    if(allowPlayer&&components==playerActor+0xA0&&type==g_base+0x435ECE0)return playerEquipment;
    return nullptr;
}
static void render_stub(u8* target,s32 mesh,u8 visible) {
    ++renderCalls;
    if(target==renderer&&mesh>=0&&mesh<76)renderTable[mesh*0x140+0x139]=visible;
}
static void shadow_stub(u8* model,u8 shadow) {
    ++shadowCalls;
    u8* meshNodes=at<u8*>(model,0x58);
    for(s32 i=0;i<at<s32>(model,0x50);++i)meshNodes[i*0x30+0x2E]=meshNodes[i*0x30+0x2F]=shadow;
}
static void jump_stub(u32 rva,void* fn) {
    u8* code=g_base+rva;
    const u8 prefix[]={0xFF,0x25,0,0,0,0};copy_bytes(code,prefix,6);
    put<u64>(code,6,(u64)fn);
}
static void native_visibility_reset() {
    // Simulate native or High Density Backpack restoring models before our hook.
    for(u32 i=0;i<76;++i)renderTable[i*0x140+0x139]=1;
    for(u32 i=0;i<38;++i)for(u32 n=0;n<2;++n)nodes[i][n*0x30+0x2E]=nodes[i][n*0x30+0x2F]=1;
    renderCalls=shadowCalls=0;
}
static void seed_info(u8* info) {
    for(u32 i=0;i<30;++i) {
        u8* record=info+i*0x120;
        record[0]=1;put<u32>(record,4,i+1);record[0x18]=1;
        put<u8*>(info,0x45B0+i*0x60,record);
        put<u8*>(info,0x45F8+i*0x60,entities[i]);
    }
    info[0x21C0]=2;info[0x21C1]=7;
    put<u8*>(info,0x5440,entities[30]);put<u8*>(info,0x5448,entities[31]);
}
static void seed_world() {
    clear(manager,sizeof(manager));clear(component,sizeof(component));clear(previewComponent,sizeof(previewComponent));
    clear(npc,sizeof(npc));clear(entities,sizeof(entities));clear(models,sizeof(models));clear(nodes,sizeof(nodes));
    clear(subspace,sizeof(subspace));clear(playerRegistry,sizeof(playerRegistry));clear(playerEntry,sizeof(playerEntry));
    clear(previewEquipment,sizeof(previewEquipment));clear(previewLogical,sizeof(previewLogical));
    clear(owner,sizeof(owner));clear(previewOwner,sizeof(previewOwner));
    allowPreview=allowPlayer=true;findCalls=0;
    for(u32 i=0;i<38;++i) {
        put<u8*>(entities[i],0xD8,models[i]);
        put<u8*>(entities[i],0xC8,renderer);
        put<s32>(models[i],0x50,2);put<u8*>(models[i],0x58,nodes[i]);
        for(u32 n=0;n<2;++n) {
            u8* node=nodes[i]+n*0x30;
            put<u8*>(node,8,entities[i]);put<s32>(node,0x28,(s32)(i*2+n));
            node[0x2C]=node[0x2D]=1;
        }
    }
    put<u8*>(renderer,0x60,renderTable);
    u8* info=component+0x360;
    seed_info(info);seed_info(previewComponent+0x360);seed_info(npc+0x360);
    put<u8*>(info,0x50F0,owner+0x20);
    put<u8*>(previewComponent+0x360,0x50F0,previewOwner+0x20);
    put<u8*>(npc+0x360,0x50F0,owner+0x20); // same objects, but not a local context
    put<u8*>(component,0x2B8,entities[32]);put<u8*>(previewComponent,0x2B8,entities[32]);
    put<u8*>(entities[32],0x88,entities[33]);put<u8*>(entities[33],0x80,entities[32]);
    // A placement preview and unrelated cargo must remain untouched.
    put<u8*>(info,0x5288,entities[34]);
    put<u8*>(g_base,visibility::ManagerRva,manager);put<u8*>(manager,0x45B0,info);
    put<u8*>(g_base,0x623EA00,nullptr);put<u8*>(g_base,0x623DF40,nullptr);
    put<u8*>(subspace,0x38,previewOwner);
    put<u8*>(previewEquipment,0x2D8,previewComponent+0x20);
    put<s32>(playerRegistry,0x38,1);put<u8**>(playerRegistry,0x40,playerEntries);
    playerEntries[0]=playerEntry;put<u8*>(playerEntry,0x48,playerActor);
    put<u8*>(playerEquipment,0x58,owner+0x20);
    native_visibility_reset();
}

extern "C" __declspec(dllexport) int run_tests() {
    // Keep startup helpers compiled and available for config/path tests.
    (void)&worker;(void)&g_mutex;
    CHECK(parse_switch(L"0")==0&&parse_switch(L"1")==1);
    CHECK(parse_switch(L" \t1\t ")==1);
    const wchar_t* invalidSwitches[]={L"",L"2",L"-1",L"true",L"false",L"01",L"1x",L"1; comment",L"10"};
    for(const wchar_t* bad:invalidSwitches)
        CHECK(parse_switch(bad)==-1);
    g_base=(u8*)VirtualAlloc(nullptr,ImageSize,0x3000,0x40);CHECK(g_base);
    put<u16>(g_base,0,0x5A4D);put<u32>(g_base,0x3C,0x80);
    put<u32>(g_base,0x80,0x4550);put<u16>(g_base,0x84,0x8664);
    put<u16>(g_base,0x98,0x20B);put<u32>(g_base,0x88,Timestamp);put<u32>(g_base,0xD0,ImageSize);
    CHECK(validate_pe(g_base));put<u32>(g_base,0x88,0);CHECK(!validate_pe(g_base));put<u32>(g_base,0x88,Timestamp);
    for(const auto& sig:Signatures)copy_bytes(g_base+sig.rva,sig.bytes,sig.size);
    CHECK(validate_context());
    for(const auto& sig:Signatures) {
        g_base[sig.rva]^=1;CHECK(!validate_context());g_base[sig.rva]^=1;
    }
    // These are existing main-mod patch sites. Our guards and single patch
    // must work regardless of which mod's startup thread runs first.
    const u32 mainModHooks[]={0xB3D386u,0xB3D9D7u,0xB3AA9Cu,0xB3AB46u};
    for(u32 rva:mainModHooks) {
        g_base[rva]=0xE8;put<u32>(g_base,rva+1,0x12345678);
    }
    CHECK(validate_context());
    jump_stub(visibility::FindComponentRva,(void*)&find_stub);
    jump_stub(visibility::RenderVisibilityRva,(void*)&render_stub);
    jump_stub(visibility::ModelShadowRva,(void*)&shadow_stub);
    FlushInstructionCache(GetCurrentProcess(),g_base,ImageSize);
    seed_world();u8* info=component+0x360;
    copy_bytes(infoSnapshot,info,sizeof(infoSnapshot));
    g_enabled=false;backpack_visibility_after_update(info);CHECK(!renderCalls&&!shadowCalls&&!findCalls);
    g_enabled=true;backpack_visibility_after_update(info);
    CHECK(renderCalls==68&&shadowCalls==34); // 30 modules, 2 charms, cylinder + child
    for(u32 mesh=0;mesh<68;++mesh)CHECK(renderTable[mesh*0x140+0x139]==0);
    for(u32 mesh=68;mesh<76;++mesh)CHECK(renderTable[mesh*0x140+0x139]==1);
    CHECK(equal_bytes(infoSnapshot,info,sizeof(infoSnapshot)));
    for(u32 i=0;i<34;++i)for(u32 n=0;n<2;++n)CHECK(nodes[i][n*0x30+0x2C]==1&&nodes[i][n*0x30+0x2D]==1);
    native_visibility_reset();backpack_visibility_after_update(npc+0x360);CHECK(!renderCalls&&!shadowCalls);
    native_visibility_reset();backpack_visibility_after_update(info+0x5450);CHECK(renderCalls==68);
    native_visibility_reset();backpack_visibility_after_update(npc+0x360+0x5450);CHECK(!renderCalls);
    backpack_visibility_after_update((u8*)0x40);CHECK(!renderCalls);
    // Repeated native/HDB updates cannot re-expose an installed model at exit.
    for(u32 frame=0;frame<100;++frame) {
        native_visibility_reset();backpack_visibility_after_update(info);CHECK(renderCalls==68);
        CHECK(equal_bytes(infoSnapshot,info,sizeof(infoSnapshot)));
    }
    // Every manager context, menu preview lifecycle, then fresh-load player fallback.
    for(u32 i=0;i<3;++i) {
        for(u32 j=0;j<3;++j)put<u8*>(manager,0x45B0+j*8,j==i?info:nullptr);
        CHECK(visibility::context(g_base,info)==(s32)i);
    }
    clear(manager,sizeof(manager));put<u8*>(g_base,0x623EA00,subspace);
    CHECK(visibility::context(g_base,previewComponent+0x360)==3);
    native_visibility_reset();backpack_visibility_after_update(previewComponent+0x360);CHECK(renderCalls==68);
    allowPreview=false;native_visibility_reset();backpack_visibility_after_update(previewComponent+0x360);CHECK(!renderCalls);
    allowPreview=true;put<u8*>(previewEquipment,0x2D8,nullptr);
    CHECK(visibility::context(g_base,previewComponent+0x360)==-1);
    put<u8*>(previewEquipment,0x2D8,previewComponent+0x20);
    put<u8*>(g_base,0x623DF40,playerRegistry);put<u8*>(g_base,visibility::ManagerRva,nullptr);
    CHECK(visibility::context(g_base,info)==4);
    for(u32 i=0;i<10;++i) {
        native_visibility_reset();backpack_visibility_after_update(info);CHECK(renderCalls==68);
        native_visibility_reset();backpack_visibility_after_update(previewComponent+0x360);CHECK(renderCalls==68);
    }
    put<u32>(playerEntry,0x70,1);CHECK(visibility::context(g_base,info)==-1);put<u32>(playerEntry,0x70,0);
    const s32 invalidPlayerCounts[]={-1,0,1025};
    for(s32 badCount:invalidPlayerCounts) {
        put<s32>(playerRegistry,0x38,badCount);CHECK(visibility::gameplay_info(g_base)==nullptr);
    }
    put<s32>(playerRegistry,0x38,1);
    put<u8*>(playerEntry,0x48,nullptr);CHECK(!visibility::gameplay_info(g_base));put<u8*>(playerEntry,0x48,playerActor);
    allowPlayer=false;CHECK(!visibility::gameplay_info(g_base));allowPlayer=true;
    // Native removal flags and malformed/partial models fail closed.
    seed_world();info=component+0x360;
    info[0x18]=0;info[0x120+0x1C]=1;put<u64>(entities[2],0x98,0x200);
    put<u8*>(info,0x45F8+3*0x60,nullptr);
    native_visibility_reset();backpack_visibility_after_update(info);CHECK(renderCalls==60);
    const s32 invalidModelCounts[]={-1,0,2049};
    for(s32 count:invalidModelCounts) {
        put<s32>(models[35],0x50,count);CHECK(visibility::hide_model(g_base,models[35])==0);
    }
    put<s32>(models[35],0x50,2);put<u8*>(models[35],0x58,nullptr);CHECK(!visibility::hide_model(g_base,models[35]));
    put<u8*>(models[35],0x58,nodes[35]);put<u8*>(nodes[35],8,nullptr);CHECK(!visibility::hide_model(g_base,models[35]));
    put<u8*>(nodes[35],8,entities[35]);put<s32>(nodes[35],0x28,-1);CHECK(visibility::hide_model(g_base,models[35])==1);
    put<s32>(nodes[35],0x28,65536);CHECK(!visibility::hide_model(g_base,models[35]));
    seed_world();info=component+0x360;
    put<u8*>(entities[33],0x90,entities[33]);CHECK(visibility::hide_tree(g_base,entities[32])==4);
    put<u8*>(entities[33],0x80,entities[35]);CHECK(visibility::hide_tree(g_base,entities[32])==2);
    // A manager-owned non-component info cannot accidentally hide an unrelated cylinder.
    put<u8*>(manager,0x45B0,npc+0x360);native_visibility_reset();backpack_visibility_after_update(npc+0x360);
    CHECK(renderCalls==64&&renderTable[64*0x140+0x139]==1);
    seed_world();info=component+0x360;put<u8*>(info,0x50F0,nullptr);
    native_visibility_reset();backpack_visibility_after_update(info);CHECK(!renderCalls);

    // Install the real near relay and run the exact native prologue/epilogue.
    seed_world();info=component+0x360;
    CHECK(prepare_relay());g_original_cookie=&cookie_stub;
    CHECK(at<u64>(g_base,AtomicRva)==OriginalWord);
    CHECK(install_patch());CHECK(at<u64>(g_base,AtomicRva)==g_patchWord);
    const u32 body=0xB3B1A4;
    // Regression: RSP+70 is reused by native inventory helpers. Poison that
    // spill and confirm the adapter instead resolves the live RDI cursor.
    const u8 poison[]={0x48,0xC7,0x44,0x24,0x70,0x01,0x00,0x00,0x00};
    copy_bytes(g_base+body,poison,sizeof(poison));
    g_base[body+9]=0xE9;put<s32>(g_base,body+10,(s32)(0xB3DC18-body-14));
    put<u64>(g_base,0x39B9800,expected_cookie);
    FlushInstructionCache(GetCurrentProcess(),g_base+0xB3B170,0x2ACA);
    native_visibility_reset();
    CHECK(invoke_native_fixture(g_base+0xB3B170,info)==0);
    CHECK(cookie_calls==1&&!cookie_errors&&renderCalls==68);
    // Simulate the native two-charm outline loop's final RDI advance.
    const u8 advance[]={0x48,0x81,0xC7,0x50,0x54,0x00,0x00};
    copy_bytes(g_base+body+9,advance,sizeof(advance));
    g_base[body+16]=0xE9;put<s32>(g_base,body+17,(s32)(0xB3DC18-body-21));
    FlushInstructionCache(GetCurrentProcess(),g_base+body,21);
    native_visibility_reset();CHECK(invoke_native_fixture(g_base+0xB3B170,info)==0);
    CHECK(cookie_calls==2&&!cookie_errors&&renderCalls==68);
    g_enabled=false;native_visibility_reset();
    CHECK(invoke_native_fixture(g_base+0xB3B170,info)==0);
    CHECK(cookie_calls==3&&!cookie_errors&&!renderCalls);
    CHECK(restore_patch());CHECK(at<u64>(g_base,AtomicRva)==OriginalWord);
    CHECK(!exchange_patch(0,g_patchWord));CHECK(at<u64>(g_base,AtomicRva)==OriginalWord);
    // A conflicting patch must not be overwritten on rollback.
    put<u64>(g_base,AtomicRva,0x1122334455667788ull);CHECK(!restore_patch());
    CHECK(at<u64>(g_base,AtomicRva)==0x1122334455667788ull);
    VirtualFree(g_relay,0,0x8000);g_relay=nullptr;
    VirtualFree(g_base,0,0x8000);g_base=nullptr;
    return 0;
}

extern "C" __declspec(dllexport) int test_ini(const wchar_t* path,int expected) {
    u32 i=0;for(;i<1023&&path[i];++i)g_iniPath[i]=path[i];g_iniPath[i]=0;
    return read_config()==expected?0:__LINE__;
}
