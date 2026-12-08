// DS2 Steam 1.10.89.0: mine-free virtual selector (dev18).
//
// Key observation from static control-flow:
// FUN_14156D930's native slider tick, only in menu status +0xC33==3,
// synchronises controller+D0 with menu+8C. When the two are different,
// it invokes FUN_141535C00, which recomputes the entire native mine
// contribution vector and input maximum. All case9 confirmation and native
// construction/mining commands then execute with the already proven ONE
// internal step. Do not simulate or inject the Space key.
//
// The free mode's *display* is 0 via FUN_14155AC50's two UI bindings;
// real wallet, command cargo, mine credit/debit and quota are untouched
// beyond the separately confirmed dev9/10 free transaction handlers.
//
// Native instruction RVA 0x156DAC1:
// CMP RAX, QWORD PTR [RDI+0xD0] (7 bytes)
// preceding MOVSXD RAX, DWORD PTR [RCX+0x8C]
// followed by JE 0x156DAD4, else OR [RCX+0xC38],0x1000 at 0x156DACA.
// Both successors execute MOV RBX,.../MOV EAX and CMP EBP,EAX,
// overwriting EFLAGS before any other conditional consumer.
// We faithfully emulate the equality branch without changing registers.
// In eligible FREE mine mode9 with stage 3 and positive actual capacity,
// set the native controller *requested quantity* to ONE. The game's
// original subsequent MOV [menu+8C],EAX and conditional native
// FUN_141535C00 recalculate everything correctly.
// When the mine is exhausted (max=0), set controller requested to ZERO.
// Other modes, positive costs and off-mode preserve exact native equality.
static void handleFreeMineVirtualSlider(CONTEXT*c){
  u64 menu=cg(c,RCXOFF),widget=cg(c,RDIOFF);
  u64 originalModel=cg(c,RAXOFF),originalWidget=0;
  if(!rd(widget+0xD0ULL,&originalWidget,8)){
    g_active=0;
    logSimple("FREE_MINE_VIRTUAL_ERROR: native slider value unreadable; disabling session.\r\n");
    // Continue at native equal branch; do not fabricate an inventory value.
    cs(c,RIPOFF,g_moduleBase+0x156DAD4ULL);
    return;
  }
  u64 widgetValue=originalWidget;
  if(g_active&&g_mineProductionFree&&g_mineCrystalCost==1){
    u64 linked=0;u8 mode=0,phase=0;i32 capacity=-1,owned=-1;
    if(rd(widget+0x1B0ULL,&linked,8)&&linked==menu&&
       rd(menu+0xC30ULL,&mode,1)&&mode==9&&
       rd(menu+0xC33ULL,&phase,1)&&phase==3&&
       rd(menu+0x90ULL,&capacity,4)&&capacity>=0&&capacity<=MAX_VALUE&&
       rd(menu+0x88ULL,&owned,4)&&owned>=0&&owned<=MAX_VALUE){
      u64 desired=capacity>0?1ULL:0ULL;
      if(widgetValue!=desired){
        if(regionOk(widget+0xD0ULL,8,true)){
          *(volatile u64*)(ULONG_PTR)(widget+0xD0ULL)=desired;
          widgetValue=desired;
          if(desired){
            LONG hits=InterlockedIncrement(&g_freeMineVirtualSyncHits);
            if(g_debugLog&&hits<=8)
              logSimple("FREE_MINE_VIRTUAL: native controller selects internal 1; player sees 0.\r\n");
          }else{
            LONG hits=InterlockedIncrement(&g_freeMineVirtualClearHits);
            if(g_debugLog&&hits<=8)
              logSimple("FREE_MINE_VIRTUAL: exhausted mine resets controller to 0.\r\n");
          }
        }else{
          g_active=0;
          logSimple("FREE_MINE_VIRTUAL_ERROR: cannot write menu controller, disabling session.\r\n");
        }
      }
    }
  }
  // Original CMP/JE has only these two successors. The following MOV and
  // CMP EBP,EAX fully reconstruct native flags before another branch.
  cs(c,RIPOFF,g_moduleBase+(originalModel==widgetValue?0x156DAD4ULL:0x156DACAULL));
}

// Native RVA 0x155AC8C: MOV R12D,DWORD PTR [RAX+0x8C] (7 bytes).
// FUN_14155AC50 stores R12D into UI integer property 0x6AA489EA
// and text formatter for property 0x232FA63D. Its native "can select"
// flags still read the actual selected count (ONE), so Space is enabled.
// R12 is a formatter-only local in this function: the model remains ONE.
// The 4 separate free material counters still display 0/0 via dev10.
static void handleFreeMineZeroTopRender(CONTEXT*c){
  u64 menu=cg(c,RAXOFF);
  i32 selected=0;
  if(!rd(menu+0x8CULL,&selected,4)){
    g_active=0;
    logSimple("FREE_MINE_VIRTUAL_ERROR: renderer quantity unreadable.\r\n");
    cs(c,R12OFF,0);
    cs(c,RIPOFF,g_freeMineZeroTopRenderHook.address+7ULL);
    return;
  }
  u8 mode=0;
  bool hide=g_active&&g_mineProductionFree&&g_mineCrystalCost==1&&
    selected==1&&rd(menu+0xC30ULL,&mode,1)&&mode==9;
  cs(c,R12OFF,(u64)(u32)(hide?0:selected));
  cs(c,RIPOFF,g_freeMineZeroTopRenderHook.address+7ULL);
  if(hide){
    LONG hits=InterlockedIncrement(&g_freeMineTopRenderHits);
    if(g_debugLog&&hits<=8)
      logSimple("FREE_MINE_VIRTUAL_UI: top selector text and bound value display ZERO, native value ONE.\r\n");
  }
}
