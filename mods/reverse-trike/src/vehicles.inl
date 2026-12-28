// DS2 1.10.89.0, no changes to vehicle type enums, resource tables, price,
// save buffers, cargo IDs, owner names, or online/shared vehicle records.
namespace identity {
struct Mark {const void* entity;addr lo,hi;};
Mark recent[256]{};
unsigned writeIndex=0;
SRWLOCK marks=SRWLOCK_INIT;
void remember(void* ent){
    if(!ent)return;
    Mark m{ent,field<addr>(ent,16),field<addr>(ent,24)};
    if(!(m.lo|m.hi))return;
    AcquireSRWLockExclusive(&marks);
    recent[writeIndex++%std::size(recent)]=m;
    ReleaseSRWLockExclusive(&marks);
}
bool recorded(const void* ent){
    const addr lo=field<addr>(ent,16),hi=field<addr>(ent,24);
    bool ok=false;
    AcquireSRWLockShared(&marks);
    for(auto& m:recent)if(m.entity==ent && m.lo==lo && m.hi==hi){ok=true;break;}
    ReleaseSRWLockShared(&marks);
    return ok;
}
}
bool isTrike(const void* entity) noexcept{
    if(!entity)return false;
    __try{
        if(field<unsigned>(entity,0x490)!=2 || field<unsigned>(entity,0x498)!=1)return false;
        if(identity::recorded(entity))return true;
        // Resolve the resource with the same checked handle used by vehicle init.
        auto handle=field<void*>(entity,0x68);
        if(!readable(handle,16) || !(field<addr>(handle,8)&(addr(1)<<59)))return false;
        auto owner=field<void*>(handle,0);
        if(!readable(owner,0x28))return false;
        return keyOffset(field<void*>(owner,0x20),view::trikeKey)!=0;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
#include "ride.inl"
namespace instance {
using Request=void*(*)(void*,const void*,Byte);
using Deliver=void(*)(void*,void*);
using Retrieve=void(*)(void*,void*,void*,Byte,void*);
using Factory=void*(*)(void*,void*,void*);
using Save=void(*)(void*,void*,void*);
Request requestGame{};
Deliver deliverGame{},collectGame{};
Retrieve retrieveGame{};
Factory factoryGame{};
Single loadGame{};
Save saveGame{};
thread_local bool paymentScope=false;
thread_local bool fromGarage=false;
thread_local const Byte* loadScope=nullptr;
std::atomic<void*> pending{};
addr manager(){
#ifdef TRIKE_TEST
    extern addr fakeManager;
    return fakeManager;
#else
    return field<addr>(reinterpret_cast<const void*>(image),0x623e628);
#endif
}
bool garageMarked(const void* row){
    return records::contains(records::garage(row,manager()));
}
// Save the mapping under each native version of the same garage row. A
// timestamp alone cannot identify the row after retrieval. DS2 first saves
// the previous row at cmd+0x28, then updates the real row under its own lock.
// Do no I/O during the native command and never match by model/slot alone.
Deliver withdrawGame{},parkGame{};
Single transferGame{};
struct Transition {
    void* row;
    addr pool;
    records::Digest previous;
};
Transition capture(void* cmd){
    if(!cmd || !records::usable.load())return {};
    auto row=field<void*>(cmd,0x20);
    const auto pool=manager();
    auto previous=records::garage(row,pool);
    if(previous==records::Digest{})return {};
    const bool addon=records::contains(previous);
    report(addon?"transition_trike":"transition_native",field<Byte>(row,0x28),
           unsigned((reinterpret_cast<addr>(row)-pool-8)/0x50));
    if(!addon)return {};
    return {row,pool,previous};
}
void carry(const Transition& t,void* cmd,Byte expected){
    if(!t.row)return;
    if(manager()!=t.pool || field<void*>(cmd,0x20)!=t.row ||
       field<Byte>(t.row,0x28)!=expected ||
       records::garage(t.row,t.pool,static_cast<Byte*>(cmd)+0x28)!=t.previous){
        report("garage_changed_unexpectedly",expected);
        return;
    }
    const auto now=records::garage(t.row,t.pool);
    const bool ok=now==t.previous || records::set(now,true);
    report(ok?"garage_continued":"garage_transition_failed",expected,unsigned(now!=t.previous));
}
void __fastcall withdraw(void* cmd,void* arg){
    const auto t=capture(cmd);
    withdrawGame(cmd,arg);
    carry(t,cmd,2);
}
void __fastcall park(void* cmd,void* arg){
    const auto t=capture(cmd);
    parkGame(cmd,arg);
    carry(t,cmd,0);
}
void __fastcall transfer(void* cmd){
    const auto t=capture(cmd);
    transferGame(cmd);
    carry(t,cmd,3);
}
bool previewStored()noexcept{
#ifdef TRIKE_TEST
    return false;
#else
    __try{
        auto screen=field<void*>(reinterpret_cast<void*>(image),0x623e620);
        if(!screen)return false;
        auto row=field<void*>(screen,0x20);
        return row && garageMarked(row);
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
#endif
}
bool ready(){
    if(!active() || !records::canBuild() || pending.load())return false;
#ifdef TRIKE_TEST
    return true;
#else
    // The icon and the vehicle have the same authenticated group.
    return menuImage()!=nullptr;
#endif
}
void pay(void* ui){
    const auto s=field<void*>(ui,0xd8);
    if(!selected(s)){payGame(ui);return;}
    if(!ready() || field<Byte>(s,0x124)==1){
        *(static_cast<Byte*>(s)+0xd3)=0;
        report("guard_no_payment",unsigned(view::seen.load()));
        return;
    }
    // DS2 drives cost, unlock, garage capacity, materials, events and undo.
    const bool prior=paymentScope;
    paymentScope=true;
    payGame(ui);
    paymentScope=prior;
    report("native_purchase_return",unsigned(pending.load()!=nullptr));
}
void noteRequest(void* request,const void* cfg,addr caller){
    if(!request)return;
    void* expected=request;
    pending.compare_exchange_strong(expected,nullptr); // address reuse
    if(caller!=0x1763783 || !paymentScope || !cfg || (field<Byte>(cfg,0)&63)!=0x12)return;
    expected=nullptr;
    if(pending.compare_exchange_strong(expected,request))report("order_trike",2);
}
void* __fastcall request(void* obj,const void* cfg,Byte option){
    const addr caller=reinterpret_cast<addr>(_ReturnAddress())-image;
    auto order=requestGame(obj,cfg,option);
    noteRequest(order,cfg,caller);
    return order;
}
void __fastcall deliver(void* order,void* context){
    void* expected=order;
    const bool tagged=order && pending.compare_exchange_strong(expected,nullptr);
    deliverGame(order,context);
    auto row=field<void*>(order,0x40);
    if(!row|| (field<Byte>(order,0x20)&63)!=0x12)return;
    const auto key=records::garage(row,manager());
    if(tagged || records::contains(key)){
        const auto ok=records::set(key,tagged);
        report(ok?(tagged?"garage_registered":"garage_native"):"invalid_registration",
               field<Byte>(row,0x28),field<Byte>(row,8)&63);
    }
}
void __fastcall collect(void* cfg,void* entity){
    const addr caller=reinterpret_cast<addr>(_ReturnAddress())-image;
    collectGame(cfg,entity);
    if((caller!=0xc1dada && caller!=0xc2123d)||!cfg||!entity)return;
    auto row=static_cast<Byte*>(cfg)-8;
    if(field<void*>(row,0x38)!=entity || (field<Byte>(cfg,0)&63)!=0x12)return;
    const auto key=records::garage(row,manager());
    const bool addon=isTrike(entity);
    if(addon || records::contains(key)){
        const bool ok=records::set(key,addon);
        report(ok?(addon?"garage_stored":"stored_native"):"garage_store_failed",field<Byte>(row,0x28));
    }
}
bool listed(void* config,void* callback,addr caller)noexcept{
    __try{
        if(!config || (field<Byte>(config,0)&63)!=0x12)return false;
        void* row=nullptr;
        if(caller==0xc1a713)row=static_cast<Byte*>(config)-8;
        else if(caller==0xc1a909 && callback)row=field<void*>(callback,8);
        if(!row || !garageMarked(row))return false;
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void deploy(addr caller,void* self,void* config,void* transform,Byte mode,void* callback){
    const bool prior=fromGarage;
    fromGarage=listed(config,callback,caller);
    if(config && (field<Byte>(config,0)&15)==2)
        report(fromGarage?"deploy_trike":"deploy_native",unsigned(caller),field<Byte>(config,0)&63);
    retrieveGame(self,config,transform,mode,callback);
    fromGarage=prior;
}
void __fastcall retrieve(void* self,void* config,void* transform,Byte mode,void* callback){
    deploy(reinterpret_cast<addr>(_ReturnAddress())-image,self,config,transform,mode,callback);
}
void __fastcall save(void* entity,void* row,void* arrays){
    const auto caller=reinterpret_cast<addr>(_ReturnAddress())-image;
    saveGame(entity,row,arrays);
    if(caller!=0x1f2977e||!isTrike(entity))return;
    const auto h=records::world(row);
    if(!records::contains(h)){
        bool ok=records::set(h,true);
        report(ok?"world_registered":"world_registration_failed",unsigned(field<addr>(row,0x50)>>56),field<Byte>(row,0x62));
    }
}
void __fastcall load(void* world){
    const auto prev=loadScope;
    loadScope=field<const Byte*>(world,0x79a0);
    loadGame(world);
    loadScope=prev;
}
bool restored(const Byte* data,const void* params)noexcept{
    if(!data||!params)return false;
    __try {
        auto n=field<unsigned short>(data,0);
        if(!n || n>4096 || !readable(data,8+size_t(n)*0xb0))return false;
        const Byte* match=nullptr;
        for(unsigned i=0;i<n;++i){
            auto p=data+8+size_t(i)*0xb0;
            if((field<addr>(p,0x50)>>56)!=13 || field<Byte>(p,0x62)!=1 ||
                field<unsigned>(p,0x2c)!=field<unsigned>(params,0x48) ||
                field<unsigned short>(p,0x60)!=field<unsigned short>(params,0x68))continue;
            bool position=true;
            for(int a=0;a<3;a++)if(double(field<float>(p,0x10+a*4))!=field<double>(params,a*8))position=false;
            if(!position)continue;
            if(match)return false; // ambiguous overlapping records retain native model
            match=p;
        }
        return match && records::contains(records::world(match));
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool shouldSwap(addr site,const void* cfg) {
    if((site!=0x1f26d6b && site!=0x1f268d9) || !cfg || !active())return false;
    if(field<unsigned>(cfg,0x40)!=2 || field<unsigned>(cfg,0x44)!=1)return false;
    if(site==0x1f26d6b)return fromGarage && field<Byte>(cfg,0x6c)==2;
    return field<Byte>(cfg,0x6c)==1 && restored(loadScope,cfg);
}
void* spawn(addr caller,void* source,void* cfg,void* guid){
    if(caller!=0x1f26d6b && caller!=0x1f268d9)return factoryGame(source,cfg,guid);
    const bool addon=shouldSwap(caller,cfg);
    auto chosen=addon?sibling(source):nullptr;
    auto entity=factoryGame(chosen?chosen:source,cfg,guid);
    if(chosen && entity)identity::remember(entity);
    if(cfg && field<unsigned>(cfg,0x40)==2)report(!entity?"creation_failed":chosen?"created_trike":addon?"creation_fallback":"created_native",
            unsigned(caller),field<unsigned>(cfg,0x44));
    return entity;
}
void* __fastcall create(void* source,void* cfg,void* guid){
    return spawn(reinterpret_cast<addr>(_ReturnAddress())-image,source,cfg,guid);
}
}
