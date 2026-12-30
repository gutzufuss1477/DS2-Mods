#include "preview.h"
#include "overlay.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <span>

namespace wardrobe {
namespace {
struct Block {const wchar_t* file; unsigned long long offset; DWORD packed,dst,size;};
struct Range {int pos; DWORD n;};
struct Surface {unsigned id,start,n,stride,index,count;};
#include "preview_data.h"
struct V {
    float x,y,z;
    V operator+(V v) const {return {x+v.x,y+v.y,z+v.z};}
    V operator-(V v) const {return {x-v.x,y-v.y,z-v.z};}
    V operator*(float k) const {return {x*k,y*k,z*k};}
    V normal() const {return *this*(1.f/std::sqrt(std::max(1.e-20f,x*x+y*y+z*z)));}
    V cross(V b) const {return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
};
DWORD rgb(float r,float g,float b) {
    auto c=[](float x){return DWORD(std::clamp(x,0.f,255.f));};
    return (c(r)<<16)|(c(g)<<8)|c(b);
}
V tint(bool bandit,unsigned i) {
    if (bandit) {
        if (i==0 || i==14 || i==15 || i==52 || i==56 || i==59 || i==51) return {144,143,120};
        if (i>=41 && i<=48) return {251,193,55};
        if (i==82) return {193,152,123};
        if (i==83) return {91,99,100};
        if (i==84 || i==50 || i==53) return {67,77,79};
        if (i==49 || i==54 || i==27 || i==78 || i==79) return {95,111,119};
        if (i==80 || i==58 || i==28) return {93,90,75};
        if (i==62 || i==63 || i==69 || i==70 || i==71 || i==13 || i==64) return {151,126,84};
        if (i==76 || i==77) return {165,110,61};
        return {106,122,131};
    }
    if (i==64) return {193,152,123};
    if (i==1 || i==2 || i==3 || i==39) return {171,179,181};
    if (i==63 || i==65 || i==0 || i==12 || i==37 || i==38) return {58,71,83};
    if (i==9 || i==10 || (i>=13 && i<=18)) return {233,174,57};
    return {75,96,108};
}
struct Mesh {
    unsigned slot;
    bool fixed;
    V color;
    std::vector<V> pos,norm;
    std::vector<unsigned short> triangles;
};
struct Vertex {float x,y,z,light;};
}
struct Scene {
    bool ready=false;
    std::vector<Mesh> meshes;
    bool load(const wchar_t* path,bool bandit) {
        const auto root=std::filesystem::path(path).parent_path()/L"LocalCacheWinGame"/L"package";
        const auto blocks=bandit?std::span<const Block>(banditBlocks):std::span<const Block>(porterBlocks);
        const auto ranges=bandit?std::span<const Range>(banditRanges):std::span<const Range>(porterRanges);
        const auto surfaces=bandit?std::span<const Surface>(banditSurfaces):std::span<const Surface>(porterSurfaces);
        std::vector<BYTE> pool(blocks.back().dst+blocks.back().size);
        for (auto& b:blocks) {
            if (size_t(b.dst)+b.size>pool.size() ||
                !porter::readBlock((root/b.file).c_str(),b.offset,b.packed,pool.data()+b.dst,b.size)) return false;
        }
        std::vector<BYTE> raw;
        for (auto& range:ranges) {
            if (range.pos<0) {
                auto n=raw.size();raw.resize(n+range.n);
                if (!porter::fillStitches(raw.data()+n,range.n)) return false;
            } else {
                if (size_t(range.pos)+range.n>pool.size()) return false;
                raw.insert(raw.end(),pool.data()+range.pos,pool.data()+range.pos+range.n);
            }
        }
        if (!porter::digest(raw.data(),DWORD(raw.size()),bandit?banditDigest:porterDigest)) return false;
        for (const auto& s:surfaces) {
            if (s.stride<sizeof(V) || s.index+size_t(s.count)*2>raw.size() || s.count%3 ||
                s.start+size_t(s.stride)*s.n!=s.index) return false;
            auto& m=meshes.emplace_back();
            m.slot=s.id;m.fixed=fixedModelPart(bandit,s.id);m.color=tint(bandit,s.id);
            m.pos.resize(s.n);m.norm.resize(s.n);m.triangles.resize(s.count);
            for (unsigned i=0;i<s.n;++i) std::memcpy(&m.pos[i],raw.data()+s.start+i*s.stride,sizeof(V));
            std::memcpy(m.triangles.data(),raw.data()+s.index,2*s.count);
            for (size_t i=0;i<s.count;i+=3) {
                auto a=m.triangles[i],b=m.triangles[i+1],c=m.triangles[i+2];
                if (a>=s.n || b>=s.n || c>=s.n) return false;
                auto n=(m.pos[b]-m.pos[a]).cross(m.pos[c]-m.pos[a]).normal();
                for (auto j:{a,b,c}) m.norm[j]=m.norm[j]+n;
            }
            for (auto& n:m.norm) n=n.normal();
        }
        return true;
    }
    // One reusable color and depth pass per figure. Never bake a switchable
    // part into it, including the bandit's alternative face cover.
    struct Camera {
        int w{},h{};
        float angle{},zoom{},center{};
        bool operator==(const Camera&) const = default;
    } camera;
    std::vector<DWORD> backdrop;
    std::vector<float> baseDepth;
    std::vector<float> depth;
    void renderParts(const Preview& p,bool fixed,DWORD* im,std::vector<float>& zbuffer) const {
        const int w=p.w,h=p.h;
        const float scale=p.zoom*std::min(w/1.52f,h/1.97f);
        const float sn=std::sin(p.angle),cs=std::cos(p.angle);
        std::vector<Vertex> pts;
        for (const auto& m:meshes) {
            if (m.fixed!=fixed || (!fixed && !modelVisible(p.figure==Figure::bandit,m.slot,p.look))) continue;
            pts.resize(m.pos.size());
            for (size_t i=0;i<m.pos.size();++i) {
                auto v=m.pos[i],n=m.norm[i];
                const float nx=-cs*n.x+sn*n.y,nz=sn*n.x+cs*n.y;
                float key=std::max(0.f,-.52f*nx+.64f*n.z+.56f*nz);
                float rim=std::max(0.f,.84f*nx+.45f*n.z-.32f*nz);
                float light=.38f+.16f*n.z+.68f*key+.34f*rim;
                pts[i]={.5f*w+scale*(-cs*v.x+sn*v.y),.5f*h+scale*(p.center-v.z),
                        sn*v.x+cs*v.y,light};
            }
            for (size_t i=0;i<m.triangles.size();i+=3) {
                auto a=pts[m.triangles[i]],b=pts[m.triangles[i+1]],c=pts[m.triangles[i+2]];
                const float ax=b.x-a.x,ay=b.y-a.y,bx=c.x-a.x,by=c.y-a.y;
                float det=ax*by-bx*ay;
                if (std::abs(det)<.001f) continue;
                const int left=std::max(0,int(std::min({a.x,b.x,c.x}))),right=std::min(w-1,int(std::max({a.x,b.x,c.x})));
                const int top=std::max(0,int(std::min({a.y,b.y,c.y}))),bottom=std::min(h-1,int(std::max({a.y,b.y,c.y})));
                const float du=by/det,dv=-ay/det;
                for (int y=top;y<=bottom;++y) {
                    float u=(left+.5f-a.x)*du-(y+.5f-a.y)*bx/det;
                    float v=(left+.5f-a.x)*dv+(y+.5f-a.y)*ax/det;
                    for (int x=left;x<=right;++x,u+=du,v+=dv) {
                        if (u<0 || v<0 || u+v>1) continue;
                        float z=a.z+(b.z-a.z)*u+(c.z-a.z)*v;
                        int k=y*w+x;
                        if (zbuffer[k]>=z) continue;
                        zbuffer[k]=z;
                        float li=a.light+(b.light-a.light)*u+(c.light-a.light)*v;
                        auto col=m.color*li;
                        im[k]=rgb(col.x+3,col.y+6,col.z+10);
                    }
                }
            }
        }
    }
    void renderBase(const Preview& p) {
        const int w=p.w,h=p.h;
        const float scale=p.zoom*std::min(w/1.52f,h/1.97f);
        baseDepth.assign(size_t(w)*h,-100.f);
        backdrop.resize(baseDepth.size());
        for (int y=0;y<h;++y) for (int x=0;x<w;++x) {
            float dx=(x-.5f*w)/w,dy=(y-.42f*h)/h;
            float glow=std::max(0.f,1.f-2.7f*(dx*dx+dy*dy));
            float ground=(y-.5f*h-(p.center+.03f)*scale)/(.037f*h);
            float ellipse=std::sqrt(ground*ground+dx*dx*9);
            float shine=std::abs(ellipse-1.f)<.018f?28.f:std::abs(ellipse-.84f)<.011f?16.f:0.f;
            backdrop[y*w+x]=rgb(10+glow*13,25+glow*36+shine,38+glow*43+shine);
        }
        renderParts(p,true,backdrop.data(),baseDepth);
    }
    void draw(Preview& p) {
        const int w=p.w,h=p.h;
        const Camera current{w,h,p.angle,p.zoom,p.center};
        if (current!=camera) {
            camera={};
            renderBase(p);
            camera=current;
            ++p.baseRenders;
        }
        p.image=backdrop;
        depth=baseDepth;
        auto* im=p.image.data();
        renderParts(p,false,im,depth);
        // While the camera is moving keep geometry and depth, defer the
        // eight-neighbour contact shadows until the final full-resolution frame.
        if (p.moving()) return;
        // Shadows depend on both passes and must never accumulate on the base.
        // Small contact shadows make overlapping straps legible in the neutral view.
        int r=std::max(2,h/130);
        for (int y=r;y<h-r;++y) for (int x=r;x<w-r;++x) {
            int k=y*w+x;
            if (depth[k]<-10.f) continue;
            int count=0;
            for (int j:{-r,r,-r*w,r*w,-r*w-r,-r*w+r,r*w-r,r*w+r}) {
                float delta=depth[k+j]-depth[k];
                count+=delta>.018f && delta<.24f;
            }
            const float f=1.f-.053f*count;
            DWORD c=im[k];im[k]=rgb(f*((c>>16)&255),f*((c>>8)&255),f*(c&255));
        }
    }
};
void Preview::turn(float radians) {angle=std::remainder(angle+radians,6.2831853f);dirty=true;}
void Preview::scale(float factor,float anchor) {
    float next=std::clamp(zoom*factor,1.f,3.5f);
    center=next<=1.f?.89f:std::clamp(center+(.5f-anchor)*1.97f*(1.f/zoom-1.f/next),.15f,1.65f);
    zoom=next;dirty=true;
}
void Preview::move(int x,int y,int width,int height) {
    turn(float(x-lastX)*5.3f/width);
    if (zoom>1.f) center=std::clamp(center+float(y-lastY)*1.97f/(height*zoom),.15f,1.65f);
    lastX=x;lastY=y;
}
void Preview::reset(bool rear) {angle=rear?3.14159265f:0.f;zoom=1.f;center=.89f;dirty=true;}
bool Preview::update(const wchar_t* file,const Looks& draft,int width,int height) noexcept try {
    if (!file || draft.sam() || width<=0 || height<=0) return false;
    auto& scene=scenes[draft.isBandit()?1:0];
    if (!scene) {
        scene=std::make_shared<Scene>();
        scene->ready=scene->load(file,draft.isBandit());
    }
    if (!scene->ready) return false;
    const float ratio=moving()?std::min({1.f,540.f/height,520.f/width}):
                                std::min({1.5f,1200.f/height,1152.f/width});
    const int nw=std::max(1,int(width*ratio)),nh=std::max(1,int(height*ratio));
    if (!dirty && lastMoving==moving() && w==nw && h==nh && look==draft.visual() && figure==draft.figure) return true;
    lastMoving=moving();w=nw;h=nh;figure=draft.figure;look=draft.visual();
    scene->draw(*this);dirty=false;return true;
} catch (...) {dirty=true;return false;}
}
