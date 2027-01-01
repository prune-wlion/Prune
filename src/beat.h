#pragma once
#include "activity.h"
#include "motion.h"
#include "orbit.h"
#include <algorithm>
#include <cmath>

namespace prune {
// One decaying spring per contact. Exact integration avoids changing the
// phase or the amount of bounce when rendering falls back to 30 Hz.
struct BeatSpring {
    float x=0,v=0;
    void add(float weight) {v=std::clamp(v+44*weight,-68.f,74.f);}
    void advance(float dt) {
        constexpr float d=12.5f,w=23.f;
        const float k=std::exp(-d*dt),a=k*std::cos(w*dt),b=k*std::sin(w*dt)/w;
        const float px=x;
        x=px*(a+d*b)+v*b;
        v=v*(a-d*b)-(w*w+d*d)*px*b;
        if(std::abs(x)<.0005f&&std::abs(v)<.012f)x=v=0;
    }
};

class Beats {
    struct Contact {
        BeatSpring spring;
        float pending=0,age=0,delay=.042f,down=1;
        bool fresh=false;
        void arm(float level,float wait) {
            if(pending==0) {age=0;delay=wait;fresh=true;}
            // Keep energy but never queue a delayed replay of a burst.
            pending=std::min(1.6f,std::hypot(pending,level));
        }
        float tick(float dt) {
            spring.advance(dt);
            down+=dt;
            if(pending<=0)return 0;
            age+=fresh?.009f:dt;
            fresh=false;
            if(age<delay)return 0;
            float gain=pending;
            pending=0;
            down=0;
            spring.add(gain);
            spring.advance(.006f);
            return gain;
        }
        float ready() const {
            return pending>0?std::sin(3.14159265f*age/delay)*pending:0;
        }
        float pad() const {
            if(pending>0)return std::min(1.f,ready());
            if(down>=.15f)return 0;
            const float hold=std::clamp(1-down/.145f,0.f,1.f);
            return -std::min(1.f,.39f*hold+std::max(0.f,spring.x)*.76f);
        }
    };
    Contact plum,left,right;
    float density=0,quiet=5,tail=0,drive=0,spin=0,trail=0,wheel=1;
    float finale=2;
    unsigned beat=0,cue=4;
    bool beanTurn=false,rightTurn=false;
    float lastGap=0;
    unsigned phrases=0;
    int solo=2;
    static float level(int value) {return value==0?.46f:value==2?1.32f:1.f;}
    void trigger(unsigned who,float strength,float delay,const BeatOptions& o) {
        if(who&1) {
            plum.arm(strength,delay);
            if(o.orbit)drive=std::min(4.25f,drive+.91f*strength);
        }
        if(who&2) {
            (rightTurn?right:left).arm(std::clamp(strength*std::sqrt(.01f*o.force),.08f,1.6f),delay);
            rightTurn=!rightTurn;
        }
        tail=1.04f;
    }
public:
    // Mask bits: 1 = Prune, 2 = zy. This is transient animation state only.
    bool active() const {return tail>0||cue<4||spin>.025f;}
    float velocity() const {return spin;}
    int last=0;
    void clear(){*this=Beats{};}
    void celebrate() {finale=0;cue=0;}
    int input(Activity type,const BeatOptions& o,bool focused,unsigned ready) {
        if(!ready||!o.enabled||type==Activity::None||
           !(type==Activity::Key?o.keyboard:o.mouse))return 0;
        if(type==Activity::Wheel) {
            if(wheel<.065f)return 0;
            wheel=0;
        }
        const bool newPhrase=quiet>.82f;
        if(newPhrase)beat=0;
        float gain=level(focused?o.focus:o.intensity)*std::sqrt(.01f*o.sensitivity);
        if(type==Activity::Wheel)gain*=.71f;
        if(type==Activity::Click)gain*=1.08f;
        gain*=1+.19f*density;
        int who=ready;
        if(ready==3) {
            if(o.mode==1) {
                who=beanTurn?2:1;
                beanTurn=!beanTurn;
            } else if(o.mode==2) {
                // A matched downbeat sometimes resolves a call and answer.
                if(newPhrase){
                    bool match=lastGap>.82f&&quiet<3.5f&&std::abs(quiet-lastGap)<.16f*quiet;
                    who=(!phrases||(match&&phrases%3==0))?3:3-solo;
                    ++phrases;
                }
                else if(type==Activity::Click)who=2;
                else if(density>.58f&&(beat&3u)==3u)who=3;
                else who=(beat&1u)?2:1;
                if(who!=3)solo=who;
                lastGap=quiet;
                if(who==3&&!newPhrase)gain*=1.10f;
            }
        }
        if(quiet<.048f)gain*=.73f;
        trigger(who,std::min(1.58f,gain),.057f-.025f*density,o);
        ++beat;
        density=std::min(1.f,density+.215f);
        last=who;quiet=0;
        return who;
    }
    template<class Emit>
    void tick(float dt,const BeatOptions& o,unsigned ready,Orbit& orbit,Emit emit) {
        if(!o.enabled){clear();return;}
        dt=std::clamp(dt,0.f,.4f);
        quiet=std::min(10.f,quiet+dt);
        wheel=std::min(1.f,wheel+dt);
        density*=std::exp(-dt*1.92f);
        tail=std::max(0.f,tail-dt);
        if(cue<4) {
            finale+=dt;
            constexpr float at[]={.055f,.28f,.58f,.99f};
            constexpr unsigned voice[]={1,2,1,3};
            while(cue<4&&finale>=at[cue]) {
                unsigned mask=ready&voice[cue];
                if(mask)trigger(mask,(cue==3?1.2f:.82f)*level(o.intensity),.041f,o);
                ++cue;
            }
        }
        const float a=plum.tick(dt),l=left.tick(dt),r=right.tick(dt);
        if((ready&1)&&a>0)emit(0,a);
        if((ready&2)&&l>0)emit(-1,l);
        if((ready&2)&&r>0)emit(1,r);
        drive*=std::exp(-dt*2.1f);
        spin+=(drive-spin)*(1-std::exp(-dt*13));
        trail+=(std::clamp(plum.spring.x,-.78f,1.48f)-trail)*(1-std::exp(-dt*18));
        if(plum.spring.x==0&&std::abs(trail)<.0001f)trail=0;
        if(!o.orbit)drive=spin=trail=0;
        if(drive<.002f&&spin<.003f)drive=spin=0;
        if(o.orbit&&(ready&1)&&spin>0)
            orbit.phase=std::fmod(orbit.phase+std::min(6.5f,spin*.01f*o.speed)*dt,6.28318531f);
    }
    void shape(Pose& p,OrbPoint& ball,bool bean,const BeatOptions& o,
               float echo,float sink,float footL,float footR,bool onFloor) const {
        const float hit=bean?left.spring.x+right.spring.x:plum.spring.x;
        const float prep=bean?left.ready()+right.ready():plum.ready();
        const float press=std::clamp(hit,-.65f,1.65f);
        const float effort=.01f*o.motion;
        const float recoil=std::clamp(echo,-.056f,.065f);
        if(o.body) {
            // Leave more headroom between the peaks of a sustained run.
            const float amount=std::clamp((press+.15f*prep)*effort*(1-.25f*density),-.68f,1.53f);
            const float side=bean?right.spring.x-left.spring.x:0;
            p.stretch=std::clamp(p.stretch-(bean?.084f:.092f)*amount-.43f*recoil,-.198f,.125f);
            p.bend+=bean?.027f*std::clamp(side*effort,-1.5f,1.5f):.013f*amount;
            p.roll-=bean?.040f*side:.021f*amount;
            p.eyeOpen=std::clamp(p.eyeOpen*(1-.13f*amount),.13f,1.48f);
            // Let a small glance precede contact, muted during fast typing.
            float read=(1-.70f*density)*std::clamp(effort,0.f,1.f);
            p.gazeY=std::clamp(p.gazeY-.115f*prep*read,-1.f,1.f);
            if(bean){
                p.gazeX=std::clamp(p.gazeX+.105f*(right.ready()-left.ready())*read,-1.f,1.f);
                p.lag=std::clamp(p.lag+.32f*press,-1.f,1.f);
            }
        }
        if(bean&&o.tap&&onFloor) {
            auto load=[](float held,float pad){
                return pad+held*(1-std::min(1.f,2.6f*std::abs(pad)));
            };
            p.tapLeft=load(p.tapLeft,left.pad());p.tapRight=load(p.tapRight,right.pad());
            float weight=std::min(1.f,std::abs(p.tapLeft)+std::abs(p.tapRight));
            p.yaw*=1-.87f*weight;
            p.contactLeft=std::clamp(footL/(1+p.stretch),-.045f,.105f);
            p.contactRight=std::clamp(footR/(1+p.stretch),-.045f,.105f);
        }
        if(onFloor)p.lift-=std::clamp(sink+recoil,-.065f,.11f);
        if(!bean&&o.orbit) {
            const float impulse=std::clamp(press+.29f*prep-5.f*recoil,-.74f,1.54f);
            const float orbit=1+.044f*impulse;
            ball.x*=orbit;ball.z*=orbit;
            ball.y+=.077f*impulse+.074f*trail+.021f*spin;
            p.orbPulse+=.076f*impulse+.032f*trail;
        }
    }
};

// Integrate ground travel in screen space, using the support radius of the
// actual tilted plum. Only the final stop may turn back to the resting pose.
class GroundRoll {
    float angle=0,from=0,elapsed=1;
    bool travelling=false;
public:
    float value()const{return angle;}
    void tick(float dt,float dx,float height,float support,bool moving,bool cancel) {
        if(cancel){*this={};return;}
        if(moving||dx) {
            angle=std::remainder(angle-dx/std::max(.32f*height,support*height),6.28318531f);
            travelling=true;
        }
        if(travelling&&!moving) {
            travelling=false;elapsed=0;from=angle;
        }
        if(!travelling&&elapsed<.42f) {
            elapsed+=dt;
            const float u=std::clamp(elapsed/.42f,0.f,1.f);
            angle=from*(1-u*u*(3-2*u));
        }
    }
};
}
