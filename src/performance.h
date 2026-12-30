#pragma once
#include "friends.h"
#include "animation_detail.h"
#include "pointer_path.h"
#include "pointer_moves.h"
#include "trick_moves.h"

namespace prune {
// 0..64 autonomous studies, 65..79 nearby gestures, 80..89 deliberate codes.
// This numbering is also used by the isolated frame-capture window.
struct Performance {
    static constexpr int total=150;
    static bool pointer(int n){return (n>=65&&n<80)||n>=120;}
    static int cast(int id) {
        if(id<0||id>=total)return 0;
        if(id>=90)return 1+((id-90)%30)/10;
        if(id<65)return MoveDeck::cast(id);
        if(id<80)return id<70?1:id<75?2:3;
        if(id<86)return (id==82||id==83||id==85)?2:1;
        return 3;
    }
    static float duration(int id) {
        if(id>=120)return 2.65f;
        if(id>=90)return flourish::timings[id-90];
        if(id<30)return SoloMoves::duration(id>=15,id%15);
        if(id<45)return PairMoves::duration(id-30);
        if(id<65)return Moods::duration(id>=55,(id-45)%10);
        if(id<80)return PointerMoves::length;
        if(id<86)return TrickMoves::duration(id-80);
        return PairMoves::duration(id-86+15);
    }
    static Pose keys(int id,bool bean,float t,int sign,int toward,float gap,float ratio,float x,float y){
        if(id>=120)return flourish::reply(id-120,bean,t,sign,toward,x,y);
        if(id>=90)return flourish::desktop(id-90,bean,t,sign,toward);
        if(id<30)return SoloMoves::sample(bean,id%15,t,sign);
        if(id<45)return PairMoves::sample(bean,id-30,t,toward,gap,ratio);
        if(id<65)return Moods::sample(bean,(id-45)%10,t,sign);
        if(id<80)return PointerMoves::sample(id-65,bean,t,sign,toward,x,y);
        if(id<86)return TrickMoves::sample(id-80,t,sign);
        return PairMoves::sample(bean,id-86+15,t,toward,gap,ratio);
    }
    static Pose at(int id,bool bean,float t,int sign,int toward,float gap,float ratio,float x,float y){
        float limit=duration(id);
        auto key=[&](float u){return keys(id,bean,std::clamp(u,0.f,limit),sign,toward,gap,ratio,x,y);};
        auto p=key(t);
        detail::phrase(p,key(t-(bean?.087f:.068f)),key(t+.078f),bean,
                       flourish::ease(t/.12f)*flourish::ease((limit-t)/.18f));
        return p;
    }
    int id=-1,sign=1;
    float elapsed=0,delay=0;
    int preview=-1;
    float stamp=0;
    PointerPath path;
    std::array<unsigned char,15> replies{};
    int responseId(int gesture){
        if(gesture>=15)return 65+gesture; // deliberate codes stay deterministic
        auto& next=replies[gesture];
        int variant=next;next=(next+1)%3;
        return variant?120+10*(gesture/5)+5*(variant-1)+gesture%5:65+gesture;
    }
    TapCode clicks;
    // The detector still uses exact coordinates. Once a response begins,
    // track only each pet's clamped local aim, discarding it on cancellation.
    struct Aim {
        float x=0,y=0;
        void follow(float dt,float px,float py,PointerPath::Mark actor) {
            const float dx=std::clamp((px-actor.x)/actor.h,-1.f,1.f)-x;
            const float dy=std::clamp((actor.y-py)/actor.h,-1.f,1.f)-y;
            const float step=std::clamp(dt,0.f,.04f);
            const float rate=std::min(1-std::exp(-18.f*step),
                                      10.f*step/std::max(.001f,std::hypot(dx,dy)));
            x+=dx*rate;y+=dy*rate;
        }
    } aim[2];
    void stop(float wait=.45f) { id=-1;delay=wait;path={};elapsed=0;aim[0]=aim[1]={}; }
    void begin(int n,int direction){stop();id=n;sign=direction;clicks={};}
    bool active() const {return id>=0;}
    void tick(float dt,float x,float y,const Character& p,const Character& z,
              bool visible,bool follow,bool cancel){
        if(cancel||preview>=0){stop();return;}
        auto mark=[](const Character& pet) {
            const auto a=pet.motion.action();
            bool ok=!pet.pos.projected()&&!pet.wantsSleep()&&!pet.pos.moving()&&!pet.pos.dragging()&&!pet.bounce.spinning()
                &&(a==Action::Idle||a==Action::Click);
            return PointerPath::Mark{float(pet.pos.x()),float(pet.pos.y()),float(pet.pos.height()),ok};
        };
        auto a=mark(p),b=mark(z);
        b.ready&=visible;
        bool pair=visible&&p.pos.sameScreen(z.pos);
        if(active()){
            int mask=cast(id);
            if(((mask&1)&&!a.ready)||((mask&2)&&!b.ready)||(mask==3&&!pair)||
               (pointer(id)&&!follow)||(elapsed+=dt)>=duration(id))stop(.88f);
            else if(pointer(id)) {
                if(mask&1)aim[0].follow(dt,x,y,a);
                if(mask&2)aim[1].follow(dt,x,y,b);
            }
            return;
        }
        if(!follow||(delay-=dt)>0){path={};return;}
        int response=path.scan(dt,x,y,a,b,pair);
        if(response>=0)begin(responseId(response),path.direction);
    }
    int current(const Friendship& f) const {
        return preview>=0?preview:active()?id:
            f.scene==Friendship::Vignette&&f.stage==2?(f.act>=MoveDeck::Extra?90+f.act-MoveDeck::Extra:f.act):-1;
    }
    bool apply(const Friendship& f,const Character& p,const Character& z,bool bean,
               float px,float py,Pose& pose,OrbPoint& ball) const {
        int n=current(f);
        if(!(cast(n)&(bean?2:1)))return false;
        const Character& a=bean?z:p;
        if(a.wantsSleep()||a.pos.dragging()||a.pos.moving())return false;
        float t=preview>=0?stamp:active()?elapsed:f.time;
        const float h=float(a.pos.height());
        const int dir=Friendship::side(p,z)*(bean?-1:1);
        const int side=preview>=0?1:active()?sign:f.sign;
        const float gap=std::max(0.f,(std::abs(p.pos.x()-z.pos.x())-.44f*p.pos.height()-.66f*z.pos.height())/h);
        const float ratio=(bean?p:z).pos.height()/h;
        float x=std::clamp((px-a.pos.x())/h,-1.f,1.f),y=std::clamp((a.pos.y()-py)/h,-1.f,1.f);
        if(preview>=0){x=cast(n)==3?.75f*dir:.43f;y=n%5==2?-.47f:.58f;}
        else if(active()&&pointer(n)){x=aim[bean].x;y=aim[bean].y;}
        const Pose value=at(n,bean,t,side,dir,gap,ratio,x,y);
        const float w=PointerMoves::ease(t/.20f)*PointerMoves::ease((duration(n)-t)/.30f);
        for(auto field:{&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::stretch,&Pose::lift,
          &Pose::sway,&Pose::eyeOpen,&Pose::eyeWide,&Pose::gazeX,&Pose::gazeY,
          &Pose::dent,&Pose::dentX,&Pose::dentY,&Pose::bend,&Pose::curl,&Pose::lag,
          &Pose::tuck,&Pose::mouth,&Pose::irritation,&Pose::rub,&Pose::dab,
          &Pose::tapLeft,&Pose::tapRight,&Pose::orbPulse,&Pose::orbRadius})
            pose.*field+=w*(value.*field-pose.*field);
        if(!bean){
            // A completed revolution is equivalent to zero, not a cue to
            // rewind the orbit during the final quarter-second.
            const float turn=w<1?std::remainder(value.orbAngle,6.28318531f)*w:value.orbAngle;
            ball=Orbit::at(p.orbit.phase+turn);
            ball.x*=1+pose.orbRadius;ball.z*=1+pose.orbRadius;
            if(n>=90)flourish::aimHand(ball,n,t,duration(n),float(dir),x,y);
        }
        return w>0;
    }
};
}
