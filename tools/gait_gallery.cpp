// Run through tools/gait_gallery.py. Only model frames go to stdout.
// One calibrated pass per score keeps distance and timing identical.
#include "beat.h"
#include "gait_styles.h"
#include "renderer.h"
#include <cstdio>
#include <fcntl.h>
#include <io.h>

using namespace prune;
namespace {
constexpr float tau=6.28318531f;
constexpr int fps=30,frames=90,size=110;
constexpr float dt=1.f/fps,trip=3.32f;
float distance(float u){
    constexpr float ramp=.16f;
    const float v=std::min(u,1-u);
    const float part=(v<ramp?.5f*v*v/ramp:v-.5f*ramp)/(1-ramp);
    return trip*(u<.5f?part:1-part);
}

struct Run {
    Character actor;
    GroundRoll roll;
    Pose previous{};
    float gait=0;
    void draw(Renderer& gpu,bool little,int id,int n){
        const int d=id%2?-1:1;
        const float u=float(n)/(frames-1),x=distance(u);
        const float dx=n?x-distance(float(n-1)/(frames-1)):0;
        actor.little=little;
        actor.orbit.tick(dt,false,true);
        actor.gait=std::clamp(d*dx/(dt*1.18f),-1.f,1.f);
        actor.stride=std::fmod(tau*x/.88f,tau);
        roll.tick(dt,d*dx*size,size,.5f-gpu.floorGap(previous),true,false);
        const auto walk=GaitStyles::preview(little,id,u,d,std::min(u,1-u)/.15f);
        Pose p=actor.pose();
        OrbPoint orb=actor.orbit.point();
        walk.apply(p,actor.stride,1,roll.value());
        walk.hand(orb);
        gait=walk.drive(actor.gait,actor.stride);
        if(!little){
            p.roll+=roll.value();
            p.lift=-gpu.floorGap(p);
        }
        previous=p;
        const auto& f=little?gpu.octopus(p,size,n*dt,.35f,gait,actor.stride):gpu.render(p,size,true,orb);
        int bottom=0;
        for(int y=0;y<f.height;y++){
            if(f.alpha(0,y)||f.alpha(f.width-1,y))throw "horizontal clipping";
            for(int x=0;x<f.width;x++)if(f.alpha(x,y)>48)bottom=y;
        }
        const int error=bottom+1-f.cy-size/2;
        if(std::abs(error)>3)throw "lost contact";
        const int meta[]={f.width,f.height,f.cx,f.cy,int(std::round(size*(d>0?x:trip-x))),error};
        std::fwrite(meta,sizeof(meta),1,stdout);
        std::fwrite(f.pixels,sizeof(uint32_t),f.width*f.height,stdout);
    }
};
}
int main(){
    _setmode(_fileno(stdout),_O_BINARY);
    Renderer gpu;
    gpu.init();
    std::fprintf(stderr,"D3D11 | %s | %d samples | %d frames\n",gpu.software()?"WARP":"hardware",gpu.samples(),2*GaitStyles::count*frames);
    for(int i=0;i<GaitStyles::count;i++)
        std::printf("%s %s\n",GaitStyles::name(false,i),GaitStyles::name(true,i));
    for(int group=0;group<GaitStyles::count;group+=4){
        Run actors[4][2];
        for(int n=0;n<frames;n++)for(int row=0;row<4;row++)for(int i=0;i<2;i++){
            try{actors[row][i].draw(gpu,i,group+row,n);}
            catch(const char* error){
                std::fprintf(stderr,"score=%d little=%d frame=%d %s\n",group+row,i,n,error);
                return 2;
            }
        }
    }
}
