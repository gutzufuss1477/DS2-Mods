// Infrastructure One Unit: 1.1.1-free-dev9, Steam DS2.exe v1.10.89.0.
//
// CONFIRMED SOURCE of each one-crystal loss in preceding free modes:
// FUN_141536800, GUI mode 9, before any mining command or cargo processing:
//
// DAT_14623EA40+0x48118 = (int)menu[0x88] - (int)menu[0x8c]
// DAT_14623EA40+0x4811C = (int)menu[0x8c]
//
// Later FUN_1411F0E10 reads the first global and calls FUN_140E9D7E0
// from RVA 0x11F1A72, explaining observed CRYSTAL_EVENT amount=23043.
//
// RVA 0x1536CF5 (bytes 89 81 18 81 04 00) is the sole CASE-9 store.
// The engine has ALREADY computed EAX = menu owned - selected.
// Only for verified free-mode mining we change this ONE store to the
// original owned crystals. We must NOT modify the GUI selection, the
// positive internal mine production step, the player's actual type-3
// wallet, or any generic inventory/wallet routine.
//
// Native instruction: MOV DWORD PTR [RCX+0x48118],EAX. It does not set
// any flags or affect general-purpose registers.
static void handleFreeMineLedgerStore(CONTEXT*c){
  const u64 globals=cg(c,RCXOFF);
  const u64 menu=cg(c,RSIOFF);
  const u32 native=(u32)cg(c,RAXOFF);
  i32 selection=-1,total=-1;
  u8 mode=0;
  u64 world=0;
  u32 chosen=native;
  bool targetOk=g_active&&g_mineProductionFree&&g_mineCrystalCost==1&&
    rd(g_moduleBase+DS2_GAME_STATE_PTR_RVA,&world,8)&&world==globals&&
    rd(menu+0xc30ULL,&mode,1)&&mode==9&&
    rd(menu+0x88ULL,&total,4)&&rd(menu+0x8cULL,&selection,4);
  if(targetOk&&selection==1&&total>=0&&total<=MAX_VALUE&&
     native==(u32)(total-selection)){
    chosen=(u32)total;
    LONG hit=InterlockedIncrement(&g_freeMineLedgerPreserved);
    if(g_debugLog&&hit<=10){
      char msg[224];DWORD n=0;
      n=appendText(msg,n,sizeof(msg),"FREE_MINE_LEDGER: prevented crystal subtraction at case9. original=");
      n=appendU32(msg,n,sizeof(msg),native);
      n=appendText(msg,n,sizeof(msg)," preserved=");
      n=appendU32(msg,n,sizeof(msg),chosen);
      n=appendText(msg,n,sizeof(msg)," selected=");
      n=appendU32(msg,n,sizeof(msg),(u32)selection);
      if(n+2<sizeof(msg)){msg[n++]='\r';msg[n++]='\n';}
      logRaw(msg,n);
    }
  }else{
    LONG hit=InterlockedIncrement(&g_freeMineLedgerGuardRejected);
    if(g_debugLog&&hit<=5){
      char msg[214];DWORD n=0;
      n=appendText(msg,n,sizeof(msg),"FREE_MINE_LEDGER_TRACE: original write used; mode=");
      n=appendU32(msg,n,sizeof(msg),(u32)mode);
      n=appendText(msg,n,sizeof(msg)," selection=");
      n=appendU32(msg,n,sizeof(msg),(u32)selection);
      n=appendText(msg,n,sizeof(msg)," base=");
      n=appendU32(msg,n,sizeof(msg),(u32)total);
      n=appendText(msg,n,sizeof(msg)," computed=");
      n=appendU32(msg,n,sizeof(msg),native);
      if(n+2<sizeof(msg)){msg[n++]='\r';msg[n++]='\n';}
      logRaw(msg,n);
    }
  }
  if(!wr32(globals+0x48118ULL,(i32)chosen)){
    g_active=0;
    logSimple("FREE_MINE_LEDGER_ERROR: cannot emulate case9 crystal ledger store.\r\n");
  }
  cs(c,RIPOFF,g_freeMineLedgerHook.address+6ULL);
}
