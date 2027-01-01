// Synthetic events only. Do not register an input sink or read any device.
#include "beat.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace prune;
namespace {
void filters() {
    RAWINPUT packet{};
    packet.header.dwType=RIM_TYPEKEYBOARD;
    for(USHORT flag:{0,RI_KEY_E0,RI_KEY_E1}) {
        packet.data.keyboard.Flags=flag;
        assert(ActivitySource::classify(packet)==Activity::Key);
        packet.data.keyboard.Flags|=RI_KEY_BREAK;
        assert(ActivitySource::classify(packet)==Activity::None);
    }
    packet={};packet.header.dwType=RIM_TYPEMOUSE;
    auto mouse=[&](USHORT flags) {
        packet.data.mouse.usButtonFlags=flags;
        return ActivitySource::classify(packet);
    };
    for(int button=0;button<5;++button) {
        assert(mouse(1<<(2*button))==Activity::Click);
        assert(mouse(2<<(2*button))==Activity::None);
    }
    assert(mouse(0)==Activity::None);
    assert(mouse(RI_MOUSE_WHEEL)==Activity::Wheel&&mouse(RI_MOUSE_HWHEEL)==Activity::Wheel);
    assert(mouse(RI_MOUSE_BUTTON_1_DOWN|RI_MOUSE_WHEEL)==Activity::Click);
    packet.header.dwType=RIM_TYPEHID;
    assert(ActivitySource::classify(packet)==Activity::None);
}

struct Rig {
    Beats beat;
    BeatOptions opt;
    Orbit orbit;
    Pose plum,bean;
    unsigned ready=3;
    float dt=1.f/60;
    struct Hit {int foot;float gain;int frame;};
    int frame=0;
    std::vector<Hit> hits;
    int input(Activity kind=Activity::Key,bool focused=false) {
        return beat.input(kind,opt,focused,ready);
    }
    void advance(int count=1) {
        while(count-->0) {
            ++frame;
            beat.tick(dt,opt,ready,orbit,[&](int foot,float gain) {
                assert(gain>0&&gain<=1.601f);
                hits.push_back({foot,gain,frame});
            });
            auto ball=orbit.point();
            plum={};bean={};
            beat.shape(plum,ball,false,opt,0,0,0,0,true);
            beat.shape(bean,ball,true,opt,0,0,0,0,true);
            assert(std::isfinite(ball.y)&&std::abs(plum.orbPulse)<.17f);
            for(auto p:{plum,bean}) {
                assert(p.stretch>=-.21f&&p.stretch<=.125f&&std::abs(p.roll)<.20f);
                assert(std::abs(p.tapLeft)<=1&&std::abs(p.tapRight)<=1);
                assert(p.eyeOpen>=.13f&&p.eyeOpen<=1.48f);
            }
        }
    }
    void idle() {
        advance(int(6/dt));
        assert(!beat.active()&&beat.velocity()==0);
        assert(plum.stretch==0&&bean.stretch==0&&plum.orbPulse==0);
        assert(bean.tapLeft==0&&bean.tapRight==0);
    }
};

void timing() {
    for(int hz:{30,60,120}) {
        Rig r;r.dt=1.f/hz;r.opt.mode=0;
        for(int i=0;i<8;++i) {
            assert(r.input()==3);
            r.advance();
            assert(r.hits.size()==size_t(i*2));
            assert((i%2?r.bean.tapRight:r.bean.tapLeft)>0);
            const int start=r.frame;
            while(r.hits.size()==size_t(i*2)&&r.frame-start<hz/8)r.advance();
            assert(r.hits.size()==size_t(i*2+2));
            auto a=r.hits[2*i],b=r.hits[2*i+1];
            assert(a.frame==b.frame&&a.foot==0&&b.foot==(i%2?1:-1));
            assert((i%2?r.bean.tapRight:r.bean.tapLeft)<-.36f);
            r.advance();
            assert(r.plum.stretch<0&&r.bean.stretch<0&&r.plum.orbPulse>0);
            r.advance(hz/5);
        }
        assert(r.orbit.phase>0);
        r.idle();
        assert(r.hits.size()==16);
    }
}

void routing() {
    for(unsigned who:{1u,2u,3u})for(int mode:{0,1,2}) {
        Rig r;r.ready=who;r.opt.mode=mode;
        bool shared=false;
        for(int i=0;i<20;++i) {
            const int mask=r.input();
            if(who!=3)assert(mask==int(who));
            else if(!mode)assert(mask==3);
            else if(mode==1)assert(mask==1+(i%2));
            else {
                if(!i)assert(mask==3);
                else if(mask==3)shared=true;
                else assert(mask==1+(i%2));
            }
            const size_t old=r.hits.size();
            r.advance(6);
            assert(r.hits.size()==old+(mask==3?2:1));
            if(mask&1)assert(r.hits[old].foot==0);
            if(mask&2)assert(std::abs(r.hits.back().foot)==1);
        }
        if(who==3&&mode==2) {
            assert(shared&&r.input(Activity::Click)==2);
            r.idle();
            assert(r.input()==1); // answer the last solo after a long pause
        }
        if(who==2)assert(r.orbit.phase==0&&r.plum.stretch==0);
        if(who==1)assert(r.bean.stretch==0&&r.bean.tapLeft==0&&r.bean.tapRight==0);
        Rig finale;finale.ready=who;finale.beat.celebrate();finale.idle();
        assert(finale.hits.size()==(who==1?3u:who==2?2u:5u));
        for(auto h:finale.hits)assert(who&(h.foot?2u:1u));
    }
}

void switches() {
    Rig r;
    r.ready=0;assert(!r.input());
    r.ready=3;r.opt.keyboard=false;
    assert(!r.input()&&!r.input(Activity::None)&&!r.beat.active());
    r.opt.mouse=false;
    assert(!r.input(Activity::Click)&&!r.input(Activity::Wheel));
    r.opt.mouse=true;
    assert(r.input(Activity::Wheel)==3&&!r.input(Activity::Wheel));
    r.advance(3);assert(!r.input(Activity::Wheel));
    r.advance(2);assert(r.input(Activity::Wheel));
    r.opt.enabled=false;
    r.advance();assert(!r.beat.active()&&!r.input(Activity::Click));
    r.hits.clear();r.opt.enabled=true;r.idle();assert(r.hits.empty());
    r.opt.keyboard=true;r.opt.tap=r.opt.body=r.opt.orbit=false;
    const float phase=r.orbit.phase;
    assert(r.input()==3);r.advance(5);
    assert(r.plum.stretch==0&&r.bean.stretch==0&&r.bean.tapLeft==0&&r.bean.tapRight==0);
    assert(r.plum.orbPulse==0&&r.orbit.phase==phase);
    r.opt.tap=true;
    auto ball=r.orbit.point();Pose pose;
    r.beat.shape(pose,ball,true,r.opt,0,.09f,.03f,.02f,false);
    assert(!pose.tapLeft&&!pose.tapRight&&!pose.lift);
    r.beat.clear();r.hits.clear();r.input();r.ready=0;r.advance(8);
    r.ready=3;r.idle();assert(r.hits.empty());
}

void intensity() {
    auto force=[](int level,bool focus,int sensitivity,int pad) {
        Rig r;r.opt.intensity=level;r.opt.focus=0;
        r.opt.sensitivity=sensitivity;r.opt.force=pad;
        r.input(Activity::Key,focus);r.advance(6);
        assert(r.hits.size()==2);
        return r.hits[1].gain;
    };
    const float standard=force(1,false,100,100);
    assert(force(0,false,100,100)<standard&&standard<force(2,false,100,100));
    assert(force(2,true,100,100)==force(0,false,100,100));
    assert(force(1,false,25,100)<standard&&force(1,false,100,200)>standard);
    Rig r;r.opt.sensitivity=r.opt.force=r.opt.motion=r.opt.speed=200;r.opt.intensity=2;
    for(int i=0;i<600;++i) {
        for(int n=0;n<32;++n)r.input(n%3?Activity::Key:Activity::Click);
        const auto old=r.hits.size();
        r.advance();
        assert(r.hits.size()<=old+3&&r.beat.velocity()<=4.26f);
    }
    const auto end=r.hits.size();r.idle();
    assert(end>0&&r.hits.size()<=end+3);
}

void ground() {
    for(int hz:{30,60,120})for(int dir:{-1,1}) {
        GroundRoll roll;
        const float dt=1.f/hz;
        for(int i=0;i<hz;++i) {
            float prev=roll.value();
            roll.tick(dt,dir*3,80,.46f,true,false);
            float delta=std::remainder(roll.value()-prev,6.28318531f);
            assert(std::abs(delta+dir*3/(80*.46f))<.00001f);
        }
        for(int i=0;i<hz/2;++i) {
            float prev=roll.value();
            roll.tick(dt,0,80,.46f,false,false);
            assert(std::abs(roll.value())<=std::abs(prev));
        }
        assert(roll.value()==0);
        roll.tick(dt,dir*6,80,.46f,true,false);
        roll.tick(dt,0,80,.46f,true,true);assert(roll.value()==0);
    }
}
}
int main() {
    filters();timing();routing();switches();intensity();ground();
    std::puts("PASS: synthetic activity filters, synchronized and alternating contacts, solo and duet, "
              "gain, focus, cancellation, 19200 burst events, idle and ground rotation.");
}
