#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace wardrobe {
// All inputs use the same camera. Distances are metres, pan is in screen axes.
// One atomic handoff of the three values avoids mixing two pointer updates.
struct Framing {
    float scale=1.f,x{},z{};
    static constexpr float fullHeight=2.86f*1.5f*9.f/16.f;
    void pan(float right,float up) noexcept {
        x=std::clamp(right,-1.05f,1.05f);
        z=std::clamp(up,-1.2f,1.2f);
    }
    void moveSubject(float right,float up) noexcept {
        const float unit=fullHeight/scale;
        pan(x-right*unit,z-up*unit);
    }
    void zoomBy(float amount,float dx=0,float dy=0) noexcept {
        const float previous=scale;
        scale=std::clamp(previous*std::exp(amount),.8f,5.f);
        const float d=fullHeight*(1.f/previous-1.f/scale);
        pan(x+dx*d,z+dy*d);
    }
    std::uint64_t encode() const noexcept {
        if (scale==1.f && x==0 && z==0) return 0;
        const auto fixed=[](float v){return std::uint64_t(std::lround(v*100000.f));};
        return fixed(scale)|(fixed(x+2)<<20)|(fixed(z+2)<<40);
    }
    static Framing decode(std::uint64_t bits) noexcept {
        if (!bits) return {};
        auto val=[&](int shift){return float((bits>>shift)&0xfffff)/100000.f;};
        return {val(0),val(20)-2.f,val(40)-2.f};
    }
    // DS2 31126:26193 inherits the 73.74 degree lens from 31126:338.
    float fov() const noexcept {return scale==1.f?73.74f:114.591559f*std::atan(.75f/scale);}
};
}
