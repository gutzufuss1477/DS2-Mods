// Steam 1.10.89.0. The normal bike has two six-unit racks. Never extend
// their native fixed helper tables. HITC has two full-width rows. CASP has two rows and four single racks.
namespace cargo {
struct Vec {int n,cap;void** data;};
struct List {void* items[0x2400];int n;};
static_assert(sizeof(Vec)==16 && offsetof(List,n)==0x12000);
using Reserve=void(__fastcall*)(Vec*,int);
using Pack=Byte(__fastcall*)(void*,void**);
using Layout=Byte(__fastcall*)(void*,void*);
using Attach=void(__fastcall*)(void*,void*);
Reserve reserve{};
Pack packGame{};
using CanPlace=Byte(__fastcall*)(List*,void*,List*);
Layout layoutGame{},truckGame{};
CanPlace canGame{};
Attach attachGame{};
constexpr unsigned firstHash=0x48495400;
constexpr int limit=48;
constexpr int layerStride=48;
constexpr int helpersCount=4*layerStride;
constexpr int stride=0x60;
static List empty{};
constexpr unsigned carHash=0x43415300;
Byte* carDeck(void* slot) noexcept {
    __try{
        if(!slot || field<int>(slot,0xb0)!=70+helpersCount)return nullptr;
        auto p=field<Byte*>(slot,0xb8);
        if(!p||field<unsigned>(p,0)!=0x072e7c88 ||
           field<unsigned>(p,45*stride)!=0x5e0f5507 ||
           field<unsigned>(p,70*stride)!=carHash ||
           field<unsigned>(p,(69+helpersCount)*stride)!=carHash+helpersCount-1)return nullptr;
        return p+70*stride;
    }__except(EXCEPTION_EXECUTE_HANDLER){return nullptr;}
}
Byte* deck(void* slot) noexcept {
    if(auto c=carDeck(slot))return c;
    __try{
        if(!slot || field<int>(slot,0xb0)!=25+helpersCount)return nullptr;
        auto p=field<Byte*>(slot,0xb8);
        if(!p||field<unsigned>(p,0)!=0x5e0f5507 ||
           field<unsigned>(p,25*stride)!=firstHash ||
           field<unsigned>(p,(24+helpersCount)*stride)!=firstHash+helpersCount-1)return nullptr;
        return p+25*stride;
    }__except(EXCEPTION_EXECUTE_HANDLER){return nullptr;}
}
struct Item { void* object; int units,layer; };
struct Rack { void* items[6]; int n,used; };
struct Place {void* object; int link;};
struct Plan {
    Rack side[2]{};
    Place rear[limit]{};
    int count=0,tail=0;
    // Validate a whole move before DS2 releases any of the old groups.
    Byte arrange(void** req){
        const auto old=static_cast<const List*>(req[0]);
        const auto add=static_cast<const List*>(req[1]);
        const auto skip=static_cast<const List*>(req[2]);
        if(!old||!add||(skip&&unsigned(skip->n)>0x2400))return 4;
        Item sorted[limit]{};
        for(auto list:{old,add}){
            if(unsigned(list->n)>limit)return 4;
            for(int i=0;i<list->n;++i){
                auto p=list->items[i];
                if(list==old && skip&&std::find(skip->items,skip->items+skip->n,p)!=skip->items+skip->n)continue;
                if(count>=limit||!p)return 4;
                if(list==add){
                    auto data=field<const Byte*>(p,0x38);
                    if(!data||data[0x49]==6||data[0x4d]==6||data[0x49]==0x12)return 2;
                }
                const int size=field<unsigned short>(p,0xd8);
                if(size<1||size>6)return 4;
                const int layer=size==1?0:size==2?1:size<=4?2:3;
                const int units=layer==0?1:layer*2;
                // Stable descending order makes identical inputs deterministic.
                int j=count;
                for(int k=0;k<count;++k)if(sorted[k].object==p)return 4;
                for(;j>0 && sorted[j-1].units<units;--j)sorted[j]=sorted[j-1];
                sorted[j]={p,units,layer};++count;
            }
        }
        const bool road=carDeck(req[3])!=nullptr;
        const int sides=road?0:2-int(field<Byte>(req[3],0x38)!=0)-int(field<Byte>(req[3],0x39)!=0);
        Item deckItems[limit]{};int rearUnits=0;
        for(int i=0;i<count;++i){
            const auto& part=sorted[i];
            int best=-1;
            // The game shares a two-unit group between paired S items.
            // Keep irregular sizes in independent deck groups.
            const int allowed=part.units==field<unsigned short>(part.object,0xd8)?sides:0;
            for(int j=0;j<allowed;++j)
                if(side[j].used+part.units<=6 && (best<0||side[j].used<side[best].used))best=j;
            if(best>=0){
                auto& rack=side[best];
                rack.items[rack.n++]=part.object;rack.used+=part.units;
                continue;
            }
            rearUnits+=part.units;
            if(tail>=limit||rearUnits>(road?48:36))return 4;
            deckItems[tail++]=part;
        }
        // The DS1 small parcel frame is on an edge. Pair two small
        // parcels in one 132 mm layer. All other cases use its full width.
        constexpr int carStart[]={0,12,24,30,36,42,48};
        constexpr int bikeStart[]={0,18,36};
        const int* starts=road?carStart:bikeStart;
        const int cells=road?6:2;
        for(int pass=0;pass<3;++pass){
            int lanes[6]{},i=0;
            for(;i<tail;++i){
                const auto& part=deckItems[i];
                int lane=-1;
                for(int k=0;k<cells;++k){
                    const int j=pass==2?cells-k-1:k;
                    if(lanes[j]+part.units>starts[j+1]-starts[j])continue;
                    if(lane<0||(!pass && lanes[j]/2<lanes[lane]/2))lane=j;
                }
                if(lane<0)break;
                rear[i]={part.object,part.layer*layerStride+starts[lane]+lanes[lane]};
                lanes[lane]+=part.units;
            }
            if(i==tail)return 0;
        }
        return 4;
    }
};
struct Batch {
    void* slot;
    Byte* helpers;
    Plan plan;
    int step;
    bool visited,linked;
};
thread_local Batch* current=nullptr;
inline Vec* groups(void* slot){return reinterpret_cast<Vec*>(static_cast<Byte*>(slot)+0x10);}
Byte status(void* out,Byte code){
    static_cast<Byte*>(out)[0x31]=code;
    return Byte(code==0);
}
Byte __fastcall pack(void* out,void** req){
    if(!req||!deck(req[3]))return packGame(out,req);
    if(field<Byte>(out,0x30)){
        Plan check{};
        return status(out,check.arrange(req));
    }
    auto b=current;
    if(!b||b->slot!=req[3]||b->visited)return packGame(out,req);
    b->visited=true;
    if(b->step<0){
        if(auto error=b->plan.arrange(req))return status(out,error);
        auto g=groups(b->slot);
        if(g->cap<b->plan.count)reserve(g,b->plan.count);
        if(g->cap<b->plan.count)return status(out,4);
    }
    // Ask the game to initialize and own the temporary result, then put at
    // most six units in each of its two bounded native placement arrays.
    void* init[]={&empty,&empty,nullptr,b->slot,nullptr};
    if(!packGame(out,init))return 0;
    auto bins=field<Vec*>(out,0x28);
    auto totals=field<int*>(out,8);
    if(!bins||!totals||field<int>(out,0x20)<3)return status(out,4);
    for(int k=0;k<2;++k){
        auto& bin=bins[k+1];
        const auto& side=b->plan.side[k];
        const int n=b->step<0?side.n:int(k==0);
        if(!n)continue;
        if(bin.cap<n)reserve(&bin,n);
        if(bin.cap<n||!bin.data)return status(out,4);
        if(b->step<0){
            memcpy(bin.data,side.items,sizeof(void*)*n);
            totals[k+1]=side.used;
        }else{
            bin.data[0]=b->plan.rear[b->step].object;
            totals[k+1]=field<unsigned short>(bin.data[0],0xd8);
        }
        bin.n=n;
    }
    return status(out,0);
}
// Rebind before native attachment computes the visual transform. DS2 retains
// the actual cargo, ownership, accumulated weight, costs and save identifiers.
void __fastcall attach(void* group,void* object){
    auto b=current;
    if(b&&b->step>=0&&b->plan.rear[b->step].object==object&&field<void*>(group,0)==b->slot){
        const auto links=field<Vec>(group,0xe8);
        const int index=b->plan.rear[b->step].link;
        if(links.data && (links.n==1||links.n==2) && index>=0 && index+links.n<=helpersCount){
            for(int i=0;i<links.n;++i)links.data[i]=b->helpers+(index+i)*stride+0x10;
            b->linked=true;
        }
    }
    attachGame(group,object);
}
Byte __fastcall layout(void* slot,void* incoming){
    auto extra=deck(slot);
    if(!extra)return layoutGame(slot,incoming);
    if(current)return 0;
    auto g=groups(slot);
    if(unsigned(g->n)>limit||g->cap<g->n||(g->n&&!g->data))return 0;
    Batch state{slot,extra,{},-1,false,false};
    current=&state;
    // First pass releases the previous groups once, only after the check.
    Byte ok=layoutGame(slot,incoming);
    int placed=0;
    if(ok && state.visited && state.plan.tail){
        for(state.step=0;state.step<state.plan.tail;++state.step){
            // Keep all earlier groups alive. The array was reserved for the
            // complete plan, and each rear call needs exactly one entry.
            const int saved=g->n;
            void* head=saved?g->data[0]:nullptr;
            if(saved<0 || saved>=g->cap){ok=0;break;}
            g->n=0;
            state.visited=state.linked=false;
            const auto placedOne=layoutGame(slot,&empty);
            const bool built=placedOne&&state.visited&&g->n==1;
            if(built)g->data[saved]=g->data[0];
            if(saved)g->data[0]=head;
            g->n=saved+int(built);
            if(!built){ok=0;break;}
            if(state.linked)++placed;
        }
    }
    current=nullptr;
    report(!ok?"deck_rejected":state.plan.tail!=placed?"deck_links_missing":carDeck(slot)?"road_layout":"deck_layout",
        unsigned(state.plan.count),unsigned(placed));
    return ok;
}
// Check the complete candidate before releasing existing groups. The truck
// validator itself has no knowledge of individual Roadster mounts.
Byte roadCheck(void* slot,List* incoming,List* exclusions){
    static thread_local List old{};
    old.n=0;
    const auto g=groups(slot);
    if(unsigned(g->n)>limit || g->cap<g->n || (g->n&&!g->data))return 4;
    for(int i=0;i<g->n;++i){
        if(!g->data[i])return 4;
        const auto v=field<Vec>(g->data[i],0x108);
        if(unsigned(v.n)>unsigned(limit-old.n)||v.cap<v.n||(v.n&&!v.data))return 4;
        for(int j=0;j<v.n;++j)old.items[old.n++]=v.data[j];
    }
    Plan check{};
    void* req[]={&old,incoming,exclusions,slot,nullptr};
    return check.arrange(req);
}
Byte __fastcall canPlace(List* incoming,void* slot,List* excluded){
    auto result=canGame(incoming,slot,excluded);
    if(result||!incoming||!incoming->n||!carDeck(slot))return result;
    return roadCheck(slot,incoming,excluded);
}
Byte __fastcall roadLayout(void* slot,void* incoming){
    if(!carDeck(slot))return truckGame(slot,incoming);
    // A save from an older test can legitimately contain an oversized load.
    // Let the original game keep those items together until the player unloads.
    if(roadCheck(slot,static_cast<List*>(incoming),nullptr)){
        report("road_legacy_layout",unsigned(groups(slot)->n));
        return truckGame(slot,incoming);
    }
    return layout(slot,incoming);
}
}
