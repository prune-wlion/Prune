// Mesh-only tests. No window, graphics device or external assets needed.
#include "../src/dust.h"
#include "../src/friends.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <unordered_map>

namespace {
using namespace prune::sculpt;
using prune::sculptDust;

void require(bool ok,const char* error) {
    if(!ok)throw std::runtime_error(error);
}

struct Bounds {
    V lo={260,170,200},hi={};
    float alpha=0;
    V center()const {return (hi+lo)*.5f;}
    V span()const {return hi-lo;}
    bool contains(V p)const {return p.x>=lo.x&&p.x<=hi.x&&p.y>=lo.y&&p.y<=hi.y;}
    void include(V p) {
        lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
        hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
    }
};
using Parts=std::vector<Bounds>;

// Each closed surface occupies a contiguous vertex range. Find the end
// of its connected index span without depending on the mesh resolution.
Parts measure(const Mesh& mesh) {
    std::vector<uint32_t> reach(mesh.vertices.size());
    for(size_t i=0;i<mesh.indices.size();i+=3) {
        auto a=mesh.indices[i],b=mesh.indices[i+1],c=mesh.indices[i+2];
        auto first=std::min({a,b,c});
        auto& extent=reach.at(first);
        extent=std::max({extent,a,b,c});
    }
    Parts parts;
    Bounds part;
    uint32_t last=0;
    for(size_t i=0;i<reach.size();++i) {
        last=std::max(reach[i],last);
        auto& v=mesh.vertices[i];
        part.include(v.p);
        part.alpha=v.mat.alpha;
        if(i==last) {
            parts.push_back(part);
            part={};
        }
    }
    return parts;
}

struct Density { int seen=0,detached=0; };
Density density(const Parts& parts) {
    Density n;
    for(size_t i=1;i<parts.size();++i) {
        auto& p=parts[i];
        if(p.alpha<.33f||p.span().x<7)continue;
        ++n.seen;
        if(!parts.front().contains(p.center()))++n.detached;
    }
    return n;
}

void closed(const Mesh& mesh) {
    // Each edge must be traversed exactly once in each direction.
    std::unordered_map<uint64_t,int> edges;
    for(size_t i=0;i<mesh.indices.size();i+=3)for(int j=0;j<3;++j) {
        auto a=mesh.indices[i+j],b=mesh.indices[i+(j+1)%3];
        auto key=(uint64_t(std::min(a,b))<<32)|std::max(a,b);
        edges[key]+=a<b?1:65536;
    }
    for(auto edge:edges)require(edge.second==65537,"Open or duplicated edge");
}

void inspect(const Mesh& mesh,float t) {
    auto& vertices=mesh.vertices;
    auto& indices=mesh.indices;
    require(vertices.size()<=9500&&indices.size()%3==0,"Mesh budget or triangle count");
    for(auto& v:vertices) {
        require(v.p.x>5&&v.p.x<255&&v.p.y>5&&v.p.y<=167.001f&&
                v.p.z>0&&v.p.z<120,"Outside stage");
        require(std::abs(length(v.n)-1)<.0001f,"Invalid surface normal");
        require(v.mat.finish==Snow&&v.mat.alpha>0&&v.mat.alpha<=1,"Non-snow material");
        for(int i=0;i<24;i+=8)require(((v.mat.rgb>>i)&255)>=235,"Non-white tint");
    }
    for(size_t i=0;i<indices.size();i+=3) {
        auto a=indices[i],b=indices[i+1],c=indices[i+2];
        require(std::max({a,b,c})<vertices.size(),"Invalid index");
        auto& u=vertices[a];auto& v=vertices[b];auto& w=vertices[c];
        V area=cross(v.p-u.p,w.p-u.p);
        require(length(area)>1.e-7f,"Degenerate triangle");
        require(dot(area,u.n+v.n+w.n)>0,"Inward triangle winding");
    }
    if(t<.69f||t>5.38f)require(vertices.empty(),"Cloud persisted outside the fight");
    if(vertices.empty()) {
        require(t<2.21f||t>4.84f,"Missing cloud mid-fight");
        return;
    }
    // Every closed sphere contributes two to Euler's characteristic.
    int chi=int(vertices.size())-int(indices.size()/6);
    Parts parts=measure(mesh);
    require(!parts.empty()&&chi==2*int(parts.size()),"Incomplete dust surface");
    if(t>2.51f&&t<4.55f) {
        auto size=parts.front().span();
        require(size.x>98&&size.x<170&&size.y>64&&size.y<116,"Cloud silhouette");
        require(size.z>47&&size.z<95,"Insufficient depth");
        require(vertices.front().mat.alpha>.95f,"Core is too translucent");
        auto count=density(parts);
        require(count.seen>=6&&count.detached>=4,"Sparse rolling cloud");
    }
}

void lifetime() {
    auto capture=[](float t) {
        Mesh m;
        sculptDust(m,t);
        return measure(m);
    };
    const auto& hits=prune::PartnerGesture::strikes;
    // The first escaping lobe is isolated long enough to track its arc.
    auto puff=[&](float dt){return capture(hits[0]+dt).at(1);};
    auto a=puff(.05f),b=puff(.16f),c=puff(.27f),d=puff(.38f);
    auto first=b.center()-a.center(),last=d.center()-c.center();
    require(length(first)>length(last)*1.5f,"Missing deceleration");
    require(std::abs(cross(unit(first),unit(last)).z)>.1f,"Straight dust path");
    require(a.span().x<b.span().x&&b.span().x>d.span().x*1.5f&&d.alpha<b.alpha,
            "Puff must expand, shrink and fade");
    require(capture(hits[0]+.56f).empty(),"Dust survived the pause");
    auto burst=capture(hits[10]+.28f);
    float small=100,large=0;
    bool left=false,right=false,above=false;
    for(size_t i=1;i<burst.size();++i) {
        const auto& p=burst[i];
        if(p.alpha<.40f)continue;
        small=std::min(small,p.span().x);
        large=std::max(large,p.span().x);
        left|=p.center().x<60;
        right|=p.center().x>200;
        above|=p.center().y<75;
    }
    require(left&&right&&above&&large>2*small,"Missing split directions or size variation");
    require(capture(hits[10]+.54f).size()>=4,"Abrupt final dispersion");
    require(capture(hits[10]+.87f).empty(),"Dust persisted during reconciliation");
}

void verify() {
    Mesh mesh;
    for(int i=0;i<=1480;++i) {
        mesh.clear();
        float t=i/240.f;
        sculptDust(mesh,t);
        try {inspect(mesh,t);}
        catch(...) {std::fprintf(stderr,"t = %.4f s\n",t);throw;}
    }
    for(float t:prune::PartnerGesture::strikes) {
        mesh.clear();
        sculptDust(mesh,t+.18f);
        auto count=density(measure(mesh));
        require(count.seen>=3&&count.detached>=3,"Missing impact burst");
        closed(mesh);
    }
    lifetime();
    Mesh a,b,c;
    sculptDust(a,3.16f);
    sculptDust(b,3.34f);
    sculptDust(c,3.16f);
    require(a.indices==c.indices&&a.vertices.size()==c.vertices.size(),"Unstable topology");
    for(size_t i=0;i<a.vertices.size();++i)
        require(length(a.vertices[i].p-c.vertices[i].p)<.00001f,"Seeking changed geometry");
    // Compare a material diameter, so translation cannot pass for rotation.
    auto diameter=[](const Mesh& m) {
        return m.vertices.at(1522).p-m.vertices.at(1562).p;
    };
    require(dot(unit(diameter(a)),unit(diameter(b)))<.992f,"Cloud did not rotate");
    c.clear();
    sculptDust(c,std::numeric_limits<float>::quiet_NaN());
    require(c.vertices.empty(),"Unexpected geometry for invalid time");
}
}

int main() {
    try {verify();}
    catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
    std::puts("Dust mesh passed 1481 samples, 11 bursts, density and arc checks");
    return 0;
}
