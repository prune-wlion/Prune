#include "world_life.h"
#include "life.h"
#include "world_clock.h"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace prune;
using namespace prune::world;
namespace {
struct Home {
    WorldLife brain;
    State s;
    life::Life minds;
    Home(int actors,unsigned seed):minds(seed){
        layout(s,seed%3);s.prefs.frequency=0;s.prefs.environment=0;
        s.open=true;s.autonomous=false;
        for(int k:{0,1})if(actors&(1<<k)){
            auto& p=s.pet[k];p.site=Inside;p.x=k?258:176;p.depth=63;p.worldY=409;
        }
        step();
    }
    // The desktop simulation skips actors reserved by the room.
    void step(float dt=.05f){
        s.time+=dt;minds.now+=dt;
        brain.tick(s,minds,dt);
    }
    void wait(float seconds){for(int n=0;n<seconds*8;++n)step(.125f);}
    bool remembers(int i,const char* text)const{
        return minds.m[i].recall(text,minds.now)>0;
    }
    // Stop at the first indoor activity or a request to cross the door.
    bool firstExit(int i){
        auto& p=s.pet[i];
        for(int n=0;n<480;++n){
            step();
            if(p.intent<0){
                assert(p.x==doorFor(s).x&&p.y==door.y&&p.toy<0);return true;
            }
            if(p.action>=PickUp)return false;
        }
        assert(false&&"no result after 24 seconds");return false;
    }
};
constexpr std::array<float,6> eager{.98f,.94f,.91f,.94f,.91f,.08f};
// Both alternatives satisfy the basic energy and quiet requirements for
// leaving. Only the utility comparison changes between paired runs.
constexpr std::array<float,6> cosy{.29f,.41f,.15f,.16f,.22f,.79f};

void settle(){
    for(int i:{0,1}){
        int exits=0,rests=0;
        for(unsigned seed=1;seed<=32;++seed){
            for(bool go:{false,true}){
                Home h(1<<i,4019*seed+37);
                h.s.prefs.docking=(seed&1)?1:-1;
                h.wait(215);h.minds.m[i].needs=go?eager:cosy;
                h.s.autonomous=true;
                const bool out=h.firstExit(i);
                if(go)exits+=out;
                else{
                    assert(!out);
                    auto action=h.s.pet[i].action;
                    rests+=action==world::Sleep||action==Lounge||action==CurlUp;
                }
            }
        }
        std::cout<<"resident "<<i<<" same tenure: active exits "<<exits
                 <<"/32, tired rests "<<rests<<"/32"<<std::endl;
        assert(exits>=24&&rests>=24);
        Home fresh(1<<i,3232);
        fresh.s.autonomous=true;fresh.minds.m[i].needs=eager;
        assert(!fresh.firstExit(i));
        Home blocked(1<<i,2112);blocked.wait(400);
        blocked.s.autonomous=true;blocked.minds.m[i].needs=eager;
        blocked.s.open=false;blocked.s.prefs.autoDoor=false;
        assert(!blocked.firstExit(i));
    }
}

void social(){
    for(int j:{0,1})for(bool sky:{true,false}){
        for(int reply:{0,1,2}){
            Home h(3,3375);auto& s=h.s;
            auto& other=h.minds.m[j];auto& lead=h.minds.m[1-j];
            lead.needs=other.needs=eager;
            if(reply==0)other.needs[life::Energy]=.10f;
            if(reply==1){other.flinch=.68f;other.needs[life::Quiet]=.73f;}
            if(sky){
                s.prefs.environment=1;
                h.brain.weather(s,Shooting);
            }else{
                h.minds.alter(life::Friction,.4f);
                s.time=h.minds.now=25;
            }
            const auto before=h.minds.bond;
            s.autonomous=true;
            h.wait(.375f);
            // Check trust before a separate story like keeping quiet next
            // to a sleeper has a chance to affect the relationship.
            if(reply<2)assert(h.remembers(1-j,"小屋/留点空间")&&h.minds.bond==before);
            h.wait(15.625f);
            const int story=sky?Stargaze:Peace;
            bool together=false;
            for(auto& e:s.events)if(e.actors==3&&e.title==taleName(story))together=true;
            if((reply==2)!=together||(reply<2&&!h.remembers(j,reply?"小屋/等我一下":"小屋/婉拒"))){
                std::cerr<<"resident "<<j<<" sky "<<sky<<" reply "<<reply<<" together "<<together
                    <<" current "<<s.pet[j].action<<"/"<<s.pet[1-j].action<<std::endl;
            }
            if(reply<2){
                assert(!together&&h.remembers(j,reply?"小屋/等我一下":"小屋/婉拒"));
                if(!sky)assert(!s.stories[Peace]);
            }else assert(together&&s.stories[story]&&h.minds.bond[life::Trust]>before[life::Trust]);
        }
    }
    std::cout<<"PASS both residents independently accept, defer or decline a repair or meteor invitation\n";
}

void protect(){
    Home h(3,379);auto& s=h.s;
    h.brain.use(s,1,Bed);
    s.autonomous=true;s.time=h.minds.now=25;
    h.minds.alter(life::Friction,.4f);
    for(int i=0;i<400&&s.pet[1].action!=world::Sleep;++i)h.step();
    assert(s.pet[1].action==world::Sleep);
    s.prefs.environment=1;h.brain.weather(s,Shooting);
    h.wait(4);
    assert(s.pet[1].action==world::Sleep&&!s.stories[Peace]);
    // The door can be ruled out even after a physical approach started.
    Home w(1,389);w.wait(350);w.s.autonomous=true;w.minds.m[0].needs=eager;
    w.step();assert(w.s.pet[0].action==Travel);
    w.s.focus=true;w.wait(12);assert(w.s.pet[0].intent==0);
    std::cout<<"PASS protected directed sleep, no door request after focus begins\n";
}

void roomClock(){
    // Same ownership mask as Engine::reserved. Only simulate arrival once
    // an intent exists. Window routing is covered separately by Transit.
    Home h(3,13711);auto& s=h.s;
    Character p,z;Friendship friends;
    z.little=true;z.pos.crawler(true);
    for(auto* a:{&p,&z}){
        a->pos.screens({{0,0,1600,960,96}});a->pos.gravity(true);
        a->pos.restore(a==&p?480:820,940,64,true);
    }
    s.autonomous=true;s.prefs.environment=1;
    constexpr int hz=8;
    int age[2]{},longest[2]{},exits[2]{},naps[2]{},duets=0;
    for(int n=0;n<72*3600*hz;++n){
        const int sec=n/hz;
        s.open=sec%460<87;
        s.hour=(sec/3600+6)%24;s.phase=world::Clock::phase(s.hour);
        s.focus=sec%4200<540;s.busy=sec%270<21;s.fullscreen=sec%2100<40;
        unsigned reserved=(s.pet[0].site!=Desktop?1:0)|(s.pet[1].site!=Desktop?2:0);
        life::Context context{p,z,friends,true,true,false,s.focus,s.busy,s.hour,reserved};
        if(n%997==0)h.minds.pulse();
        h.minds.tick(1.f/hz,context);
        s.time+=1.f/hz;
        h.brain.tick(s,h.minds,1.f/hz);
        s.events.clear();
        for(int i:{0,1}){
            auto& a=s.pet[i];
            for(float value:h.minds.m[i].needs)assert(value>=0&&value<=1);
            if(a.intent<0){
                assert(!s.busy&&!s.fullscreen&&!s.focus&&a.x==doorFor(s).x&&a.y==door.y);
                a.site=Desktop;a.intent=0;++exits[i];age[i]=0;
            }else if(a.intent>0){
                a.site=Inside;a.intent=0;
                a.x=doorFor(s).x;a.y=door.y;a.action=Idle;a.depth=36;a.worldY=412;
            }
            if(a.site==Inside){
                longest[i]=std::max(longest[i],++age[i]);
                if(a.action==world::Sleep)++naps[i];
                if(!i&&a.action==CozyPair)++duets;
            }
        }
    }
    std::cout<<"72h room with reserved actors: exits "<<exits[0]<<"/"<<exits[1]
             <<", max stay "<<longest[0]/hz<<"/"<<longest[1]/hz
             <<"s, asleep ticks "<<naps[0]<<"/"<<naps[1]<<", joint play ticks "<<duets<<std::endl;
    for(int i:{0,1})assert(exits[i]>80&&naps[i]>0&&longest[i]<950*hz);
    assert(duets>0);
}
}
int main(){
    settle();social();protect();roomClock();
}
