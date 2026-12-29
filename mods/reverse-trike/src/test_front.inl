int frontTest(){
    using front::Translation;
    Byte nativeBike[0x13e0]{},reverse[0x13e0]{},transporter[0x13e0]{};
    Byte anim[0x240]{},rig[0x60]{},input[0x20]{};
    put<void*>(anim,0xf0,rig);put<int>(rig,0x30,57);
    std::array<Translation,57> open{};
    open[2].x=-.025020584f;open[24].x=.025020996f;
    open[3].x=-.17726f;open[25].x=.17726f;
    open[7].z=open[29].z=-.12622f;open[47].y=-.95702f;
    enabled=true;view::failed=false;view::seen=15;
    for(auto p:{nativeBike,reverse,transporter}){
        put<addr>(p,0x320,reinterpret_cast<addr>(p));put<addr>(p,16,reinterpret_cast<addr>(p));
        put<int>(p,0x490,2);put<int>(p,0x498,1);put<int>(p,0x4fc,1);
        put<int>(p,0x4e4,2);put<void*>(p,0x5c0,input);put<void*>(p,0xc8,anim);
        put<int>(p,0x1210,7);put<int>(p,0x1214,29);put<int>(p,0x1218,47);
    }
    identity::remember(reverse);identity::remember(transporter,true);
    for(auto bike:{reverse,transporter}){
        for(int rate:{30,60,144}){
            float prior=1.f;
            const float tick=1.f/static_cast<float>(rate);
            for(bool boost:{true,false}){
                put<float>(input,0x14,boost?1.5f:1.f);
                for(int frame=0;frame<rate/2;++frame){
                    auto pos=open;
                    CHECK(!front::adjust(nativeBike,tick,pos.data(),front::dispatch));
                    CHECK(!front::adjust(bike,tick,pos.data(),0x1f32fe2));
                    CHECK(!memcmp(open.data(),pos.data(),sizeof(pos)));
                    auto moved=front::adjust(bike,tick,pos.data(),front::dispatch);
                    const float width=pos[24].x+pos[25].x+pos[26].x-pos[2].x-pos[3].x-pos[4].x;
                    CHECK(boost?width<=prior+.00001f:width>=prior-.00001f);
                    CHECK(width>=.1305f && width<.4046f);
                    prior=width;
                    if(boost&&frame==rate/2-1)CHECK(moved&&!front::adjust(bike,.05f,pos.data(),front::dispatch));
                    // The model is rebuilt from a fresh input pose each frame.
                    for(int n:{3,4,25,26})pos[n].x=open[n].x;
                    CHECK(!memcmp(open.data(),pos.data(),sizeof(pos)));
                }
                CHECK(boost?prior<.1306f:prior>.4045f);
            }
        }
    }
    put<float>(input,0x14,1.5f);put<int>(rig,0x30,55);
    auto pos=open;
    CHECK(!front::adjust(reverse,.05f,pos.data(),front::dispatch));
    CHECK(!memcmp(open.data(),pos.data(),sizeof(pos)));
    puts("OK front pose: both variants at 30/60/144 Hz, 405 to 131 mm, native excluded, wrong rig excluded");
    return 0;
}
