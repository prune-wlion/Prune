#pragma once
#include "playground.h"
#include "doorway.h"
#include "life.h"

namespace prune::terrain {
enum class Aim { New, Higher, Patrol, Neighbour, Visit, Wait, Leap, Rest, Follow, Look, Home, Hang, Crossing, KeepWatch, Side,
                 FeelRail, ClingSeam, Balance, VisitCard, ClimbCard, VisitPopup };
const char* describe(Aim aim);
struct Explorer {
    Aim aim=Aim::Look;
    double delay=0,away=0,scoutAt=0;
    double gripLoad=0; // recovers only on a supported seat or after letting go
    unsigned trips=0,met=0,misses=0;
    struct Seen { Window window;std::uint64_t generation;double at; };
    std::deque<Seen> seen,felt;
    std::vector<std::uint64_t> reachable;
    struct Exit {
        Window owner; std::uint64_t token; Kind kind; Move how;
        bool operator==(const Exit& b)const{
            return owner==b.owner&&token==b.token&&kind==b.kind&&how==b.how;
        }
    };
    std::vector<Exit> paths;
    Move connection=Move::Jump;
    Kind targetKind=Kind::Shelf;
    Window from=0;
    struct Surveyed {Window owner;std::uint64_t generation;Kind kind;Point a,b;};
    std::vector<Surveyed> rejected;
    std::uint64_t startingAt=0;
    int startDisplay=-1;
    unsigned checked=0;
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
    struct Passage {
        enum Phase { None, Call, Following, Below } phase=None;
        Window host=0;
        int leader=0;
        std::uint64_t source=0,destination=0;
        double age=0,cooldown=0;
        unsigned calls=0,joined=0,declined=0,broken=0;
    } pass;
    Ride& operator[](int i){return i?z:p;}
    Exploration(){agent[0].delay=4.3;agent[1].delay=2.4;}
    void reset(life::Context w);
    void update(double dt,life::Life&, life::Context,const Snapshot&,const Graph&,const Options&,bool quiet=false);
    void choose(int,life::Life&, life::Context,const Snapshot&,const Graph&,const Options&);
    void retrieve(life::Life&,life::Context,const Snapshot&,const Graph&,const Options&,int,double,unsigned);
    void relay(double dt,life::Life&,life::Context,const Snapshot&,const Graph&,const Options&,bool active);
};
}
