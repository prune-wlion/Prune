#pragma once
#include "motion.h"
#include "orbit.h"
#include "sculpt.h"

#include <array>
#include <random>

namespace prune::terrain { class Graph; }
namespace prune::platform {
// Each score names four beats. In a duet each actor has its own score.
// The prop path is independent of the gestures and has actual handoffs.
enum Cast {Plum, Bean, Together, FocusP, FocusZ, BreakP, BreakZ, WatchP, WatchZ, Groups};
struct Score {
    const char *title, *plum, *bean;
    char path;
};
struct Set {
    const char* object;
    // solos, two duets, then one pair for a clock (rows 0..8).
    Score scores[6];
};
int setCount();
int count(int group);
const Score& score(int group,int index);
const Set& kit(int group,int index);
int participants(int group);

struct Seat {
    float x=0,floor=0,h=0,left=0,right=0;
    uintptr_t support=0;
    bool ready=false;
};
struct Bar {
    float left=0,right=0,bottom=0,progress=0;
    int kind=0; // 1 focus, 2 rest countdown, 3 stopwatch
};
struct Stage {
    Seat seat[2];
    Bar bar[2];
    bool enabled=false;
    const terrain::Graph* geometry=nullptr; // examined synchronously only
};
struct Frame {
    Pose pose[2]{};
    float weight=0;
    // Pixel centre of the object, and surface contact on the clock.
    float x=0,y=0,unit=1,radius=0,angle=0,press=0,spin=0,t=0,floor=0;
    float contact=0,strength=0,handX=0,handY=0,headroom=1;
    int side=1,bar=-1,object=0;
    void apply(int actor,Pose&,OrbPoint&) const;
    void fitOrb(const Pose&,OrbPoint&) const;
    void model(sculpt::Mesh&) const;
};
struct Play {
    int group=0,index=0,side=1,clock=-1;
    float length=4;
    bool across=false;
    float slip=0,wind=0;
    struct Toss { float x=0,y=0,dx=0,dy=0; bool launched=false; } toss{};
    Frame sample(const Stage&,float t,float fade=1) const;
};
struct Director {
    explicit Director(unsigned seed=std::random_device{}()) : rng(seed) {}
    void tick(float dt,const Stage&);
    int mask()const { return active?(loose?observers:participants(play.group)):0; }
    bool playing(int actor)const {return mask()&(1<<actor);}
    bool active=false;
    Play play{};
    Frame frame{};
    bool loose=false;
    int recoverAt=-1; // consumed on this frame only, revalidated in App
    unsigned missed=0,caught=0;
private:
    std::mt19937 rng;
    struct Bag {std::array<int,200> ids{};int left=0,prev=-1;};
    std::array<Bag,Groups> bag{};
    int draw(int,bool nearEdge);
    Stage last{};
    float idle[2]{},time=0,fade=1,cooldown=0,timerWait=0;
    bool stopping=false;
    int observers=0;
    float platformV=0,drift=0,spinV=0,releaseV=0,fallV=0,air=0,rest=0;
    uintptr_t restingOn=0;
    bool resting=false;
    void scatter(float,const Stage&);
    void finish(float seconds);
};
}
