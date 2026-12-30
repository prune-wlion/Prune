// Offscreen production renderer: left/right dock, scripted synthetic placement.
// No HWND created, no external windows or input. stdout is 864x360 BGRA.
#include "little_world.h"
#include <cstdio>
#include <io.h>
#include <fcntl.h>
#include <cassert>
#include <cmath>
#include <cstring>
#include <array>
using namespace prune;
using namespace prune::world;
constexpr int fps=60,side=432,width=side*2,bottom=570,top=210;
constexpr float dt=1.f/fps;
std::array<unsigned,width*(bottom-top)> buffer;
void paste(const Frame& f,int left,int cx,int cy,int cut=0){
    for(int y=std::max(0,top-cy);y<f.height&&y<bottom-cy;++y)
    for(int x=std::max(0,(left?cut:0)-cx);x<f.width&&x<(left?side:side-cut)-cx;++x){
        auto argb=f.pixels[y*f.width+x];
        if(!argb)continue;
        auto& c=buffer[(cy+y-top)*width+x+cx+(left?0:side)];
        auto blend=[&](int n){return (((argb>>n)&255)+(((c>>n)&255)*(255-(argb>>24))+127)/255)<<n;};
        c=0xff000000u|blend(0)|blend(8)|blend(16);
    }
}
struct Studio {
    Renderer& gpu;
    Renderer hand;
    Engine e;
    Placement p;
    terrain::Ride r;
    const bool left;
    const int i,h;
    const Monitor m{0,0,side,bottom,96};
    bool peek;
    int motif;
    bool done=false;
    float peak=0;int frames=0;
    Studio(Renderer& primary,bool l,int actor,int mode):gpu(primary),r(actor==1),left(l),i(actor),h(actor?78:96),peek(mode>=2),motif(mode-2){
        auto& s=e.s;auto& n=e.n;
        e.main=&gpu;e.test=true;
        e.porchStage.share(gpu);e.plantStage.share(gpu);hand.share(gpu);
        layout(s,0);n.state=&s;s.prefs.docking=s.prefs.lastDock=l?-1:1;
        n.residentDip[0]=96;n.residentDip[1]=78;
        n.screen=m;n.right=side;n.rect={0,0,side,side,1};n.visibleWidth=side;
        assert(n.surface.reserve(side,side));
        p.screens({m});p.gravity(true);p.crawler(i==1);
        p.restore(Transit::target(i,m,n,h),m.bottom-1,h,true);
        if(peek){
            s.pet[0].site=s.pet[1].site=Inside;
            assert(e.startGreet(motif,true));
        }else{
            e.pinkDoor=i;
            auto& a=s.pet[i];
            a.site=mode?Leaving:Approach;
            a.x=doorFor(s).x;a.y=door.y;a.depth=36;a.worldY=412;
            if(mode)e.transit.route[i].stage=Journey::WalkFloor;
        }
    }
    void step(){
        auto& s=e.s;auto& n=e.n;auto& j=e.transit.route[i];auto& a=s.pet[i];s.time+=dt;
        if(peek){
            e.greet(dt);done=e.greeting.id<0;
        }else{
            const float angle=j.swing;
            e.transit.advance(i,s,n,dt,p,h,m,r,{},{},{});
            e.openDoor=j.swing;done=a.site==Inside||a.site==Desktop;
            peak=std::max(peak,std::abs(j.swing-angle));
        }
        ++frames;
    }
    void paint(){
        auto& s=e.s;auto& n=e.n;auto& j=e.transit.route[i];auto& a=s.pet[i];
        std::memset(n.surface.pixels,0,side*side*4);
        Gdiplus::Bitmap bmp(side,side,4*side,PixelFormat32bppPARGB,n.surface.pixels);
        Gdiplus::Graphics screen(&bmp);e.drawHome(screen);
        Frame pic{side,side,0,0,{},reinterpret_cast<unsigned*>(n.surface.pixels)};
        paste(pic,left,0,0);
        if(peek||(!Transit::crossing(a)&&a.site!=Desktop))return;
        Pose pose{};OrbPoint point=Orbit::at(float(s.time));
        e.transit.pose(i,s,pose,point);
        const auto& f=i&&j.atEdge()&&j.mount!=0?gpu.attached(pose,p.height(),float(s.time),.1f,j.mount):i?gpu.octopus(pose,p.height(),float(s.time),.1f):gpu.render(pose,p.height(),!j.handOut,point);
        int recess=0;
        paste(f,left,p.x()-f.cx,p.y()-f.cy,recess);
        if(!i&&j.handOut){
            const int x=std::lround(j.hand.x),y=std::lround(j.hand.y);
            Blocker fruit{&gpu,&pose,float(p.x()-x),float(p.y()-y),float(p.height()),false,false,point};
            const bool jumping=j.stage==Journey::Leap||j.stage==Journey::HopOut;
            const auto& ball=hand.ball(p.height(),jumping?&fruit:nullptr);
            paste(ball,left,x-ball.cx,y-ball.cy);
        }
    }
};
int main(int argc,char** argv){
    _setmode(_fileno(stdout),_O_BINARY);
    Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;
    assert(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok);
    Renderer gpu;gpu.init(false);
    int preview=argc>1?std::atoi(argv[1]):0;
    int n=0;
    for(auto entry: {std::pair<int,int>{0,0},{0,1},{1,0},{1,1},{0,2},{1,7},{1,13}}){
        auto [actor,mode]=entry;
        Studio a(gpu,true,actor,mode),b(gpu,false,actor,mode);
        for(int k=0;k<9*fps;++k){
            a.step();b.step();assert(a.done==b.done);
            if(!preview||k%preview==0||a.done){
                buffer.fill(0xff25202e);
                a.paint();b.paint();
                if(std::fwrite(buffer.data(),4,buffer.size(),stdout)!=buffer.size())return 3;
                ++n;
            }
            if(a.done)break;
        }
        assert(a.done&&a.frames>30);
        std::fprintf(stderr,"actor=%d mode=%d frames=%d turn=%.4f total=%d\n",actor,mode,a.frames,a.peak,n);
    }
    Gdiplus::GdiplusShutdown(token);
}
