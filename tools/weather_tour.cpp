// Render real, deterministic room sessions offscreen. No desktop capture.
// With --video stdout is binary BGRA 1440x720 at 30 fps. Pipe it to an
// encoder in binary mode. With no arguments write diagnostic PNGs locally.
#include "nest_cube.h"
#include "renderer.h"
#include "room.h"
#include "world_life.h"
#include "life.h"
#include <windows.h>
#include <gdiplus.h>
#include <fcntl.h>
#include <io.h>
#include <cstdio>
#include <cmath>
#include <stdexcept>
#include <string>

namespace {
using namespace prune;
using namespace prune::world;
constexpr int side=720,fps=30;
constexpr float radian=.01745329252f;
struct Session {
    State s;
    Room room;
    WorldLife logic;
    life::Life needs{19881};
    Renderer& renderer;
    sculpt::Mesh shell,live,front;
    unsigned revision;
    Session(Renderer& gpu,unsigned id,Weather weather,bool watchRound):renderer(gpu),revision(id){
        layout(s,0);
        s.open=true;
        s.autonomous=false;
        s.prefs.environment=2;
        s.phase=weather==Shooting||weather==Fireflies||weather==Moonlight?Midnight:
                weather==Leaves?Dusk:Day;
        s.hour=s.phase==Midnight?22:s.phase==Dusk?18:11;
        s.minute=36;
        for(int i:{0,1}){
            auto& p=s.pet[i];
            p.site=Inside;p.x=i?257:175;p.y=327;p.depth=63;p.worldY=409;
        }
        step();
        logic.weather(s,weather);
        if(!logic.observeWeather(s,3,watchRound))throw std::runtime_error("No seats for observation");
        room.shell(shell,s);
        cube::foundation(shell,s);
    }
    void step(){
        s.time+=1./60;
        logic.tick(s,needs,1.f/60);
    }
    const Frame& show(float yaw,float pitch){
        s.yaw=radian*yaw;s.pitch=radian*pitch;
        room.model(live,s,false);cube::rug(live,s);cube::entry(live,s,0);
        room.model(front,s,true);
        NestActor pets[2];
        Pose poses[2];
        for(int i:{0,1}){
            const auto& p=s.pet[i];
            auto& b=poses[i];b=p.pose;
            float h=i?45.f:54.f;
            OrbPoint hand=Orbit::at(float(std::fmod(s.time*.97,6.283185))+b.orbAngle);
            hand.x*=1+b.orbRadius;hand.y*=1+b.orbRadius;
            if(!i){logic.hand(s,hand);b.lift-=renderer.floorGap(b);}
            pets[i]={&b,hand,p.x,p.worldY-.5f*h,p.depth,h,float(s.time),logic.gait(i),logic.stride(i)};
        }
        return renderer.nest(shell,live,front,side,s.yaw,NestCamera(s).k,pets,pets+1,revision,s.pitch);
    }
};
void sample(const Frame& frame,const std::wstring& name){
    const CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    Gdiplus::Bitmap bitmap(frame.width,frame.height,frame.width*4,PixelFormat32bppPARGB,
                           reinterpret_cast<BYTE*>(frame.pixels));
    if(bitmap.Save((name+L".png").c_str(),&png,nullptr)!=Gdiplus::Ok)throw std::runtime_error("Cannot save frame");
}
void stream(const Frame& frame,int column){
    // The renderer returns premultiplied colour. Use a muted solid desktop
    // stand-in for alpha, retaining the actual partial opacity of the panes.
    static std::vector<std::uint32_t> out(2*side*side);
    for(int y=0;y<side;++y)for(int x=0;x<side;++x){
        auto px=frame.pixels[y*side+x];
        unsigned inv=255-(px>>24);
        out[(2*y+column)*side+x]=0xff000000u|((px&0xffffffu)+(inv*49/255*65536+inv*43/255*256+inv*64/255));
    }
    if(column&&std::fwrite(out.data(),4,out.size(),stdout)!=out.size())throw std::runtime_error("Video pipe closed");
}
void tour(bool video){
    Renderer gpu;gpu.init();
    std::fprintf(stderr,"D3D11 %s %dx MSAA\n",gpu.software()?"software":"hardware",gpu.samples());
    unsigned rev=0;
    for(auto w:{Rain,Wind,Leaves,Snow,Rainbow,Fireflies,Shooting,Moonlight}){
        bool round=w==Rain||w==Snow||w==Rainbow||w==Shooting;
        Session take(gpu,++rev,w,round);
        auto& s=take.s;
        int wanted=RainWatch+w-1;
        for(int i=0;i<720&&(s.pet[0].action!=wanted||s.pet[1].action!=wanted);++i)take.step();
        if(s.pet[0].action!=wanted||s.pet[1].action!=wanted)throw std::runtime_error("Weather intake timed out");
        std::fprintf(stderr,"weather=%d round=%d contact=%.3f\n",int(w),int(round),s.time);
        const int frames=8*fps;
        for(int j=0;j<frames;++j){
            take.step();take.step();
            // Two cameras share the precise same world state. No interpolation
            // or second simulation between the faces and their silhouettes.
            float u=j/float(frames-1);
            float v=sculpt::gate(u,.035f,.57f,.68f,1.05f);
            // Reveal the vessels and the far islands behind the mullions
            // without changing any world geometry between the two cameras.
            float yaw=(w==Rain||w==Leaves||w==Shooting||w==Wind?-30.f:27.f)*v;
            float pitch=(round?0.f:19.f)+(round?19.f:6.f)*v;
            float reverse=180+(round?6.f:5.f)*v;
            float elevation=round?33-3*v:35+3*v;
            if(video){
                stream(take.show(yaw,pitch),0);
                stream(take.show(reverse,elevation),1);
            }else if(j==36||j==85||j==126||j==163){
                auto tag=L"watch"+std::to_wstring(int(w))+L"_"+std::to_wstring(j);
                sample(take.show(yaw,pitch),tag+L"_A");
                sample(take.show(reverse,elevation),tag+L"_B");
                sample(take.show(-39,23),tag+L"_C");
                std::fprintf(stderr,"%d %.2f %.2f %.2f\n",j,s.time,s.pet[0].phase,s.pet[1].phase);
            }
        }
    }
}
}
int main(int argc,char** argv){
    bool video=argc==2&&std::string(argv[1])=="--video";
    if(video)_setmode(_fileno(stdout),_O_BINARY);
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return 2;
    int code=0;
    try{tour(video);}
    catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());code=1;}
    Gdiplus::GdiplusShutdown(token);
    return code;
}
