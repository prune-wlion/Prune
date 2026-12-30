#pragma once
#include "terrain_graph.h"
#include "placement.h"
#include "motion.h"
#include "orbit.h"
#include <array>

namespace prune::terrain {
// Coordinates stored in a route are points of contact. Positions in Placement
// and the rigid-body solver are centres. A pin follows its own HWND generation,
// never an index into a transient Z-ordered vector.
struct Pin {
    Window owner=0;
    std::uint64_t generation=0;
    Kind kind=Kind::Floor;
    Point point;
    Box bounds;
    int display=0;
};
struct Ride {
    explicit Ride(bool little=false):zy(little){}
    const bool zy;
    Pin foot,goal;
    int surface=-1;
    bool bound=false,freefall=false,arrived=false,reroute=false;
    std::vector<Step> path;
    size_t cursor=0;
    double pace=0,elapsed=0,hold=0,look=0,age=0,turn=0,tilt=0,rollDistance=0;
    double vx=0,vy=0,carryX=0,carryY=0,x=0,y=0,g=0,hit=0;
    double changeTime=1,retry=0,airTime=0;
    int h=0;
    // A rescue keeps a generation-scoped *contact*, never a cached
    // index. During the catch the body is still unavailable to Little Lives.
    struct Grip {
        Pin pin;
        Point offset,speed;
        double elapsed=0,duration=0,startTurn=0;
    } grip;
    double alert=0,brace=0,balance=0,swaySpeed=0,watch=0,peerX=0;
    double slide=0;
    Point handAt;
    bool escaping=false;
    unsigned saves=0,retreats=0,replans=0,pushes=0,transfers=0;
    void hand(OrbPoint& orb)const;
    std::string reason="任务栏";
    unsigned landings=0,failures=0,legs[5]{};
    bool routing()const{return cursor<path.size();}
    bool flight()const;
    int move()const{return freefall?4:routing()?int(path[cursor].move):5;}
    bool gripping()const{return bound&&!freefall&&(!horizontal(foot.kind)||move()==2);}
    Ability ability(const Placement&,const Options&,double energy=1)const;
    void cancel(Placement&);
    void stop();
    void release(const char* why);
    // Leave a 3-D threshold and hand velocity to the desktop solver.
    void depart(Placement&,Point start,int height,int direction,const Graph&,const Snapshot&,const Options&);
    bool place(Placement&,const Snapshot&,const Graph&,int index,Point);
    bool route(Placement&,const Snapshot&,const Graph&,int index,Point,const Options&,double energy=1);
    void refresh(Placement&,const Snapshot&,const Graph&,const Options&,const Graph* previous=nullptr,double supportDt=0,bool allowRetreat=true);
    void tick(double dt,Placement&,const Snapshot&,const Graph&,const Options&);
    void catchShelf(Placement&,double oldX,double oldY,const Snapshot&,const Graph&,const Options&);
    void shape(Pose&,double stride,double gait)const;
    int support(const Placement&,const Graph&)const;
private:
    void advance(double,Placement&,const Snapshot&,const Graph&,const Options&);
    void attach(int,Point,const Snapshot&,const Graph&);
    void lost(const char* why);
    bool grab(const Snapshot&,const Graph&,const Options&);
    bool recover(double,const Snapshot&,const Graph&,const Options&);
    void falling(double,const Snapshot&,const Graph&,const Options&);
    void publish(Placement&);
};
int nearest(const Graph&,Point,double limit=10);
Point center(Kind,Point,double h);
double angle(Kind);
bool valid(Kind,const Options&);
}
