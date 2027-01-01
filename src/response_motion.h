#pragma once
#include "motion.h"
#include "orbit.h"
#include <algorithm>
#include <cmath>

namespace prune::reaction {
inline float ease(float x){
    x=std::clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}
inline float arc(float t,float start,float peak,float end){
    return ease((t-start)/(peak-start))*ease((end-t)/(end-peak));
}
inline void reach(OrbPoint& b,float x,float y,float z,float w){
    b.x+=(x-b.x)*w;b.y+=(y-b.y)*w;b.z+=(z-b.z)*w;
}

// The physical grab and release stay with Placement. These offsets only
// affect the silhouette. Both a palm grab and an orb grab use the same toss.
struct Touch {
    float pull=0,charge=0,after=1,tailX=0,tailY=0,side=0,up=0;
    float hold=0,still=0,kick=1,force=0,foot=1,adapt=0;
    void begin(float x,float y){
        side=std::clamp(x,-1.32f,1.32f);
        up=std::clamp(y,-.97f,1.32f);
        hold=still=0;after=kick=1;force=0;
    }
    void release(bool orb,float vx,float vy){
        if(!orb)return;
        after=0;
        tailX=-std::tanh(.21f*vx);
        tailY=-std::tanh(.21f*vy);
    }
    void tick(float dt,bool holding,bool orb,bool pending,bool dragging,float vx,float vy){
        pull+=((holding&&orb?1.f:0.f)-pull)*-std::expm1(-dt*(holding?33.f:8.f));
        charge+=((pending?1.f:0.f)-charge)*-std::expm1(-dt*(pending?8.f:20.f));
        after=std::min(1.f,after+dt);
        adapt=std::max(0.f,adapt-dt);
        if(!dragging)return;
        float speed=std::hypot(vx,vy),next=std::abs(vx)>.14f?(vx>0?1.f:-1.f):foot;
        if(speed>.66f&&(still>.16f||next!=foot||hold==0)){
            kick=0;foot=next;
        }
        kick+=dt;hold+=dt;
        still=speed<.37f?still+dt:0;
        force+=((1-ease((still-.19f)/.57f))-force)*-std::expm1(-dt*16);
    }
    void shape(bool bean,bool dragging,Pose& p,OrbPoint& b)const{
        if(adapt>0){
            const float t=.9f-adapt-(bean?.11f:0.f);
            float stretch=arc(t,.1f,.34f,.71f);
            p.stretch+=.068f*stretch-.049f*arc(t,0,.1f,.24f);
            p.pitch+=.086f*stretch;
            if(bean){p.tapLeft+=.34f*stretch;p.tapRight+=.34f*stretch;}
            else b.y+=.22f*stretch;
        }
        if(charge>.001f){
            p.stretch-=.083f*charge;p.gazeX+=.52f*side*charge;p.gazeY+=.5f*up*charge;
            p.pitch+=.084f*charge;p.eyeOpen*=1-.19f*charge;
            if(bean)p.rub+=.29f*charge;
            else b.y-=.23f*charge;
        }
        if(bean&&dragging){
            const float sleep=ease((still-.22f)/.59f);
            const float peek=arc(still,.84f,1.42f,2.68f);
            const float push=arc(kick,0,.084f,.3f);
            // Relax the native folds rather than translating the grab point.
            p.tapLeft+=push*(foot<0?.97f:-.39f)-.17f*sleep;
            p.tapRight+=push*(foot>0?.97f:-.39f)-.17f*sleep;
            p.gazeY-=.57f*sleep;p.pitch-=.09f*sleep;
            p.gazeX+=.64f*peek*foot;p.roll+=.064f*foot*push;
        }
        if(!bean){
            const float whip=arc(after,0,.12f,.55f);
            const float settle=arc(after,.22f,.36f,.61f);
            reach(b,side,up,1.04f,pull);
            p.roll-=side*.145f*pull*pull;p.stretch+=.059f*pull*pull;
            p.bend+=side*.05f*pull*pull;
            reach(b,1.18f*tailX,.23f+.83f*tailY,.93f,whip*std::hypot(tailX,tailY)*.65f);
            b.y+=.14f*settle;p.orbPulse+=.1f*pull;
        }
    }
};

// A returning crest is cosmetic and never creates a second relay.
struct Reply {
    bool armed=false;
    int receiver=0,toward=0;
    float life=0,age=2;
    void start(int who,bool same){
        armed=same&&(who==1||who==2);
        receiver=who==1;life=.89f;age=2;
    }
    bool tick(float dt,bool together,float wave,int direction){
        age+=dt;life-=dt;
        if(!together){armed=false;age=2;return false;}
        if(!armed||life<=0||wave>-.14f)return false;
        toward=direction;age=0;armed=false;
        return true;
    }
    float weight()const{return arc(age,0,.095f,.31f);}
    void shape(Pose& p,OrbPoint& ball)const{
        float w=weight();
        p.gazeX+=.42f*w*toward;p.gazeY-=.31f*w;p.roll-=.051f*w*toward;
        if(receiver)(toward<0?p.tapLeft:p.tapRight)-=.72f*w;
        else reach(ball,toward*.84f,-.72f,.93f,.94f*w);
    }
};

struct Timed {
    float quiet=9,rest=9,finish=9,hour=9;
    int minute=-1;
    unsigned run=0;
    bool glimpse=false;
    void key(){
        run=quiet<.49f?std::min(run+1,12u):1;
        quiet=0;
    }
    void tick(float dt,bool onClock,int elapsed){
        float old=quiet;quiet+=dt;rest+=dt;finish+=dt;hour+=dt;
        if(old<.26f&&quiet>=.26f)glimpse=run>=3;
        if(!onClock){minute=-1;hour=9;return;}
        int m=elapsed/60;
        if(minute>=0&&minute+1==m&&m%60==0)hour=0;
        minute=m;
    }
    float glance=0;
    void settle(float dt,bool allowed){
        float target=allowed&&glimpse?arc(quiet,.26f,.51f,.96f):0;
        glance+=(target-glance)*-std::expm1(-dt*(target>glance?24.f:32.f));
    }
    void shape(bool bean,Pose& p,OrbPoint& b)const{
        if(bean&&hour<.5f)
            p.eyeOpen*=1-.92f*(arc(hour,0,.076f,.172f)+arc(hour,.22f,.29f,.405f));
        const float alert=bean?arc(rest,0,.24f,1.14f):arc(rest,.25f,.76f,1.47f);
        float exhale=arc(finish,bean?.08f:0.f,.22f,.45f);
        p.stretch+=.047f*alert-.066f*exhale;p.pitch+=.128f*alert-.075f*exhale;
        p.eyeOpen*=1+.18f*alert-.59f*exhale;
        if(bean){p.tapLeft+=.49f*alert;p.gazeY+=.54f*alert;}
        else reach(b,.75f,.34f,.91f,.81f*alert);
    }
};
}

