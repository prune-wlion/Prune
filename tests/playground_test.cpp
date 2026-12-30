#include "playground.h"
#include <iostream>
#include <cassert>
#include <cmath>
using namespace prune;
using namespace prune::terrain;
struct Stage {
    Options options{};
    Snapshot scene{{{{0,0,1700,960},{0,0,1700,900},{0,900,1700,960},96}},
                   {{38,1,{300,465,890,827},L"test.exe"},{41,3,{1010,435,1410,762},L"other.exe"}}};
    Graph graph;
    Placement p;
    Ride ride;
    Stage(bool zy=false):ride(zy){
        p.screens({{0,0,1700,900,96}});p.crawler(zy);p.gravity(true);
        p.restore(250,900,56,true);graph.build(scene);
    }
    void place(Point q){assert(ride.place(p,scene,graph,nearest(graph,q),q));}
    void go(Point q){assert(ride.route(p,scene,graph,nearest(graph,q),q,options));}
    void tick(double dt=1./60){
        ride.tick(dt,p,scene,graph,options);
        p.tick(float(dt));
        assert(std::isfinite(p.vx())&&std::isfinite(p.vy()));
    }
    void finish(double dt=1./60){
        for(int i=0;i<int(25/dt)&&(ride.routing()||ride.freefall||ride.reroute||ride.hold>0);++i)tick(dt);
        assert(!ride.routing()&&!ride.freefall);
    }
    void change(){graph.build(scene);ride.refresh(p,scene,graph,options);}
};
int main(){
    for(bool zy:{false,true}){
        Stage moving(zy),still(zy);
        for(auto* a:{&moving,&still}){
            a->place({390,465});a->go({745,465});
        }
        for(int n=0;n<150;++n){
            auto before=moving.graph;
            auto& b=moving.scene.windows[0].rect;
            const int dx=n%55,dy=-n%48;
            b={300+dx,465+dy,890+dx+n%8,827+dy};
            moving.graph.build(moving.scene);
            moving.ride.refresh(moving.p,moving.scene,moving.graph,moving.options,&before,1./120);
            moving.tick(1./120);still.tick(1./120);
            assert(!moving.ride.reroute&&moving.ride.routing());
            assert(std::abs(moving.ride.x-still.ride.x-dx)<.01);
            assert(std::abs(moving.ride.y-still.ride.y-dy)<.01);
        }
        // An occluder between the feet and the goal invalidates the stride.
        const int left=moving.p.x()+14;
        moving.scene.windows.insert(moving.scene.windows.begin(),{66,1,{left,390,left+35,590},L"blocker"});
        moving.change();
        assert(!moving.ride.routing()&&moving.ride.reroute);
        std::cout<<"PASS sliding + resizing shelf preserves "<<(zy?"zy":"Prune")
                 <<" stride, interruption on new occlusion\n";
    }
    {
        Stage a(true),ref(true);
        for(auto* s:{&a,&ref}){
            s->place({300,660});s->go({600,465});
        }
        bool pivot=false;
        for(int n=0;n<420&&ref.ride.routing();++n){
            const auto before=a.graph;
            const int dx=n%60,dy=-n%50;
            a.scene.windows[0].rect={300+dx,465+dy,890+dx,827+dy};
            a.graph.build(a.scene);
            a.ride.refresh(a.p,a.scene,a.graph,a.options,&before,1./60);
            a.tick();ref.tick();pivot|=ref.ride.move()==2;
            assert(!a.ride.reroute&&a.ride.move()==ref.ride.move());
            assert(std::abs(a.ride.turn-ref.ride.turn)<1e-6);
            assert(std::hypot(a.ride.x-ref.ride.x-dx,a.ride.y-ref.ride.y-dy)<.01);
        }
        assert(pivot&&a.ride.arrived);
        std::cout<<"PASS translating wall, corner pivot and shelf retain phase\n";
    }
    for(bool zy:{false,true})for(double dt:{1./30,1./60,1./144}){
        Stage a(zy);
        a.place({356,465});a.go({760,465});
        int prev=0;
        while(a.ride.routing()){
            assert(a.p.x()>=prev&&a.p.y()==437&&a.p.grounded());
            prev=a.p.x();a.tick(dt);
        }
        for(int i=0;i<1200;++i)a.tick(dt);
        assert(a.p.x()==760&&a.p.y()==437&&!a.p.moving());
        a.scene.windows[0].rect={235,385,840,826};a.change();a.tick();
        assert(a.p.x()==695&&a.p.y()==357);
        a.scene.windows[0].rect.right=650;a.change();
        assert(a.ride.freefall);
        Stage b(zy);b.go({980,900});b.finish(dt);
        assert(b.p.x()==980&&b.p.grounded()&&!b.ride.bound);
    }
    std::cout<<"PASS both motors at 30/60/144Hz, 1200 stable frames each, tracking, resize invalidation and floor handoff\n";

    for(double dt:{1./30,1./60,1./144}){
        Stage a(true);
        a.place({300,735});a.go({548,465});
        while(a.ride.routing()){
            double x=a.ride.x,y=a.ride.y;
            a.tick(dt);
            assert(std::hypot(a.ride.x-x,a.ride.y-y)<5);
        }
        assert(a.ride.legs[1]&&a.ride.legs[2]&&a.ride.legs[0]&&a.p.y()==437);
        a.go({890,580});a.finish(dt);assert(a.ride.turn<0);
        a.go({650,827});a.finish(dt);assert(std::abs(a.ride.turn)>3);
        a.scene.windows.clear();a.change();a.finish(dt);
        assert(a.p.grounded()&&a.p.y()==871&&a.ride.landings>=1&&!a.ride.bound);
        Stage b;
        b.place({450,465});b.scene.windows.insert(b.scene.windows.begin(),{77,8,{420,445,720,673},L"mask"});
        b.change();b.finish(dt);assert(b.p.grounded()&&b.p.y()==871&&b.ride.landings>1);
    }
    std::cout<<"PASS climb, convex left and right turns, underside, fall on close / occlusion, dissipative bounce\n";

    for(double dt:{1./30,1./60,1./144}){
        Stage a;
        a.place({650,465});a.go({1140,435});a.finish(dt);
        assert(a.ride.legs[3]==1&&a.p.x()==1140&&a.p.y()==407);
        a.go({1550,900});a.finish(dt);assert(a.ride.legs[4]&&a.p.grounded());
        Stage b(true);b.go({750,465});b.finish(dt);
        assert(b.ride.legs[1]&&b.ride.legs[2]&&b.ride.legs[3]&&b.p.x()==750);
        b.go({500,465});b.tick();b.scene.windows[0].rect={334,450,910,800};b.change();b.finish(dt);
        assert(b.p.x()==534&&b.p.y()==422);
        Stage c;c.p.restore(480,200,56,true);
        for(int i=0;i<150&&!c.ride.bound;++i){
            int x=c.p.x(),y=c.p.y();c.p.tick(float(dt));
            c.ride.catchShelf(c.p,x,y,c.scene,c.graph,c.options);
        }
        c.finish(dt);assert(c.p.y()==437&&c.p.grounded());
    }
    std::cout<<"PASS jump between windows, step off to floor, leap to side, motion re-plan, swept manual landing\n";

    // One physical desktop space, two monitor scales and a negative origin.
    for(int dpi:{96,120,144,192}){
        for(bool zy:{false,true}){
            Stage a(zy);
            a.scene.displays.push_back({{-1280,-95,0,960},{-1280,-95,0,900},{},dpi});
            a.scene.windows.clear();
            a.p.screens({{0,0,1700,900,96},{-1280,-95,0,900,dpi}});
            a.change();
            a.go({-300,900});
            double maxStep=0;
            for(int n=0;n<1200&&a.ride.routing();++n){
                int prev=a.p.height();
                a.tick();
                maxStep=std::max(maxStep,double(std::abs(prev-a.p.height())));
                if(std::abs(prev-a.p.height())>4)std::cerr<<"jump "<<a.p.x()<<" "<<prev<<" -> "<<a.p.height()<<" dpi "<<dpi<<"\n";
                assert(std::abs(a.p.y()+.505*a.p.height()-900)<1.1);
            }
            a.finish();assert(a.p.height()==(56*dpi+48)/96&&a.p.x()==-300);
            assert(maxStep<=4);
            a.go({240,900});a.finish();assert(a.p.x()==240&&a.p.height()==56);
            a.scene.windows.push_back({55,2,{-750,630,-300,880},L"off"});
            a.change();a.place({-470,630});a.tick();
            assert(a.p.height()==(56*dpi+48)/96);
            a.p.screens({{0,0,1700,900,96}});
            a.scene.displays.pop_back();a.change();a.tick();
            assert(!a.ride.bound&&a.p.x()>=0&&a.p.height()==56);
            std::cout<<"PASS 96 -> "<<dpi<<" -> 96 DPI "<<(zy?"zy":"Prune")
                     <<" seam max size delta "<<maxStep<<"px, negative x and screen unplug\n";
        }
    }
    {
        Stage a(true);
        a.place({300,510});a.go({600,465});
        while(a.ride.move()!=2)a.tick();
        for(int k=0;k<10;++k)a.tick();
        const auto before=a.graph;
        auto angle=a.ride.turn;
        a.scene.windows.insert(a.scene.windows.begin(),{60,1,{1170,260,1450,320},L"unrelated"});
        a.graph.build(a.scene);
        a.ride.refresh(a.p,a.scene,a.graph,a.options,&before);a.tick();
        assert(a.ride.move()==2&&std::abs(angle-a.ride.turn)<.11);
        a.finish();assert(a.p.x()==600);
        std::cout<<"PASS unrelated Z-order changes do not interrupt an active corner\n";
    }

}
