#pragma once
#include "side_nest.h"
#include "exploration.h"
namespace prune::world {
struct Journey {
    enum Step { Stand, WalkFloor, WalkOut, WalkIn, WalkLoft, Descend, Pull, Crouch, Leap, Grip, Climb, Mantle, Settle,
                CloseLeaf, OpenLeaf, HopOut, SlideDown, Land, Unlatch };
    float t=0,total=0,scale=1,fromX=0,fromY=0,startH=0;
    int lastX=0,goal=0;
    Step stage=Stand;
    bool raise=false,dropped=false,limited=false,recall=false;
    Point portal{},takeoff{};
    Point approachGate{};
    bool hasGoal=false,queued=false;
    static constexpr float heldOpen=.184f;
    float courtesy=0; // actual door fraction, also carried across the handoff
    float opening(float raw)const{
        // The closing polynomial can round a little past the latch.
        return std::clamp(raw+(1-raw)*courtesy,courtesy,1.f);
    }
    void holdForFollower(bool ready,float dt){
        float goal=ready?heldOpen:0.f;
        courtesy+=(goal-courtesy)*(1-std::exp(-dt*(ready?9:19)));
        if(courtesy<.0001f)courtesy=0;
    }
    terrain::Window ledge=0;
    std::uint64_t generation=0;
    float landingX=0,landingY=door.y,landingDepth=0,gait=0,stride=0,speed=0;
    float startDepth=0,roll=0;
    float swing=0,charge=0,cling=0;
    bool handOut=false;
    Point hand{};
    EdgeDoor leaf;
    bool atEdge()const{return leaf.span>0;}
    float wrap=0,mount=0;
    float anchor=0;
    float airborne=0;
    float orbitMix=0;
    void reset(){*this=Journey{};}
};
struct Transit {
    Journey route[2];
    double blockedUntil[2]{};
    // Entering spans both HWNDs. The room owns the final steps, before
    // indoor AI can claim this pet. Each frame has exactly one renderer.
    static bool onThreshold(const Person& p){return p.site==Entering&&p.action==-1;}
    static bool home(const Person& p){return p.site==Inside||p.site==Leaving||onThreshold(p);}
    static bool crossing(const Person& p){return p.site==Returning||(p.site==Entering&&!onThreshold(p));}
    static int target(int i,Monitor primary,const Nest& n,int h);
    void advance(int i,State&,Nest&,float dt,Placement&,int dip,Monitor primary,
                 terrain::Ride&,const terrain::Snapshot&,const terrain::Graph&,const terrain::Options&);
    void pose(int i,const State&,Pose&,OrbPoint&)const;
};
}
