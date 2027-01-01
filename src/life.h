#pragma once
#include "performance.h"
#include "signals.h"
#include "desktop_flair.h"
#include <array>
#include <deque>
#include <string>
#include <vector>

namespace prune::life {
using Text=std::string;
using Deck=MoveDeck;
// Keep the original 105 and all semantic IDs stable in old world saves.
constexpr int original=Deck::Extra, added=original+signals::Count, count=added+Deck::Count-original;
constexpr int lifeID(int ticket){return ticket<original?ticket:added+ticket-original;}
constexpr int ticketID(int id){return id<added?id:original+id-added;}
constexpr int previewID(int id){return id<added?id:90+id-added;}
constexpr int S(int id){return original+id;}
enum Need {Energy,Mood,Curiosity,Play,Social,Quiet};
enum Trait {Activity,Patience,Interest,Affection,Mischief};
enum Relation {Closeness,Trust,Duet,Friction};
enum Motive {Explore,Relax,Perform,Walk,Nap,PlayTogether,Meet,Pass,Use,Share,Help,
             Console,Joke,Repair,JoinNap,Concert,Stay,React,NumMotives};
enum Step {None,Coming,Asking,Thinking,Reply,Declined,Contact,OldScene,Reaction,Apology,
           Mending,Part,Open,Inspect,Give,Using,Pack,Lend,Catching,Missing,Seeking,Found,
           Returning,Home,HideBall};
struct Memory {
    double at;
    Text what,result;
    int from,to;
    float change,weight;
    int cause;
};
struct Node {
    int id=-1,goal=Explore,side=1;
    float t=0,d=1;
    bool walk=false;
    float phase()const {return std::clamp(t/d,0.f,1.f);}
    bool interruptible()const {return id<0||phase()<.18f||phase()>=.75f;}
};
struct Mind {
    std::array<float,6> needs{};
    std::array<float,5> traits{};
    Node node;
    std::array<unsigned char,20> toyLikes{}; // learnt affinity, 0..7
    int promised=-1;
    double revisit=0,expires=0;
    std::deque<Memory> memory;
    std::array<double,NumMotives> ready{};
    std::array<double,count> last{};
    std::array<float,NumMotives> frequency{};
    std::vector<std::pair<float,int>> candidates;
    Text reason;
    float wait=0,napLock=0,flinch=0;
    std::array<float,12> visited{};
    float edgeSeconds=0;
    bool sleeping=false;
    int deferred=-1,repeat=-1,visits=0;
    unsigned random=1;
    float recall(const Text& event,double now)const;
    float draw();
    float napSeconds(int hour,float roll,bool together,bool home)const;
    // Local readiness, evaluated when a pet considers moving. No new timer,
    // probability stream, user preference or persisted energy currency.
    float initiative(float bustle)const{
        return std::clamp(.39f*needs[Energy]+.15f*needs[Mood]+.20f*needs[Curiosity]+
            .17f*needs[Play]+.17f*traits[Activity]+.10f*traits[Interest]-
            .24f*needs[Quiet]-.26f*bustle-.13f*std::min(flinch,1.f),0.f,1.f);
    }
    float walkingTempo(float bustle)const{
        return .72f+.39f*initiative(bustle);
    }
};
struct Context {
    Character& p;Character& z; Friendship& f;
    bool both=true,green=true,enabled=true,focus=false,busy=false;
    int hour=12;
    unsigned reserved=0; // per actor: portal, resident, held pointer or gesture
    Character& operator[](int i)const{return i?z:p;}
    bool pair()const{return !reserved&&both&&!p.pos.projected()&&!z.pos.projected()&&p.pos.sameScreen(z.pos);}
    int side(int i)const{return Friendship::side(p,z)*(i?-1:1);}
    int distance()const {return std::abs(p.pos.x()-z.pos.x());}
    int gap()const{return p.wantsSleep()&&!z.wantsSleep()?Friendship::pillowGap(p,z):Friendship::gap(p,z);}
    bool ready(int i)const;
};
struct Exchange {
    int lead=0,goal=0,round=0,ticket=-1,serial=0;
    Step step=None;
    float time=0,deadline=0;
    bool accepted=false,hidden=false,boundary=false,tryingAgain=false,mended=false;
    int finder=1;
    float spill=0;
    int other()const{return 1-lead;}
    bool active()const{return step!=None;}
};
struct Possession {
    int item=-1,owner=-1,home=-1,receiver=-1;
    float x=0,y=0,size=0,age=0,u=0,depth=53;
    float floor=0,above=0,turn=0,bank=0,tilt=0,grip=0,anchorX=0,anchorY=0;
    int direction=0;
    float rotor=-1; // negative uses the ordinary toy's spin
    bool present=false;
    bool orb()const{return item==20;}
};
struct Statistics {
    std::array<int,count> started{};
    std::array<int,NumMotives> selected{};
    std::array<int,20> objects{};
    int accepted=0,refused=0,hesitated=0,timeouts=0,interruptions=0,returns=0,repairs=0;
    int meetings[2]{},simultaneous=0,completions=0,transfers=0,searches=0,naps=0,reclaimed=0;
    double longest=0;
};
const char* name(int id);
const char* motive(int id);
const char* phase(const Node& n);
const char* purpose(int id);
const char* stage(Step s);
struct Life {
    Mind m[2];
    std::array<float,4> bond{.68f,.76f,.46f,.04f};
    Exchange link;
    Possession prop;
    Statistics stats;
    double now=0,lastProgress=0,lastInput=-60,lastLog=-60;
    unsigned seed=1;
    Text message="安静相伴",interruption="无";
    std::deque<Text> trace;
    std::array<bool,count> used{};
    std::array<bool,20> pulled{};
    int seq=0,next=1,climb=0;
    bool wasFocus=false,wasVisible=true,wasEnabled=false,forceLose=false;
    float activity=0,socialDelay=0,propDelay=0,climbDelay=0;
    flair::Book pauses; // transient, runs only in existing free intervals
    explicit Life(unsigned s=1);
    void tick(float dt,Context w);
    void interrupt(Context w,const char* why);
    void interruptActors(Context w,unsigned actors,const char* why);
    bool request(Context w,int lead,int goal,bool forced=false);
    void event(const Text& kind,int actor);
    void pulse();
    bool pose(Context w,int i,Pose& pose,OrbPoint& ball)const;
    bool active()const{return link.active()||m[0].node.id>=0||m[1].node.id>=0;}
    Text report(Context w)const;
    void log(const Text& what);
    void say(int i,const Text& what);
    void remember(int i,const Text& what,int from,float delta,const Text& result="完成",float weight=1);
    void alter(int key,float delta);
    void schedule(Context w,int i,int id,int goal,float seconds=0);
    void solo(Context w,int i,int goal);
    void decide(Context w,int i);
    int pick(int i,const std::vector<int>& options);
    int playTicket(Context w,int i);
    void joint(Context w,Step step,int leader,int partner);
    void advance(Context w);
    void updateProp(Context w,float dt);
    void release(Context w,bool success);
    bool receptive(Context w,int i)const;
    void move(Context w,int i,int at,float speed);
    void approach(Context w);
    void updateMind(Context w,int i,float dt);
    void finish(Context w,int i);
};
} // namespace prune::life
