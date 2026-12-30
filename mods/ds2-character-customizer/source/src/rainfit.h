// Included inside the private layer builder after the stream recipe.
// Rebind each NPC's raised hood to DS2's own ClothA animation once at load.
// The two rest poses are still the original unmodified NPC meshes.
namespace rainfit {
using Weight=std::uint64_t;
constexpr int joints=79, width=8, stride=28, guideCount=12565;
struct Point {int x,y,z;};
struct Sample {Point p; BYTE joint[width]; unsigned mass[width];};

// Millimetre bins give coincident UV seams, lining and LODs the same field.
bool point(const BYTE* vertex,Point& p) {
    float xyz[3];
    std::memcpy(xyz,vertex,sizeof xyz);
    int mm[3];
    for (int i=0;i<3;++i) {
        if (!(xyz[i]>-3 && xyz[i]<3)) return false;
        mm[i]=static_cast<int>(std::floor(double(xyz[i])*1000.0+0.5));
    }
    p={mm[0],mm[1],mm[2]};
    return true;
}
bool guides(const std::vector<BYTE>& pool,std::vector<Sample>& samples) {
    constexpr size_t size=guideCount*stride;
    std::vector<BYTE> data;
    data.reserve(size);
    for (const auto& piece:hoodSource) {
        if (piece.src<0 || size_t(piece.src)+piece.size>pool.size() || piece.size>size-data.size()) return false;
        data.insert(data.end(),pool.data()+piece.src,pool.data()+piece.src+piece.size);
    }
    if (data.size()!=size) return false;
    samples.reserve(6275);
    for (size_t pos=0;pos<size;pos+=stride) {
        const auto* v=data.data()+pos;
        Sample s{};
        if (!point(v,s.p)) return false;
        unsigned total=0,kept=0;
        for (int i=0;i<width;++i) {
            BYTE j=v[12+i],w=v[20+i];
            if (j>=joints) return false;
            s.joint[i]=j;
            total+=w;
            // Keep cloth and its anchors, excluding rigid accessories.
            if (j<=21 || (j>=40 && j<=50) || (j>=54 && j<=60) || j>=70) {
                s.mass[i]=w;kept+=w;
            }
        }
        if (!kept || kept*100<total*72) continue;
        for (auto& w:s.mass) w=(4096*w+kept/2)/kept;
        samples.push_back(s);
    }
    if (samples.size()!=6275) return false;
    std::sort(samples.begin(),samples.end(),[](const Sample& a,const Sample& b){return a.p.z<b.p.z;});
    return true;
}
bool bindVertex(const std::vector<Sample>& samples,BYTE* v) {
    Point p{};
    if (!point(v,p)) return false;
    Weight mass[joints]{};
    auto it=std::lower_bound(samples.begin(),samples.end(),p.z-59,[](const Sample& s,int z){return s.p.z<z;});
    for (;it!=samples.end() && it->p.z<p.z+60;++it) {
        const auto& s=*it;
        const int x=p.x-s.p.x,y=p.y-s.p.y,z=p.z-s.p.z;
        const int d=x*x+y*y+z*z;
        if (d>=3600) continue;
        const Weight f=250000/(144+d)-66;
        for (int i=0;i<width;++i) mass[s.joint[i]]+=f*f*s.mass[i];
    }
    // The NPC neckline sits lower than the guide. Fade to the spine over
    // 60 mm so the hem stays attached while the upper fabric folds.
    const int t=std::clamp(p.z-1460,0,60);
    const int blend=(t*t*(180-2*t)*255+108000)/216000;
    const Weight sum=std::accumulate(mass,mass+joints,Weight{});
    if (!sum) return false;
    for (auto& m:mass) m*=blend;
    mass[5]+=sum*(255-blend);
    BYTE order[joints];
    std::iota(order,order+joints,BYTE{0});
    std::partial_sort(order,order+width,order+joints,[&](BYTE a,BYTE b){
        return mass[a]!=mass[b]?mass[a]>mass[b]:a<b;
    });
    Weight total=0;
    for (int i=0;i<width;++i) total+=mass[order[i]];
    // Largest-remainder quantization preserves the 255 sum. Explicit tie
    // breaks keep the generated stream digest stable across standard libraries.
    Weight rem[width];
    BYTE q[width],rank[width];
    unsigned left=255;
    for (int i=0;i<width;++i) {
        const Weight value=mass[order[i]]*255;
        q[i]=static_cast<BYTE>(value/total);left-=q[i];
        rem[i]=value%total;
    }
    if (left>=width) return false;
    std::iota(rank,rank+width,BYTE{0});
    std::sort(rank,rank+width,[&](BYTE a,BYTE b){return rem[a]!=rem[b]?rem[a]>rem[b]:a<b;});
    for (unsigned i=0;i<left;++i) ++q[rank[i]];
    std::sort(rank,rank+width,[&](BYTE a,BYTE b){return q[a]!=q[b]?q[a]>q[b]:a<b;});
    BYTE last=0;
    for (int i=0;i<width;++i) {
        if (q[rank[i]]) last=order[rank[i]];
        v[12+i]=last;v[20+i]=q[rank[i]];
    }
    return true;
}
bool bindHoods(const std::vector<BYTE>& pool,std::vector<BYTE>& stream) {
    std::vector<Sample> samples;
    if (!guides(pool,samples)) return false;
    static_assert(std::size(hoodRanges)==16);
    size_t end=0,n=0;
    for (const auto& r:hoodRanges) {
        if (!r.count || r.offset<end || r.offset>stream.size() || r.count>(stream.size()-r.offset)/stride) return false;
        end=r.offset+size_t(r.count)*stride;
        for (size_t pos=r.offset;pos<end;pos+=stride)
            if (!bindVertex(samples,stream.data()+pos)) return false;
        n+=r.count;
    }
    return n==17622;
}
} // namespace rainfit
