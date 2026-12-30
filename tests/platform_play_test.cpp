#include "platform_play.h"
#include "renderer.h"
#include "focus.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <cstring>
#include <set>
#include <windows.h>
#include <gdiplus.h>
#include <fcntl.h>
#include <io.h>

using namespace prune;
using namespace prune::platform;
namespace {
Stage setup(int group,int direction=1){
    Stage s{};
    s.enabled=true;
    for(int i:{0,1}){
        float x=group==Together?float(i*direction*134):0;
        s.seat[i]={x,0,64,-430,430,42,bool(participants(group)&(1<<i))};
    }
    if(group>=FocusP)s.bar[group>=WatchP]={-101,101,-75,.59f,1+(group-FocusP)/2};
    return s;
}
void stress(){
    assert(setCount()==100);
    std::set<std::string> seen;
    for(int h:{32,48,64,96,144,224})for(int g:{FocusP,BreakP,WatchP}){
        auto stage=setup(g);
        stage.seat[0].h=float(h);
        auto& rim=stage.bar[g>=WatchP];
        rim.bottom=-1.08f*h;
        for(int i=0;i<count(g);i++)for(int tick=1;tick<240;tick++){
            auto f=Play{g,i,1,int(g>=WatchP)}.sample(stage,tick/240.f);
            Pose p{};OrbPoint o{};
            f.apply(0,p,o);
            auto y=o.y+2*p.lift+1.25f*p.stretch,r=.21f*(1+p.orbPulse);
            assert(y+r<1.16f&&y-r> -1.f);
            assert(std::abs(o.x+.52f*p.sway+p.bend)+r<1.62f);
        }
    }
    for(int group=0;group<Groups;group++){
        for(int id=0;id<count(group);id++){
            const auto& score=platform::score(group,id);
            // Count distinct performances across clock modes as well.
            assert(seen.insert(std::string(score.plum)+"/"+score.bean+score.path).second);
        }
    }
    std::set<int> all[Groups];
    int cuts=0,starts=0;
    for(int mode=0;mode<Groups;mode++){
        auto s=setup(mode);
        Director d(562+mode);
        // Both orientations, isolated groups, crowded pairs and a disappearing
        // bar. Offsets include negative coordinates on a second monitor.
        for(int tick=0;tick<150000;tick++){
            bool was=d.active;
            float dt=tick%271<125?1.f/144:1.f/30;
            if(!d.active)dt=.2f; // advance the idle-only clock
            d.tick(dt,s);
            if(!was&&d.active){
                int g=d.play.group;
                ++starts;
                if(mode!=Together)assert(g==mode);
                bool firstBag=int(all[g].size())<count(g);
                if(firstBag)assert(all[g].insert(d.play.index).second);
                if(starts%7==0){
                    auto off=s;
                    if(mode>=FocusP)off.bar[mode>=WatchP].kind=0;
                    else off.seat[0].ready=off.seat[1].ready=false;
                    for(int k=0;k<14;k++)d.tick(1.f/60,off);
                    assert(!d.active&&!d.mask()&&!d.frame.weight);cuts++;
                }
            }
            if(d.active){
                auto shifted=s;
                for(auto& p:shifted.seat){p.floor-=640;p.x-=1440;p.left-=1440;p.right-=1440;}
                for(auto& b:shifted.bar){b.bottom-=640;b.left-=1440;b.right-=1440;}
                auto v=d.play.sample(shifted,d.frame.t);
                assert(std::abs(v.x+1440-d.frame.x)<.002f&&std::abs(v.y+640-d.frame.y)<.002f);
            }
        }
    }
    for(int g=0;g<Groups;g++)assert(int(all[g].size())==count(g));
    std::printf("PASS 1350000 scheduling ticks %d starts %d interruptions, all bags covered, translated stages stable\n",starts,cuts);
}
void exercise(){
    long long samples=0;
    float worstPose=0,worstHand=0,worstProp=0;
    size_t peak=0;
    sculpt::Mesh mesh;
    std::set<std::string> names;
    for(int g=0;g<Groups;g++){
        std::set<std::string> programs,paths;
        for(int i=0;i<count(g);i++){
            auto& s=score(g,i);
            assert(names.insert(s.title).second);
            auto code=std::string(s.plum)+s.bean;
            assert(code.size()==size_t(g==Together?8:4)&&code.find_first_not_of("abcdefghijklmnopqrstuvwxyz")==std::string::npos);
            assert(programs.insert(code).second);
            assert(s.path>='A'&&s.path<='Z');
            for(int dir:{-1,1}){
                auto stage=setup(g,dir);
                Play play{g,i,dir,g<FocusP?-1:int(g>=WatchP)};
                std::string track;
                platform::Frame old;
                Pose before[2]{};
                OrbPoint prev{};
                for(int j=0;j<=480;j++){
                    ++samples;
                    auto f=play.sample(stage,j/480.f);
                    if(!j||j==480)assert(f.weight==0);
                    assert(std::isfinite(f.x+f.y+f.strength));
                    if(j)worstProp=std::max(worstProp,std::hypot(f.x-old.x,f.y-old.y));
                    if(j%48==24){
                        f.model(mesh);assert(!mesh.indices.empty());peak=std::max(peak,mesh.vertices.size());
                        for(auto& v:mesh.vertices){
                            assert(std::isfinite(v.p.x+v.p.y+v.n.z));
                            if(g<FocusP)assert(f.y+v.p.y*f.unit<.1f);
                            assert(std::max(std::abs(v.p.x),std::abs(v.p.y))<80);
                        }
                    }
                    OrbPoint ball{};
                    for(int k:{0,1})if(participants(g)&(1<<k)){
                        Pose p{};f.apply(k,p,ball);
                        for(auto field:{&Pose::roll,&Pose::pitch,&Pose::yaw,&Pose::eyeOpen,&Pose::tuck,&Pose::lift,&Pose::stretch,&Pose::rub,&Pose::tapLeft,&Pose::tapRight}){
                            assert(std::isfinite(p.*field));
                            if(j)worstPose=std::max(worstPose,std::abs(p.*field-before[k].*field));
                            if(j%15==0)track.push_back(char(std::lround(35*(p.*field))));
                        }
                        before[k]=p;
                    }
                    if(j)worstHand=std::max(worstHand,std::hypot(ball.x-prev.x,ball.y-prev.y));
                    old=f;prev=ball;
                }
                if(dir==1)assert(paths.insert(track).second);
            }
        }
    }
    std::printf("sets %d, scores %zu, samples %lld, max step body %.3f hand %.3f prop %.3f px, max vertices %zu\n",
        setCount(),names.size(),samples,worstPose,worstHand,worstProp,peak);
    assert(worstPose<.26f&&worstHand<.24f&&worstProp<5);
    for(int g=0;g<Groups;g++){
        auto s=setup(g);
        Director d(128+g);
        for(int j=0;j<600&&!d.active;j++)d.tick(.01f,s);
        assert(d.active);
        if(g!=Together)assert(d.play.group==g);
        s.seat[0].ready=s.seat[1].ready=false;
        for(int j=0;j<24;j++)d.tick(.01f,s);
        assert(!d.mask());
    }
}
struct Canvas {
    Renderer p,z,r;
    sculpt::Mesh mesh;
    int w,h;
    std::vector<uint32_t> buf;
    Canvas(int w,int h):w(w),h(h),buf(w*h){p.init();z.share(p);r.share(p);}
    void cell(int x,int y,int width,int height,int g,int n,float t,int size){
        auto s=setup(g);
        int bar=g<FocusP?-1:int(g>=WatchP);
        int floor=y+height-8;
        for(int row=y;row<y+height;row++)std::fill_n(&buf[row*w+x],width,row==floor?0xffb7859e:row>floor?0xffe0d8e2:0xfff6f1ed);
        auto blit=[&](int xx,int yy,int W,int H,const uint32_t* pixels){
            for(int j=std::max(0,y-yy);j<std::min(H,height+y-yy);j++)
                for(int i=std::max(0,x-xx);i<std::min(W,width+x-xx);i++){
                    uint32_t v=pixels[j*W+i],a=255-(v>>24);
                    uint32_t& d=buf[(yy+j)*w+xx+i];
                    if(a<255)d=0xff000000|((v&0xffffff)+((((d&0xff00ff)*a)>>8)&0xff00ff)+((((d&0xff00)*a)>>8)&0xff00));
                }
        };
        int cx=x+width/2-(g==Together?size*134/128:0);
        auto f=Play{g,n,1,bar}.sample(s,t);
        if(bar>=0){
            Dial d;d.text=L"12:45";d.state=1;d.fraction=.59f;d.stopwatch=bar;d.rest=g==BreakP||g==BreakZ;
            d.touch=f.contact+105;d.force=f.strength;
            int dw=268*size/64,dh=40*size/64;
            auto pixels=drawFocus(dw,dh,d,2,1);
            blit(cx-dw*105/268,floor-75*size/64-33*size/64,dw,dh,pixels.data());
        }
        Pose poses[2]{};OrbPoint ball{};
        Blocker blockers[2]{};
        for(int i=0;i<2;i++)if(participants(g)&(1<<i)){
            f.apply(i,poses[i],ball);
            if(!i){
                float k=std::clamp(1-poses[i].lift/.18f,0.f,1.f);
                poses[i].lift-=p.floorGap(poses[i])*k*k*(3-2*k);
                f.fitOrb(poses[i],ball);
            }
            auto& im=i?z.octopus(poses[i],size,t*4,0):p.render(poses[i],size,true,ball);
            int ax=cx+int(s.seat[i].x*size/64),ay=floor-size/2;
            blit(ax-im.cx,ay-im.cy,im.width,im.height,im.pixels);
            blockers[i]={i?&z:&p,&poses[i],float(ax),float(ay),float(size),bool(i),!i,ball};
        }
        f.model(mesh);
        if(mesh.indices.empty())return;
        int side=2*size,xx=int(std::lround(cx+f.x*size/64))-size,yy=int(std::lround(floor+f.y*size/64))-size;
        for(auto& v:mesh.vertices){v.p.x+=100;v.p.y+=100;}
        for(auto& b:blockers){b.cx-=xx;b.cy-=yy;}
        auto& im=r.sculpted(mesh,side,side,200,200,1,blockers[0].renderer?&blockers[0]:nullptr,blockers[1].renderer?&blockers[1]:nullptr,bar<0?(floor-yy)*100.f/size:-1.f);
        blit(xx,yy,im.width,im.height,im.pixels);
    }
    void save(const wchar_t* file){
        Gdiplus::Bitmap bmp(w,h,w*4,PixelFormat32bppARGB,(BYTE*)buf.data());
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        assert(bmp.Save(file,&png,nullptr)==Gdiplus::Ok);
    }
};
}
int main(int argc,char**argv){
    if(argc==1){exercise();stress();return 0;}
    Gdiplus::GdiplusStartupInput init;ULONG_PTR token=0;
    assert(Gdiplus::GdiplusStartup(&token,&init,nullptr)==Gdiplus::Ok);
    int round=std::atoi(argv[1])-1;
    if(round>=0){
        Canvas c(900,920);
        for(int i=0;i<10;i++)for(int k=0;k<(i<9?6:4);k++){
            int g=k<3?k:k==3?2:FocusP+2*(i/3)+k-4;
            int n=k<2?round*10+i:k<4?round*20+i*2+k-2:round*3+i%3;
            c.cell((k%6)*150,i*92,150,92,g,n,.28f+.065f*k,42);
        }
        c.save((L"verification/platform212/r"+std::to_wstring(round+1)+L".png").c_str());
        Canvas review(760,306);
        for(int i=0;i<10;i++){
            int k=(i+round)%4,g=k<3?k:2,n=k<2?round*10+i:round*20+i*2+k-2;
            review.cell(i%5*152,i/5*102,152,102,g,n,.30f+.081f*(i%5),46);
        }
        for(int i=0;i<5;i++){
            int g=FocusP+i;
            review.cell(i*152,204,152,102,g,round*3+(round+i)%3,.51f,47);
        }
        review.save(L"verification/platform212/review.png");
    }else{
        _setmode(_fileno(stdout),_O_BINARY);
        Canvas c(960,540);
        for(int j=0;j<setCount()/10;j++)for(int i=0;i<192;i++){
            for(int k=0;k<6;k++){
                int g=k<3?k:k==3?2:FocusP+2*(j%3)+k-4;
                int n=k<2?10*j+(j+3*k)%10:k<4?20*j+2*((j+2*k)%10)+k-2:3*j+(k+j)%3;
                c.cell(k%3*320,k/3*270,320,270,g,n,i/191.f,k<4?88:94);
            }
            std::fwrite(c.buf.data(),4,c.buf.size(),stdout);
        }
    }
    Gdiplus::GdiplusShutdown(token);
}