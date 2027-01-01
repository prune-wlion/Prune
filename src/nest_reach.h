#pragma once
#include "room_space.h"
#include "world_life.h"

namespace prune::world::reach {
constexpr float pi=3.14159265f;
inline float ease(float t,float a,float b){float u=std::clamp((t-a)/(b-a),0.f,1.f);return u*u*(3-2*u);}
inline float mix(float a,float b,float t){return a+(b-a)*t;}
inline float arc(float u){return 4*u*(1-u);}
inline bool reaching(const Person& p){return p.action==PickUp||p.action==PutAway;}
inline float progress(const Person& p){return p.action==PutAway?1-p.phase:p.phase;}
inline float wall(const Person& p){
    if(!reaching(p)||p.toy<0||toyStorage(p.toy)!=Shelf)return 0;
    float t=progress(p);
    return ease(t,.035f,.155f)*(1-ease(t,.81f,.963f));
}
inline float side(const Person& p){
    return (p.toy==Book||p.toy==Umbrella)?-1.f:1.f;
}
inline float climb(float t){
    float u=ease(t,.13f,.438f)*(1-ease(t,.58f,.854f));
    return u-.25f*std::sin(8*pi*u)/(8*pi);
}
// One absolute path per object, played in reverse on return. First unseat
// it, clear the lip in depth, then turn toward the carrier. Logical Y never
// controls the actor's floor while the hand is above it.
inline void transfer(const State& s,Person& p,int who){
    const float t=progress(p);
    const int slot=p.toy;
    const Point home=toyHome(s,slot);
    const bool high=toyStorage(s,slot)==Shelf;
    float x=home.x,y=home.y+412-s.furniture[toyStorage(s,slot)].y(),z=space::rackDepth(s,slot);
    float load=0;
    const float sign=home.x>p.x?1.f:-1.f;
    if(!who){
        const float grip=ease(t,.325f,.47f);
        const float draw=ease(t,.415f,.67f);
        const float settle=ease(t,.57f,.952f);
        float clear=high?z+33:z-29;
        z=mix(mix(z,clear,draw),p.depth+31,settle);
        x=mix(x,p.x,settle);
        y=mix(y-(high?8:17)*grip,p.worldY-17,settle)-7*arc(settle);
        p.toyAngle=sign*(5*arc(grip)-12*arc(draw)+6*arc(settle));
        load=ease(t,.465f,.84f);
    }else if(high){
        // The skirt takes the object over the lip and holds it at the side
        // of the body facing the room. No independent tentacle mesh.
        const float take=ease(t,.405f,.49f);
        const float pull=ease(t,.46f,.576f);
        const float turn=ease(t,.78f,.97f);
        x=mix(x,p.x+sign*29,pull);
        x=mix(x,p.x,turn);
        y=mix(y-7*take,p.worldY-12,pull);
        y=mix(y,p.worldY-14,turn);
        z=mix(z,p.depth+11,pull);
        z=mix(z,p.depth+31,turn);
        p.toyAngle=sign*(7*arc(take)-10*arc(pull)+5*arc(turn))+3*std::sin(8*pi*climb(t))*pull;
        load=pull;
    }else{
        const float press=ease(t,.28f,.46f);
        const float lift=ease(t,.405f,.58f);
        const float draw=ease(t,.53f,.805f);
        const float settle=ease(t,.74f,.94f);
        x=mix(x,p.x,draw);
        y=mix(y+1.2f*arc(press)-16*lift,p.worldY-14,settle)-4*arc(draw);
        z=mix(z,p.depth+31,draw);
        p.toyAngle=sign*(8*arc(press)-9*arc(draw));
        load=draw;
    }
    p.propY=y;p.propZ=z;p.toyX=x;
    p.toyY=p.y+(y-p.worldY);
    p.toyScale=mix(space::sizeAtRest(slot),1,load);
}
// The orbit is Prune's hand. Undo the vertex shader's squash and shear
// AFTER gaze, floor-contact and touch layers, even when its target is high.
inline void carry(const Person& p,const Pose& b,OrbPoint& h){
    if(p.toy<0||p.toyScale<.01f)return;
    const bool fetch=reaching(p);
    float t=progress(p),weight=fetch?ease(t,.025f,.314f):1;
    if(p.action==SpinTop||p.action==PassTo)
        weight*=1-ease(p.phase,.13f,.22f)*(1-ease(p.phase,.78f,.91f));
    const int store=toyStorage(p.toy);
    float dock=fetch?1-ease(t,.52f,.94f):0.f;
    float y=p.propY-(8.f*p.toyScale+3.f);
    float z=p.propZ+4.f+dock*(store==Shelf?5.f:-10.f);
    float x=p.toyX+(1-dock)*7.f;
    // Reach from the open side of the shelf and turn in last. Without this
    // small detour a long diagonal intersects the shelf below the target.
    float swing=arc(weight);
    float dx=(x-p.x)/27-.52f*b.sway-b.bend;
    float dy=(p.worldY-27-y)/27-2*b.lift-1.25f*b.stretch;
    float dz=(z-p.depth)/27;
    h.x=mix(h.x,dx,weight)-.37f*swing;
    h.y=mix(h.y,dy,weight)+.52f*swing;
    h.z=mix(h.z,dz,weight)+(store==Shelf?.95f:-.38f)*swing;
}
}

