#pragma once
#include "terrain_graph.h"
#include "rail_moves.h"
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
    Interior interior=Interior::None;
    Window host=0;
    Box hostFrame{};
    std::uint64_t hostGeneration=0;
};
struct Ride {
    explicit Ride(bool little=false):zy(little){}
    const bool zy;
    Pin foot,goal;
    int surface=-1;
    bool bound=false,freefall=false,arrived=false,reroute=false;
    std::vector<Step> path;
    size_t cursor=0;
    double tempo=1; // Chosen once per route, shared by planner and motor.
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
        bool manual=false;
    } grip;
    double perch=0,unwind=0;
    double alert=0,brace=0,balance=0,swaySpeed=0,watch=0,peerX=0;
    double slide=0;
    double probe=0,probeSide=1,returnLook=0;
    double fatigue=0,changeGrip=0,unload=0,letGo=0;
    double cardRun=0,cardLag=0,cardSpeed=0,confirm=0;
    int cardDirection=0;
    struct CardLook {
        std::uint16_t travel=0; // physical pixels on this leg, capped at the attention threshold
        std::int8_t direction=0; // last substantial leg, positive down the screen
        bool reversed=false;
    } afterScroll;
    Point handAt;
    // One inspection per landing. The support's normal load is independent
    // of the character's intentions and keeps settling during interruptions.
    RailStudies studies;
    struct Inquiry {
        int motif=0;
        bool pending=false,crossed=false;
        double t=0,side=1,fade=0,cooldown=0,load=0,velocity=0;
        double glance=0,rest=0,yieldPause=0;
        double concern=0,settle=0;
        double peek=0,peekRest=0,shy=0,seenFor=0,signalling=0;
        bool watched=false;
        // Short, interruptible reactions to a pointer or a partner. The
        // vector is kept in screen space until the current pose is known.
        double courtesy=0,ack=0;
        int answer=0;
        Point cursorAt{};
        Point watching{};
        Point friendAt{};
        mutable double bearing=0;
        void lookAway(){
            double elapsed=1.25-glance;
            glance=std::max(0.,std::min({glance,.24,elapsed*.24/.22}));
        }
    } inquiry;
    bool interiorActing()const{
        return probe>0||returnLook>0||unload>0||std::abs(cardLag)>.001||confirm>0||inquiry.signalling>0||inquiry.t>0||inquiry.peek>0||inquiry.glance>0||inquiry.concern>0||inquiry.courtesy>0||
               inquiry.ack>0||std::abs(inquiry.load)>.01||studies.moving();
    }
    // Render-only downward displacement in body heights. The physical pin
    // stays on the card's top edge, which is also the clipping line.
    float conceal()const;
    bool escaping=false;
    unsigned saves=0,retreats=0,replans=0,pushes=0,transfers=0;
    void hand(OrbPoint& orb,const Pose* pose=nullptr)const;
    void yieldTo(Point pointer);
    bool witnessFall(double dt,const Ride& other,const Placement& peer,bool quiet);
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
    void tick(double dt,Placement&,const Snapshot&,const Graph&,const Options&,bool expressive=true);
    void catchShelf(Placement&,double oldX,double oldY,const Snapshot&,const Graph&,const Options&);
    // Call only after a completed, non-cancelled drag rejected by the nest.
    bool catchInterior(Placement&,const Snapshot&,const Graph&,const Options&,const Placement* companion=nullptr);
    void shape(Pose&,double stride,double gait)const;
    int support(const Placement&,const Graph&)const;
private:
    friend struct Exploration;
    // Adopt a route in the same decision turn, after companion clearance
    // and return checks. Never cache steps across a graph rebuild.
    bool follow(Placement&,const Snapshot&,const Graph&,Route&&,const Ability&);
    void advance(double,Placement&,const Snapshot&,const Graph&,const Options&);
    void resetCard();
    void feel(double dt,const Graph&,bool expressive);
    void inquiryPose(Pose&)const;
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
