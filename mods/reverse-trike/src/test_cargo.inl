// Offline native-array stand-in. No game allocator or live cargo here.
namespace cargoTest {
using namespace cargo;
struct Group {alignas(16) Byte v[0x128];void* links[2];void* objects[2];};
struct Slot {alignas(16) Byte v[0xc0];void* contents[limit];};
struct Parcel {alignas(16) Byte v[0x110];Byte type[0x50];};
struct Result {Byte v[0x38];int totals[3];Vec bins[3];void* ptr[3][6];};
Group pool[limit]{};
Parcel boxes[50]{};
Byte anchors[262*stride]{};
List before{},add{},excluded{};
Slot rack{};
int fallback=0;
bool broken=false;
void expand(Vec* v,int n){
    if(v!=groups(rack.v)||n>limit){broken=true;return;}
    v->cap=n;
}
Byte init(void* dst,void** req){
    if(!deck(req[3])){++fallback;return 0;}
    if(req[0]!=&empty||req[1]!=&empty){broken=true;return 0;}
    auto& r=*static_cast<Result*>(dst);
    put<int*>(dst,8,r.totals);
    put<int>(dst,0x20,3);put<Vec*>(dst,0x28,r.bins);
    for(int i=0;i<3;++i)r.bins[i]={0,6,r.ptr[i]};
    return 1;
}
void connect(void* p,void* item){
    auto& g=*static_cast<Group*>(p);
    if(field<void*>(p,0)!=rack.v || !g.links[0] || g.objects[0]!=item)broken=true;
}
int nextIndex=0;
Byte rebuild(void* slot,void* extra){
    if(!deck(slot)){++fallback;return 0;}
    const auto list=groups(slot);
    before.n=0;
    for(int i=0;i<list->n;++i){
        auto vec=field<Vec>(list->data[i],0x108);
        for(int j=0;j<vec.n;++j)before.items[before.n++]=vec.data[j];
    }
    Result r{};
    void* req[]={&before,extra,nullptr,slot,nullptr};
    if(!pack(&r,req))return 0;
    if(extra!=&empty)nextIndex=0;
    list->n=0;
    for(int k=1;k<=2;++k){
        auto& v=r.bins[k];
        if(v.n>6 || r.totals[k]>6||nextIndex+v.n>limit){broken=true;return 0;}
        for(int i=0;i<v.n;++i){
            auto& group=pool[nextIndex++];
            auto item=v.data[i];
            group.links[0]=group.links[1]=slot;
            group.objects[0]=item;
            put<void*>(group.v,0,slot);
            put<Vec>(group.v,0xe8,{field<unsigned short>(item,0xd8)==1?2:1,2,group.links});
            put<Vec>(group.v,0x108,{1,2,group.objects});
            list->data[list->n++]=group.v;
            attach(group.v,item);
        }
    }
    return 1;
}
void reset(int n,int units){
    rack={};*groups(rack.v)={0,0,rack.contents};
    put<int>(rack.v,0xb0,217);put<Byte*>(rack.v,0xb8,anchors);
    put<unsigned>(anchors,0,0x5e0f5507);
    for(int i=0;i<192;++i)put<unsigned>(anchors,(25+i)*stride,firstHash+i);
    add.n=n;before.n=excluded.n=0;
    for(int i=0;i<50;++i){
        auto& box=boxes[i];box={};
        put<Byte*>(box.v,0x38,box.type);put<unsigned short>(box.v,0xd8,(unsigned short)units);
        add.items[i]=box.v;
    }
}
Byte validate(){
    Result r{};r.v[0x30]=1;
    void* req[]={&before,&add,&excluded,rack.v,nullptr};
    auto ok=pack(&r,req);
    if(ok!=Byte(r.v[0x31]==0) && deck(rack.v))broken=true;
    return r.v[0x31];
}
int check(int expected,int rear){
    auto g=groups(rack.v);
    CHECK(g->n==expected && g->cap>=expected);
    int found=0;
    bool used[48]{},seen[50]{};
    for(int i=0;i<g->n;++i){
        auto& obj=*static_cast<Group*>(g->data[i]);
        auto item=static_cast<Parcel*>(obj.objects[0]);
        const auto index=item-boxes;
        CHECK(index>=0&&index<50&&!seen[index]);seen[index]=true;
        if(obj.links[0]==rack.v)continue;
        const bool car=carDeck(rack.v)!=nullptr;
        auto off=static_cast<Byte*>(obj.links[0])-anchors-(car?70:25)*stride-0x10;
        CHECK(off>=0 && off<192*stride && off%stride==0);
        const int link=int(off/stride);
        const int units=field<unsigned short>(item,0xd8);
        const int width=car?(link%48<24?12:6):18;
        CHECK(link/48==(units==1?0:units/2) && (link%48%width)+units<=width);
        CHECK(car || link%48<36);
        for(int j=0;j<units;++j){CHECK(!used[link%48+j]);used[link%48+j]=true;}
        ++found;
    }
    CHECK(found==rear&&!broken&&current==nullptr);
    return 0;
}
Byte nativeTruck(void*,void*){++fallback;return 1;}
Byte nativeCode=0;
Byte nativeCheck(List*,void*,List*){return nativeCode;}
void carReset(int n,int size){
    reset(n,size);
    put<int>(rack.v,0xb0,262);
    put<unsigned>(anchors,0,0x072e7c88);
    put<unsigned>(anchors,45*stride,0x5e0f5507);
    for(int i=0;i<192;++i)put<unsigned>(anchors,(70+i)*stride,carHash+i);
}
int run(){
    reserve=expand;packGame=init;attachGame=connect;layoutGame=rebuild;
    reset(20,2);
    CHECK(validate()==0&&layout(rack.v,&add)&&check(20,14)==0);
    int cols[4]{};
    for(int i=0;i<nextIndex;i++){
        auto x=static_cast<Byte*>(pool[i].links[0]);
        if(x==rack.v)continue;
        const auto idx=(x-anchors-0x10)/stride-25;
        CHECK(idx>=48&&idx<96);
        cols[(idx-48)/18]++;
    }
    CHECK(cols[0]==7&&cols[1]==7);
    puts("OK two full-width rows balanced for a 20 parcel load");
    // 20 total and 18 on the deck, as in the playtest. Use an example
    // of two full side racks and 18 M cases. The log does not store sizes.
    reset(20,2);
    for(int i=0;i<2;++i)put<unsigned short>(boxes[i].v,0xd8,6);
    CHECK(validate()==0&&layout(rack.v,&add)&&check(20,18)==0);
    int balance[4]{};
    for(int i=0;i<nextIndex;++i){
        auto x=static_cast<Byte*>(pool[i].links[0]);
        if(x==rack.v)continue;
        const auto idx=(x-anchors-0x10)/stride-25;
        CHECK(idx>=48&&idx<96);
        balance[(idx-48)/18]++;
    }
    CHECK(balance[0]==9&&balance[1]==9);
    puts("OK 20 total, 18 on the platform, 9 per row");
    reset(8,6);
    rack.v[0xb0]=25;validate();layout(rack.v,&add);CHECK(fallback==2);
    rack.v[0xb0]=217;anchors[216*stride]^=1;
    validate();layout(rack.v,&add);CHECK(fallback==4);anchors[216*stride]^=1;
    CHECK(validate()==0 && layout(rack.v,&add) && check(8,6)==0);
    add.n=0;CHECK(layout(rack.v,&add)&&check(8,6)==0);
    add.n=1;add.items[0]=boxes[8].v;
    // As in DS2's validation caller, take a fresh snapshot after all passes.
    before.n=groups(rack.v)->n;
    for(int i=0;i<before.n;++i)before.items[i]=static_cast<Group*>(rack.contents[i])->objects[0];
    CHECK(before.n==8);
    CHECK(validate()==4);
    CHECK(!layout(rack.v,&add));
    CHECK(check(8,6)==0);
    excluded.n=1;excluded.items[0]=boxes[3].v;CHECK(validate()==0);
    auto g=groups(rack.v);g->n=7;
    CHECK(layout(rack.v,&add)&&check(8,6)==0);
    g->n=2;add.n=0;CHECK(layout(rack.v,&add)&&check(2,0)==0);
    g->n=0;CHECK(layout(rack.v,&add)&&check(0,0)==0);
    for(int units:{1,2,4,6}){
        const int max=2*(6/units)+2*(18/units);
        reset(max+1,units);CHECK(validate()==4);
        --add.n;CHECK(validate()==0&&layout(rack.v,&add)&&check(max,2*(18/units))==0);
    }
    reset(7,6);rack.v[0x39]=1;
    CHECK(validate()==0&&layout(rack.v,&add)&&check(7,6)==0);
    reset(6,6);rack.v[0x39]=rack.v[0x38]=1;
    CHECK(validate()==0&&layout(rack.v,&add)&&check(6,6)==0);
    reset(11,6);
    for(int i=5;i<11;++i)put<unsigned short>(boxes[i].v,0xd8,(unsigned short)(i<8?4:2));
    CHECK(validate()==0&&layout(rack.v,&add)&&check(11,9)==0);
    reset(10,6);
    for(int i=4;i<10;++i)put<unsigned short>(boxes[i].v,0xd8,4);
    CHECK(validate()==0&&layout(rack.v,&add)&&check(10,8)==0);
    reset(1,6);boxes[0].type[0x4d]=6;CHECK(validate()==2);
    boxes[0].type[0x4d]=0;boxes[0].type[0x49]=0x12;CHECK(validate()==2);
    reset(2,1);add.items[1]=add.items[0];CHECK(validate()==4);
    reset(1,7);CHECK(validate()==4&&!broken);
    truckGame=nativeTruck;canGame=nativeCheck;
    reset(9,6);
    CHECK(canPlace(&add,rack.v,&excluded)==0&&roadLayout(rack.v,&add)&&fallback==5);
    carReset(8,6);
    Byte row[0x50]{},state[0xc40]{};
    row[0x30]=1;row[0x10]=22;
    static Byte carrier[0x50]{};
    carrier[0x10]=6;
    put<int>(carrier,0x28,1);put<void*>(carrier,0x30,rack.v);
    put<void*>(rack.v,8,carrier);
    auto find=[](void*,Byte k,int i)->void*{return k==6&&i==0?carrier:nullptr;};
    CHECK(cargoUI::isCarHeader(state,row,find));
    row[0x28]=1;CHECK(!cargoUI::isCarHeader(state,row,find));row[0x28]=0;
    put<int>(rack.v,0xb0,45);CHECK(!cargoUI::isCarHeader(state,row,find));put<int>(rack.v,0xb0,262);
    char txt[512]{};
    CHECK(cargoUI::rewrite("Laden auf: Pick-up-Geländewagen %1",txt)&&!strcmp(txt,"Laden auf: Roadster %1"));
    CHECK(cargoUI::rewrite("Load onto Pickup Off-Roader",txt)&&!strcmp(txt,"Load onto Roadster"));
    CHECK(!cargoUI::rewrite("Tri-Cruiser",txt));
    puts("OK Roadster cargo labels and neighboring Pick-up, German and English option templates");
    nativeCode=2;CHECK(canPlace(&add,rack.v,&excluded)==2);nativeCode=0;
    CHECK(carDeck(rack.v)&&!canPlace(&add,rack.v,&excluded)&&roadLayout(rack.v,&add)&&check(8,8)==0);
    add.n=1;add.items[0]=boxes[8].v;
    CHECK(canPlace(&add,rack.v,&excluded)==4&&check(8,8)==0);
    excluded.n=1;excluded.items[0]=boxes[0].v;
    CHECK(!canPlace(&add,rack.v,&excluded));
    CHECK(roadLayout(rack.v,&add)&&fallback==6&&check(8,8)==0);
    carReset(48,1);
    CHECK(!canPlace(&add,rack.v,&excluded)&&roadLayout(rack.v,&add)&&check(48,48)==0);
    add.n=0;CHECK(roadLayout(rack.v,&add)&&check(48,48)==0);
    carReset(12,2);
    for(int i=0;i<6;++i)put<unsigned short>(boxes[i].v,0xd8,6);
    CHECK(roadLayout(rack.v,&add)&&check(12,12)==0&&fallback==6);
    puts("OK Roadster 8 XL, ninth rejected, 48 S, mixed cargos, legacy overload fallback, unmodified stock truck");
    puts("OK HITC simulation: stock isolation, 8 XL, 9th rejected, mixed loads, rack locks, remove and rearrange, 48 S, exclusions");
    return 0;
}
}
