#pragma once
#include "sculpt.h"
#include "nest_cube.h"
#include "orbit.h"
namespace prune::world {
struct Play {
    const State& s;
    int actor,id;
    float u,w,h,x,y,z;
    Pose& b;
    OrbPoint& hand;
    sculpt::Mesh* mesh;
};
}
