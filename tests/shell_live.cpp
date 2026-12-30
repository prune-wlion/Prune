// Opt-in, strictly local compatibility probe, not part of Prune's startup.
// Specify one HWND of a window you have chosen to test. No screen pixels,
// keyboard/mouse injection, window activation or layout changes. Print counts
// and timings only. The motor checks replay one snapshot in process.
#include "terrain_win.h"
#include "playground.h"
#include <windows.h>
#include <iostream>
#include <cmath>
#include <algorithm>
using namespace prune::terrain;
namespace {
// A high divider may be reached by hand even without a ladder from
// the taskbar. Release slightly above it and run normal contact physics.
bool settle(const Graph& graph,const Snapshot& scene,int id,bool zy){
    const auto& edge=graph.surfaces[id];
    const auto& d=scene.displays[edge.display];
    const auto a=d.work;
    prune::Placement pos;
    pos.screens({{a.left,a.top,a.right,a.bottom,d.dpi}});
    pos.crawler(zy);pos.gravity(true);
    const int dip=zy?39:48;
    const double x=(edge.a.x+edge.b.x)*.5;
    const double h=dip*d.dpi/96.;
    if(edge.a.y-a.top<1.16*h||edge.length()<h)return false;
    pos.restore(int(x),int(edge.a.y-.64*h),dip,true);
    Ride ride(zy); Options options;
    for(int i=0;i<120;++i){
        const auto px=pos.x(),py=pos.y();
        ride.tick(1./60,pos,scene,graph,options);
        pos.tick(1.f/60);
        if(!ride.bound)ride.catchShelf(pos,px,py,scene,graph,options);
    }
    return ride.bound&&ride.surface==id&&pos.grounded();
}
bool trip(const Graph& graph,const Snapshot& world,int floor,int dest,bool zy){
    auto& q=graph.surfaces[dest];
    const auto& display=world.displays[q.display];auto work=display.work;
    Point aim{(q.a.x+q.b.x)*.5,(q.a.y+q.b.y)*.5};
    prune::Placement pos;
    pos.screens({{work.left,work.top,work.right,work.bottom,display.dpi}});
    pos.crawler(zy);pos.gravity(true);pos.restore((work.left+work.right)/2,work.bottom,zy?39:48,true);
    Ride ride(zy);
    if(!pos.grounded()||ride.support(pos,graph)!=floor)return false;
    Point base{double(pos.x()),graph.surfaces[floor].a.y};
    Options options;
    for(int leg=0;leg<2;++leg){
        int end=leg?floor:dest;
        Point goal=leg?base:aim;
        if(!ride.route(pos,world,graph,end,goal,options))return false;
        for(int i=0;ride.routing()&&i<7200;++i){
            ride.tick(1./60,pos,world,graph,options);pos.tick(1.f/60);
            prune::Pose pose{};ride.shape(pose,0,0);
            if(!std::isfinite(ride.x+ride.y+pose.wallTurn))return false;
        }
        if(ride.routing()||!ride.arrived||ride.surface!=end||
           std::hypot(ride.foot.point.x-goal.x,ride.foot.point.y-goal.y)>.1)return false;
    }
    return true;
}
}
int main(int argc,char** argv){
    if(argc!=3)return 2;
    const bool structural=std::string(argv[1])=="--foreground-structure";
    const bool automatic=structural||std::string(argv[1])=="--foreground-hwnd";
    const bool visible=automatic||std::string(argv[1])=="--visible-hwnd";
    if(!visible&&std::string(argv[1])!="--selected-hwnd")return 2;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const Window id=std::strtoull(argv[2],nullptr,0);
    auto hwnd=reinterpret_cast<HWND>(id);DWORD pid=0;
    if(!id||!GetWindowThreadProcessId(hwnd,&pid)||GetAncestor(hwnd,GA_ROOT)!=hwnd)return 3;
    Desktop env;
    // Isolate this process so that an unrelated foreground app never enters
    // the motion replay. The regular product also clips other top-level apps.
    if(!visible)env.onlyProcess(pid);
    if(automatic&&GetForegroundWindow()!=hwnd)return 10;
    env.start();Options options;options.contrastEdges=!structural;env.poll(options,true,automatic?id:0);
    WindowInfo root{};
    for(auto& w:env.snapshot().windows)if(w.hwnd==id)root=w;
    if(!root.hwnd||(!automatic&&!env.authorize(root,true)))return 4;
    auto start=GetTickCount64();
    int seen=-1;unsigned detected=0;
    unsigned changes=0,prev=0;
    Snapshot captured;
    while(GetTickCount64()-start<9600){
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        if(automatic&&GetForegroundWindow()!=hwnd)return 10;
        env.poll(options,false,automatic?id:0);
        if(!env.interior(root)){
            if(automatic) {Sleep(8);continue;}
            return 5;
        }
        if(automatic&&!env.automatic(root))return 11;
        if(visible&&env.survey(root)==Survey::Covered&&GetTickCount64()-start>1200){
            std::cout<<"Covered by another window, waiting for visibility. requests="<<env.stats().samples<<"\n";
            env.clearInterior();env.stop();return 9;
        }
        if(int(env.stats().samples)!=seen){
            seen=int(env.stats().samples);
            unsigned n=0;
            for(auto& w:env.snapshot().windows)if(w.host==id)++n;
            std::cout<<"ms="<<GetTickCount64()-start<<" requests="<<seen<<" timeouts="<<env.stats().timeouts
                     <<" total_worker_us="<<env.stats().probeUs<<" confirmed="<<n<<" contrast="<<env.stats().contrastTracks<<"\n";
            if(n&&env.survey(root)==Survey::Ready){
                captured=env.snapshot();
                if(prev&&prev!=n)++changes;
                prev=n;++detected;
                if(detected>=4)break;
            }
        }
        Sleep(12);
    }
    env.clearInterior();env.poll(options,true);
    for(auto& w:env.snapshot().windows)if(w.host==id)return 6;
    env.stop();
    if(!detected){std::cout<<"No verified structure in this layout\n";return 7;}
    // Check the chosen frame in isolation. Do not retain any process, title,
    // path, absolute geometry or object identifiers in the log.
    auto& ws=captured.windows;
    if(!visible)ws.erase(std::remove_if(ws.begin(),ws.end(),[&](auto& w){return w.host!=id&&w.hwnd!=id;}),ws.end());
    Graph g;g.build(captured);
    int count=0,moving=0,p=0,z=0,shelves=0,grips=0,handP=0,handZ=0;
    for(int j=0;j<int(g.surfaces.size());++j){
        const auto& s=g.surfaces[j];if(s.host!=id)continue;
        int floor=-1;
        for(int i=0;i<int(g.surfaces.size());++i)if(g.surfaces[i].display==s.display&&g.surfaces[i].kind==Kind::Floor)floor=i;
        if(floor<0)continue;
        ++count;
        if(horizontal(s.kind))++shelves;else ++grips;
        if(horizontal(s.kind)){
            const bool holdsP=settle(g,captured,j,false),holdsZ=settle(g,captured,j,true);
            handP+=holdsP;handZ+=holdsZ;
            const auto& r=root.rect;
            if(s.interior==Interior::Divider&&s.a.y>r.top+r.height()*.59&&s.a.y<r.top+r.height()*.946&&
               s.length()>.18*r.width()){
                const char* band=s.a.x>r.left+r.width()*.57?"right":"middle";
                std::cout<<"lower_divider="<<band<<" settle_P="<<holdsP<<" settle_Z="<<holdsZ
                         <<" trip_P="<<trip(g,captured,floor,j,false)<<" trip_Z="<<trip(g,captured,floor,j,true)<<"\n";
            }
        }
        const bool pr=horizontal(s.kind)&&trip(g,captured,floor,j,false);
        const bool oct=trip(g,captured,floor,j,true);
        p+=pr;z+=oct;moving+=pr||oct;
    }
    std::cout<<"confirmed_reads="<<detected<<" changes="<<changes<<" surfaces="<<count<<" shelf="<<shelves
             <<" grip="<<grips<<" motor_roundtrips Prune="<<p<<" zy="<<z<<" reached="<<moving<<" release_above Prune="<<handP<<" zy="<<handZ<<" revoked=1\n";
    return detected>=2&&moving?0:8;
}
