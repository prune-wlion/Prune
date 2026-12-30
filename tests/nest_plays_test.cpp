// Run from the source root. No renderer, HWND, input hook or save folder.
// g++ -std=c++17 -O2 -Wall -Wextra -Isrc tests/nest_plays_test.cpp src/model.cpp src/octopus.cpp -o nest_plays_test.exe
#include "nest_prune.h"
#include "nest_zy.h"
#include "nest_duo.h"
#include "nest_extra.h"
#include "octopus.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace {
using namespace prune;
using namespace prune::world;
using PropMesh=sculpt::Mesh;
constexpr float rugX=216,ground=408,depth=63;
constexpr int seconds=6,syncHz=12,last=seconds*syncHz;
constexpr int rates[]={24,60,144};

struct Actor {
    Pose pose{};
    OrbPoint hand=Orbit::at(.23f);
    float x,y=ground,z=depth,h;
    Actor(int actor,bool pair)
        :x(rugX+(pair?(actor?36.f:-36.f):0.f)),h(actor?45.f:54.f){}
    auto signature()const{
        const auto& p=pose;
        return std::array{x/h,y/h,z/h,p.yaw,p.pitch,p.roll,p.stretch,p.lift,p.sway,
            p.eyeOpen,p.eyeWide,p.gazeX,p.gazeY,p.dent,p.dentX,p.dentY,p.bend,p.curl,
            p.tuck,p.mouth,p.irritation,p.rub,p.dab,p.lag,p.wallTurn,p.tapLeft,p.tapRight,
            p.contactLeft,p.contactRight,p.orbPulse,p.orbAngle,p.orbRadius,hand.x,hand.y,hand.z};
    }
};
using Track=decltype(Actor(0,false).signature());
using Sequence=std::array<std::array<Track,2>,last+1>;
float distance(const Track& a,const Track& b){
    float peak=0;
    for(size_t i=0;i<a.size();++i)peak=std::max(peak,std::abs(b[i]-a[i]));
    return peak;
}
int rate=0,actor=-1;
float phase=0;
void check(bool ok,const char* msg){
    if(!ok)throw std::runtime_error(msg);
}
Actor sample(const State& s,int id,PropMesh* mesh){
    Actor a(actor,playGroup(id)==2);
    const float w=sculpt::gate(phase,0,.13f,.87f,1);
    Play p{s,actor,id,phase,w,a.h,a.x,a.y,a.z,a.pose,a.hand,mesh};
    playScore(p);
    a.x=p.x;a.y=p.y;a.z=p.z;
    for(float n:a.signature())check(std::isfinite(n),"nonfinite pose or satellite");
    check(a.pose.stretch>-.6f&&a.pose.stretch<.75f,"invalid axial scale");
    check(a.x>30&&a.x<W-30&&a.y>=ground-65&&a.y<=ground+1&&std::abs(a.z)<185,
          "actor outside rug stage");
    if(!w)check(a.signature()==Actor(actor,playGroup(id)==2).signature(),"non-neutral endpoint");
    return a;
}
void verifyMesh(const PropMesh& m,float& floor){
    check(m.indices.size()%3==0,"partial triangle");
    check(m.indices.empty()==m.vertices.empty(),"unreferenced prop mesh");
    for(auto i:m.indices)check(i<m.vertices.size(),"bad triangle index");
    for(const auto& v:m.vertices){
        auto p=v.p;
        check(std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z),"nonfinite prop");
        const float n=sculpt::dot(v.n,v.n);
        check(n>.97f&&n<1.03f,"invalid prop normal");
        check(v.mat.alpha>=0&&v.mat.alpha<=1,"invalid opacity");
        check(p.x>=0&&p.x<=W&&p.y>=0&&p.y<=H&&std::abs(p.z)<=216,"prop outside house");
        floor=std::max(floor,p.y);
    }
    check(floor<=cube::foot+.05f,"prop crossed the floorboards");
    if(phase==0||phase==1)check(m.vertices.empty(),"prop left behind at endpoint");
}

// Follow the position math in assets/prune.hlsl on the two real meshes.
// The eye meshes, orbit and props are deliberately excluded from the body gap.
float innerEdge(const prune::Mesh& mesh,const Actor& a,bool zy){
    const auto& p=a.pose;
    const float c=std::cos(p.yaw),s=std::sin(p.yaw);
    const float cp=std::cos(p.pitch),sp=std::sin(p.pitch);
    const float cr=std::cos(p.roll),sr=std::sin(p.roll);
    const float cw=std::cos(p.wallTurn),sw=std::sin(p.wallTurn);
    const float widen=1/std::sqrt(1+p.stretch);
    float edge=zy?W:0;
    for(const auto& b:mesh.vertices){
        if(zy&&b.eye<=2.5f)continue;
        float tx=b.x*c+b.z*s,tz=b.z*c-b.x*s,ty=b.y*cp+tz*sp;
        float x=tx*cr-ty*sr,y=tx*sr+ty*cr,z=tz*cp-b.y*sp;
        if(zy){
            float lock=1-sculpt::step(b.y,-.91f,-.30f);
            x+=(tx-x)*lock;y+=(b.y-y)*lock;z+=(tz-z)*lock;
            y=std::max(y,std::min(-1.f,b.y));
        }
        if(p.dent){
            float dx=x-p.dentX,dy=y-p.dentY;
            float dent=.19f*p.dent*std::exp(-5.5f*(dx*dx+dy*dy))*std::clamp(.7f+.38f*z,0.f,1.f);
            x*=1-.33f*dent;y*=1-.33f*dent;
        }
        const float u=(y+1)*.5f;
        x=x*widen+2*u*u*p.bend;
        if(zy)x=x*cw-((y+1)*(1+p.stretch)-1)*sw;
        x=a.x+(x+2*p.sway)*(.5f*a.h)*(zy?1-p.tuck:1);
        check(std::isfinite(x),"nonfinite native skin");
        edge=zy?std::min(edge,x):std::max(edge,x);
    }
    check(edge>0&&edge<W,"invalid native body extent");
    return edge;
}
struct Bodies {
    prune::Mesh fruit=makeBody(),zy=makeOctopus();
    float gap(const Actor& a,const Actor& b){
        shapeOctopus(zy,b.pose,seconds*phase,.24f);
        return innerEdge(zy,b,true)-innerEdge(fruit,a,false);
    }
};

struct Stats {
    float floor=0,gap=W,motion[2]{};
    size_t peak=0;
    int frames=0;
};

void run(int id,Sequence& sequence,Bodies& bodies,Stats& result){
    const bool pair=playGroup(id)==2;
    const int first=playGroup(id)==0||pair?0:1,end=playGroup(id)==0?1:2;
    State s;
    layout(s,0);
    for(int j=first;j<end;++j){
        auto& p=s.pet[j];
        p.site=Inside;p.furniture=Rug;p.play=id;
        p.x=Actor(j,pair).x;p.worldY=ground;p.depth=depth;
    }
    // Sample either side of the on/off gates as well as the two exact endpoints.
    // A hard snap cannot hide behind a special case for w == 0.
    for(float u:{.0001f,.9999f}){
        phase=u;rate=0;s.time=seconds*u;
        for(int j=first;j<end;++j)s.pet[j].phase=phase;
        for(actor=first;actor<end;++actor)
            check(distance(Actor(actor,pair).signature(),sample(s,id,nullptr).signature())<.001f,
                  "pose snaps at boundary");
    }
    PropMesh m;
    for(int hz:rates){
        rate=hz;
        const int count=hz*seconds;
        for(int frame=0;frame<=count;++frame){
            phase=float(frame)/count;
            s.time=phase*seconds;
            const bool aligned=(frame%(hz/syncHz))==0;
            for(int j=first;j<end;++j)s.pet[j].phase=phase;
            m.clear();
            Actor a[2]={{0,pair},{1,pair}};
            for(actor=first;actor<end;++actor){
                const auto vertices=m.vertices.size(),indices=m.indices.size();
                a[actor]=sample(s,id,&m);
                if(pair&&actor)check(m.vertices.size()==vertices&&m.indices.size()==indices,
                                    "second actor duplicated shared props");
                auto tr=a[actor].signature();
                check(tr==sample(s,id,nullptr).signature(),"pose depends on mesh output");
                if(aligned){
                    auto& expected=sequence[frame/(hz/syncHz)][actor];
                    if(hz==rates[0])expected=tr;
                    else check(distance(expected,tr)<1e-5f,"pose changed with frame rate");
                }
                auto diff=distance(Actor(actor,pair).signature(),tr);
                result.motion[actor]=std::max(result.motion[actor],diff);
            }
            actor=-1;
            verifyMesh(m,result.floor);
            result.peak=std::max(result.peak,m.vertices.size());
            ++result.frames;
            if(pair){
                // Include every sampled maximum contraction even if the
                // actors' closest centers and their widest poses differ.
                float gap=bodies.gap(a[0],a[1]);
                result.gap=std::min(result.gap,gap);
                check(gap>=0,"duet body projections overlap");
            }
        }
    }
    for(actor=first;actor<end;++actor)check(result.motion[actor]>.02f,"stationary participant");
    actor=-1;
}
bool distinct(const Sequence& a,const Sequence& b){
    int changed=0;
    for(int i=1;i<last;++i)
        if(std::max(distance(a[i][0],b[i][0]),distance(a[i][1],b[i][1]))>.02f)++changed;
    return changed>=3;
}
}

int main(){
    Bodies bodies;
    std::vector<Sequence> data(playCount);
    std::array<bool,playCount> passed{};
    int failures=0,total=0,comparisons=0;
    float minGap=W;
    for(int id=0;id<playCount;++id){
        Stats r;
        try{
            run(id,data[id],bodies,r);
            for(int prev=0;prev<id;++prev)if(passed[prev]&&playGroup(id)==playGroup(prev)){
                if(!distinct(data[id],data[prev])){
                    std::printf("duplicate with id %d\n",prev);
                    throw std::runtime_error("duplicate movement");
                }
                ++comparisons;
            }
            passed[id]=true;total+=r.frames;
            minGap=std::min(minGap,r.gap);
            std::printf("PASS id=%02d frames=%d peak=%zu maxY=%.2f motion=%.3f/%.3f",
                        id,r.frames,r.peak,r.floor,r.motion[0],r.motion[1]);
            if(playGroup(id)==2)std::printf(" minGap=%.3f",r.gap);
            std::puts("");
        }catch(const std::exception& e){
            ++failures;
            std::printf("FAIL id=%02d actor=%d hz=%d u=%.6f gap=%.3f maxY=%.3f %s\n",
                        id,actor,rate,phase,r.gap,r.floor,e.what());
        }
    }
    std::printf("%s %d/90 plays, %d phase samples at 24/60/144 Hz, %d trajectory comparisons, "
                "minimum duet gap %.3f\n",failures?"FAIL":"PASS",playCount-failures,total,comparisons,minGap);
    return failures?1:0;
}
