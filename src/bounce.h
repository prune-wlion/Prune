#pragma once
#include "motion.h"
#include "placement.h"
#include <algorithm>
#include <cmath>
namespace prune {
// Soft body response is separate from the ballistic centre of mass. It also
// decays when a throw is interrupted by a click, grip or a change of mode.
class Bounce {
    float flight=0, lean=0, slap=0, age=1;
    struct Angles { float yaw=0, pitch=0, roll=0; };
    static constexpr float tau=6.28318530718f;
    bool enabled_=true, flying_=false, inPlace_=false;
    unsigned variation_=0;
    Angles rotation_, landed_;
    float omega_=0, bank_=0, nod_=0, lastContactIn_=0;
    float settle_=1, coast_=0;
    bool righting_=false;
    float recovery_=2, response_=0, momentum_=0;
    unsigned mood_=0;
    static constexpr float recoverTime=1.08f;

    static float ease(float t,float begin,float end) {
        const float u=std::clamp((t-begin)/(end-begin),0.f,1.f);
        return u*u*(3-2*u);
    }

    void faceFront(Pose& p) const {
        const float t=recovery_;
        if (t>=recoverTime||response_==0) return;
        const auto beat=[t](float a,float b,float c) {
            return ease(t,a,b)*(1-ease(t,b,c));
        };
        // Let sleep and intentional expressions take over without reopening
        // closed eyes. The eyes settle first, then the head and shoulders.
        const float w=response_*(1-ease(std::abs(p.curl),.22f,.90f));
        const float hold=1-ease(t,.74f,recoverTime);
        const float gaze=1-w*ease(t,.06f,.28f)*hold;
        const float body=1-w*ease(t,.09f,.47f)*hold;
        const float turn=momentum_*w*beat(0,.10f,.34f);
        const float press=w*beat(0,.075f,.19f),rise=w*beat(.12f,.235f,.42f);
        p.gazeX*=gaze;p.gazeY*=gaze;
        p.yaw=p.yaw*body-.039f*momentum_*w*beat(.26f,.35f,.47f);
        p.roll=p.roll*body-.102f*turn;
        p.pitch=p.pitch*body-.122f*press+.054f*rise;
        p.bend=p.bend*body+.032f*turn;
        p.stretch=std::clamp(p.stretch-.047f*press+.031f*rise,-.293f,.164f);

        // A quick squeeze at contact, then delight, surprise or relief.
        const float react=w*ease(t,.31f,.49f)*(1-ease(t,.70f,.92f));
        const float close=press+(mood_==2?0:react);
        const float wide=.21f*rise+(mood_==2?.31f*react:0);
        p.eyeOpen=std::min(1.5f,p.eyeOpen+(.18f-p.eyeOpen)*close+wide);
        p.eyeWide=std::min(1.4f,p.eyeWide+.13f*close+.46f*wide);
        p.curl+=(.80f-p.curl)*press;
        if(mood_!=2)p.curl+=((mood_==1?-1.f:.93f)-p.curl)*react;
    }

    void advance(float dt) {
        // The trajectory never sets an angle. Integrate the velocity with a
        // little air drag. Banking and yaw stay continuous through the apex.
        constexpr float drag=.055f;
        const float angle=-omega_*std::expm1(-drag*dt)/drag;
        rotation_.yaw+=angle;
        rotation_.pitch+=nod_*angle;
        rotation_.roll+=bank_*angle;
        omega_*=std::exp(-drag*dt);
    }

    void releaseTurn(bool landed) {
        // Decide how to get upright only after the final contact. Absorb
        // residual angular speed before pushing back toward the viewer.
        coast_=landed?omega_*.019f:0;
        landed_={std::remainder(rotation_.yaw+coast_,tau),
                 std::remainder(rotation_.pitch,tau),std::remainder(rotation_.roll,tau)};
        flying_=inPlace_=false;
        omega_=settle_=0;
        righting_=landed;
        if(landed) {
            recovery_=0;
            response_=1;
            mood_=variation_%3;
            momentum_=std::clamp(landed_.yaw*1.6f,-1.f,1.f);
        } else response_=0;
    }

    void turn(const Placement& pos,bool air,bool enabled,bool raised,float dt) {
        recovery_+=dt;
        const bool held=pos.dragging();
        const bool littleHop=raised&&!held&&!air;
        const bool rotate=enabled_&&!held&&(littleHop||
            (air&&(flying_||pos.fallAcceleration()<16*pos.height()||pos.timeToLand()>.24f)));
        if(rotate) {
            if(!flying_) {
                ++variation_;
                const float direction=std::abs(pos.vx())>2?std::copysign(1.f,pos.vx())
                                                          :(variation_%2?1.f:-1.f);
                const float speed=std::min(7.f,std::abs(pos.vx())/pos.height());
                omega_=direction*(littleHop?2.52f:5.72f+.2f*speed);
                bank_=littleHop?-.16f:-.055f-.009f*(variation_%3);
                nod_=variation_%2?.024f:-.019f;
                response_=0;
                settle_=1;
                flying_=true;
            }
            inPlace_=littleHop;
            if(!littleHop&&pos.impact()>0) {
                // A rebound dissipates spin without reversing it. Split the
                // timestep so only the time after impact uses the lower rate.
                const float until=std::clamp(lastContactIn_,0.f,dt);
                advance(until);
                omega_*=.82f;
                advance(dt-until);
            } else advance(dt);
            lastContactIn_=air?pos.timeToLand():0;
            return;
        }
        if(flying_) {
            const bool landed=enabled_&&!held&&(inPlace_||(enabled&&pos.grounded()&&pos.impact()>0));
            if(landed&&!inPlace_)advance(std::clamp(lastContactIn_,0.f,dt));
            releaseTurn(landed);
        } else if(settle_<1) settle_=std::min(1.f,settle_+dt);
        if(held||!enabled_)response_=std::max(0.f,response_-dt*10);
        if(settle_<1) {
            const float k=1-ease(settle_,righting_?.078f:0.f,righting_?.50f:.30f);
            const float brake=1-ease(settle_,0,.078f);
            rotation_={landed_.yaw*k-coast_*brake,landed_.pitch*k,landed_.roll*k};
        }
    }
public:
    void spin(bool enabled) { enabled_=enabled; }
    bool spinning() const {
        return flying_ || std::abs(rotation_.yaw)+std::abs(rotation_.pitch)
                              +std::abs(rotation_.roll)>.002f;
    }
    void tick(const Placement& pos, bool enabled, float dt, bool raised=false) {
        if (!(dt>0) || !std::isfinite(dt)) return;
        const bool air=enabled&&!pos.dragging()&&!pos.grounded();
        turn(pos,air,enabled,raised,dt);
        const float k=1-std::exp(-17*dt);
        float speed=std::min(1.f,std::abs(pos.vy())/pos.height()/12);
        flight+=k*((air?speed:0)-flight);
        lean+=k*((air?std::tanh(pos.vx()/pos.height()/8):0)-lean);
        age+=dt;
        if (pos.impact()>0) {
            age=.015f;
            slap=std::min(1.f,pos.impact()/13);
        }
    }
    bool active() const {
        return age<.38f||flight>.01f||std::abs(lean)>.01f||spinning()
            ||(recovery_<recoverTime&&response_>0);
    }
    Pose apply(Pose p) const {
        const float press=slap*std::sin(25*age)*std::exp(-11*age);
        p.stretch=std::clamp(p.stretch+.066f*flight-.232f*press,-.293f,.164f);
        if(!enabled_)p.roll-=lean*.15f;
        p.bend-=lean*.028f;
        p.eyeOpen=std::max(.104f,p.eyeOpen+.075f*flight-.65f*std::max(0.f,press));
        faceFront(p);
        p.yaw+=rotation_.yaw;
        p.pitch+=rotation_.pitch;
        p.roll+=rotation_.roll;
        return p;
    }
};
}
