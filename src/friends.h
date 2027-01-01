#pragma once
#include "bounce.h"
#include "orbit.h"
#include "bean_motion.h"
#include "move_deck.h"
#include "pair_moves.h"
#include "solo_moves.h"
#include "moods.h"
#include "flourishes.h"
#include <cmath>
#include <algorithm>

namespace prune {
// These gestures play on top of the regular idle animation. They share the
// same clock, but each character can lead or follow a different part.
struct PartnerGesture {
    Pose target;
    float amount=0;
    bool sparring=false;

    static float ease(float t) {
        t=std::clamp(t,0.f,1.f);
        return t*t*(3-2*t);
    }
    static float hold(float t,float in,float peak,float release,float end) {
        return ease((t-in)/(peak-in))*ease((end-t)/(end-release));
    }
    void mirror(float t,bool little,int toward) {
        sparring=false;
        // Prune starts with an inward tilt. zy takes the lead on the way
        // back. The eyes move before the head on each exchange.
        const float a=t-(little?.35f:0), b=t-(little?0:.34f);
        const float in=hold(a,.48f,1.04f,1.45f,2.03f);
        const float out=hold(b,2.38f,2.96f,3.31f,3.91f);
        const float look=hold(a+.15f,.48f,1.04f,1.45f,2.03f)-
                         hold(b+.15f,2.38f,2.96f,3.31f,3.91f);
        const float c=t-(little?.175f:0);
        const float nod=hold(c,4.32f,4.75f,4.89f,5.39f);
        const float smile=hold(c,4.36f,4.67f,5.11f,5.52f);
        const float lean=in-out;
        target={};
        target.roll=-toward*.135f*lean;
        target.bend=toward*.034f*lean;
        target.stretch=.035f*out-.038f*in-.061f*nod;
        target.yaw=toward*(.34f+.10f*look-.15f*smile);
        target.pitch=.075f*out-.043f*in-.104f*nod;
        target.gazeX=toward*(.55f+.24f*look);
        target.gazeY=(little?.13f:-.10f)-.34f*look;
        target.eyeOpen=1+.13f*out-.79f*smile;
        target.eyeWide=1+.17f*smile;
        target.curl=-.98f*smile;
        amount=hold(t,0,.43f,5.58f,6.2f);
    }
    void stretch(float t,bool little,int toward) {
        sparring=false;
        // zy gathers itself, stretches and exhales. Prune looks up at the
        // rising crown, then catches the stretch as zy starts to relax.
        const float u=t-(little?0:2.10f), peer=t-(little?2.10f:0);
        const float gather=hold(u,.42f,.82f,.91f,1.35f);
        const float reach=hold(u,.89f,1.78f,2.22f,3.13f);
        const float relax=hold(u,2.76f,3.12f,3.20f,3.61f);
        const float close=hold(u,.60f,1.11f,2.48f,3.18f);
        const float watch=hold(peer,.95f,1.72f,2.34f,2.93f);
        const float nod=hold(t-(little?0:.26f),5.35f,5.64f,5.73f,6.18f);
        target={};
        target.stretch=.111f*reach-.093f*gather-.034f*(relax+nod);
        target.bend=-toward*(.043f*reach-.017f*gather);
        target.roll=toward*(.061f*reach-.037f*watch);
        target.pitch=.123f*reach-.082f*(gather+nod)+.05f*watch;
        target.yaw=toward*(.31f-.24f*reach+.10f*watch);
        target.gazeX=toward*(.50f+.26f*watch-.33f*close);
        target.gazeY=(little?.12f:-.10f)+.45f*watch-.18f*gather;
        target.eyeOpen=1-.81f*close+.105f*watch-.76f*nod;
        target.eyeWide=1+.13f*close;
        target.curl=.85f*close-.88f*nod;
        target.lag=.33f*gather-.26f*reach+.14f*relax;
        amount=hold(t,0,.43f,6.35f,6.8f);
    }
    // The effects layer uses the same eleven contacts, measured from the
    // instant both characters reach their marks (Spar stage 2).
    static constexpr float strikes[]={.72f,1.31f,1.82f,2.18f,2.56f,2.91f,
                                      3.25f,3.59f,3.94f,4.26f,4.51f};
    static constexpr float sparLength=6.15f;
    static float arc(float t,float a,float b) {
        const float u=std::clamp((t-a)/(b-a),0.f,1.f);
        return 4*u*(1-u);
    }
    void spar(float t,bool little,int toward) {
        constexpr float tau=6.28318530718f;
        sparring=true;
        amount=hold(t,0,.23f,5.91f,sparLength);
        // Two exchanges. The first has a long wind-up, the second is a
        // quick one-two. The struck character folds, flies back, then braces.
        float load=0,dash=0,hit=0,back=0,jump=0,brace=0;
        for (int i=0;i<4;++i) {
            const float a=t-strikes[i];
            if (little==bool(i%2)) {
                load+=i==0?hold(a,-.61f,-.34f,-.23f,-.07f):
                           hold(a,-.29f,-.18f,-.15f,-.055f);
                dash+=hold(a,-.17f,-.012f,.021f,.19f);
                jump+=arc(a,-.153f,.084f)*(little?.046f:.102f);
            } else {
                hit+=hold(a,-.017f,.030f,.063f,.131f);
                if (!little) brace+=hold(a,-.195f,-.046f,.03f,.105f);
                back+=hold(a,.018f,.137f,.176f,.312f);
                jump+=arc(a,.057f,.276f)*(little?.096f:.124f);
            }
        }
        // Wrestle inside the cloud. The body that dives is always the one
        // that surfaced last. Exchange the upper and lower positions six times.
        const float cloud=hold(t,2.26f,2.44f,4.27f,4.47f);
        float dive=0,pop=0,thump=0;
        for(int i=4;i<10;++i) {
            const float a=t-strikes[i];
            const bool attack=little==bool(i%2);
            if(attack) dive+=hold(a,-.18f,-.03f,.021f,.17f);
            else pop+=arc(a,.01f,.323f);
            thump+=hold(a,-.031f,.012f,.047f,.123f)*(attack?.60f:1.f);
        }
        // Roll the plum around its centre and whirl the bean about its dome.
        // The bean's bottom is anchored by the shader and can't invert.
        const float turn=2*tau*ease((t-(little?2.38f:2.30f))/1.97f);
        const float spin=std::remainder(turn,tau);
        const float bank=cloud*std::sin(18*t+(little?1.7f:0));
        const float clash=hold(t,4.31f,4.49f,4.535f,4.63f);
        const float toss=arc(t,4.54f,4.91f);
        const float retreat=hold(t,4.53f,4.72f,4.85f,5.30f);
        const float land=hold(t,4.855f,4.93f,4.958f,5.076f);
        // Follow the last impact with a shrinking wobble and circling gaze.
        const float stagger=hold(t,4.77f,4.92f,5.035f,5.50f);
        const float phase=(t-4.78f)*18+(little?1.6f:0);
        const float wobble=std::sin(phase)*stagger;
        const float s=t-(little?.065f:0);
        const float smile=hold(s,5.39f,5.59f,5.91f,6.08f);
        const float laugh=smile*std::sin((s-5.39f)*24);
        const float push=dash+.76f*clash-.78f*load-back-.80f*retreat;
        target={};
        target.stretch=std::clamp(-.15f*load+.028f*dash-.131f*hit+.056f*back+
                           .071f*pop-.122f*thump-.089f*clash+.089f*toss-
                           .163f*land+.023f*wobble+.035f*laugh,-.168f,.118f);
        float travel=(little?.147f:.176f)*dash-(little?.058f:.135f)*load
                     -(little?.098f:.171f)*back+cloud*(little?.087f:.158f)
                     +(little?.049f:.091f)*dive-.051f*pop+(little?.119f:.150f)*clash
                     +.079f*brace
                     -(little?.102f:.184f)*retreat+.031f*wobble;
        // Leave room for the skirt to spread on a squash at the screen edge.
        if(little) {
            const float squash=std::max(0.f,-target.stretch);
            travel=std::clamp(travel,-.092f+.37f*squash,.139f-.38f*squash-.063f*cloud);
        }
        target.sway=toward*travel;
        target.lift=std::min(.24f,jump+.033f*cloud+.172f*pop+
                              (little?.158f:.216f)*toss);
        target.roll=-toward*((little?.33f:.51f)*push+.24f*bank+
                              .33f*wobble+(little?0:spin));
        target.bend=toward*.063f*std::clamp(push+dive-pop,-1.f,1.f);
        target.lag=.52f*load-.35f*dash+.56f*hit+.31f*thump+.51f*land-.30f*pop;
        const float yaw=.46f+.21f*dash-.31f*back+.15f*bank+.19f*wobble-.29f*smile;
        target.yaw=toward*(little?std::remainder(yaw+spin,tau):yaw);
        target.pitch=(little?.05f:-.042f)-.11f*load+.114f*back+.095f*bank+.055f*laugh;
        target.gazeX=toward*(.69f*(1-stagger)+.88f*wobble-.32f*back);
        target.gazeY=(little?.19f:-.19f)*(1-stagger)+.87f*std::cos(phase)*stagger+.34f*back;
        target.eyeOpen=std::clamp(1-.47f*load-.84f*hit+.19f*back-.68f*thump-
                                  .72f*clash-.74f*land+.21f*stagger-.80f*smile,.16f,1.26f);
        target.eyeWide=1+.16f*(hit+smile)+.18f*stagger;
        target.curl=std::clamp(-.88f*hit-.68f*thump-.76f*clash+.77f*land-smile,-1.f,1.f);
    }
    void fade(float dt) {
        amount=std::max(0.f,amount-6*dt);
        if(amount==0) sparring=false;
    }
    void apply(Pose& p) const {
        if (amount<=0) return;
        for (auto field:{&Pose::stretch,&Pose::sway,&Pose::lift,&Pose::bend,&Pose::roll,&Pose::pitch,&Pose::yaw,
                        &Pose::gazeX,&Pose::gazeY,&Pose::eyeOpen,&Pose::eyeWide,&Pose::curl,&Pose::lag})
            p.*field+=amount*(target.*field-p.*field);
    }
};

struct Character {
    Placement pos;
    Motion motion;
    BeanMotion bean;
    Bounce bounce;
    Orbit orbit;
    PartnerGesture gesture;
    bool little=false;
    float clock=0,energy=.35f,look=0,cuddle=0;
    static constexpr float headerDepth=.085f;
    float gait=0,stride=0,tuck=0,upward=0,catchBall=0,headerWeight=0;
    float gripTime=0;
    bool asleep() const { return motion.action()==Action::Sleep; }
    bool wantsSleep() const { return motion.wantsSleep(); }
    void stopTravel() {
        if(pos.dragging())return;
        // stopWalk alone coasts for several frames. The floor contact lets
        // us stop that residual velocity without stranding a falling pet.
        if(pos.grounded()&&pos.moving())pos.freeze();
        else pos.stopWalk();
        if(!pos.clingSide())gait=0;
    }
    void sleepTick() {
        if(pos.dragging())return;
        // An in-place happy hop moves the model above a parked window.
        const bool raised=(little?bean.pose():motion.pose()).lift>.0001f;
        motion.deferSleep(raised||(!pos.grounded()&&pos.moving()));
        if(!wantsSleep())return;
        stopTravel();
        if(asleep()) {
            gripTime=look=cuddle=tuck=upward=catchBall=headerWeight=0;
            gesture={};
        }
    }
    void requestSleep() {
        sleepTick();
        motion.trigger(Action::Sleep);
        sleepTick();
    }
    int dip(int mainSize) const { return little?std::max(32,int(mainSize*.82f+.5f)):mainSize; }
    void beanTick(float dt,bool nearby,bool quiet,bool game) {
        if(little) {
            sleepTick();
            gripTime=pos.clingSide()?gripTime+dt:0;
            bean.tick(dt,motion,nearby,quiet,game,look,cuddle,tuck,catchBall,pos.moving());
        }
    }
    void beanExpression(int id) {
        if(!little)return;
        if(id==BeanMotion::Sleeping)requestSleep();
        else bean.choose(id,motion);
    }
    int beanState() const { return bean.state(); }
    void resetBean() { bean=BeanMotion();gripTime=0; }
    void wallPose(Pose& p) const {
        const int side=pos.clingSide();
        const float h=float(pos.height()),speed=pos.vy()/h;
        const float clearance=(pos.floorY()-pos.y())/h;
        const float release=std::max(.62f,.245f*speed);
        float t=std::clamp(std::min(gripTime/.21f,clearance/release),0.f,1.f);
        t=t*t*(3-2*t);
        const float angle=1.57079633f*t;
        const float effort=std::min(1.f,std::abs(speed)*.7f);
        const float sag=std::clamp(speed*.45f,-1.f,1.f);
        p.wallTurn=side*angle;
        // The position controller reserves .77H for an upright crawling
        // skirt. Align the soles at .50H when the skirt turns onto its side.
        const float reach=.50f*std::sin(angle)+.65f*std::cos(angle);
        p.sway=side*std::max(0.f,float(std::ceil(.77*h))/h-reach)*std::min(1.f,6*t);
        p.lift=0;
        p.tuck=0;
        p.pitch*=1-t;
        p.roll*=1-t;
        p.yaw=p.yaw*(1-t)-side*.19f*t;
        p.stretch=p.stretch*(1-t)+t*(-.047f+.036f*effort*std::sin(stride-.8f));
        p.bend=p.bend*(1-t)-t*side*(.044f*sag+.012f*std::sin(2*stride));
        p.gazeX=p.gazeX*(1-t)-t*side*sag;
        p.gazeY*=1-t;
        p.irritation*=1-t;
        p.rub*=1-t;
        p.lag=std::clamp(p.lag+t*.38f*std::sin(stride),-1.f,1.f);
    }
    static Pose beanPortrait(int id) { return BeanMotion::portrait(id); }
    Pose pose() const {
        Pose p=little?bean.pose():motion.pose();
        p.pitch+=.16f*upward;
        p.gazeY=std::clamp(p.gazeY+.82f*upward,-1.f,1.f);
        p.yaw+=look*.47f; p.gazeX=std::clamp(p.gazeX+look*.59f,-1.f,1.f);
        p.roll-=cuddle*.19f;
        p.sway+=cuddle*.065f;
        p.eyeOpen+=(.21f-p.eyeOpen)*std::abs(cuddle);
        p.curl+=(-1-p.curl)*std::abs(cuddle);
        if (little) {
            // The single scalloped body stays planted. Only the upper dome
            // inclines with a step, so neither side of the skirt lifts away.
            p.sway=0;
            // A soft transfer of weight from the skirt to the crown. Keep
            // the vertical amplitude small and stop moving when travel ends.
            float shift=std::sin(stride-.48f);
            p.bend+=gait*(.031f+.022f*shift);
            p.yaw+=gait*(.15f+.026f*std::cos(stride-.64f));
            p.stretch-=std::abs(gait)*(.023f+.014f*shift);
            p.roll+=.115f*cuddle-gait*(.017f+.024f*std::cos(stride-.38f));
            p.lag=std::clamp(p.lag+.47f*gait*std::sin(stride-.91f),-1.f,1.f);
            p.tuck=.43f*tuck;
            if(!asleep()&&!pos.clingSide()){
                // An open edge curls forward a fraction before its neighbour
                // accepts the load. The footprint still comes from the mesh.
                float lead=.22f*gait*std::sin(stride+.31f);
                p.tapLeft+=lead;p.tapRight-=lead;
                p.gazeX+=.085f*gait;p.gazeY-=.055f*std::abs(gait);
            }
        }
        if (!asleep()) gesture.apply(p);
        p=bounce.apply(p);
        // A header has its own compression. Fade out the idle breathing and
        // lean while the two crowns are the contact planes for the ball.
        p.stretch=p.stretch*(1-headerWeight)-catchBall*headerDepth;
        p.lift*=1-headerWeight;
        p.bend*=1-headerWeight;
        p.sway*=1-headerWeight;
        if (little) {
            if (pos.dragging()||pos.moving()) p.lift=0;
            p.stretch=std::clamp(p.stretch,-.17f,.12f);
            p.bend=std::clamp(p.bend,-.068f,.068f);
            const float yawLimit=gesture.sparring?3.142f:.70f;
            const float rollLimit=gesture.sparring?.38f:.14f;
            p.yaw=std::clamp(p.yaw,-yawLimit,yawLimit);
            p.roll=std::clamp(p.roll,-rollLimit,rollLimit);
            p.pitch=std::clamp(p.pitch,-.17f,.19f);
            p.eyeOpen=std::clamp(p.eyeOpen,.15f,1.5f);
            if(pos.clingSide())wallPose(p);
        }
        return p;
    }
    void attend(float dt,float glance,float lean) {
        float k=1-std::exp(-8*dt);
        look+=(glance-look)*k; cuddle+=(lean-cuddle)*k;
    }
};

// Screen space has positive Y downwards. Choose an apex, then solve the
// ascent and descent separately; the bean's head is lower than Prune's.
struct VolleyArc {
    float x=0,y=0,vx=0,vy=0,g=0,duration=0;
    void launch(float fromX,float fromY,float toX,float toY,float apex,float height) {
        x=fromX;y=fromY;g=22*height;
        // A serve can inherit the end of a previous lift near the top edge.
        apex=std::min(apex,std::min(y,toY)-.01f*height);
        const float rise=std::sqrt(2*(y-apex)/g);
        duration=rise+std::sqrt(2*(toY-apex)/g);
        vx=(toX-x)/duration;
        vy=-g*rise;
    }
    void sample(float t,float& px,float& py) const {
        px=x+vx*t;
        py=y+t*(vy+.5f*g*t);
    }
};

// Prune jumps. zy crawls. Interruptions return control to the same physics.
struct Friendship {
    enum Scene {Free, Chase, Greet, Nap, Recall, Celebrate, Rally, Peek, Solo, Mirror=9, Duet=10, Spar=11, Secret=12, Vignette, Legacy, Bedtime, Withdraw};
    Scene scene=Free;
    enum Visitor { Nobody, Plum, Bean };
    Visitor visitor=Nobody, nextVisitor=Plum;
    float visitWait=0;
    float strollIn=3.8f,climbIn=0;
    bool beanNext=true,manualChase=false;
    int wall=0;
    int games=0,stage=0,round=0,sign=1,lead=0,landing=0;
    float time=0,next=11,echo=0;
    bool passing=false;
    float ballX=0,ballY=0;
    VolleyArc flight;
    int handoffs=0,hiddenFrames=0;
    bool queued=false;
    static constexpr int secretCount=15;
    int secret=-1,preview=-1;
    bool orbWipe=false,nextOrbWipe=false;
    using Pool=MoveDeck;
    MoveDeck deck;
    int act=-1,queuedAct=-1;
    float napCooldown=0;
    bool automaticAct=false;
    unsigned rng=0x179ac501u;
    float random() {
        rng^=rng<<13; rng^=rng>>17; rng^=rng<<5;
        return float(rng&65535)/65536.f;
    }
    static int secretGap(const Character& p,const Character& q){
        return int(std::lround(.56f*p.pos.height()+.854f*q.pos.height()));
    }
    static int wipeGap(const Character& p,const Character& q){
        return int(std::lround(.40f*p.pos.height()+.598f*q.pos.height()));
    }
    float length() const {
        if(act>=Pool::Extra)return flourish::timings[act-Pool::Extra];
        if(act<Pool::Together)return SoloMoves::duration(act>=Pool::Bean,act%15);
        if(act<Pool::PlumFace)return PairMoves::duration(act-Pool::Together);
        return Moods::duration(act>=Pool::BeanFace,(act-Pool::PlumFace)%10);
    }
    void schedule(int ticket,Character& p,Character& q,bool pair,bool green,bool demo=false,bool ending=false) {
        Scene game=Vignette;
        if(ticket>=Pool::Prop && ticket<Pool::Chase)game=Secret;
        else if(ticket>=Pool::Chase&&ticket<Pool::Extra){
            constexpr Scene originals[]={Chase,Greet,Recall,Greet,Peek,Mirror,Duet,Rally,Spar,Solo,Legacy,Bedtime};
            game=ticket>=Pool::PlumNap?Bedtime:ticket>=Pool::Jump?Legacy:originals[ticket-Pool::Chase];
        }
        start(game,p,q,pair,true);
        automaticAct=true;
        act=ticket;
        ++games;
        if(game==Vignette) {
            stage=Pool::cast(act)==3?0:2;
            sign=random()<.5f?-1:1;
        }else if(game==Secret) {
            secret=act-Pool::Prop;
            if(secret==11){
                orbWipe=green&&(demo?ending:nextOrbWipe);
                if(!demo&&green)nextOrbWipe=!nextOrbWipe;
            }
        }else if(game==Legacy) {
            if(act==Pool::RestBoth){
                p.motion.perform(Action::Rest);q.motion.perform(Action::Rest);
            }else{
                constexpr Action actions[]={Action::Jump,Action::Roll,Action::Rest,Action::Happy,
                    Action::Shy,Action::Deadpan,Action::Rest,Action::Happy,Action::Shy,Action::Deadpan};
                (act>=Pool::BeanRest?q:p).motion.perform(actions[act-Pool::Jump]);
            }
        }
        if(pair)invite(p,q,ticket==Pool::Visit);
    }
    static int side(const Character& p,const Character& q) {
        return p.pos.x()<q.pos.x()?1:-1;
    }
    static constexpr float pillowRadius=.81f;
    static int pillowGap(const Character& p,const Character& q){
        // The fleece and armrest extend beyond the sleeping fruit. Leave
        // room for the widest point of the bean's skirt, even mid-stride.
        const float h=p.pos.height(),k=q.pos.height();
        return int(std::ceil((pillowRadius+.03f)*h+.715f*k+.065f*std::min(h,k)+1));
    }
    static int gap(const Character& p,const Character& q) {
        // Prune has a .44H flank. The bean is widest across its .66H skirt.
        // Leave room for a breath, the passing orb and a little side glance.
        return int(std::ceil(.53f*p.pos.height()+.76f*q.pos.height()));
    }
    static int contact(const Character& p,const Character& q) {
        // Calibrated from the two foreground silhouettes at full lean.
        // Prune's asymmetric flanks touch the skirt at slightly different X.
        float flank=side(p,q)>0?.400f:.414f;
        return int(std::lround(flank*p.pos.height()+.66f*q.pos.height()));
    }
    static int sparGap(const Character& p,const Character& q) {
        // Leave space for the side-to-side displacement in PartnerGesture.
        return int(std::lround(.515f*p.pos.height()+.66f*q.pos.height()));
    }
    static int beside(const Character& p,const Character& q,int distance) {
        // Keep zy on its current side even at a screen edge. Peek is the
        // only interaction which deliberately takes it behind Prune.
        return std::clamp(p.pos.x()+side(p,q)*distance,q.pos.minX(),q.pos.maxX());
    }
    static void makeRoom(Character& p,const Character& q,int distance) {
        const int d=side(p,q);
        const int limit=(d==1?q.pos.maxX():q.pos.minX())-d*distance;
        if (d*(p.pos.x()-limit)>0 && p.pos.grounded())
            p.pos.rollTo(limit);
    }
    static int rallyGap(const Character& p,const Character& q) {
        const float h=float(p.pos.height());
        const int room=side(p,q)>0?q.pos.maxX()-p.pos.minX():p.pos.maxX()-q.pos.minX();
        return std::min(room,std::max(gap(p,q),int(std::clamp(.42f*room,1.65f*h,3.45f*h))));
    }
    int visitGap(const Character& p,const Character& q) const {
        if(scene==Rally)return rallyGap(p,q);
        if(scene==Secret)return secretGap(p,q);
        return gap(p,q);
    }
    void invite(const Character& p,const Character& q,bool callPlum=false) {
        if(scene!=Greet&&scene!=Chase&&scene!=Peek&&scene!=Rally&&scene!=Secret&&
            scene!=Spar&&!(scene==Bedtime&&Pool::cast(act)==3)&&!(scene==Vignette&&Pool::cast(act)==3))return;
        // Reserve turns for actual trips. Neighbouring pets can start playing
        // where they are, without using up anyone's chance to visit.
        const int travel=std::abs(p.pos.x()-q.pos.x())-visitGap(p,q);
        if(travel<=(callPlum?2:p.pos.height()/3))return;
        visitor=callPlum?Plum:nextVisitor;
        visitWait=.24f;
        if(!callPlum)nextVisitor=visitor==Plum?Bean:Plum;
    }
    void approach(float dt,Character& p,Character& q,bool still,int dir) {
        if(!still)return;
        visitWait-=dt;
        if(visitWait>0)return;
        const int distance=visitGap(p,q);
        const int travel=std::abs(p.pos.x()-q.pos.x())-distance;
        if(travel<=1) { visitor=Nobody; return; }
        if(visitor==Bean) {
            q.pos.walkTo(beside(p,q,distance),3.15f);
            if(!q.pos.moving())visitor=Nobody;
        } else {
            p.pos.rollTo(q.pos.x()-dir*distance);
            if(!p.pos.moving())visitor=Nobody;
        }
    }
    // Between games each pet takes a turn exploring its own side. Walking
    // toward an edge is a normal crawl, with no teleport at either end.
    void stroll(Character& p,Character& q,bool pair,int dir) {
        const bool bean=pair&&beanNext;
        beanNext=!bean;
        strollIn=4.2f+random()*2.9f;
        if(bean) {
            if(climbIn<=0) {
                wall=dir;
                q.pos.walkTo(wall<0?q.pos.minX():q.pos.maxX(),3.55f);
                return;
            }
            int lo=q.pos.minX(),hi=q.pos.maxX();
            if(dir>0)lo=std::max(lo,p.pos.x()+gap(p,q));
            else hi=std::min(hi,p.pos.x()-gap(p,q));
            if(lo>=hi)return;
            const int x=q.pos.x(),step=int((2.6f+3.6f*random())*q.pos.height());
            const int toward=x-lo<step?1:hi-x<step?-1:random()<.5f?1:-1;
            q.pos.walkTo(std::clamp(x+toward*step,lo,hi),2.45f);
        } else {
            int lo=p.pos.minX(),hi=p.pos.maxX();
            if(pair) {
                if(dir>0)hi=std::min(hi,q.pos.x()-gap(p,q));
                else lo=std::max(lo,q.pos.x()+gap(p,q));
            }
            if(lo>=hi)return;
            const int x=p.pos.x(),step=int((1.4f+1.2f*random())*p.pos.height());
            const int toward=x-lo<step?1:hi-x<step?-1:random()<.5f?1:-1;
            int goal=std::clamp(x+toward*step,lo,hi);
            if(std::abs(goal-x)<p.pos.height()/2)goal=std::clamp(x-toward*step,lo,hi);
            if(std::abs(goal-x)>p.pos.height()/3)p.pos.rollTo(goal);
        }
    }
    void stop(float wait=16) {
        scene=Free;time=0;stage=0;echo=0;next=wait;queued=false;passing=false;
        visitor=Nobody;
        wall=0;
        strollIn=std::max(3.8f,strollIn);
        secret=preview=act=queuedAct=-1;
        automaticAct=false;
    }
    enum TouchKind {Body,Orb,Skirt};
    TouchKind touch=Body;
    void clicked(bool little,TouchKind kind=Body) {stop();echo=1.7f;lead=little;touch=kind;}
    void start(Scene s,Character& p,Character& q,bool both,bool autonomous=false) {
        if ((s==Mirror||s==Duet||s==Spar||s==Secret)&&!both)return;
        if(s!=Nap&&s!=Celebrate&&(p.wantsSleep()||(both&&q.wantsSleep())))return;
        stop(); scene=s;round=0;
        manualChase=s==Chase&&!autonomous;
        if (s==Nap) {
            p.requestSleep();
            if (both) q.requestSleep();
        } else if (s==Celebrate) {
            p.motion.trigger(Action::Happy);
            if (both) q.motion.trigger(Action::Idle);
        } else {
            p.motion.perform(Action::Idle);
            if(both) q.motion.perform(Action::Idle);
        }
        if (s==Chase||s==Peek||s==Rally)
            sign=p.pos.x()<(p.pos.minX()+p.pos.maxX())/2?1:-1;
        if (s==Solo) sign=p.pos.x()<(p.pos.minX()+p.pos.maxX())/2?1:-1;
    }
    void requestSoon() { next=1;queued=true;wall=0; }
    // Same projection as the satellite in prune.hlsl, including the small
    // displacement of the orbit during a lean or breath.
    static void orbitCenter(const Character& p,float& x,float& y) {
        const auto b=p.orbit.point();
        const auto pose=p.pose();
        const float h=float(p.pos.height());
        x=p.pos.x()+h*(.5f*b.x+.26f*pose.sway+.5f*pose.bend);
        y=p.pos.y()-h*(.5f*b.y+pose.lift+.625f*pose.stretch);
    }
    void volley(Character& p,Character& q,int dir,float& tapP,float& tapQ) {
        const float h=float(p.pos.height()),k=float(q.pos.height());
        const float radius=.5f*h*orbRadius;
        const float px=float(p.pos.x()),qx=float(q.pos.x());
        const float py=p.pos.y()-.5f*h-radius,qy=q.pos.y()-.5f*k-radius;
        // Leave a radius and a margin inside the monitor's upper boundary.
        const float ceiling=p.pos.minY()-.81f*h+radius;
        constexpr float flex=.155f,join=.43f;
        auto ease=[](float u){return u*u*(3-2*u);};
        if(stage==1) {
            orbitCenter(p,ballX,ballY);
            flight.launch(ballX,ballY,px,py,std::max(ceiling,std::min(ballY,py)-.13f*h),h);
            passing=true;time=0;stage=2;
        }
        // Keep the sub-frame remainder at each impact. A slow frame must
        // neither hold the ball in mid-air nor erase a contact.
        if((stage==2||stage==4)&&time>=flight.duration) {
            if(stage==4){++handoffs;++round;}
            time-=flight.duration;stage=3;
        }
        const bool bean=round%2!=0;
        if(stage==3&&time>=flex) {
            time-=flex;
            if(round==4) {
                // The last soft return feeds the near side of the orbit.
                p.orbit.phase=dir>0?1.85f:.36f;
                stage=5;
            } else {
                const float rise=std::abs(qx-px)*(bean?.38f:.315f);
                const float top=std::max(ceiling,std::min(py,qy)-rise);
                flight.launch(bean?qx:px,bean?qy:py,bean?px:qx,bean?py:qy,top,h);
                stage=4;
            }
        }
        float weight=1;
        if(stage==3) {
            // The ball and its receiver share the same spring displacement.
            const float load=std::sin(3.14159265f*time/flex);
            (bean?tapQ:tapP)=load;
            ballX=bean?qx:px;
            ballY=(bean?qy:py)+Character::headerDepth*load*(bean?k:h);
        } else if(stage==5) {
            const float u=std::min(1.f,time/join),blend=ease(u);
            weight=1-blend;
            float x,y;orbitCenter(p,x,y);
            ballX=px+(x-px)*blend;
            ballY=py+(y-py)*blend-std::min(.88f*h,6.f*(py-ceiling))*u*(1-u)*(1-u);
            if(time>=join) {
                p.motion.perform(Action::Happy);q.motion.perform(Action::Happy);
                stop(13+random()*14);
            }
        } else {
            if(stage==2)weight=ease(time/flight.duration);
            flight.sample(time,ballX,ballY);
        }
        p.headerWeight=q.headerWeight=weight;
    }
    float wakeGap=0;
    void tick(float dt, Character& p, Character& q,bool both,bool gravity,
              bool automatic,bool allowed,bool busy,bool green=true,bool canWake=true) {
        p.sleepTick();
        if(both)q.sleepTick();
        if(scene!=Free&&scene!=Nap&&(p.wantsSleep()||(both&&q.wantsSleep()))) {
            stop();
            p.stopTravel();
            if(both)q.stopTravel();
        }
        // Scene Nap previously never returned to Free. Wake one pet at a
        // time, including after a long focus session. trigger resets the
        // five-minute idle clock, so finishing the stretch cannot re-enter sleep.
        wakeGap=std::max(0.f,wakeGap-dt);
        napCooldown=std::max(0.f,napCooldown-dt);
        if(canWake&&!busy&&wakeGap<=0&&(scene==Free||scene==Nap)) {
            Character* sleeper=p.motion.rested()?&p:both&&q.motion.rested()?&q:nullptr;
            if(sleeper) {
                sleeper->motion.trigger(Action::Wake);
                wakeGap=1.7f; napCooldown=32;
                if(scene==Nap)stop();
                next=3.25f+2.5f*random();
            }
        }
        p.gesture.fade(dt);q.gesture.fade(dt);
        float gazeP=0,gazeQ=0,hug=0,tuck=0,aboveP=0,aboveQ=0,tapP=0,tapQ=0;
        int dir=side(p,q);
        bool pair=both&&!p.pos.projected()&&!q.pos.projected()&&p.pos.sameScreen(q.pos);
        if ((scene==Mirror||scene==Duet||scene==Spar||scene==Secret)&&(!pair||!gravity||p.asleep()||q.asleep())) stop();
        if(!pair&&(scene==Greet||scene==Chase||scene==Recall||scene==Rally||scene==Peek)) stop();
        if(automaticAct&&scene!=Nap&&(!automatic||!gravity||(!pair&&Pool::cast(act)!=1)))stop();
        const bool helping=scene==Secret&&secret==11&&!orbWipe&&round>0&&q.pos.walking();
        if(scene==Secret&&(!automatic||(stage==2&&(p.pos.moving()||(q.pos.moving()&&!helping)))))stop();
        if(scene==Rally&&(!green||!gravity||p.asleep()||q.asleep()||
           (passing&&(p.pos.moving()||q.pos.moving())))) stop();
        bool still=p.pos.grounded()&&!p.pos.moving()&&(!pair||(q.pos.grounded()&&!q.pos.moving()));
        if (scene==Free) {
            if(!pair)echo=0;
            if (echo>0&&pair) {
                float old=echo;echo-=dt;
                gazeP=lead?dir:0;gazeQ=lead?0:-dir;
                Character& listener=lead?p:q;
                if (touch==Body&&old>=1.32f&&echo<1.32f&&!listener.wantsSleep()&&!listener.pos.dragging())
                    listener.motion.perform(Action::Happy);
            }
            const bool canPlay=automatic&&gravity&&(allowed||queued)&&!busy&&
                !p.wantsSleep()&&(!pair||!q.wantsSleep());
            if(!canPlay||!pair)wall=0;
            if(canPlay)climbIn=std::max(0.f,climbIn-dt);
            if (canPlay&&still) {
                if(wall) {
                    if(q.pos.climb(wall,2.6f+1.8f*random()))climbIn=48+random()*22;
                    wall=0;
                    still=!q.pos.moving();
                }
                if(still)next-=dt*(next>8?2.3f:1.f);
                if (still&&next<=0) {
                    const bool demo=queued&&preview>=0&&pair;
                    const int ticket=demo?Pool::Prop+(preview==111?11:preview):
                        queued&&queuedAct>=0&&Pool::eligible(queuedAct,pair,green)?queuedAct:
                        deck.take(rng,pair,green,napCooldown<=0);
                    schedule(ticket,p,q,pair,green,demo,preview==111);
                } else if(still&&!queued&&next>3.3f&&(strollIn-=dt)<=0&&
                          (!pair||std::abs(p.pos.x()-q.pos.x())>=contact(p,q))) {
                    stroll(p,q,pair,dir);
                    still=!p.pos.moving()&&(!pair||!q.pos.moving());
                }
            }
            int apart=std::abs(q.pos.x()-p.pos.x());
            if (scene==Free&&pair&&still&&!busy&&gravity&&!p.wantsSleep()&&!q.wantsSleep()&&apart<contact(p,q)) {
                int target=beside(p,q,gap(p,q));
                if (std::abs(target-p.pos.x())>apart+3) q.pos.walkTo(target,1.65f);
                else if (automatic&&allowed) makeRoom(p,q,gap(p,q));
            }
        } else if(scene!=Nap) {
            time+=dt;
            if (pair&&scene!=Solo&&scene!=Vignette&&scene!=Legacy) { gazeP=.82f*dir;gazeQ=-.82f*dir; }
            if(visitor!=Nobody) {
                time=0;
                approach(dt,p,q,still,dir);
                aboveQ=std::clamp(float(q.pos.y()-p.pos.y())/q.pos.height(),0.f,1.f);
            } else if(scene==Withdraw){
                // A close-up gesture was interrupted while still touching.
                // Keep both facing the contact and let the real gait release
                // that contact before either one can start a new routine.
                if(!pair||!gravity||p.pos.dragging()||q.pos.dragging()||time>2.0f)stop();
                else if(still){
                    if(std::abs(q.pos.x()-p.pos.x())>=contact(p,q))stop();
                    else {
                        int distance=gap(p,q);
                        makeRoom(p,q,distance);
                        q.pos.walkTo(beside(p,q,distance),1.76f);
                    }
                }
            } else if(scene==Bedtime){
                if(!still)time=0;
                else if(!stage&&Pool::cast(act)==3){
                    const int distance=gap(p,q);
                    makeRoom(p,q,distance);
                    q.pos.walkTo(beside(p,q,distance),2.65f);
                    stage=1;time=0;
                }else if(time>=.47f){
                    scene=Nap;stage=0;time=0;
                    if(Pool::cast(act)&1)p.requestSleep();
                    if(Pool::cast(act)&2)q.requestSleep();
                }
            } else if(scene==Legacy) {
                int cast=Pool::cast(act);
                if((!(cast&1)||p.motion.action()==Action::Idle)&&
                   (!(cast&2)||q.motion.action()==Action::Idle))stop(9+random()*8);
            } else if(scene==Vignette) {
                if(stage==2){
                    if(time>=length())stop(9+random()*8);
                }else if(still) {
                    // Approach in world space before a duet. Allow the plum
                    // to settle after a long roll before the first beat.
                    const int distance=gap(p,q);
                    if(stage==0){
                        makeRoom(p,q,distance);
                        const int target=beside(p,q,distance);
                        if(std::abs(target-q.pos.x())>2)q.pos.walkTo(target,2.65f);
                        stage=1;time=0;
                    }else if(time>.43f){
                        if(std::abs(q.pos.x()-p.pos.x())<contact(p,q)-2)stop();
                        else {stage=2;time=0;}
                    }
                }else time=0;
            } else if(scene==Mirror||scene==Duet) {
                // Stay where the user put the pair. Only an overlap needs a
                // short step apart, and neither character leaves the ground.
                if (!still) time=0;
                else if (!stage) {
                    if (std::abs(p.pos.x()-q.pos.x())<contact(p,q))
                        q.pos.walkTo(beside(p,q,gap(p,q)),1.45f);
                    stage=1;time=0;
                } else if (scene==Mirror) {
                    p.gesture.mirror(time,false,dir);
                    q.gesture.mirror(time,true,-dir);
                    if(time>=6.2f) stop(15+random()*12);
                } else {
                    p.gesture.stretch(time,false,dir);
                    q.gesture.stretch(time,true,-dir);
                    if(time>=6.8f) stop(15+random()*12);
                }
            } else if(scene==Secret) {
                const int distance=secretGap(p,q);
                if(!stage&&still){
                    makeRoom(p,q,distance);
                    int goal=beside(p,q,distance);
                    if(q.pos.x()!=goal)q.pos.walkTo(goal,2.85f);
                    stage=1;time=0;
                }else if(stage==1&&still){
                    if(std::abs(std::abs(q.pos.x()-p.pos.x())-distance)>1)stop();
                    else {stage=2;time=0;}
                }else if(stage==2){
                    // Move the actual window with the planted crawl before
                    // turning the near foot up, then settle it before leaving.
                    if(secret==11&&!orbWipe){
                        const float advance=std::clamp(.07f*(float(p.pos.height())/q.pos.height()-1.65f),0.f,.25f);
                        if(!round&&time>=5.06f-advance){
                            const int close=wipeGap(p,q);
                            q.pos.walkTo(beside(p,q,close),std::max(.99f,1.9f*(distance-close)/q.pos.height()));
                            round=1;
                        }else if(round==1&&time>=8.40f){
                            q.pos.walkTo(beside(p,q,distance),std::max(1.15f,1.9f*(distance-wipeGap(p,q))/q.pos.height()));
                            round=2;
                        }
                    }
                    if(time>=(secret==11?9.6f:5.5f))stop(15+random()*15);
                }
            } else if(scene==Spar) {
                if (!stage&&still) {
                    const int distance=sparGap(p,q);
                    makeRoom(p,q,distance);
                    const int target=beside(p,q,distance);
                    const int travel=std::abs(target-q.pos.x());
                    if (travel>0)
                        q.pos.walkTo(target,std::clamp(travel/(1.9f*q.pos.height()),2.85f,6.5f));
                    stage=1;time=0;
                } else if(stage==1&&still) {
                    if(std::abs(std::abs(p.pos.x()-q.pos.x())-sparGap(p,q))>1)
                        stop();
                    else { stage=2;time=0; }
                } else if(stage==2) {
                    p.gesture.spar(time,false,dir);
                    q.gesture.spar(time,true,-dir);
                    if(time>=PartnerGesture::sparLength) {
                        q.pos.walkTo(beside(p,q,gap(p,q)),1.5f);
                        stop(18);
                    }
                }
            } else if(scene==Rally&&pair) {
                // Wait for an unoccluded satellite before switching windows.
                float h=float(p.pos.height()),k=float(q.pos.height());
                if(stage==0 && still) {
                    const int d=rallyGap(p,q);
                    makeRoom(p,q,d);
                    q.pos.walkTo(beside(p,q,d),3.15f);
                    stage=1;time=0;
                } else if (passing||(stage==1&&still&&
                           (p.orbit.point().z>.25f||std::abs(p.orbit.point().x)>1.02f))) {
                    volley(p,q,dir,tapP,tapQ);
                    gazeP=std::clamp((ballX-p.pos.x())/h,-1.f,1.f);
                    gazeQ=std::clamp((ballX-q.pos.x())/k,-1.f,1.f);
                    aboveP=std::clamp((p.pos.y()-ballY)/h,-.6f,1.f);
                    aboveQ=std::clamp((q.pos.y()-ballY)/k,-.5f,1.f);
                }
            } else if(scene==Peek&&pair) {
                if(stage==0) {
                    q.pos.walkTo(p.pos.x(),2.95f);stage=1;
                } else if(stage==1&&still) {
                    stage=2;time=0;
                } else if(stage==2) {
                    tuck=1;gazeP=-sign*std::sin(3.5f*time);
                    if (q.tuck>.85f) ++hiddenFrames;
                    if(time>.97f) {
                        q.pos.walkTo(p.pos.x()+sign*int(.54f*p.pos.height()),1.45f);
                        stage=3;time=0;
                    }
                } else if(stage==3) {
                    tuck=.78f;gazeP=-sign*.85f;gazeQ=-sign*.7f;
                    if(time>.95f) {q.pos.walkTo(p.pos.x(),1.65f);stage=4;time=0;}
                } else if(stage==4) {
                    tuck=1;gazeP=sign;
                    if(time>.80f) {
                        q.pos.walkTo(p.pos.x()+sign*std::max(gap(p,q),int(1.32f*p.pos.height())),2.1f);
                        stage=5;time=0;
                    }
                } else if(stage==5&&still) {
                    q.motion.perform(Action::Happy);p.motion.perform(Action::Happy);
                    stop(15+random()*12);
                }
                if(stage==1&&std::abs(q.pos.x()-p.pos.x())<p.pos.height()*.75f) tuck=1;
            } else if(scene==Chase&&pair) {
                // Reverse the roles on the return trip. If zy leads, it must
                // clear the landing spot before Prune starts moving that way.
                auto travel=[&](){
                    if(manualChase)p.pos.leapTo(landing,2.35f+random()*1.8f);
                    else p.pos.rollTo(landing);
                };
                if(stage==0&&time>.24f&&still) {
                    const int h=p.pos.height(), space=gap(p,q)+int(.15f*h);
                    const int lo=std::max(p.pos.minX(),q.pos.minX()-dir*space);
                    const int hi=std::min(p.pos.maxX(),q.pos.maxX()-dir*space);
                    if (lo>=hi) { stop();return; }
                    if (!round) sign=p.pos.x()<(lo+hi)/2?1:-1;
                    const int distance=std::min(int((4.6f+random()*1.3f)*h),
                                                int((hi-lo)*.9f));
                    const int full=std::clamp(p.pos.x()+sign*distance,lo,hi);
                    landing=std::clamp(p.pos.x()+(full-p.pos.x())/2,lo,hi);
                    lead=landing+dir*space;
                    if (sign==dir) q.pos.walkTo(lead,3.5f);
                    else travel();
                    time=0;stage=1;
                } else if(stage==1) {
                    if(sign==dir) {
                        if(!q.pos.moving()&&time>.22f) {
                            travel();
                            stage=2;
                        }
                    } else if(!p.pos.moving()&&p.pos.grounded()&&time>.4f) {
                        q.pos.walkTo(lead,3.5f);stage=2;
                    }
                } else if(stage==2&&still&&time>1.4f) {
                    if (++round<2) { sign=-sign;stage=0;time=0; }
                    else { start(Greet,p,q,true); }
                }
                aboveQ=std::clamp(float(q.pos.y()-p.pos.y())/q.pos.height(),0.f,1.f);
            } else if (scene==Solo) {
                if(stage==0&&time>.20f&&still) {
                    int x=p.pos.x()+sign*int(1.5f*p.pos.height());
                    if (pair) {
                        const int limit=q.pos.x()-dir*gap(p,q);
                        x=dir>0?std::min(x,limit):std::max(x,limit);
                    }
                    p.pos.rollTo(x);
                    stage=1;
                } else if(stage==1&&still) {
                    if (++round<2) {sign=-sign;stage=0;time=0;}
                    else stop(13+random()*16);
                }
            } else if (scene==Greet||scene==Recall) {
                if (stage==0 && still) {
                    int distanceWanted=scene==Greet?contact(p,q):gap(p,q);
                    makeRoom(p,q,distanceWanted);
                    int target=beside(p,q,distanceWanted);
                    if(std::abs(target-q.pos.x())>2) q.pos.walkTo(target,3.15f);
                    stage=1;
                } else if (stage==1&&still&&time>.28f) {
                    if (std::abs(q.pos.x()-p.pos.x())>gap(p,q)*1.14f) {
                        stage=0;time=0;return;
                    }
                    if (scene==Recall) stop(18);
                    else {stage=2;time=0;}
                } else if (stage==2) {
                    hug=std::min({1.f,time/.34f,std::max(0.f,(1.34f-time)/.34f)});
                    if (time>1.38f) {
                        p.motion.perform(Action::Happy);stage=3;
                    }
                } else if (stage==3&&time>1.66f) {
                    q.motion.perform(Action::Happy);stage=4;
                } else if(stage==4&&time>3.24f) {
                    q.pos.walkTo(beside(p,q,gap(p,q)),1.3f);
                    stop(13+random()*17);
                }
            } else if (scene==Celebrate) {
                if(stage<0){
                    gazeP=dir;gazeQ=-dir;
                    if(time>=.39f){p.motion.trigger(Action::Happy);time=0;stage=0;}
                }
                if (time>=.48f&&!stage) {
                    if(both) {
                        q.motion.perform(Action::Happy);
                        q.bean.celebrate();
                    }
                    stage=1;
                }
                if(time>2.8f) stop(18);
            }
        }
        if(p.asleep()) gazeP=0;
        if(q.asleep()) gazeQ=0;
        float k=1-std::exp(-10*dt);
        q.tuck+=k*(tuck-q.tuck);
        p.upward+=k*(aboveP-p.upward);q.upward+=k*(aboveQ-q.upward);
        if(passing) {p.catchBall=tapP;q.catchBall=tapQ;}
        else {
            p.headerWeight=q.headerWeight=0;
            p.catchBall+=k*(tapP-p.catchBall);q.catchBall+=k*(tapQ-q.catchBall);
        }
        p.attend(dt,gazeP,hug*dir);q.attend(dt,gazeQ,-hug*dir);
    }
};
}
