// Production controller, no desktop handles, network or disk access.
#include "life_lab.h"
#include "gait_styles.h"
#include "expression_score.h"
#include "sleep_styles.h"
#include "toy_mesh.h"
#include <cstdio>
#include <cassert>
using namespace prune;
using namespace prune::life;
namespace {
constexpr float dt=1.f/60;
void ready(Lab& l){
    for(auto& m:l.brain.m)m.needs={.95f,.93f,.90f,.91f,.90f,.08f};
    l.brain.bond={.81f,.90f,.83f,.02f};
}
void reach(Lab& l,Step step){
    for(int i=0;i<60*45&&l.brain.link.step!=step;++i)l.tick(dt);
    assert(l.brain.link.step==step);
}
void invites(){
    for(int i:{0,1})for(int rest:{1,10}){
        Lab l;ready(l);
        auto& peer=l.world()[1-i].motion;
        peer.perform(Action::Rest);
        peer.tick(13-rest,0,0,false,0,0);
        assert(l.brain.request(l.world(),i,Meet));
        reach(l,rest==1?Reply:None);
        assert(l.brain.stats.timeouts==0);
        if(rest==10)assert(peer.restLeft()>9&&l.brain.m[i].node.goal==Stay);
    }
    for(int i:{0,1})for(int goal:{Pass,JoinNap}){
        Lab l;ready(l);
        auto& b=l.brain;auto& peer=b.m[1-i];
        peer.needs={.05f,.02f,0,0,0,0};
        b.bond={.4f,0,0,.95f};
        assert(b.request(l.world(),i,goal));
        reach(l,Declined);assert(peer.promised==goal);
        reach(l,None);
        ready(l);
        if(goal==JoinNap)for(auto& m:b.m)m.needs[Energy]=.4f;
        b.now=peer.revisit+1;b.socialDelay=0;
        b.decide(l.world(),1-i);
        assert(b.link.goal==goal&&b.link.lead==1-i&&peer.promised<0);
        l.world()[i].requestSleep();l.tick(dt);
        assert(!b.link.active()&&l.world()[i].wantsSleep());
    }
    puts("01-02 PASS short rest, 10s rest, renewed pass/nap, sleeping peer, both directions");
}
void props(){
    for(int side:{0,1}){
        int found=0;
        for(int seed=1;seed<=32;seed++){
            Lab l(seed);ready(l);
            if(side){l.z.pos.restore(550,l.z.pos.floorY(),53,true);}
            auto& b=l.brain;
            assert(b.request(l.world(),0,Pass));
            b.forceLose=true;reach(l,Seeking);
            found|=1<<b.link.finder;
            assert(!b.link.hidden&&b.prop.y<=b.prop.floor-b.prop.size*.49f);
            reach(l,Found);l.inject("interrupt",1);
            assert(!b.prop.present&&b.prop.item==-1);
        }
        assert(found==3);
    }
    for(bool hiding:{false,true}){
        int matched=0;
        for(int seed=1;seed<=32;++seed){
            Lab l(seed);ready(l);
            auto& b=l.brain;
            if(!hiding){
                l.z.pos.restore(l.z.pos.maxX(),l.z.pos.floorY(),53,true);
                l.p.pos.restore(l.z.pos.x()-96,l.p.pos.floorY(),64,true);
            }
            assert(b.request(l.world(),0,Pass));b.forceLose=!hiding;
            reach(l,Catching);
            while(b.link.step==Catching)l.tick(dt);
            if(hiding&&!b.link.hidden)continue;
            if(!hiding&&!b.link.boundary)continue;
            reach(l,Seeking);++matched;
            if(hiding){
                assert(b.prop.depth<0&&b.link.finder==1);
                assert(std::abs(b.prop.x-l.z.pos.x())>.55f*l.z.pos.height());
            }else{
                assert(b.prop.x==l.z.pos.maxX()&&b.link.finder==0);
            }
            reach(l,Returning);reach(l,None);
            assert(!b.prop.present);
        }
        assert(matched>0);
    }
    bool retry=false,failed=false,fixed=false;
    for(int seed=1;seed<=80;seed++){
        Lab l(seed);ready(l);
        auto& b=l.brain;
        assert(b.request(l.world(),seed%2,Help));
        reach(l,Using); assert(b.prop.item==0);
        if(seed==1){l.inject("interrupt",0);assert(!b.prop.present);continue;}
        for(int k=0;k<700&&b.link.step==Using;++k){
            if(b.link.tryingAgain)retry=true;
            float u=b.prop.u;
            if(!b.link.mended)assert(b.prop.rotor<.51f);
            else if(u>.85f)assert(b.prop.rotor>.86f);
            l.tick(dt);
        }
        assert(b.link.step==Returning);
        failed|=!b.link.mended;fixed|=b.link.mended;
    }
    assert(retry&&failed&&fixed);
    for(int i:{0,1}){
        Lab l;ready(l);
        auto& b=l.brain;
        b.m[i].toyLikes[7]=7;
        b.m[1-i].toyLikes[14]=7;
        assert(b.request(l.world(),i,Use)&&b.prop.item==7);
        b.interrupt(l.world(),"test");
        assert(b.request(l.world(),1-i,Use)&&b.prop.item==14);
    }
    for(int i:{0,1}){
        int received=0,shown=0;
        for(int seed=1;seed<=80;++seed){
            Lab l(seed);ready(l);auto& b=l.brain;
            b.m[i].toyLikes[0]=7;b.m[1-i].toyLikes[10]=7;
            assert(b.request(l.world(),i,Share));
            reach(l,Inspect);
            if(b.prop.item==10)++received;
            if(b.link.round==1)++shown;
            reach(l,Give);reach(l,None);
        }
        assert(received>40&&shown>0);
    }
    puts("03-05 PASS both catchers, tuck, edge recall, interrupt, stuck, retry, spin, toy tastes and sharing");
}
void follow(){
    Lab console,play;ready(console);ready(play);
    for(auto* l:{&console,&play}){
        auto& b=l->brain;
        b.m[0].needs[Energy]=.39f;
        b.link.goal=l==&play?PlayTogether:Console;
        b.release(l->world(),true);
    }
    assert(console.brain.bond[Trust]>play.brain.bond[Trust]);
    assert(console.brain.m[0].needs[Energy]>play.brain.m[0].needs[Energy]);
    assert(console.brain.m[1].wait<console.brain.m[0].wait);
    assert(play.brain.m[0].wait<play.brain.m[1].wait);
    faces::Actor peer;
    peer.take={1,-1,.61f,1,0};peer.family=faces::Investigate;
    for(int trial:{0,1,2}){
        faces::Actor a;
        Pose p,z;z.yaw=trial==1?1.f:-.31f;
        a.tick(dt,false,play.brain,true,1,true,trial==2,0,12,&peer,faces::Actor::facing(p,z,1));
        assert((a.reply>0)==(trial==0));assert((a.signal>0)==(trial==1));
    }
    for(bool little:{false,true}){
        GaitStyles g;
        for(int n=0;n<360;++n){
            float phase=std::remainder(n*.15f,6.2831853f);
            g.contact(dt,2,phase,true,n>160);
            g.tick(dt,little,2,play.brain.m[little],true);
            if(n==29)assert(g.encounter()==0);
            if(n==130)assert(g.encounter()==1);
            if(n>220)assert(g.encounter()==2);
        }
    }
    puts("06-08 PASS recovery order, conversation visibility, encounter changes on contact");
}
void sleep(){
    slumber::Stage s;
    auto normal=slumber::sample(slumber::Foreheads,19.31f,0,1,s);
    s.recallCatch=true;
    auto dream=slumber::sample(slumber::Foreheads,19.31f,0,1,s);
    assert(dream.z.tapLeft>normal.z.tapLeft+.2f);
    for(float t=8;t<=18;t+=.1f)
        assert(std::abs(slumber::sample(slumber::ChinRest,t,0,1,s).p.roll)<.001f);
    for(int kind:{0,1,2}){
        Lab l; l.hour=kind==0?23:12;
        l.p.requestSleep();l.advance(.6);
        if(kind==2){l.z.requestSleep();l.tick(dt);}
        l.p.motion.trigger(kind?Action::Wake:Action::Click,-.8f);
        l.advance(1.06);
        assert((l.p.pose().gazeX<0)==(kind==0));
        if(kind==2)assert(l.z.asleep()&&l.brain.m[0].deferred==signals::KeepWatch);
    }
    puts("09-10 PASS deep breathing, echo of a catch, touched left vs natural wake, sleeping peer");
}
}
int main(){invites();props();follow();sleep();}
