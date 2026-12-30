#include "terrain_graph.h"
#include <algorithm>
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
    gap();
    seam();
    stress();
}
