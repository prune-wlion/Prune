#include "../src/octopus.h"
#include "../src/bean_motion.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <numeric>

using namespace prune;
namespace {
void topology(const Mesh& m) {
    std::vector<int> parent(m.vertices.size());
    std::iota(parent.begin(),parent.end(),0);
    auto root=[&](int a){while(parent[a]!=a) a=parent[a];return a;};
    std::map<std::pair<int,int>,int> body;
    int faces=0;
    for(size_t i=0;i<m.indices.size();i+=3) {
        bool skin=m.vertices.at(m.indices[i]).eye==3;
        if(skin)++faces;
        for(int j=0;j<3;++j){
            int a=m.indices[i+j],b=m.indices[i+(j+1)%3];
            assert(a!=b && m.vertices.at(a).eye==m.vertices.at(b).eye);
            parent[root(a)]=root(b);
            if(skin) ++body[std::minmax(a,b)];
        }
    }
    for(auto edge:body)assert(edge.second==2);
    std::map<int,int> parts;
    for(size_t i=0;i<parent.size();++i)++parts[root(i)];
    assert(parts.size()==3);
    const int count=parts.at(root(0));
    assert(count-int(body.size())+faces==2);
    int n=(int(parent.size())-count)/2;
    assert(n>100 && parts.at(root(count))==n && parts.at(root(count+n))==n);
    std::printf("zy single closed skin: %d vertices, %d triangles, Euler 2. Two eyes of %d vertices each.\n",count,faces,n);
}
void validate(const Mesh& m,float edge=.12f,float floor=-1.01f) {
    float low=1;
    for(const auto& a:m.vertices) {
        assert(std::isfinite(a.nx)&&std::isfinite(a.ny)&&std::isfinite(a.nz));
        float n=a.nx*a.nx+a.ny*a.ny+a.nz*a.nz;
        assert(std::abs(n-1)<1e-5f);
        assert(std::abs(a.x)<1.49f && a.y<1.01f && a.y>=floor && std::abs(a.z)<1.32f);
        low=std::min(low,a.y);
    }
    assert(low<-.98f);
    for(size_t i=0;i<m.indices.size();i+=3) {
        auto a=m.vertices.at(m.indices[i]);
        auto b=m.vertices.at(m.indices[i+1]);
        auto c=m.vertices.at(m.indices[i+2]);
        float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
        float u=c.x-a.x,v=c.y-a.y,w=c.z-a.z;
        float normal=(y*w-z*v)*a.nx+(z*u-x*w)*a.ny+(x*v-y*u)*a.nz;
        assert(normal>0);
        if (a.eye==3) assert(x*x+y*y+z*z<edge*edge);
    }
}
void raisedLobes(const Mesh& rest) {
    // The original single skin and two eyes. A separate wiping mesh must
    // not sneak in through either makeOctopus() or a later pose update.
    assert(rest.vertices.size()==12618+2*241);
    assert(rest.indices.size()==3*(25232+2*440));
    Mesh m=rest;
    for(float side:{-1.f,1.f}) {
        std::vector<Vertex> raised;
        for(float dab:{0.f,1.f}) {
            float previous=0;
            for(int i=0;i<=40;++i) {
                const float amount=1-std::abs(i-20)/20.f;
                Pose p;
                p.rub=side*amount;
                p.dab=dab*amount;
                p.mouth=amount;
                shapeOctopus(m,p,0,0);
                assert(m.vertices.size()==rest.vertices.size()&&m.indices==rest.indices);
                validate(m);
                float lift=0,opposite=0,floor=1,reach=0;
                int moved=0;
                for(size_t j=0;j<m.vertices.size();++j) {
                    auto& a=rest.vertices[j];
                    auto& b=m.vertices[j];
                    assert(a.eye==b.eye);
                    if(a.eye!=3)continue;
                    float dx=b.x-a.x,dy=b.y-a.y,dz=b.z-a.z;
                    // A short fold can reach forward, but cannot become a
                    // long arm, even diagonally within the axis-aligned box.
                    assert(dx*dx+dz*dz<.43f*.43f);
                    assert(dy<.50f);
                    if(!amount)assert(dx*dx+dy*dy+dz*dz<1.e-10f);
                    if(a.y>-.37f)continue;
                    if(a.x*side<-.22f) {
                        floor=std::min(floor,b.y);
                        opposite=std::max(opposite,dy);
                    }
                    if(a.x*side>.22f&&a.z>0) {
                        lift=std::max(lift,dy);
                        if(dy>.12f)++moved;
                        if(i==20&&dab>0) {
                            auto& base=raised.at(j);
                            reach=std::max({reach,b.z-base.z,side*(b.x-base.x)});
                        }
                    }
                }
                assert(floor<-.98f);
                assert(std::abs(lift-previous)<.085f);
                previous=lift;
                if(i==20) {
                    assert(lift>.20f&&lift>opposite+.12f&&moved>20);
                    if(!dab)raised=m.vertices;
                    else assert(reach>.015f);
                }
            }
        }
    }
    std::puts("PASS 164 native lobe poses: lift, dab, opposite stance, return and original topology");
}

void taps(const Mesh& rest) {
    auto m=rest;
    for(float side:{-1.f,1.f}) for(float down:{-.045f,0.f,.105f}) {
        auto previous=rest;
        for(int i=0;i<=120;++i) {
            const float amount=std::sin(6.2831853f*i/120);
            Pose p;
            (side<0?p.tapLeft:p.tapRight)=amount;
            (side<0?p.contactLeft:p.contactRight)=down;
            shapeOctopus(m,p,0,0);
            assert(m.indices==rest.indices&&m.vertices.size()==rest.vertices.size());
            // A depressed outer lobe stretches the same triangles over a
            // larger vertical range. Check winding and the local floor.
            validate(m,.17f,-1-2*std::max(0.f,down));
            float low=1,tipX=0,lift=0,centre=1;
            for(size_t k=0;k<m.vertices.size();++k) {
                const auto &a=rest.vertices[k],&b=m.vertices[k],&c=previous.vertices[k];
                assert(std::abs(b.y-c.y)<.085f&&std::abs(b.x-c.x)<.015f);
                if(side*a.x<.48f||a.eye==5) {
                    assert(a.x==b.x&&a.y==b.y&&a.z==b.z);
                    centre=std::min(centre,b.y);
                }
                if(side*a.x>.87f) {
                    if(b.y<low){low=b.y;tipX=side*b.x*.5f;}
                    lift=std::max(lift,.5f*(b.y-a.y));
                }
            }
            assert(centre<-.998f);
            if(i==30)assert(lift>.13f&&lift<.17f&&low>-.66f);
            if(amount<=-.36f) {
                assert(std::abs(low+1+2*down)<.003f);
                assert(std::abs(tipX-zyTapX)<.05f);
            }
            previous=m;
        }
    }
    for(int i=0;i<96;++i) {
        Pose p;
        p.tapLeft=std::sin(.21f*i);p.tapRight=-p.tapLeft;
        p.contactLeft=.105f;p.contactRight=-.045f;p.lag=std::cos(.18f*i);
        shapeOctopus(m,p,i*.07f,1);
        validate(m,.17f,-1.21f);
        for(const auto& v:m.vertices)if(v.x>-.48f)assert(v.y>=-1);
    }
    std::puts("PASS 822 short-lobe taps: planted centre, both sides, surface tracking, continuity and normals");
}
}
int main() {
    auto m=makeOctopus();
    const auto rest=m;
    topology(m);
    validate(m);
    raisedLobes(rest);
    taps(rest);
    for(int frame=0;frame<96;++frame) {
        Pose drag;
        const float t=frame/12.f;
        drag.irritation=1;
        drag.eyeOpen=.39f+.18f*std::sin(2*t);
        drag.eyeWide=1.24f;drag.curl=.06f;
        drag.gazeX=.74f*std::cos(t);drag.gazeY=.55f;
        drag.rub=.925f*std::sin(t);
        drag.dab=.49f*std::abs(drag.rub);
        drag.lag=std::sin(2*t);
        shapeOctopus(m,drag,t,1);
        validate(m);
    }
    m=rest;
    std::puts("PASS 96 drag frames, original eyes tilted on the crown and alternating native kicks");
    assert(m.vertices.size()<15000 && m.indices.size()/3<30000);
    auto top=std::max_element(m.vertices.begin(),m.vertices.end(),[](auto a,auto b){return a.x<b.x;});
    assert(top->x>1.25f && top->x<1.40f);
    std::printf("zy: %zu vertices, %zu triangles, rest width/height %.3f\n",m.vertices.size(),m.indices.size()/3,top->x);
    auto first=std::find_if(m.vertices.begin(),m.vertices.end(),[](auto v){return v.eye==5;});
    int disk=int(m.vertices.end()-first)/2;
    for(int i=0;i<10;i++){
        shapeOctopus(m,beanPortrait(i),0,0);
        validate(m);
        if(i==BeanMotion::Focused){
            for(int k=0;k<disk;k++) {
                auto a=first[k],b=first[k+disk];
                assert(std::abs(a.x+.636f-b.x)<1.e-5f && std::abs(a.y-b.y)<1.e-5f);
            }
        }
    }
    int lifts=0;
    for(int i=0;i<480;++i) {
        Pose p;
        p.gazeX=std::sin(.173f*i);
        p.gazeY=std::cos(.19f*i);
        p.eyeOpen=.66f+.55f*std::cos(.47f*i);
        p.eyeWide=1+.24f*std::sin(.22f*i);
        p.curl=std::sin(.143f*i);
        p.lag=std::cos(.13f*i);
        shapeOctopus(m,p,i*.137f,i%3==0?0:i%3==1?.35f:1,i<240?1:-1,i*.071f);
        assert(m.vertices.size()==rest.vertices.size() && m.indices==rest.indices);
        validate(m);
        bool moved=false;
        for(int k=0;k<first-m.vertices.begin();k++){
            if(rest.vertices[k].y<-.91f && m.vertices[k].y>rest.vertices[k].y+.026f)moved=true;
        }
        lifts+=moved;
    }
    assert(lifts>250);
    // Track an actual front lobe through stance and recovery in both directions.
    auto toe=std::min_element(rest.vertices.begin(),rest.vertices.end(),[](auto a,auto b){
        auto score=[](auto v){return v.y+(v.z<.3f||v.x<0?3.f:0.f);};
        return score(a)<score(b);
    });
    int k=int(toe-rest.vertices.begin());
    float phase=-1.65f*std::sin(2*std::atan2(toe->x,toe->z));
    for(float d:{-1.f,1.f}){
        shapeOctopus(m,{},0,0,d,phase-.18f);
        Vertex a=m.vertices[k];
        shapeOctopus(m,{},0,0,d,phase+.18f);
        Vertex b=m.vertices[k];
        assert(a.y<-.99f&&b.y<-.99f);
        assert((b.x-a.x)*d<-.059f);
        shapeOctopus(m,{},0,0,d,phase+3.14f);
        assert(m.vertices[k].y-a.y>.10f);
    }
    std::puts("PASS planted lobe counter-travels the body, clears floor only on recovery");
    std::printf("PASS 10 expressions, focused symmetry, 480 deformation and crawl frames, continuous floor contact.\n");
}
