#pragma once
#include "world_types.h"
#include "orbit.h"
#include "gait_styles.h"
#include "sleep_styles.h"
#include <array>

namespace prune::life { struct Life; }
namespace prune::world {

// Public room channels. Pose, contact and the held-object transform all use
// the same normalized phase. Stride takes the short ladder to or from the loft.
enum HomeMove {
    Idle, Travel, Stride, Mount, Dismount, PickUp, PutAway, Wait, Beckon, PassTo, Receive,
    Sleep, BouncePouf, SwitchLamp, Lounge, PatRug, TendPlant, Polish, Sort, Draw, CurlUp,
    SpinTop, Fly, Chime, Read, Sail, Wish, Shelter, Listen, Balance, DrumBeat, Smell, GuideLight,
    RainWatch, LeanInWind, Sweep, SnowCatch, FollowStar, FollowColors, NightWatch, MoonBath,
    YieldSeat, Comfort, Search, Stretch, HandWave, FollowHand, CozySolo, CozyPair, HomeMoveCount
};
enum Tale {
    Find, Welcome, Lost, Tidy, Rivalry, Souvenir, Cover, Stargaze, Hush, Reunion,
    Sunrise, Breeze, Autumn, Frost, Prism, Sparks, Evening, Accompaniment, Peace, Familiar, Handshake, TaleCount
};
const wchar_t* homeMoveName(int move);
const wchar_t* taleName(int tale);

class WorldLife {
public:
    void tick(State&,life::Life&,float dt);
    void use(State&,int actor,int furniture,int toy=-1);
    void respond(State&,bool accepted);
    void peek(State&,int i);
    // Verification only. Normal play is selected by the residents.
    bool perform(State&,int id);
    void holdDoor(int i){
        if(r[i].step==Beckon)r[i].age=std::min(r[i].age,r[i].length-.65f);
    }
    void hand(const State&,OrbPoint&)const;
    void weather(State&,Weather);
    // Both verification and autonomous offers enter the same seat reservation
    // and physical movement system. No direct placement or interrupting sleep.
    bool observeWeather(State&,int actors,bool front);
    // Appearance only. Zero denotes the original score or no ongoing visit.
    unsigned weatherDetail(int i)const{
        const auto& a=r[i];
        return a.plan.sky!=Clear&&a.step==a.plan.act?a.plan.motif:0;
    }
    float gait(int i)const{return r[i].gait;}
    float stride(int i)const{return r[i].stride;}
private:
    struct Plan {
        int place=-1,item=-1;
        HomeMove act=Idle;
        int slot=0; // signed half of a shared seat
        bool direct=false;
        int play=-1;
        short berth=0,floor=-1; // nonzero x is reserved through the approach and mount
        Weather sky=Clear;
        bool front=false;
        unsigned char motif=0;
        bool card=false;
    };
    struct Resident {
        GaitStyles walks;
        bool inside=false,working=false;
        Plan plan{},next{};
        float age=0,length=0,pause=.5f,quiet=0,settleUntil=0,residence=0,visited=0,face=1;
        float targetX=0,targetY=0,fromX=0,fromY=0;
        float fromZ=0,targetZ=0,pre=0,post=0,lengthXZ=0,travelYaw=0,rollEnd=0;
        float arcX=0,arcZ=0;
        double nextPlay=0;
        float gait=0,stride=0,attention=0,look=0,restTime=0,approach=0;
        float itemX=0,itemY=0,itemScale=0,itemAngle=0;
        int item=-1;
        int partner=-1,last=-1,previous=-1;
        HomeMove step=Idle;
        Weather noticed=Clear;
        float weatherGain=0,weatherReach=0;
        OrbPoint weatherHand{};
        bool lastFront=false;
        float bloomWeight=0;
        double hintUntil=0,searchAfter=0;
        float hintX=0;
        std::uint16_t soloViews=0; // two bits per sky; retained across room exits
    } r[2];
    struct Pair {
        int lead=-1,item=-1;
        Tale event=Reunion;
        float elapsed=0;
        unsigned ready=0,done=0;
        int response=0; // 1 enjoy together, 2 sleepy hug, 3 return
        int favored=-1;

    } pair;
    struct Bag {
        std::array<int,playsPerGroup> ids{};
        int remaining=0,last=-1;
    } plays[3];
    int queuedPair=-1;
    int drawPlay(int group);
    void startPair(int id);
    double nextHome[2]={86,49},inviteAt=110,invitedAt=-1000;
    double nextWeather=65,weatherEnd=0,sharedAt=22,eventAt=0,repairUntil=0;
    double weatherStart=0,weatherPairAt=0;
    Weather lastSharedWeather=Clear;
    std::uint32_t sharedViews=0; // four bits per sky, including the longer duet cycles
    std::array<double,TaleCount> last{};
    std::array<double,9> restWeather{};
    bool started=false,answer=false;
    int replyMask=0;
    unsigned rng=0x733943u;
    slumber::Loft loftSleep;
    float random();
    void environment(State&,life::Life&,float);
    void invitations(State&,life::Life&,float);
    void story(State&,life::Life&,Tale,int,const std::wstring&,bool good=true);
    void consider(State&,life::Life&,int);
    void begin(State&,int,HomeMove,float,float,float);
    bool approach(State&,int,float,float,int,float tempo);
    void route(State&,life::Life&,int);
    void complete(State&,life::Life&,int);
    void keepsakes(State&,float);
    friend struct HomeProbe;
    int propose(const State&,life::Life&,bool sky,bool repair);
    bool agree(const State&,life::Life&,int lead,HomeMove response,Weather sky=Clear);
    void coordinate(State&,life::Life&,float);
    void cancelPair(State&);
    void paint(State&,int,float,const life::Mind&);
};
} // namespace prune::world
