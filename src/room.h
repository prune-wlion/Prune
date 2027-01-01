#pragma once
#include "world_types.h"
#include <memory>
#include <cmath>
#include <algorithm>

namespace prune {
namespace sculpt { struct Mesh; }
namespace world {
// Geometry is in world space with +Y down and +Z towards the opening.
class Room {
    struct Cache;
    std::unique_ptr<Cache> data;
public:
    struct Feedback {
        float x=0,y=0,z=0,drag=0,drop=0,age=1;
        unsigned clicks=0,station=0;
        float c=1,d=0,cy=1,sy=0;
        bool active()const{return age<.78f;}
        float impulse()const{
            return active()?std::sin(21*age)*std::exp(-5.8f*age)*std::min(1.f,(.78f-age)*10):0;
        }
        float influence(float px,float py,float pz,float rad)const{
            float r2=(x-px)*(x-px)+(y-py)*(y-py)+(z-pz)*(z-pz);
            return std::max(0.f,1-r2/(rad*rad));
        }
    } feedback;
    // Pick visible surfaces only, in the current orbit camera.
    bool tap(const State&,float x,float y,const sculpt::Mesh& fixed,const sculpt::Mesh& live,const sculpt::Mesh& front);
    void respond(sculpt::Mesh& live,sculpt::Mesh& front)const;
    Room();
    ~Room();
    void discard();
    // Orbit rendering uses the same meshes in unprojected room coordinates.
    // Both operations replace the supplied scratch mesh.
    void shell(sculpt::Mesh& out,const State& s);
    void model(sculpt::Mesh& out,const State& s,bool foreground);
    Room(const Room&)=delete;
    Room& operator=(const Room&)=delete;
};
}
}

