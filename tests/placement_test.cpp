#include "../src/placement.h"
#include "../src/bounce.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <random>

using prune::Monitor;
using prune::Placement;

namespace {
const Monitor primary{0, 0, 1920, 1040, 96};
const Monitor left{-2560, -240, 0, 1140, 144};
const Monitor above{0, -1440, 2560, -64, 192};

bool inside(const Placement& p, const Monitor& m) {
    return p.x() - p.height()*.66 >= m.left && p.x() + p.height()*.66 <= m.right
        && p.y() - p.height()*.85 >= m.top && p.y() + p.height()*.54 <= m.bottom;
}

void settings() {
    Placement p;
    p.screens({primary, left});
    p.restore(-500, 300, 96, false);
    assert(inside(p, primary) && p.x() > 1750 && p.y() > 900 && p.height() == 96);
    p.restore(-500, 300, 96, true);
    assert(p.x() == -500 && p.y() == 300 && p.height() == 144);
    p.center();
    assert(p.x() == -1280 && p.y() == 450);
    p.resize(220);
    assert(p.height() == 330);
    p.screens({primary});
    assert(inside(p, primary) && p.height() == 220);
    p.screens({});
    p.restore(20000, -30000, 0, true);
    assert(inside(p, primary) && p.height() == 32);
    p.screens({{40, 70, 500, 390, 192}});
    p.resize(5000);
    assert(inside(p, {40, 70, 500, 390, 192}));
}

void crossing() {
    for (int dpi : {96, 120, 144, 168, 192, 240, 288}) {
        Monitor second = left;
        second.dpi = dpi;
        for (int grip : {-32, 0, 32}) {
            Placement p;
            p.screens({primary, second});
            p.restore(400, 300, 96, true);
            p.grab(400 + grip, 300);
            for (int direction : {-1, 1}) {
                for (int i = -400; i <= 400; ++i) {
                    const int oldX = p.x(), oldH = p.height();
                    const int px = i*direction + grip;
                    p.drag(px, 300, .004f);
                    assert(std::abs(oldX - p.x()) <= 3 && std::abs(oldH - p.height()) <= 4);
                    assert(std::abs(px - p.x() - grip*p.height()/96.) <= .51);
                }
                assert(p.height() == (direction < 0 ? dpi : 96));
            }
            p.release(.25f);
            assert(!p.moving() && p.x() == 400);
        }
    }

    Placement p;
    p.screens({primary, left});
    for (int py : {0, 1039}) {
        p.restore(400, 400, 96, true);
        p.grab(400, 400);
        p.drag(400, py, .1f);
        for (int i = 399; i >= -400; --i) {
            const int oldX = p.x(), oldY = p.y();
            p.drag(i, py, .01f);
            assert(p.x() == i && std::abs(oldX-p.x()) == 1);
            assert(std::abs(oldY-p.y()) <= 6);
        }
        p.release(.2f);
        p.tick(.2f);
        assert(inside(p,left));
    }
    p.screens({primary, above});
    p.restore(400, 300, 96, true);
    p.grab(400, 300);
    for (int i = 300; i >= -40; --i) {
        p.drag(400, i, .01f);
        assert(p.y() == i);
    }
    const int h = p.height();
    assert(h > 96 && h < 192);
    p.release(.25f);
    assert(p.y() == -40 && p.height() == h && p.moving());
    for (int i = 0; i < 16; ++i) {
        const int y = p.y();
        p.tick(1.f/60);
        assert(p.y() <= y && p.y() >= y-22);
    }
    assert(!p.moving() && inside(p, above) && p.height() == 192);
    p.grab(400, p.y());
    p.screens({primary});
    assert(p.dragging() && inside(p, primary));
}

void fling() {
    Placement p;
    p.screens({primary});
    p.restore(1200, 450, 120, true);
    p.grab(1222, 461);
    p.drag(1250, 461, .05f);
    assert(p.x() == 1228 && p.y() == 450 && p.vx() > 0 && p.vy() == 0);
    p.release(0);
    Placement slow = p;
    p.tick(.25f);
    for (int i = 0; i < 15; ++i) slow.tick(1.f/60);
    assert(p.x() > 1228 && p.x() == slow.x() && p.vx() > 0);
    p.grab(p.x(), p.y());
    assert(!p.moving());
    p.drag(2900, 1500, 0);
    assert(inside(p, primary));
    p.release(0);
    assert(std::hypot(p.vx(), p.vy()) <= 5.51*p.height());
    p.tick(.016f);
    assert(p.vx() < 0 && p.vy() < 0);
    p.tick(3.f);
    assert(!p.moving() && inside(p, primary));
    p.grab(p.x(), p.y());
    p.drag(500, 400, .016f);
    p.release(.2f);
    assert(!p.moving() && p.x() == 500 && p.y() == 400);
}

void gravity() {
    Placement p;
    p.screens({primary});
    p.restore(960, 250, 80, true);
    assert(!p.moving());
    p.gravity(true);
    assert(p.moving() && !p.grounded());
    Placement late = p;
    late.tick(8);
    assert(!late.moving() && late.grounded() && late.impact() > 18);
    late.tick(.1f);
    assert(late.impact() == 0);
    int bounces = 0;
    float previous = 100;
    for (int i = 0; i < 900 && p.moving(); ++i) {
        p.tick(1.f/120);
        assert(p.y() >= 68 && p.y() <= 999);
        if (p.impact() > 0) {
            assert(p.impact() < previous);
            previous = p.impact();
            if (p.vy() < 0) ++bounces;
        }
    }
    assert(bounces >= 3 && bounces <= 5 && !p.moving() && p.grounded());
    assert(p.y() == 999 && p.vx() == 0 && p.vy() == 0);
    p.tick(40);
    assert(p.y() == 999 && p.impact() == 0);
    p.bounce(-1);
    assert(!p.grounded() && p.vy() < 0 && p.vx() < 0);
    p.tick(.45f);
    assert(std::abs(p.y()-842)<=1 && std::abs(p.x()-777)<=1);
    const int x = p.x(), y = p.y();
    p.freeze();
    assert(p.vx() == 0 && p.vy() == 0 && p.x() == x && p.y() == y && p.moving());
    assert(p.fallAcceleration()==22*p.height());
    p.tick(.1f);
    assert(p.y() > y);
    p.gravity(false);
    const int heldY = p.y();
    p.tick(2);
    assert(!p.moving() && p.y() == heldY);

    p.gravity(true);
    p.grab(p.x(), p.y());
    p.drag(1800, 500, .03f);
    p.drag(1860, 500, .01f);
    p.release(0);
    assert(p.vx() > 900);
    p.tick(.05f);
    assert(p.vx() < 0 && p.x() <= 1864);
    p.tick(9);
    assert(p.grounded() && !p.moving() && p.x() < 900);
    p.grab(p.x(), p.y());
    p.drag(1000, 1000, .4f);
    p.drag(1000, 80, .01f);
    p.release(0);
    assert(p.vy() < 0);
    p.tick(.03f);
    assert(p.y() >= 68 && p.vy() > 0);
    p.tick(10);
    p.resize(48);
    assert(!p.moving() && p.grounded() && p.y()==1015); // no drop after shrinking on the floor
    p.tick(2);
    assert(p.y() == 1015 && p.grounded());
    p.screens({{0,0,1920,1080,96}});
    p.tick(3);
    assert(p.grounded() && p.y() == 1055);
    p.screens({primary, left});
    p.center();
    p.grab(p.x(), p.y());
    p.drag(-1, 400, .03f);
    p.release(.5f);
    p.tick(.04f);
    const int frozenX = p.x(), frozenY = p.y();
    p.freeze();
    assert(p.x() == frozenX && p.y() == frozenY);
    p.tick(10);
    assert(p.grounded() && !p.moving() && p.x()<0 && p.height()==72);
    p.screens({primary});
    p.tick(10);
    assert(p.grounded() && !p.moving() && p.x()>0 && p.height()==48);
}

void halfJumps() {
    // Baseline on an unobstructed 1080px-high work area, sampled at 720 Hz.
    // Retain the previous timing and rebound count at half the displacement.
    struct Arc { int height, peak, distance, total, contacts; float duration; };
    constexpr Arc original[]={{40,369,789,1155,6,1.8315f},
                              {80,350,1176,1827,5,1.2605f},
                              {220,648,2742,4385,5,1.0351f}};
    for(auto a:original) for(int sign:{-1,1}) {
        Placement p;
        p.screens({{0,0,20000,1080,96}});
        p.gravity(true);
        p.restore(10000,1080,a.height,true);
        const int floor=p.y();
        p.bounce(float(sign));
        assert(std::abs(p.timeToLand()-a.duration)<.0001f);
        int peak=0,count=0;
        for(int i=0;i<7200&&p.moving();++i) {
            p.tick(1.f/720);
            peak=std::max(peak,floor-p.y());
            if(p.impact()>0 && ++count==1)
                assert(std::abs(2*sign*(p.x()-10000)-a.distance)<=1);
        }
        assert(p.grounded() && !p.moving() && count==a.contacts);
        assert(std::abs(2*peak-a.peak)<=1);
        assert(std::abs(2*sign*(p.x()-10000)-a.total)<=1);
        assert(p.fallAcceleration()==22*p.height());
        p.restore(10000,1080,a.height,true);
        p.hop(float(sign));
        float dt=p.timeToLand();
        assert(std::abs(dt-6.30f/22)<.00001f);
        p.tick(dt/2);
        assert(std::abs(floor-p.y()-.5*3.15*3.15*a.height/44)<.51);
        p.tick(dt/2+.00001f);
        double oldDistance=2.75*a.height*(1-std::exp(-.3*dt))/.3;
        assert(std::abs(sign*(p.x()-10000)-.5*oldDistance)<.51);
        p.tick(4);
        const int target=p.x()+sign*3*a.height;
        p.leapTo(target,3.2f);
        dt=p.timeToLand();
        p.tick(dt/2);
        assert(std::abs(floor-p.y()-1.6*a.height)<.51);
        p.tick(dt/2+.00001f);
        assert(p.x()==target && p.vx()==0 && p.impact()>0);
        // A grab in the middle of a rebound must immediately restore the
        // original gravity for the next release, including a fast toss.
        p.grab(p.x(),p.y());
        p.drag(10000,250,.12f);
        p.release(.2f);
        assert(p.fallAcceleration()==22*a.height);
        assert(std::abs(p.timeToLand()-std::sqrt(2.*(floor-250)/(22*a.height)))<.0001);
        p.tick(10);
        p.bounce(float(sign));
        p.tick(.26f);
        p.grab(p.x(),p.y());
        p.drag(10000,250,.12f);
        p.drag(10000+sign*a.height,240,.09f);
        p.release(0);
        assert(p.fallAcceleration()==22*a.height && sign*p.vx()>0 && p.vy()<0);
    }
}

void guided() {
    Placement p, friendPet;
    p.screens({primary,left});
    friendPet.screens({left,primary});
    friendPet.restore(-1500,400,80,true);
    p.gravity(true);
    p.restore(1000,1040,80,true);
    assert(!p.sameScreen(friendPet) && p.minY()==68 && p.floorY()==999 && p.grounded());
    p.restore(-1200,1140,80,true);
    assert(p.sameScreen(friendPet) && p.minX()==-2477 && p.maxX()==-83 && p.minY()==-138);
    for (int hz : {24, 30, 60, 120}) {
        for (float rise : {.15f, .5f, 1.f, 3.f, 5.f, 20.f}) {
            for (int target : {-2400,-1200,-455,-2650,100}) {
                const int end = std::clamp(target,p.minX(),p.maxX());
                p.leapTo(target,rise);
                assert(p.timeToLand()>0);
                bool landed = false;
                for (int i=0; i<6*hz && p.moving(); ++i) {
                    const int old = p.x();
                    const float speed = std::abs(p.vx());
                    p.tick(1.f/hz);
                    assert(p.x()>=std::min(old,end) && p.x()<=std::max(old,end));
                    assert(std::abs(p.vx())<=speed+.01f);
                    landed |= p.impact()>0;
                    if (landed) {
                        assert(p.x()==end && p.vx()==0);
                        assert(p.floorY()-p.y()<=.31*p.height());
                    }
                }
                assert(landed && p.grounded() && !p.moving() && p.x()==end);
            }
        }
    }
    p.leapTo(-2400,3);
    p.tick(.24f);
    p.grab(p.x(),p.y());
    p.drag(-1410,500,.4f);
    p.release(.2f);
    p.tick(10);
    assert(p.x()==-1410 && p.grounded());
}

void rolling() {
    for(int hz:{30,60,120})for(int dip:{40,80,220})for(int dir:{-1,1})
    for(int travel:{1,3,25,160,900,10000}) {
        Placement p;
        p.screens({primary});p.gravity(true);p.restore(960,1040,dip,true);
        const int target=960+dir*travel,goal=std::clamp(target,p.minX(),p.maxX());
        const float dt=1.f/hz,vmax=3.2f*p.height();
        p.rollTo(target);
        assert(p.rolling()&&p.moving()&&p.vx()==0);
        bool braking=false;
        int cooldown=0,steps=0;
        for(int i=0;i<12*hz&&p.moving();++i) {
            const int x=p.x();
            const float v=dir*p.vx();
            p.tick(dt);
            assert(p.grounded()&&p.y()==p.floorY()&&p.vy()==0&&p.impact()==0);
            const float next=dir*p.vx();
            assert(next>=0&&next<=vmax+.001f);
            if(next<v-.001f)braking=true;
            if(braking)assert(next<=v+.001f);
            assert(dir*(p.x()-x)>=0&&dir*(goal-p.x())>=0&&std::abs(p.x()-x)<=vmax*dt+1);
            if(x!=p.x())++steps;
            if(!p.rolling()&&p.moving()) {
                ++cooldown;
                assert(!next&&p.x()==goal);
            }
        }
        assert(!p.moving()&&p.x()==goal&&braking&&steps>0);
        if(travel>=25)assert(steps>3);
        assert(std::abs(cooldown*dt-.44f)<=dt+.001f);
    }
    Placement p;
    p.screens({primary});p.gravity(true);p.restore(960,1040,80,true);
    p.rollTo(1500);p.tick(.22f);p.grab(p.x(),p.y());
    assert(!p.rolling()&&p.dragging()&&!p.moving());
    p.release(.25f);p.rollTo(1500);p.tick(.25f);p.freeze();
    assert(!p.moving()&&!p.rolling()&&p.grounded());
    p.rollTo(1500);p.tick(.17f);p.gravity(false);
    assert(!p.moving()&&!p.rolling());
    p.gravity(true);p.tick(3);p.rollTo(1500);p.tick(.18f);p.bounce(-1);
    assert(!p.rolling()&&!p.grounded()&&p.vy()<0);
    p.tick(20);p.crawler(true);p.rollTo(500);
    assert(!p.rolling()&&!p.moving());
}

void rotation() {
    Placement p;
    prune::Bounce response;
    p.screens({primary});
    p.gravity(true);
    const float dt=1.f/60;
    // Disabling rotation mid-flight unwinds smoothly and cancels the
    // landing flourish, even if the body continues to rebound.
    p.restore(960,1040,80,true);
    p.bounce(1);
    for (int i=0; i<35; ++i) { p.tick(dt); response.tick(p,true,dt); }
    assert(response.spinning());
    response.spin(false);
    for (int i=0; i<30; ++i) {
        float old=response.apply({}).yaw;
        p.tick(dt);
        response.tick(p,true,dt);
        assert(std::abs(std::remainder(response.apply({}).yaw-old,6.2831853f))<.32f);
    }
    assert(!response.spinning() && response.apply({}).yaw==0);
    for(int i=0;i<240;++i) {
        p.tick(dt);response.tick(p,true,dt);
        assert(!response.spinning()&&response.apply({}).curl==0);
    }
}

constexpr float tau=6.28318530718f;
float angleStep(float next,float previous) { return std::remainder(next-previous,tau); }

void landingFaces() {
    // Watch a point off to the side throughout. The landing should still
    // meet the viewer's gaze, then give ordinary tracking control back.
    prune::Pose looking;
    looking.yaw=.27f;looking.pitch=-.12f;looking.roll=.06f;
    looking.gazeX=.67f;looking.gazeY=-.35f;
    for(int hz:{30,60,120}) for(int kind:{0,1,2,3,4}) {
        const float dt=1.f/hz;
        prune::Bounce b;
        Placement p;
        p.screens({primary});p.gravity(true);
        for(int n=0;n<3;++n) {
            p.restore(960,1040,80,true);
            const int dir=n==1?-1:1;
            if(kind==0)p.bounce(float(dir));
            if(kind==1)p.leapTo(960+260*dir,2.8f);
            if(kind==2)p.hop(float(dir));
            if(kind>=3) {
                p.grab(p.x(),p.y());p.drag(p.x()+dir*180,280,.25f);
                p.release(kind==3?.25f:.01f);
            }
            int landed=-1;
            bool tucked=false,front=false,back=false;
            int rebounds=0,sign=kind==3?0:dir;
            float rate=0,afterHit=0,turnHome=0;
            prune::Pose last;
            for(int i=0;i<hz*6;++i) {
                p.tick(dt);b.tick(p,true,dt);
                const auto v=b.apply({});
                const auto a=b.apply(looking);
                const float yaw=angleStep(v.yaw,last.yaw);
                const float bank=angleStep(v.roll,last.roll);
                const float nod=angleStep(v.pitch,last.pitch);
                assert(std::abs(yaw)<13*dt&&std::abs(bank)<6*dt&&std::abs(nod)<6*dt);
                assert(p.x()>=p.minX()&&p.x()<=p.maxX()&&p.y()>=p.minY()&&p.y()<=p.floorY());
                if(!p.grounded()) {
                    // No prescribed number of turns. The launch sets the
                    // direction, even across the apex and every rebound.
                    if(!sign)sign=yaw>0?1:-1;
                    const float speed=sign*yaw/dt;
                    assert(b.spinning()&&speed>.25f&&speed<9);
                    if(rate>0)assert(speed<=rate+.005f);
                    assert(sign*bank<0&&nod*last.pitch>=-1e-5f);
                    rate=speed;
                    if(p.impact()>0)++rebounds;
                    if(rebounds)afterHit+=std::abs(yaw);
                    back|=std::cos(v.yaw)<-.8f;
                } else if(p.impact()>0) {
                    assert(landed<0&&sign*yaw>=-.001f);
                    landed=i;
                } else if(landed>=0)turnHome+=std::abs(yaw);
                last=v;
                if(landed<0) continue;
                const float t=(i-landed)*dt;
                if(t>.055f&&t<.10f)
                    tucked|=v.eyeOpen<.31f&&v.stretch<-.03f;
                if(t>.55f&&t<.68f) {
                    assert(b.active()&&!b.spinning());
                    assert(std::abs(a.yaw)+std::abs(a.pitch)+std::abs(a.roll)<.001f);
                    assert(a.gazeX==0&&a.gazeY==0&&a.bend==0);
                    if(n==0)assert(a.curl<-.95f&&a.eyeOpen<.22f);
                    if(n==1)assert(a.eyeOpen>1.28f&&a.eyeWide>1.10f);
                    if(n==2)assert(a.curl>.90f&&a.eyeOpen<.22f);
                    auto sleep=looking;sleep.curl=1;sleep.eyeOpen=.19f;
                    assert(std::abs(b.apply(sleep).eyeOpen-.19f)<.001f);
                    front=true;
                }
                if(t>1.16f) {
                    assert(!b.active()&&!b.spinning()&&a.yaw==looking.yaw);
                    assert(a.gazeX==looking.gazeX&&a.curl==0);
                    break;
                }
            }
            assert(tucked&&front&&rebounds>0&&afterHit>.08f);
            assert(turnHome<tau*.5f+.5f); // never spin a whole extra lap to face front
            if(kind!=2)assert(back);
        }
    }
    // Disabled spin, a tiny correction, and the grounded crawler should
    // never acquire the new face-forward hold or the emotional flourish.
    for(int kind:{0,1,2}) {
        Placement p;
        prune::Bounce b;
        p.screens({primary});p.crawler(kind==2);p.gravity(true);
        p.restore(960,1040,80,true);b.spin(kind==1);
        if(!kind)p.bounce(1);
        else {p.grab(p.x(),p.y());p.drag(800,kind==1?990:150,.16f);p.release(.25f);}
        int landed=-1;
        for(int i=0;i<480;++i) {
            p.tick(1.f/60);b.tick(p,true,1.f/60);
            assert(!b.spinning());
            if(p.grounded()&&p.impact()>0)landed=i;
            if(landed>=0&&i==landed+36) {
                const auto a=b.apply(looking);
                assert(a.yaw==looking.yaw&&a.gazeX==looking.gazeX&&a.curl==0);
                assert(std::abs(a.eyeOpen-1)<.002f);
            }
        }
        assert(landed>=0&&!b.active());
    }
}

void inPlaceTurns() {
    for(int hz:{30,60,120}) for(bool gravity:{false,true}) for(int mode:{0,1,2}) {
        Placement p;
        p.screens({primary});p.gravity(gravity);p.restore(960,1040,80,true);
        prune::Bounce b;
        b.spin(mode!=0);
        const int x=p.x(),y=p.y(),frames=hz/3;
        const float dt=1.f/hz;
        float last=0;
        for(int i=0;i<frames+2*hz;++i) {
            if(mode==2&&i==frames/2)b.spin(false);
            const bool raised=i<frames;
            prune::Pose pose;
            pose.lift=raised?.11f*std::sin(3.14159265f*(i+1)/(frames+1)):0;
            p.tick(dt);b.tick(p,gravity,dt,raised);
            const auto a=b.apply(pose);
            assert(p.x()==x&&p.y()==y&&p.impact()==0&&a.lift==pose.lift);
            const float step=angleStep(a.yaw,last);
            assert(std::abs(step)<9*dt);
            if(raised&&mode==1)assert(b.spinning()&&step>dt);
            if(!mode)assert(!b.spinning()&&a.yaw==0);
            if(i==frames)assert(std::abs(step)<.001f||mode==2);
            if(i==frames+3*hz/5) {
                assert(!b.spinning()&&std::abs(a.yaw)<.001f);
                assert(mode==1?a.curl<-.9f:a.curl==0);
            }
            last=a.yaw;
        }
        assert(!b.active());
    }
}

void crawler() {
    Placement p;
    p.crawler(true);
    p.screens({primary,left});
    p.restore(1000,230,66,true);
    p.walkTo(1700,5);
    p.tick(1);
    assert(!p.walking() && !p.moving() && p.x()==1000 && p.y()==230);
    p.gravity(true);
    p.walkTo(1700,5);
    int impacts = 0;
    for (int i=0; i<720 && p.moving(); ++i) {
        const int oldY = p.y();
        p.tick(1.f/120);
        if (p.impact()>0) ++impacts;
        assert(p.y()>=oldY && p.vy()>=0);
        if (!impacts) assert(p.x()==1000);
        else assert(p.grounded());
    }
    assert(impacts==1 && p.grounded() && p.x()==1700 && !p.moving());
    p.bounce(-1);
    p.hop(1);
    p.leapTo(300,4);
    assert(p.grounded() && !p.moving());

    for (int hz : {12,30,60,144}) {
        const float dt=1.f/hz;
        for (float speed : {1.5f,4.f,10.f,20.f}) {
            p.restore(-1200,1140,66,true);
            const float vmax=speed*p.height();
            p.walkTo(-700,speed);
            assert(p.walking() && p.moving() && p.vx()==0);
            for (int i=0; i<8*hz && p.moving(); ++i) {
                const int oldX=p.x();
                p.walkTo(-700,speed);
                p.tick(dt);
                assert(p.x()>=oldX && p.x()<=-700 && p.grounded());
                assert(!p.thrown() && !p.clingSide());
                assert(p.vx()>=0 && p.vx()<=vmax+.01f);
            }
            assert(p.x()==-700 && !p.walking() && !p.moving());
            p.walkTo(-700,speed);
            assert(!p.walking());
            for (int i=0; i<2*hz; ++i) {
                const float v=p.vx();
                p.walkTo(-700+int(350*std::sin(i*4.*dt)),speed);
                assert(p.vx()==v);
                p.tick(dt);
                assert(std::abs(p.vx()-v)<=7*vmax*dt+.02f);
                assert(std::abs(p.vx())<=vmax+.01f && p.grounded() && p.impact()==0);
            }
            p.walkTo(-7000,speed);
            p.tick(24);
            assert(!p.moving() && p.x()==p.minX());
        }
    }

    p.restore(200,1040,66,true);
    p.walkTo(1700,6);
    p.tick(.35f);
    const float moving=p.vx();
    const int start=p.x();
    p.stopWalk();
    assert(!p.walking() && p.moving() && p.vx()==moving);
    p.tick(.02f);
    assert(p.vx()>0 && p.vx()<moving);
    p.tick(2);
    assert(!p.moving() && p.x()>start && p.x()-start<p.height()*.4);
    p.walkTo(1700,6);
    p.grab(p.x(),p.y());
    assert(!p.walking());
    p.drag(1040,220,.025f);
    p.release(.2f); // Pause after moving the pet, then simply let go.
    assert(p.vy()>=0 && !p.walking() && !p.thrown());
    p.tick(2);
    assert(!p.moving() && p.grounded() && std::abs(p.x()-1040)<=.41*p.height());
    p.walkTo(300,5);
    p.gravity(false);
    assert(!p.moving() && !p.walking());
    p.gravity(true);
    p.crawler(false);
    p.tick(2);
    p.bounce(-1);
    assert(!p.grounded() && p.vy()<0);
}

void simpleDrop(Placement p) {
    int contacts=0;
    for(int i=0;i<1200&&p.moving();++i) {
        int last=p.y();
        p.tick(1.f/120);
        assert(!p.thrown()&&!p.clingSide()&&!p.walking());
        assert(p.y()>=last&&p.vy()>=0);
        contacts+=p.impact()>0;
    }
    assert(contacts==1&&p.grounded()&&!p.moving());
}

void interruptThrow(Placement p) {
    int x=p.x(),y=p.y();
    p.walkTo(x==p.minX()?p.maxX():p.minX(),5);
    assert(!p.walking()&&(p.thrown()||p.clingSide()));
    Placement held=p;
    held.grab(x,y);
    held.tick(.4f);
    assert(held.dragging()&&!held.moving()&&!held.thrown()&&!held.clingSide());
    assert(held.x()==x&&held.y()==y&&!held.impact());
    held.drag((held.minX()+held.maxX())/2,held.floorY()-held.height(),.04f);
    held.release(.25f);
    simpleDrop(held);
    Placement paused=p;
    paused.freeze();
    assert(!paused.thrown()&&!paused.clingSide()&&paused.vx()==0&&paused.vy()==0);
    Placement moved=p;
    moved.screens({{0,0,3840,2160,120}});
    assert(!moved.thrown()&&!moved.clingSide());
    p.gravity(false);
    x=p.x();y=p.y();
    p.tick(8);
    assert(!p.thrown()&&!p.clingSide()&&!p.moving()&&p.x()==x&&p.y()==y);
}

// Apply identical pointer samples to both pets. Compare the first rebound
// against Prune's actual response at this size, rather than a fixed pixel count.
int throwHeight(bool little,int dip,int hz) {
    Placement p;
    p.screens({{0,0,12000,2700,144}});
    p.crawler(little);p.gravity(true);
    p.restore(6000,2700,dip,true);
    const int h=p.height(),floor=p.floorY();
    p.grab(p.x(),floor);
    p.drag(p.x()+h/5,floor-h,.05f);
    p.release(0);
    assert(p.moving()&&p.vy()<0&&p.vx()>0&&!p.walking());
    if(little) {
        assert(p.thrown()&&!p.clingSide());
        interruptThrow(p);
    }
    const int x=p.x(),y=p.y();
    int contacts=0,rebounds=0,rise=0,returnRise=0;
    for(int i=0;i<10*hz&&p.moving();++i) {
        p.tick(1.f/hz);
        assert(!p.clingSide()&&!p.walking());
        if(p.impact()>0) {
            ++contacts;
            rebounds+=p.vy()<0;
            if(little&&contacts==1) {
                assert(p.thrown()&&p.vy()<0);
                interruptThrow(p);
            }
        }
        if(!contacts)rise=std::max(rise,y-p.y());
        if(contacts==1)returnRise=std::max(returnRise,floor-p.y());
        if(little&&!p.grounded())assert(p.thrown());
    }
    assert(rise>h&&p.x()>x+h/2&&p.grounded()&&!p.moving());
    if(little) {
        assert(contacts==2&&rebounds==1&&!p.thrown());
        assert(returnRise>=.05*h&&returnRise<=.31*h+1);
    } else assert(rebounds>=2);
    return returnRise;
}

void edgeSlide(int side,Monitor screen,int hz) {
    Placement p;
    p.screens({screen});p.crawler(true);p.gravity(true);
    p.restore(screen.left+500,screen.bottom-1,66,true);
    const int edge=side<0?p.minX():p.maxX(),h=p.height(),floor=p.floorY();
    const float dt=1.f/hz;
    // A gentle upward drag must still be a plain drop, even at the edge.
    p.restore(edge,floor-2*h,66,true);
    p.grab(edge,p.y());
    p.drag(edge,p.y()-h/6,.25f);
    p.release(0);
    simpleDrop(p);

    p.restore(edge-side*3*h,floor-4*h,66,true);
    p.grab(p.x(),p.y());
    p.drag(edge-side*h,p.y()-h/3,.048f);
    p.release(0);
    assert(p.thrown()&&!p.clingSide()&&side*p.vx()>0);
    Placement late=p;
    for(int i=0;i<hz&&!p.clingSide();++i)p.tick(dt);
    assert(p.thrown()&&p.clingSide()==side&&p.x()==edge&&!p.grounded());
    interruptThrow(p);
    const int caught=p.y();
    int steps=0;
    while(steps<4*hz&&!p.grounded()) {
        assert(p.moving()&&p.clingSide()==side&&p.thrown());
        const int last=p.y();
        p.tick(dt);++steps;
        assert(p.x()==edge&&p.vx()==0&&p.y()>=last&&p.y()<=floor);
        if(steps*dt<=.10f)assert(p.y()==caught);
        if(!p.grounded())assert(p.impact()==0);
    }
    const double freeFall=std::sqrt(2.*(floor-caught)/p.fallAcceleration());
    assert(steps*dt>freeFall*1.2&&steps*dt<3.2f);
    assert(p.impact()>0&&!p.thrown()&&!p.clingSide()&&p.grounded()&&!p.moving());
    late.tick(8);
    assert(late.grounded()&&late.x()==edge&&!late.moving()&&!late.thrown()&&!late.clingSide());

    // A deliberate climb starts after walking to the wall and shares the
    // controlled slide, but must never trigger a throw or a landing bounce.
    p.restore(edge-side*2*h,floor,66,true);
    assert(!p.climb(side,2));
    p.walkTo(edge,3);
    p.tick(5);
    assert(p.x()==edge&&!p.moving()&&!p.climb(-side,2));
    const bool started=p.climb(side,2);
    assert(started&&!p.thrown()&&p.clingSide()==side);
    Placement midway=p;
    midway.tick(.6f);
    interruptThrow(midway);
    int highest=floor,hold=0;
    bool descending=false;
    for(int i=0;i<8*hz&&p.moving();++i) {
        int last=p.y();
        p.tick(dt);
        assert(p.x()==edge&&!p.thrown()&&!p.walking());
        if(p.moving())assert(p.clingSide()==side);
        if(descending)assert(p.y()>=last);
        if(p.y()<highest) { highest=p.y();hold=0; }
        else if(p.y()==highest)++hold;
        else descending=true;
    }
    assert(descending&&std::abs(floor-highest-2*h)<=1&&hold*dt>.25f);
    assert(p.impact()>0&&p.grounded()&&!p.moving()&&!p.clingSide()&&!p.thrown());
}

void crawlerThrows() {
    // A horizontal flick at floor level can launch zy. The same action
    // with gravity off must not begin a throw, a wall catch or a rebound.
    for(bool gravity:{false,true}) {
        Placement p;
        p.screens({primary});p.crawler(true);p.gravity(gravity);
        p.restore(960,primary.bottom,66,true);
        const int floor=p.y();
        p.grab(p.x(),floor);
        p.drag(p.x()+p.height(),floor,.035f);
        p.release(0);
        p.tick(.1f);
        assert(p.thrown()==gravity&&!p.clingSide());
        assert(gravity?p.y()<floor:p.y()==floor);
        p.tick(8);
        assert(!p.moving()&&!p.thrown()&&!p.clingSide()&&p.grounded()==gravity);
    }
    for(int hz:{30,60,144}) {
        for(int dip:{32,66,160}) {
            int weak=throwHeight(true,dip,hz);
            int normal=throwHeight(false,dip,hz);
            assert(weak*3<normal);
        }
        for(int side:{-1,1})for(auto monitor:{primary,left})edgeSlide(side,monitor,hz);
    }
}

void stress() {
    std::mt19937 rng(823);
    Placement p;
    p.screens({primary, left, above});
    for (int i = 0; i < 10000; ++i) {
        p.resize(48 + int(rng()%173));
        p.grab(p.x(), p.y());
        for (int j = 0; j < 5; ++j) {
            p.drag(int(rng()%5700)-2800, int(rng()%3000)-1650, float(rng()%60)/1000);
            assert(p.height() > 0 && std::isfinite(p.vx()) && std::isfinite(p.vy()));
        }
        const int x = p.x(), y = p.y(), h = p.height();
        p.release(float(rng()%170)/1000);
        assert(p.x() == x && p.y() == y && p.height() == h);
        for (int j = 0; j < 240 && p.moving(); ++j)
            p.tick(float(8 + rng()%55)/1000);
        assert(!p.dragging() && !p.moving());
        assert(inside(p, primary) || inside(p, left) || inside(p, above));
    }
    p.gravity(true);
    for (int i = 0; i < 10000; ++i) {
        p.resize(48 + int(rng()%173));
        p.grab(p.x(), p.y());
        p.drag(int(rng()%5700)-2800, int(rng()%3000)-1650, float(rng()%60)/1000);
        p.release(float(rng()%170)/1000);
        if (i%2) p.bounce(i%4==1 ? -1.f : 1.f);
        for (int j=0; j<80 && p.moving(); ++j)
            p.tick(float(10 + rng()%130)/1000);
        p.tick(15);
        assert(p.grounded() && !p.moving());
        const Monitor& m = p.x()<0 ? left : p.y()<0 ? above : primary;
        assert(p.y() == m.bottom - std::ceil(.505*p.height()));
        assert(p.x() >= m.left+.69*p.height() && p.x() <= m.right-.69*p.height());
    }
}
} // namespace

int main() {
    settings();
    crossing();
    fling();
    gravity();
    halfJumps();
    guided();
    rolling();
    rotation();
    landingFaces();
    inPlaceTurns();
    crawler();
    crawlerThrows();
    stress();
    std::cout << "Placement passed: work areas, 7 DPIs, mixed-DPI seams, monitor removal, "
                 "inertia, gravity, half-range jumps, rebound, freezing, 108 rolls, 120 guided landings, 3D turns, "
                 "45 expressive landings, 18 in-place turns and interruptions, ground crawling, "
                 "gentle drops, weak throw rebounds, wall catches, climbs, controlled slides, "
                 "smooth retargeting, 20000 randomized releases.\n";
}
