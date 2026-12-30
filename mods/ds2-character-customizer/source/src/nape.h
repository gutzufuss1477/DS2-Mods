#pragma once
#include "swimfit.h"

// Rebind just the rear hair cards of the installed facial detail mesh.
// Keep the cutscene controller, original hair LODs and wet hair untouched.
// Do not share buffers with the facial deformer or the dry hair resource.
inline bool makeNape(std::span<const swim::Byte> raw,swim::Panel& layer) {
    using namespace swim;
    if (raw.size()!=466688) return false;
    constexpr size_t count=5655;
    std::array<Word,count> indices{};
    layer.vertices.reserve(4799);
    layer.indices.reserve(17133);
    for (size_t i=0;i<20208;i+=3) {
        Word face[3];
        std::memcpy(face,raw.data()+426272+i*2,sizeof face);
        bool rear=true;
        for (Word k:face) {
            if (k>=count) return false;
            float y;
            std::memcpy(&y,raw.data()+132192+36*k+4,4);
            if (!(y<-.012f)) rear=false;
        }
        if (!rear) continue;
        for (Word k:face) {
            if (!indices[k]) {
                Vertex v{};
                std::memcpy(&v,raw.data()+132192+36*k,12);
                if (!(std::abs(v.x)<.08f && v.y>-.09f && v.z>1.47f && v.z<1.58f)) return false;
                v.x*=1.02f;
                v.y-=.0018f;
                std::fill_n(v.joint,8,Byte{32});
                v.weight[0]=255;
                std::memcpy(&v.normal,raw.data()+335776+8*k,8);
                std::memcpy(v.uv,raw.data()+381024+4*k,4);
                std::memcpy(v.uv1,raw.data()+403648+4*k,4);
                layer.vertices.push_back(v);
                indices[k]=static_cast<Word>(layer.vertices.size());
            }
            layer.indices.push_back(static_cast<Word>(indices[k]-1));
        }
    }
    return layer.vertices.size()==4799 && layer.indices.size()==17133;
}
