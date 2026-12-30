#include "sculpt.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#ifdef NIGHTCAP_VIEW
#include "renderer.h"
#endif

namespace prune {
void nightcap(sculpt::Mesh&,bool,float,float,float,float,float,float);
}

using prune::nightcap;
using namespace prune::sculpt;

static void check(const Mesh& mesh,bool shared,float w) {
    assert(mesh.vertices.size()>2000&&mesh.vertices.size()<6000);
    assert(mesh.indices.size()%3==0);
    float top=0,base=-1,nearZ=0,left=0,right=0;
    std::set<uint32_t> colours;
    std::map<std::pair<uint32_t,uint32_t>,int> edges;
    for(const auto& v:mesh.vertices) {
        const auto p=v.p;
        assert(std::isfinite(p.x+p.y+p.z)&&std::abs(length(v.n)-1)<.001f);
        assert(std::abs(p.z)<80&&std::abs(p.x)<w*1.50f);
        nearZ=std::max(nearZ,p.z);
        top=std::min(top,p.y);
        base=std::max(base,p.y);
        left=std::min(left,p.x);
        right=std::max(right,p.x);
        colours.insert(v.mat.rgb);
        assert(v.mat.alpha==1&&v.mat.finish!=Glass);
    }
    assert(nearZ>=60&&nearZ<=72&&top>-(shared?104.f:68.f)&&std::abs(base)<.001f);
    assert(shared?left<-w*1.14f:right>w*1.14f);
    assert(colours.count(0xfff2df));
    if(shared)assert(colours.count(0x725585)&&colours.count(0xffadb1)&&colours.count(0x623250));
    else assert(colours.count(0x5887d7)&&colours.count(0xffde88));
    for(size_t i=0;i<mesh.indices.size();i+=3) {
        const auto* t=mesh.indices.data()+i;
        for(int j=0;j<3;++j) {
            assert(t[j]<mesh.vertices.size());
            ++edges[{t[j],t[(j+1)%3]}];
        }
        const V a=mesh.vertices[t[0]].p,b=mesh.vertices[t[1]].p,c=mesh.vertices[t[2]].p;
        assert(length(cross(b-a,c-a))>1e-6f);
    }
    for(auto& [e,count]:edges)
        assert(count==1&&edges.at({e.second,e.first})==1);
}

#ifdef NIGHTCAP_VIEW
// Optional local Direct3D render to a PPM, independent of the live pets.
static void preview() {
    prune::Renderer render;
    render.init();
    Mesh mesh;
    for(int i=0;i<3;++i) {
        nightcap(mesh,false,92+312*i,94,48,1,i-1,.02f);
        nightcap(mesh,true,169+312*i,222,115,1,i-1,-.02f);
    }
    auto& frame=render.sculpted(mesh,1872,480,936,240,1);
    auto out=std::fopen("build/nightcap.ppm","wb");
    assert(out);
    std::fprintf(out,"P6\n%d %d\n255\n",frame.width,frame.height);
    for(int i=0;i<frame.width*frame.height;++i) {
        const auto p=frame.pixels[i];
        for(int bit:{16,8,0})std::fputc(((p>>bit)&255)+(255-(p>>24))*243/255,out);
    }
    std::fclose(out);
}
#endif

int main() {
    Mesh m;
    nightcap(m,true,0,0,115,0,0,0);
    assert(m.vertices.empty()&&m.indices.empty());
    for(bool shared:{false,true}) {
        const float w=shared?115.f:48.f;
        for(int sign:{-1,0,1}) {
            m.clear();
            nightcap(m,shared,0,0,w,1,sign,0);
            check(m,shared,w);
            Mesh half;
            half.ellipsoid({-12,7,11},{1,2,3},{0xff0000});
            const auto base=half.vertices.size();
            nightcap(half,shared,20,40,w,.5f,sign,.09f);
            assert(half.vertices.size()==base+m.vertices.size()&&half.vertices.front().p.z==14);
            for(size_t i=0;i<m.vertices.size();++i) {
                const V expected=V{20,40,0}+rotateZ(m.vertices[i].p,.09f)*.5f;
                assert(length(half.vertices[base+i].p-expected)<.0001f);
            }
        }
        Mesh prev=m;
        for(int f=0;f<=120;++f) {
            m.clear();
            nightcap(m,shared,0,0,w,1,std::cos(float(f)*tau/120),0);
            assert(prev.indices==m.indices&&prev.vertices.size()==m.vertices.size());
            for(size_t i=0;i<m.vertices.size();++i) {
                assert(length(prev.vertices[i].p-m.vertices[i].p)<1.20f);
                assert(dot(prev.vertices[i].n,m.vertices[i].n)>.99f);
            }
            std::swap(m,prev);
        }
        std::printf("PASS: %s nightcap, %zu vertices, %zu triangles, closed mesh, relief, anchor and 121 swing samples.\n",
                    shared?"shared":"solo",m.vertices.size(),m.indices.size()/3);
    }
#ifdef NIGHTCAP_VIEW
    preview();
#endif
}
