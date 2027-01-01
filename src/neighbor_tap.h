#pragma once
#include "response_motion.h"

namespace prune::reaction {
// Holding one friend still next to the other offers a single palm tap.
// All distances here are measured from the two actual desktop centres.
// Nothing in this layer writes velocity, position, input or terrain state.
struct NeighborTap {
    float stable=0, age=-1, fade=1, tx=0, ty=0;
    int side=1;
    bool offered=false, byBean=false, withdrawing=false;
    bool visible() const { return age>=0; }
    bool met() const { return visible() && age>=.62f && !withdrawing; }

    void tick(float dt,bool available,bool held,bool settled,bool bean,float dx,float dy,float hp,float hz) {
        if(!held)offered=false;
        if(!available || !(hp>0 && hz>0)) {
            stable=0;age=-1;return;
        }
        const int sign=dx<0?-1:1;
        // Target the lifted outside fold, allowing for the physical orb radius.
        const float x=2*(std::abs(dx)-.666f*hz)/hp-orbRadius;
        const float y=-2*(dy+.147f*hz)/hp;
        const bool withinReach=held&&settled&&x>.86f&&x<1.385f&&y>-.93f&&y<.98f;
        if(!visible()){
            stable=withinReach&&!offered?stable+std::min(dt,.05f):0;
            if(stable<.18f)return;
            side=sign;byBean=bean;offered=true;age=0;fade=1;withdrawing=false;
            tx=x;ty=y;stable=0;
        }
        const bool close=held&&bean==byBean&&sign==side&&x>.74f&&x<1.50f&&y>-1.04f&&y<1.12f;
        if(!close || std::hypot(tx-x,ty-y)>.29f)withdrawing=true;
        if(withdrawing){
            // On a sudden reversal, pull back to the orbit from the last
            // reachable point. Never chase the pointer across the screen.
            fade=std::max(0.f,fade-dt/.24f);
            if(!fade)age=-1;
            return;
        }
        tx=x;ty=y;
        age+=dt;
        if(age>=1.53f)age=-1;
    }

    void shape(bool bean,Pose& pose,OrbPoint& ball) const {
        if(!visible())return;
        const float weight=ease(fade);
        const float glance=arc(age,0,.25f,1.42f)*weight;
        const float touch=arc(age,.53f,.64f,.79f)*weight;
        const float meet=ease((age-.16f)/.44f)*ease((1.17f-age)/.48f)*weight;
        const float grin=arc(age,bean?.65f:.72f,bean?.89f:1.01f,1.53f)*weight;
        const float dir=bean?-side:side;
        pose.yaw+=(.49f*dir-pose.yaw)*glance;
        pose.gazeX+=(dir*.93f-pose.gazeX)*glance;
        pose.gazeY+=((bean?-ty:ty)*.59f-pose.gazeY)*glance;
        pose.eyeWide+=.13f*glance;
        pose.curl+=(-1-pose.curl)*grin;
        pose.eyeOpen+=(.12f-pose.eyeOpen)*grin;
        pose.stretch+=.044f*arc(age,.19f,.39f,.57f)*weight-.057f*touch+.027f*grin;
        if(bean){
            float& lobe=side>0?pose.tapLeft:pose.tapRight;
            lobe+=(1.f-lobe)*meet;
            lobe-=.29f*touch;
            pose.roll-=dir*(.08f*glance-.13f*touch);
            pose.lag+=.19f*arc(age,.65f,.77f,1.04f)*weight;
            return;
        }
        pose.bend+=dir*(.052f*meet-.095f*touch);
        pose.orbPulse-=.13f*touch;
        // Carry the sphere above the crown instead of cutting through
        // the plum or its eyes when it starts on the far side.
        const float high=4*meet*(1-meet);
        const float lift=.4f+.56f*ease((.55f-side*ball.x)/1.25f);
        const float x=side*std::clamp(tx,.82f,1.35f);
        const float y=ty+.16f*arc(age,.28f,.44f,.62f)-.079f*touch;
        reach(ball,x-.52f*pose.sway-pose.bend,y-2*pose.lift-1.25f*pose.stretch,.8f,meet);
        // The transparent pet surface ends 1.9 units above its centre.
        // Flatten the arc for a higher partner, keeping its velocity smooth.
        const float room=1.62f-(ball.y+2*pose.lift+1.25f*pose.stretch);
        const float rise=high*lift;
        if(room>0)ball.y+=room*std::tanh(rise/room);
        ball.z+=.38f*high;
    }
};
}
