#pragma once
#include "model.h"
#include <algorithm>
#include <cmath>
namespace prune {
struct OrbPoint {
    float x=orbX, y=orbY, z=orbZ;
    bool inView() const { return z>0 || std::abs(x)>.90f; }
};

// Tilt the orbit up over the eyes on the near side and down behind the back.
// The ball keeps its own depth, so partial occlusion needs no opacity trick.
struct Orbit {
    float phase=0, speed=.72f;
    static OrbPoint at(float t) {
        const float c=std::cos(t),s=std::sin(t);
        return {orbX*c,orbY-.335f+.335f*c+.415f*s,orbZ*c+1.26f*s};
    }
    OrbPoint point() const { return at(phase); }
    void tick(float dt,bool sleep,bool play) {
        float target=sleep?.115f:play?1.1f:.72f;
        speed+=(target-speed)*(1-std::exp(-(sleep?1.35f:3.4f)*dt));
        phase=std::fmod(phase+speed*dt,6.2831853f);
    }
};
}
