// Fixed clocks through the shipping approach, observer, pose and orbit.
// Optional D3D contact sheets use only in-process geometry.
#include "life.h"
#include "world_life.h"
#include "world_weather_motion.h"
#include "room_space.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <set>
#ifdef WEATHER_FRAMES
#include "renderer.h"
#include "room.h"
#include "nest_cube.h"
#include <windows.h>
#include <gdiplus.h>
#include <memory>
#endif
using namespace prune;
using namespace prune::world;
namespace {
constexpr int first=1;
struct Shot {
    int count=0;
#ifdef WEATHER_FRAMES
    Renderer gpu;
    Room room;
    sculpt::Mesh shell,props,front;
    unsigned revision=0;
    static constexpr int sw=185,sh=105;
    std::vector<uint32_t> sheet;
    Shot():sheet(sw*4*sh*10){gpu.init();}
    void add(WorldLife& logic,const State& s,unsigned id,unsigned group,int sample){
        if(!sample){shell.clear();room.shell(shell,s);cube::foundation(shell,s);++revision;}
        props.clear();front.clear();
        room.model(props,s,false);room.model(front,s,true);
        cube::rug(props,s);cube::entry(props,s,0);
        Pose pose[2];NestActor actor[2];
        for(int i:{0,1}){
            const auto& p=s.pet[i];const float h=i?45:54;
            auto& b=pose[i];b=p.pose;
            auto orb=Orbit::at(float(s.time*.97)+b.orbAngle);
            orb.x*=1+b.orbRadius;orb.y*=1+b.orbRadius;
            if(!i){logic.hand(s,orb);b.lift-=gpu.floorGap(b);}
            actor[i]={&b,orb,p.x,p.worldY-h*.5f,p.depth,h,float(s.time),logic.gait(i),logic.stride(i)};
        }
        auto& f=gpu.nest(shell,props,front,432,0,1,group!=1?actor:nullptr,group?actor+1:nullptr,revision,0);
        for(int y=0;y<sh;++y)
            std::copy_n(f.pixels+(y+317)*432+142,sw,sheet.begin()+((id-1)%10*sh+y)*sw*4+sw*sample);
        ++count;
    }
    void save(int batch){
        assert(count==40);
        const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        Gdiplus::Bitmap picture(sw*4,sh*10,sw*16,PixelFormat32bppPARGB,(BYTE*)sheet.data());
        wchar_t file[100];
        std::swprintf(file,100,L"build/weather5/round%d.png",batch);
        assert(picture.Save(file,&png,nullptr)==Gdiplus::Ok);
    }
#else
    void add(WorldLife&,const State&,unsigned,unsigned,int){}
#endif
};
struct Stats {
    float spin=0,hand=0,arm=0,radius=5,clearance=500;
    unsigned frames=0;
};
void visit(Stats& stat,unsigned id,Weather sky,unsigned group,unsigned index,bool front,int hz,int cycle,Shot* display){
    State s;
    layout(s,cycle%3);s.open=true;s.autonomous=false;
    s.phase=sky==Shooting||sky==Fireflies||sky==Moonlight?Midnight:sky==Leaves?Dusk:Day;
    s.hour=s.phase==Midnight?23:s.phase==Dusk?18:10;
    unsigned mask=group+1,lead=group==1;
    for(int k:{0,1})if(mask&(1u<<k)){
        auto& p=s.pet[k];p.site=Inside;p.x=k?272:165;p.y=327;p.depth=80;p.worldY=409;
    }
    WorldLife brain;
    life::Life minds(7105);
    unsigned start=unsigned(s.phase)*5+unsigned(front)*2+unsigned(sky)+
                   (group==2?unsigned(sky==Shooting||sky==Snow):group);
    unsigned total=pane::count(sky,group);
    s.time=((100*total+index-start)%total+.17+cycle*total*11)/7.;
    brain.tick(s,minds,.01f);
    brain.weather(s,sky);
    assert(brain.observeWeather(s,mask,front));
    int sample=0;
    float arms=0;
    auto action=RainWatch+sky-1;
    bool played=false,finished=false;
    OrbPoint old{};
    for(int step=0;step<hz*28;++step){
        const Person prev[]={s.pet[0],s.pet[1]};
        s.time+=1./hz;brain.tick(s,minds,1.f/hz);
        if(s.pet[lead].action!=action){
            if(played){finished=true;break;}
            continue;
        }
        played=true;++stat.frames;
        if(group==2)assert(s.pet[1].action==action);
        for(int i:{0,1})if(mask&(1u<<i)){
            const auto& a=s.pet[i];const auto& b=a.pose;
            assert(brain.weatherDetail(i)==id&&space::Floor(s,i).free({a.x,a.depth}));
            assert(std::isfinite(b.yaw+b.stretch+b.gazeX+b.gazeY+b.tapRight+b.tapLeft));
            assert(std::abs(b.tuck)<.11f&&std::abs(b.stretch)<.19f);
            if(prev[i].action==action){
                assert(a.x==prev[i].x&&a.depth==prev[i].depth);
                stat.spin=std::max(stat.spin,hz*std::abs(std::remainder(b.yaw-prev[i].pose.yaw,6.2831853f)));
                stat.arm=std::max({stat.arm,hz*std::abs(b.tapRight-prev[i].pose.tapRight),
                                           hz*std::abs(b.tapLeft-prev[i].pose.tapLeft)});
            }
            if(i)arms=std::max({arms,std::abs(b.tapLeft),std::abs(b.tapRight)});
            else{
                auto orb=Orbit::at(float(s.time*.97)+b.orbAngle);
                brain.hand(s,orb);
                if(prev[i].action==action)stat.hand=std::max(stat.hand,
                    hz*std::hypot(orb.x-old.x,orb.y-old.y,orb.z-old.z));
                old=orb;
                if(a.phase>.2f&&a.phase<.8f){
                    stat.radius=std::min(stat.radius,std::hypot(orb.x,orb.y,orb.z));
                    if(group==2)stat.clearance=std::min(stat.clearance,
                        std::hypot(a.x+27*orb.x-s.pet[1].x,a.depth+27*orb.z-s.pet[1].depth));
                }
            }
        }
        constexpr float times[]={.25f,.435f,.61f,.76f};
        if(display&&sample<4&&s.pet[lead].phase>=times[sample])display->add(brain,s,id,group,sample++);
    }
    assert(finished&&s.events.size()==1&&s.events[0].actors==int(mask));
    if(id)assert(s.events[0].detail==pane::detailName(id));
    if(group&&arms<.31f)std::fprintf(stderr,"weak %u %.3f\n",id,arms);
    assert(!group||arms>.31f);
}
}
int main(int argc,char** argv){
    int batch=argc>1?std::atoi(argv[1]):0;
    int total=0;
#ifdef WEATHER_FRAMES
    Gdiplus::GdiplusStartupInput init;
    ULONG_PTR token=0;assert(Gdiplus::GdiplusStartup(&token,&init,nullptr)==Gdiplus::Ok);
    assert(batch>0&&batch<=5);
    auto sheet=std::make_unique<Shot>();
#endif
    std::set<std::wstring> unique;
    for(int w=Rain;w<=Moonlight;++w)for(unsigned g:{0u,1u,2u}){
        Weather sky=Weather(w);
        auto n=pane::count(sky,g);
        std::uint32_t pair=0;std::uint16_t solo=0;
        for(int loop=0;loop<3;++loop){
            std::set<unsigned> seen;
            for(unsigned turn=0;turn<n;++turn){
                unsigned id=g==2?pane::choose(pair,sky,g,turn+loop):pane::choose(solo,sky,g,turn+loop);
                seen.insert(id);
            }
            assert(seen.size()==n&&seen.count(0));
        }
        for(unsigned index=0;index<n;++index){
            auto id=pane::detailId(sky,g,index);
            if(batch&&(!id||1+int((id-1)/10)!=batch))continue;
            if(id){assert(*pane::detailName(id));assert(unique.insert(pane::detailName(id)).second);}
            Stats st;
            for(bool front:{true,false})for(int hz:{30,60,144}){
                Shot* view=nullptr;
#ifdef WEATHER_FRAMES
                if(front&&hz==60)view=sheet.get();
#endif
                visit(st,id,sky,g,index,front,hz,hz==60?0:hz==30?1:2,view);
                ++total;
            }
            std::printf("%02u sky=%d group=%u frames=%u yaw=%.3f hand=%.3f arm=%.3f radius=%.3f gap=%.2f\n",
                     id,w,g,st.frames,st.spin,st.hand,st.arm,st.radius,st.clearance);
            std::fflush(stdout);
            assert(st.spin<7.f&&st.hand<13.f&&st.arm<7.f&&st.radius>1.12f&&st.clearance>32);
        }
    }
#ifdef WEATHER_FRAMES
    sheet->save(batch);sheet.reset();Gdiplus::GdiplusShutdown(token);
#endif
    std::printf("PASS %d visits, %zu additional variants\n",total,unique.size());
}
