#include "response_motion.h"
#include "beat.h"
#include "focus.h"
#include "platform_play.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace prune;
static void touch(){
    for(int hz:{24,60,144}){
        float dt=1.f/hz;
        reaction::Touch a,b;
        for(auto* v:{&a,&b})v->begin(1.12f,.7f);
        for(int i=0;i<hz/2;++i){
            a.tick(dt,true,true,false,true,2,0);
            b.tick(dt,true,false,false,true,2,0);
        }
        Pose p{},q{};OrbPoint x{},y{};
        a.shape(false,true,p,x);b.shape(false,true,q,y);
        assert(std::abs(p.roll-q.roll)>.1f&&x.z>.96f&&y.z<.3f);
        a.release(true,7,0);
        for(int i=0;i<hz/8;++i)a.tick(dt,false,true,false,false,0,0);
        x={};a.shape(false,false,p,x);assert(x.x<.1f);
        for(int i=0;i<hz;++i)a.tick(dt,false,true,false,false,0,0);
        x={};a.shape(false,false,p,x);assert(std::abs(x.x-orbX)<.003f);
        for(int direction:{-1,1}){
            for(int i=0;i<hz/10;++i)b.tick(dt,true,false,false,true,direction*4.f,0);
            q={};b.shape(true,true,q,y);
            assert(direction*(q.tapRight-q.tapLeft)>.8f);
        }
        for(int i=0;i<10*hz;++i)b.tick(dt,true,false,false,true,0,0);
        assert(b.force<.001f);
        q={};b.shape(true,true,q,y);assert(q.gazeY<-.42f);
        for(int i=0;i<hz/3;++i)b.tick(dt,false,false,true,false,0,0);
        assert(b.charge>.89f);
        for(int i=0;i<hz;++i)b.tick(dt,false,false,false,false,0,0);
        assert(b.charge<.001f);
    }
    puts("PASS 31-33 grab, orbital trail, abrupt reversal, 10s still and release at 24/60/144 Hz");
}
static void rhythm(){
    Beats beats;
    BeatOptions opt;opt.mode=2;
    Orbit orb;
    std::set<int> seen;
    for(int i=0;i<8;++i){
        seen.insert(beats.input(Activity::Key,opt,false,3));
        for(int j=0;j<100;++j)beats.tick(.01f,opt,3,orb,[](int,float){});
    }
    assert(seen.size()==3);
    reaction::Reply answer;
    for(int bit:{1,2}){
        answer.start(bit,true);
        assert(!answer.tick(.05f,true,0,1));
        assert(answer.tick(.03f,true,-.19f,1));
        assert(!answer.tick(.09f,true,-.56f,1));
        assert(answer.weight()>.94f);
        answer.start(bit,true);
        assert(!answer.tick(.08f,false,-.9f,1));
        assert(!answer.tick(.09f,true,-.7f,1));
    }
    reaction::Timed timing;
    int looks=0;bool high=false;
    for(int n=0;n<6000;++n){
        if(n%9==0&&!(n>=900&&n<990)&&!(n>=5120&&n<5210))timing.key();
        timing.tick(.01f,true,n/100);
        timing.settle(.01f,true);
        if(!high&&timing.glance>.45f)++looks;
        high=timing.glance>.45f;
    }
    assert(looks==2);
    timing.tick(.01f,true,3599);timing.tick(.01f,true,3600);
    assert(timing.hour==0);
    timing.tick(.02f,false,3600);assert(timing.hour>1);
    platform::Stage state;
    state.seat[1]={205,415,80,10,450,0,true};
    state.seat[0]={103,415,80,10,450,0,true};
    auto& bar=state.bar[1];bar={85,291,296,0,3};
    for(int group:{platform::WatchP,platform::WatchZ})
        for(int i=0;i<platform::count(group);++i){
            platform::Play play;play.clock=1;play.group=group;play.index=i;
            bar.progress=.99999f;
            auto a=play.sample(state,.5f);
            bar.progress=.00001f;
            auto b=play.sample(state,.5f);
            assert(a.strength==0&&b.strength==0&&std::abs(a.x-b.x)<.0001f);
        }
    puts("PASS 36-39 free phrases, single return, interrupted relay, 60 s typing + two pauses, hour and minute seams");
}
int main(){touch();rhythm();}
