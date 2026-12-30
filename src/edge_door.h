#pragma once
#include "world_types.h"
#include <cmath>

namespace prune::world {
// One physical hinge shared by the rendered leaf, the two contact points
// and the desktop actors. Distances here are pixels, measured into the work
// area from the hinge. Only the mesh builder converts to room coordinates.
struct EdgeDoor {
    static constexpr float turn=1.36f;
    float edge=0,base=0,out=1,span=0,rise=0;
    static EdgeDoor make(bool left,float hinge,float bottom,float height,bool zy,float viewport){
        return {hinge,bottom,left?1.f:-1.f,
            std::min((zy?1.49f:1.22f)*height,viewport*.993f),
            std::min(1.4f*height,viewport*.94f)};
    }
    float x(float into)const{return edge+out*into;}
    float tip(float swing)const{return span*std::sin(turn*swing);}
    Point knob(float swing)const{
        // The viewer-facing knob is seven model units in front of the plank.
        float theta=turn*swing;
        return {x(span*(97*std::sin(theta)-7*std::cos(theta))/114.f),base-rise*48/141};
    }
};
}
