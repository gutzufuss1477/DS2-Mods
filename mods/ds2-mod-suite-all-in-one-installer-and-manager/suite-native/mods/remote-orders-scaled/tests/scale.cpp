#include "../src/overlay_layout.hpp"
#include <cassert>
#include <cstdio>
using namespace ds2layout;
int main() {
    assert(parse(nullptr)==0 && parse(L"auto")==0 && parse(L" AUTO  ")==0);
    assert(parse(L"4K")==2160 && parse(L"2160P")==2160);
    assert(parse(L"1080p")==1080 && parse(L"1440p")==1440);
    assert(parse(L"  1.25 ; my settings")==1350);
    assert(parse(L"1,50")==1620 && parse(L"1.45")==1566);
    assert(parse(L".75")==810 && parse(L"0.1")==810);
    assert(parse(L"2.50")==2700 && parse(L"3.00")==2700);
    assert(parse(L"999999999999999999999999.00000000000000")==2700);
    assert(parse(L"1.2.3")==0 && parse(L"1.25garbage")==0 && parse(L"")==0 && parse(L"1.")==0);
    assert(!layout(640,0,0,10,22).scale && !layout(0,1080,0,0,0).scale);
    auto hd=layout(1920,1080,0,10,11);
    auto qhd=layout(2560,1440,0,10,11);
    auto uhd=layout(3840,2160,0,10,11);
    assert(hd.width==420 && hd.height==216 && hd.x==1472 && hd.y==88);
    assert(qhd.width==560 && qhd.scale==1440);
    assert(uhd.width==840 && uhd.height==432 && uhd.x==2944 && uhd.y==176);
    assert(px(18,uhd.scale)==36 && px(14,uhd.scale)==28 && px(12,uhd.scale)==24);
    assert(layout(3840,2160,parse(L"1080p"),1,1).width==420);
    assert(layout(3440,1440,parse(L"auto"),10,10).width==560);
    int n=0;
    const int requested[]={0,810,1080,1350,1440,1566,1620,2160,2700};
    const int widths[]={640,800,1024,1280,1920,2560,3440,3840,5120,7680};
    for(int w:widths) for(int h=360;h<=4400;h+=13) for(int size:requested)
      for(unsigned shown=0;shown<=12;++shown) for(int extra=0;extra<2;++extra) {
        int total=int(shown)+extra;
        Panel p=layout(w,h,size,shown,total);
        assert(p.x>=0 && p.y>=0 && p.x+p.width<=w && p.y+p.height<=h);
        assert(p.scale>=810 && p.scale<=2700);
        int rows=(int(shown>10?10:shown)+1)/2;
        int bottom=rows ? px(58+(rows-1)*24,p.scale)+px(22,p.scale) : px(58,p.scale)+px(48,p.scale);
        if(rows && total>int(shown>10?10:shown)) bottom=px(58+rows*24,p.scale)+px(30,p.scale);
        assert(bottom<=p.height);
        ++n;
      }
    std::printf("PASS %d layout cases, parse and clamp, window changes, labels, 1080p/1440p/4K, small windows and footer\n",n);
}
