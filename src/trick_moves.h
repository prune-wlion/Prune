#pragma once
#include "motion.h"
#include <algorithm>
#include <cmath>

namespace prune {

// The winding direction is in the trigger id, not the side on which the
// circle closed. A triple knock starts on the same side as the last tap.
struct TrickMoves {
    static constexpr int count=6;
    static constexpr float duration(int id) {
        constexpr float length[]={3.22f,3.52f,3.68f,3.34f,2.96f,3.14f};
        return id>=0&&id<count?length[id]:0;
    }

    static Pose sample(int id,float t,int sign) {
        Pose p;
        if(!(t>0&&t<duration(id)))return p;
        const float side=sign<0?-1.f:1.f;
        const auto s=[t](float a,float b) {
            const float x=std::clamp((t-a)/(b-a),0.f,1.f);
            return x*x*(3-2*x);
        };
        const auto beat=[&](float a,float b,float c) {
            return s(a,b)*(1-s(b,c));
        };
        const auto hold=[&](float a,float b,float c,float d) {
            return s(a,b)*(1-s(c,d));
        };
        constexpr float tau=6.28318531f;
        switch(id) {
        case 0: { // Roll the gaze clockwise from twelve; the satellite lags behind it.
            const float active=hold(.02f,.34f,1.76f,2.20f),a=tau*s(.28f,1.90f);
            const float x=active*std::sin(a),y=active*std::cos(a);
            const float chime=beat(1.86f,2.11f,2.39f);
            const float joy=hold(2.02f,2.35f,2.72f,3.15f);
            p.yaw=.67f*x; p.pitch=.46f*y; p.gazeX=.95f*x; p.gazeY=.95f*y;
            p.roll=-.29f*x; p.stretch=.095f*y-.14f*chime;
            p.orbAngle=-2.80f*beat(.33f,1.92f,3.15f);
            p.orbPulse=.13f*chime; p.orbRadius=.126f*active;
            p.eyeOpen=1+.18f*active-.81f*joy; p.curl=-joy;
            break;
        }
        case 1: { // An anticlockwise wind-up unwinds in three detents.
            const float turn=hold(.04f,1.01f,1.34f,1.65f);
            const float tick=hold(1.34f,1.65f,1.94f,2.25f);
            const float tock=hold(1.94f,2.25f,2.52f,2.81f);
            const float release=beat(2.52f,2.83f,3.39f);
            const float wind=turn+.64f*tick+.32f*tock;
            const float clack=beat(1.49f,1.66f,1.88f)+beat(2.11f,2.24f,2.46f)+beat(2.66f,2.83f,3.11f);
            p.roll=1.79f*wind-.18f*release;
            p.orbAngle=2.44f*wind-.24f*release; p.orbPulse=.10f*clack;
            p.stretch=-.078f*wind+.082f*clack;
            p.eyeOpen=1-.38f*wind-.40f*clack+.19f*release;
            p.gazeX=-.80f*wind; p.gazeY=.60f*release;
            break;
        }
        case 2: { // Sweep a clockwise ripple from crown to right foot to left.
            const float round=hold(.02f,.27f,2.41f,2.95f);
            const float angle=2*tau*s(.12f,2.76f);
            const float x=round*std::sin(angle),y=round*std::cos(angle);
            const float brake=beat(2.56f,2.90f,3.12f);
            const float dizzy=hold(2.65f,2.99f,3.31f,3.62f);
            // Shift the skirt by a quarter-turn relative to the eyes.
            p.tapRight=-.84f*y-.31f*brake; p.tapLeft=.84f*y-.31f*brake;
            p.lag=-.55f*x; p.roll=-.131f*x+.11f*dizzy;
            p.bend=.054f*x; p.yaw=.43f*x; p.pitch=.16f*y;
            p.gazeX=.89f*x; p.gazeY=.91f*y; p.stretch=.092f*y-.13f*brake;
            p.eyeOpen=1+.19f*round-.60f*dizzy; p.mouth=.82f*dizzy;
            break;
        }
        case 3: { // Wind into a shell, then unfold in reverse, one lobe at a time.
            const float arc=hold(.01f,.25f,1.23f,1.62f);
            const float a=tau*s(.13f,1.60f);
            const float left=-arc*std::sin(a);
            const float coil=hold(.29f,1.46f,1.86f,2.26f);
            const float fan=beat(1.93f,2.31f,2.73f),smile=hold(2.12f,2.44f,2.92f,3.29f);
            p.tuck=.125f*coil; p.lag=-.75f*coil+.67f*fan;
            p.yaw=.58f*left; p.roll=-.138f*left; p.gazeX=.94f*left;
            p.pitch=.16f*arc*std::cos(a)+.12f*fan; p.gazeY=.95f*arc*std::cos(a);
            p.tapLeft=hold(.45f,.87f,1.31f,1.66f)+beat(1.97f,2.29f,2.70f);
            p.tapRight=hold(.94f,1.41f,1.86f,2.12f)+beat(2.26f,2.59f,3.07f);
            p.stretch=-.135f*coil+.11f*fan;
            p.eyeOpen=1-.82f*(coil+smile); p.curl=.91f*coil-.98f*smile;
            break;
        }
        case 4: { // Echo the three knocks across the crown. The third rings out.
            const float one=beat(.08f,.25f,.50f),two=beat(.48f,.66f,.92f),three=beat(.99f,1.20f,1.47f);
            const float ring=hold(1.24f,1.51f,1.77f,2.45f);
            const float wobble=ring*std::sin((t-1.21f)*16.4f);
            const float hit=.75f*one+.85f*two+three,look=hold(1.71f,2.01f,2.45f,2.91f);
            p.dent=.93f*hit; p.dentX=.32f*side*(one-two); p.dentY=.71f*std::min(1.f,2*hit);
            p.roll=.22f*side*(two-one+wobble); p.bend=.041f*side*wobble;
            p.stretch=-.149f*hit+.10f*beat(1.24f,1.52f,1.86f);
            p.orbPulse=.137f*hit; p.orbRadius=.091f*ring; p.orbAngle=.54f*side*wobble;
            p.eyeOpen=1-.77f*hit+.33f*look; p.pitch=.34f*look; p.gazeY=.92f*look;
            break;
        }
        case 5: { // Reply with a single, a cross and a two-handed downbeat.
            const float a=beat(.08f,.35f,.53f)-beat(.35f,.56f,.78f);
            const float b=beat(.56f,.81f,1.01f)-beat(.85f,1.06f,1.29f);
            const float both=hold(1.13f,1.46f,1.68f,1.88f)-beat(1.71f,1.91f,2.26f);
            const float accent=std::max(0.f,-a)+std::max(0.f,-b)+std::max(0.f,-both);
            const float finish=hold(1.99f,2.27f,2.62f,3.08f);
            p.tapLeft=std::clamp((side<0?a:b)+both,-1.f,1.f);
            p.tapRight=std::clamp((side<0?b:a)+both,-1.f,1.f);
            p.roll=.105f*side*(a-b); p.lag=.47f*accent-.29f*both;
            p.stretch=-.132f*accent+.064f*std::max(0.f,both)+.079f*finish;
            p.gazeX=side*(a-b)*.80f; p.gazeY=.82f*finish;
            p.pitch=-.128f*accent+.14f*finish;
            p.eyeOpen=1-.49f*accent-.81f*finish; p.curl=-.95f*finish;
            p.mouth=.73f*std::max(0.f,-both);
            break;
        }
        }
        return p;
    }
};

} // namespace prune
