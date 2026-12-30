#include "rail_moves.h"
#include <array>
#include <cassert>
#include <iostream>
#include <set>
#include <vector>
#ifdef PRUNE_RAIL_STUDIO
#include "playground.h"
#include "renderer.h"
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#endif
using namespace prune;
using namespace prune::terrain;

#ifdef PRUNE_RAIL_STUDIO
// Render selected phases with the production pose mixer, native D3D meshes
// and orbit transform. No capture or interaction with any other process.
static void sheet(int round) {
    assert(round>0&&round<=5);
    constexpr int w=640,h=1040;
    std::vector<uint32_t> page(w*h,0xfff7f4f8);
    ULONG_PTR token=0;
    Gdiplus::GdiplusStartupInput init;
    assert(Gdiplus::GdiplusStartup(&token,&init,nullptr)==Gdiplus::Ok);
    Renderer engine;engine.init();
    const float phases[]={.20f,.55f,.87f,1.15f,1.32f};
    for(int row=0;row<10;++row)for(int col=0;col<5;++col){
        const int id=12+5*(round-1)+row%5;
        const bool zy=row>=5;
        Ride r(zy);r.bound=true;r.h=66;
        r.foot.interior=Interior::Divider;
        r.foot.kind=zy&&round==2?(id<20?Kind::Left:Kind::Under):Kind::Shelf;
        r.turn=angle(r.foot.kind);
        const int cx=col*128+64,cy=row*104+52;
        const int wall=cx+33,shelf=cy+(r.foot.kind==Kind::Under?-34:33);
        for(int j=0;j<2;++j){
            if(vertical(r.foot.kind)){
                for(int y=cy-46;y<=cy+46;++y)page[y*w+wall+j]=0xffafa3b9;
            }else{
                for(int x=cx-58;x<=cx+58;++x)page[(shelf+j)*w+x]=0xffafa3b9;
            }
        }
        const float t=phases[col];
        if(round<3){
            r.inquiry.t=t;r.inquiry.motif=id;r.inquiry.side=1;r.inquiry.fade=1;
        }else{
            r.inquiry.load=round==3?.57:round==4?-.57:0;
            r.studies.drift.active={id,t,1,1};
        }
        Pose p;r.shape(p,0,0);
        auto orb=Orbit::at(.22f+.72f*t+p.orbAngle);
        orb.x*=1+p.orbRadius;orb.y*=1+p.orbRadius;r.hand(orb,&p);
        auto& frame=zy?engine.octopus(p,r.h,t,0):engine.render(p,r.h,true,orb);
        for(int y=0;y<frame.height;++y)for(int x=0;x<frame.width;++x){
            const int px=cx+x-frame.cx,py=cy+y-frame.cy;
            if(px<0||px>=w||py<0||py>=h)continue;
            const uint32_t c=frame.pixels[y*frame.width+x],a=c>>24;
            auto& back=page[py*w+px];
            uint32_t rgb=0xff000000;
            for(int i=0;i<24;i+=8)
                rgb|=(((c>>i)&255)+(((back>>i)&255)*(255-a)+127)/255)<<i;
            back=rgb;
        }
    }
    {
        CLSID png{};
        assert(SUCCEEDED(CLSIDFromString(L"{557cf406-1a04-11d3-9a73-0000f81ef32e}",&png)));
        Gdiplus::Bitmap image(w,h,4*w,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(page.data()));
        const auto path=L"verification/interior5/rail-"+std::to_wstring(round)+L".png";
        assert(image.Save(path.c_str(),&png,nullptr)==Gdiplus::Ok);
    }
    Gdiplus::GdiplusShutdown(token);
}
#endif

static void coverage(bool zy,int hz){
    RailStudies s;
    std::set<int> used;
    for(int k=0;k<4;++k) {
        Surface edge{};
        edge.kind=!zy||k<2?Kind::Shelf:k==2?Kind::Left:Kind::Under;
        edge.interior=k==0?Interior::Toolbar:Interior::Divider;
        const double room=(zy?k==1:k==2)?27.:115.;
        for(int repeat=0;repeat<10;++repeat){
            int id=s.arrival(zy,edge,room,60,!zy&&k==3);
            if(!(repeat&1))assert(id>=3*k&&id<3*k+3);
            else if(zy&&k>=2)assert(k==2?(id>=17&&id<20):(id>=20&&id<22));
            else assert((zy||k<2)?(id>=12&&id<17):(id>=17&&id<22));
            used.insert(id);
        }
    }
    assert(used.size()==22);
    for(int pass=0;pass<5;++pass){
        const float sign=pass&1?-1.f:1.f;
        const double a=zy?pass%4*1.5707963267948966:0;
        auto step=[&](double pixels,bool enabled=true){
            s.transport(-pixels*std::sin(a),-pixels*std::cos(a),a,60);
            s.follow(1./hz,enabled,sign);
            Pose p;
            s.balance(p,zy);
            assert(p.lift==0&&p.sway==0&&p.roll==0&&p.wallTurn==0&&
                   p.contactLeft==0&&p.contactRight==0&&p.dent==0);
            assert(std::abs(p.tapLeft)<=1&&std::abs(p.tapRight)<=1);
            if(s.drift.active.live())used.insert(s.drift.active.id);
        };
        for(int i=0;i<hz;++i){
            step(i%2?-1.:1.);
            assert(!s.moving());
        }
        s.reset();
        for(int i=0;i<2*hz;++i)step(150./hz);
        assert(s.drift.active.id==22+pass&&s.drift.direction==1&&!s.moving());
        for(int i=0;i<hz/2;++i)step(-240./hz);
        assert(s.drift.active.id==27+pass&&s.drift.direction==-1);
        for(int i=0;i<hz;++i)step(0);
        assert(s.drift.active.id==32+pass&&!s.moving());
        for(int i=0;i<hz;++i)step(600./hz,false);
        assert(!s.moving()&&!s.drift.direction);
    }
    for(int id=0;id<37;++id)assert(used.count(id));
    // An interrupted reaction fades out. One-pixel dithering and tangential
    // motion on a fixed ledge must never schedule an extra settle.
    s.transport(0,-28,0,64);s.follow(.02,true,1);
    s.follow(.08,true,1);assert(s.moving());
    s.follow(.01,false,1);assert(s.moving()&&s.drift.fade==1);
    s.follow(.12,false,1);assert(!s.moving());
    s.transport(100,0,0,64);s.follow(.02,true,1);assert(!s.moving());
}

int main(){
    for(bool zy:{false,true}){
        for(int hz:{30,60,120,144})coverage(zy,hz);
        RailStudies studies;
        std::set<std::vector<int>> profiles;
        for(int i=0;i<37;++i){
            Surface edge{};
            edge.kind=!zy||i<6?Kind::Shelf:i<9?Kind::Left:Kind::Under;
            edge.interior=i>=3?Interior::Divider:Interior::Panel;
            const double room=(!zy?i/3==2:i/3==1)?25.:165.;
            if(i<12)assert(studies.pick(zy,edge,room,64,!zy&&i>=9)==i);
            std::vector<int> curve;
            std::array<float,16> prev{};
            for(int frame=0;frame<=200;++frame){
                Pose p{},mirror{};
                RailStudies::add(p,zy,i,frame/120.f,1,1);
                RailStudies::add(mirror,zy,i,frame/120.f,-1,1);
                assert(p.gazeX==-mirror.gazeX&&p.yaw==-mirror.yaw&&p.bend==-mirror.bend);
                assert(p.tapLeft==mirror.tapRight&&p.tapRight==mirror.tapLeft);
                std::array<float,16> sample={p.yaw,p.pitch,p.bend,p.stretch,p.eyeOpen-1,p.eyeWide-1,
                    p.gazeX,p.gazeY,p.curl,p.tuck,p.lag,p.tapLeft,p.tapRight,p.orbPulse,p.orbAngle,p.orbRadius};
                for(size_t k=0;k<sample.size();++k){
                    const float v=sample[k];
                    assert(std::isfinite(v)&&std::abs(v-prev[k])<.24f);
                    if(frame==0||frame>=186)assert(v==0);
                    curve.push_back(int(std::round(v*100)));
                }
                prev=sample;
                assert(p.lift==0&&p.sway==0&&p.wallTurn==0&&p.roll==0&&p.dent==0);
                assert(p.contactLeft==0&&p.contactRight==0);
            }
            profiles.insert(std::move(curve));
        }
        assert(profiles.size()==37);
    }
    std::cout<<"74 rail observations, mirrored contact, continuous envelope at 120 Hz, fixed support\n";
#ifdef PRUNE_RAIL_STUDIO
    if(PRUNE_RAIL_STUDIO)sheet(PRUNE_RAIL_STUDIO);
    else for(int i=1;i<=5;++i)sheet(i);
#endif
}
