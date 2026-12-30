#pragma once
#include "world_clock.h"
#include "sculpt.h"

namespace prune::world {
// Dock-local fitted DIP. X is measured inward on either side of the screen.
// The centre belongs to the mount, never to the pointer or the wind.
struct VinePull {
    static constexpr float radius=12.9f,margin=17.f,extra=36.f,reach=46.f;
    static constexpr float x=20.f,pin=6.f,limit=26.f*sculpt::pi/180.f;
    float y=216,progress=0,age=0,elapsed=0;
    float leanX=0,leanY=0,rateX=0,rateY=0;
    bool nearEdge=false;
    float tap=0;
    void press(){tap=.50f;}
    float click()const{
        float q=.5f-tap;
        return tap>0?std::sin(26*q)*std::exp(-7*q)*smooth(tap/.095f):0.f;
    }
    // Distances are measured on the clamped rail in DIP. Cursor jitter and
    // pushing past the monitor ends do not count as vertical travel.
    struct Bud {int index=-1;float time=0;};
    Bud buds[6]{};
    int railY=0,released=0;
    unsigned brushed=0;
    float swept=0,threshold=18,direction=0;
    void beginSlide(int y){
        railY=y;released=0;swept=0;threshold=18;
    }
    void slide(int y,float scale){
        float delta=(y-railY)/scale;
        railY=y;
        if(!delta||released>=4)return;
        swept+=std::abs(delta);direction=delta;
    }
    float sprout(int index)const{
        for(auto& bud:buds)if(bud.index==index)return smooth((bud.time-1.55f)/.83f);
        return 1;
    }
    bool grow(float dt){
        bool changed=false;
        for(auto& bud:buds)if(bud.index>=0){
            bud.time+=dt;
            if(bud.time>1.55f)changed=true;
            if(bud.time>2.38f)bud={};
        }
        return changed;
    }
    bool shed=false;
    unsigned opening=0;
    static constexpr float hangTime=.44f;
    float mount=hangTime;
    float growth=1,grasp=0,startX=0,startY=0;
    // One detachment per stroke, including a flick that skips the transition
    // region in a single event. A rejected short tug keeps the foliage.
    bool unfold(float dt,float travel,bool outward){
        if(!shed&&travel>=20&&outward){
            shed=true;++opening;mount=0;
            grasp=turn();startX=leanX;startY=leanY;
            growth=0;return true;
        }
        // Uncurl the dock foliage before the last pixel settles. Reverse
        // the same curve on a rejected return instead of swapping models.
        if(shed){
            float goal=.82f*(1-smooth((travel-1)/29));
            float amount=std::clamp(goal-growth,-dt*5.8f,dt*4.6f);
            growth+=amount;
            if(travel<.55f&&!outward){shed=false;mount=hangTime;}
            if(amount&&mount>=hangTime)return true;
        }
        if(shed&&mount<hangTime){
            mount=std::min(mount+dt,hangTime);return true;
        }
        if(!shed&&growth<1){
            growth=std::min(1.f,growth+dt*2.8f);return true;
        }
        return false;
    }
    bool visible()const{return progress>0;}
    float turn()const{return smooth(progress);}
    float tilt()const{return std::hypot(leanX,leanY);}

    struct Plane {
        sculpt::V right,down,normal;
        bool contains(float dx,float dy)const{
            // Undo the orthographic projection of the two rim axes. Include
            // the hollow middle and a narrow allowance for the bevel.
            if(normal.z<.2f)return false;
            float u=dx*down.y-dy*down.x,v=dy*right.x-dx*right.y;
            float r=(radius+3.1f)*normal.z;
            return u*u+v*v<=r*r;
        }
    };
    Plane plane(float open)const{
        using sculpt::V;
        // Rotate the face normal along the shortest arc. No roll is
        // accumulated when the pointer repeatedly passes over the centre.
        float a=tilt(),t=a*open;
        float u=a>1e-6f?leanX/a:0.f,v=a>1e-6f?leanY/a:0.f;
        float p=std::sin(t),q=1-std::cos(t);
        V right{1-q*u*u,-q*u*v,-p*u};
        V down{-q*u*v,1-q*v*v,-p*v};
        V normal{p*u,p*v,1-q};
        // Folding is a separate rotation about the vertical diameter.
        // Even the first visible frame has a fixed centre.
        float hinge=(1-open)*sculpt::pi*.5f;
        right=right*std::cos(hinge)+normal*std::sin(hinge);
        return {right,down,sculpt::cross(right,down)};
    }
    bool ready()const{return nearEdge&&progress>=.8f;}
    bool hit(float u,float v)const{
        return ready()&&plane(turn()).contains(u-x,v-y);
    }
    float apron(float width)const{
        // The transparent overhang is not drawer travel. The same physical
        // drag always reveals the same amount of room.
        return visible()?extra*(1-smooth((width-gripWidth-13)/39)):0;
    }
    void reset(){progress=leanX=leanY=rateX=rateY=0;nearEdge=false;}
    bool tick(float dt,float u,float v,float height,bool pause){
        y=height*.5f;
        elapsed+=dt;tap=std::max(0.f,tap-dt);
        bool animate=visible();
        if(!pause)age=std::fmod(age+dt,120.f);
        const float slop=nearEdge?8.f:0.f;
        bool hot=u>=0&&u<=reach+slop&&v>=-slop&&v<=height+slop;
        if(hot||animate){
            const float dx=hot?(u-x)/21:0.f,dy=hot?(v-y)/42:0.f;
            float k=limit/std::sqrt(1+dx*dx+dy*dy);
            // Critically damped angular motion in a single bounded cone.
            auto spring=[dt](float& a,float& rate,float target){
                constexpr float w=24;
                float e=a-target,c=rate+w*e,d=std::exp(-w*dt);
                a=target+(e+c*dt)*d;
                rate=(rate-w*c*dt)*d;
            };
            spring(leanX,rateX,dx*k);
            spring(leanY,rateY,dy*k);
            float span=tilt();
            if(span>limit){leanX*=limit/span;leanY*=limit/span;}
        }
        progress=std::clamp(progress+std::min(dt,.036f)*(hot?4.8f:-5.7f),0.f,1.f);
        nearEdge=hot;
        if(!visible())reset();
        if(animate||visible()||(!pause&&elapsed>=.049f)){
            elapsed=0;return true;
        }
        return false;
    }
};
}
