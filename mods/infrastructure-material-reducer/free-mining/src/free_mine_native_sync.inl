// Steam DS2.exe v1.10.89.0, free-dev8 diagnostic prototype.
// Native ConstructionChargeBaggageCommand::Fix always reaches a shared
// baggage synchronizer at RVA 0x12B0C46 (CALL FUN_141193490) even when
// the MiningCommand material contribution array is zero. This can account
// for one deducted player crystal after an otherwise free mine request.
//
// For dev8 the original free-dev7 mining OnCharge path stays skipped;
// instead the validated DSMiningMachineContentInfo stage queues a pending
// one-batch tick on its DSMiningMachine owner. This hook skips the *one*
// post-command baggage-sync call tied to the same exact command and thread,
// then consumes the one-shot token. All other construction/repair/ordinary
// cargo calls run the original routine, emulated by the native CALL ABI.
static void handleFreeMineNativeSync(CONTEXT*c){
  u64 cmd=cg(c,R12OFF);
  bool eligible=false;
  if(g_active&&g_mineProductionFree&&g_mineCrystalCost==1&&
     InterlockedCompareExchange(&g_freeMineNativeSyncToken,1,1)==1&&
     (DWORD)InterlockedCompareExchange(&g_freeMinePendingThread,0,0)==GetCurrentThreadId()&&
     cmd==g_freeMinePendingCommand){
    u64 vt=0; i32 cargo=-1;u8 mode=0;
    eligible=rd(cmd,&vt,8)&&vt==g_moduleBase+MINE_COMMAND_VTABLE_RVA&&
             rd(cmd+0x28ULL,&cargo,4)&&cargo==0&&
             rd(cmd+0x2cULL,&mode,1)&&mode==1;
  }
  if(eligible&&InterlockedCompareExchange(&g_freeMineNativeSyncToken,0,1)==1){
    LONG hit=InterlockedIncrement(&g_freeMineNativeSyncSkipped);
    if(g_debugLog&&hit<=16)
      logSimple("FREE_MINE: skipped native player cargo sync for event-free mine command.\r\n");
    cs(c,RIPOFF,g_freeMineNativeSyncHook.address+5ULL);
    return;
  }

  // Unrelated or unrecognized transactions retain their exact original
  // CALL semantics: original 5-byte return address, unmodified RCX, RDX,
  // flags and other registers, and the original native sync callee.
  u64 rsp=cg(c,RSPOFF);
  if(rsp>=0x10008ULL&&regionOk(rsp-8ULL,8ULL,true)){
    *(volatile u64*)(ULONG_PTR)(rsp-8ULL)=g_freeMineNativeSyncHook.address+5ULL;
    cs(c,RSPOFF,rsp-8ULL);
    cs(c,RIPOFF,g_moduleBase+FREE_MINE_NATIVE_CARGO_SYNC_FN_RVA);
    LONG hit=InterlockedIncrement(&g_freeMineNativeSyncDefault);
    if(g_debugLog&&hit<=6)
      logSimple("FREE_MINE_TRACE: other cargo sync passed to native handler.\r\n");
  }else{
    g_active=0;
    logSimple("FREE_MINE_ERROR: unable to emulate original native cargo CALL.\r\n");
    cs(c,RIPOFF,g_freeMineNativeSyncHook.address+5ULL);
  }
}
