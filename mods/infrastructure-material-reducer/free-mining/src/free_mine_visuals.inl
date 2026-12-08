// Infrastructure One Unit 1.1.1-free-dev10 -- Steam DS2.exe v1.10.89.0
//
// Visible cost strings and the wallet-zero picker clamp are distinct from
// the native mine-production cost, which MUST remain positive 1.
// Four selected/required formatting sites are in mining menu mode 9 ONLY.
// Each original instruction is MOV R9D,ESI or MOV R9D,EBX. The R9 argument
// feeds an integer formatter. Override it with zero solely for free mode;
// do NOT edit native ratios/denominators/progress bars or the owned wallet.
//
// The picker cap function FUN_141535240 does:
//   CMP EAX,ECX           (EAX = wallet owned, ECX = natural mine capacity)
//   CMOVL ECX,EAX         (wallet clamp; does NOT touch EFLAGS)
//   MOV [RSI+0x90],ECX   (per-menu maximum quantity)
// Only bypass the WALLET clamp if the wallet is zero and natural capacity
// is positive for a validated mode-9 menu. Keep native capacity=0 as zero.
static void handleFreeMineTextCounter(CONTEXT*c,HookPoint*h,u32 index){
  if(!h||index>=4)return;
  u64 viewController=cg(c,R13OFF),menu=0;u8 mode=0;
  bool freeMode=g_active&&g_mineProductionFree&&g_mineCrystalCost==1&&
     rd(viewController+0xE0ULL,&menu,8)&&
     rd(menu+0xC30ULL,&mode,1)&&mode==9;
  // Exact original register operands of the four MOV R9D,... instructions.
  u32 nativeValue=(u32)cg(c,(index<2)?RSIOFF:RBXOFF);
  cs(c,R9OFF,(u64)(freeMode?0U:nativeValue));
  cs(c,RIPOFF,h->address+3ULL);
  if(freeMode){
    LONG hits=InterlockedIncrement(&g_freeMineFormatZeroHits);
    if(g_debugLog&&hits<=4){
      char log[165];DWORD n=0;
      n=appendText(log,n,sizeof(log),"FREE_MINE_UI: display counter=");
      n=appendU32(log,n,sizeof(log),index+1U);
      n=appendText(log,n,sizeof(log)," native=");
      n=appendU32(log,n,sizeof(log),nativeValue);
      n=appendText(log,n,sizeof(log)," shown=0 (internal step unchanged)");
      if(n+2<sizeof(log)){log[n++]='\r';log[n++]='\n';}
      logRaw(log,n);
    }
  }
}
static void handleFreeMineZeroWalletCap(CONTEXT*c){
  u64 menu=cg(c,RSIOFF);
  i32 owned=(i32)(u32)cg(c,RAXOFF);
  i32 naturalCapacity=(i32)(u32)cg(c,RCXOFF);
  // Emulate native signed CMOVL ECX,EAX, leaving EFLAGS intact.
  i32 limit=owned<naturalCapacity?owned:naturalCapacity;
  u8 mode=0;i32 verifiedOwned=-1;
  bool isFreeMine=g_active&&g_mineProductionFree&&g_mineCrystalCost==1&&
      rd(menu+0xC30ULL,&mode,1)&&mode==9&&
      rd(menu+0x88ULL,&verifiedOwned,4)&&verifiedOwned==0&&owned==0;
  if(isFreeMine&&naturalCapacity>0&&naturalCapacity<=MAX_VALUE){
    // A zero-wallet user can select a single INTERNAL processing unit.
    // GUI validation/commit keeps actual wallet at 0. The one-unit
    // budget exists only briefly inside the native mine controller lock.
    limit=1;
    LONG hits=InterlockedIncrement(&g_freeMineMaxZeroHits);
    if(g_debugLog&&hits<=10){
      char log[144];DWORD n=0;
      n=appendText(log,n,sizeof(log),"FREE_MINE_ZERO_WALLET: picker max=1 native_capacity=");
      n=appendU32(log,n,sizeof(log),(u32)naturalCapacity);
      if(n+2<sizeof(log)){log[n++]='\r';log[n++]='\n';}
      logRaw(log,n);
    }
  }else if(isFreeMine&&naturalCapacity<=0){
    LONG hits=InterlockedIncrement(&g_freeMineNativeLimitHits);
    if(g_debugLog&&hits<=3)
      logSimple("FREE_MINE_ZERO_WALLET: native mine capacity not positive; picker remains disabled.\r\n");
  }
  cs(c,RCXOFF,(u64)(u32)limit);
  cs(c,RIPOFF,g_freeMineMaxHook.address+3ULL);
}
