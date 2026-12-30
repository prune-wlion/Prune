// Runs only the real room planner, body solvers and orbit, without user windows.
#include "life.h"
#include "world_life.h"
#include "world_weather.h"
#include "room_space.h"
#include <cassert>
#include <cmath>
#include <iostream>
#ifdef WEATHER_FRAMES
#include "renderer.h"
#include "room.h"
#include "nest_cube.h"
#include <windows.h>
#include <gdiplus.h>
#include <filesystem>
#endif
using namespace prune;
using namespace prune::world;
namespace {
struct Trial {
    WorldLife brain;
    State s;
    life::Life minds;
    Trial(int layoutId,int actors,unsigned seed=4343):minds(seed){
        layout(s,layoutId);s.open=true;s.autonomous=false;
        for(int i:{0,1})if(actors&(1<<i)){
            auto& p=s.pet[i];p.site=Inside;p.x=i?272:165;p.y=327;p.depth=80;p.worldY=409;
        }
        step(.01f);
    }
    void step(float dt){
        s.time+=dt;brain.tick(s,minds,dt);
        auto cue=weatherCue(s);
        assert(std::isfinite(cue.u+cue.v+cue.strength)&&std::abs(cue.u)<=.801f&&
               std::abs(cue.v)<=.801f&&cue.strength>=0&&cue.strength<=1);
    }
};
struct Stats {
    float motion=0,spin=0,orb=0,gap=1000;
    int completed=0;
} stats;
void observe(int layoutId,int fps,Weather w,int actors,bool front){
    Trial t(layoutId,actors);
    auto& s=t.s;auto& logic=t.brain;
    logic.weather(s,w);
    assert(logic.observeWeather(s,actors,front));
    assert(!logic.observeWeather(s,actors,!front));
    const int action=RainWatch+int(w)-1;
    int seen=0;
    float progress=0,arms=0,turn=0,ball=0;
    OrbPoint prevBall{};
    for(int f=1;f<35*fps;++f){
        Person old[2]={s.pet[0],s.pet[1]};
        t.step(1.f/fps);
        if(actors==3){
            auto& p=s.pet[0];auto& q=s.pet[1];
            float distance=std::hypot(q.x-p.x,q.depth-p.depth);
            stats.gap=std::min(stats.gap,distance);
            assert(distance>50);
            assert((p.action==action)==(q.action==action));
        }
        for(int i:{0,1})if(actors&(1<<i)){
            const auto& p=s.pet[i];
            const auto& b=p.pose;
            auto d=std::hypot(p.x-old[i].x,p.depth-old[i].depth);
            assert(std::isfinite(d+b.yaw+b.pitch+b.stretch+b.gazeX+b.gazeY));
            assert(b.tuck<.11f);
            if(p.action==Travel||old[i].action==Travel)stats.motion=std::max(stats.motion,d*fps);
            if(p.action!=action)continue;
            seen|=1<<i;
            progress=std::max(progress,p.phase);
            turn=std::max(turn,std::abs(b.yaw));
            assert(std::abs(p.depth-(front?63.f:-71.f))<.5f);
            assert(space::Floor(s,i).free({p.x,p.depth}));
            if(old[i].action==action){
                assert(d<.1f);
                float yaw=std::remainder(b.yaw-old[i].pose.yaw,6.2831853f);
                stats.spin=std::max(stats.spin,std::abs(yaw)*fps);
            }
            if(i)arms=std::max({arms,std::abs(b.tapLeft),std::abs(b.tapRight)});
            else {
                auto raw=Orbit::at(float(s.time*.97)+b.orbAngle);auto orb=raw;
                logic.hand(s,orb);
                assert(std::isfinite(orb.x+orb.y+orb.z));
                ball=std::max(ball,std::hypot(orb.x-raw.x,orb.z-raw.z));
                if(old[i].action==action)
                    stats.orb=std::max(stats.orb,fps*std::hypot(orb.x-prevBall.x,orb.y-prevBall.y,orb.z-prevBall.z));
                prevBall=orb;
            }
        }
        if(!s.events.empty())break;
    }
    if(s.events.empty()||seen!=actors){
        std::cerr<<"incomplete: layout="<<layoutId<<" hz="<<fps<<" sky="<<w<<" actors="<<actors<<" front="<<front;
        for(auto& p:s.pet)std::cerr<<"  ["<<p.action<<" x="<<p.x<<" z="<<p.depth<<"]";
        std::cerr<<std::endl;
    }
    assert(seen==actors&&progress>.98f&&s.events.size()==1);
    assert(s.events[0].kind==Environment&&s.events[0].actors==actors);
    if(actors&1)assert(ball>.77f);
    if(actors&2)assert(arms>.31f);
    if(!front)assert(turn>2.35f);
    ++stats.completed;
}
void protect(){
    Trial t(0,3);
    t.brain.weather(t.s,Snow);
    t.brain.use(t.s,1,Bed);
    for(int i=0;i<1200&&t.s.pet[1].action!=world::Sleep;++i)t.step(1.f/60);
    assert(t.s.pet[1].action==world::Sleep);
    assert(!t.brain.observeWeather(t.s,3,false));
    auto& z=t.s.pet[1];auto old=z;
    t.brain.weather(t.s,Shooting);
    for(int i=0;i<180;++i)t.step(1.f/60);
    assert(z.action==world::Sleep&&z.x==old.x&&z.depth==old.depth&&z.pose.eyeOpen<.25f);
    Trial u(0,3);
    u.brain.weather(u.s,Fireflies);
    assert(u.brain.observeWeather(u.s,3,true));
    for(int i=0;i<900&&u.s.pet[0].action!=NightWatch;++i)u.step(1.f/60);
    assert(u.s.pet[0].action==NightWatch);
    u.s.prefs.environment=0;
    for(int i=0;i<120;++i)u.step(1.f/60);
    assert(u.s.events.empty()&&u.s.weather==Clear&&u.s.pet[1].action!=NightWatch);
}
void spontaneous(){
    unsigned visible[3]={};
    for(int actors:{1,2,3})for(int w=Rain;w<=Moonlight;++w){
        for(unsigned seed=1;seed<=12;++seed){
            Trial t(int(seed%3),actors,101*seed+877);
            t.s.autonomous=true;
            t.brain.weather(t.s,Weather(w));
            bool observed=false;
            for(int i=0;i<360;++i){
                t.step(.05f);
                const auto action=RainWatch+w-1;
                observed|=((actors&1)==0||t.s.pet[0].action==action)&&
                    ((actors&2)==0||t.s.pet[1].action==action);
                if(!t.s.events.empty())break;
            }
            for(auto& e:t.s.events)if(observed&&e.kind==Environment&&e.actors==actors){
                visible[actors-1]|=1u<<w;
                break;
            }
        }
    }
    for(auto n:visible)assert(n==510);
}
#ifdef WEATHER_FRAMES
// Optional capture uses the normal simulator, body meshes and D3D scene.
// 0 fps means one still at the requested normalized phase. Positive fps
// writes the contiguous episode from initial approach until completion.
void capture(int weather,int actors,bool front,int fps,float yaw,float pitch,float phase){
    namespace gd=Gdiplus;
    ULONG_PTR gdip=0;gd::GdiplusStartupInput settings;
    assert(gd::GdiplusStartup(&gdip,&settings,nullptr)==gd::Ok);
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    std::filesystem::create_directories("build/weatherlife4/frames");
    Renderer renderer;renderer.init();
    unsigned revision=0;
    for(int w=Rain;w<=Moonlight;++w)for(int mask:{1,2,3}){
        if((weather&&weather!=w)||(actors&&actors!=mask))continue;
        Trial t(0,mask);
        auto& s=t.s;
        s.yaw=yaw*radian;s.pitch=pitch*radian;
        s.phase=w==Shooting||w==Fireflies||w==Moonlight?Midnight:w==Leaves?Dusk:Day;
        s.hour=s.phase==Midnight?23:s.phase==Dusk?18:10;
        t.brain.weather(s,Weather(w));
        assert(t.brain.observeWeather(s,mask,front));
        Room room;sculpt::Mesh shell,props,overlay;
        room.shell(shell,s);cube::foundation(shell,s);++revision;
        int index=0,lead=mask==2?1:0;
        const int rate=fps?fps:60;
        while(s.events.empty()&&s.time<30){
            t.step(1.f/rate);
            if(!fps&&(s.pet[lead].action!=RainWatch+w-1||s.pet[lead].phase<phase))continue;
            props.clear();overlay.clear();
            room.model(props,s,false);room.model(overlay,s,true);
            cube::rug(props,s);cube::entry(props,s,0);
            Pose pose[2];NestActor actor[2];
            for(int i:{0,1}){
                const auto& a=s.pet[i];const float h=i?45:54;
                auto& b=pose[i];b=a.pose;
                auto orb=Orbit::at(float(s.time*.97)+b.orbAngle);
                orb.x*=1+b.orbRadius;orb.y*=1+b.orbRadius;
                if(!i){t.brain.hand(s,orb);b.lift-=renderer.floorGap(b);}
                actor[i]={&b,orb,a.x,a.worldY-h*.5f,a.depth,h,float(s.time),t.brain.gait(i),t.brain.stride(i)};
            }
            auto& f=renderer.nest(shell,props,overlay,648,s.yaw,NestCamera(s).k,
                mask&1?actor:nullptr,mask&2?actor+1:nullptr,revision,s.pitch);
            gd::Bitmap shot(f.width,f.height,f.width*4,PixelFormat32bppPARGB,(BYTE*)f.pixels);
            wchar_t file[140];
            swprintf(file,140,L"build/weatherlife4/frames/w%d-%d-%d-%05d.png",w,mask,int(front),index++);
            assert(shot.Save(file,&png,nullptr)==gd::Ok);
            if(!fps)break;
        }
        assert(index>0);
    }
    gd::GdiplusShutdown(gdip);
}
#endif
}
#ifdef WEATHER_FRAMES
int main(int argc,char** argv){
    if(argc==8){
        capture(std::atoi(argv[1]),std::atoi(argv[2]),std::atoi(argv[3])!=0,std::atoi(argv[4]),
                std::atof(argv[5]),std::atof(argv[6]),std::atof(argv[7]));
        return 0;
    }
#else
int main(){
#endif
    for(int fps:{30,60,144})for(int layoutId:{0,1,2})for(bool front:{false,true})
        for(int actors:{1,2,3})for(int w=Rain;w<=Moonlight;++w)
            observe(layoutId,fps,Weather(w),actors,front);
    protect();
    spontaneous();
    std::cout<<"Peak floor speed "<<stats.motion<<" yaw/s "<<stats.spin
             <<" orb/s "<<stats.orb<<" closest "<<stats.gap<<std::endl;
    assert(stats.spin<7&&stats.orb<13&&stats.motion<185);
    std::cout<<"PASS "<<stats.completed<<" weather visits, all 24 autonomous responses, sleep, cancellation"<<std::endl;
}
