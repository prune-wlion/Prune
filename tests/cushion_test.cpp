#include "sculpt.h"
#include <cassert>
#include <array>
#include <cstdio>
#include <map>
#include <utility>

namespace prune {
void cushion(sculpt::Mesh&,bool,float,float,float,float,float,float);
}
namespace {
using namespace prune::sculpt;
constexpr float cx=180,floorY=140;

struct Limits {
    float low=1000,back=0,front=0,seat=0,side=0;
    int eyes=0,berries=0;
};

Limits inspect(const Mesh& m,float half,bool shared,float reveal) {
    assert(!m.indices.empty()&&m.indices.size()%3==0&&m.vertices.size()<10000);
    Limits b;
    for(const auto& v:m.vertices) {
        const float h=floorY-v.p.y;
        assert(std::isfinite(h)&&std::isfinite(v.p.x)&&std::isfinite(v.p.z));
        assert(std::abs(v.p.z)<100 && v.mat.finish==Plush && v.mat.alpha==1);
        assert(std::abs(length(v.n)-1)<.0002f);
        b.low=std::min(b.low,h);
        if(v.p.z>50)b.front=std::max(b.front,h);
        if(v.p.z< -55)b.back=std::max(b.back,h);
        if(std::abs((v.p.x-cx)/half-(shared?.38f:0.f))<.05f&&std::abs(v.p.z)<6)
            b.seat=std::max(b.seat,h);
        b.side=std::max(b.side,std::abs(v.p.x-cx));
        if(v.mat.rgb==0xffefcfu)++b.eyes;
        if(v.mat.rgb==0x642957u)++b.berries;
    }
    assert(b.low>=-.001f&&b.low<.01f);
    assert(b.front<41*reveal&&b.front>27*reveal);
    assert(b.back>63*reveal&&b.back<103*reveal);
    assert(b.side<half*std::sqrt(reveal)*1.03f);
    assert((b.eyes>0)==shared&&(b.berries>0)==shared);
    for(size_t i=0;i<m.indices.size();i+=3) {
        for(int j=0;j<3;j++)assert(m.indices[i+j]<m.vertices.size());
        const V a=m.vertices[m.indices[i]].p,b=m.vertices[m.indices[i+1]].p,c=m.vertices[m.indices[i+2]].p;
        assert(length(cross(b-a,c-a))>1e-9f);
    }
    return b;
}
void closed(const Mesh& m) {
    // Piping has split normals at its two end caps. Weld equal positions
    // before checking the opposite winding of each shared edge.
    std::map<std::array<float,3>,int> ids;
    std::vector<int> welded;
    for(const auto& v:m.vertices)
        welded.push_back(ids.emplace(std::array<float,3>{v.p.x,v.p.y,v.p.z},int(ids.size())).first->second);
    std::map<std::pair<int,int>,int> edges;
    for(size_t i=0;i<m.indices.size();i+=3)for(int j=0;j<3;j++) {
        const int a=welded[m.indices[i+j]],b=welded[m.indices[i+(j+1)%3]];
        assert(a!=b);++edges[{a,b}];
    }
    for(const auto& e:edges) {
        const auto opposite=std::make_pair(e.first.second,e.first.first);
        assert(e.second==1&&edges.count(opposite)&&edges.at(opposite)==1);
    }
}
}

int main() {
    using namespace prune;
    using namespace prune::sculpt;
    Mesh m;
    int checked=0;
    for(bool shared:{false,true}) {
        const float half=shared?145.f:80.f;
        m.clear();cushion(m,shared,cx,floorY,half,0,0,0);
        assert(m.vertices.empty()&&m.indices.empty());
        cushion(m,shared,cx,floorY,half,1,0,0);
        closed(m);
        auto empty=inspect(m,half,shared,1);
        auto triangles=m.indices;
        m.clear();
        cushion(m,shared,cx,floorY,half,1,1,0);
        auto loaded=inspect(m,half,shared,1);
        assert(loaded.seat>12&&loaded.seat<16&&empty.seat>loaded.seat+4);
        assert(loaded.side>empty.side);
        std::printf("%s: %zu vertices, seat %.2f to %.2f, front %.2f and back %.2f\n",
                    shared?"sofa":"cushion",m.vertices.size(),empty.seat,loaded.seat,loaded.front,loaded.back);
        for(int i=0;i<=96;i++){
            const float u=float(i)/96,r=.018f+.982f*step(u,0,.5f);
            m.clear();
            cushion(m,shared,cx,floorY,half,r,step(u,.15f,.75f),std::sin(6*pi*u));
            inspect(m,half,shared,r);
            assert(m.indices==triangles);
            ++checked;
        }
        m.clear();m.ellipsoid({2,3,4},{1,1,1},{0x456789});
        const auto count=m.vertices.size();
        const auto start=m.indices.size();
        cushion(m,shared,cx,floorY,half,1,1,-1);
        assert(m.vertices.front().mat.rgb==0x456789);
        for(size_t i=start;i<m.indices.size();i++)assert(m.indices[i]>=count);
    }
    std::printf("PASS %d dynamic poses of the single and shared cushion, embroidered geometry, closed shells, floor and append checks.\n",checked);
}
