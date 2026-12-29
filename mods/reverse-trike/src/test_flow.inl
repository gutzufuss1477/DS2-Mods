// Offline use only. No save files or live processes.
template<class T>void put(void* p,size_t offset,T v){memcpy(static_cast<Byte*>(p)+offset,&v,sizeof(T));}
static Byte purchase[80],ordinary[80];
static unsigned payments=0;
static void* ridingEntity=nullptr;
void* mockResolve(const void*,const addr*){return ridingEntity;}
void mockPayment(void* ui){
    auto s=field<void*>(ui,0xd8);
    const bool car=selected(s,carMarker);
    auto order=(selected(s)||selected(s,transporterMarker)||car)?purchase:ordinary;
    order[32]=car||rows(s)->selected==1?0x11:0x12;
    instance::noteRequest(order,order+32,0x1763783);
    ++payments;
}
void noDelivery(void*,void*){}
void noMotion(void*){}
unsigned sampled=0;
const void* expectedStream=nullptr;
float expectedTime=.25f;
void inspectPose(void* r,float t,void* out){
    if(field<const void*>(r,0x80)==expectedStream && t==expectedTime && out==purchase)++sampled;
}
namespace fixture {
struct Modal {unsigned title=0,base=0,mask=0,done=0;bool missing=false;unsigned row=0,detail=0,desc=0;};
addr node(void* context,addr parent,const unsigned* hash,int index){
    if(*hash==0x678889e4)return parent==1&&index==4?20:0;
    if(index)return 0;
    switch(*hash){
    case 0x59754b20:return parent==20?21:0;
    case 0x02a2749e:return parent==1?11:0;
    case 0x6e6375e9:return parent==11?22:0;
    case 0x5460df6e:return parent==11?23:0;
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
    const auto name=reinterpret_cast<const char*>(*what);
    const unsigned kind=!strcmp(name,"Roadster")?3u:!strcmp(name,"Reverse Trike")?1u:!strcmp(name,"Reverse Trike: Transporter")?2u:0u;
    if(where==21)static_cast<Modal*>(ctx)->row=kind;
    if(where==22)static_cast<Modal*>(ctx)->detail=kind;
    if(where==23)static_cast<Modal*>(ctx)->desc=strstr(name,menuText::german?"Sportwagen":"sports car")?3u:
        strstr(name,menuText::german?"Ladefläche":"rear carrier")?2u:
        strstr(name,menuText::german?"Rucksack":"backpack")?1u:0u;
    if(where==4&&!strcmp(name,"Roadster"))static_cast<Modal*>(ctx)->title+=3;
    if(where==12&&!strcmp(name,menuText::german?"Roadster hergestellt.":"Roadster fabricated."))static_cast<Modal*>(ctx)->done+=3;
    if(where==4 && !strcmp(reinterpret_cast<const char*>(*what),"Reverse Trike: Transporter"))static_cast<Modal*>(ctx)->title+=2;
    if(where==12 && !strcmp(reinterpret_cast<const char*>(*what),menuText::german?"Reverse Trike: Transporter hergestellt.":"Reverse Trike: Transporter fabricated."))static_cast<Modal*>(ctx)->done+=2;
    if(where==4 && !strcmp(reinterpret_cast<const char*>(*what),"Reverse Trike"))++static_cast<Modal*>(ctx)->title;
    if(where==12 && !strcmp(reinterpret_cast<const char*>(*what),menuText::german?"Reverse Trike hergestellt.":"Reverse Trike fabricated."))++static_cast<Modal*>(ctx)->done;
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
    for(auto k:{1u,2u,3u}){
        mock={};
        CHECK(storedUI::labelRow(c,1,4,k) && mock.row==k);
        CHECK(storedUI::details(c,1,k,purchase)==7 && mock.detail==k && mock.desc==k);
        CHECK(mock.mask==15 && mock.base==1);
        CHECK(!storedUI::labelRow(c,1,4,0)&&!storedUI::details(c,1,0,purchase)&&mock.base==1);
    }
    mock={};
    CHECK(c.order(1,purchase,false,true)==3 && mock.title==3 && mock.mask==15);
    CHECK(c.receipt(1,purchase,false,true)==3 && mock.done==3 && mock.base==2);
    mock={};
    CHECK(c.order(1,purchase,true)==3 && mock.title==2 && mock.mask==15);
    CHECK(c.receipt(1,purchase,true)==3 && mock.done==2 && mock.base==2);
    mock={};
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
    for(int i:{0,2,3,0,1,3,2,1,0}){
        a.selected=i;
        if(trikeReceipt(screen))++shown;
        CHECK(trikeReceipt(screen)==(i==2||i==3));
    }
    CHECK(shown==4);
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
int testModels(Byte* first,Byte* second,bool tx=false,bool car=false){
    auto h=static_cast<Byte*>(VirtualAlloc(nullptr,0x20000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    CHECK(h);
    auto table=reinterpret_cast<void**>(h+0x100);
    put<unsigned>(h,0x40,5751);put<unsigned>(h,0x44,5751);
    put<void**>(h,0x48,table);put<unsigned>(h,0x64,24083);
    table[5744]=h+0x10800;memcpy(h+0x10810,view::hitcKey,16);
    baseBike=table[2]=h+0x10000;table[5721]=h+0x10400;
    memcpy(h+0x10010,view::bikeKey,16);memcpy(h+0x10410,view::trikeKey,16);
    if(car){
        baseBike=table[3]=h+0x11000;table[5749]=h+0x11400;
        put<addr>(h,0x11000,42);put<addr>(h,0x11400,42);
        memcpy(h+0x11010,view::truckKey,16);memcpy(h+0x11410,view::roadKey,16);
    }
    instance::retrieveGame=issue;instance::factoryGame=makeBike;
    for(auto p:{first,second,first,second}){
        seenModel=nullptr;
        instance::deploy(0xc1a713,nullptr,p+8,nullptr,0,nullptr);
        CHECK(seenModel==table[p==first?(car?5749:tx?5744:5721):(car?3:2)] && !instance::fromCar && !instance::fromGarage && !instance::fromTransport);
    }
    instance::deploy(0xabcdef,nullptr,first+8,nullptr,0,nullptr);
    CHECK(seenModel==baseBike);
    h[car?0x11410:tx?0x10810:0x10410]^=1;seenModel=nullptr;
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
    const bool initial=menuText::german;
    CHECK(!menuText::selectGerman(ERROR_FILE_NOT_FOUND,4));
    CHECK(!menuText::selectGerman(ERROR_ACCESS_DENIED,4));
    for(DWORD value:{0u,1u,2u,4u,16u,27u,0xffffffffu}){
        menuText::german=menuText::selectGerman(ERROR_SUCCESS,value);
        CHECK(menuText::german==(value==4));
        CHECK(fixture::testUI()==0);
        CHECK(!*menuText::description(0) && !*menuText::receipt(4));
    }
    menuText::german=initial;
    puts("OK DE and EN storage and receipts, all 3 vehicles, missing, invalid and unsupported language fallback");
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
    a.selected=3;menu[0x124]=1;payment(ui);CHECK(!payments && !instance::pending);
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
    using records::Kind;
    const auto normal=records::world(row);
    const auto otherWorld=records::world(row+0xb0);
    const auto garageKey=records::garage(first,instance::fakeManager);
    CHECK(garageKey!=records::Digest{} && normal!=otherWorld);
    CHECK(records::variant(normal)==Kind::Standard && records::variant(otherWorld)==Kind::Stock);
    a.selected=3;menu[0x124]=0;updateSelection(menu);
    CHECK(wantedModel(0)==2 && !gate(ui));
    Byte templateBikeId=2,truckId=1;
    displayed=1;
    CHECK(refreshForVariant(0xc20bf8,&templateBikeId,&truckId));
    CHECK(refreshForVariant(0xdf4619,&truckId,&templateBikeId));
    CHECK(refreshForVariant(0xdf465d,&truckId,&templateBikeId));
    CHECK(!refreshForVariant(0xc20bf8,&truckId,&templateBikeId));
    displayed=2;CHECK(!refreshForVariant(0xc20bf8,&templateBikeId,&templateBikeId));
    payment(ui);
    CHECK(payments==3 && instance::pending==purchase && instance::pendingTx);
    a.selected=2;updateSelection(menu);
    CHECK(wantedModel(0)==1 && gate(ui));
    CHECK(refreshForVariant(0xc20bf8,&templateBikeId,&templateBikeId));displayed=0;
    a.selected=0;payment(ui);
    CHECK(payments==4 && instance::pending==purchase);
    instance::deliver(ordinary,ui);
    CHECK(!instance::garageMarked(second));
    instance::deliver(purchase,ui);
    CHECK(!instance::pending && !instance::pendingTx);
    CHECK(records::variant(garageKey)==Kind::Transporter);
    Byte slot[0x30]{};
    put<void*>(slot,0,first);CHECK(!storedUI::model(slot));
    slot[0x1c]=3;CHECK(storedUI::model(slot)==2);
    put<void*>(slot,0,second);CHECK(!storedUI::model(slot));
    puts("OK switching identical DS2 recipes in both directions, stored titles, panel and images");
    CHECK(fixture::testModels(first,second,true)==0);
    bool tx=false;identity::remember(ent,true);
    CHECK(isTrike(ent,&tx)&&tx&&!isTrike(native));
    identity::remember(ent,false);CHECK(isTrike(ent,&tx)&&!tx);
    CHECK(records::setVariant(otherWorld,Kind::Transporter));
    CHECK(!records::contains(garageKey)&&!records::contains(otherWorld));
    CHECK(!records::setVariant({},Kind::Transporter));
    CHECK(records::variant({})==Kind::Stock);
    Byte op[0x98]{};
    put<void*>(op,0x20,first);
    auto transition=instance::capture(op);
    CHECK(transition.kind==Kind::Transporter);
    memcpy(op+0x28,first,0x50);first[0x28]=2;
    put<addr>(first,0x30,123456789);
    instance::carry(transition,op,2);
    const auto moved=records::garage(first,instance::fakeManager);
    CHECK(moved!=garageKey && records::variant(moved)==Kind::Transporter);
    records::usable=false;CloseHandle(records::lease);records::book.header={};
    CHECK(records::load(filePath));records::usable=true;
    CHECK(records::variant(normal)==Kind::Standard && records::variant(otherWorld)==Kind::Transporter);
    CHECK(records::variant(moved)==Kind::Transporter && records::variant(garageKey)==Kind::Transporter);
    CHECK(fixture::testModels(first,second,true)==0);
    CHECK(instance::restored(data,params,&tx)&&!tx);
    put<double>(params,0,33.5);
    CHECK(instance::restored(data,params,&tx)&&tx);
    put<double>(params,0,123.125);
    selection=nullptr;
    CHECK(records::setVariant(moved,Kind::Standard) && records::variant(moved)==Kind::Standard);
    CHECK(records::set(moved,false)&&records::variant(moved)==Kind::Stock);
    CHECK(records::variant(garageKey)==Kind::Transporter);
    CHECK(!memcmp(copy,row,sizeof(copy)));
    CHECK(appendRoadster(a,2));a.selected=4;updateSelection(menu);
    put<void*>(ui,0xe0,menu);
    CHECK(trikeReceipt(ui)&&wantRoad(0)&&!gate(ui));
    first[8]=second[8]=0x11;
    CHECK(!instance::garageMarked(first)&&!instance::carMarked(first));
    menu[0x124]=1;payment(ui);CHECK(payments==4&&!instance::pending);
    menu[0x124]=0;payment(ui);
    CHECK(payments==5&&instance::pendingCar&&instance::pending==purchase&&gate(ui));
    a.selected=1;payment(ui);CHECK(payments==6&&instance::pending==purchase);
    instance::deliver(ordinary,ui);instance::deliver(purchase,ui);
    CHECK(!instance::pending&&!instance::pendingCar&&instance::carMarked(first)&&!instance::carMarked(second));
    put<void*>(slot,0,first);CHECK(storedUI::model(slot)==3);
    actionGame=[](int,void*)->Byte{return 1;};
    for(int k=0;k<=12;++k)CHECK(availability(k,slot)==(k==2?2:1));
    put<void*>(slot,0,second);CHECK(availability(2,slot)==1);
    put<void*>(slot,0,first);actionGame=nullptr;
    CHECK(fixture::testModels(first,second,false,true)==0);
    CHECK(!isRoadster(truck));
    ridingEntity=truck;ride[0x2a0]=1;
    CHECK(vehicleType(ride)==1);
    identity::remember(truck,false,true);
    CHECK(vehicleType(ride)==4);
    for(unsigned kind:{1u,4u}){
        vehicle=kind;
        for(auto& clip:carClips){
            put<unsigned>(resource,0x78,clip.length);
            put<const void*>(resource,0x80,native);
            memcpy(resource+16,clip.uuid,16);
            expectedStream=kind==4?static_cast<const void*>(clip.stream):static_cast<const void*>(native);
            samplePose(resource,.25f,purchase);
            CHECK(field<void*>(resource,0x80)==native && field<unsigned>(resource,0x78)==clip.length);
        }
        finishRide(ride);
    }
    CHECK(sampled==210+2*std::size(carClips));
    puts("OK Roadster and Pick-up use independent streams for all 59 clip pairs");
    CHECK(vehicleType(ride)==4);
    vehicle=4;
    {
        // Test 8 logged repeated output registrations without a dismount.
        // Simulate the same mount callback after the entry clip has ended.
        Byte startAgain[0x1a0]{},rideSample[0x90]{},playerDef[0x108]{};
        put<void*>(startAgain,0x190,ride);
        put<void*>(rideSample,0x70,playerDef);
        put<float>(rideSample,0x3c,3.55f);
        mountGame=noMotion;
        beginRide(startAgain);
        helm::trackSeat(6048,rideSample,3.54f);
        CHECK(helm::settled && helm::activeRig==playerDef);
        helm::poseReports=2;
        for(int tick=0;tick<420;++tick)beginRide(startAgain);
        CHECK(helm::settled && helm::activeRig==playerDef && helm::poseReports==2);
        helm::trackSeat(44596,rideSample,0.f);
        beginRide(startAgain);
        CHECK(helm::leaving && !helm::settled);
        finishRide(ride);beginRide(startAgain);
        CHECK(!helm::leaving && !helm::settled && helm::activeRig==nullptr);
        puts("OK repeated mount without a new sample, exit latch, same vehicle re-entry");
        CHECK(helm::externalView(helm::enterCam,0x53758bed,8,truck));
        CHECK(helm::externalView(helm::leaveCam,0x7ed53e29,0x18,truck));
        CHECK(!helm::externalView(helm::enterCam,0x53758bed,8,ent));
        CHECK(!helm::externalView(helm::enterCam,0x3271156a,8,truck));
        CHECK(!helm::externalView(helm::leaveCam,0x53758bed,8,truck));
        CHECK(!helm::externalView(0,0x53758bed,8,truck));
        Byte anim[0x240]{},rig[0x60]{};
        put<void*>(truck,0xc8,anim);put<void*>(anim,0xf0,rig);put<int>(rig,0x30,55);
        helm::V4 buffer[110]{};
        auto q=buffer,t=buffer+55;
        t[41].w=19;
        CHECK(!helm::adjust(truck,q,t,helm::dispatch));
        q[4]=q[8]={0.f,0.f,0.f,1.f};
        CHECK(!helm::adjust(truck,q,t,0));
        CHECK(!helm::adjust(truck,q,t+1,helm::dispatch));
        CHECK(!helm::adjust(ent,q,t,helm::dispatch));
        for(int j=-helm::range;j<=helm::range;++j){
            const float halfYaw=-.24f*float(j)/helm::range;
            q[4]=q[8]={0.f,0.f,std::sin(halfYaw),std::cos(halfYaw)};
            CHECK(helm::adjust(truck,q,t,helm::dispatch));
            CHECK(helm::turn==j && helm::knownAngle(q[41]) && t[41].w==19);
            CHECK(std::abs(t[41].x+.3130647f)<1.e-6f && std::abs(t[41].z-.91990227f)<1.e-6f);
            CHECK((j==0 && q[41].y==0.f) || q[41].y*j>0);
            for(auto& clip:carClips){
                float time=.25f;
                auto chosen=helm::bank(clip,j,time);
                int frame=helm::space(clip.id);
                if(frame<0||j==0){
                    CHECK(chosen.stream==clip.stream && time==.25f && chosen.bytes==clip.bytes);
                }else{
                    CHECK(chosen.stream==helm::poses[frame][j+helm::range].stream && time==0.f && chosen.bytes>400);
                }
                if(clip.id==6048 || clip.id==44596)CHECK(frame==-1);
            }
        }
        const auto oldSamples=sampled;
        for(auto& clip:carClips){
            put<unsigned>(resource,0x78,clip.length);
            put<const void*>(resource,0x80,native);
            memcpy(resource+16,clip.uuid,16);
            int frame=helm::space(clip.id);
            expectedTime=frame<0?.25f:0.f;
            expectedStream=frame<0?clip.stream:helm::poses[frame][2*helm::range].stream;
            samplePose(resource,.25f,purchase);
            CHECK(field<void*>(resource,0x80)==native && field<unsigned>(resource,0x78)==clip.length);
        }
        expectedTime=.25f;
        CHECK(sampled==oldSamples+std::size(carClips));
        put<void*>(truck,0xc8,nullptr);
        finishRide(ride);
        CHECK(!helm::driver && !helm::turn && !helm::externalView(helm::leaveCam,0x7ed53e29,0x18,truck));
    }
    puts("OK Roadster steering, 49 angles and both arm spaces, camera isolation, dismount reset");
    CHECK(isRoadster(truck)&&!isTrike(truck));
    const auto before=records::garage(first,instance::manager());
    put<void*>(op,0x20,first);instance::park(op,nullptr);
    CHECK(instance::carMarked(first)&&records::garage(first,instance::manager())!=before);
    instance::withdraw(op,nullptr);
    CHECK(instance::carMarked(first)&&!instance::carMarked(second));
    Byte carData[8+0xb0]{};carData[0]=1;
    memcpy(carData+8,row,0xb0);carData[8+0x57]=14;
    params[0x40]=1;
    CHECK(!instance::restored(carData,params,nullptr,true));
    CHECK(records::setVariant(records::world(carData+8),Kind::Roadster));
    records::usable=false;CloseHandle(records::lease);records::book.header={};
    CHECK(records::load(filePath));records::usable=true;
    CHECK(instance::restored(carData,params,nullptr,true)&&!instance::restored(carData,params));
    CHECK(fixture::testModels(first,second,false,true)==0);
    CHECK(!instance::restored(data,params,nullptr,true));
    CHECK(!instance::carMarked(second)&&instance::carMarked(first));
    puts("OK Roadster purchase, receipt, private truck isolation, park, withdraw, garage and world reload");
    puts("OK v1 metadata, separate transporter world and garage identities, slot reuse, save reload in test fixture");
    records::usable=false;CloseHandle(records::lease);
    FILE* f{};CHECK(!_wfopen_s(&f,filePath,L"rb+") && f);CHECK(fseek(f,52,SEEK_SET)==0);
    int x=fgetc(f);CHECK(x!=EOF);CHECK(fseek(f,52,SEEK_SET)==0);
    fputc(x^1,f);fclose(f);
    CHECK(!records::load(filePath));CloseHandle(records::lease);CHECK(DeleteFileW(filePath));
    instance::loadScope=nullptr;view::seen=0;enabled=false;selection=nullptr;
    puts("OK 6 orders, 210 clip decisions, shared bike, truck, world and garage reload, ambiguous and broken metadata");
    return 0;
}
