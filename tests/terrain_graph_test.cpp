#include "terrain_graph.h"
#include "playground.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <iostream>
#include <random>

using namespace prune::terrain;
namespace {
Display primary() { return {{0,0,1000,800},{0,0,1000,760},{0,760,1000,800}}; }
WindowInfo window(Window id, Box r) { return {id,id+10,r,L"editor.exe"}; }
int find(const std::vector<Surface>& surfaces, Window id, Kind k, double first=-1, int screen=-1) {
    for (int i=0; i<int(surfaces.size()); ++i) {
        const auto& s=surfaces[i];
        if (s.hwnd==id && s.kind==k && (screen<0 || s.display==screen) &&
            (first==-1 || (vertical(k) ? s.a.y : s.a.x)==first)) return i;
    }
    return -1;
}
const Surface& get(const std::vector<Surface>& ss, Window id, Kind k, double first=-1, int screen=-1) {
    int i=find(ss,id,k,first,screen);
    assert(i>=0);
    return ss[i];
}
void visibility() {
    Snapshot snapshot{{primary()},{window(1,{100,150,350,310}),window(2,{300,80,410,270}),
        window(3,{450,100,560,240}),window(4,{30,320,101,450}),window(5,{790,440,800,500}),
        window(6,{100,200,800,500})}};
    snapshot.windows[0].eligible=false; // Excluded apps can still cover other apps.
    snapshot.windows[1].eligible=false;
    snapshot.windows[2].occludes=false;
    Graph graph;
    graph.build(snapshot);
    const auto& v=graph.surfaces;
    const auto& o=graph.occluded;
    assert(find(v,1,Kind::Shelf)<0);
    assert(get(v,6,Kind::Shelf,410).b.x==800);
    assert(get(v,6,Kind::Shelf).generation==16);
    assert(get(o,6,Kind::Shelf,100).b.x==410);
    assert(get(v,6,Kind::Left,310).b.y==320);
    assert(get(v,6,Kind::Left,450).b.y==500);
    assert(get(o,6,Kind::Left,320).b.y==450);
    assert(get(v,6,Kind::Right).b.y==440);
    assert(get(v,6,Kind::Under).b.x==790);
    assert(get(o,6,Kind::Under,790).b.x==800);
    std::reverse(snapshot.windows.begin(),snapshot.windows.end());
    graph.build(snapshot);
    assert(get(v,6,Kind::Shelf).length()==700 && find(o,6,Kind::Under)<0);
    snapshot.windows={window(7,{-5,-5,1005,765}),window(6,{100,200,800,500})};
    graph.build(snapshot);
    assert(v.size()==3 && o.size()==4);
    snapshot.windows.clear();
    graph.build(snapshot);
    assert(v.size()==3 && o.empty() && graph.links.size()==4);
    std::cout<<"PASS  Z-order union, excluded occluders, exclusive edges, clipping and rebuild\n";
}
void monitors() {
    Display left{{-1280,-264,0,800},{-1280,-264,0,760},{},144};
    Snapshot snapshot{{primary(),left},{window(7,{-160,300,200,800})}};
    Graph graph;
    graph.build(snapshot);
    const auto& v=graph.surfaces;
    assert(get(v,7,Kind::Shelf,-160,1).b.x==0 && get(v,7,Kind::Shelf,0,0).b.x==200);
    assert(get(v,7,Kind::Left).b.y==760 && find(v,7,Kind::Under)<0);
    assert(find(v,0,Kind::ScreenLeft,-1,0)<0);
    assert(get(v,0,Kind::ScreenRight,-1,1).b.y==0);
    assert(get(v,0,Kind::Floor,-1280,1).length()==1280);
    assert(get(v,0,Kind::Floor,0,0).a.y==760);
    for (Window id:{0,7}) {
        auto k=id ? Kind::Shelf : Kind::Floor;
        auto path=graph.plan(find(v,id,k,-1,1),{-100,0},find(v,id,k,-1,0),{100,0},Ability{});
        assert(path.steps.size()==3 && path.steps[1].move==Move::Walk);
        assert(path.steps[1].start.x==0 && path.steps[1].end.x==0);
    }
    for (const auto& l:graph.links) {
        const auto& adj=v[l.from].adjacent;
        assert(std::find(adj.begin(),adj.end(),l.to)!=adj.end());
    }
    snapshot.displays[0].autoHide=true;
    snapshot.displays[1].fullscreen=true;
    graph.build(snapshot);
    assert(get(v,0,Kind::Floor,0).a.y==800);
    assert(find(v,7,Kind::Left)<0 && find(v,0,Kind::ScreenLeft,-1,1)<0);
    assert(get(v,0,Kind::ScreenLeft,-1,0).a.y==760);
    assert(get(v,0,Kind::Floor,-1280).a.y==760);
    snapshot.displays={primary()};
    snapshot.displays[0].work=snapshot.displays[0].screen;
    graph.build(snapshot);
    assert(get(v,0,Kind::Floor).a.y==760);
    snapshot.displays[0].taskbar={0,0,64,800};
    graph.build(snapshot);
    assert(get(v,0,Kind::Floor).a.x==64 && get(v,0,Kind::Floor).a.y==800);
    assert(get(v,0,Kind::ScreenLeft).a.x==64);
    snapshot.displays.clear();
    graph.build(snapshot);
    assert(v.empty() && graph.links.empty());
    std::cout<<"PASS  Negative coordinates, mixed DPI, monitor seam, taskbar, auto-hide and fullscreen\n";
}

Ability pet(bool zy) {
    Ability a;
    a.zy=zy;
    a.speed=2*a.height;
    a.gravity=22*a.height;
    a.jump=(zy?10:16)*a.height;
    return a;
}
int count(const Route& path, Move m) {
    return int(std::count_if(path.steps.begin(),path.steps.end(),[=](const Step& s){return s.move==m;}));
}
bool near(double x, double y) { return std::abs(x-y)<1e-6; }
bool near(Point a, Point b) { return near(a.x,b.x) && near(a.y,b.y); }
Point center(const Surface& s, Point p, double r) {
    if (s.kind==Kind::Left || s.kind==Kind::ScreenRight) p.x-=r;
    else if (vertical(s.kind)) p.x+=r;
    else p.y+=s.kind==Kind::Under ? r : -r;
    return p;
}
void checkMotion(const Graph& graph, const Route& path, const Ability& a) {
    assert(path.cost>0 && std::isfinite(path.cost) && path.reason.empty());
    const auto& v=graph.surfaces;
    const double r=.505*a.height;
    int previous=-1;
    std::vector<bool> visited(v.size());
    visited[path.steps.front().from]=true;
    Point contact;
    for (const auto& e:path.steps) {
        assert(previous<0 || (previous==e.from && near(contact,e.start)));
        if (e.from!=e.to) {
            assert(!visited[e.to]);
            visited[e.to]=true;
        }
        previous=e.to;
        contact=e.end;
        auto on=[](const Surface& s, Point p){
            return p.x>=s.a.x && p.x<=s.b.x && p.y>=s.a.y && p.y<=s.b.y;
        };
        assert(on(v[e.from],e.start) && on(v[e.to],e.end));
        Point src=center(v[e.from],e.start,r), dst=center(v[e.to],e.end,r);
        if (e.move==Move::Walk) assert(horizontal(v[e.from].kind) && horizontal(v[e.to].kind));
        if (e.move==Move::Climb) assert(a.zy && !horizontal(v[e.from].kind));
        if (e.move==Move::Corner) assert(a.zy && (near(src,dst) || near(e.start,e.end)));
        if (e.move!=Move::Jump && e.move!=Move::Drop) continue;
        assert(e.duration>0);
        double vx=(dst.x-src.x)/e.duration;
        double vy=(dst.y-src.y)/e.duration-.5*a.gravity*e.duration;
        assert(std::abs(vx)<=6*a.height+1e-6 && -vy<=a.jump+1e-6);
        assert(vy+a.gravity*e.duration>=-1e-6);
        if (e.move==Move::Drop) assert(near(vy,0));
        double lastY=src.y;
        for (int n=1; n<=240; ++n) {
            double t=e.duration*n/240.;
            Point p{src.x+vx*t,src.y+vy*t+.5*a.gravity*t*t};
            assert(p.y>=r-1e-6);
            for (const auto& s:v) {
                if (!horizontal(s.kind) || lastY+r>=s.a.y || p.y+r<s.a.y || n==240) continue;
                assert(p.x<s.a.x || p.x>s.b.x);
            }
            lastY=p.y;
            if (n==240) assert(near(p,dst));
        }
    }
}
void access() {
    Display desk{{0,0,1200,940},{0,0,1200,900},{0,900,1200,940}};
    Snapshot snapshot{{desk},{window(1,{300,465,890,827})}};
    Graph graph;
    graph.build(snapshot);
    const auto& v=graph.surfaces;
    const int floor=find(v,0,Kind::Floor), top=find(v,1,Kind::Shelf), left=find(v,1,Kind::Left);
    const Point start{100,900}, goal{430,465};
    auto p=pet(false),z=pet(true);
    assert(graph.plan(floor,start,top,goal,p).reason=="unreachable");
    assert(graph.plan(floor,start,left,{300,620},p).reason=="disabled");
    auto route=graph.plan(floor,start,top,goal,z);
    checkMotion(graph,route,z);
    assert(count(route,Move::Jump)==1 && count(route,Move::Climb)==1 && count(route,Move::Corner)==1);
    assert(route.steps[1].to==left && near(route.steps[1].end,{300,827}));
    auto back=graph.plan(left,{300,650},floor,start,z);
    checkMotion(graph,back,z);
    assert(count(back,Move::Drop)==1);
    const int under=find(v,1,Kind::Under);
    auto hanging=graph.plan(left,{300,620},under,{610,827},z);
    checkMotion(graph,hanging,z);
    assert(count(hanging,Move::Corner)==1 && count(hanging,Move::Climb)==2);
    auto disabled=z;
    disabled.underside=false;
    assert(graph.plan(left,{300,620},under,{610,827},disabled).reason=="disabled");
    disabled.sides=false;
    assert(graph.plan(floor,start,top,goal,disabled).steps.empty());
    snapshot.windows.insert(snapshot.windows.begin(),window(2,{110,678,413,746}));
    graph.build(snapshot);
    auto steps=graph.plan(floor,start,find(v,1,Kind::Shelf),goal,p);
    checkMotion(graph,steps,p);
    assert(count(steps,Move::Jump)==2 && count(steps,Move::Climb)==0);
    auto tired=p;
    tired.energy=.35;
    assert(graph.plan(floor,start,find(v,1,Kind::Shelf),goal,tired).cost>steps.cost);
    tired.energy=0;
    assert(graph.plan(floor,start,find(v,1,Kind::Shelf),goal,tired).reason=="energy");
    std::cout<<"PASS  Wall grab, climb, corner, underside, release, two-jump route, controls and fatigue\n";
}
void connectedWall() {
    auto z=pet(true);
    Graph graph;
    for (int bottom:{740,760,900}) {
        graph.build({{primary()},{window(1,{200,140,750,bottom})}});
        const auto& v=graph.surfaces;
        const int floor=find(v,0,Kind::Floor);
        for (auto kind:{Kind::Left,Kind::Right,Kind::ScreenLeft,Kind::ScreenRight}) {
            bool screen=kind==Kind::ScreenLeft || kind==Kind::ScreenRight;
            const int side=find(v,screen?0:1,kind);
            double x=v[side].a.x;
            auto route=graph.plan(floor,{440,760},side,{x,300},z);
            checkMotion(graph,route,z);
            assert(count(route,Move::Corner)==1 && count(route,Move::Jump)==0);
            assert(near(route.steps[1].end.y,760-.505*z.height));
            auto disabled=z;
            disabled.screen=disabled.sides=false;
            assert(graph.plan(floor,{440,760},side,{x,300},disabled).reason=="disabled");
        }
    }
    std::cout<<"PASS  Inside turns at left/right display and visible, raised and clipped window sides\n";
}
void descent() {
    Snapshot snapshot{{primary()},{window(1,{300,170,510,340}),window(2,{120,430,730,630})}};
    Graph graph;
    graph.build(snapshot);
    const auto& v=graph.surfaces;
    const int floor=find(v,0,Kind::Floor), top=find(v,1,Kind::Shelf);
    auto p=pet(false);
    auto path=graph.plan(top,{380,170},floor,{340,760},p);
    checkMotion(graph,path,p);
    assert(count(path,Move::Drop)==2);
    snapshot.windows[1].rect={0,430,1000,630};
    graph.build(snapshot);
    assert(graph.plan(top,{380,170},floor,{340,760},p).reason=="unreachable");
    snapshot.windows={window(1,{0,430,500,620}),window(2,{500,430,1000,670})};
    graph.build(snapshot);
    assert(graph.plan(find(v,1,Kind::Shelf),{480,430},floor,{550,760},p).reason=="unreachable");
    assert(graph.plan(-1,{},floor,{},p).reason=="invalid");
    snapshot.windows={window(1,{30,20,500,300}),window(2,{700,120,730,585})};
    graph.build(snapshot);
    assert(graph.plan(floor,{340,760},find(v,1,Kind::Shelf),{300,20},p).reason=="clearance");
    assert(graph.plan(floor,{340,760},find(v,2,Kind::Left),{700,420},pet(true)).reason=="unreachable");
    std::cout<<"PASS  Intervening landing, blocked descent, stale index, headroom and reachability\n";
}

// Maximised VS Code geometry, 150% DPI and a 41 px status strip.
Snapshot statusScene(Interior type=Interior::Panel){
    return {{{{0,0,2560,1600},{0,0,2560,1528},{0,1528,2560,1600},144}},
            {{5,21,{0,1487,2560,1528},{},true,false,type,1,Rail},
             window(1,{0,0,2560,1528})}};
}

void frontReturn(){
    for(auto type:{Interior::Panel,Interior::Marked,Interior::Toolbar,Interior::Divider})
    for(bool zy:{false,true})for(int dip:{32,48,96})for(int hz:{30,60,144}){
        auto sc=statusScene(type);
        Graph g;g.build(sc);
        int floor=find(g.surfaces,0,Kind::Floor),rail=find(g.surfaces,5,Kind::Shelf);
        Point low{1095,1528},high{1095,1487};
        Ride r(zy);
        prune::Placement pos;
        pos.screens({{0,0,2560,1528,144}});pos.crawler(zy);pos.gravity(true);
        pos.restore(1095,1487,dip,true);
        Options o;
        assert(r.place(pos,sc,g,floor,low));
        const auto ability=r.ability(pos,o);
        auto up=g.plan(floor,low,rail,high,ability),down=g.plan(rail,high,floor,low,ability);
        checkMotion(g,up,ability);checkMotion(g,down,ability);
        assert(count(up,Move::Jump)==1&&down.steps.size()==1&&count(down,Move::Drop)==1);
        assert(near(down.steps[0].duration,std::sqrt(82./ability.gravity)));
        const double dt=1./hz;
        auto tick=[&](){
            r.tick(dt,pos,sc,g,o);
            pos.tick(float(dt));
            prune::Pose pose;
            r.shape(pose,0,0);
            assert(std::isfinite(pose.stretch+pose.pitch));
            return pose;
        };
        assert(r.route(pos,sc,g,rail,high,o));
        for(int n=0;n<2*hz&&r.routing();++n)tick();
        assert(r.bound&&r.surface==rail&&r.legs[int(Move::Jump)]==1);
        assert(r.route(pos,sc,g,floor,low,o));
        bool loaded=false,rolled=false,compressed=false;
        double before=0;
        for(int n=0;n<hz*2&&r.bound;++n){
            auto pose=tick();
            assert(near(r.x,low.x)&&!r.freefall);
            assert(std::abs(pose.pitch-before)<.275);before=pose.pitch;
            if(r.routing()){
                assert(near(r.y,high.y-.505*r.h+.5*r.g*r.elapsed*r.elapsed));
                if(!r.elapsed)loaded|=pose.stretch<-.052&&(zy?pose.tapLeft>.21:pose.orbAngle<-.08);
                else rolled|=pose.pitch<(zy?-.20:-.30);
            }else compressed|=pose.stretch<-.016;
        }
        assert(loaded&&rolled&&compressed);
        assert(!r.bound&&r.legs[int(Move::Drop)]==1&&pos.grounded()&&!pos.projected());
    }
    std::cout<<"PASS  full-width status rail round trips, release, gravity, compression and native handoff at 30/60/144 Hz\n";

    auto denied=[](const Snapshot& sc){
        Graph g;g.build(sc);
        const int f=find(g.surfaces,0,Kind::Floor),s=find(g.surfaces,5,Kind::Shelf);
        assert(f>=0&&s>=0);
        auto a=pet(false);a.height=72;
        assert(g.plan(s,{1095,1487},f,{1095,1528},a).reason=="unreachable");
    };
    auto sc=statusScene();sc.windows[0].interior=Interior::None;sc.windows[0].host=0;denied(sc);
    sc=statusScene();sc.windows[0].masks={{0,1494,2560,1522}};denied(sc);
    sc=statusScene();sc.windows[0].host=0;denied(sc);
    sc=statusScene();sc.windows[1].eligible=false;denied(sc);
    sc=statusScene();
    Graph g;g.build(sc);
    const int f=find(g.surfaces,0,Kind::Floor),s=find(g.surfaces,5,Kind::Shelf);
    Ride r;prune::Placement pos;Options o;
    pos.screens({{0,0,2560,1528,144}});pos.gravity(true);pos.restore(1095,1487,48,true);
    assert(r.place(pos,sc,g,s,{1095,1487})&&r.route(pos,sc,g,f,{1095,1528},o));
    r.tick(.05,pos,sc,g,o);
    auto old=g;
    auto pop=window(9,{0,1492,2560,1528});pop.eligible=false;
    sc.windows.insert(sc.windows.begin(),pop);denied(sc);
    g.build(sc);r.refresh(pos,sc,g,o,&old,.05);
    for(int n=0;n<30;++n)r.tick(1./60,pos,sc,g,o);
    assert(!r.routing()&&!r.freefall&&r.surface==s&&r.bound&&!r.legs[int(Move::Drop)]);
    std::cout<<"PASS  no through route on ordinary, masked or stale surfaces, popup cancels pending release\n";
}

void layers(){
    for(bool zy:{false,true})for(int hz:{30,60,144}){
        Snapshot sc{{primary()},{{10,20,{120,180,880,208},{},true,false,Interior::Toolbar,1,Rail},
                                 {11,21,{120,352,880,353},{},true,false,Interior::Marked,1,Rail|Lip},
                                 {12,22,{120,601,880,614},{},true,false,Interior::Divider,1,Rail},
                                 window(1,{0,0,1000,760})}};
        Graph g;g.build(sc);
        const auto& v=g.surfaces;
        const int first=find(v,10,Kind::Shelf),floor=find(v,0,Kind::Floor);
        prune::Placement pos;Ride r(zy);Options o;
        pos.screens({{0,0,1000,760,96}});pos.crawler(zy);pos.gravity(true);
        pos.restore(413,180,60,true);
        const Point top{413,180},ground{413,760};
        assert(r.place(pos,sc,g,first,top));
        const double dt=1./hz;
        const int height=r.h;
        auto tick=[&](){r.tick(dt,pos,sc,g,o);pos.tick(float(dt));};
        for(int n=0;n<3*hz;++n)tick();
        assert(r.surface==first&&r.bound&&!r.flight()&&near(r.x,413));
        assert(r.route(pos,sc,g,floor,ground,o));
        assert(r.path.size()==3);
        for(const auto& step:r.path){
            assert(step.move==Move::Drop&&near(step.start.x,413)&&near(step.end.x,413));
        }
        unsigned touched=0;
        double last=0;
        for(int n=0;n<9*hz&&r.bound;++n){
            tick();
            prune::Pose pose;r.shape(pose,0,0);
            assert(std::abs(pose.pitch-last)<.25);last=pose.pitch;
            if(!r.hit)continue;
            assert(touched<3&&r.h==height&&near(r.x,413));
            assert(near(r.y+.505*r.h,std::array<double,3>{352,601,760}[touched]));
            ++touched;
        }
        assert(touched==3&&pos.grounded()&&!r.bound);

        // A newly opened ordinary window interrupts a long fall. Do not
        // snap to the ground, re-grab the old rail or miss the new one.
        sc.windows.erase(sc.windows.begin()+1,sc.windows.begin()+3);
        g.build(sc);
        assert(r.place(pos,sc,g,find(v,10,Kind::Shelf),top));
        assert(r.route(pos,sc,g,find(v,0,Kind::Floor),ground,o));
        for(int n=0;n<hz&&r.elapsed<.19;++n)tick();
        assert(r.flight()&&r.vy>0);
        auto old=g;
        const auto before=r.y,speed=r.vy;
        sc.windows.insert(sc.windows.begin(),window(99,{330,430,570,488}));
        g.build(sc);r.refresh(pos,sc,g,o,&old,.05);
        assert(r.freefall&&near(before,r.y)&&near(speed,r.vy));
        for(int n=0;n<4*hz&&r.freefall;++n){tick();assert(r.y+.505*r.h<430.001);}
        assert(!r.freefall&&r.foot.owner==99&&r.bound);

        // A surface at the rising foot's rounded coordinate is not a
        // landing, even if sampling returned the same y two frames in a row.
        r.cancel(pos);
        pos.project(413,400,0,-.5,60,false,true,false,0,1200);pos.unbind();
        assert(pos.vy()<0);
        r.catchShelf(pos,413,400,sc,g,o);
        assert(!r.bound&&pos.vy()<0);
    }
    std::cout<<"PASS  idle stays on rail, three opt-in vertical descents, inserted window catch, upward exclusion\n";
}
void gap() {
    Snapshot snapshot{{primary()},{window(2,{340,100,470,370}),window(1,{100,180,900,490})}};
    snapshot.windows[0].eligible=false;
    Graph graph;
    graph.build(snapshot);
    const auto& v=graph.surfaces;
    auto p=pet(false);
    auto path=graph.plan(find(v,1,Kind::Shelf,100),{150,180},find(v,1,Kind::Shelf,470),{760,180},p);
    checkMotion(graph,path,p);
    assert(count(path,Move::Jump)==1 && count(path,Move::Walk)==2);
    snapshot.windows[0].rect={200,100,800,370};
    graph.build(snapshot);
    assert(graph.plan(find(v,1,Kind::Shelf,100),{150,180},find(v,1,Kind::Shelf,800),{835,180},p).steps.empty());
    std::cout<<"PASS  Jumpable gap in a split shelf, larger occlusion invalidating route\n";
}
void seam() {
    Display low=primary(), high{{-1280,0,0,800},{-1280,0,0,760},{},144};
    low.autoHide=true;
    Graph graph;
    auto a=pet(false);
    graph.build({{low,high},{}});
    const auto& v=graph.surfaces;
    const int home=find(v,0,Kind::Floor,-1,0), away=find(v,0,Kind::Floor,-1,1);
    auto outbound=graph.plan(home,{100,800},away,{-100,760},a);
    auto back=graph.plan(away,{-100,760},home,{100,800},a);
    checkMotion(graph,outbound,a);
    checkMotion(graph,back,a);
    assert(count(outbound,Move::Jump)==1 && count(back,Move::Drop)==1);
    high.screen.right=high.work.right=-30;
    graph.build({{low,high},{}});
    assert(graph.plan(home,{100,800},away,{-100,760},a).reason=="unreachable");
    std::cout<<"PASS  Unequal floor jump/drop, disconnected displays blocked\n";
}

void hostLip(){
    auto bar=window(2,{100,172,900,220});
    bar.host=1;bar.occludes=false;bar.interior=Interior::Toolbar;bar.edges=Lip;
    Snapshot s{{primary()},{bar,window(1,{98,110,902,720})}};
    Graph g;
    for(auto type:{Interior::Toolbar,Interior::Marked})for(int dpi:{96,144,192}){
        s.windows[0].interior=type;
        s.displays[0].dpi=dpi;
        g.build(s);
        auto zy=pet(true);
        const int lip=find(g.surfaces,2,Kind::Under);
        for(Kind side:{Kind::Left,Kind::Right}){
            const int wall=find(g.surfaces,1,side);
            const double x=side==Kind::Left?98.:902.;
            auto there=g.plan(wall,{x,320},lip,{425,220},zy);
            auto back=g.plan(lip,{425,220},wall,{x,320},zy);
            for(auto& route:{there,back}){
                assert(count(route,Move::Corner)==1);
                assert(std::any_of(route.steps.begin(),route.steps.end(),[](auto e){return e.lipTurn;}));
            }
            for(int k=0;k<3;++k){
                auto disabled=zy;
                if(!k)disabled.zy=false;
                if(k==1)disabled.underside=false;
                if(k==2)disabled.sides=false;
                assert(g.plan(wall,{x,320},lip,{425,220},disabled).steps.empty());
            }
        }
    }
    auto turns=[&](){
        g.build(s);
        return std::count_if(g.links.begin(),g.links.end(),[](auto e){return e.lipTurn;});
    };
    s.windows[0].masks={{898,175,900,222}};
    assert(turns()==2); // only the left pair remains
    s.windows.insert(s.windows.begin(),window(4,{98,218,100,225}));
    assert(turns()==0); // even a frame-only obstruction counts
    s.windows={{bar,window(1,{80,110,920,720})}};
    assert(turns()==0);
    s.windows[1]=window(3,{98,110,902,720});
    assert(turns()==0);
    std::cout<<"PASS real host-lip turns, both directions, ability gates, clipped endpoints and gap occlusion\n";
}

void editorRails(){
    // Coordinates only, matching the 150% desktop with two high panels.
    auto editor=[](){
        return Snapshot{{{{0,0,2560,1600},{0,0,2560,1528},{0,1528,2560,1600},144}},
            {{100,100,{333,1074,1698,1075},{},true,false,Interior::Divider,1,Rail},
             {101,101,{1718,1310,2540,1311},{},true,false,Interior::Panel,1,Rail},
             {102,102,{0,1487,2560,1528},{},true,false,Interior::Panel,1,Rail},
             {333,333,{333,45,334,1487},{},true,false,Interior::Divider,1,West|East},
             {1698,1698,{1698,45,1699,1487},{},true,false,Interior::Divider,1,West|East},
             window(1,{0,0,2560,1528})}};
    };
    const Point floor{1150,1528},terminal{1130,1074},input{2074,1310};
    Options o;o.screen=o.underside=false;
    auto trip=[&](const Snapshot& s,bool zy,int dip,Point target,bool endTurn){
        Graph g;g.build(s);
        Ride r(zy);prune::Placement pos;
        pos.screens({{0,0,2560,1528,144}});pos.crawler(zy);pos.gravity(true);
        pos.restore(1150,1528,dip,true);
        assert(r.place(pos,s,g,nearest(g,floor),floor));
        const auto ability=r.ability(pos,o);
        auto go=[&](Point at,bool up){
            assert(r.route(pos,s,g,nearest(g,at),at,o));
            if(up&&endTurn){
                bool corner=false;
                for(const auto& step:r.path)corner|=step.lipTurn&&g.surfaces[step.to].hwnd==100;
                assert(corner);
            }
            if(up&&!zy&&dip==32&&near(at,terminal))
                assert(std::any_of(r.path.begin(),r.path.end(),[&](const Step& step){
                    return step.move==Move::Jump&&g.surfaces[step.from].hwnd==101&&
                           g.surfaces[step.to].hwnd==100;
                }));
            for(const auto& step:r.path)if(step.move==Move::Jump){
                const auto src=center(g.surfaces[step.from],step.start,.505*r.h);
                const auto dst=center(g.surfaces[step.to],step.end,.505*r.h);
                const double launch=(src.y-dst.y)/step.duration+.5*ability.gravity*step.duration;
                assert(!step.lever||(!zy&&ability.lever));
                assert(launch<=ability.jump*(step.lever?1.115:1.)+.0001);
            }
            for(int k=0;k<60*55&&r.routing();++k){
                const auto angle=r.turn;
                r.tick(1./60,pos,s,g,o);pos.tick(1.f/60);
                assert(!r.freefall&&std::abs(r.turn-angle)<.35);
            }
            assert(!r.routing()&&r.surface==nearest(g,at));
            assert(near(r.x,at.x)&&near(r.y+.505*r.h,at.y));
        };
        go(target,true);
        go({target.x+115.,target.y},false);
        go(floor,false);
        for(int k=0;k<30&&r.bound;++k)r.tick(1./60,pos,s,g,o);
        assert(!r.bound&&pos.grounded());
    };
    for(bool zy:{false,true})for(int dip:{32,40,48,64})for(auto target:{input,terminal})
        trip(editor(),zy,dip,target,false);
    for(int side:{3,4}){
        auto s=editor();s.windows[7-side].eligible=false;
        s.windows[side].rect.top=1074;
        for(int dip:{32,40,48})trip(s,true,dip,terminal,true);
    }
    for(int mode=0;mode<5;++mode){
        auto s=editor();s.windows[3].eligible=false;
        auto& wall=s.windows[4];wall.rect.top=1074;
        if(mode==0)wall.eligible=false;
        if(mode==1)wall.rect={1700,1074,1701,1487};
        if(mode==2)wall.host=2;
        if(mode==3){wall.rect.top=720;wall.masks={{1698,700,1699,1074}};}
        if(mode==4)s.windows[0].masks={{1697,1074,1698,1075}};
        Graph g;g.build(s);
        auto z=pet(true);z.height=48;z.jump=10.8*z.height;z.gravity=20*z.height;z.screen=false;
        assert(g.plan(nearest(g,floor),floor,nearest(g,terminal),terminal,z).steps.empty());
    }
    std::cout<<"PASS  editor terminal and input rail, divider corners, patrol, return, gaps and occlusion\n";
}
void stress() {
    std::mt19937 random(20261227);
    Graph graph;
    const auto& v=graph.surfaces;
    int planned=0;
    using clock=std::chrono::steady_clock;
    const auto start=clock::now();
    for (int scene=0;scene<50;++scene) {
        Snapshot snapshot{{primary()},{}};
        for (int id=1;id<=16;++id) {
            const int x=int(random()%1020)-140,y=int(random()%690)+10;
            snapshot.windows.push_back(window(id,{x,y,x+90+int(random()%350),y+60+int(random()%360)}));
        }
        graph.build(snapshot);
        auto middle=[&](int i) {
            return Point{(v[i].a.x+v[i].b.x)*.5,(v[i].a.y+v[i].b.y)*.5};
        };
        for (int n=0;n<20;++n) {
            const int from=(n%3==0) ? 0 : int(random()%v.size()),to=int(random()%v.size());
            if (from==to) continue;
            auto a=pet(n%4!=0);
            auto route=graph.plan(from,middle(from),to,middle(to),a);
            if (route.steps.empty()) {
                assert(!route.reason.empty());
                continue;
            }
            ++planned;
            checkMotion(graph,route,a);
            assert(route.steps.front().from==from && route.steps.back().to==to);
        }
    }
    assert(planned>100);
    std::cout<<"PASS  "<<planned<<" successful paths sampled over 50 randomized scenes in "
             <<std::chrono::duration_cast<std::chrono::milliseconds>(clock::now()-start).count()<<" ms\n";

    Snapshot tiled{{{{0,0,3840,2160},{0,0,3840,2160},{},192}},{}};
    for (int row=0;row<9;++row) for (int column=0;column<16;++column) {
        int x=240*column+30,y=240*row+80;
        tiled.windows.push_back(window(16*row+column+1,{x,y,x+180,y+100}));
    }
    const auto begin=clock::now();
    graph.build(tiled);
    auto a=pet(true);
    auto route=graph.plan(find(v,0,Kind::Floor),{120,2160},find(v,16,Kind::Shelf),{3720,80},a);
    const auto end=clock::now();
    checkMotion(graph,route,a);
    std::cout<<"PASS  144 tiled windows, "<<v.size()<<" surfaces, graph build and corner-to-corner plan in "
             <<std::chrono::duration_cast<std::chrono::microseconds>(end-begin).count()<<" us\n";
}
}
int main() {
    visibility();
    monitors();
    access();
    connectedWall();
    descent();
    frontReturn();
    layers();
    gap();
    seam();
    hostLip();
    editorRails();
    stress();
}
