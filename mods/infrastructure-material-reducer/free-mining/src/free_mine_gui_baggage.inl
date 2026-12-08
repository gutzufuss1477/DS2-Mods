// Experimental free-dev7; Steam DS2.exe v1.10.89.0 only.
// This callsite is INSIDE the dedicated mine contribution (mode 9)
// branch of FUN_141536800, before ConstructionMiningCommand is allocated.
// At 0x1536D0A the native instruction is CALL FUN_141543180.
// The latter synchronizes selected physical crystal cargo. Even earlier
// free-dev3 (without any OnCharge event) spent one real crystal, indicating
// an independent GUI-selected crystal payment path.
// Skip this complete baggage transaction only for a single, validated free
// mine command with a positive internal one-unit step. No global wallet
// or inventory setters are modified.
static volatile LONG g_freeMineGuiBaggageSkips=0;
static volatile LONG g_freeMineGuiNativeCalls=0;
static void handleFreeMineGuiBaggage(CONTEXT*c){
  u64 menu=cg(c,RCXOFF);
  u8 mode=0;i32 selected=0;
  bool freeMode=g_active&&g_mineProductionFree&&g_mineCrystalCost==1&&
     rd(menu+0xc30ULL,&mode,1)&&mode==9&&
     rd(menu+0x8cULL,&selected,4)&&selected==1;
  if(freeMode){
    LONG hits=InterlockedIncrement(&g_freeMineGuiBaggageSkips);
    if(g_debugLog&&hits<=12)
      logSimple("FREE_MINE: skipped pre-command mode-9 crystal baggage transfer.\r\n");
    cs(c,RIPOFF,g_freeMineGuiBaggageHook.address+5ULL);
    return;
  }
  // For any unrecognized menu selection, execute the EXACT original CALL.
  // The original instruction is five bytes and has no visible side effects
  // before the callee is entered. Push its return address, then execute the
  // unmodified FUN_141543180. x64 shadow space and flags are untouched.
  u64 stack=cg(c,RSPOFF);
  if(stack>=0x10008ULL&&regionOk(stack-8ULL,8ULL,true)){
    *(volatile u64*)(ULONG_PTR)(stack-8ULL)=g_freeMineGuiBaggageHook.address+5ULL;
    cs(c,RSPOFF,stack-8ULL);
    cs(c,RIPOFF,g_moduleBase+FREE_MINE_GUI_BAGGAGE_FN_RVA);
    LONG calls=InterlockedIncrement(&g_freeMineGuiNativeCalls);
    if(g_debugLog&&calls<=4)
      logSimple("FREE_MINE_TRACE: nonfree baggage transfer uses original native CALL.\r\n");
  }else{
    g_active=0;
    logSimple("FREE_MINE_ERROR: cannot emulate native baggage CALL, session disabled.\r\n");
    cs(c,RIPOFF,g_freeMineGuiBaggageHook.address+5ULL);
  }
}
