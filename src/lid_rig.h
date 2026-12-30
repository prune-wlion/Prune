#pragma once
#include "motion.h"
#include <algorithm>
#include <cmath>

namespace prune {
// Each cap is parameterized in its own unit disc. Morph the boundary on
// the body BEFORE solving for surface depth, also at steep view angles.
struct Lid {
    float h=1, w=1, bow=0, slant=0, rise=0, lid=0, pinch=0;
};
struct FaceRig {
    Lid eye[2]{};
    float weight=0, spacing=0;
    // At the smallest desktop sizes a compressed closed eye can fall
    // entirely between pixel centres. Keep a continuous, readable stroke.
    void fit(float pixels,const Pose& p){
        if(weight<=0||pixels<=0)return;
        float h=std::max(23.f,pixels*(1+p.stretch));
        float stroke=std::min(.38f,1.52f/(.16f*h));
        for(auto& l:eye)l.h=std::max(l.h,stroke);
        spacing+=.011f*std::clamp((50-pixels)/18.f,0.f,1.f);
    }
    void deform(bool zy,int e,float u,float v,const Pose& p,float& x,float& y) const {
        const Lid& l=eye[e];
        const float side=e?1.f:-1.f;
        float arc=std::abs(l.bow);
        float t=u*(1+.34f*arc*(1-u*u));
        float X=side*((zy?.318f:.205f)+spacing)+p.gazeX*(zy?.053f:.047f)+.102f*l.w*t;
        // Upper or lower lid can flatten independently. Rounded chevrons
        // use a softened absolute value, keeping a continuous centre seam.
        float a=t*t, ridge=std::sqrt(a+.016f)-.42f;
        float centre=(zy?.061f:.161f)+p.gazeY*(zy?.042f:.037f)+l.rise;
        float Y=centre+.16f*l.h*(v*(1+.19f*a*arc)+l.lid*(a-.34f))
                +.106f*(l.slant*t+l.bow*(a-.34f)+l.pinch*ridge);
        x+=weight*(X-x);
        y+=weight*(Y-y);
    }
};
}
