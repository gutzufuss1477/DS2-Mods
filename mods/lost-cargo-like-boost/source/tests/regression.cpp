// Runs only in this disposable process. No game process/files are touched.
#define DS2_TESTING 1
#include "../src/freight_likes_booster.cpp"
#include <stdio.h>
extern "C" DWORD WINAPI WaitForSingleObject(HANDLE,DWORD);

static int failures=0;
#define CHECK(x) do { if(!(x)){printf("FAIL line %d: %s\n",__LINE__,#x);++failures;} } while(0)
static DWORD WINAPI dormant(LPVOID){return 0;}
static bool getContext(HANDLE h,CONTEXT* c){
    memset(c,0,sizeof(*c));DWORD flags=CONTEXT_DEBUG_REGISTERS;
    memcpy(c->raw+0x30,&flags,4);return GetThreadContext(h,c)!=0;
}
static void threadSetup(){
    DWORD tid=0;HANDLE h=CreateThread(0,0,dormant,0,4,&tid);CHECK(h!=0);if(!h)return;
    g_mod=GetModuleHandleW(0);g_connTarget=(u64)(ULONG_PTR)dormant;
    CHECK(bp(tid,true));
    CONTEXT c;CHECK(getContext(h,&c));
    CHECK(cg(&c,DR0)==(u64)(ULONG_PTR)g_mod+LIKE_TARGET_RVA);
    CHECK(cg(&c,DR1)==g_connTarget);CHECK((cg(&c,DR7)&0xFF000FULL)==5);
    CHECK(bp(tid,false));CHECK(getContext(h,&c));CHECK((cg(&c,DR7)&15)==0);
    // A foreign active breakpoint must remain unchanged.
    cs(&c,DR0,0x12345678);cs(&c,DR7,1);CHECK(SetThreadContext(h,&c));
    CHECK(!bp(tid,true));CHECK(getContext(h,&c));CHECK(cg(&c,DR0)==0x12345678);
    cs(&c,DR0,0);cs(&c,DR7,0);CHECK(SetThreadContext(h,&c));
    ResumeThread(h);CHECK(WaitForSingleObject(h,5000)==WAIT_OBJECT_0);CloseHandle(h);
}
static LONG trigger(CONTEXT* c,u64 at,u64 dr){
    EXCEPTION_RECORD r={};r.ExceptionCode=EXCEPTION_SINGLE_STEP;
    EXCEPTION_POINTERS e={&r,c};cs(c,RIPOFF,at);cs(c,DR6,dr);cs(c,DR7,5);
    return veh(&e);
}
static void bonusTransaction(){
    g_mod=GetModuleHandleW(0);g_connTarget=0x12345678;g_active=1;g_workerTick=0;
    g_extraLikes=5000;clearPending();clearCandidate();
    alignas(16) u8 resource[64]={};u64 record=(u64)(ULONG_PTR)(resource+0x18);
    *(u32*)(resource+8)=200;*(u64*)(resource+0x18)=100;
    u64 caller=(u64)(ULONG_PTR)g_mod+LIKE_CALLER_RVA;
    CONTEXT c={};cs(&c,RSPOFF,(u64)(ULONG_PTR)&caller);cs(&c,R9OFF,record);
    cs(&c,RBXOFF,50);cs(&c,RCXOFF,150);cs(&c,RDIOFF,(u64)(ULONG_PTR)resource);
    cs(&c,R14OFF,(u64)(ULONG_PTR)&caller);
    u64 like=(u64)(ULONG_PTR)g_mod+LIKE_TARGET_RVA;
    CHECK(trigger(&c,like,1)==EXCEPTION_CONTINUE_EXECUTION);CHECK(cg(&c,RCXOFF)==150);
    CHECK(trigger(&c,like,1)==EXCEPTION_CONTINUE_EXECUTION);CHECK(cg(&c,RCXOFF)==5150);
    CHECK((cg(&c,EFLAGSOFF)&0x10100)==0x10000);CHECK(cg(&c,DR7)==5);
    cs(&c,RCXOFF,150);CHECK(trigger(&c,like,1)==EXCEPTION_CONTINUE_EXECUTION);
    CHECK(cg(&c,RCXOFF)==150); // no duplicate pending bonus
    *(u64*)(resource+0x18)=6000;cs(&c,RSIOFF,(u64)(ULONG_PTR)resource);
    CHECK(trigger(&c,g_connTarget,2)==EXCEPTION_CONTINUE_EXECUTION);
    CHECK(*(u32*)(resource+8)==5200);CHECK(!g_bonusArmed);
    CHECK(trigger(&c,g_connTarget,2)==EXCEPTION_CONTINUE_EXECUTION);
    CHECK(*(u32*)(resource+8)==5200);
    clearPending();clearCandidate();caller++;*(u64*)(resource+0x18)=100;cs(&c,RCXOFF,150);
    trigger(&c,like,1);trigger(&c,like,1);CHECK(cg(&c,RCXOFF)==150);CHECK(!g_bonusArmed);
    CHECK(trigger(&c,like+1,4)==EXCEPTION_CONTINUE_SEARCH);
    g_active=0;
}
static volatile LONG realHits=0;
__declspec(noinline) static u64 probe(u64 v){return v+1;}
static LONG WINAPI countHandler(EXCEPTION_POINTERS* e){
    if(e&&e->ContextRecord&&cg(e->ContextRecord,RIPOFF)==(u64)(ULONG_PTR)probe)
        InterlockedIncrement(&realHits);
    return veh(e);
}
static DWORD WINAPI runProbe(LPVOID){
    u64 v=0;for(int i=0;i<1000;i++)v=probe(v);
    return v==1000?0:1;
}
static void parallelBreakpoints(){
    // Actual CPU execution breakpoints in two disposable threads, not a mock.
    g_mod=(HMODULE)((u64)(ULONG_PTR)probe-LIKE_TARGET_RVA);g_connTarget=0;g_active=1;
    LPVOID handler=AddVectoredExceptionHandler(1,countHandler);CHECK(handler!=0);
    HANDLE threads[2]={};DWORD tids[2]={};
    for(int i=0;i<2;i++){threads[i]=CreateThread(0,0,runProbe,0,4,&tids[i]);CHECK(threads[i]!=0);CHECK(bp(tids[i],true));}
    for(int i=0;i<2;i++)ResumeThread(threads[i]);
    for(int i=0;i<2;i++){CHECK(WaitForSingleObject(threads[i],10000)==WAIT_OBJECT_0);CloseHandle(threads[i]);}
    g_active=0;RemoveVectoredExceptionHandler(handler);CHECK(realHits==2000);
}
int main(){
    threadSetup();bonusTransaction();parallelBreakpoints();
    printf("Lost Cargo regression: %s; real breakpoint hits=%d\n",failures?"FAIL":"PASS",(int)realHits);
    return failures?1:0;
}
