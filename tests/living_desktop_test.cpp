// Kinematic regression suite. Coordinates and HWND generations are fixtures.
#include "exploration.h"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace prune;
using namespace prune::terrain;
struct Deck{
    Options o;
    Snapshot s{{{{0,0,1920,1080},{0,0,1920,1020},{0,1020,1920,1080},96}},{}};
    Graph g;
    Placement actor;
    Ride r;
    double dt;
    Deck(bool zy,int hz):r(zy),dt(1./hz){
        actor.screens({{0,0,1920,1020,96}});actor.crawler(zy);actor.gravity(true);
        actor.restore(260,1019,60,true);
    }
    void add(Window id,Box box){s.windows.push_back({id,id,box,L"fixture"});}
    void refresh(){
        Graph old=g;g.build(s);r.refresh(actor,s,g,o,&old,dt);
    }
    void at(Point a){g.build(s);assert(r.place(actor,s,g,nearest(g,a),a));}
    bool go(Point b){return r.route(actor,s,g,nearest(g,b),b,o);}
    void tick(){
        r.tick(dt,actor,s,g,o);actor.tick(float(dt));
        Pose shape{};OrbPoint orb{};r.shape(shape,0,0);r.hand(orb);
        assert(std::isfinite(r.x+r.y+shape.bend+shape.stretch+orb.x));
    }
    void finish(){
        for(double t=0;t<18&&(r.freefall||r.routing()||r.reroute||r.hold>0);t+=dt)tick();
        assert(!r.freefall&&!r.routing()&&!r.reroute);
    }
};
static void danger(bool zy,int hz){
    Deck d(zy,hz);
    d.add(1,{180,480,540,770});d.at({490,480});
    auto& b=d.s.windows[0].rect;
    b.left+=8;b.right+=8;d.refresh();d.tick();
    assert(d.r.x==498&&d.r.balance<0);
    for(int k=0;k<hz;++k){
        b.right=548-71*k/hz;d.refresh();d.tick();
    }
    d.finish();
    assert(d.r.bound&&d.r.foot.owner==1&&d.r.retreats>=1&&d.r.x<b.right-22);
    // The interrupted destination still exists. Replan from a pinned foot.
    d.add(2,{580,450,944,700});d.refresh();assert(d.go({732,450}));
    d.s.windows[1].rect.top=432;d.refresh();
    assert(d.r.reroute);d.finish();
    assert(d.r.replans==1&&d.r.foot.owner==2);
}
static void catchEdge(bool zy,int hz,bool cancel){
    Deck d(zy,hz);
    d.add(1,{210,460,680,650});
    if(zy)d.add(2,{529,436,810,805});else d.add(2,{524,456,810,805});
    d.at({500,460});
    d.s.windows.erase(d.s.windows.begin());d.refresh();
    assert(d.r.freefall);
    double largest=0;
    for(int k=0;k<hz/8;++k){
        Point before{d.r.x,d.r.y};
        d.tick();largest=std::max(largest,std::hypot(before.x-d.r.x,before.y-d.r.y));
    }
    assert(d.r.grip.duration&&largest<330./hz);
    if(cancel){
        d.s.windows[0].generation+=100;d.s.windows[0].rect={900,400,1120,710};d.refresh();
        d.finish();assert(d.r.saves==0&&!d.r.bound&&d.actor.grounded());return;
    }
    if(!zy){OrbPoint ball;d.r.hand(ball);assert(ball.x>0&&ball.y<0&&ball.z>0);}
    d.finish();
    assert(d.r.saves==1&&d.r.foot.owner==2&&d.r.foot.kind==(zy?Kind::Left:Kind::Shelf));
    assert(zy?d.r.y>435:d.r.x>524);
}
static void assist(int hz){
    Deck d(false,hz);
    d.add(1,{200,750,550,901});d.add(2,{640,348,990,678});d.at({480,750});
    int to=nearest(d.g,{800,348});
    auto a=d.r.ability(d.actor,d.o);a.lever=false;
    auto from=d.r.surface;
    auto old=d.g.plan(from,d.r.foot.point,to,{800,348},a);
    assert(old.steps.empty());
    assert(d.go({800,348}));
    bool planted=false;
    for(int i=0;i<hz*8&&d.r.routing();++i){d.tick();planted|=d.r.brace>.89;}
    assert(d.r.pushes==1&&planted&&d.r.foot.owner==2);
}
static void transfer(int hz){
    Deck d(true,hz);
    d.add(1,{400,260,680,526});d.add(2,{404,541,670,798});d.at({404,605});
    assert(d.go({400,432}));d.finish();
    assert(d.r.transfers==1&&d.r.foot.owner==1&&d.r.foot.kind==Kind::Left);
}
static void discovery(){
    Deck d(false,60);
    d.add(1,{150,560,530,890});d.add(2,{1280,520,1510,760});d.at({336,560});
    Explorer agent;
    auto survey=[&]{agent.dirty=true;agent.sense(.4,d.r,d.g,d.r.surface,d.r.foot.point,d.r.ability(d.actor,d.o));};
    survey();assert(!agent.notice);
    d.s.windows[1].rect={610,520,970,760};d.refresh();survey();
    assert(agent.notice&&agent.opportunity==2&&agent.discoveries==1);
    for(int i=0;i<30;++i)survey();
    assert(agent.notice==0&&agent.discoveries==1);
    assert(d.go({755,520}));
    for(int i=0;i<480&&!(d.r.flight()&&d.r.elapsed>.11);++i)d.tick();
    assert(d.r.flight());
    auto oldX=d.r.x,oldY=d.r.y;
    d.s.windows.erase(d.s.windows.begin()+1);d.refresh();
    assert(d.r.freefall&&oldX==d.r.x&&oldY==d.r.y);
    d.finish();assert(d.r.foot.owner!=2);
}
static void exitRoom(bool zy,int hz,bool vanished){
    Deck d(zy,hz);d.add(2,{400,545,760,870});d.g.build(d.s);
    d.r.depart(d.actor,{457,415},60,1,d.g,d.s,d.o);d.tick();
    if(vanished){d.s.windows.clear();d.refresh();}
    d.finish();
    if(vanished)assert(!d.r.bound&&d.actor.grounded());
    else assert(d.r.bound&&d.r.foot.owner==2);
}
static void chooseNewPath(){
    Character p,z;z.little=true;z.pos.crawler(true);Friendship pair;
    life::Life minds(162);life::Context w{p,z,pair};
    Deck d(false,60);d.add(1,{128,664,500,901});d.add(2,{620,645,990,886});d.g.build(d.s);
    Exploration e;
    for(int i:{0,1}){
        w[i].pos.screens({{0,0,1920,1020,96}});w[i].pos.gravity(true);
        w[i].pos.restore(120,992,60,true);
        Point pt=i?Point{890,645}:Point{412,664};
        assert(e[i].place(w[i].pos,d.s,d.g,nearest(d.g,pt),pt));
        for(int n:{life::Social,life::Energy,life::Curiosity})minds.m[i].needs[n]=.96f;
        e.agent[i].notice=4;e.agent[i].opportunity=i?1:2;
    }
    e.choose(0,minds,w,d.s,d.g,d.o);
    assert(e.agent[0].aim==Aim::Crossing&&e.p.routing()&&e.p.goal.owner==2);
    e.choose(1,minds,w,d.s,d.g,d.o);
    assert(!e.z.routing()||e.z.goal.owner!=1);
    // A wall goal still has to respect the horizontal approach to it.
    for(size_t k=e.z.cursor;k<e.z.path.size();++k){
        const auto& step=e.z.path[k];
        if(step.from==e.p.path.back().to&&step.move==Move::Walk)
            assert(std::min(step.start.x,step.end.x)>e.p.goal.point.x+60);
    }
    puts("PASS peer on newly reachable sill retains discovery bonus and there is no opposing gap crossing");
}
static void watchPartner(){
    Character p,z;z.little=true;z.pos.crawler(true);Friendship pair;
    life::Life lives(777);life::Context w{p,z,pair};
    Deck d(false,60);d.add(80,{428,430,890,690});d.g.build(d.s);
    Exploration explore;
    for(int i:{0,1}){
        auto& pos=w[i].pos;
        pos.screens({{0,0,1920,1020,96}});pos.gravity(true);pos.restore(130,988,60,true);
        Point at=i?Point{631,690}:Point{512,430};
        assert(explore[i].place(pos,d.s,d.g,nearest(d.g,at),at));
    }
    explore.update(.02,lives,w,d.s,d.g,d.o);
    assert(explore.agent[0].waiting&&explore.p.watch>0);
    const auto messages=lives.m[0].memory.size();
    for(int i=0;i<20;++i)explore.update(.02,lives,w,d.s,d.g,d.o);
    assert(lives.m[0].memory.size()==messages);
    explore.z.release("lost");
    explore.update(.02,lives,w,d.s,d.g,d.o);
    assert(!explore.agent[0].waiting);
    puts("PASS social watch requires a shared supported window, no repeated memory");
}
int main(){
    Doorway gate{{585,522},-1,false};
    Deck p(false,60),z(true,60);
    assert(gate.contact(p.r.ability(p.actor,p.o),330,555,601,Kind::Shelf));
    assert(!gate.contact(z.r.ability(z.actor,z.o),330,555,601,Kind::Shelf));
    assert(!gate.contact(p.r.ability(p.actor,p.o),640,990,530,Kind::Shelf));
    gate.direction=1;
    assert(gate.contact(z.r.ability(z.actor,z.o),580,960,535,Kind::Shelf));
    gate.docked=true;
    assert(!gate.contact(z.r.ability(z.actor,z.o),500,960,522,Kind::Shelf));
    assert(gate.contact(z.r.ability(z.actor,z.o),500,960,522,Kind::Floor));
    puts("PASS left and right terminal links differ by reach and interior vs docked landing");
    chooseNewPath();
    watchPartner();
    Deck quiet(true,60);
    quiet.add(1,{180,480,540,770});quiet.at({490,480});
    auto before=quiet.g;quiet.s.windows.front().rect.right=515;quiet.g.build(quiet.s);
    quiet.r.refresh(quiet.actor,quiet.s,quiet.g,quiet.o,&before,1./60,false);
    assert(!quiet.r.routing()&&!quiet.r.retreats&&quiet.r.x==490);
    discovery();
    puts("PASS opening a shortcut, hysteresis and disappearing landing mid-flight");
    for(int hz:{30,60,144}){
        for(bool zy:{false,true}){
            danger(zy,hz);
            for(bool lost:{false,true}){
                catchEdge(zy,hz,lost);exitRoom(zy,hz,lost);
            }
        }
        assist(hz);transfer(hz);
        std::cout<<"PASS "<<hz<<"Hz bearing load, resize, replan, pivot, grip, invalidation, departure, lever, wall transfer\n";
    }
}