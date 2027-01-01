#pragma once
#include "motion.h"
#include "orbit.h"
#include <cstdint>

namespace prune::life {struct Life;}

namespace prune::slumber {
// These are visual variations of the existing nap. They never start a nap,
// consume the behaviour RNG or change how long either character sleeps.
enum Style : unsigned char {
    Classic,
    ChinRest, SidePocket, Stargazer, FaceDown, Headstand, BackCurl,
    WatchHand, FruitLoaf, LongReach, RollOver,
    Fan, Cheek, OnSide, TentUp, Muffle, Pancake, NestEgg, Slump, Starfish, Curl,
    Foreheads, Bookends, Spoons, Cradle, Crook, Pinky, Snuggled, Arch,
    TouchPad, Shoulder, Burrow, Rocking, Shelter, Cloud, Lullaby, Upside,
    Somersault, Moon, Squeeze, Canopy, Count
};
constexpr int soloCount=Fan-ChinRest, pairCount=Count-Foreheads;
static_assert(soloCount==Foreheads-Fan && soloCount>=10 && pairCount>=20);

struct Album {
    // One bag per cast. Independent solo naps cannot use up pair positions.
    struct Bag {std::uint32_t used=0;Style last=Classic;};
    Bag bag[3]{};
    float quiet[2]{},cheer[2]{},tired[2]{},company[2]{},curious[2]{};
    float affection=0;
    bool dark=false,orb=true,recallCatch=false;
    unsigned random=0;
    void conditions(const life::Life&,int hour,bool green);
    Style draw(int group);
};

// A performance uses both actors' clocks even if the renderer samples them
// separately. Geometry is in fractions of a standing height except for
// the orbital hand, which uses the native model units from orbit.h.
// Support envelope in standing heights, before the actor window offset.
// A soft seat can envelop the lowest 7% of the silhouette.
struct Bearing {
    float bottom=0,left=1,right=-1,mid=0;
};
Bearing bearing(const Pose&,bool little);
void keepSeat(Pose& pose,const Pose& previous,bool little,float height);
struct Duet {
    Pose p,z;
    OrbPoint hand;
    float reach=0;
};
struct Stage {
    float h=100,k=82,apart=116; // physical heights and centre gap
    float pRise=0,zRise=0;    // any riser under a smaller sleeper
    bool room=false,recallCatch=false;
    unsigned dreamSeed=0;
};
void separate(Pose& p,Pose& z,int side,const Stage&,float weight);
Duet sample(Style,float seconds,float leaving,int side,const Stage&);
void blend(Pose& base,const Pose& target,float weight);
void guide(OrbPoint& ball,const OrbPoint& hand,float amount);
void clearHand(OrbPoint& ball,const Pose& pose,float weight);

struct Loft {
    Album album;
    Style solo[2]{},pair=Classic;
    OrbPoint hand{};
    float reach=0;
    void choose(const life::Life&,int hour,int actor,bool together);
    void settle(Pose&,int actor,float seconds,float left,float otherAge,float otherLeft,
                int side,float apart,float weight);
};
}
