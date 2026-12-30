#include "effect.h"
#include "platform_play.h"
#include "sketch_director.h"
#include "secret.h"
#include "playthings.h"
#include "toy_mesh.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace prune {
Effect::~Effect(){
    if(win_&&IsWindow(win_))DestroyWindow(win_);
}
void Effect::hide() {
    if(last_<0)return;
    last_=-1;
    if(win_)ShowWindow(win_,SW_HIDE);
    capture_.hide();
}
void Effect::onShelf(HWND owner,bool top,bool verify,Blocker p,Blocker z,const platform::Frame& anim){
    anim.model(mesh_);
    if(mesh_.indices.empty()||anim.unit<=0||!p.renderer){hide();return;}
    if(!setup(owner,top,verify,*p.renderer,L"Prune.Effect"))return;
    // One bounded surface follows the object irrespective of the gap
    // between actors. Preserve subpixel motion inside the integer HWND.
    int w=std::max(32,int(std::ceil(156*anim.unit/8))*8);
    POINT dst{LONG(std::lround(anim.x))-w/2,LONG(std::lround(anim.y))-w/2};
    for(auto& v:mesh_.vertices){
        v.p.x+=(anim.x-dst.x)/anim.unit;v.p.y+=(anim.y-dst.y)/anim.unit;
    }
    auto mask=[&](Blocker& b)->Blocker*{
        if(!b.renderer||!b.pose||b.height<=0)return nullptr;
        b.cx-=dst.x;b.cy-=dst.y;
        return b.cx < -b.height||b.cx>w+b.height||b.cy < -b.height||b.cy>w+b.height?nullptr:&b;
    };
    const float surface=anim.bar<0?(anim.floor-dst.y)/anim.unit:-1.f;
    const Frame& image=scene_.sculpted(mesh_,w,w,w/anim.unit,w/anim.unit,1,mask(p),mask(z),surface);
    upload(image,dst,verify);last_=0;id_=-4;origin_=dst;
}

void Effect::play(HWND owner,bool top,bool verify,Blocker p,Blocker z,const sketch::Director& show){
    auto& src=show.stage.m;
    auto& anchor=show.owner()?z:p;
    if(!show.active()||src.indices.empty()||!anchor.renderer){hide();return;}
    if(!setup(owner,top,verify,*anchor.renderer,L"Prune.Effect"))return;
    const float scale=anchor.height/100,mid=show.cast==2?show.stage.gap*.5f:20.f;
    float rx=show.cast==2?mid+101.f:148.f,ry=115.f;
    for(const auto& v:src.vertices){
        rx=std::max(rx,std::abs(v.p.x-mid)+3);
        ry=std::max(ry,std::abs(v.p.y+95)+3);
    }
    int w=(int(std::ceil(2*rx*scale))+15)/16*16,h=(int(std::ceil(2*ry*scale))+15)/16*16;
    const float floor=anchor.cy+.5f*anchor.height;
    POINT dst{LONG(std::lround(anchor.cx+show.side*mid*scale))-w/2,LONG(std::lround(floor-95*scale))-h/2};
    // The lamp uses canonical stage coordinates. Mirroring happens in
    // the same projection as the skin depth prepass, not on a bitmap.
    const float x=(w*.5f+show.side*(anchor.cx-dst.x-w*.5f))/scale,y=(floor-dst.y)/scale;
    mesh_=src;
    for(auto& v:mesh_.vertices){v.p.x+=x;v.p.y+=y;}
    auto mask=[&](Blocker& b)->Blocker*{
        if(!b.renderer||!b.pose||b.height<=0)return nullptr;
        b.cx-=dst.x;b.cy-=dst.y;
        return b.cx < -b.height||b.cx>w+b.height||b.cy < -b.height||b.cy>h+b.height?nullptr:&b;
    };
    auto& f=scene_.sculpted(mesh_,w,h,w/scale,h/scale,show.side,mask(p),mask(z),y);
    upload(f,dst,verify);
    last_=0;id_=300+show.cast*50+show.stage.id;side_=show.side;origin_=dst;
}
void Effect::life(HWND owner,bool top,bool verify,Blocker p,Blocker z,const life::Possession& obj,float phase) {
    int item=obj.item,side=obj.direction;
    float x=obj.x,y=obj.y,size=obj.size;
    if(item<0||item>lifePropCount||!(size>=.9f)||!p.renderer||!side){hide();return;}
    if(!setup(owner,top,verify,*p.renderer,L"Prune.Effect"))return;
    const float unit=std::max({1.f,p.height,z.renderer?z.height:0.f,size});
    // Every rigid body meets the ground on its real rotated support point.
    // Keep screen-space subpixels so slow sliding objects don't judder.
    life::toy::build(mesh_,obj,phase);
    if(mesh_.indices.empty()){hide();return;}
    float radius=0;
    for(const auto& v:mesh_.vertices)
        radius=std::max({radius,std::abs(v.p.x),std::abs(v.p.y)});
    const int need=int(std::ceil(2*std::max(size*.93f,radius+size*.16f)))+6;
    int w=scene_.frame().width;
    if(w<need||w>3*need||w!=scene_.frame().height)w=(need+23)/16*16;
    POINT dst{LONG(std::lround(x))-w/2,LONG(std::lround(y))-w/2};
    const float k=100.f/unit,span=k*w;
    const sculpt::V anchor{.5f*span+side*k*(x-dst.x-.5f*w),k*(y-dst.y),obj.depth};
    for(auto& v:mesh_.vertices)v.p=anchor+v.p*k;
    const float floor=(obj.floor-dst.y)*k;
    life::toy::shadeFoot(mesh_,floor,k,size*k);
    auto mask=[&](Blocker& b)->Blocker*{
        if(!b.renderer||!b.pose||b.height<=0)return nullptr;
        b.cx-=dst.x;b.cy-=dst.y;
        // Avoid a 26k-triangle depth draw for a distant sleeping partner.
        const float extent=1.12f*b.height;
        return b.cx+extent<0||b.cx-extent>w||b.cy+extent<0||b.cy-extent>w?nullptr:&b;
    };
    const Frame& f=scene_.sculpted(mesh_,w,w,span,span,side,mask(p),mask(z),floor);
    upload(f,dst,verify);
    last_=0;id_=100+item;side_=side;origin_=dst;
}
void Effect::present(HWND owner,int x,int floor,int height,bool top,bool verify,
                     int id,float seconds,int side,Blocker p,Blocker z,bool wipe,bool orb) {
    const bool fight=id<0;
    const float unit=std::max({1.f,p.height,z.height,float(height)});
    const float scale=unit/100.f;
    int w=int(std::lround(unit*(fight?2.6f:3.2f)));
    int h=int(std::lround(unit*(fight?1.7f:1.8f)));
    const int frame=int(seconds*60);
    POINT dst{x-w/2,floor+LONG(std::lround(.03f*unit))-h};
    if(!setup(owner,top,verify,*p.renderer,L"Prune.Effect"))return;
    auto ball=p.point;ball.x*=side;
    const auto localX=[&](float v){return (.5f*w+side*(v-dst.x-.5f*w))/scale;};
    SecretStage stage{localX(p.cx),(p.cy-dst.y)/scale,p.height/scale,
                      localX(z.cx),(z.cy-dst.y)/scale,z.height/scale};
    auto mouth=facePoint(*z.pose,stage.zh,stage.zx,stage.zy,side);
    sculptScene(mesh_,id,seconds,wipe,orb,ball,&mouth,&stage);
    if(mesh_.indices.empty()){hide();return;}
    // Extend the transparent surface symmetrically for a custom size ratio
    // or a wide trajectory, without scaling, stretching or moving the model.
    float dx=0,dy=0;
    for(auto& v:mesh_.vertices){
        auto q=v.p*scale;
        dx=std::max(dx,std::abs(q.x-w*.5f)-w*.5f+2);
        dy=std::max(dy,std::abs(q.y-h*.5f)-h*.5f+2);
    }
    if(dx>0||dy>0){
        int addX=16*int(std::ceil(dx/16)),addY=16*int(std::ceil(dy/16));
        for(auto& v:mesh_.vertices)v.p=v.p+sculpt::V{addX/scale,addY/scale,0};
        dst.x-=addX;dst.y-=addY;w+=2*addX;h+=2*addY;
    }
    for(Blocker* actor:{&p,&z}){actor->cx-=dst.x;actor->cy-=dst.y;}
    const Frame& f=scene_.sculpted(mesh_,w,h,w/scale,h/scale,side,&p,&z,(floor-dst.y)/scale);
    upload(f,dst,verify);
    id_=id;last_=frame;side_=side;origin_=dst;
}

bool Effect::setup(HWND owner,bool top,bool verify,Renderer& source,const wchar_t* name){
    if(!win_) {
        win_=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_LAYERED,
             L"STATIC",name,WS_POPUP,0,0,1,1,owner,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!win_)return false;
        if(backgroundTest(verify))omitFromDesktop(win_);
    }
    if(!shared_){scene_.share(source);shared_=true;}
    if(last_<0||onTop_!=top){
        SetWindowPos(win_,top?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE);
        onTop_=top;
    }
    return true;
}
void Effect::upload(const Frame& f,POINT dst,bool verify){
    SIZE size{f.width,f.height};
    POINT src{};
    BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    if(!UpdateLayeredWindow(win_,nullptr,&dst,&size,HDC(f.dc),&src,0,&blend,ULW_ALPHA)){hide();return;}
    if(verify)capture_.write(f.pixels,f.width,f.height,1.f);
    if(last_<0)ShowWindow(win_,SW_SHOWNOACTIVATE);
}
// Keep a solo prop with its wearer. Both windows are non-activating.
// Moving the wearer first respects the Win32 owned-window constraint.
bool Effect::behind(HWND front)const{
    if(!visible()||!win_)return false;
    const auto wearer=GetWindow(win_,GW_OWNER);
    constexpr UINT flags=SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER;
    return wearer&&wearer!=front&&
        SetWindowPos(wearer,front,0,0,0,0,flags)&&
        SetWindowPos(win_,front,0,0,0,0,flags);
}
void Effect::bedtime(HWND owner,bool top,bool verify,const Night::Track& bed,Blocker p,Blocker z,int frame){
    if(!bed.kind||bed.reveal()<.012f){hide();return;}
    const bool both=bed.shared(),singleZ=bed.kind==Night::Stars;
    if(!setup(owner,top,verify,*p.renderer,singleZ?L"Prune.BlueCap":L"Prune.Bed"))return;
    const Blocker& solo=singleZ?z:p;
    float unit=both?std::max(p.height,z.height):solo.height;
    float k=unit/100;
    float middle=solo.cx;
    if(both)middle=.5f*(p.cx+z.cx+bed.side*(.56f*z.height-.455f*p.height));
    constexpr float floor=226;
    float span=both?400:208;
    int w=int(std::round(span*k)),h=int(std::round(230*k));
    const float ground=both?std::max(p.cy+p.height*.5f,z.cy+z.height*.5f):solo.cy+solo.height*.5f;
    POINT dst{LONG(std::lround(middle-w*.5f)),LONG(std::lround(ground-floor*k))};
    if(last_==frame&&id_==bed.kind&&origin_.x==dst.x&&origin_.y==dst.y&&!bed.animating())return;
    mesh_.clear();
    const float cx=.5f*span;
    auto sleeper=[&](const Blocker& a) {
        return Night::Rest{(a.cx-dst.x)/k,a.height/k,(ground-a.cy-a.height*.5f)/k,a.pose?*a.pose:Pose{}};
    };
    bedding(mesh_,bed,cx,floor,sleeper(p),sleeper(z));
    if(mesh_.indices.empty()){hide();return;}
    for(Blocker* actor:{&p,&z}){actor->cx-=dst.x;actor->cy-=dst.y;}
    const Frame& f=scene_.sculpted(mesh_,w,h,span,230,1,singleZ?nullptr:&p,
                                     (singleZ||both)?&z:nullptr,bed.cap()?-1.f:floor);
    upload(f,dst,verify);
    last_=frame;id_=bed.kind;origin_=dst;
}
}
