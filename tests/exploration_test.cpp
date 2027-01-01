#include "exploration.h"
#include <cassert>
#include <iostream>
#include <string>
using namespace prune;
using namespace prune::terrain;
int main(int argc,char** argv){
    Character p,z;z.little=true;z.pos.crawler(true);Friendship f;
    // Motion otherwise uses the wall clock. Keep the production RNG untouched.
    const unsigned seed=argc>1?static_cast<unsigned>(std::stoul(argv[1])):139u;
    p.motion=Motion(seed^0x86b4a103u);
    z.motion=Motion(seed^0x5e3a4139u);
    life::Life minds(seed);
    std::cout<<"Exploration seed "<<seed<<std::endl;
    life::Context w{p,z,f};
    for(int i:{0,1}){
        auto& pos=w[i].pos;
        pos.screens({{0,0,1600,960,96}});
        pos.gravity(true);pos.restore(600+i*320,940,64,true);
        minds.m[i].needs[life::Social]=.98f;
    }
    Snapshot s{{{{0,0,1600,1000},{0,0,1600,960},{0,960,1600,1000},96}},
               {{11,1,{300,770,909,918},L"dummy"},{12,2,{1037,663,1530,902},L"other"}}};
    Options o;
    Graph graph;graph.build(s);
    Exploration ai;
    const double dt=1./30;
    {
        // A visit is not revoked by a global sixty-second timeout. While
        // taking a break the pet stays planted, then chooses its own route.
        int shelf=nearest(graph,{500,770});
        assert(ai.p.place(p.pos,s,graph,shelf,{500,770}));
        ai.agent[0].away=61;
        ai.agent[0].delay=3.5;
        for(int j=0;j<85;++j)ai.update(dt,minds,w,s,graph,o);
        assert(ai.p.bound&&!ai.p.flight()&&ai.p.surface==shelf);
        assert(minds.m[0].initiative(0)<minds.m[1].initiative(0));
        auto active=minds.m[0],quiet=active;
        active.needs={1,1,1,1,0,0};quiet.needs={.1f,.3f,.2f,.1f,.2f,1};
        assert(active.walkingTempo(0)>1.25f*quiet.walkingTempo(0));
        assert(active.initiative(0)>active.initiative(.9f));
        for(int j=0;j<30*45&&ai.p.bound;++j){
            ai.update(dt,minds,w,s,graph,o);
            for(auto* actor:{&p,&z}){actor->pos.tick(dt);actor->motion.tick(dt,0,0,false,0,0);}
        }
        assert(!ai.p.bound&&p.pos.grounded());
        ai.reset(w);
    }
    int away[2]{},maxAway[2]{},interrupted=0,focus=0;
    constexpr int hours=24;
    for(int t=0;t<30*3600*hours;++t){
        if(t%4500==1200||t%4500==1520){
            if(t%4500==1200)s.windows[0].eligible=false;
            else s.windows[0].eligible=true;
            graph.build(s);
            for(auto& e:ai.agent)e.dirty=true;
            for(int i:{0,1}){
                ai[i].refresh(w[i].pos,s,graph,o);
                if(ai[i].freefall)++interrupted;
            }
        }
        w.hour=(t/108000+12)%24;
        w.focus=(t%24600>=22200);
        if(t%239==0)minds.pulse();
        ai.update(dt,minds,w,s,graph,o);
        const auto before=minds.link;
        const int timeouts=minds.stats.timeouts;
        const auto left=minds.m[0].node, right=minds.m[1].node;
        minds.tick(dt,w);
        if(minds.stats.timeouts!=timeouts){
            std::cout<<"Expired at "<<t<<" ticks, lead "<<before.lead<<", "<<life::stage(before.step)
                     <<", accepted "<<before.accepted<<", deadline "<<before.deadline<<"s, prune "
                     <<life::name(left.id)<<" "<<left.t<<"/"<<left.d<<", zy "
                     <<life::name(right.id)<<" "<<right.t<<"/"<<right.d<<"\n";
            assert(!minds.link.active());
        }
        f.tick(dt,p,z,true,true,true,false,w.focus,true);
        if(w.focus)++focus;
        for(int i:{0,1}){
            auto& a=w[i];auto& pos=a.pos;
            pos.tick(dt);
            a.motion.quiet(true);a.motion.tick(dt,0,0,false,0,0);
            if(i)a.beanTick(dt,false,w.focus,false);
            a.bounce.spin(!i);a.bounce.tick(pos,true,dt);
            assert(std::isfinite(pos.vx())&&std::isfinite(pos.vy()));
            assert(pos.y()<=965&&pos.y()>=0);
            if(ai[i].bound){
                assert(ai[i].flight()||ai[i].surface>=0);
                if(!ai[i].flight())assert(ai[i].surface<int(graph.surfaces.size()));
                maxAway[i]=std::max(maxAway[i],++away[i]);
            }else away[i]=0;
            assert(minds.m[i].memory.size()<=16);
        }
        if(t==17999)std::cout<<"10 minutes: "<<ai.agent[0].trips<<" / "<<ai.agent[1].trips<<std::endl;
    }
    unsigned met=0;
    for(int i:{0,1}){
        auto& a=ai.agent[i];met+=a.met;
        std::cout<<(i?"zy":"Prune")<<" trips "<<a.trips<<", meetings "<<a.met<<", misses "<<a.misses
                 <<", jumps "<<ai[i].legs[3]<<", corners "<<ai[i].legs[2]<<", longest excursion "<<maxAway[i]/30.<<"s\n";
        assert(a.trips>=10&&maxAway[i]<30*180);
    }
    assert(met>0);
    std::cout<<hours<<"h simulated, focus frames "<<focus<<", interrupted supports "<<interrupted
             <<", life completions "<<minds.stats.completions<<", timeouts "<<minds.stats.timeouts<<"\n";
}
