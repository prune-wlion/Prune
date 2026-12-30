#include "friends.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace prune;

namespace {
constexpr float frame=1.f/60;

void valid(Pose v) {
    assert(v.eyeOpen>=.15f&&v.eyeOpen<=1.5f&&v.eyeWide>=.5f&&v.eyeWide<=1.4f);
    assert(std::abs(v.curl)<=1&&std::abs(v.lag)<=1&&std::abs(v.gazeX)<=1&&std::abs(v.gazeY)<=1);
    assert(std::abs(v.yaw)<=.71f&&std::abs(v.roll)<=.15f&&std::abs(v.pitch)<=.20f);
    assert(v.stretch>=-.17f&&v.stretch<=.12f&&v.lift>=0&&v.lift<=.063f);
}

Pose animate(Character& q,float dt=frame,bool focus=false,bool nearby=false) {
    q.motion.quiet(focus);
    q.motion.tick(dt,.74f,.12f,nearby,0,0);
    q.beanTick(dt,nearby,focus,false);
    const auto v=q.pose();
    valid(v);
    return v;
}

void portraits() {
    Character q;
    q.little=true;
    q.motion=Motion(349);
    for(int id=0;id<10;++id) {
        Pose still=beanPortrait(id);
        valid(still);
        q.beanExpression(id);
        int jumps=0;
        float high=0, previous=0;
        bool lag=false,portraitMatched=false;
        for(int i=0;i<235;++i) {
            const auto v=animate(q);
            assert(q.beanState()==id);
            if (previous==0&&v.lift>0) ++jumps;
            previous=v.lift;
            high=std::max(high,v.lift);
            lag|=std::abs(v.lag)>.03f;
            // Allow a natural blink in any one frame. Surprise settles quickly
            // while the tired face dips into a deeper nod before straightening.
            if((id==BeanMotion::Surprise&&i>9&&i<29)||
               (id!=BeanMotion::Surprise&&i>111&&i<172)) {
                portraitMatched|=std::abs(v.eyeOpen-still.eyeOpen)<.01f&&
                    std::abs(v.curl-still.curl)<.01f&&std::abs(v.eyeWide-still.eyeWide)<.01f;
                if(id==BeanMotion::Focused) assert(v.eyeOpen>.60f&&v.eyeOpen<.62f&&v.roll==0);
                if(id==BeanMotion::Sleeping) assert(v.stretch<-.1f&&v.curl>.99f);
                if(id==BeanMotion::Relaxed) assert(v.stretch>-.01f&&v.curl>.65f);
            }
        }
        assert(portraitMatched);
        if(id==BeanMotion::Joy) assert(jumps==1&&high>.058f&&lag);
        else assert(jumps==0);
        for(int i=0;i<46;++i) animate(q);
        if(id==BeanMotion::Sleeping) {
            assert(q.beanState()==id&&q.asleep());
            q.motion.trigger(Action::Click);
            for(int i=0;i<42;++i) animate(q);
            assert(!q.asleep()&&q.pose().eyeOpen>.7f);
        } else assert(q.beanState()==BeanMotion::Idle);
    }
    for(int i=0;i<28;++i) animate(q,frame,false,true);
    assert(q.beanState()==BeanMotion::Curious&&q.pose().gazeX>.4f);
    for(int i=0;i<90;++i) animate(q,frame,false,true);
    assert(q.beanState()==BeanMotion::Listening);
    for(int i=0;i<640;++i) {
        const Pose v=q.pose();
        q.beanExpression((7*i)%10);
        const auto w=animate(q);
        assert(std::abs(w.eyeOpen-v.eyeOpen)<.10f&&std::abs(w.stretch-v.stretch)<.04f);
    }
    q.beanExpression(BeanMotion::Joy);
    for(int i=0;i<24;++i) animate(q);
    assert(q.pose().lift>.060f);
    q.beanExpression(BeanMotion::Sleeping);
    float height=q.pose().lift;
    for(int i=0;i<10;++i) {
        const Pose v=animate(q);
        assert(v.lift<=height);
        height=v.lift;
    }
    assert(height==0);
    q.resetBean();
    assert(q.beanState()==BeanMotion::Idle&&q.pose().eyeOpen==1);
}

void dragResponse() {
    for(int fps:{30,60,120}) for(bool focus:{false,true}) {
        Character q;
        q.little=true;
        q.motion=Motion(349);
        q.motion.quiet(focus);
        const float dt=1.f/fps;
        auto step=[&](float vx=0,float vy=0) {
            q.motion.tick(dt,0,0,false,vx,vy);
            q.beanTick(dt,false,focus,false);
            const Pose v=q.pose();
            valid(v);
            assert(v.irritation>=0&&v.irritation<=1&&std::abs(v.rub)<=1&&v.lift==0);
            assert(v.dab>=0&&v.dab<=1);
            return v;
        };
        for(int i=0;i<fps;++i) step();
        q.motion.trigger(Action::Click,.12f,.25f);
        for(int i=0;i<2*fps;++i) {
            const auto v=step();
            assert(v.irritation==0&&v.rub==0&&v.dab==0);
        }

        // Holding the mouse still must not reduce the struggle to an initial
        // recoil. Require a full swing on each side in both halves of the hold.
        q.motion.trigger(Action::Drag);
        for(int half=0;half<2;++half) {
            float lowRoll=0,highRoll=0,lowYaw=0,highYaw=0,lowRub=0,highRub=0;
            float narrow=1,wide=0;
            for(int i=0;i<fps*9/10;++i) {
                const auto v=step();
                if(!half&&(i+1)*dt<.25f) continue;
                assert(v.irritation>.60f&&v.eyeOpen<.68f);
                lowRoll=std::min(lowRoll,v.roll); highRoll=std::max(highRoll,v.roll);
                lowYaw=std::min(lowYaw,v.yaw); highYaw=std::max(highYaw,v.yaw);
                lowRub=std::min(lowRub,v.rub); highRub=std::max(highRub,v.rub);
                narrow=std::min(narrow,v.eyeOpen); wide=std::max(wide,v.eyeOpen);
            }
            assert(lowRoll<-.085f&&highRoll>.085f&&lowYaw<-.22f&&highYaw>.22f);
            assert(lowRub<-.55f&&highRub>.55f&&narrow<.39f&&wide-narrow>.13f);
        }
        q.motion.trigger(Action::Release);
        assert(step().irritation>.35f);
        for(int i=1;i<fps;++i) {
            const auto v=step();
            if((i+1)*dt>=.25f) assert(v.irritation==0&&v.rub==0&&v.dab==0);
        }
        assert(q.pose().eyeOpen>.55f&&std::abs(q.pose().roll)<.11f);

        // Feed the same velocities in heights per second that app.cpp uses.
        q.motion.trigger(Action::Drag);
        for(float vx:{-14.f,14.f,-14.f,14.f})
            for(int i=0;i<fps/2;++i) step(vx,-vx*.5f);
        q.motion.trigger(Action::Release,14,-7);
        for(int i=0;i<fps;++i) step();
        assert(q.pose().irritation==0&&q.pose().rub==0&&q.pose().dab==0);
    }
    std::puts("PASS: zy stationary and moving drag, release and ordinary click, "
              "with and without focus at 30, 60 and 120 Hz.");
}

void longFocus() {
    Character p,q;
    q.little=true;q.motion=Motion(182);
    q.beanExpression(BeanMotion::Shy);
    float low=1,high=-1,minLook=1,maxLook=-1;
    int blinks=0;
    bool closed=false;
    for(float time=0;time<375;) {
        const float dt=q.bean.active()?frame:q.asleep()?1.f/3:1.f/12;
        time+=dt;
        auto v=animate(q,dt,true);
        assert(q.beanState()==BeanMotion::Focused&&v.lift==0);
        if(time>310) {
            assert(q.asleep()); // The generic idle clock elapsed during focus.
            low=std::min(low,v.stretch);high=std::max(high,v.stretch);
            minLook=std::min(minLook,v.gazeX);maxLook=std::max(maxLook,v.gazeX);
            if(!closed&&v.eyeOpen<.28f) ++blinks;
            closed=v.eyeOpen<.28f;
            assert(v.roll==0&&v.eyeOpen<=.62f&&std::abs(v.pitch)<.04f);
        }
    }
    assert(blinks>=10&&high-low>.01f&&maxLook-minLook>.1f);

    Friendship play;
    play.start(Friendship::Celebrate,p,q,true);
    assert(p.motion.action()==Action::Happy&&q.motion.action()!=Action::Happy);
    float highJump=0;
    int jumps=0,first=-1;
    bool airborne=false;
    for(int i=0;i<180;++i) {
        play.tick(frame,p,q,true,true,false,false,false);
        q.motion.tick(frame,0,0,false,0,0);
        q.beanTick(frame,false,false,play.scene!=Friendship::Free);
        if (first<0&&q.beanState()==BeanMotion::Joy) first=i;
        const auto v=q.pose();
        valid(v);
        if(!airborne&&v.lift>0) ++jumps;
        airborne=v.lift>0;
        highJump=std::max(highJump,v.lift);
    }
    assert(first>=26&&first<=31&&jumps==1&&highJump>.058f&&!airborne);
    assert(play.scene==Friendship::Free);
}

void shuffledGames() {
    using D=MoveDeck;
    static_assert(D::Bean-D::Plum==15 && D::Together-D::Bean==15 && D::PlumFace-D::Together==15);
    std::set<unsigned> orders;
    for(unsigned seed=1;seed<=128;++seed) {
        unsigned rng=seed*2654435761u;
        for(bool both:{true,false})for(bool green:{true,false})for(bool nap:{true,false}) {
            D deck;
            int previous=-1;
            std::array<bool,D::Count> eligible{};
            int total=0;
            for(int k=0;k<D::Count;++k){
                const bool plum=k<D::Bean||(k>=D::PlumFace&&k<D::BeanFace)||k==D::Roam||
                                (k>=D::Jump&&k<D::BeanRest);
                const bool bean=(k>=D::Bean&&k<D::Together)||(k>=D::BeanFace&&k<D::Prop)||
                                (k>=D::BeanRest&&k<=D::BeanDeadpan);
                if(k<=D::BeanDeadpan)assert(D::cast(k)==(plum?1:bean?2:3));
                eligible[k]=D::eligible(k,both,green,nap);
                if(k<=D::BeanDeadpan)
                    assert(eligible[k]==((both||plum)&&(green||k!=D::Rally)&&(nap||k!=D::SleepBoth)));
                if(both&&green&&nap)assert(eligible[k]);
                total+=eligible[k];
            }
            for(int n=0;n<3;++n) {
                std::array<bool,D::Count> seen{};
                unsigned order=0;
                for(int i=0;i<total;++i) {
                    int ticket=deck.take(rng,both,green,nap);
                    assert(ticket>=0&&ticket<D::Count&&eligible[ticket]);
                    assert(ticket!=previous&&!seen[ticket]);
                    seen[ticket]=true;
                    previous=ticket;
                    order=order*D::Count+ticket;
                }
                assert(seen==eligible && deck.played==seen);
                orders.insert(order);
            }
        }
        // Switching availability must preserve the unplayed tickets.
        D pool;
        int remaining=0;
        for(int i=0;i<D::Count;++i)remaining+=D::eligible(i,true,false,false);
        for(int i=0;i<9;++i)pool.take(rng,false,false,false);
        for(int i=9;i<remaining;++i)pool.take(rng,true,false,false);
        for(int i=0;i<D::Count;++i)assert(pool.played[i]==D::eligible(i,true,false,false));
        assert(pool.take(rng,true,true,false)==D::Rally);
        for(int i=remaining+1;i<D::Count;++i) {
            const int slot=pool.take(rng,true,true,true);
            assert(!D::eligible(slot,true,true,false));
        }
        for(bool shown:pool.played)assert(shown);
    }
    assert(orders.size()>50);
}

struct Pair {
    Friendship play;
    Character p,q;
    explicit Pair(int dir) {
        q.little=true;q.pos.crawler(true);
        p.motion=Motion(829);q.motion=Motion(419);
        for (auto* pet:{&p,&q}) {
            pet->pos.gravity(true);
            pet->pos.restore(950+(pet->little?dir*123:0),1079,pet->dip(100),true);
        }
    }
    void step(float dt) {
        play.tick(dt,p,q,true,true,false,false,false);
        for (auto* pet:{&p,&q}) {
            pet->pos.tick(dt);
            pet->motion.quiet(true);
            pet->motion.tick(dt,0,0,false,0,0);
            pet->beanTick(dt,false,false,play.scene!=Friendship::Free);
            assert(pet->pos.grounded()&&!pet->pos.moving()&&pet->pose().lift==0);
            valid(pet->pose());
        }
    }
};

void napCycles() {
    using F=Friendship;
    // Eight ticks per second gives an exact 300 s boundary for natural sleep.
    struct Night : Pair {
        bool both=true, automatic=true, allowed=true, busy=false, canWake=true;
        Night() : Pair(1) {}
        void advance(int ticks=1) {
            constexpr float dt=.125f;
            while(ticks-- > 0) {
                play.tick(dt,p,q,both,true,automatic,allowed,busy,true,canWake);
                for(auto* pet:{&p,&q}) {
                    if(pet->little&&!both) continue;
                    pet->pos.tick(dt);
                    const bool game=play.scene!=F::Free;
                    pet->motion.quiet(game||!automatic||busy);
                    pet->motion.tick(dt,0,0,false,0,0);
                    pet->beanTick(dt,false,false,game);
                }
            }
        }
    };
    bool pFirst=false,qFirst=false;
    for(unsigned seed=1;seed<=12;++seed) {
        Night n;
        n.play.rng=seed*2654435761u;
        n.p.motion=Motion(seed*829);
        n.q.motion=Motion(seed*419);
        if(seed==1) {
            n.allowed=false;
            n.advance(300*8-1);
            assert(!n.p.asleep()&&!n.q.asleep());
            n.advance();
            n.allowed=true;
        } else n.play.start(F::Nap,n.p,n.q,true);
        assert(n.p.asleep()&&n.q.asleep());
        int pWake=0,qWake=0,t=0;
        while(!n.play.games&&t<47*8) {
            n.advance();
            ++t;
            if(!pWake&&!n.p.asleep()) {
                assert(n.p.motion.action()==Action::Wake);
                pWake=t;
            }
            if(!qWake&&!n.q.asleep()) {
                assert(n.q.motion.action()==Action::Wake&&n.q.beanState()!=BeanMotion::Sleeping);
                qWake=t;
            }
            if(!pWake||!qWake) assert(!n.play.games);
        }
        for(int wake:{pWake,qWake}) assert(wake>=25*8&&wake<=39*8+1);
        assert(std::abs(pWake-qWake)>=13);
        pFirst|=pWake<qWake;
        qFirst|=qWake<pWake;
        const int wait=t-std::max(pWake,qWake);
        assert(n.play.games==1&&n.play.scene!=F::Nap&&wait>=3*8-1&&wait<=6*8+1);
    }
    assert(pFirst&&qFirst);

    Night zy;
    zy.allowed=false; // Suppress scheduling only. Sleep must still expire.
    zy.q.beanExpression(BeanMotion::Sleeping);
    zy.advance(25*8-1);
    assert(!zy.p.asleep()&&zy.q.asleep());
    zy.advance(25*8);
    assert(!zy.q.asleep()&&zy.q.beanState()!=BeanMotion::Sleeping&&!zy.play.games);

    Night solo;
    solo.both=false;
    solo.p.motion.trigger(Action::Sleep);
    solo.q.beanExpression(BeanMotion::Sleeping); // Hidden zy cannot block Prune.
    for(int t=0;t<46*8&&!solo.play.games;++t) solo.advance();
    assert(!solo.p.asleep()&&solo.play.games==1&&solo.play.scene!=F::Free);
    assert(solo.play.act>=0&&MoveDeck::cast(solo.play.act)==1);

    for(bool busy:{false,true}) {
        Night n;
        n.play.start(F::Nap,n.p,n.q,true);
        n.busy=busy;
        n.canWake=busy; // Isolate the busy and canWake gates.
        n.advance(50*8);
        assert(n.p.asleep()&&n.q.asleep()&&!n.play.games);
        n.busy=false;
        n.canWake=true;
        n.automatic=false;
        n.advance(60*8);
        assert(!n.p.asleep()&&!n.q.asleep()&&n.play.scene==F::Free&&!n.play.games);
    }
    std::puts("PASS: natural and paired naps, independent wake, resumed play, zy-only sleep, "
              "solo, deferred wake and disabled autoplay.");
}

void stillNaps() {
    using F=Friendship;
    for(auto scene:{F::Greet,F::Chase,F::Recall,F::Peek,F::Rally,F::Spar,
                    F::Mirror,F::Duet,F::Secret,F::Solo,F::Vignette,F::Legacy}) {
        Pair pair(1);
        auto& p=pair.p;auto& q=pair.q;auto& f=pair.play;
        q.motion.quiet(true);
        q.motion.tick(Motion::sleepAfter-.125f,0,0,false,0,0);
        f.start(scene,p,q,true);
        p.pos.rollTo(600);q.pos.walkTo(1600,3);
        p.pos.tick(.2f);q.pos.tick(.2f);q.gait=.91f;
        assert(p.pos.rolling()&&q.pos.walking()&&q.pos.vx()>0);
        q.motion.tick(.125f,0,0,false,0,0);
        q.beanTick(.125f,false,false,true);
        assert(q.asleep()&&q.beanState()==BeanMotion::Sleeping);
        assert(q.gait==0&&q.pos.vx()==0&&!q.pos.walking()&&!q.pos.moving());
        const int x=q.pos.x();
        f.tick(frame,p,q,true,true,true,true,false);
        assert(f.scene==F::Free&&!p.pos.moving());
        f.start(scene,p,q,true);
        q.pos.walkTo(1800,3); // Even an early external request must not move the sleeper.
        for(int i=0;i<90;++i) {
            f.tick(frame,p,q,true,true,true,true,false);
            q.pos.tick(frame);
            assert(f.scene==F::Free&&q.asleep()&&q.pos.x()==x&&!q.pos.moving());
        }
    }
    for(int kind:{0,1,2}) {
        Pair pair(-1);
        auto& q=pair.q;
        q.pos.walkTo(300,3);q.pos.tick(.35f);q.gait=-1;
        if(kind==1)q.pos.stopWalk(); // residual inertial velocity after a menu opens
        assert(q.pos.vx()<0);
        if(kind==2)pair.play.start(F::Nap,pair.p,q,true);
        else q.beanExpression(BeanMotion::Sleeping);
        assert(q.asleep()&&q.gait==0&&q.pos.vx()==0&&!q.pos.moving());
        q.motion.trigger(Action::Click);animate(q);
        assert(!q.wantsSleep()&&q.motion.action()==Action::Wake);
    }
    for(bool wall:{false,true}) {
        Pair pair(1);
        auto& p=pair.p;auto& q=pair.q;
        p.pos.bounce(-1);
        if(wall) {
            q.pos.restore(q.pos.maxX(),q.pos.floorY(),q.dip(100),true);
            assert(q.pos.climb(1,3));
        } else {
            q.pos.grab(q.pos.x(),q.pos.y());
            q.pos.drag(q.pos.x(),q.pos.y()-120,.04f);q.pos.release(0);
            assert(q.pos.thrown());
        }
        pair.play.start(F::Nap,p,q,true);
        for(int i=0;i<7*60;++i) {
            pair.play.tick(frame,p,q,true,true,true,true,false);
            for(auto* pet:{&p,&q}) {
                pet->sleepTick();
                pet->pos.tick(frame);
                pet->motion.tick(frame,0,0,false,0,0);
                pet->sleepTick();
                pet->beanTick(frame,false,false,true);
                assert(pet->wantsSleep()&&pet->asleep()==pet->pos.grounded());
                if(pet->little)assert((q.beanState()==BeanMotion::Sleeping)==q.asleep());
                if(pet->asleep())assert(!pet->pos.moving()&&pet->gait==0);
            }
        }
        assert(p.asleep()&&q.asleep()&&!q.pos.clingSide()&&!q.pos.thrown());
    }
    {
        Pair hop(1);
        auto& zy=hop.q;
        zy.beanExpression(BeanMotion::Joy);
        for(int i=0;i<24;++i)animate(zy);
        assert(zy.pos.grounded()&&zy.pose().lift>.03f);
        zy.beanExpression(BeanMotion::Sleeping);
        assert(zy.wantsSleep()&&!zy.asleep()&&zy.beanState()!=BeanMotion::Sleeping);
        for(int i=0;i<60;++i) {
            animate(zy);
            if(zy.asleep())assert(zy.pose().lift<=.0001f);
        }
        assert(zy.asleep()&&zy.beanState()==BeanMotion::Sleeping);
    }
    Pair pair(1);
    auto& q=pair.q;
    q.motion.trigger(Action::Rest);
    q.pos.walkTo(1700,2);
    for(int i=0;i<100;++i) {
        q.pos.tick(frame);animate(q);
        assert(q.pos.walking()&&q.beanState()!=BeanMotion::Sleeping&&q.beanState()!=BeanMotion::Relaxed);
    }
    std::puts("PASS: sleep stops gait and inertia, interrupts games and waits for wall slides and throws.");
}

void quietGames() {
    using F=Friendship;
    for(auto game:{F::Mirror,F::Duet}) {
        for(int dir:{-1,1}) for(float fps:{12.f,30.f,60.f,144.f}) {
            Pair pair(dir);
            auto& play=pair.play;
            play.start(game,pair.p,pair.q,true);
            const float dt=1/fps;
            float t=0,firstP=0,firstQ=0,secondP=0,secondQ=0;
            bool sharedSmile=false,upP=false,upQ=false,closedP=false,closedQ=false;
            while(play.scene!=F::Free) {
                pair.step(dt);t+=dt;
                assert(t<7.2f);
                const auto p=pair.p.pose(),q=pair.q.pose();
                assert(pair.p.pos.x()==950&&pair.q.pos.x()==950+dir*123);
                if(game==F::Mirror) {
                    if(!firstP&&p.roll*dir<-.09f) firstP=t;
                    if(!firstQ&&q.roll*dir>.09f) firstQ=t;
                    if(!secondP&&p.roll*dir>.09f) secondP=t;
                    if(!secondQ&&q.roll*dir<-.09f) secondQ=t;
                    sharedSmile|=p.curl<-.8f&&q.curl<-.8f&&p.pitch<-.05f&&q.pitch<-.05f;
                } else {
                    if(!firstP&&p.stretch>.09f) firstP=t;
                    if(!firstQ&&q.stretch>.09f) firstQ=t;
                    upP|=p.gazeY>.29f&&q.stretch>.09f;
                    upQ|=q.gazeY>.46f&&p.stretch>.09f;
                    closedP|=p.stretch>.10f&&p.curl>.8f&&p.eyeOpen<.22f;
                    closedQ|=q.stretch>.10f&&q.curl>.8f&&q.eyeOpen<.22f;
                }
            }
            if(game==F::Mirror) {
                assert(firstP>.65f&&secondQ>2.55f&&sharedSmile);
                assert(std::abs(firstQ-firstP-.35f)<=dt+.001f);
                assert(std::abs(secondP-secondQ-.34f)<=dt+.001f);
                assert(std::abs(t-6.2f)<2.1f*dt);
            } else {
                assert(firstQ>1&&std::abs(firstP-firstQ-2.1f)<=dt+.001f);
                assert(upP&&upQ&&closedP&&closedQ&&std::abs(t-6.8f)<2.1f*dt);
            }
            assert(pair.p.gesture.amount==0&&pair.q.gesture.amount==0);
        }
        Pair interrupted(1);
        interrupted.play.start(game,interrupted.p,interrupted.q,true);
        for(int i=0;i<80;++i) interrupted.step(frame);
        assert(interrupted.p.gesture.amount==1);
        interrupted.play.stop();
        for(int i=0;i<15;++i) interrupted.step(frame);
        assert(interrupted.p.gesture.amount==0&&interrupted.q.gesture.amount==0);

        // Start a scene just before bedtime. No part of its scripted reply
        // may reset the idle clock or wake either participant afterwards.
        Pair late(-1);
        for(int i=0;i<298*8;++i) late.step(.125f);
        late.play.start(game,late.p,late.q,true);
        for(int i=0;i<16;++i) late.step(.125f);
        assert(late.p.asleep()&&late.q.asleep());
        for(int i=0;i<48;++i) late.step(.125f);
        late.play.start(game,late.p,late.q,true);
        assert(late.play.scene==F::Free&&late.p.asleep()&&late.q.asleep());
    }
}

void visits() {
    using F=Friendship;
    for(int dir:{-1,1}) for(int dpi:{96,144}) for(int fps:{30,60,120}) {
        Pair pair(dir);
        auto& f=pair.play;
        auto& p=pair.p;
        auto& q=pair.q;
        for(auto* a:{&p,&q}) a->pos.screens({{-2400,0,0,1280,dpi}});
        const float dt=1.f/fps;
        const int h=80*dpi/96,px=-1200-dir*6*h;
        q.pos.restore(px,1279,q.dip(80),true);
        p.pos.restore(px,1279,80,true);
        const int distance=F::secretGap(p,q);
        // A small adjustment between neighbours must leave the first trip to Prune.
        // After both turns, manual recall still brings zy to Prune.
        for(int id:{2,0,1,-1}) {
            const bool nearby=id==2,recall=id<0;
            const int qx=px+dir*(nearby?distance+h/8:12*h);
            p.pos.restore(px,1279,80,true);
            q.pos.restore(qx,1279,q.dip(80),true);
            const int games=f.games;
            if(recall) f.start(F::Recall,p,q,true);
            else { f.requestSoon();f.preview=id; }
            int steps=0,rolls=0,settling=0;
            bool walked=false;
            for(int i=0;i<20*fps;++i) {
                const bool rolling=p.pos.rolling();
                const int previous=p.pos.x();
                f.tick(dt,p,q,true,true,true,true,false);
                p.pos.tick(dt);
                q.pos.tick(dt);
                assert(q.pos.grounded()&&dir*(q.pos.x()-p.pos.x())>=F::contact(p,q));
                if(id!=0) assert(p.pos.x()==px&&p.pos.grounded()&&!p.pos.moving());
                if(id==0) assert(q.pos.x()==qx&&!q.pos.moving());
                walked|=q.pos.walking();
                assert(p.pos.grounded()&&!p.pos.impact()&&p.pos.vy()==0);
                if(p.pos.rolling()&&!rolling)++rolls;
                const int stride=dir*(p.pos.x()-previous);
                assert(stride>=0&&stride<=3.2f*h*dt+1);
                if(stride)++steps;
                if(p.pos.moving()&&!p.pos.rolling())++settling;
                if(recall ? f.scene==F::Free : f.scene==F::Secret&&f.stage==2) break;
            }
            assert(p.pos.grounded()&&!p.pos.moving()&&!q.pos.moving());
            assert(f.games==games+(recall?0:1));
            if(recall) assert(f.scene==F::Free);
            else assert(f.scene==F::Secret&&f.secret==id&&f.stage==2);
            const int target=recall?F::gap(p,q):distance;
            assert(std::abs(dir*(q.pos.x()-p.pos.x())-target)<=1);
            if(id==0) assert(rolls==1&&steps>2*fps&&!walked&&settling*dt>.39f);
            else assert(!rolls&&walked);
            f.stop();
        }
    }
    std::puts("PASS: alternating visits, near encounters, continuous rolls and manual recall, "
              "both directions, 96/144 DPI, 30-120 Hz.");
}

void roaming() {
    using F=Friendship;
    for(int dir:{-1,1}) for(int fps:{30,60,120}) {
        Pair pair(dir);
        auto& f=pair.play;
        auto& p=pair.p;
        auto& q=pair.q;
        const float dt=1.f/fps;
        auto step=[&](bool enabled,bool busy) {
            f.tick(dt,p,q,true,true,enabled,true,busy);
            p.pos.tick(dt);
            q.pos.tick(dt);
            p.orbit.tick(dt,false,p.pos.moving());
            assert(!q.pos.thrown());
            if(q.pos.clingSide()) {
                assert(f.scene==F::Free&&q.pos.clingSide()==dir);
                assert(q.pos.x()==(dir<0?q.pos.minX():q.pos.maxX()));
            } else assert(q.pos.grounded());
        };
        for(bool busy:{false,true}) for(int i=0;i<40*fps;++i) {
            step(busy,busy); // First disabled, then enabled but focusing.
            assert(!p.pos.moving()&&!q.pos.moving()&&!f.games);
            assert(p.pos.x()==950&&q.pos.x()==950+dir*123);
        }
        bool walked=false,up=false,down=false;
        int climbs=0,rolled=0;
        for(int i=0;i<90*fps;++i) {
            const bool free=f.scene==F::Free;
            const int px=p.pos.x(),qx=q.pos.x(),qy=q.pos.y();
            const bool attached=q.pos.clingSide()!=0;
            step(true,false);
            if(free&&f.scene==F::Free) {
                walked|=q.pos.walking()&&q.pos.x()!=qx;
                assert(p.pos.grounded()&&p.pos.vy()==0&&!p.pos.impact());
                if(p.pos.rolling()&&p.pos.x()!=px)++rolled;
                if(q.pos.clingSide()) {
                    if(!attached) ++climbs;
                    up|=q.pos.y()<qy;
                    down|=up&&q.pos.y()>qy;
                }
            }
            if(i+1==40*fps) assert(climbs==1&&up&&down&&walked&&!q.pos.clingSide());
            if(i>=40*fps&&rolled>4) break;
        }
        assert(rolled>4);
    }
    std::puts("PASS: independent roaming, left and right wall climbs and slides, "
              "suppressed during focus and when autoplay is off.");
}

void chaseMovement() {
    using F=Friendship;
    for(int side:{-1,1})for(int fps:{30,60,120})for(bool manual:{false,true}) {
        Pair pair(side);
        auto& p=pair.p.pos;
        auto& q=pair.q.pos;
        auto& f=pair.play;
        const float dt=1.f/fps;
        if(manual)f.start(F::Chase,pair.p,pair.q,true);
        else {
            // Use the normal autonomous dispatch with just this game left.
            f.deck.played.fill(true);f.deck.played[MoveDeck::Chase]=false;f.next=0;
            f.tick(dt,pair.p,pair.q,true,true,true,true,false);
        }
        assert(f.scene==F::Chase);
        int airborne=0,rolled=0;
        for(int i=0;i<20*fps&&f.scene==F::Chase;++i) {
            const int px=p.x();
            f.tick(dt,pair.p,pair.q,true,true,!manual,true,false);
            p.tick(dt);q.tick(dt);
            assert(q.grounded()&&side*(q.x()-p.x())>=F::contact(pair.p,pair.q));
            if(!p.grounded())++airborne;
            if(p.rolling()&&px!=p.x())++rolled;
        }
        assert(f.scene==F::Greet&&p.grounded()&&!p.moving());
        if(manual)assert(airborne>fps/2&&rolled==0);
        else assert(airborne==0&&rolled>fps/2);
    }
    std::puts("PASS: autonomous chases roll along the floor, manual chases still jump.");
}

void sparring() {
    using F=Friendship;
    for(int dir:{1,-1}) for(int dpi:{96,144,192}) for(int dip:{40,80,220})
    for(int location:{0,1,2}) {
        Pair pair(dir);
        auto& p=pair.p;
        auto& q=pair.q;
        auto& play=pair.play;
        for(Character* a:{&p,&q}) {
            a->pos.screens({{0,0,1920,1080,dpi}});
            a->pos.resize(a->dip(dip));
        }
        const int h=p.pos.height(),k=q.pos.height();
        // At rest, at opposite ends of the screen, or backed into one corner.
        int x=950,y=x+dir*int(1.23f*h);
        if(location) {
            y=dir>0?q.pos.maxX():q.pos.minX();
            if(location==1) x=dir>0?p.pos.minX():p.pos.maxX();
            else x=y-dir*int(.7f*h);
        }
        p.pos.restore(x,1079,dip,true);
        q.pos.restore(y,1079,q.dip(dip),true);
        play.start(F::Spar,p,q,true);
        float elapsed=0;
        unsigned hits=0,counters=0;
        int plumTurns=0,beanTurns=0;
        bool upside=false,backward=false,scattered=false,smiles=false;
        bool dizzyLeft=false,dizzyRight=false;
        float previousRoll=0,previousYaw=0;
        while(play.scene==F::Spar) {
            play.tick(frame,p,q,true,true,false,false,false);
            elapsed+=frame;
            assert(elapsed<20);
            for(auto* a:{&p,&q}) {
                a->pos.tick(frame);
                a->bounce.spin(!a->little);
                a->bounce.tick(a->pos,true,frame);
                a->motion.quiet(true);
                a->motion.tick(frame,0,0,false,0,0);
                a->beanTick(frame,false,false,true);
                assert(a->pos.x()>=a->pos.minX()&&a->pos.x()<=a->pos.maxX());
            }
            const auto a=p.pose(),b=q.pose();
            assert(q.pos.grounded()&&!q.bounce.spinning());
            assert(F::side(p,q)==dir);
            if(play.stage!=2) {
                valid(b);
                assert(b.lift==0);
                continue;
            }
            assert(p.pos.grounded());
            const int spacing=std::abs(p.pos.x()-q.pos.x());
            assert(spacing==F::sparGap(p,q));
            const float towardP=dir*a.sway, towardQ=-dir*b.sway;
            assert(spacing-h*towardP-k*towardQ>.70f*h);
            for (auto v:{a,b}) {
                assert(std::abs(v.gazeX)<=1&&std::abs(v.gazeY)<=1&&std::abs(v.curl)<=1);
                assert(v.eyeOpen>=.15f&&v.eyeOpen<=1.5f&&v.eyeWide>=.5f&&v.eyeWide<=1.4f);
                assert(v.lift>=0&&v.lift<=.24f&&v.stretch>=-.17f&&v.stretch<=.12f);
            }
            assert(std::abs(a.sway)<.26f&&std::abs(b.sway)<.14f);
            assert(std::abs(std::remainder(a.roll-previousRoll,6.2831853f))<.48f);
            assert(std::abs(std::remainder(b.yaw-previousYaw,6.2831853f))<.48f);
            previousRoll=a.roll;previousYaw=b.yaw;
            const float t=play.time;
            for(int i=0;i<11;++i) {
                float d=t-PartnerGesture::strikes[i];
                if(i<4) {
                    if(std::abs(d)<.025f&&(i%2 ? towardQ>.13f&&b.lift>.03f :
                                                  towardP>.165f&&a.lift>.07f)) hits|=1u<<i;
                    if(d>.1f&&d<.21f&&(i%2 ? towardP<-.14f&&a.lift>.10f :
                                             towardQ<-.08f&&b.lift>.075f)) counters|=1u<<i;
                } else if(i<10) {
                    if(d>=0&&d<.06f&&std::min(a.stretch,b.stretch)<-.10f) hits|=1u<<i;
                } else if(std::abs(d)<.03f&&towardP>.11f&&towardQ>.09f) hits|=1u<<i;
            }
            if(t>2.28f&&t<4.46f) {
                bool inverted=std::cos(a.roll)<-.8f, turned=std::cos(b.yaw)<-.8f;
                if(inverted&&!upside) ++plumTurns;
                if(turned&&!backward) ++beanTurns;
                upside=inverted;backward=turned;
            }
            if(t>4.56f&&t<4.92f)
                scattered|=towardP<-.16f&&towardQ<-.08f&&a.lift>.20f&&b.lift>.14f;
            if(t>4.86f&&t<5.47f) {
                dizzyLeft|=a.gazeX<-.65f||b.gazeX<-.65f;
                dizzyRight|=a.gazeX>.65f||b.gazeX>.65f;
            }
            if(t>5.5f) smiles|=a.curl<-.98f&&b.curl<-.98f&&a.eyeOpen<.22f&&b.eyeOpen<.22f;
        }
        assert(hits==0x7ff&&counters==0xf);
        assert(plumTurns==2&&beanTurns==2);
        assert(scattered&&dizzyLeft&&dizzyRight&&smiles);
        assert(play.scene==F::Free&&play.games==0);
        if(location==0) assert(elapsed>6.15f&&elapsed<7.5f);
    }
}
void volleys() {
    using F=Friendship;
    int scenes=0;
    for(int side:{-1,1}) for(int dip:{40,80,220}) for(int dpi:{96,144,192})
    for(int fps:{30,60,120}) for(float phase:{.3f,2.7f,4.1f}) {
        const float dt=1.f/fps;
        const int width=phase>4?1366:1920;
        Character p,q;
        q.little=true;q.pos.crawler(true);
        for(auto* a:{&p,&q}) {
            a->pos.screens({{-width,0,0,phase>4?720:1032,dpi}});
            a->pos.gravity(true);
            a->pos.restore(-width/2+(a->little?side*int(1.22f*p.pos.height()):0),
                           1100,a->dip(dip),true);
        }
        const float h=float(p.pos.height()),radius=orbRadius*.5f*h;
        p.orbit.phase=phase;
        F f;f.start(F::Rally,p,q,true);
        int flights=0,contacts=0;
        bool joined=false;
        for(int i=0;i<fps*15&&f.scene==F::Rally;++i) {
            const bool before=f.passing;
            const float lastX=f.ballX,lastY=f.ballY;
            // Independent check against the satellite vertex shader.
            auto center=[&](float x,float y) {
                const auto o=p.orbit.point();
                const auto a=p.pose();
                return std::hypot(x-p.pos.x()-.5f*h*(o.x+.52f*a.sway+a.bend),
                                  y-p.pos.y()+.5f*h*(o.y+2*a.lift+1.25f*a.stretch));
            };
            f.tick(dt,p,q,true,true,false,false,false);
            if(!before&&f.passing)assert(center(f.ballX,f.ballY)<.001f);
            for(auto* a:{&p,&q}) {
                a->pos.tick(dt);
                a->bounce.tick(a->pos,true,dt);
                if(!a->little)a->orbit.tick(dt,false,a->pos.moving());
                a->motion.quiet(true);
                a->motion.tick(dt,0,0,false,0,0);
                a->beanTick(dt,false,false,true);
            }
            if(before&&!f.passing) {
                assert(center(lastX,lastY)<h*dt*1.4f);
                joined=true;
            }
            if(!f.passing)continue;
            assert(F::side(p,q)==side&&p.pos.grounded()&&q.pos.grounded());
            assert(f.ballY>=radius&&f.ballX>=-width+radius&&f.ballX<=-radius);
            if(before)assert(std::hypot(lastX-f.ballX,lastY-f.ballY)<h*dt*11);
            const Character& from=f.round%2?q:p;
            const Character& to=f.round%2?p:q;
            auto crown=[&](const Character& a){
                return a.pos.y()-a.pos.height()*(.5f+a.pose().stretch)-radius;
            };
            if(f.stage==3) {
                assert(std::abs(f.ballX-from.pos.x())<.001f);
                assert(std::abs(f.ballY-crown(from))<.001f);
                if(from.catchBall>.85f)contacts|=1<<f.round;
            }
            if(f.stage==4) {
                const auto& a=f.flight;
                const float t=a.duration;
                assert(a.vy<0&&a.vy+a.g*t>0&&a.g==22*h);
                assert(a.x==from.pos.x()&&std::abs(a.y-crown(from))<.001f);
                assert(std::abs(a.x+a.vx*t-to.pos.x())<.001f);
                assert(std::abs(a.y+a.vy*t+.5f*a.g*t*t-crown(to))<.001f);
                assert(std::abs(f.ballX-(a.x+a.vx*f.time))<.001f);
                assert(std::abs(f.ballY-(a.y+a.vy*f.time+11*h*f.time*f.time))<.001f);
                flights|=1<<f.round;
            }
        }
        assert(contacts==31&&flights==15&&f.handoffs==4&&joined);
        assert(f.scene==F::Free&&!f.passing&&p.headerWeight==0&&q.headerWeight==0);
        ++scenes;
    }
    std::printf("PASS: %d rallies, mirrored, 40-220 DIP, 96-192 DPI, 30-120 Hz, orbit handover, "
                "5 head contacts and 4 ballistic flights each.\n",scenes);
}

void independentScale() {
    using F=Friendship;
    using D=MoveDeck;
    int scenes=0;
    for(int side:{-1,1}) for(int dpi:{96,192}) for(int plum:{32,220})
    for(auto ticket:{D::Together,D::Greet,D::Recall,D::Visit,D::Rally,D::Spar}) {
        const int bean=plum==32?220:32;
        Pair duo(side);
        auto& p=duo.p;auto& q=duo.q;auto& f=duo.play;
        for(auto* a:{&p,&q}) {
            a->pos.screens({{-1920,0,0,1032,dpi}});
            a->pos.restore(-960+(a->little?side:-side)*480,1030,a->little?bean:plum,true);
        }
        f.queuedAct=ticket;f.requestSoon();
        bool performed=false;
        for(int i=0;i<60*45;++i) {
            f.tick(frame,p,q,true,true,true,false,false);
            for(auto* a:{&p,&q}) {
                a->pos.tick(frame);
                assert(a->pos.grounded()&&a->pos.vy()==0&&a->pos.height()==(a->little?bean:plum)*dpi/96);
                assert(a->pos.x()>=a->pos.minX()&&a->pos.x()<=a->pos.maxX());
                a->motion.quiet(true);
                a->motion.tick(frame,0,0,false,0,0);
                a->beanTick(frame,false,false,true);
            }
            p.orbit.tick(frame,false,p.pos.moving());
            const int distance=side*(q.pos.x()-p.pos.x());
            assert(distance>=F::contact(p,q)-2);
            if(ticket==D::Recall)performed|=f.games==1&&distance==F::gap(p,q);
            else if(f.stage==2) {
                const int target=ticket==D::Spar?F::sparGap(p,q):ticket==D::Rally?F::rallyGap(p,q):
                                 ticket==D::Together?F::gap(p,q):F::contact(p,q);
                assert(std::abs(distance-target)<=2);
                performed=true;
            }
            if(f.games==1&&f.scene==F::Free)break;
        }
        assert(performed&&f.scene==F::Free&&f.games==1);
        if(ticket==D::Rally)assert(f.handoffs==4);
        ++scenes;
    }
    std::printf("PASS: %d mirrored duets, meetings, rallies and sparring with independent 32/220 DIP pets at 96 and 192 DPI.\n",scenes);
}
} // namespace

int main() {
    volleys();
    independentScale();
    portraits();
    dragResponse();
    longFocus();
    napCycles();
    stillNaps();
    shuffledGames();
    quietGames();
    visits();
    roaming();
    chaseMovement();
    sparring();
    for (int dpi:{96,144,192}) for (int size:{40,48,80,160,220}) {
        Character p,q;
        q.little=true;q.pos.crawler(true);
        for (Character* a:{&p,&q}) {
            a->pos.screens({{0,0,1920,1032,dpi},{1920,0,3840,1080,120}});
            a->pos.gravity(true);
            a->pos.restore(a->little?600:1300,1090,a->dip(size),true);
        }
        Friendship play;
        int naps=0,restFrames=0,rollingFrames=0,nuzzles=0;
        float dt=1.f/60;
        auto step=[&](bool enabled,bool blocked,bool allowDraw=true) {
            play.tick(dt,p,q,true,true,enabled,allowDraw,blocked);
            for (Character* a:{&p,&q}) {
                a->pos.tick(dt);
                if (a->little) {
                    assert(!a->pos.thrown()&&(a->gesture.sparring||a->pose().lift==0));
                    if(a->pos.clingSide()) assert(play.scene==Friendship::Free);
                    else assert(a->pos.grounded());
                }
                a->bounce.spin(!a->little);
                a->bounce.tick(a->pos,true,dt);
                if(!a->little)a->orbit.tick(dt,a->asleep(),a->pos.moving());
                if(!a->little&&enabled) {
                    assert(a->pos.grounded()&&a->pos.vy()==0&&!a->pos.impact());
                    if(a->pos.rolling()&&std::abs(a->pos.vx())>0) ++rollingFrames;
                }
                const bool game=play.scene!=Friendship::Free;
                a->motion.quiet(game||!enabled);
                a->motion.tick(dt,0,0,false,0,0);
                a->beanTick(dt,false,false,game);
                if(a->little) {
                    if(a->gesture.sparring&&a->gesture.amount>0) {
                        // A sleep interruption may already have cleared the
                        // scene while the last pose is still easing out.
                        assert(a->pose().lift>=0&&a->pose().lift<=.24f);
                    } else {
                        valid(a->pose());
                        assert(a->pose().lift==0);
                    }
                    assert(!a->bounce.spinning());
                }
                assert(a->pos.x()>=a->pos.minX()&&a->pos.x()<=a->pos.maxX());
                assert(a->pos.y()<=a->pos.floorY());
            }
            if(p.asleep()||q.asleep())++restFrames;
            if (p.asleep()&&q.asleep()) ++naps;
            if(play.scene!=Friendship::Peek&&p.pos.sameScreen(q.pos)) {
                // In the two-pet cleanup, zy leans in to reach Prune.
                const bool helping=play.scene==Friendship::Secret&&play.secret==11&&
                                   !play.orbWipe&&play.stage==2&&play.round>0;
                const float clearance=helping?float(play.wipeGap(p,q)):
                                               .42f*p.pos.height()+.62f*q.pos.height();
                assert(std::abs(p.pos.x()-q.pos.x())>=clearance);
            }
            if (std::abs(p.cuddle)>.8f&&std::abs(q.cuddle)>.8f) {
                ++nuzzles;
                assert(std::abs(p.pos.x()-q.pos.x())<play.gap(p,q)*1.1f);
            }
        };
        for(int n=0;n<60*18;n++) step(true,true);
        assert(play.games==0);
        for(int n=0;n<60*170;n++) step(true,false);
        assert(play.games>0);
        for(int n=0;n<60*132;n++) step(true,false);
        assert(play.games>=7&&rollingFrames>30);
        assert(restFrames>0); // a solo nap resets only that sleeper's clock
        // Finish a natural nap or scene, then replay every ticket via the
        // scheduler. Do not wait several hours for chance to hit rare scenes.
        auto finish=[&](){
            for(int i=0;i<90*60;++i) {
                if(play.scene==Friendship::Free&&!p.wantsSleep()&&!q.wantsSleep()&&
                   !p.pos.moving()&&!q.pos.moving())return;
                step(true,false,false);
            }
            std::fprintf(stderr,"Stalled scene %d, ticket %d, size %d, DPI %d\n",
                         play.scene,play.act,size,dpi);
            assert(false);
        };
        finish();
        using D=MoveDeck;
        const auto before=play.deck;
        for(int ticket=0;ticket<D::Count;++ticket) {
            const int games=play.games;
            const int greetings=nuzzles,passes=play.handoffs,peeks=play.hiddenFrames,asleep=naps;
            p.motion.engaged();q.motion.engaged();
            play.queuedAct=ticket;play.requestSoon();
            for(int i=0;i<120&&play.games==games;++i)step(true,false,false);
            assert(play.games==games+1&&play.act==ticket&&play.automaticAct&&!play.queued);
            if(ticket<D::Prop) {
                assert(play.scene==Friendship::Vignette);
                for(int i=0;i<60*40&&play.stage!=2&&play.scene!=Friendship::Free;++i)
                    step(true,false,false);
                assert(play.stage==2&&play.length()>0);
                if(D::cast(ticket)==3)
                    assert(std::abs(std::abs(p.pos.x()-q.pos.x())-play.gap(p,q))<=2);
            }else if(ticket<D::Chase) {
                assert(play.scene==Friendship::Secret&&play.secret==ticket-D::Prop);
                for(int i=0;i<60*40&&play.stage!=2&&play.scene!=Friendship::Free;++i)
                    step(true,false,false);
                assert(play.stage==2);
            }else if(ticket==D::RestBoth||(ticket>=D::Jump&&ticket<=D::BeanDeadpan)) {
                assert(play.scene==Friendship::Legacy);
                if(D::cast(ticket)&1)assert(p.motion.action()!=Action::Idle);
                if(D::cast(ticket)&2)assert(q.motion.action()!=Action::Idle);
            }
            finish();
            if(ticket==D::SleepBoth||ticket==D::TwinCap)assert(naps>asleep&&!p.wantsSleep()&&!q.wantsSleep());
            if(ticket==D::Greet||ticket==D::Visit||ticket==D::Chase)assert(nuzzles>greetings);
            if(ticket==D::Rally)assert(play.handoffs==passes+4);
            if(ticket==D::Peek)assert(play.hiddenFrames>peeks);
            assert(play.games==games+1);
        }
        assert(play.deck.played==before.played&&play.deck.previous==before.previous);
        assert(play.handoffs>=4&&play.hiddenFrames>0&&nuzzles>0);
        p.motion.trigger(Action::Idle);q.motion.trigger(Action::Idle);
        play.start(Friendship::Chase,p,q,true);
        for (int n=0;n<50;n++) step(false,false);
        q.pos.restore(2400,1090,q.dip(size),true);
        step(false,false);
        assert(play.scene==Friendship::Free);
        play.start(Friendship::Solo,p,q,false);
        for(int n=0;n<60*12;n++) step(false,false);
        assert(play.scene==Friendship::Free&&p.pos.grounded());
    }
    std::puts("PASS: 10 expressions, 640 interrupts, 375s focus with late blinks, staggered single hop, "
              "all tickets at 15 size/DPI combinations, grounded gait, clearance, chase, greeting, bedtime, display changes, solo play, "
              "16 quiet choreographies, 54 hidden sparring scenes, 3072 shuffled bags and interruptions at bedtime.");
}
