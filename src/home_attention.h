#pragma once
#include "room.h"
#include "world_life.h"
#include "lid_rig.h"
#include <algorithm>
#include <cmath>

namespace prune::world {
struct CeilingLook {
    float dwell=0,weight=0;
    void sample(const State& s,int who,float dt,float attention,bool still){
        const auto& p=s.pet[who];
        if(!still||attention<.44f||s.pitch<1.06f||p.toy>=0||p.play>=0||p.intent||
           (p.action!=Idle&&p.action!=Wait&&p.action!=Lounge)||s.focus||s.busy)dwell=0;
        else dwell+=dt;
        float target=std::clamp((dwell-(who?.19f:.33f))*3.7f,0.f,1.f)*
                     std::clamp((s.pitch-1.06f)/.39f,0.f,1.f)*attention;
        weight+=(target-weight)*(1-std::exp(-dt*(who?10.f:8.f)));
    }
    void apply(const State& s,int i,Pose& b,OrbPoint& hand)const{
        const auto& a=s.pet[i];
        if(weight<.001f||a.toy>=0||a.play>=0||a.site!=Inside||
           (a.action!=Idle&&a.action!=Wait&&a.action!=Lounge))return;
        b.pitch+=((i?.76f:.92f)-b.pitch)*weight;
        b.gazeY+=(.98f-b.gazeY)*weight;
        b.yaw*=1-.86f*weight;b.eyeWide+=.22f*weight;
        if(i){b.stretch+=.068f*weight;b.tapLeft-=.25f*weight;b.tapRight-=.25f*weight;}
        else {
            // Lift the hand along the silhouette, never through the fruit.
            const float target=std::atan2(hand.x,hand.z);
            const float angle=target+std::remainder(1.f-s.yaw-target,6.283185f)*weight;
            const float radius=std::hypot(hand.x,hand.z)*(1-weight)+1.24f*weight;
            hand.x=std::sin(angle)*radius;hand.z=std::cos(angle)*radius;
            hand.y+=(1.14f-hand.y)*weight;
        }
    }
};

// A glancing response has no ownership of locomotion, furniture or the hand.
// Resolve the hit in room space so a rotated camera cannot reverse a look.
struct HomeAttention {
    enum Cue {None,Tune,Light,Memory,Tea,Drawer,Keys};
    Cue cue=None;
    float x=0,y=0,z=0,age=3;
    unsigned actors=0,station=0;
    static bool available(const Person& p){
        return p.site==Inside&&p.toy<0&&p.play<0&&!p.intent&&
            (p.action==Idle||p.action==Wait||p.action==Lounge);
    }
    static Cue classify(const Room::Feedback& t){
        if(std::abs(t.x-119)<26&&std::abs(t.y-246)<22&&std::abs(t.z+97)<19)return Tune;
        if(std::abs(t.x-106)<20&&std::abs(t.y-210)<12&&std::abs(t.z+126)<22)return Light;
        if(t.z< -164&&t.z> -194&&std::abs(t.x-240)<72&&std::abs(t.y-305)<17)return Memory;
        if(t.influence(232,288,184,42)>0||t.influence(262,337,-179,21)>0||
           t.influence(286,332,-186,21)>0)return Tea;
        if(t.z< -151&&t.z> -179&&std::abs(t.x-243)<67&&std::abs(t.y-373)<14)return Drawer;
        if(std::abs(t.y-241)<31&&t.z>99&&t.z<159&&(t.x<49||t.x>383))return Keys;
        return None;
    }
    bool hear(const Room::Feedback& t,const State& s){
        const auto tapped=classify(t);
        if(tapped==None)return false;
        if(s.focus||s.busy)return true;
        if(tapped==Tune)station=t.station&3u;
        else if(age<.45f)return true;
        actors=0;
        for(int i:{0,1})if(available(s.pet[i]))actors|=1u<<i;
        x=t.x;y=t.y;z=t.z;age=0;cue=tapped;
        return true;
    }
    bool watching(int i,const State& s)const{
        return age<2.14f&&(actors&(1u<<i))&&!s.focus&&!s.busy&&available(s.pet[i]);
    }
    void tick(float dt,const State& s){
        age=std::min(3.f,age+dt);
        for(int i:{0,1})if(!watching(i,s))actors&=~(1u<<i);
    }
    void look(const State& s,int i,Pose& p,FaceRig& lids,OrbPoint* hand=nullptr)const{
        if(!watching(i,s))return;
        const auto& a=s.pet[i];const auto& b=s.pet[1-i];
        float t=age-(i?.067f:.193f)-.00052f*std::hypot(a.x-x,a.depth-z);
        if(t<=0)return;
        auto step=[](float f){f=std::clamp(f,0.f,1.f);return f*f*(3-2*f);};
        float w=step(t/.18f)*step((1.66f-t)/.37f);
        if(w<=0)return;
        float follow=step((t-.084f)/.24f)*step((1.65f-t)/.27f);
        bool night=cue==Tune&&s.phase==Midnight;
        bool share=(cue==Memory||night)&&b.site==Inside&&b.action!=Sleep;
        float glance=share?step((t-.54f)/.26f):0;
        float dx=x-a.x+glance*(b.x-x),dz=z-a.depth+glance*(b.depth-z);
        float dy=a.worldY-24-y+glance*(y-b.worldY+24);
        const float side=std::clamp(dx/std::max(24.f,.48f*std::abs(dz)),-1.f,1.f);
        float up=std::clamp(dy/72,-1.f,1.f);
        p.gazeX+=(side-p.gazeX)*w;p.gazeY+=(up-p.gazeY)*w;
        p.yaw+=follow*(side*(i?.44f:.34f)-p.yaw*.82f);
        p.pitch+=follow*(up*.114f-p.pitch*.72f);
        float late=step((t-.31f)/.37f);
        if(night){
            // Keep the switch operable without waking a sleeping friend.
            p.yaw-=follow*side*.19f;
            p.gazeX+=(side-p.gazeX)*glance*w;
            return;
        }
        if(cue==Tune){
            // Each selector position has its own leader, rests and answer.
            auto beat=[&](float offset,float width){
                float u=std::abs((age-offset)/width);
                return step(1-u);
            };
            const bool zy=i!=0;
            float a=0,b=0;
            switch(station){
            case 0: a=beat(zy?.46f:.85f,.23f);b=beat(zy?1.25f:1.57f,.20f);break;
            case 1: a=beat(zy?.65f:.45f,.14f)+beat(zy?.96f:.78f,.12f);b=beat(1.43f,.21f);break;
            case 2: a=beat(.53f,.17f)+beat(1.28f,.21f);b=beat(zy?.85f:1.06f,.18f);break;
            default:a=beat(zy?.35f:.58f,.125f)+beat(zy?.62f:.79f,.115f);
                b=beat(zy?.80f:1.32f,.14f);
                if(zy){float check=beat(1.12f,.22f);p.eyeWide+=.29f*check;p.gazeX+=.68f*check*side;}
            }
            p.roll+=follow*(a-b)*(i?.172f:.085f);
            if(i){p.tapLeft+=.87f*w*a;p.tapRight+=.83f*w*b;p.lag+=.31f*(a-b)*w;}
            else {p.orbPulse+=.18f*w*(a+b);if(hand)hand->y-=.41f*w*(a+b);}
        }else if(cue==Keys||cue==Drawer){
            float flinch=step(t/.16f)*step((.43f-t)/.25f);
            p.stretch+=flinch*(i?-.104f:.084f);
            if(i){p.lag+=.29f*flinch;p.tuck+=.2f*flinch;}
            p.roll-=.14f*follow*side*late;
        }else if(cue==Tea){
            p.pitch+=.073f*follow*late;
            p.stretch+=follow*(.064f-.102f*late);
        }else if(cue==Memory){
            p.roll-=follow*glance*side*(i?.18f:.126f);
            p.bend+=follow*glance*side*.042f;
        }
        if(lids.weight>.03f)return;
        float close=cue==Light?1-step((t-.19f)/.25f):cue==Tea||cue==Memory?late:
                    cue==Tune&&i?late:0;
        float high=cue==Keys||cue==Drawer?1-late:0;
        float bow=cue==Tea?.84f:cue==Light?.26f:-.94f;
        lids.weight=w;
        for(auto& eye:lids.eye)
            eye={1-.76f*close+.22f*high,1+.46f*close+.29f*high,bow*close};
    }
};
}
