#pragma once
#include "motion.h"
#include <algorithm>
#include <cmath>
namespace prune::detail {
// A fixed time interval on both sides of a key, never a previous render frame.
// Prediction leads with the eyes. The shoulder line settles after contact.
// Do not change root, projected grip, tilt, wall orientation or floor height.
inline void phrase(Pose& p,const Pose& before,const Pose& next,bool zy,float w){
    if(w<=0)return;
    float side=std::tanh(std::remainder(next.yaw-before.yaw,6.2831853f)*1.53f
                          +(next.bend-before.bend)*4.3f);
    float change=std::tanh((next.stretch-before.stretch)*7.8f);
    float air=std::tanh((next.lift-before.lift)*4);
    float sight=std::clamp((p.eyeOpen-.16f)*1.27f,0.f,1.f);
    float focus=.5f*std::abs(side)+.35f*std::abs(air)+.36f*std::abs(change);
    auto gaze=[&](float& q,float to,float lead){
        float target=std::clamp(q+.49f*(to-q)+lead,-1.f,1.f);
        q+=w*sight*(target-q);
    };
    gaze(p.gazeX,next.gazeX,.26f*side);
    gaze(p.gazeY,next.gazeY,.21f*air+.13f*change);
    float lids=(next.eyeOpen-before.eyeOpen);
    p.eyeWide+=w*(.076f*focus+.049f*std::max(0.f,-lids));
    p.eyeOpen+=w*sight*(.046f*change+.032f*air-.036f*std::abs(side));
    if(zy){
        // The planted fold resists the twist. The free edge catches up.
        float catchUp=.29f*(before.tapLeft+before.tapRight-p.tapLeft-p.tapRight);
        p.lag+=w*(-.16f*std::abs(side)-.28f*change+catchUp)*(1-std::min(1.f,std::abs(p.lag)));
    }else{
        // A small squeeze of the single orbiting hand; no radial slip on props.
        p.orbPulse+=w*(.056f*focus-.03f*change);
    }
}
}
