// Synthetic browser geometry only. No windows or screen captures needed.
#include "exploration.h"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace prune;
using namespace prune::terrain;

namespace {
struct Stage {
    Snapshot scene{{{{0,0,1600,1000},{0,0,1600,960},{0,960,1600,1000},96}},
                   {{11,101,{430,470,840,730},{},true,false,Interior::Card,88,Rail|West|East|Lip},
                    {88,98,{0,0,1600,960},L"fixture"}}};
    Graph graph;
    Options options;
    Character p,z;
    Friendship pair;
    life::Life minds{1432};
    life::Context world{p,z,pair};
    Exploration ai;
    int actor;
    double dt;
    Stage(int i,int hz):actor(i),dt(1./hz){
        z.little=true;z.pos.crawler(true);
        world.reserved=1u<<(1-i);
        for(auto& c:{&p,&z}){
            c->pos.screens({{0,0,1600,960,96}});c->pos.gravity(true);c->pos.restore(621,940,60,true);
        }
        graph.build(scene);
    }
    Placement& pos(){return world[actor].pos;}
    Ride& place(Point at={621,470}){
        graph.build(scene);
        auto& r=ai[actor];
        assert(r.place(pos(),scene,graph,nearest(graph,at),at));
        assert(r.foot.owner==11);
        return r;
    }
    void refresh(){
        Graph old=graph;graph.build(scene);
        ai[actor].refresh(pos(),scene,graph,options,&old,dt);
    }
    void frame(bool active=true){
        auto& r=ai[actor];
        r.tick(dt,pos(),scene,graph,options,active);
        pos().tick(float(dt));
        Pose pose;r.shape(pose,0,0);
        assert(std::isfinite(r.x+r.y+pose.gazeX+pose.stretch));
    }
};

void peek(int actor,int hz){
    Stage l(actor,hz);auto& r=l.place();
    auto& card=l.scene.windows[0];
    bool down=false,eyes=false,again=false;
    l.ai.agent[actor].delay=10.;
    for(int n=0;n<hz*4;++n){
        const double last=r.conceal();
        if(n==hz){
            // Scroll while hidden. Keep the top of the card as the cut.
            card.sliding=true;card.rect.top-=155;card.rect.bottom-=155;l.refresh();
        }
        l.ai.update(l.dt,l.minds,l.world,l.scene,l.graph,l.options);
        const double depth=r.conceal();
        assert(depth>=0&&depth<=.68&&std::abs(depth-last)<2.2*l.dt);
        assert(r.bound&&!r.flight()&&r.x==621&&std::abs(r.y+.505*r.h-card.rect.top)<.001);
        assert(l.pos().y()==std::lround(r.y));
        if(depth>.62){if(eyes)again=true;down=true;}
        if(down&&depth<.38)eyes=true;
    }
    assert(down&&eyes&&again&&r.conceal()==0&&!r.interiorActing());
    assert(r.route(l.pos(),l.scene,l.graph,r.surface,{710,315},l.options));
    for(int n=0;n<5*hz;++n){l.frame();assert(!r.conceal());}
    assert(r.arrived&&r.x==710);
}

void interrupt(int actor,int hz){
    for(int mode=0;mode<6;++mode){
        Stage l(actor,hz);
        auto& card=l.scene.windows[0];
        if(mode==0)card.rect.bottom=488;
        if(mode==1)card.masks={{651,460,840,580}};
        if(mode==2)l.options.autonomous=false;
        auto& r=l.place();
        for(int n=0;n<hz;++n){
            l.frame(mode!=3);
            if(mode<4)assert(r.conceal()==0);
        }
        if(mode<4)continue;
        assert(r.conceal()>.58f);
        if(mode==4){
            const auto previous=Point{r.x,r.y};
            card.masks={{590,440,683,520}};l.refresh();
            assert(r.freefall&&r.conceal()==0&&r.x==previous.x&&r.y==previous.y);
        }else{
            for(int n=0;n<hz/3;++n){
                const auto before=r.conceal();l.frame(false);
                assert(r.conceal()<=before);
            }
            assert(!r.conceal()&&!r.freefall);
        }
    }
}

void ride(int actor,Interior kind,int hz){
    Stage moving(actor,hz),still(actor,hz);
    const bool wall=actor&&kind==Interior::Card;
    for(auto* l:{&moving,&still}){
        l->scene.windows[0].interior=kind;
        auto& r=l->place(wall?Point{430,682}:Point{508,470});
        Point target{729,470};
        assert(r.route(l->pos(),l->scene,l->graph,nearest(l->graph,target),target,l->options));
    }
    auto& r=moving.ai[actor];auto& ref=still.ai[actor];
    auto& support=moving.scene.windows[0];
    support.sliding=true;
    for(int n=0;n<hz*10&&ref.routing();++n){
        // More than two body lengths per geometry sample. Preserve
        // independent stride, pivot and angular progress throughout.
        const int dx=kind==Interior::Divider?0:((n/7)%2?81:-21);
        const int dy=(n/6)%2?128:-158;
        support.rect={430+dx,470+dy,840+dx,730+dy};
        if(wall&&ref.move()==int(Move::Corner))
            support.masks={{430+dx,643+dy,840+dx,730+dy}};
        moving.refresh();moving.frame();still.frame();
        assert(!r.freefall&&!r.reroute&&r.move()==ref.move());
        assert(std::hypot(r.x-ref.x-dx,r.y-ref.y-dy)<.01&&std::abs(r.turn-ref.turn)<.001);
    }
    assert(r.arrived&&r.legs[int(Move::Walk)]);
    if(wall)assert(r.legs[int(Move::Corner)]&&r.legs[int(Move::Climb)]);
}

void visibleOnly(){
    for(int mode=0;mode<10;++mode){
        Stage l(1,60);auto& r=l.place({840,603});
        auto& card=l.scene.windows.front();auto& host=l.scene.windows.back();
        const auto initial=r.foot.point;
        const double x=r.x,y=r.y;
        card.sliding=true;card.rect.top-=202;card.rect.bottom-=202;
        switch(mode){
            case 0:card.sliding=false;break;
            case 1:++host.generation;break;
            case 2:++card.generation;break;
            case 3:host.eligible=false;break;
            case 4:card.interior=Interior::Popup;break;
            case 5:card.rect.left+=120;break;
            case 6:host.rect.right-=25;break;
            case 7:card.masks={{720,350,860,417}};break;
            case 8:card.rect.bottom+=2;card.masks={{430,268,840,350}};break;
            case 9:card.edges=Rail;break;
        }
        l.refresh();
        if(mode==8){
            assert(!r.freefall&&r.y==y-202);
            card.masks={{430,268,840,461}};l.refresh();
            assert(r.freefall&&r.y==y-202);
        }else{
            assert(r.freefall&&r.x==x&&r.y==y);
            assert(r.foot.point.x==initial.x&&r.foot.point.y==initial.y);
        }
    }
}

void agency(int actor,bool sides){
    Stage l(actor,60);
    auto& item=l.scene.windows.front();
    item.rect={430,820,840,955};item.edges=Rail|West|East;
    l.graph.build(l.scene);l.options.sides=sides;
    for(int k:{life::Play,life::Energy,life::Curiosity})l.minds.m[actor].needs[k]=1;
    auto& r=l.ai[actor];
    l.ai.choose(actor,l.minds,l.world,l.scene,l.graph,l.options);
    assert(r.routing()&&r.goal.interior==Interior::Card);
    for(int n=0;n<900&&r.routing();++n)l.frame();
    assert(r.arrived&&r.foot.interior==Interior::Card);
    const Point grip{430,912};
    const bool allowed=actor&&sides;
    if(!allowed)assert(r.foot.kind==Kind::Shelf);
    assert(r.route(l.pos(),l.scene,l.graph,nearest(l.graph,grip),grip,l.options)==allowed);
    if(allowed){
        for(int n=0;n<900&&r.routing();++n)l.frame();
        assert(r.arrived&&r.gripping()&&r.foot.kind==Kind::Left);
        l.options.sides=false;l.frame();assert(!r.gripping());
    }
}
}

int main(){
    for(int hz:{30,60,144})for(int actor:{0,1}){
        peek(actor,hz);interrupt(actor,hz);
        for(auto type:{Interior::Card,Interior::Popup,Interior::Panel,Interior::Divider})ride(actor,type,hz);
    }
    visibleOnly();
    for(int actor:{0,1})for(bool sides:{false,true})agency(actor,sides);
    std::cout<<"PASS card peek, climbing, sliding controls, visibility and release at 30/60/144 Hz\n";
}
