#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <span>
#include <utility>
#include <vector>

// The room-only suit is built from installed streams. An opaque triangle top
// and matching briefs are part of the surface, never decals or
// removable layers. No character texture, rig or animation is exported.
namespace swim {
using Byte=std::uint8_t;
using Word=std::uint16_t;
using Bytes=std::vector<Byte>;
struct Vertex {
    float x,y,z;
    Byte joint[8],weight[8];
    std::uint32_t normal,tangent;
    Word uv[2],uv1[2];
};
static_assert(sizeof(Vertex)==44 && offsetof(Vertex,normal)==28 && offsetof(Vertex,uv)==36);
struct Panel {
    bool thirdUV=false;
    std::vector<Vertex> vertices;
    std::vector<Word> indices;
    void emit(Bytes& dst) const {
        const auto start=dst.size();
        auto align=[&](size_t multiple=16) {while ((dst.size()-start)%multiple) dst.push_back(0);};
        const auto append=[&](const void* p,size_t n) {
            auto v=static_cast<const Byte*>(p);
            dst.insert(dst.end(),v,v+n);
        };
        for (auto& v:vertices) append(&v,28);
        align();
        for (auto& v:vertices) append(&v.normal,8);
        // The VsNbt shaders read UV0, UV1 and optional UV2 from one
        // interleaved input slot. Its offset must align to 16 and stride.
        align(thirdUV?48:16);
        for (auto& v:vertices) {
            append(v.uv,4);
            append(v.uv1,4);
            if (thirdUV) append(v.uv1,4);
        }
        align();append(indices.data(),indices.size()*2);
    }
};
using Suit=std::array<Panel,4>;
using Pos=std::array<int,3>;
inline int grid(double x) {return static_cast<int>(std::round(x*100000.));}
inline Pos pos(const Vertex& v) {return {grid(v.x),grid(v.y),grid(v.z)};}
inline double ramp(double v) {v=std::clamp(v,0.,1.);return v*v*(3.-2.*v);}
inline void pin(Vertex& v) {
    std::fill_n(v.joint,8,Byte{1});std::fill_n(v.weight,8,Byte{0});v.weight[0]=255;
}
inline Word halfUV(double n) {
    n=std::clamp(n,.001,.999);
    int exponent=0;
    const double fraction=std::frexp(n,&exponent);
    return static_cast<Word>((exponent+14)*1024+std::lround((fraction-.5)*2048.));
}
inline void swatch(Vertex& v,bool cloth) {
    if (cloth) {
        // Keep the fabric on a clean, unprinted portion of the garment.
        // UV1 controls stitching and must never copy the base-color UVs.
        v.uv[0]=halfUV(.900+.414*v.x+.050*v.y);
        v.uv[1]=halfUV(v.z>1.10f?.867+.44*(v.z-1.18):.865+.652*(v.z-.878));
        v.uv1[0]=halfUV(.998);v.uv1[1]=halfUV(.00232);
    } else {
        const double axis=.023-.035*ramp((v.z-1.168)/.23);
        const double a=std::atan2(-double(v.x),double(v.y)-axis);
        const double along=std::asin(std::sin(a))/1.5707963267948966;
        v.uv[0]=halfUV((v.z<.95f?.23:.268)+.104*along);
        v.uv[1]=halfUV(v.z<.95f?.495+.208*v.z:.50+.217*std::clamp((double(v.z)-.95)/.47,0.,1.));
        v.uv1[0]=v.uv1[1]=0;
    }
}
inline bool valid(const Vertex& v,bool upper) {
    if (!(std::abs(v.x)<.4f && std::abs(v.y)<.4f && v.z>0.f && v.z<1.5f)) return false;
    for (Byte key:v.joint) if (key>=(upper?193:148)) return false;
    return true;
}
inline Vertex fit(Vertex v,bool upper,bool hem) {
    const auto p=pos(v);
    double x=p[0]*.00001,y=p[1]*.00001,z=p[2]*.00001;
    // The shared leg rig uses the same joint names but different bind
    // lengths. Match ankle, knee and hip height in the target frame.
    if (!upper) {
        // The target leg palette lacks the left femur's auxiliary joint.
        // Its parent (68) is the same upper leg on both rigs.
        for (auto& k:v.joint) if (k==140) k=68;
        const double calf=ramp((z-.08)/.42);
        const double hip=ramp((z-.704)/.045);
        const double side=x<0?-1.:1.;
        x=side*.116+(x-side*.129)*(.84+.055*calf+.073*hip);
        y=(y-.012)*(.86+.035*hip)+.012+.014+.018*calf;
        z=z<.039?z+.002:(z<.48?.041+(z-.039)*(.421/.441):.462+(z-.48)*(.413/.434));
    }
    // Meet the waistband on two round rings. The intervening strip is
    // stitched below with the exact endpoint positions and root weights.
    const double fade=upper?ramp((1.09-z)/.15):ramp((z-.842)/.088);
    if (fade>0 || hem) {
        const double cx=hem?p[0]*.00001:x,cy=hem?p[1]*.00001-.020:y-(upper?.020:.05116);
        double length=std::sqrt(cx*cx+cy*cy*1.6);
        if (length>.04) {
            const double target=upper?.143:.163;
            const double f=hem?1.:fade;
            x+=f*(target*cx/length-x);
            y+=f*((upper?.032:.035)+target*cy/length-y);
        }
    }
    if (upper && z<1.13) z=.991+(z-.930)*(.139/.200);
    if (!upper && z>.842) z=.842+(z-.842)*.82;
    if (hem) z=upper?.977:.952;
    // A gently scooped waist and a higher side seam for the briefs.
    const double belly=ramp((y-.035)/.091)*(1.-ramp(std::abs(x)/.155));
    z-=.024*belly*(upper?1.-ramp((z-.978)/.100):ramp((z-.854)/.096));
    if (hem || (upper?z<1.01:z>.914)) pin(v);
    v.x=static_cast<float>(x);v.y=static_cast<float>(y);v.z=static_cast<float>(z);
    return v;
}
struct Source {
    std::span<const Byte> bytes;
    unsigned vertices,normals,uv0,uv1,indices,count;
    bool upper;
    Vertex vertex(unsigned i) const {
        Vertex v{};
        const auto src=bytes.data();
        std::memcpy(&v,src+i*28,28);
        std::memcpy(&v.normal,src+normals+i*8,8);
        if (upper) {
            std::memcpy(v.uv,src+uv0+i*4,4);
            std::memcpy(v.uv1,src+uv1+i*4,4);
        }
        return v;
    }
    unsigned index(unsigned i) const {
        Word v;
        std::memcpy(&v,bytes.data()+indices+i*2,2);
        return v;
    }
};
using Ring=std::vector<Vertex>;
inline bool split(const Source& s,Panel& cloth,Panel& trim,Ring& ring) {
    trim.thirdUV=true;
    if (s.bytes.size()!=s.indices+2ull*s.count) return false;
    std::map<Pos,int> remap;
    std::vector<int> ids(s.vertices);
    std::vector<unsigned> src;
    std::vector<Vertex> rows;
    for (unsigned i=0;i<s.vertices;++i) {
        auto v=s.vertex(i);
        if (!valid(v,s.upper)) return false;
        const auto [it,added]=remap.emplace(pos(v),static_cast<int>(src.size()));
        if (added) src.push_back(i);
        ids[i]=it->second;rows.push_back(v);
    }
    std::map<std::pair<int,int>,unsigned> edges;
    for (unsigned i=0;i<s.count;i+=3) {
        for (unsigned j=0;j<3;++j) {
            const auto a=s.index(i+j),b=s.index(i+(j+1)%3);
            if (a>=s.vertices || b>=s.vertices) return false;
            ++edges[std::minmax(ids[a],ids[b])];
        }
    }
    std::vector<bool> hem(src.size());
    for (auto& [edge,n]:edges) if (n==1) hem[edge.first]=hem[edge.second]=true;
    for (unsigned i=0;i<s.vertices;++i) {
        Vertex& v=rows[i];
        const bool boundary=hem[ids[i]];
        v=fit(v,s.upper,boundary);
        if (boundary && src[ids[i]]==i) ring.push_back(v);
    }
    if (ring.size()!=(s.upper?116u:160u)) return false;
    // Split both sides at the same plane. A shared cut vertex guarantees
    // identical motion along the rim even at the UV seam.
    const auto level=[&](const Vertex& v) {
        if (s.upper) return grid(v.z)-110000;
        // Curved leg openings rise at the sides. Keep the seat and centre
        // covered, including in a bent pose. The material boundary has no
        // second surface underneath it.
        const double side=ramp((std::abs(double(v.x))-.028)/.137);
        const double front=ramp((v.y-.002)/.082);
        return grid(v.z)-grid(.766+.137*side+.023*front);
    };
    std::map<std::pair<unsigned,unsigned>,unsigned> cuts;
    auto cut=[&](unsigned a,unsigned b) {
        if (level(rows[a])>level(rows[b])) std::swap(a,b);
        const auto& lo=rows[a];const auto& hi=rows[b];
        const int left=-level(lo),right=level(hi);
        if (!left) return a;
        if (!right) return b;
        auto [it,created]=cuts.emplace(std::make_pair(a,b),static_cast<unsigned>(rows.size()));
        if (created) {
            auto v=left<=right?lo:hi;
            const double t=double(left)/(left+right);
            v.x=static_cast<float>(lo.x+t*(double(hi.x)-lo.x));
            v.y=static_cast<float>(lo.y+t*(double(hi.y)-lo.y));
            v.z=static_cast<float>(s.upper?1.10:lo.z+t*(double(hi.z)-lo.z));
            rows.push_back(v);
        }
        return it->second;
    };
    std::array<std::map<unsigned,Word>,2> output;
    for (unsigned i=0;i<s.count;i+=3) {
        for (int side=0;side<(s.upper?1:2);++side) {
            auto& dst=side?cloth:trim;
            Word polygon[6]{};int n=0;
            auto add=[&](unsigned id) {
                const auto [it,added]=output[side].emplace(id,static_cast<Word>(dst.vertices.size()));
                if (added) {
                    auto v=rows[id];
                    swatch(v,side!=0);
                    dst.vertices.push_back(v);
                }
                if (!n || polygon[n-1]!=it->second) polygon[n++]=it->second;
            };
            for (unsigned j=0;j<3;++j) {
                const auto a=s.index(i+j),b=s.index(i+(j+1)%3);
                const int l=level(rows[a]),r=level(rows[b]);
                if (side?l>=0:l<=0) add(a);
                if ((l<0 && r>0) || (l>0 && r<0)) add(cut(a,b));
            }
            for (int j=2;j<n;++j) dst.indices.insert(dst.indices.end(),{polygon[0],polygon[j-1],polygon[j]});
        }
    }
    return true;
}
// The original arms have an open loop on each side. Read their real
// positions, normals and bone influences from the installed game.
namespace pattern {
constexpr double pi=3.14159265358979323846;
struct V3 {
    double x,y,z;
    V3 operator-(V3 v) const {return {x-v.x,y-v.y,z-v.z};}
    V3 unit() const {
        double l=std::sqrt(x*x+y*y+z*z);
        return l>1.e-8?V3{x/l,y/l,z/l}:V3{0.,0.,1.};
    }
    V3 cross(V3 b) const {return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    std::uint32_t packed(bool normal) const {
        auto c=[](double a) {return std::uint32_t(std::lround(a*511.))&1023u;};
        return c(x)|(c(y)<<10)|(c(z)<<20)|(normal?1u<<30:0u);
    }
};
inline V3 point(const Vertex& v){return {v.x,v.y,v.z};}
inline double mix(double a,double b,double t) {return a+(b-a)*t;}
inline double angle(const Vertex& v) {
    const double a=std::atan2(-double(v.x),double(v.y)-.023);
    return a<0?a+2*pi:a;
}
using Shoulder=std::array<Vertex,152>;
inline bool shoulders(std::span<const Byte> bytes,Shoulder (&sides)[2]) {
    if(bytes.size()!=3523008) return false;
    Source s{bytes,59068,1653904,2126448,2362720,2835264,343872,true};
    std::map<Pos,unsigned> unique;
    std::vector<unsigned> order(s.vertices);
    for(unsigned i=0;i<s.vertices;++i) {
        auto v=s.vertex(i);
        if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z) ||
            std::abs(v.x)>.7f || std::abs(v.y)>.35f || v.z<.8f || v.z>1.5f) return false;
        order[i]=unique.emplace(pos(v),i).first->second;
    }
    std::map<std::pair<unsigned,unsigned>,int> edges;
    for(unsigned i=0;i<s.count;i+=3) {
        for(unsigned j=0;j<3;++j) {
            auto a=s.index(i+j),b=s.index(i+(j+1)%3);
            if(a>=s.vertices || b>=s.vertices) return false;
            auto x=order[a],y=order[b];
            edges[std::minmax(x,y)]+=x<y?1:-1;
        }
    }
    std::map<unsigned,unsigned> link;
    unsigned start[2]{};
    for(auto& [e,d]:edges) if(d) {
        auto a=e.first,b=e.second;
        if(d!=1 && d!=-1) return false;
        if((d<0)!=(s.vertex(a).x<0)) std::swap(a,b);
        if(!link.emplace(a,b).second) return false;
        unsigned& low=start[s.vertex(a).x>0];
        if(!low || s.vertex(a).z<s.vertex(low).z) low=a;
    }
    if(link.size()!=304) return false;
    for(int side:{0,1}) {
        auto i=start[side];
        for(auto& v:sides[side]) {
            auto it=link.find(i);
            if(it==link.end()) return false;
            v=s.vertex(i);i=it->second;link.erase(it);
            if(!valid(v,true) || v.z<1.14f || v.z>1.405f || (v.x>0)!=bool(side)) return false;
        }
        if(i!=start[side] || sides[side][18].y<.095f || sides[side][76].z<1.39f) return false;
    }
    return link.empty();
}
inline Vertex blend(const Vertex& a,const Vertex& b,double t) {
    if(t<=0) return a;
    if(t>=1) return b;
    Vertex v{};
    v.x=float(mix(a.x,b.x,t));v.y=float(mix(a.y,b.y,t));v.z=float(mix(a.z,b.z,t));
    double w[148]{};
    for(unsigned i=0;i<8;++i) {
        if(a.weight[i]) w[a.joint[i]]+=(1.-t)*a.weight[i];
        if(b.weight[i]) w[b.joint[i]]+=t*b.weight[i];
    }
    for(unsigned i=0;i<8;++i) {
        const auto p=std::max_element(w,w+148);
        v.weight[i]=Byte(std::lround(*p));v.joint[i]=v.weight[i]?Byte(p-w):v.joint[0];*p=0;
    }
    return v;
}
inline Vertex trunk(double x,double y,double z) {
    Vertex v{};v.x=float(x);v.y=float(y);v.z=float(z);
    const double shoulder=ramp((std::abs(x)-.032)/.09)*ramp((z-1.21)/.16);
    const double neck=ramp((z-1.32)/.1)*(1.-ramp((std::abs(x)-.016)/.062));
    const double ribs=1.-ramp((z-1.105)/.12);
    std::fill_n(v.joint,8,Byte{5});
    v.joint[1]=x>0?6:36;v.joint[2]=30;v.joint[3]=4;v.joint[4]=3;
    v.weight[0]=Byte(std::lround(255.-140.*shoulder-110.*neck-104.*ribs));
    v.weight[1]=Byte(std::lround(208.*shoulder));v.weight[2]=Byte(std::lround(167.*neck));
    v.weight[3]=Byte(std::lround(142.*ribs));v.weight[4]=Byte(std::lround(38.*ribs));
    return v;
}
struct Node { Vertex v;double cover;bool rim; };
struct Cut {
    std::vector<Node> nodes;
    std::vector<std::array<unsigned,3>> faces;
    unsigned add(Vertex v,double cover,bool rim=false) {
        nodes.push_back({v,cover,rim});return unsigned(nodes.size()-1);
    }
    void quad(unsigned a,unsigned b,unsigned c,unsigned d,bool reverse) {
        if(reverse)std::swap(b,d);
        faces.push_back({a,b,c});faces.push_back({a,c,d});
    }
    void frames() {
        std::vector<V3> n(nodes.size(),V3{});
        for(auto tri:faces) {
            auto p=point(nodes[tri[0]].v);
            auto f=(point(nodes[tri[1]].v)-p).cross(point(nodes[tri[2]].v)-p);
            for(auto id:tri){n[id].x+=f.x;n[id].y+=f.y;n[id].z+=f.z;}
        }
        for(size_t i=0;i<nodes.size();++i) if(!nodes[i].rim) {
            const auto normal=n[i].unit();
            auto t=V3{0,0,1}.cross(normal);
            if(t.x*t.x+t.y*t.y<.000001)t=V3{0,1,0}.cross(normal);
            nodes[i].v.normal=normal.packed(true);
            nodes[i].v.tangent=t.unit().packed(false);
        }
    }
    // Split at the fabric edge once. Each side uses an identical copy
    // of the cut position, normal and skinning weights.
    bool emit(Panel& cloth,Panel& skin) {
        frames();
        for(auto& node:nodes) if(std::abs(node.cover)<.00028)node.cover=0;
        std::map<std::pair<unsigned,unsigned>,unsigned> crossings;
        std::map<unsigned,Word> ids[2];
        auto edge=[&](unsigned a,unsigned b) {
            if(a>b)std::swap(a,b);
            const auto [it,newEdge]=crossings.emplace(std::make_pair(a,b),unsigned(nodes.size()));
            if(newEdge) {
                const double f=nodes[a].cover/(nodes[a].cover-nodes[b].cover);
                if(f==0.) it->second=a;
                else if(f==1.) it->second=b;
                else {
                    auto v=blend(nodes[a].v,nodes[b].v,f);
                    v.normal=nodes[f<.5?a:b].v.normal;v.tangent=nodes[f<.5?a:b].v.tangent;
                    add(v,0);
                }
            }
            return it->second;
        };
        for(auto tr:faces) for(int side:{0,1}) {
            auto& dst=side?cloth:skin;
            Word q[6]{};int count=0;
            auto push=[&](unsigned k) {
                const auto [it,added]=ids[side].emplace(k,Word(dst.vertices.size()));
                if(added) {
                    auto v=nodes[k].v;
                    swatch(v,side!=0);
                    dst.vertices.push_back(v);
                }
                if(!count || q[count-1]!=it->second) q[count++]=it->second;
            };
            for(int i=0;i<3;++i) {
                unsigned a=tr[i],b=tr[(i+1)%3];
                bool here=nodes[a].cover>0,there=nodes[b].cover>0;
                if(here==bool(side))push(a);
                if(here!=there)push(edge(a,b));
            }
            if(count>1 && q[0]==q[count-1]) --count;
            for(int i=2;i<count;++i)dst.indices.insert(dst.indices.end(),{q[0],q[i-1],q[i]});
        }
        return cloth.vertices.size()<65536 && skin.vertices.size()<65536;
    }
};
// Sample the installed tank top in its own pose. A transverse slice
// intersects the fabric multiple times at the hem. Use the outer surface
// and account for both sides of the shoulder, rather than a neck cylinder.
struct Tank {
    static constexpr int nx=84,na=226;
    struct Cell {double radius=0; Vertex binding{};};
    std::vector<Cell> grid;
    static double theta(const Vertex& v) {
        return std::atan2(v.z-1.185,v.y+.027);
    }
    static int column(const Vertex& v) {return int(std::lround(std::abs(v.x)*500.));}
    static int row(const Vertex& v) {return int(std::lround((theta(v)+.12)*64.));}
    explicit Tank(const Source& s):grid(2*nx*na) {
        for(unsigned i=0;i<s.vertices;++i) {
            auto v=s.vertex(i);
            if(v.z<1.166f)continue;
            auto x=column(v),a=row(v);
            if(x>=nx || a<0 || a>=na)continue;
            const double r=std::hypot(v.z-1.185,v.y+.027);
            auto& cell=grid[((v.x>0?na:0)+a)*nx+x];
            if(cell.radius<r)cell={r,v};
        }
    }
    void match(Vertex& p,double influence) const {
        auto x=column(p),a=row(p);
        if(!influence || x>=nx || a<0 || a>=na)return;
        const double r=std::hypot(p.z-1.185,p.y+.027);
        if(r<.070)return;
        double sum=0,delta=0,best=0;
        Vertex ref{};
        for(int j=(std::max)(0,a-5);j<=(std::min)(na-1,a+5);++j)
            for(int k=(std::max)(0,x-6);k<=(std::min)(nx-1,x+6);++k) {
                auto& c=grid[((p.x>0?na:0)+j)*nx+k];
                if(!c.radius)continue;
                const double dx=(c.binding.x-p.x)*80.,da=(theta(c.binding)-theta(p))*13.;
                const double w=ramp(1.-dx*dx-da*da);
                if(w<=0)continue;
                if(w>best) {best=w;ref=c.binding;}
                sum+=w;delta+=w*(c.radius-r);
            }
        if(!sum)return;
        const double f=influence*ramp(sum/1.8);
        const double shift=std::clamp(delta/sum,-.020,.024)*f;
        auto fixed=blend(p,ref,.74*f);
        fixed.x=p.x;
        fixed.y=float(p.y+(p.y+.027)*shift/r);
        fixed.z=float(p.z+(p.z-1.185)*shift/r);
        p=fixed;
    }
};
// Pattern stations follow each arm from the front of the armhole over
// the shoulder to the back. The centre line rolls under the native neck.
struct Station {int i;double y,z;};
constexpr Station line[]={
    {7,.147,1.179},{12,.150,1.202},{18,.150,1.228},{25,.139,1.256},
    {30,.120,1.280},{36,.093,1.306},{40,.078,1.324},{45,.061,1.339},
    {50,.046,1.350},{56,.032,1.358},{62,.015,1.363},{69,-.010,1.367},
    {76,-.033,1.368},{81,-.052,1.365},{85,-.069,1.359},{90,-.080,1.346},
    {95,-.085,1.328},{100,-.087,1.307},{105,-.086,1.278},{110,-.082,1.251},
    {115,-.077,1.221},{120,-.072,1.188}
};
inline Vertex mid(int i) {
    int j=1;
    while(line[j].i<i)++j;
    auto a=line[j-1],b=line[j];
    double f=double(i-a.i)/(b.i-a.i);
    return trunk(0,mix(a.y,b.y,f),mix(a.z,b.z,f));
}
inline bool tailor(Panel& cloth,Panel& skin,std::span<const Byte> armBytes,const Source& source) {
    Shoulder sides[2]{};
    if(!shoulders(armBytes,sides))return false;
    Cut cut;
    const Tank tank(source);
    std::map<Pos,Vertex> loop;
    for(auto v:skin.vertices) if(grid(v.z)==110000)loop.emplace(pos(v),v);
    if(loop.size()<180 || loop.size()>295)return false;
    std::vector<unsigned> waist,border;
    for(auto& [k,v]:loop)waist.push_back(cut.add(v,-.025,true));
    constexpr int width=40;
    std::array<unsigned,2*width+1> previous{};
    for(int i=7;i<=120;++i) {
        std::array<unsigned,2*width+1> row{};
        auto c=mid(i);
        for(int k=-width;k<=width;++k) {
            const auto& v=sides[k>0][i];
            const double t=std::abs(double(k)/width);
            const double a=std::abs(double(v.x));
            const double front=1.-ramp((i-43.)/22.);
            const double low=1.-ramp((i-15.)/29.);
            const double arc=t*t*(.60+.40*t*t);
            double x=t*a;
            double y=mix(c.y,v.y,arc);
            double z=mix(c.z,v.z,t*t);
            const double bell=16.*t*t*(1.-t)*(1.-t);
            y+=bell*(.011*front*ramp((i-7.)/10.)*(1.-ramp((i-18.)/18.))+.004*low);
            y-=bell*.004*ramp((i-89.)/10.);
            const double crown=ramp((i-48.)/19.)*(1.-ramp((i-81.)/14.));
            z+=.009*bell*crown;
            // Two opaque cups with a low centre bridge. Continue to the
            // back as slim straps, with no strip crossing the neck.
            const double strap=.076+.015*ramp((i-31.)/36.)-.060*ramp((i-80.)/34.);
            const double axis=(std::min)(strap,a*.848);
            const double half=.0064;
            const double below=(std::max)(0.,1.290-z);
            const double inner=.006+.070*ramp((z-1.170)/.120);
            const double widthOut=.0064+.42*below;
            double cover=half-std::abs(x-axis);
            if(i<42 && z<1.29) {
                const double cup=(std::min)(x-inner+.0064,axis+widthOut-x);
                cover=(std::max)(cover,cup);
            }
            if(i==7)cover=(std::max)(cover,.126-x);
            if(i==120)cover=half-std::abs(x-axis);
            cover=(std::min)(cover,(1.-t)*a-.003);
            const double piping=.00155*ramp((cover+.003)/.005)*(1.-ramp((t-.88)/.12));
            y+=piping*(front*2.-1.)*(1.-crown);
            z+=piping*crown;
            auto p=trunk(k<0?-x:x,y,z);
            const double crownZone=ramp((i-30.)/18.)*(1.-ramp((i-87.)/12.));
            const double shoulder=ramp((t-.48)/.23);
            const double follow=mix(.86,shoulder,crownZone)*(1.-ramp((t-.78)/.22))*ramp((i-7.)/6.)*(1.-ramp((i-108.)/12.));
            tank.match(p,follow);
            const double bridge=.004*ramp((cover+.004)/.006)*crownZone;
            p.z+=float(bridge*crown);
            p.y+=float(bridge*(1.-crown)*(1.-2.*ramp((i-66.)/14.)));
            // The visible neck can end much higher than the facial mesh's
            // bounds. Continue the same surface into the head, tapering
            // inside its lower cross sections. Keep the straps outside.
            const double across=double(p.x)/1.015;
            const double along=double(p.y)+.004;
            const double radius=std::hypot(across,along);
            const double lift=ramp((.079-radius)/.052)*ramp((p.z-1.28)/.055);
            if (lift>0.) {
                const double target=1.480-.006*along/.06;
                p.z=float(mix(p.z,target,lift));
                auto followNeck=trunk(p.x,p.y,p.z);
                // Joint 30 is the last shared neck joint in this palette.
                const double hinge=ramp((p.z-1.374)/.078);
                followNeck.weight[0]=Byte(std::lround(255.*(1.-hinge)));
                followNeck.weight[1]=0;
                followNeck.weight[2]=Byte(255-followNeck.weight[0]);
                followNeck.weight[3]=followNeck.weight[4]=0;
                p=blend(p,followNeck,ramp((p.z-1.366)/.079));
            }
            const double mixArm=ramp((t-.54)/.46);
            auto out=blend(p,v,mixArm);
            if(std::abs(k)!=width){out.x=p.x;out.y=p.y;out.z=p.z;}
            auto id=cut.add(out,cover,std::abs(k)==width);
            row[k+width]=id;
            if(i==7 || i==120)border.push_back(id);
        }
        if(i>7) for(int k=0;k<2*width;++k)
            cut.quad(previous[k],row[k],row[k+1],previous[k+1],false);
        previous=row;
    }
    for(auto& s:sides) for(int j=121;j<159;++j)
        border.push_back(cut.add(s[j%152],-.005,true));
    auto theta=[&](unsigned k){return angle(cut.nodes[k].v);};
    auto order=[&](unsigned x,unsigned y){return theta(x)<theta(y);};
    std::sort(waist.begin(),waist.end(),order);
    std::sort(border.begin(),border.end(),order);
    // Follow the native side contour down to the rib band.
    auto prior=border;
    for(int j=1;j<=11;++j) {
        std::vector<unsigned> row;
        const double f=j/11.;
        for(unsigned id:border) {
            const auto& v=cut.nodes[id].v;
            const double a=theta(id),cs=std::cos(a),sn=std::sin(a);
            const double z=mix(v.z,1.105,f);
            double x=mix(v.x,-.132*sn,f);
            double y=mix(v.y,.026+cs*(cs>=0?.122:.088),f);
            const double rise=1.-ramp((z-1.122)/.040);
            const double bottom=.0085-std::abs(z-1.139);
            const double u=std::abs(double(x));
            double cover=bottom;
            if(cs>.25) {
                const double h=1.182+.014*ramp(u/.039);
                cover=(std::max)(cover,(std::min)({h-z,z-1.130,.127-u-.0025*ramp((1.184-z)/.025)}));
            } else if(cs<-.22) {
                const double axis=.031+.004*rise;
                cover=(std::max)(cover,(std::min)(.0064-std::abs(u-axis),z-1.130));
            }
            const double edge=.0016*ramp((bottom+.003)/.004);
            x-=sn*edge;y+=cs*edge;
            auto base=trunk(x,y,z);
            auto r=blend(v,base,ramp(f*1.7));
            r.x=base.x;r.y=base.y;r.z=base.z;
            row.push_back(cut.add(r,cover));
        }
        for(size_t k=0;k<row.size();++k) {
            const size_t next=(k+1)%row.size();
            cut.quad(row[k],row[next],prior[next],prior[k],false);
        }
        prior=std::move(row);
    }
    size_t i=0,j=0;
    while(i<waist.size() || j<prior.size()) {
        auto a=waist[i%waist.size()],b=prior[j%prior.size()];
        auto next=[&](auto& ring,size_t k) {
            return k+1==ring.size()?2*pi+theta(ring[0]):theta(ring[k+1]);
        };
        if(j==prior.size() || (i<waist.size() && next(waist,i)<next(prior,j))) {
            ++i;cut.faces.push_back({a,waist[i%waist.size()],b});
        } else {++j;cut.faces.push_back({a,prior[j%prior.size()],b});}
    }
    return cut.emit(cloth,skin);
}
} // namespace pattern
inline bool make(std::span<const Byte> upper,std::span<const Byte> lower,std::span<const Byte> arms,Suit& panels) {
    Ring bottom,top;
    if (!split({upper,18183,509136,654608,727344,800080,99756,true},panels[0],panels[1],top) ||
        !split({lower,38419,1075744,1383104,1536784,1844144,218304,false},panels[2],panels[3],bottom)) return false;
    if (!pattern::tailor(panels[0],panels[1],arms,{upper,18183,509136,654608,727344,800080,99756,true})) return false;
    // Leave the original arm resources and their pose controllers together.
    const auto angle=[](const Vertex& v) {
        double a=std::atan2(v.y-.033,double(v.x));
        return a<0?a+6.283185307179586:a;
    };
    const auto order=[&](const Vertex& a,const Vertex& b){return angle(a)<angle(b);};
    std::sort(bottom.begin(),bottom.end(),order);std::sort(top.begin(),top.end(),order);
    auto& band=panels[2];
    const auto start=band.vertices.size();
    for (auto* row:{&bottom,&top}) for (auto v:*row) {
        swatch(v,true);band.vertices.push_back(v);
    }
    size_t i=0,j=0;
    auto a=[&](){return static_cast<Word>(start+i%bottom.size());};
    auto b=[&](){return static_cast<Word>(start+bottom.size()+j%top.size());};
    while (i<bottom.size() || j<top.size()) {
        const Word x=a(),y=b();
        const bool advance=j==top.size() || (i<bottom.size() &&
            (i+1==bottom.size()?6.283185307179586+angle(bottom[0]):angle(bottom[i+1])) <
            (j+1==top.size()?6.283185307179586+angle(top[0]):angle(top[j+1])));
        if (advance) {++i;band.indices.insert(band.indices.end(),{x,a(),y});}
        else {++j;band.indices.insert(band.indices.end(),{x,b(),y});}
    }
    for (const auto& p:panels) if (p.indices.empty() || p.vertices.size()>=65536) return false;
    return true;
}
} // namespace swim
