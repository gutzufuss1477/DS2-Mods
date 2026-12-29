namespace testHands {
#include "arms9_inputs.h"
using namespace hands;
// Compare in the car frame with the actual wheel pivot and the measured
// pickup transition origin, independent of the generated joint targets.
bool onWheel(V hand,float origin,int k,float side){
    const V anchor={-.31329703f,-.65999997f+1.56530762f-1.69965001f-origin,.56f,0};
    const V centre={-.3130647f,-.20794678f,.91990227f,0};
    const auto d=sub(add(hand,anchor),centre);
    const float a=helm::radians*(float(k)/helm::range);
    const float axial=.95750701f*d.y-.28840998f*d.z;
    const float up=.28840998f*d.y+.95750701f*d.z;
    return std::abs(axial+.02140767f)<.002f &&
        std::abs(d.x-side*.15287256f*std::cos(a))<.002f &&
        std::abs(up+side*.15287256f*std::sin(a))<.002f;
}
int run(){
    alignas(16) Byte sk[0x80]{},rig[0x108]{},page[0xb0]{};
    Joint j[80]{};
    put<int>(sk,0x30,80);put<void*>(rig,0x20,sk);
    put<int>(rig,0x28,50);put<int>(rig,0x68,76);put<int>(rig,0x6c,27);
    put<void*>(page,0x20,sk);put<int>(page,0x28,2);
    put<void*>(page,0x30,j);put<void*>(page,0x38,j+80);
    helm::selectDriver(991);vehicle=4;helm::activeRig=rig;helm::settled=true;
    unsigned hits=0;
    for(auto& p:parked)for(int k=-helm::range;k<=helm::range;++k){
        memcpy(j,p,sizeof(j));helm::turn=k;
        CHECK(apply(page,caller));
        Contacts result;
        CHECK(result.read(j));
        auto& ref=bank[helm::range+k];
        CHECK(onWheel(result.right(),0,k,1) && onWheel(result.left(),0,k,-1));
        CHECK(std::abs(j[1].t.y-ref.hips.y-.13434239f)<.0001f);
        CHECK(!memcmp(&p[0],&j[0],sizeof(Joint)) && !memcmp(p+27,j+27,9*sizeof(Joint)));
        CHECK(!memcmp(p+69,j+69,11*sizeof(Joint)));
        for(int i=0;i<80;++i){
            if(i!=1)CHECK(!memcmp(&j[i].t,&p[i].t,sizeof(V)));
            CHECK(!memcmp(&j[i].scale,&p[i].scale,sizeof(V)));
        }
        CHECK(!apply(page,caller));
        ++hits;
    }
    // No clip fetch and no reset to a stock rest between steering updates.
    for(float origin:{0.f,-.66f,.387f}){
        memcpy(j,parked[0],sizeof(j));j[1].t.y+=origin;
        int last=500;
        for(int tick=0;tick<=96;++tick){
            const int k=(tick<=48?tick:96-tick)-24;
            helm::turn=k;
            CHECK(last!=k && apply(page,caller));
            last=k;
            Contacts result;CHECK(result.read(j));
            auto& ref=bank[k+helm::range];const V delta={0,origin+idleAdvance,0,0};
            CHECK(onWheel(result.right(),origin,k,1) && onWheel(result.left(),origin,k,-1));
            CHECK(norm2(sub(result.right(),add(ref.right,delta)))<.000001f);
            CHECK(norm2(sub(result.left(),add(ref.left,delta)))<.000001f);
            CHECK(norm2(sub(j[1].t,add(ref.hips,delta)))<.000001f);
            CHECK(!apply(page,caller));
        }
    }
    puts("OK 291 cached wheel updates, lock to lock and back, 3 seat origins, wheel pivot verified, no hip drift");
    memcpy(j,parked[0],sizeof(j));
    CHECK(!apply(page,0));
    vehicle=1;CHECK(!apply(page,caller));vehicle=4;
    helm::leaving=true;CHECK(!apply(page,caller));helm::leaving=false;
    helm::settled=false;CHECK(!apply(page,caller));helm::settled=true;
    put<void*>(rig,0x20,rig);CHECK(!apply(page,caller));put<void*>(rig,0x20,sk);
    put<int>(page,0x28,3);CHECK(!apply(page,caller));put<int>(page,0x28,2);
    put<void*>(page,0x38,j+79);CHECK(!apply(page,caller));put<void*>(page,0x38,j+80);
    CHECK(!memcmp(j,parked[0],sizeof(j)));
    j[8].t.y+=.09f;CHECK(!apply(page,caller));
    j[8]=parked[0][8];j[70].t={};j[69].t={};CHECK(!apply(page,caller));
    vehicle=0;helm::selectDriver(0);
    printf("OK %u final skeleton replays without clip sampling, parked left / neutral / right, wrong owner, exit, gaze and equipment preserved\n",hits);
    return 0;
}
}
