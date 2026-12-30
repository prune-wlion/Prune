#pragma once
#include "playground.h"
#include "doorway.h"
#include "life.h"

namespace prune::terrain {
enum class Aim { New, Higher, Patrol, Neighbour, Visit, Wait, Leap, Rest, Follow, Look, Home, Hang, Crossing, KeepWatch, Side };
const char* describe(Aim aim);
struct Explorer {
    Aim aim=Aim::Look;
    double delay=0,away=0,scoutAt=0;
    unsigned trips=0,met=0,misses=0;
    struct Seen { Window window;std::uint64_t generation;double at; };
    std::deque<Seen> seen;
    std::vector<std::uint64_t> reachable;
    Window from=0;
    std::uint64_t origin=0,opportunity=0;
    double rescan=0,notice=0,cooldown=0;
    bool dirty=true,surveyed=false,waiting=false;
    unsigned discoveries=0;
    void sense(double dt,const Ride&,const Graph&,int support,Point,const Ability&);
};
// An interruptible locomotion intent uses the existing Life clock, emotional
// needs, random streams and memory. No second personality or wall-clock timer.
struct Exploration {
    Explorer agent[2];
    Doorway doorway[2];
    Ride p{false},z{true};
    Ride& operator[](int i){return i?z:p;}
    Exploration(){agent[0].delay=4.3;agent[1].delay=2.4;}
    void reset(life::Context w);
    void update(double dt,life::Life&, life::Context,const Snapshot&,const Graph&,const Options&,bool quiet=false);
    void choose(int,life::Life&, life::Context,const Snapshot&,const Graph&,const Options&);
};
}
