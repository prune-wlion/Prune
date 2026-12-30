// Native pick rays, mechanical responses, story stamps and daylight.
// Calls the production room meshes directly. No window or input synthesis.
#include "nest_keepsakes.h"
#include "home_attention.h"
#include <cassert>
#include <cstdio>
#include <cmath>

using namespace prune::world;
using Solid=prune::sculpt::Mesh;
using V=prune::sculpt::V;
namespace {
void checkTap(State& s,Room& room,const Solid& shell,V target,float yaw,float tolerance,float when,bool toggle=false){
    Solid live,front,before;
    s.yaw=yaw*radian;
    room.feedback.age=1;
    room.model(live,s,false);
    cube::rug(live,s);
    cube::entry(live,s,0);
    room.model(front,s,true);
    auto p=NestCamera(s).project(target.x,target.y,target.z);
    room.model(before,s,false);
    assert(room.tap(s,p.x,p.y,shell,live,front));
    auto& f=room.feedback;
    float error=length(V{f.x,f.y,f.z}-target);
    std::printf("yaw %.0f   picked %.1f, %.1f, %.1f   distance %.2f\n",yaw,f.x,f.y,f.z,error);
    assert(error<tolerance);
    State sample=s;
    for(int i:{0,1}){
        auto& pet=sample.pet[i];pet.site=Inside;pet.x=i?269:195;
        pet.worldY=389;pet.action=Idle;
    }
    HomeAttention notice;
    assert(notice.hear(f,sample));
    assert(notice.actors==3);
    notice.tick(.63f,sample);
    for(int i:{0,1}){
        prune::Pose p;
        prune::FaceRig rig;
        notice.look(sample,i,p,rig);
        assert(rig.weight>.75f&&p.lift==0);
    }
    sample.pet[0].action=Sleep;
    sample.pet[1].action=Stride;
    notice.tick(.02f,sample);
    assert(notice.actors==0);
    f.age=when;
    room.model(live,s,false);
    assert(before.vertices.size()==live.vertices.size());
    int changed=0;
    for(size_t j=0;j<live.vertices.size();++j){
        auto& a=before.vertices[j];
        auto& b=live.vertices[j];
        if(length(a.p-target)>39)continue;
        if(length(a.p-b.p)>.08f||a.mat.rgb!=b.mat.rgb)++changed;
    }
    assert(changed>2);
    if(toggle){
        assert(!room.feedback.active());
        checkTap(s,room,shell,target,yaw,tolerance,when);
    }
}
void verify(){
    State s;layout(s,0);
    s.time=2.14;
    Room room;
    Solid shell;
    room.shell(shell,s);cube::foundation(shell,s);
    checkTap(s,room,shell,{130,255,-82},0,7,1,true); // tuning detent
    checkTap(s,room,shell,{106,215,-124},0,12,1,true); // reading light
    checkTap(s,room,shell,{240,309,-179},0,6,.07f); // centre photograph
    checkTap(s,room,shell,{286,339,-186},0,14,.2f); // steaming cup
    checkTap(s,room,shell,{211,373,-167},0,7,.2f); // drawer
    checkTap(s,room,shell,{232,278,186},180,14,.07f); // kettle
    for(int side:{1,-1}){
        s.prefs.docking=side;
        room.shell(shell,s);cube::foundation(shell,s);
        checkTap(s,room,shell,{side==1?35.f:397.f,253,side==1?120.f:119.f},-side*90.f,12,.07f);
    }
    auto stamps=[&]{
        Solid cards;
        keepsakes::prints(cards,s,{},0,0);
        int n=0;
        for(auto& v:cards.vertices){
            assert(v.mat.rgb>>24==1);
            n+=v.mat.finish==prune::sculpt::Glow;
        }
        return n;
    };
    int last=stamps();assert(!last);
    for(auto id:keepsakes::memory){
        ++s.stories[id];
        int n=stamps();
        assert(n>last);
        ++s.stories[id];
        assert(stamps()==n);
        last=n;
    }
    // Sort both drawers as a resident would. The allowed walking strip
    // starts at z=-125 and the widest expanded body occupies 29 units.
    auto& a=s.pet[0];a.site=Inside;a.weight=1;a.phase=.5f;a.action=Sort;
    Room::Feedback f{};
    f.age=.2f;f.x=211;f.y=373;f.z=-167;
    Solid moving;
    keepsakes::domestic(moving,s,f,{});
    int checked=0;
    for(auto& v:moving.vertices){
        if(v.p.y>360){assert(v.p.z<-154);++checked;}
    }
    assert(checked>0);
    std::puts("PASS domestic objects, side reversal, story stamps and drawer clearance");
}
}
int main(){std::setbuf(stdout,nullptr);verify();}
