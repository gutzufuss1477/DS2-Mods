// Offline use only. No save files or live processes.
template<class T>void put(void* p,size_t offset,T v){memcpy(static_cast<Byte*>(p)+offset,&v,sizeof(T));}
static Byte purchase[80],ordinary[80];
static unsigned payments=0;
static void* ridingEntity=nullptr;
void* mockResolve(const void*,const addr*){return ridingEntity;}
void mockPayment(void* ui){
    auto s=field<void*>(ui,0xd8);
    auto order=selected(s)?purchase:ordinary;
    order[32]=0x12;
    instance::noteRequest(order,order+32,0x1763783);
    ++payments;
}
void noDelivery(void*,void*){}
void noMotion(void*){}
unsigned sampled=0;
const void* expectedStream=nullptr;
void inspectPose(void* r,float t,void* out){
    if(field<const void*>(r,0x80)==expectedStream && t==0.25f && out==purchase)++sampled;
}
namespace fixture {
struct Modal {unsigned title=0,base=0,mask=0,done=0;bool missing=false;};
addr node(void* context,addr parent,const unsigned* hash,int index){
    if(index)return 0;
    switch(*hash){
    case 0x06103a65:return parent==1?2:0;
    case 0x5bc504fc:return parent==2?3:0;
    case 0x75d83edf:return parent==3?4:0;
    case 0x439a2d6c:return parent==1?11:0;
    case 0x370d4c27:return parent==11?12:0;
    case 0x09c4bde1:return parent==3 || parent==11?5:0;
    case 0x173b8d3d:return parent==5 && !static_cast<Modal*>(context)->missing?6:0;
    case 0x41039bc5:return parent==5?7:0;
    case 0x6a437889:return parent==5?8:0;
    case 0x336818c6:return parent==5?9:0;
    case 0x2038eb32:return parent==5?10:0;
    default:return 0;
    }
}
void make(addr* p,const char* msg,unsigned n){
    if(n==strlen(msg))*p=reinterpret_cast<addr>(msg);
}
void caption(void* ctx,addr where,addr* what){
    if(where==4 && !strcmp(reinterpret_cast<const char*>(*what),"Reverse Trike"))++static_cast<Modal*>(ctx)->title;
    if(where==12 && !strcmp(reinterpret_cast<const char*>(*what),"Reverse Trike hergestellt."))++static_cast<Modal*>(ctx)->done;
}
void release(addr* p){*p=0;}
Byte picture(void* ctx,addr where,void* asset){
    if(where==6 && asset==purchase)++static_cast<Modal*>(ctx)->base;
    return 1;
}
void flag(void* ctx,addr where,const Byte* value){
    if(where>=7 && where<=10 && *value==Byte(where==7))static_cast<Modal*>(ctx)->mask|=1u<<(where-7);
}
int testUI(){
    Modal mock{};
    Controls c{&mock,node,caption,make,release,picture,flag};
    CHECK(c.order(1,purchase)==3 && mock.title==1 && mock.base==1 && mock.mask==15);
    mock={};mock.missing=true;
    CHECK(c.order(1,purchase)==1 && mock.title==1 && !mock.base && !mock.mask);
    CHECK(c.order(0,purchase)==0 && c.order(1,nullptr)==1 && !mock.base && !mock.mask);
    mock={};
    CHECK(c.receipt(1,purchase)==3 && mock.done==1 && mock.base==1 && mock.mask==15 && !mock.title);
    mock={};
    CHECK(c.receipt(0,purchase)==0 && !mock.base && !mock.done && !mock.mask);
    CHECK(c.receipt(1,nullptr)==1 && mock.done==1 && !mock.base && !mock.mask);
    mock={};mock.missing=true;
    CHECK(c.receipt(1,purchase)==1 && mock.done==1 && !mock.base && !mock.mask);
    return 0;
}
int testReceiptSelection(){
    Byte state[0x240]{},screen[0x110]{};
    Row data[4]{};
    state[0x21]=1;put<void*>(screen,0xe0,state);
    auto& a=*rows(state);
    a={2,4,data,0};
    data[0].kind=2;data[0].recipe=screen;data[0].preset=-1;
    data[1].kind=1;data[1].recipe=screen;data[1].preset=-1;
    CHECK(append(a)==2);
    CHECK(!trikeReceipt(nullptr));
    unsigned shown=0;
    for(int i:{0,2,0,1,2,1,0}){
        a.selected=i;
        if(trikeReceipt(screen))++shown;
        CHECK(trikeReceipt(screen)==(i==2));
    }
    CHECK(shown==2);
    a.selected=2;state[0x21]=3;CHECK(!trikeReceipt(screen));
    state[0x21]=1;data[2].unused=0;CHECK(!trikeReceipt(screen));
    put<void*>(screen,0xe0,nullptr);CHECK(!trikeReceipt(screen));
    puts("OK 20 completion title and art, incomplete UI, trike, stock, truck, parts, missing marker");
    return 0;
}
void mutate(void* cmd,Byte status){
    auto p=field<Byte*>(cmd,0x20);
    memcpy(static_cast<Byte*>(cmd)+0x28,p,0x50);
    p[0x28]=status;
    put<addr>(p,0x30,field<addr>(p,0x30)+700);
    if(status==3)put<addr>(p,0,field<addr>(cmd,0x78));
}
void withdraw(void* cmd,void*){mutate(cmd,2);}
void park(void* cmd,void*){mutate(cmd,0);}
void transfer(void* cmd){mutate(cmd,3);}
void* baseBike{};
void* seenModel{};
void* makeBike(void* model,void*,void*){
    seenModel=model;return nullptr;
}
void issue(void*,void* config,void*,Byte,void*){
    // Fields written by the game immediately before it looks up the model.
    Byte setup[0x78]{};
    setup[0x40]=field<Byte>(config,0)&15;
    setup[0x44]=(field<Byte>(config,0)>>4)&3;
    setup[0x6c]=2;
    instance::spawn(0x1f26d6b,baseBike,setup,nullptr);
}
int testModels(Byte* first,Byte* second){
    auto h=static_cast<Byte*>(VirtualAlloc(nullptr,0x20000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    CHECK(h);
    auto table=reinterpret_cast<void**>(h+0x100);
    put<unsigned>(h,0x40,5745);put<unsigned>(h,0x44,5745);
    put<void**>(h,0x48,table);put<unsigned>(h,0x64,24083);
    baseBike=table[2]=h+0x10000;table[5721]=h+0x10400;
    memcpy(h+0x10010,view::bikeKey,16);memcpy(h+0x10410,view::trikeKey,16);
    instance::retrieveGame=issue;instance::factoryGame=makeBike;
    for(auto p:{first,second,first,second}){
        seenModel=nullptr;
        instance::deploy(0xc1a713,nullptr,p+8,nullptr,0,nullptr);
        CHECK(seenModel==table[p==first?5721:2] && !instance::fromGarage);
    }
    instance::deploy(0xabcdef,nullptr,first+8,nullptr,0,nullptr);
    CHECK(seenModel==baseBike);
    h[0x10410]^=1;seenModel=nullptr;
    instance::deploy(0xc1a713,nullptr,first+8,nullptr,0,nullptr);
    CHECK(seenModel==baseBike);
    instance::retrieveGame=nullptr;instance::factoryGame=nullptr;
    baseBike=seenModel=nullptr;
    CHECK(VirtualFree(h,0,MEM_RELEASE));
    return 0;
}
int testRetrieval(Byte* first,Byte* second,Byte* other,const wchar_t* path,Byte* params){
    Byte cmd[0x80]{};
    instance::withdrawGame=withdraw;instance::parkGame=park;instance::transferGame=transfer;
    const auto oldKey=records::garage(first,instance::manager());
    CHECK(instance::garageMarked(first)&&!instance::garageMarked(second));
    Byte oldRow[0x50];memcpy(oldRow,first,sizeof(oldRow));
    params[0x6c]=2;
    for(auto p:{first,second,other}){
        put<void*>(cmd,0x20,p);
        instance::withdraw(cmd,nullptr);
        const bool extra=p==first;
        CHECK(field<addr>(p,0x30)==998700 && p[0x28]==2);
        if(p==first)CHECK(testModels(first,second)==0);
        CHECK(instance::listed(p+8,nullptr,0xc1a713)==extra);
        CHECK(instance::listed(p+8,cmd+0x18,0xc1a909)==extra);
        instance::fromGarage=instance::listed(p+8,nullptr,0xc1a713);
        CHECK(instance::shouldSwap(0x1f26d6b,params)==extra);
        instance::fromGarage=false;
        CHECK(!instance::shouldSwap(0x1f26d6b,params));
        instance::park(cmd,nullptr);
        CHECK(p[0x28]==0 && instance::garageMarked(p)==extra);
        put<addr>(cmd,0x78,0x5566778899ull);
        instance::transfer(cmd);
        CHECK(p[0x28]==3 && instance::garageMarked(p)==extra);
        instance::withdraw(cmd,nullptr);
        CHECK(instance::listed(p+8,nullptr,0xc1a713)==extra);
    }
    CHECK(records::contains(oldKey) && oldKey!=records::garage(first,instance::manager()));
    records::usable=false;CloseHandle(records::lease);records::book.header={};
    CHECK(records::load(path));records::usable=true;
    CHECK(instance::listed(first+8,nullptr,0xc1a713) && !instance::garageMarked(second));
    CHECK(!instance::garageMarked(other));
    CHECK(testModels(first,second)==0);
    // A changed command, inconsistent backup or recycled slot must never carry a tag.
    put<void*>(cmd,0x20,first);
    auto snapshot=instance::capture(cmd);
    park(cmd,nullptr);
    cmd[0x28+0x30]^=1;
    instance::carry(snapshot,cmd,0);
    CHECK(!instance::garageMarked(first));
    memcpy(first,oldRow,sizeof(oldRow));
    CHECK(instance::garageMarked(first));
    snapshot=instance::capture(cmd);
    park(cmd,nullptr);
    // Use a new time. Replaying the exact old slot/terminal/time is a saved snapshot.
    put<addr>(first,0x30,3100204);
    put<void*>(cmd,0x20,second);
    instance::carry(snapshot,cmd,0);
    CHECK(!instance::garageMarked(first)&&!instance::garageMarked(second));
    memcpy(first,oldRow,sizeof(oldRow));first[8]=0x22;
    put<void*>(cmd,0x20,first);instance::withdraw(cmd,nullptr);
    CHECK(!instance::garageMarked(first));
    memcpy(first,oldRow,sizeof(oldRow));
    CHECK(instance::garageMarked(first));
    puts("OK 19 modal title and artwork, changing garage keys, native bike, move, reload, stale snapshot, slot reuse");
    return 0;
}
}
int flowTest(){
    CHECK(fixture::testUI()==0);
    CHECK(fixture::testReceiptSelection()==0);
    wchar_t dir[1024],filePath[1024];
    CHECK(GetTempPathW(1024,dir));
    CHECK(swprintf_s(filePath,L"%sDS2-Trike-test-%lu-%llu.data",dir,GetCurrentProcessId(),GetTickCount64())>0);
    CHECK(GetFileAttributesW(filePath)==INVALID_FILE_ATTRIBUTES);
    CHECK(records::load(filePath));
    records::usable=true;enabled=true;view::failed=false;view::seen=15;
    Byte menu[0x240]{},ui[0x140]{},pool[8+0x50*4]{};
    Row test[6]{};
    menu[0x21]=1;
    auto& a=*rows(menu);a={2,5,test,0};
    test[0].kind=2;test[0].recipe=ui;test[0].preset=-1;
    test[1].kind=1;test[1].recipe=ui;test[1].preset=-1;
    put<void*>(ui,0xd8,menu);
    CHECK(append(a)==2);
    payGame=mockPayment;
    instance::fakeManager=reinterpret_cast<addr>(pool);
    instance::deliverGame=noDelivery;
    auto first=pool+8, second=first+0x50, other=second+0x50;
    for(auto p:{first,second,other}){
        put<addr>(p,0,0x0011223344556677ull);put<addr>(p,0x30,998000);
        p[8]=0x12;p[0x28]=0;
    }
    a.selected=2;menu[0x124]=1;payment(ui);CHECK(!payments);
    menu[0x124]=0;view::failed=true;payment(ui);CHECK(!payments);
    view::failed=false;payment(ui);
    CHECK(payments==1 && instance::pending==purchase);
    a.selected=0;payment(ui);
    CHECK(payments==2 && instance::pending==purchase);
    put<void*>(ordinary,64,second);put<void*>(purchase,64,first);
    // Complete the original first, then the addon. Selection is already changed.
    instance::deliver(ordinary,ui);
    CHECK(!instance::garageMarked(second) && !instance::garageMarked(first));
    instance::deliver(purchase,ui);
    CHECK(instance::garageMarked(first) && !instance::garageMarked(second) && !instance::pending);
    CHECK(instance::listed(first+8,nullptr,0xc1a713));
    CHECK(!instance::listed(second+8,nullptr,0xc1a713));
    CHECK(!instance::listed(first+8,nullptr,0xad5fba));
    first[8]=0x22;CHECK(!instance::garageMarked(first));first[8]=0x12;
    first[0x30]^=4;CHECK(!instance::garageMarked(first));first[0x30]^=4;
    Byte params[0x78]{};
    params[0x40]=2;params[0x44]=1;params[0x6c]=2;
    instance::fromGarage=true;
    CHECK(instance::shouldSwap(0x1f26d6b,params));
    CHECK(!instance::shouldSwap(0x1f39bb1,params));
    params[0x44]=2;CHECK(!instance::shouldSwap(0x1f26d6b,params));
    params[0x44]=1;params[0x40]=1;CHECK(!instance::shouldSwap(0x1f26d6b,params));
    params[0x40]=2;instance::fromGarage=false;
    CHECK(!instance::shouldSwap(0x1f26d6b,params));
    Byte ent[0x500]{},native[0x500]{},truck[0x500]{},ride[0x480]{},eq[0xb60]{};
    Byte resource[0x90]{};
    const addr id=0x0d00020000000001ull;
    for(auto v:{ent,native,truck}){
        put<addr>(v,0x320,id);
        v[0x490]=2;v[0x498]=1;v[0x10]=6;
    }
    truck[0x490]=1;
    identity::remember(ent);
    CHECK(isTrike(ent)&&!isTrike(native)&&!isTrike(truck));
    ent[0x10]^=1;CHECK(!isTrike(ent));ent[0x10]^=1;
    put<void*>(ride,0x30,ui);put<void*>(ride,0x98,eq);put<void*>(eq,0xb50,ui);
    put<addr>(ride,0x220,id);
    sampleGame=inspectPose;resolveRide=mockResolve;exitGame=noMotion;
    for(auto v:{native,ent,truck,ent,native}){
        ridingEntity=v;ride[0x2a0]=v[0x490];
        CHECK(handoffDecision(ride,0,mount)==(v==ent));
        for(auto& clip:clips){
            put<unsigned>(resource,0x78,clip.length);
            put<const void*>(resource,0x80,native);
            memcpy(resource+16,clip.uuid,16);
            expectedStream=v==ent?static_cast<const void*>(clip.stream):static_cast<const void*>(native);
            samplePose(resource,.25f,purchase);
            CHECK(field<void*>(resource,0x80)==native);
        }
        finishRide(ride);CHECK(vehicle==0);
    }
    CHECK(sampled==210);
    Byte data[8+0xb0*2]{};auto row=data+8;
    data[0]=2;put<addr>(row,0x50,id);row[0x62]=1;
    for(int j=0;j<3;++j){
        const float v=123.125f+float(j);
        put<float>(row,0x10+j*4,v);put<double>(params,j*8,double(v));
    }
    params[0x6c]=1;params[0x48]=row[0x2c]=41;row[0x60]=params[0x68]=50;
    memcpy(row+0xb0,row,0xb0);row[0xb0+0x50]=5;
    instance::loadScope=data;
    CHECK(!instance::shouldSwap(0x1f268d9,params));
    Byte copy[0xb0];memcpy(copy,row,sizeof(copy));
    CHECK(records::set(records::world(row),true));
    CHECK(!memcmp(copy,row,sizeof(copy)));
    CHECK(!instance::shouldSwap(0x1f268d9,params)); // same position: ambiguous
    put<float>(row+0xb0,0x10,33.5f);
    CHECK(instance::shouldSwap(0x1f268d9,params));
    row[0x50]^=1;CHECK(!instance::shouldSwap(0x1f268d9,params));row[0x50]^=1;
    row[0x62]=2;CHECK(!instance::shouldSwap(0x1f268d9,params));row[0x62]=1;
    records::usable=false;CloseHandle(records::lease);records::book.header={};
    CHECK(!instance::shouldSwap(0x1f268d9,params));
    CHECK(records::load(filePath));records::usable=true;
    CHECK(records::book.header.count==2 && instance::garageMarked(first) && !instance::garageMarked(second));
    CHECK(instance::shouldSwap(0x1f268d9,params));
    CHECK(records::set(records::world(row),true) && records::book.header.count==2);
    CHECK(fixture::testRetrieval(first,second,other,filePath,params)==0);
    CHECK(records::set(records::garage(first,instance::fakeManager),false));
    CHECK(!instance::garageMarked(first));
    records::usable=false;CloseHandle(records::lease);
    FILE* f{};CHECK(!_wfopen_s(&f,filePath,L"rb+") && f);CHECK(fseek(f,52,SEEK_SET)==0);
    int x=fgetc(f);CHECK(x!=EOF);CHECK(fseek(f,52,SEEK_SET)==0);
    fputc(x^1,f);fclose(f);
    CHECK(!records::load(filePath));CloseHandle(records::lease);CHECK(DeleteFileW(filePath));
    instance::loadScope=nullptr;view::seen=0;enabled=false;selection=nullptr;
    puts("OK 2 orders, 210 clip decisions, shared bike, truck, world and garage reload, ambiguous and broken metadata");
    return 0;
}
