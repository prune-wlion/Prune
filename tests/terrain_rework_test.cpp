// Controlled contact geometry. No global input, UIA or screenshots.
#include "exploration.h"
#include "platform_play.h"
#include <cassert>
#include <cstdio>
#include <cmath>
using namespace prune;
using namespace prune::terrain;
namespace {
struct Desk {
    Snapshot s{{{{0,0,1600,1000},{0,0,1600,960},{0,960,1600,1000},96}},
               {{11,101,{250,665,860,810},{},true,false,Interior::Card,88,Rail|Lip},
                {88,98,{130,130,1120,895},L"test"}}};
    Graph graph;
    Options options;
    Character p,z;
    Friendship pair;
    life::Life minds{1432};
    life::Context w{p,z,pair};
    Exploration ai;
    double dt=1./60;
    Desk(){
        z.little=true;z.pos.crawler(true);
        graph.build(s);
        for(int i:{0,1}){
            auto& pos=w[i].pos;
            pos.screens({{0,0,1600,960,96}});pos.gravity(true);pos.restore(600+i*320,940,60,true);
            minds.m[i].needs={1,.8f,.85f,.84f,.96f,.1f};
            ai.agent[i].delay=15;
        }
    }
    Ride& place(int i,Point at){
        auto& r=ai[i];
        assert(r.place(w[i].pos,s,graph,nearest(graph,at),at));
        return r;
    }
    void refresh(int i){
        Graph old=graph;graph.build(s);
        ai[i].refresh(w[i].pos,s,graph,options,&old,dt);
    }
    Pose step(int i){
        auto& r=ai[i];r.tick(dt,w[i].pos,s,graph,options);
        Pose pose;r.shape(pose,0,0);
        return pose;
    }
    void update(){ai.update(dt,minds,w,s,graph,options);}
};
void egress(){
    for(bool covered:{false,true}){
        Desk d;auto& r=d.place(0,{420,665});
        d.s.windows[0].retiring=true;
        if(covered)d.s.windows.insert(d.s.windows.begin(),{66,80,{300,250,800,755},L"front"});
        d.refresh(0);
        if(covered){assert(r.freefall);continue;}
        assert(r.routing()&&!r.flight()&&r.goal.kind==Kind::Floor);
        auto& g=d.graph;
        int base=nearest(g,{420,960});
        assert(g.plan(base,{420,960},r.surface,{420,665},r.ability(d.p.pos,d.options)).steps.empty());
        for(int i=0;i<100;++i)d.step(0);
        assert(!r.bound);
    }
    puts("21 PASS exposed pin exits to floor, hidden pin releases, no arrivals");
}
void budget(){
    Desk d;d.s.windows.clear();d.w.both=false;
    for(int j=0;j<6;j++)d.s.windows.push_back({Window(j+1),Window(j+1),{100+200*j,155,290+200*j,300},L"far"});
    d.s.windows.push_back({7,7,{500,821,810,920},L"near"});
    d.graph.build(d.s);
    auto& a=d.ai.agent[0];a.seen.push_back({7,7,d.minds.now});
    auto choose=[&]{d.ai.choose(0,d.minds,d.w,d.s,d.graph,d.options);};
    choose();assert(a.checked==6&&!d.ai.p.routing()&&d.ai.p.probe>0);
    d.s.windows.back().rect.top=795;d.graph.build(d.s);
    choose();assert(a.checked==1&&d.ai.p.routing()&&d.ai.p.goal.owner==7&&d.ai.p.goal.point.y==795);
    puts("22 PASS six failed candidates followed by seventh, new Y remeasured");
}
void notice(){
    for(auto expected:{Move::Walk,Move::Corner,Move::Jump}){
        Desk d;d.s.windows={{1,1,{120,610,600,885},L"s"}};
        d.graph.build(d.s);
        const int i=expected==Move::Corner;
        auto& r=d.place(i,{465,610});
        auto& a=d.ai.agent[i];
        auto sense=[&]{
            a.dirty=true;a.sense(.4,r,d.graph,r.surface,r.foot.point,r.ability(d.w[i].pos,d.options));
        };
        sense();
        Box incoming=expected==Move::Walk?Box{600,610,920,876}:expected==Move::Corner?
            Box{512,420,670,754}:Box{681,540,920,870};
        d.s.windows.push_back({2,2,incoming,L"new"});
        d.refresh(i);sense();
        assert(a.discoveries==1&&a.connection==expected);
        for(int k=0;k<40;k++)sense();
        assert(a.discoveries==1);
        d.s.windows.pop_back();d.refresh(i);sense();assert(!a.notice);
    }
    puts("23 PASS flat, corner and jump connections announced once");
}
void invitation(){
    for(bool high:{false,true}){
        Desk d;
        d.s.windows[0].interior=Interior::Toolbar;
        int top=high?307:550;
        if(high)d.options.jump=64;
        d.s.windows.insert(d.s.windows.begin(),{23,33,{350,top,800,top+22},{},true,false,Interior::Toolbar,88,Rail});
        d.graph.build(d.s);
        auto& p=d.place(0,{393,665});auto& z=d.place(1,{530,double(top)});
        z.inquiry.crossed=true;z.inquiry.t=.81;z.inquiry.fade=1;
        d.ai.relay(.01,d.minds,d.w,d.s,d.graph,d.options,true);
        assert(d.ai.pass.calls&&d.ai.pass.leader==1&&z.inquiry.signalling>0&&p.probe>0);
        for(int k=0;k<370&&d.ai.pass.phase!=Exploration::Passage::None;k++)d.update();
        if(high)assert(!p.legs[int(Move::Jump)]&&d.ai.pass.declined);
        else assert(d.ai.pass.joined==1);
    }
    puts("24 PASS zy led, plum checked a return; high ledge declined");
}
void grips(){
    int first[2]{};
    for(int i:{0,1}){
        Desk d;auto& r=d.place(1,{439,810});
        d.minds.m[1].needs[life::Energy]=float(i);r.inquiry.pending=false;
        int progress=0;bool low=false;
        while(++progress<1000&&!r.freefall){
            d.update();Pose pose;r.shape(pose,0,0);
            if(!first[i]&&std::abs(pose.tapRight-pose.tapLeft)>.09)first[i]=progress;
            low|=pose.stretch>.025&&pose.gazeY>.30;
        }
        assert(r.freefall&&low&&first[i]);
    }
    assert(first[0]<first[1]);
    puts("25 PASS lower energy shifts grip sooner, body sags before release");
}
void hide(){
    int end[3]{};
    for(int i=0;i<3;i++){
        Desk d;auto& r=d.place(i!=0,{470,665});
        bool scout=false,shy=false;
        for(int k=0;k<300;++k){
            r.inquiry.watched=i==2&&k<109;
            d.step(i!=0);
            if(r.inquiry.peek>0){
                end[i]=k;OrbPoint o{};r.hand(o);
                scout|=o.y>1.29f&&r.conceal()>.57f;
                shy|=r.inquiry.shy>.8;
            }
        }
        assert(scout==(i==0)&&shy==(i==2)&&r.conceal()==0);
    }
    assert(end[0]<end[1]&&end[1]<end[2]);
    puts("26 PASS orbit scouts, bean waits for gaze to leave");
}
void scrolling(){
    for(auto kind:{Interior::Card,Interior::Toolbar}){
        Desk d;d.s.windows[0].interior=kind;d.graph.build(d.s);
        auto& r=d.place(1,{570,665});r.inquiry.pending=false;
        for(int j=0;j<30;++j){
            auto& a=d.s.windows[0];a.sliding=true;
            int dy=j<20?-2:2;a.rect.top+=dy;a.rect.bottom+=dy;
            d.refresh(1);d.step(1);
            assert(r.foot.point.y==a.rect.top);
            if(j==19)assert((r.cardLag<-.21)==(kind==Interior::Card));
        }
        for(int j=0;j<14;j++)d.step(1);
        assert((r.confirm>0)==(kind==Interior::Card));
    }
    puts("27 PASS up, reversal, stop, toolbar control");
}
void relay(){
    for(int mode=0;mode<3;++mode){
        Desk d;d.s.windows={{61,711,{90,415,510,549},L"left"},
            {62,712,{545,415+mode*16,960,590},L"right"},{63,713,{140,710,1030,836},L"lower"}};
        d.graph.build(d.s);
        platform::Director dir(42);platform::Stage s{};s.enabled=true;s.geometry=&d.graph;
        s.seat[0]={450,415,64,90,510,1,true};
        s.seat[1]={600,float(415+mode*16),64,545,960,2,true};
        bool removed=false,hit=false;
        for(int n=0;n<245;n++){
            if(mode==2&&!removed&&dir.play.toss.launched&&dir.frame.t>.41f){
                int victim=1-(dir.play.index&1);
                d.s.windows.erase(d.s.windows.begin()+victim);d.graph.build(d.s);
                s.seat[victim].ready=false;removed=true;
            }
            dir.tick(1.f/60,s);
            if(dir.recoverAt>=0){
                hit=true;assert(d.graph.surfaces[dir.recoverAt].hwnd==63);
                assert(dir.frame.floor==710);
            }
        }
        if(mode==2)assert(dir.missed==1&&hit);
        else assert(dir.caught==1&&!dir.missed);
    }
    puts("28 PASS two handoffs, interrupted prop dropped onto verified shelf");
}
void momentum(){
    for(int obj:{0,1}){
        Desk d;platform::Director dir(276);
        platform::Stage s{};s.geometry=&d.graph;s.enabled=true;
        auto& a=s.seat[0];a={450,415,64,130,920,1,true};
        for(int n=0;n<40;n++)dir.tick(1.f/60,s);
        assert(dir.active);dir.play.index=obj;
        for(int n=0;n<60;n++)dir.tick(1.f/60,s);
        for(int n=0;n<9;n++){a.x+=7;a.left+=7;a.right+=7;dir.tick(1.f/60,s);}
        auto control=dir.play;
        for(int n=0;n<7;n++)dir.tick(1.f/60,s);
        auto base=control.sample(s,dir.frame.t);
        if(obj==0)assert(dir.frame.spin>base.spin+.06);
        else assert(dir.frame.x>base.x+5);
        a.ready=false;dir.tick(1.f/60,s);
        assert(!dir.active&&!dir.frame.radius);
    }
    puts("29 PASS support braking affects top and pinwheel separately");
}
void stacked(){
    for(int mode=0;mode<5;++mode){
        int x0=mode==1?846:300,y0=mode==2?40:0,y=mode==4?480:118;
        Snapshot s{{{{0,-900,900,0},{0,-900,900,-40},{0,-40,900,0},96},
                    {{x0,y0,1480,1000},{x0,y0,1480,960},{},144,false,mode==3}},
                    {{22,92,{x0,y,1160,y+90},L"lower"}}};
        Graph g;g.build(s);
        Point p{521,-40},q{double(x0+105),double(y)};
        auto a=nearest(g,p),b=nearest(g,q);
        auto route=g.plan(a,p,b,q,Ability{false,60,130,65,1320,790,1});
        if(mode){assert(route.steps.empty());continue;}
        bool crossed=false;
        for(auto& step:route.steps)if(step.move==Move::Drop){
            assert(step.start.x==step.end.x&&step.end.x>=345&&step.end.x<855);
            crossed=true;
        }
        assert(crossed);
        Desk d;d.s=s;d.graph=g;
        d.p.pos.screens({{0,-900,900,-40,96},{x0,y0,1480,960,144}});
        d.p.pos.restore(521,-80,60,true);
        auto& rider=d.place(0,p);
        assert(rider.route(d.p.pos,d.s,d.graph,b,q,d.options));
        bool down=false;
        for(int k=0;k<320&&rider.routing();k++){
            d.step(0);down|=rider.y>0;
        }
        assert(down&&rider.foot.display==1&&rider.h==90&&rider.arrived);
        assert(!g.plan(b,q,a,p,Ability{false,90,195,97,1980,1185,1}).steps.empty());
    }
    puts("30 PASS mixed DPI stack, offset, monitor gap, fullscreen and no-return");
}
}
int main(){
    std::setbuf(stdout,nullptr);
    egress();budget();notice();invitation();grips();hide();scrolling();relay();momentum();stacked();
}
