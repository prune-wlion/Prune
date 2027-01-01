#pragma once
#include "motion.h"
#include <algorithm>
#include <cmath>

namespace prune {

// The menu, studio portraits and the live character share this exact order.
class BeanMotion {
public:
    float heldEffort=1;
    enum Face { Idle, Joy, Curious, Listening, Focused, Sleeping, Surprise, Tired, Shy, Relaxed };

    static Pose portrait(int face) {
        Pose p;
        switch (face) {
        case Joy:
            p.eyeOpen=.215f; p.eyeWide=1.21f; p.curl=-1;
            p.pitch=.052f; p.stretch=.022f;
            break;
        case Curious:
            p.eyeOpen=1.15f; p.eyeWide=1.09f;
            p.pitch=.055f; p.roll=-.092f; p.bend=.025f;
            p.gazeX=.26f; p.gazeY=.23f; p.stretch=.027f;
            break;
        case Listening:
            p.pitch=-.063f; p.stretch=.017f; p.bend=-.018f;
            p.eyeOpen=1.025f; p.gazeY=.18f; p.yaw=-.057f;
            break;
        case Focused:
            // Symmetric, softly narrowed eyes. No inward rotation.
            p.eyeOpen=.61f; p.eyeWide=1.02f;
            p.pitch=-.026f; p.gazeY=-.14f;
            break;
        case Sleeping:
            p.eyeOpen=.18f; p.eyeWide=1.12f; p.curl=1;
            p.stretch=-.126f; p.pitch=-.023f; p.gazeY=.09f;
            break;
        case Surprise:
            p.eyeOpen=1.32f; p.eyeWide=1.24f; p.stretch=.074f;
            p.pitch=.067f; p.gazeY=.19f;
            break;
        case Tired:
            p.eyeOpen=.48f; p.eyeWide=1.04f; p.curl=.17f;
            p.stretch=-.068f; p.pitch=-.044f; p.roll=.034f; p.gazeY=-.26f;
            break;
        case Shy:
            p.eyeOpen=.70f; p.eyeWide=.89f;
            p.stretch=-.056f; p.pitch=-.082f; p.roll=.063f;
            p.yaw=.23f; p.gazeX=.52f; p.gazeY=-.42f;
            break;
        case Relaxed:
            p.eyeOpen=.195f; p.eyeWide=1.16f; p.curl=.74f;
            p.stretch=.012f; p.pitch=.044f; p.roll=-.025f;
            break;
        default: break;
        }
        return p;
    }

    int state() const { return face_; }
    bool active() const {
        if (face_==Focused) {
            // Let the app ramp up before a blink, even if the shared idle
            // clock has reached the sleeping refresh rate.
            const float beat=std::fmod(age_,9.65f);
            if ((beat>3.74f&&beat<4.46f)||(beat>8.61f&&beat<9.34f)) return true;
        }
        return age_<fade_ || (face_==Joy && age_<.87f);
    }

    void choose(int id, Motion& motion) {
        if (id<Idle || id>Relaxed) return;
        motion.trigger(id==Sleeping ? Action::Sleep : Action::Idle);
        hold_=id==Sleeping ? 0 : 4.f;
        if(id==Sleeping&&motion.action()!=Action::Sleep)return;
        manual_=Face(id);
        transition(manual_);
        hop_=manual_==Joy;
    }

    void celebrate() {
        transition(Joy);
        hop_=true;
    }

    void tick(float dt,const Motion& motion,bool nearby,bool quiet,bool game,
              float gaze,float hug,float tuck,float catchBall,bool travelling=false) {
        if (!(dt>0) || !std::isfinite(dt)) return;
        const Action a=motion.action();
        const Pose base=motion.pose();
        elapsed_=std::fmod(elapsed_+dt,120.f);
        interest_=nearby ? std::min(9.f,interest_+dt) : 0.f;
        hold_=std::max(0.f,hold_-dt);
        if (a==Action::Click || a==Action::Drag || a==Action::Wake ||
            motion.wantsSleep() || quiet || game) hold_=0;

        Face desired=Idle;
        if (a==Action::Drag) desired=Surprise;
        else if (quiet) desired=Focused;
        else if (a==Action::Sleep) desired=Sleeping;
        else if (motion.wantsSleep()) desired=Idle; // finish a hop before closing the eyes
        else if (travelling&&(a==Action::Rest||(hold_>0&&manual_==Relaxed))) desired=Listening;
        else if (hold_>0) desired=manual_;
        else if (a==Action::Click) {
            const bool peering=a==lastAction_ &&
                (face_==Curious || (face_==Surprise && age_>.54f));
            desired=peering ? Curious : Surprise;
        }
        else if (a==Action::Release || a==Action::Wake) desired=Curious;
        else if (a==Action::Happy || a==Action::Jump || std::abs(hug)>.18f) desired=Joy;
        else if (a==Action::Rest) desired=Relaxed;
        else if (a==Action::Shy || tuck>.19f) desired=Shy;
        else if (a==Action::Deadpan) desired=Tired;
        else if (catchBall>.14f) desired=Joy;
        else if (game) desired=std::abs(gaze)>.08f ? Listening : Curious;
        else if (interest_>0 && interest_<8) desired=interest_<1.36f ? Curious : Listening;
        else if (a==Action::Roll || std::abs(gaze)>.12f) desired=Curious;
        // A drag starts at the system movement threshold, even if a recent
        // click already left zy on the surprised face.
        if (desired!=face_ || (a==Action::Drag && lastAction_!=a)) {
            transition(desired);
            if(lastAction_==Action::Drag)fade_=.22f;
        }
        lastAction_=a;
        age_+=dt;
        Pose target=portrait(face_);
        animate(target,base,a,quiet,game);
        value_=interpolate(from_,target,smooth(age_/fade_));
        // Interrupted hops finish their descent promptly, even when the new
        // expression (e.g. falling asleep) takes a full second to settle.
        if (from_.lift>0 && age_<fade_)
            value_.lift=from_.lift*(1-smooth(age_/std::min(.15f,fade_)));
        // A short lag in the lower lobes makes the cap move first. A slow
        // breath barely disturbs them, but an abrupt squeeze has a soft echo.
        skirt_+=(value_.stretch-skirt_)*(1-std::exp(-dt*11));
        value_.lag=std::clamp((skirt_-value_.stretch)*10,-1.f,1.f);
        if(face_==Sleeping&&a!=Action::Drag){
            float u=std::fmod(age_,12.8f);
            value_.tapRight+=.24f*pulse(u,4.12f,4.38f,4.91f);
            value_.tapLeft+=.13f*pulse(u,4.36f,4.57f,5.22f);
        }
        if(a==Action::Wake){
            const float age=motion.wakeAge();
            if(motion.touchedAwake()){
                float steady=pulse(age,.09f,.46f,1.04f);
                value_.rub=motion.wakeSide()*.87f*steady;
                value_.dab=.66f*steady;
                value_.roll-=motion.wakeSide()*.11f*steady;
                value_.eyeOpen*=std::clamp(base.eyeOpen,.38f,1.17f);
            }else{
                value_.tapLeft+=.55f*pulse(age,.16f,.55f,.87f);
                value_.tapRight+=.46f*pulse(age,.43f,.78f,1.13f);
            }
        }
    }

    Pose pose() const { return value_; }

private:
    Face face_=Idle,manual_=Idle;
    Action lastAction_=Action::Idle;
    bool hop_=false;
    Pose from_{},value_{};
    float age_=1,fade_=.28f,hold_=0,interest_=0,elapsed_=0,skirt_=0;

    static float mix(float a,float b,float k) { return a+(b-a)*k; }
    static float smooth(float t) {
        t=std::clamp(t,0.f,1.f);
        return t*t*(3-2*t);
    }
    static float pulse(float t,float begin,float peak,float end) {
        return smooth((t-begin)/(peak-begin))*(1-smooth((t-peak)/(end-peak)));
    }
    void transition(Face face) {
        from_=value_; face_=face; age_=0; hop_=false;
        fade_=face==Sleeping ? 1.12f : face==Relaxed ? .63f :
            face==Tired ? .48f : face==Surprise ? .13f :
            face==Joy ? .21f : .32f;
    }
    static Pose interpolate(const Pose& a,const Pose& b,float k) {
        if(k>=1) return b;
        Pose v;
        v.eyeOpen=mix(a.eyeOpen,b.eyeOpen,k); v.eyeWide=mix(a.eyeWide,b.eyeWide,k);
        v.curl=mix(a.curl,b.curl,k);
        v.irritation=mix(a.irritation,b.irritation,k);
        v.rub=mix(a.rub,b.rub,k);v.dab=mix(a.dab,b.dab,k);
        v.gazeX=mix(a.gazeX,b.gazeX,k); v.gazeY=mix(a.gazeY,b.gazeY,k);
        v.yaw=mix(a.yaw,b.yaw,k); v.pitch=mix(a.pitch,b.pitch,k); v.roll=mix(a.roll,b.roll,k);
        v.stretch=mix(a.stretch,b.stretch,k); v.bend=mix(a.bend,b.bend,k);
        v.dent=mix(a.dent,b.dent,k);
        const float contact=v.dent>0 ? k*b.dent/v.dent : k;
        v.dentX=mix(a.dentX,b.dentX,contact); v.dentY=mix(a.dentY,b.dentY,contact);
        return v;
    }

    void struggle(Pose& p,const Pose& base,float t) const {
        // Surprise, then repeated efforts with a short breath between them.
        // The user's grip stays fixed. The crown pulls first and the native
        // skirt folds kick alternately, slightly behind the twist.
        const float wind=smooth((t-.09f)/.18f)*heldEffort;
        const float phase=16.7f*t+.58f*std::sin(4.5f*t);
        const float breath=pulse(std::fmod(t,1.77f),1.24f,1.46f,1.72f);
        const float force=wind*(1-.50f*breath);
        const float swing=std::sin(phase),counter=std::sin(phase-.72f);
        const float strain=.5f+.5f*std::cos(phase*2-.28f);
        p.irritation=wind*(1-.24f*breath);
        p.eyeOpen=mix(1.32f,.24f+.19f*strain+.18f*breath,wind);
        p.eyeWide=1+.24f*heldEffort;
        p.eyeOpen-=.49f*(1-heldEffort);
        p.curl=.06f*wind;
        p.gazeX=.34f*base.gazeX-.41f*swing*force;
        p.gazeY=.26f*base.gazeY+.39f*wind;
        p.yaw=.53f*base.yaw+.392f*force*swing;
        p.roll=.31f*base.roll+.138f*force*counter;
        p.pitch=.48f*base.pitch+.052f+.073f*std::sin(phase-.43f)*force;
        p.bend=.49f*base.bend-.064f*force*counter;
        p.stretch=.40f*base.stretch+.071f*(1-wind)+.069f*force*std::cos(phase*2-.73f);
        p.rub=.925f*force*std::sin(phase-1.37f);
        p.dab=.49f*std::abs(p.rub);
    }

    void animate(Pose& p,const Pose& base,Action a,bool quiet,bool game) const {
        const float t=age_;
        if(a==Action::Drag){struggle(p,base,t);return;}
        // A slower independent rhythm keeps the two companions out of sync.
        const float breath=std::sin(elapsed_*1.309f+.34f);
        p.stretch+=breath*(quiet?.006f:.009f);
        if (face_==Sleeping) {
            p.stretch+=.43f*(base.stretch+.12f);
            p.pitch-=.042f*pulse(t,.08f,.73f,1.21f);
            return;
        }
        if (face_==Relaxed && a==Action::Rest) {
            float ease=smooth((t-.27f)/1.37f)*(1-smooth((t-11.55f)/1.34f));
            p.stretch-=.151f*ease;
            p.pitch-=.062f*ease;
        }
        if (face_==Joy) {
            // Requested joy or a completed timer earns one tiny in-place hop.
            // Smiling in response to a catch or greeting stays grounded.
            p.stretch+=-.082f*pulse(t,0,.21f,.38f)+.046f*pulse(t,.23f,.45f,.77f);
            p.roll+=.035f*pulse(t,.14f,.43f,.84f);
            if (hop_) {
                const float u=std::clamp((t-.26f)/.30f,0.f,1.f);
                p.lift=.062f*4*u*(1-u);
                p.stretch-=.062f*pulse(t,.52f,.62f,.81f);
            }
        } else if (face_==Surprise) {
            float settle=smooth((t-.50f)/.69f);
            p.eyeOpen-=.18f*settle; p.eyeWide-=.12f*settle;
            p.stretch-=.058f*settle;
        } else if (face_==Shy) {
            float peek=pulse(t,1.1f,1.75f,2.61f);
            p.yaw-=.116f*peek; p.gazeX-=.94f*peek; p.gazeY+=.35f*peek;
        } else if (face_==Tired) {
            float nod=pulse(t,.43f,1.19f,1.84f);
            p.stretch-=.018f*nod; p.pitch-=.053f*nod; p.eyeOpen-=.135f*nod;
        }
        const bool watching=hold_<=0 && !quiet && !game &&
            (face_==Idle || face_==Curious || face_==Listening);
        if (watching) {
            p.yaw+=.75f*base.yaw; p.roll+=.45f*base.roll; p.pitch+=.62f*base.pitch;
            p.bend+=.56f*base.bend;
            p.gazeX=base.gazeX; p.gazeY=base.gazeY;
        }
        if (a==Action::Click || a==Action::Release) {
            p.dent=base.dent; p.dentX=base.dentX; p.dentY=base.dentY;
            p.bend+=base.bend;
            if (!quiet) {
                p.stretch=.86f*base.stretch+.30f*p.stretch;
                p.roll=.48f*base.roll; p.pitch+=.4f*base.pitch;
                p.gazeX=base.gazeX; p.gazeY=base.gazeY;
                p.eyeOpen*=std::min(1.f,base.eyeOpen);
            }
        }
        if (face_==Focused) {
            // A focus session can last much longer than Motion::sleepAfter.
            // Keep this quiet expression breathing and blinking independently.
            const float beat=std::fmod(age_,9.65f);
            const float blink=pulse(beat,4.14f,4.25f,4.46f)+pulse(beat,9.01f,9.14f,9.34f);
            p.eyeOpen=mix(p.eyeOpen,.18f,blink);
            p.curl=mix(p.curl,.60f,blink);
            p.pitch+=.006f*std::sin(t*1.31f);
            p.gazeX=.074f*std::sin(t*.68f);
            p.gazeY+=.046f*std::sin(t*.73f);
        } else if (a==Action::Idle && face_!=Joy && face_!=Relaxed) {
            const float blink=std::clamp((1-base.eyeOpen)/.84f,0.f,1.f);
            p.eyeOpen=mix(p.eyeOpen,.18f,blink);
            p.curl=mix(p.curl,.57f,blink);
        }
    }
};

inline Pose beanPortrait(int id) { return BeanMotion::portrait(id); }

} // namespace prune
