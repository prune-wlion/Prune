// Offline sampling of the production pose mixers; uses no live input or desktop.
#include "life.h"
#include "secret.h"
#include "door_gestures.h"
#include <cassert>
#include <cstdio>
#include <array>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <vector>
#include <string>
using namespace prune;
namespace {
struct Frame {
    Pose p;
    OrbPoint h;
    auto read()const{
        return std::array<float,25>{p.yaw,p.pitch,p.roll,p.lift,p.stretch,p.sway,p.bend,p.eyeOpen,p.eyeWide,p.gazeX,p.gazeY,
          p.curl,p.mouth,p.rub,p.dab,p.lag,p.tapLeft,p.tapRight,p.orbRadius,p.orbPulse,p.dent,p.tuck,h.x,h.y,h.z};
    }
};
using Signature=decltype(Frame{}.read());
float distance(const Signature& a,const Signature& b,int& axis){
    float d=0;
    for(unsigned k=0;k<a.size();++k){
        assert(std::isfinite(a[k])&&std::isfinite(b[k]));
        float v=std::abs(k<3?std::remainder(a[k]-b[k],6.28318531f):a[k]-b[k]);
        if(v>d){d=v;axis=int(k);}
    }
    return d;
}
int frames=0,tracks=0;
std::ofstream csv("animation-audit.csv");
template<class F> void check(const char* kind,int id,int actor,float length,F sample){
    ++tracks;
    int axis=-1,at=-1;
    float peak=0,shift=0;
    for(int speed:{24,60,144}){
        int n=int(std::ceil(speed*length));
        auto before=sample(0.f).read(),first=before;
        for(int f=1;f<=n;++f){
            float u=float(f)/n;
            auto now=sample(u).read();
            ++frames;
            int k=-1;
            float value=distance(before,now,k);
            if(speed==144&&value>peak){peak=value;axis=k;at=f;}
            shift=std::max(shift,distance(first,now,k));
            before=now;
        }
    }
    csv<<kind<<","<<id<<","<<actor<<","<<length<<","<<shift<<","<<peak<<","<<axis<<","<<at/144.f<<"\n";
    assert(shift>.0005f&&peak<.18f);
}
}
int main(){
    csv<<"family,id,actor,duration,excursion,peak_step_144hz,channel,seconds\n";
    Character p,z;z.little=true;z.pos.crawler(true);
    for(auto a:{&p,&z}){
        a->pos.screens({{0,0,1600,960,96}});a->pos.gravity(true);a->pos.restore(a==&p?480:574,940,64,true);
    }
    Performance show;Friendship f;
    for(int gesture=0;gesture<15;++gesture){
        int last=-1,first=-1;
        for(int pass=0;pass<2;++pass){
            int seen=0;
            for(int k=0;k<3;++k){
                int index=show.responseId(gesture);
                assert(Performance::pointer(index)&&Performance::cast(index)==1+gesture/5);
                int base=120+gesture/5*10+gesture%5;
                seen|=index==65+gesture?1:index==base?2:index==base+5?4:0;
                assert(index!=last);
                if(!k){assert(index!=first);first=index;}
                last=index;
            }
            assert(seen==7);
        }
        Performance quick{},slow{};
        quick.path.strength=.88f;
        assert(quick.responseId(gesture)!=slow.responseId(gesture));
    }
    for(int i=15;i<19;++i)assert(show.responseId(i)==65+i);
    for(int ticket=0;ticket<MoveDeck::Count;++ticket){
        assert(life::ticketID(life::lifeID(ticket))==ticket);
        if(ticket>=MoveDeck::Extra){
            auto n=life::lifeID(ticket);
            assert(n>=life::added&&n<life::count);
            assert(Performance::cast(life::previewID(n))==MoveDeck::cast(ticket));
            assert(life::name(n)[0]);
        }
    }
    for(int id=0;id<Performance::total;++id){
        show.preview=id;
        for(int i:{0,1})if(Performance::cast(id)&(1<<i)){
            auto length=Performance::duration(id);
            check("desktop",id,i,length,[&](float u){
                Frame a;
                show.stamp=u*length;p.orbit.phase=.72f*show.stamp;
                show.apply(f,p,z,i,0,0,a.p,a.h);return a;
            });
        }
    }
    for(int i:{0,1}){
        for(int id=0;id<signals::Count;++id)
            check("signal",id,i,signals::info(id).duration,[&](float u){
                Frame a;signals::apply(id,i,u,i?-1:1,1,a.p,a.h);return a;
            });
        for(int id=0;id<=15;++id){
            const bool wipe=id==15;
            float length=id==11||wipe?9.6f:5.5f;
            check("secret",id,i,length,[&](float u){
                Frame a;secretPose(wipe?11:id,u*length,i,1,a.p,wipe,true);return a;
            });
        }
        for(int id=0;id<world::doorCount;++id)if(world::doorGroup(id)==2||world::doorGroup(id)==i)
            check("door",id,i,5.8f,[&](float u){
                auto g=world::doorPose(id,i,u);return Frame{g.pose,g.hand};
            });
    }
    // Match every added trajectory against all the old studies and each
    // other. Exclude the orbit's fixed clock from the signature.
    for(int n=90;n<Performance::total;++n)
        for(int j=0;j<n;++j)if(Performance::cast(j)==Performance::cast(n)){
            int differences=0;
            for(int k=1;k<60;++k)for(int actor:{0,1})if(Performance::cast(n)&(1<<actor)){
                auto at=[&](int id){
                    float t=k*Performance::duration(id)/60;
                    auto p=Performance::at(id,actor,t,1,actor?-1:1,.37f,1,.57f,.33f);
                    return Frame{p,Orbit::at(p.orbAngle)}.read();
                };
                int axis=0;if(distance(at(j),at(n),axis)>.06f)++differences;
            }
            assert(differences>=6);
        }
    std::printf("PASS %d tracks %d timed samples. Distinct desktop replies, 15x3 pointer rotation, ticket mapping.\n",tracks,frames);
}
