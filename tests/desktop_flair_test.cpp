// Offline replay. No UI, live input, installed user profile or desktop scan.
#include "life_lab.h"
#include "renderer.h"
#include <cassert>
#include <cmath>
#include <array>
#include <iostream>
#include <fstream>
#include <set>
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <cstdio>

using namespace prune;
namespace {
float distance(OrbPoint a,OrbPoint b){
    return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
}
float change(const Pose& a,const Pose& b){
    float d=0;
    for(auto f:{&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::stretch,&Pose::sway,
                &Pose::eyeOpen,&Pose::eyeWide,&Pose::curl,&Pose::gazeX,&Pose::gazeY,
                &Pose::dent,&Pose::bend,&Pose::rub,&Pose::lag,&Pose::tuck,&Pose::mouth,
                &Pose::tapLeft,&Pose::tapRight,&Pose::orbPulse,&Pose::orbAngle}){
        assert(std::isfinite(a.*f+b.*f));
        d=std::max(d,std::abs(a.*f-b.*f));
    }
    return d;
}
bool casts(int id,bool zy){return flair::castOf(id)==2||flair::castOf(id)==int(zy);}
struct Key {Pose pose;OrbPoint ball;};
Key frame(int id,bool zy,float u,int direction,float phase,float seconds){
    flair::Moment sample{id,direction,u*seconds,seconds,phase};
    Key k{{},Orbit::at(phase+.72f*sample.age)};
    sample.apply(zy,k.pose,k.ball);
    return k;
}
void sweep(){
    std::set<std::string> names;
    std::array<std::array<Key,18>,flair::count> fingerprint{};
    float maxBall=0,maxBody=0,minHeight=0,minDrawn=1;
    int samples=0,worstBall=0,worstPose=0;
    for(int n=0;n<flair::count;++n){
        assert(names.emplace(flair::catalogue[n].name).second);
        for(int actor:{0,1})if(casts(n,actor)){
            float activity=0;
            for(int dir:{-1,1})for(float span:{1.66f,flair::catalogue[n].seconds})
            for(int j=0;j<(actor?1:16);++j){
                const float phase=j*.39269908f;
                Key prev=frame(n,actor,0,dir,phase,span);
                const int steps=int(std::ceil(span*120));
                for(int i=0;i<=steps;++i){
                    float t=float(i)/steps;
                    auto k=frame(n,actor,t,dir,phase,span);
                    const auto& p=k.pose;
                    assert(p.lift==0&&p.contactLeft==0&&p.contactRight==0&&p.wallTurn==0);
                    assert(p.eyeOpen>=.159f&&p.eyeOpen<=1.291f&&std::abs(p.gazeX)<=1&&std::abs(p.gazeY)<=1);
                    assert(std::abs(p.bend)<=.058f&&p.stretch>=-.14f&&p.stretch<=.112f);
                    assert(std::abs(p.tapLeft)<=1&&std::abs(p.tapRight)<=1&&std::abs(p.rub)<=1);
                    assert(p.tuck>=0&&p.tuck<=.12f&&p.dab>=0&&p.dab<=.42f);
                    auto d=change(p,prev.pose);
                    if(d>maxBody){maxBody=d;worstPose=n;}
                    activity=std::max(activity,change(p,Pose{}));
                    auto free=Orbit::at(phase+.72f*(t*span));
                    if(!i||i==steps)assert(change(p,Pose{})==0&&distance(k.ball,free)==0);
                    if(actor)assert(distance(k.ball,free)==0);
                    else{
                        const float rise=k.ball.y-orbRadius*(1+p.orbPulse);
                        minHeight=std::min(minHeight,rise);
                        assert(std::isfinite(rise)&&rise>=-1);
                        if(n>=flair::legacy){
                            const float actual=rise+1.25f*p.stretch;
                            minDrawn=std::min(minDrawn,actual);
                            assert(actual>=-1);
                        }
                        assert(std::hypot(k.ball.x,k.ball.y,k.ball.z)>1.075f);
                        float speed=distance(k.ball,prev.ball);
                        if(speed>maxBall){maxBall=speed;worstBall=n;}
                    }
                    ++samples;prev=k;
                }
            }
            assert(activity>.37f);
            for(int i=0;i<9;++i){
                float t=.10f*(i+1);
                fingerprint[n][actor*9+i]=frame(n,actor,t,actor?-1:1,1,2.1f);
                auto r=frame(n,actor,t,1,.22f,2.1f);
                auto l=frame(n,actor,t,-1,.22f,2.1f);
                assert(std::abs(l.pose.roll+r.pose.roll)<1e-5f);
                if(n!=200)assert(l.pose.tapRight==r.pose.tapLeft);
                // A fixed physical orbit is tilted. Reversing the body
                // alone does not reverse the vertical position of its hand.
                const flair::Moment m{n,1,t*2.1f,2.1f,.22f};
                if(n!=200&&!m.keys(actor,m.age).lap)
                    assert(l.pose.gazeX==-r.pose.gazeX&&l.pose.gazeY==r.pose.gazeY);
            }
        }
    }
    std::cout<<"samples "<<samples<<" poses "<<maxBody<<" ("<<worstPose<<") orb "<<maxBall
             <<" ("<<worstBall<<") min base "<<minHeight<<", new palm bottom with strain "<<minDrawn
             <<" at 120Hz"<<std::endl;
    assert(maxBody<.23f&&maxBall<.25f);
    for(int n=0;n<flair::count;++n)for(int m=n+1;m<flair::count;++m){
        if(flair::castOf(n)!=flair::castOf(m))continue;
        float deviation=0;
        for(int i=0;i<18;++i){
            const auto& a=fingerprint[n][i];
            const auto& b=fingerprint[m][i];
            deviation+=change(a.pose,b.pose)+distance(a.ball,b.ball);
        }
        assert(deviation>1.6f);
    }
}
void replay(){
    for(int cast:{0,1,2}){
        flair::Book book;
        int previous=-1;
        for(int pass=0;pass<3;++pass){
            std::set<int> drawn;
            for(int k=0;k<flair::perCast;++k){
                int id=book.choose(cast,k%4);
                assert(flair::castOf(id)==cast&&drawn.insert(id).second&&id!=previous);
                previous=id;
            }
        }
    }
    life::Lab world(88051);
    auto& brain=world.brain;
    std::array<int,flair::count> count{};
    int finishes=0,starts=0;
    for(int step=0;step<30*3600*6;++step){
        int old[2]{};
        for(int i:{0,1})old[i]=brain.pauses.scene[i].active()?brain.pauses.scene[i].id:-1;
        world.tick(1.f/30);
        if(brain.pauses.scene[0].active()&&brain.pauses.scene[1].active())
            assert(brain.pauses.scene[0].pair()&&brain.pauses.scene[1].pair());
        for(int i:{0,1}){
            auto& m=brain.pauses.scene[i];
            if(!m.active()){
                if(old[i]>=0&&m.age>=m.duration&&(!i||flair::castOf(old[i])!=2))++finishes;
                continue;
            }
            assert(!world.focus&&world.both&&m.age>=0);
            if(m.id!=old[i]&&(!i||!m.pair())){++count[m.id];++starts;}
            if(m.pair())assert(brain.pauses.scene[1-i].id==m.id);
            auto w=world.world();
            Pose p;auto ball=world.p.orbit.point();
            if(!brain.pose(w,i,p,ball))continue;
            if(brain.m[i].node.id>=0)continue;
            assert(w.ready(i)&&!brain.link.active()&&w.f.scene==Friendship::Free);
            w.focus=true;assert(!brain.pose(w,i,p,ball));w.focus=false;
            w.reserved=1<<i;assert(!brain.pose(w,i,p,ball));w.reserved=0;
            w.busy=true;assert(!brain.pose(w,i,p,ball));
        }
    }
    std::cout<<"6 h starts "<<starts<<", completed "<<finishes<<", by cast ";
    for(int cast:{0,1,2}){
        int total=0,distinct=0;
        for(int i=0;i<flair::perCast;++i){
            int n=count[flair::idOf(cast,i)];total+=n;distinct+=n!=0;
        }
        std::cout<<total<<" ("<<distinct<<"/"<<flair::perCast<<") ";
        assert(distinct==flair::perCast&&total>30);
    }
    std::cout<<std::endl;
    assert(finishes>.83*starts);
    brain.interrupt(world.world(),"test");
    for(auto& m:brain.pauses.scene)assert(!m.active());
}
// Optional offscreen D3D capture. Only the cast and timing are scripted.
// Poses, orbit, native tentacles, eye shapes and skin use the live pipeline.
void video(int review){
    constexpr int W=1440,H=408,fps=30;
    _setmode(_fileno(stdout),_O_BINARY);
    Renderer render;render.init();
    life::Lab lab(555);
    lab.inject("close",0);
    lab.brain.m[0].wait=lab.brain.m[1].wait=800;
    BITMAPINFO bi{};
    auto& b=bi.bmiHeader;b.biSize=sizeof b;b.biWidth=W;b.biHeight=-H;b.biPlanes=1;b.biBitCount=32;
    void* bits=nullptr;
    HDC dc=CreateCompatibleDC(nullptr);
    HBITMAP bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
    assert(bitmap&&bits);
    auto prev=SelectObject(dc,bitmap);
    auto pixel=static_cast<unsigned char*>(bits);
    auto font=[](int height){
        return CreateFontW(-height,0,0,0,FW_MEDIUM,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                           0,0,ANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
    };
    auto title=font(27),small=font(18);
    auto prevFont=SelectObject(dc,title);
    SetTextAlign(dc,TA_CENTER|TA_TOP);SetBkMode(dc,TRANSPARENT);
    auto text=[&](HFONT face,const char* utf8,int x,int y,COLORREF color){
        wchar_t buffer[128]{};
        auto n=MultiByteToWideChar(CP_UTF8,0,utf8,-1,buffer,128);
        assert(n>1);
        SelectObject(dc,face);SetTextColor(dc,color);TextOutW(dc,x,y,buffer,n-1);
    };
    for(int n=20;n<flair::perCast;++n){
        if(review&&(n-20)/10!=review-1)continue;
        for(int f=0;f<(review?3:96);++f){
          for(int y=0;y<H;++y)std::fill_n(static_cast<uint32_t*>(bits)+y*W,W,y<342?0xf9f6f4:0xf1eced);
          for(int cast=0;cast<3;++cast){
            const int id=flair::idOf(cast,n),center=240+480*cast;
            const auto& entry=flair::catalogue[id];
            auto& scenes=lab.brain.pauses;
            const float age=review?entry.seconds*(.24f+.25f*f):float(f)/fps-.14f;
            for(int i:{0,1})if(casts(id,i))
                scenes.scene[i]={id,i?-1:1,age,entry.seconds,lab.p.orbit.phase-.72f*age};
            text(small,!cast?"Prune":cast==1?"zy":"Prune    +    zy",center,24,RGB(138,103,123));
            text(title,entry.name,center,51,RGB(66,41,69));
            GdiFlush();
            auto w=lab.world();
            for(int i:{0,1}){
                if(!casts(id,i))continue;
                auto& actor=w[i];
                auto p=actor.pose();auto ball=actor.orbit.point();
                bool applied=lab.brain.pose(w,i,p,ball);
                if(age>0&&age<entry.seconds)assert(applied);
                if(!i)p.lift-=render.floorGap(p);
                int height=i?146:176;
                const auto& frame=i?render.octopus(p,height,actor.clock,actor.energy,actor.gait,actor.stride):
                                    render.render(p,height,true,ball);
                int ox=center+(cast==2?(i?103:-103):0)-frame.cx,oy=342-height/2-frame.cy;
                for(int y=std::max(0,-oy);y<std::min(frame.height,H-oy);++y){
                    for(int x=std::max(0,-ox);x<std::min(frame.width,W-ox);++x){
                        auto src=reinterpret_cast<const unsigned char*>(frame.pixels+y*frame.width+x);
                        if(!src[3])continue;
                        auto dst=pixel+4*((oy+y)*W+ox+x);
                        for(int c=0;c<3;++c)dst[c]=std::min(255,src[c]+(dst[c]*(255-src[3])+127)/255);
                    }
                }
            }
          }
            if(std::fwrite(bits,4,W*H,stdout)!=W*H)throw std::runtime_error("frame write");
            lab.brain.pauses.stop();
            lab.tick(1.f/fps);
        }
    }
    SelectObject(dc,prevFont);SelectObject(dc,prev);
    DeleteObject(title);DeleteObject(small);DeleteObject(bitmap);DeleteDC(dc);
}
}
int main(int argc,char** argv){
    if(argc==2&&std::string(argv[1])=="--video"){video(0);return 0;}
    if(argc==3&&std::string(argv[1])=="--review"){video(std::atoi(argv[2]));return 0;}
    sweep();
    replay();
}
