#pragma once
#include "friends.h"
#include "sculpt.h"
#include "sleep_styles.h"

namespace prune {
// The only clock driving the bedding is the pet's sleep state. Changing
// props never changes a window origin, walk target, or the natural nap timer.
struct Night {
    enum Kind { None, Pillow, Stars, Sofa, Bonnet };
    // Coordinates in bedding space after each actor's independently scaled pose.
    struct Rest {
        float x,height,rise;
        Pose pose;
        float feet()const{return rise+height*pose.lift*(1-pose.tuck);}
        float brow()const{return feet()+height*.762f*(1+pose.stretch)*(1-pose.tuck);}
    };
    struct Track {
        Kind kind=None;
        float time=0,out=0;
        int side=1;
        // One-sided compression of a solo cushion near a stationary neighbour.
        float shoulder=0;
        bool adjusting=false;
        slumber::Style style=slumber::Classic;
        slumber::Stage stage{};
        unsigned firstUp=0; // 1 Prune, 2 zy. Only the waking actor moves.
        float hush=0;
        float offsetP=0,offsetZ=0;
        bool shared() const {return kind==Sofa||kind==Bonnet;}
        bool cap() const {return kind==Stars||kind==Bonnet;}
        bool animating() const {return kind&&(adjusting||time<(shared()?6.65f:style?4.25f:3.34f)||out>0);}
        void tick(float dt,bool resting){
            if(!kind)return;
            time+=dt;
            if(!resting||out>0) {
                out+=dt;
                if(out>=.94f)*this={};
            }
        }
        static float ramp(float x,float a,float b){
            float u=std::clamp((x-a)/(b-a),0.f,1.f);
            return u*u*(3-2*u);
        }
        float enter(float a,float b)const{return ramp(time,a,b);}
        float pulse(float a,float b,float c)const{return enter(a,b)*(1-enter(b,c));}
        float strength()const{return 1-ramp(out,.02f,.92f);}
        float reveal()const{return enter(.22f,cap()?1.27f:1.52f)*(1-ramp(out,.26f,.91f));}
        float weight()const{return enter(shared()?1.56f:1.24f,shared()?2.62f:2.23f)*strength();}
        float play(float delay)const{
            const float a=time-delay;
            auto nudge=[&](float b){return ramp(a,b,b+.18f)*(1-ramp(a,b+.18f,b+.54f));};
            return nudge(1.92f)+nudge(2.92f)+.66f*nudge(3.79f);
        }
        float wobble()const{
            const float impact=std::max(0.f,time-(cap()?1.48f:shared()?2.06f:1.83f));
            const float damp=std::sin(10.4f*impact)*std::exp(-3.25f*impact);
            if(kind==Bonnet)return .66f*(play(.40f)-play(0))+.38f*damp;
            return (cap()?1.f:.86f)*damp+.035f*std::sin(1.75f*time)*weight();
        }
        // Keep physics anchored on the taskbar. The small pet sits on
        // the raised seat while the tall partner takes the deep hollow.
        int support(int height,int partner) const {
            if(!shared()||height>=partner)return 0;
            const float seat=style!=slumber::Classic?.489f*(partner-height):kind==Sofa?.325f*(partner-height):
                std::max(0.f,.63f*(partner-height)-.214f*partner);
            return int(std::lround(seat*enter(.74f,1.87f)*(1-ramp(out,.03f,.81f))));
        }
        float quietWake(bool bean,Pose& p)const{
            if(!hush||firstUp!=(bean?2u:1u))return 0;
            auto beat=[&](float a,float b,float c,float d){
                return hush*ramp(out,a,b)*(1-ramp(out,c,d));
            };
            const float toward=bean?-side:side;
            const float catchBreath=beat(.06f,.29f,.35f,.68f);
            const float check=beat(.26f,.48f,.61f,.91f);
            const float lower=beat(.46f,.65f,.68f,.90f);
            // Catch the stretch mid-yawn, then check the other pillow.
            // Keep the same contact point through the little bow.
            const Pose previous=p;
            p.stretch-=.052f*catchBreath+.025f*lower;
            p.pitch-=.12f*catchBreath+.065f*lower;
            p.roll+=toward*(.105f*catchBreath-.055f*check);
            p.eyeOpen+=check*(.72f-p.eyeOpen);
            p.gazeX+=check*(.93f*toward-p.gazeX);
            p.gazeY+=check*(-.34f-p.gazeY);
            p.yaw+=check*(.34f*toward-p.yaw);
            if(bean){
                // The outer pad pauses in mid-air. Plant the near one
                // first, letting the outer one down without a second tap.
                float& outer=toward>0?p.tapLeft:p.tapRight;
                float& inner=toward>0?p.tapRight:p.tapLeft;
                outer+=beat(.09f,.28f,.43f,.71f)*(.94f-outer);
                outer+=lower*(-.24f-outer);
                inner+=beat(.07f,.28f,.62f,.91f)*(-.4f-inner);
                p.mouth+=catchBreath*(.74f-p.mouth);
                p.lag-=.21f*lower;
            }
            slumber::keepSeat(p,previous,bean,bean?stage.k:stage.h);
            return bean?0:beat(0,.42f,.45f,.92f);
        }
        void positionHand(const Pose& p,OrbPoint& ball,OrbPoint hand,float weight,float cover)const{
            if(cover>0){
                // Cover the yawn, then withdraw on the outward side. Blend
                // targets first so the satellite only takes one arc home.
                weight=weight*(1-cover)+cover;
                float slip=ramp(out,.34f,.76f),w=cover/weight;
                hand.x+=w*(-side*(.19f+.68f*slip)-hand.x);
                hand.y+=w*(-.21f+.42f*slip-hand.y);
                hand.z+=w*(1.13f-hand.z);
            }
            slumber::guide(ball,hand,weight);
            slumber::clearHand(ball,p,weight);
            // The native shader also applies the plum's lift, shear
            // and a fraction of the stretch to the orbital hand.
            float dx=.52f*p.sway+p.bend,dy=2*p.lift+1.25f*p.stretch;
            float r=orbRadius*(1+p.orbPulse);
            float width=std::clamp(1.62f-3.f/stage.h,1.5f,1.56f);
            ball.x=std::clamp(ball.x,-width+r-dx,width-r-dx);
            ball.y=std::clamp(ball.y,-1.39f+r-dy,1.83f-r-dy);
        }
        float napPose(bool bean,Pose& base,const slumber::Duet& nap)const{
            slumber::blend(base,bean?nap.z:nap.p,enter(0,.38f)*strength());
            float cover=quietWake(bean,base);
            base.sway+=bean?offsetZ:offsetP;
            return cover;
        }
        void apply(bool bean,Pose& base,OrbPoint& ball)const{
            if(style!=slumber::Classic){
                auto nap=slumber::sample(style,time,out,side,stage);
                float cover=napPose(bean,base,nap);
                if(!bean){
                    nap.hand.x+=1.48f*offsetP;
                    positionHand(base,ball,nap.hand,nap.reach*enter(0,.38f),cover);
                }
                return;
            }
            const float t=time,d=bean?-side:side;
            const float b=std::sin((bean?1.76f:1.44f)*t+(bean?.67f:0.f));
            const bool couch=!cap();
            const bool bring=(bean==cap());
            const float bend=bring?pulse(.04f,.42f,1.10f):0;
            const float surprise=bring?0:enter(.45f,.87f)*(1-enter(1.42f,1.9f));
            const float push=bring?pulse(.48f,1.10f,1.74f):0;
            const float late=shared()&&bean?.22f:0;
            const float seat=enter(.88f+late,1.64f+late);
            const float landing=shared()?1.98f+late:1.83f;
            const float sink=pulse(landing-.25f,landing+.12f,landing+.57f);
            float delay=shared()?(kind==Bonnet?4.52f:2.65f)+(bean?.31f:0.f):1.92f;
            const float close=enter(delay,delay+.96f),settle=enter(delay-.33f,delay+1.14f);
            const float go=kind==Bonnet?play(bean?0:.40f):0;
            const float react=kind==Bonnet?play(bean?.40f:0):0;
            float laugh=kind==Bonnet?enter(1.8f,2.22f)*(1-enter(4.07f,4.56f))*(.4f+.6f*go):
                (shared()?pulse(1.26f,1.91f,2.57f):0);
            Pose p;
            p.stretch=.10f*surprise-.108f*bend+.07f*push-.054f*seat-.062f*settle
                     -.064f*sink+.064f*go-.069f*react+.010f*b;
            p.stretch=std::clamp(p.stretch,-.174f,.12f);
            p.gazeX=d*(.62f*surprise+.48f*(go+react)-.51f*bend);
            p.gazeY=-.72f*bend+.64f*(surprise+push)-.24f*settle;
            p.pitch=.09f*surprise-.121f*bend+.072f*push+.018f*settle;
            p.yaw=d*(.40f*surprise-.36f*bend+.26f*go+.18f*react);
            p.eyeOpen=1+.42f*surprise-.81f*close-.74f*laugh-.46f*bend;
            p.eyeWide=1+.24f*surprise+.156f*close+.12f*laugh;
            p.curl=close-laugh+.36f*bend;
            p.bend=d*(.043f*push-.044f*bend+.048f*go-.053f*react);
            if(bean) {
                p.roll=d*(.09f*bend+.085f*react-.09f*go-.101f*settle);
                p.mouth=.85f*surprise+.75f*pulse(delay-.72f,delay-.18f,delay+.33f);
                p.lag=.39f*sink+.52f*go-.35f*react+.053f*b;
                p.tapLeft=push+.8f*pulse(1.16f,1.39f,1.76f)*(cap()?1:0);
                p.tapRight=.83f*push;
                (d>0?p.tapRight:p.tapLeft)+=.91f*go;
                p.bend+=.035f*d*settle;
                p.tuck=(couch?.045f:.105f)*settle;
                p.sway=.035f*d*settle;
                if(kind==Stars){
                    // Straighten the forehead under the cuff as the two
                    // front lobes let go. Keep the low, sleepy posture.
                    p.roll+=.094f*d*settle;
                    p.bend-=.031f*d*settle;
                    p.sway-=.032f*d*settle;
                }
            } else {
                p.roll=d*(.26f*bend-.18f*push+.16f*surprise-.28f*go+.27f*react-
                    (kind==Pillow?1.03f:kind==Sofa?.63f:.22f)*settle);
                p.sway=d*(.023f*go-.023f*react+.026f*settle);
                // Let the satellite disappear behind the sleeper instead
                // of orbiting across closed eyes and through the hat.
                const float hide=enter(.31f,1.88f)*strength();
                ball.x*=1-hide;ball.y*=1-hide;
                ball.z+=(-1.37f-ball.z)*hide;
                p.orbPulse=-.44f*hide;
            }
            if(kind==Bonnet){
                // zy ducks and bumps the left side of the hat. Prune
                // catches the brim, shuffles in and nudges it back.
                p.sway+=d*(.074f*go-.066f*react);
                p.roll+=d*(.12f*react-.065f*go);
                p.lift=(bean?.068f:.090f)*go;
                p.eyeOpen+=.32f*react;
                p.yaw+=.21f*d*go;
                if(bean)(d>0?p.tapRight:p.tapLeft)=go-.85f*react;
            }
            if(couch){
                float hit=std::max(0.f,t-landing);
                p.lift=.142f*seat+.165f*pulse(.82f+late,1.47f+late,landing+.06f)
                    -.031f*std::sin(11.f*hit)*std::exp(-4.55f*hit);
                p.roll+=.048f*d*sink;
                p.lag+=.18f*sink;
            }
            p.tapLeft=std::clamp(p.tapLeft,-1.f,1.f);
            p.tapRight=std::clamp(p.tapRight,-1.f,1.f);
            const float w=enter(0,.27f)*strength();
            for(auto field:{&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::stretch,&Pose::lift,
                &Pose::sway,&Pose::bend,&Pose::eyeOpen,&Pose::eyeWide,&Pose::gazeX,&Pose::gazeY,
                &Pose::curl,&Pose::mouth,&Pose::lag,&Pose::tuck,&Pose::tapLeft,&Pose::tapRight,
                &Pose::orbPulse,&Pose::irritation,&Pose::rub,&Pose::dab})
                base.*field+=w*(p.*field-base.*field);
            float cover=quietWake(bean,base);
            if(cover>0)positionHand(base,ball,{},0,cover);
        }
    };
    Track plum,bean;
    slumber::Album album;
    void conditions(const life::Life& lives,int hour,bool green){
        album.conditions(lives,hour,green);
    }
    unsigned finishing=0; // one partner can stay asleep as the other gets up
    bool animating()const{return plum.animating()||bean.animating();}
    bool active()const{return plum.kind||bean.kind;}
    bool needsRoom(const Character& p,const Character& z,bool both,const Friendship& f)const{
        if(!both||!p.pos.sameScreen(z.pos)||p.pos.dragging()||z.pos.dragging()||
           plum.shared()||(!p.asleep()&&plum.kind!=Pillow))return false;
        if(f.scene==Friendship::Nap&&(f.act==MoveDeck::SleepBoth||f.act==MoveDeck::TwinCap||
           (f.act<0&&z.wantsSleep())))return false;
        float baseP=p.pos.y()+.5f*p.pos.height(),baseZ=z.pos.y()+.5f*z.pos.height();
        return baseZ>baseP-.86f*p.pos.height()&&baseZ-z.pos.height()<baseP;
    }
    void tick(float dt,const Character& p,const Character& z,bool both,const Friendship& f,unsigned reserved=0) {
        const int side=Friendship::side(p,z);
        bool a=!(reserved&1)&&p.asleep()&&!p.pos.dragging()&&!p.pos.moving();
        bool b=!(reserved&2)&&both&&z.asleep()&&!z.pos.dragging()&&!z.pos.moving();
        const bool dragP=p.motion.action()==Action::Drag,dragZ=z.motion.action()==Action::Drag;
        const unsigned mask=unsigned(a)+2u*unsigned(b);
        auto adjacent=[&](float reach){
            const int distance=std::abs(p.pos.x()-z.pos.x());
            return p.pos.sameScreen(z.pos)&&
                std::abs(p.pos.y()+.5f*p.pos.height()-z.pos.y()-.5f*z.pos.height())<3&&
                distance>=.90f*Friendship::contact(p,z)&&distance<=reach*Friendship::gap(p,z);
        };
        // A shared mattress can fold away after either actor wakes. The
        // same gesture also works for two nearby, independent cushions.
        if(active()&&(mask!=3||plum.hush||bean.hush)){
            const bool nearby=both&&!reserved&&!dragP&&!dragZ&&!p.pos.moving()&&!z.pos.moving()&&
                !p.pos.dragging()&&!z.pos.dragging()&&adjacent(1.4f);
            if(nearby&&(mask==1||mask==2)){
                const bool little=mask==1;
                auto& bed=little&&!plum.shared()?bean:plum;
                const auto& other=forActor(!little);
                const auto& awake=little?z:p;
                if(bed.kind&&other.kind&&bed.side==side&&!bed.animating()&&!other.animating()&&
                   awake.motion.action()==Action::Wake&&!awake.motion.touchedAwake()){
                    bed.firstUp=little?2:1;
                    bed.hush=1;
                }
            }
            for(auto* bed:{&plum,&bean})if(bed->hush){
                const auto& awake=bed->firstUp==1?p:z;
                if(!nearby||side!=bed->side||awake.motion.action()!=Action::Wake||awake.motion.touchedAwake())
                    bed->hush=0;
                else if(mask!=3-bed->firstUp||bed->hush<1)
                    bed->hush=std::max(0.f,bed->hush-dt/.15f);
            }
        }
        finishing&=mask;
        if(plum.shared()&&mask!=3)finishing|=mask;
        if(plum.shared()&&(!both||dragP||dragZ||!p.pos.sameScreen(z.pos)))plum={};
        if(dragP)plum={};
        if(!both||dragZ)bean={};
        bool together=a&&b&&adjacent(1.21f);
        // "Sleep together" can also arrive directly from the menu with
        // no move ticket. Never shift the windows to force a shared pose.
        if(together&&!active()&&!finishing&&f.scene==Friendship::Nap&&
           (f.act==MoveDeck::SleepBoth||f.act==MoveDeck::TwinCap||f.act<0)) {
            plum={f.act==MoveDeck::TwinCap?Bonnet:Sofa,0,0,side};
            plum.style=album.draw(2);
            plum.stage.recallCatch=album.recallCatch;plum.stage.dreamSeed=album.random;
        }
        if(!plum.kind&&a&&!(finishing&1)){
            plum={Pillow,0,0,side};
            plum.style=album.draw(0);
            plum.stage.recallCatch=album.recallCatch;plum.stage.dreamSeed=album.random;
        }
        if(!plum.shared()&&!bean.kind&&b&&!(finishing&2)){
            bean={Stars,0,0,side};
            bean.style=album.draw(1);
            bean.stage.recallCatch=album.recallCatch;bean.stage.dreamSeed=album.random;
        }
        if(plum.kind==Pillow){
            // Fold just the occupied armrest if zy is asleep, pinned by a
            // monitor edge or still stepping back. Never move the sleeper.
            float desired=0;
            if(!reserved&&needsRoom(p,z,both,f)){
                float missing=Friendship::pillowGap(p,z)-std::abs(z.pos.x()-p.pos.x());
                desired=side*std::clamp(missing/p.pos.height(),0.f,.29f);
            }
            plum.shoulder+=(desired-plum.shoulder)*(1-std::exp(-dt*16));
            plum.adjusting=std::abs(plum.shoulder-desired)>.001f;
            if(!plum.adjusting)plum.shoulder=desired;
        }
        plum.tick(dt,a&&(!plum.shared()||b));
        bean.tick(dt,b);
        if(plum.shared()){
            int h=p.pos.height(),k=z.pos.height();
            plum.stage={float(h),float(k),float(std::abs(p.pos.x()-z.pos.x())),
                        float(plum.support(h,k)),float(plum.support(k,h)),false,
                        plum.stage.recallCatch,plum.stage.dreamSeed};
            plum.offsetP=plum.offsetZ=0;
            // A close pair loses clearance if the two safe poses are
            // independently faded into the actors' ordinary wake motions.
            // Resolve that short transition once, without moving a window.
            if(plum.style&&plum.side==side&&(plum.time<.38f||plum.out>0)&&
               plum.stage.apart<=Friendship::gap(p,z)){
                Pose fruit=p.pose(),octo=z.pose();
                auto nap=slumber::sample(plum.style,plum.time,plum.out,plum.side,plum.stage);
                plum.napPose(false,fruit,nap);plum.napPose(true,octo,nap);
                float x=fruit.sway,y=octo.sway;
                float w=plum.enter(0,.22f)*(1-Track::ramp(plum.out,.52f,.92f));
                slumber::separate(fruit,octo,plum.side,plum.stage,w);
                plum.offsetP=fruit.sway-x;plum.offsetZ=octo.sway-y;
            }
        }else{
            if(plum.kind)plum.stage.h=float(p.pos.height());
            if(bean.kind)bean.stage.k=float(z.pos.height());
        }
    }
    const Track& forActor(bool little) const {return little&&!plum.shared()?bean:plum;}
};
void bedCushion(sculpt::Mesh&,const Night::Track&,float,float,const Night::Rest&,const Night::Rest&);
void bedCap(sculpt::Mesh&,const Night::Track&,float,float,const Night::Rest&,const Night::Rest&);
void sleepBed(sculpt::Mesh&,const Night::Track&,float,float,const Night::Rest&,const Night::Rest&);
inline void bedding(sculpt::Mesh& mesh,const Night::Track& bed,float cx,float floor,
                    const Night::Rest& prune,const Night::Rest& zy){
    if(bed.style)sleepBed(mesh,bed,cx,floor,prune,zy);
    else if(bed.cap())bedCap(mesh,bed,cx,floor,prune,zy);
    else bedCushion(mesh,bed,cx,floor,prune,zy);
}
}
