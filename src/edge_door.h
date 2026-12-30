#pragma once
#include "world_types.h"
#include <cmath>

namespace prune::world {
// All channels are angles, not apparent widths. Projection is performed
// once, by the same hinge as the mesh. The slight delay before pull and
// the longer braking interval keep the latch and end stop quiet.
namespace doorMotion {
inline float open(float t){
    t=std::clamp(t,0.f,1.f);
    return t*t*(3-2*t)+.46f*t*t*(1-t)*(1-t);
}
inline float shut(float t){
    t=std::clamp(t,0.f,1.f);
    return 1-t*t*(3-2*t)-.74f*t*t*(1-t)*(1-t);
}
inline float settle(float angle,float dt){
    if(angle<=0)return 0;
    constexpr float pi=3.14159265f;
    float phase=std::acos(2*std::min(angle,1.f)-1);
    return .5f+.5f*std::cos(std::min(pi,phase+dt*pi/.57f));
}
inline float peek(float age,float duration){
    // A small release of pressure after pushing, clear before withdrawal.
    const float t=duration-age;
    return open((age-.30f)/.68f)*(1-.058f*open((age-.98f)/.55f))*
           shut((.88f-t)/.61f);
}
}

// The trim is a tube of radius 6 around a 114-unit opening. The leaf fits
// inside that tube, above the threshold. Sill coordinates (8 or 424) are
// still the camera transfer point, independent of the inset hinge.
struct RoomDoor {
    static constexpr float turn=1.46f,width=98.f,rise=130.f,bottom=407.f;
    static constexpr float hingeZ=36-width*.5f;
    static constexpr float knobY=bottom-48*rise/141;
    float dir,hingeX;
    explicit RoomDoor(float sill):dir(sill>216?-1.f:1.f),hingeX(sill+9*dir){}
    // Local contact coordinates in the original sculpt's units.
    Point point(float swing,float along,float face)const{
        float a=swing*turn,sn=std::sin(a),cs=std::cos(a);
        return {hingeX+dir*(along*sn+face*cs)*width/114,
                hingeZ+(along*cs-face*sn)*width/114};
    }
    Point knob(float swing,float wrap=0)const{
        float t=wrap*3.14159265f;
        return point(swing,97+31*std::sin(t),-7*std::cos(t));
    }
};

// The close-up observes the rigid door from a point opposite the hinge.
// This lens belongs to the camera only, never to the key-light pass.
struct DoorLens {
    static constexpr float focalSpans=10.8f;
    float x=0,y=0,z=0,span=0;
    float invFocus() const { return span>0 ? 1/(focalSpans*span) : 0; }
    Point project(float px,float py,float pz) const {
        const float w=1-(pz-z)*invFocus();
        return {x+(px-x)/w,y+(py-y)/w};
    }
};

// One physical hinge shared by the rendered leaf, the two contact points
// and the desktop actors. Distances here are pixels, measured into the work
// area from the hinge. Only the mesh builder converts to room coordinates.
struct EdgeDoor {
    // Leave the open plank a little oblique. A face-on stop hid the
    // depth of the turn and made a fully open leaf look like a closed one.
    static constexpr float turn=1.18f;
    float edge=0,base=0,out=1,span=0,rise=0;
    static EdgeDoor make(bool left,float hinge,float bottom,float height,bool zy,float viewport){
        return {hinge,bottom,left?1.f:-1.f,
            std::min((zy?1.49f:1.22f)*height,viewport*.993f),
            std::min(1.35f*height,viewport*.91f)};
    }
    float x(float into)const{return edge+out*into;}
    // The porch uses a separate view from the room. Project about the
    // fixed hinge at mid-height. Relative depth is measured in spans
    // towards the viewer. Use this lens for geometry AND contacts.
    static float lens(float depth){return 1.f/(1-depth/DoorLens::focalSpans);}
    float tip(float swing)const{
        return span*std::sin(turn*swing)*lens(std::cos(turn*swing));
    }
    // A fixed socket on the INSIDE of the panel. At turn=0 the skirt
    // still grips the free rim. At turn=1 its whole underside faces the
    // inner plank. The lever never changes during the return swing.
    Point passenger(float swing,float turn,float h)const{
        const float a=turn*3.14159265f,theta=swing*EdgeDoor::turn;
        const float transfer=doorMotion::open((turn-.54f)/.46f);
        const float along=span*(1-.33f*transfer);
        const float radius=h*(.48f+.027f*transfer);
        const float normal=theta-a;
        const float depth=(along*std::cos(theta)-radius*std::sin(normal))/span;
        const float mag=lens(depth);
        return {(along*std::sin(theta)+radius*std::cos(normal))*mag,
                base-.5f*rise+(.5f*rise-h*(.615f+.045f*transfer+.08f*std::sin(a)))*mag};
    }
    Point knob(float swing)const{
        // The viewer-facing knob is seven model units in front of the plank.
        float theta=turn*swing;
        float s=std::sin(theta),c=std::cos(theta);
        float k=lens((97*c+7*s)/114);
        return {x(span*(97*s-7*c)*k/114),base-rise*.5f+rise*(.5f-48.f/141)*k};
    }
};
}
