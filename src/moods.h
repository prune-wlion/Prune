#pragma once
#include "bean_motion.h"
#include <algorithm>
#include <cmath>

namespace prune {

// A short expression on a stationary actor. Face numbers match the portraits
// used by zy. The regular sleep state, its timer and wake requests stay separate.
struct Moods {
    static float duration(bool little,int id) {
        constexpr float seconds[][2]={
            {3.30f,3.66f}, {2.45f,2.78f}, {3.27f,3.54f}, {3.38f,3.92f},
            {3.64f,4.12f}, {4.46f,4.90f}, {2.16f,2.37f}, {3.68f,4.07f},
            {3.14f,3.78f}, {4.02f,4.45f}
        };
        return valid(id)?seconds[id][little?1:0]:0.f;
    }

    static Pose sample(bool little,int id,float seconds,int sign) {
        if(!valid(id)||!std::isfinite(seconds))return {};
        const float length=duration(little,id),u=seconds/length;
        if(u<=0||u>=1)return {};
        const float side=sign<0?-1.f:1.f;
        Pose p=little?BeanMotion::portrait(id):plum(id);
        float amount=window(u,0,.19f,.78f,1);
        const float breath=std::sin(6.2831853f*u);
        const auto blink=[&](float at,float width=1.f) {
            // Eyelids close a little faster than they open. Time in seconds
            // keeps a blink the same length in a long or short expression.
            float b=window((seconds-at*length)/width,-.108f,0,.031f,.17f);
            p.eyeOpen+=(.17f-p.eyeOpen)*b;
            p.eyeWide+=(1.12f-p.eyeWide)*b;
            p.curl+=(.58f-p.curl)*b;
        };
        switch(id) {
        case BeanMotion::Idle: {
            // A quiet look to one side, then a much shorter glance back.
            const float look=window(u,.05f,.14f,.36f,.48f)-.55f*arc(u,.56f,.67f,.78f);
            const float follow=window(u,.11f,.25f,.41f,.55f)-.46f*arc(u,.64f,.72f,.88f);
            p.gazeX=.73f*look;
            p.gazeY=.19f*breath;
            p.yaw=(little?.134f:.167f)*follow;
            p.pitch=.022f*breath;
            p.roll=-.036f*follow;
            p.stretch=.012f*breath;
            blink(.55f);
            if(little)blink(.63f,.84f);
            else p.orbRadius=.044f*follow;
            break;
        }
        case BeanMotion::Joy: {
            // The plum laughs in two beats. The bean answers with a ripple
            // across its own short lobes, supported by the middle folds.
            const float a=arc(u,.13f,.23f,.34f),b=arc(u,.38f,.46f,.60f);
            const float inhale=arc(u,.24f,.34f,.44f)+.74f*arc(u,.48f,.62f,.78f);
            p.stretch+=.025f*inhale-(little?.075f:.094f)*(a+.77f*b);
            p.pitch+=.033f*inhale-.043f*(a+b);
            p.roll+=(little?.067f:.098f)*(a-b);
            p.gazeY=.30f*inhale;
            p.eyeOpen+=.028f*inhale;
            if(little) {
                p.tapLeft=.61f*arc(u,.18f,.31f,.44f);
                p.tapRight=.57f*arc(u,.46f,.58f,.74f);
                p.lag=.33f*(a+b)-.23f*inhale;
            } else {
                p.orbPulse=.098f*(a+b);
                p.orbRadius=.076f*inhale;
            }
            break;
        }
        case BeanMotion::Curious: {
            // Eyes discover something high up before the head catches up.
            const float point=window(u,.01f,.11f,.57f,.71f);
            const float lean=window(u,.17f,.32f,.55f,.73f);
            const float back=arc(u,.64f,.79f,.97f);
            p.gazeX+=.56f*point-.62f*back;
            p.gazeY+=.37f*point-.24f*back;
            p.pitch+=.043f*lean-.053f*back;
            p.roll+=-.028f*lean+(little?.146f:.221f)*back;
            p.yaw+=.21f*lean-.24f*back;
            p.bend+=.021f*lean-.036f*back;
            p.stretch+=.024f*lean-.022f*back;
            blink(.63f,.86f);
            break;
        }
        case BeanMotion::Listening: {
            const float turn=window(u,.04f,.22f,.58f,.81f);
            const float yes=arc(u,.51f,.60f,.70f)+.62f*arc(u,.70f,.77f,.88f);
            p.yaw-=.136f*turn;
            p.gazeX=-.69f*window(u,.01f,.13f,.51f,.65f);
            p.gazeY+=.15f*turn-.33f*yes;
            p.pitch-=.079f*yes;
            p.stretch-=.052f*yes;
            p.bend-=.018f*turn;
            p.roll+=.058f*turn;
            p.eyeOpen-=.17f*yes;
            if(little)p.lag=.36f*yes;
            blink(.59f,.95f);
            break;
        }
        case BeanMotion::Focused: {
            // Read two short lines. Keep the eyes symmetric and unrotated.
            const float scan=window(u,.13f,.38f,.41f,.45f)+window(u,.48f,.74f,.77f,.84f);
            p.gazeX=.92f*scan-.46f;
            p.gazeY-=.21f*smooth(u,.39f,.52f);
            p.pitch-=.034f*smooth(u,.42f,.60f);
            p.stretch-=.013f*smooth(u,.17f,.60f);
            p.eyeOpen-=.047f*scan;
            if(!little)p.orbRadius=-.075f;
            blink(.795f,.86f);
            break;
        }
        case BeanMotion::Sleeping: {
            // Nod off, take a breath, and catch oneself before the next nod.
            amount=window(u,.08f,.31f,.70f,.86f);
            const float nod=arc(u,.04f,.21f,.36f),wake=arc(u,.74f,.86f,.94f);
            const float snooze=window(u,.26f,.38f,.65f,.78f);
            p.pitch-=.097f*nod+.015f*breath;
            p.roll+=.052f*nod+.017f*snooze;
            p.stretch+=.019f*std::sin(12.57f*u)*snooze;
            p.gazeY-=.37f*nod;
            if(little)p.lag=.24f*nod;
            else p.orbRadius=-.073f*snooze;
            p=weight(p,amount);
            p.stretch+=.042f*wake;
            p.pitch+=.067f*wake;
            p.eyeOpen+=.15f*wake;
            p.gazeY+=.26f*wake;
            blink(.905f,.80f);
            amount=1;
            break;
        }
        case BeanMotion::Surprise: {
            amount=window(u,0,.105f,.53f,.92f);
            const float jerk=arc(u,.02f,.14f,.34f);
            const float doubt=window(u,.33f,.42f,.53f,.60f);
            p.stretch+=.035f*jerk-.06f*arc(u,.22f,.34f,.46f);
            p.pitch+=.057f*jerk-.039f*doubt;
            p.bend-=.045f*jerk;
            p.gazeX=.67f*doubt-.59f*arc(u,.54f,.71f,.91f);
            p.yaw+=.18f*arc(u,.39f,.54f,.70f);
            p.gazeY+=.41f*jerk;
            p.eyeOpen-=.088f*doubt;
            if(little)p.lag=-.47f*jerk+.22f*doubt;
            else p.orbPulse=.11f*jerk;
            blink(.635f,.76f);
            blink(.773f,.84f);
            break;
        }
        case BeanMotion::Tired: {
            const float droop=arc(u,.16f,.39f,.49f)+arc(u,.51f,.74f,.88f);
            const float catchUp=arc(u,.43f,.51f,.62f);
            p.pitch+=-.069f*droop+.058f*catchUp;
            p.stretch+=-.031f*droop+.044f*catchUp;
            p.roll+=.05f*droop;
            p.gazeY+=-.32f*droop+.35f*catchUp;
            p.eyeOpen+=-.21f*droop+.26f*catchUp;
            p.curl+=.22f*droop;
            blink(.744f,1.55f);
            break;
        }
        case BeanMotion::Shy: {
            // One furtive peek before turning away a second time.
            const float sneak=window(u,.30f,.43f,.53f,.61f);
            const float caught=arc(u,.54f,.65f,.80f);
            p.gazeX-=1.23f*sneak;
            p.yaw+=-.156f*arc(u,.34f,.52f,.64f)+.12f*caught;
            p.gazeY+=.55f*sneak;
            p.pitch+=.063f*sneak-.036f*caught;
            p.eyeOpen+=.24f*sneak;
            p.stretch-=.041f*caught;
            p.bend-=.034f*caught;
            if(little)p.tuck=.077f*caught;
            blink(.61f,1.23f);
            break;
        }
        case BeanMotion::Relaxed: {
            const float inhale=arc(u,.03f,.31f,.63f);
            const float exhale=arc(u,.35f,.66f,.94f);
            amount=window(u,0,.26f,.68f,.96f);
            p.pitch+=.075f*inhale-.025f*exhale;
            p.stretch+=.047f*inhale-.057f*exhale;
            p.gazeY+=.27f*inhale;
            p.roll+=.059f*breath;
            p.curl+=.14f*exhale;
            if(little)p.lag=-.20f*inhale+.18f*exhale;
            else p.orbRadius=.071f*inhale-.033f*exhale;
            break;
        }
        }
        p.roll*=side;
        p.yaw*=side;
        p.gazeX*=side;
        p.bend*=side;
        if(side<0)std::swap(p.tapLeft,p.tapRight);
        return weight(p,amount);
    }

private:
    static bool valid(int id) {return id>=BeanMotion::Idle&&id<=BeanMotion::Relaxed;}
    static float smooth(float u,float a,float b) {
        float x=std::clamp((u-a)/(b-a),0.f,1.f);
        return x*x*(3-2*x);
    }
    static float window(float u,float a,float b,float c,float d) {
        return smooth(u,a,b)*(1-smooth(u,c,d));
    }
    static float arc(float u,float a,float b,float c) {return window(u,a,b,b,c);}
    static Pose weight(Pose p,float k) {
        for(auto part:{&Pose::stretch,&Pose::bend,&Pose::pitch,&Pose::roll,&Pose::yaw,
                       &Pose::gazeX,&Pose::gazeY,&Pose::curl,&Pose::lag,&Pose::tuck,
                       &Pose::tapLeft,&Pose::tapRight,&Pose::orbPulse,&Pose::orbRadius})
            p.*part*=k;
        p.eyeOpen=1+k*(p.eyeOpen-1);
        p.eyeWide=1+k*(p.eyeWide-1);
        return p;
    }
    static Pose plum(int id) {
        Pose p;
        switch(id) {
        case BeanMotion::Joy:
            p.eyeOpen=.185f;p.eyeWide=1.17f;p.curl=-1;p.pitch=.079f;p.stretch=.031f;
            break;
        case BeanMotion::Curious:
            p.eyeOpen=1.16f;p.eyeWide=1.08f;p.gazeX=.19f;p.gazeY=.21f;
            p.pitch=.064f;p.roll=-.149f;p.bend=.029f;p.stretch=.03f;
            break;
        case BeanMotion::Listening:
            p.pitch=-.078f;p.stretch=.028f;p.bend=-.023f;
            p.eyeOpen=1.045f;p.gazeY=.21f;p.yaw=-.122f;p.roll=.046f;
            break;
        case BeanMotion::Focused:
            p.eyeOpen=.55f;p.eyeWide=1.035f;p.pitch=-.059f;p.gazeY=-.19f;
            break;
        case BeanMotion::Sleeping:
            p.eyeOpen=.19f;p.eyeWide=1.14f;p.curl=1;
            p.stretch=-.119f;p.pitch=-.015f;p.gazeY=.16f;
            break;
        case BeanMotion::Surprise:
            p.eyeOpen=1.35f;p.eyeWide=1.22f;p.stretch=.078f;
            p.pitch=.079f;p.gazeY=.18f;p.roll=.062f;
            break;
        case BeanMotion::Tired:
            p.eyeOpen=.445f;p.eyeWide=1.08f;p.curl=.13f;
            p.stretch=-.059f;p.pitch=-.074f;p.roll=.058f;p.gazeY=-.31f;
            break;
        case BeanMotion::Shy:
            p.eyeOpen=.62f;p.eyeWide=.91f;p.gazeX=.49f;p.gazeY=-.48f;
            p.stretch=-.081f;p.pitch=-.128f;p.roll=.115f;p.yaw=.37f;
            break;
        case BeanMotion::Relaxed:
            p.eyeOpen=.20f;p.eyeWide=1.16f;p.curl=.69f;
            p.stretch=.019f;p.pitch=.072f;p.roll=-.063f;
            break;
        }
        return p;
    }
};

} // namespace prune
