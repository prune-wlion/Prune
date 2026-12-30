#pragma once
#include "motion.h"
#include <cmath>
#include <algorithm>

namespace prune {
// Once recognised a gesture has a short, finite response. Keep following
// the fingertip with the eyes, even as the body settles back on the floor.
struct PointerMoves {
    static constexpr float length=2.30f;
    static float ease(float t){
        t=std::clamp(t,0.f,1.f);
        return t*t*(3-2*t);
    }
    static Pose sample(int id,bool little,float t,int sign,int toward,float x,float y) {
        Pose p;
        auto hold=[&](float a,float b,float c,float d) {
            return ease((t-a)/(b-a))*ease((d-t)/(d-c));
        };
        auto beat=[&](float a,float b,float c){return hold(a,b,b,c);};
        const float s=float(sign),d=float(toward);
        const float look=hold(.05f,.23f,1.64f,2.14f);
        const float laugh=hold(.98f,1.33f,1.77f,2.10f);
        const float reach=hold(.2f,.71f,.99f,1.55f);
        const float ring=std::sin(16*t)*std::exp(-2.2f*t)*hold(0,.09f,1.43f,2.08f);
        p.gazeX=x*look;p.gazeY=y*look;
        p.pitch=.1f*p.gazeY;p.yaw=.29f*p.gazeX;
        auto eyes=[&](float a,float curve) {
            p.eyeOpen+=(.19f-p.eyeOpen)*a;
            p.curl=a*curve;p.eyeWide=1+.14f*a;
        };
        auto foot=[&](float side,float a) {
            (side<0?p.tapLeft:p.tapRight)=a;
        };
        switch(id) {
        case 0:{ // head balanced under the tip, two little nudges
            float b=beat(.18f,.69f,.93f)+.72f*beat(.93f,1.19f,1.64f);
            p.stretch=.114f*b-.061f*beat(0,.19f,.34f);
            p.gazeY=.96f*look;p.pitch=.19f*look;p.roll=-.15f*x*b;
            p.orbAngle=.96f*b;p.orbPulse=.13f*b;
            eyes(laugh,-1);break;}
        case 1:{ // deliberately turn away, then steal a peek
            float avoid=hold(.12f,.59f,1.14f,1.48f);
            float peek=hold(1.10f,1.46f,1.72f,2.1f);
            p.yaw=s*(-1.31f*avoid+.43f*peek);p.roll=.23f*s*avoid;
            p.pitch=-.10f*avoid;p.gazeX=s*(peek-.71f*avoid);
            p.stretch=.06f*avoid-.04f*peek;p.eyeOpen=1-.5f*avoid+.32f*peek;
            break;}
        case 2:{ // inspect the underside and try to shake the tickle off
            const float a=hold(.13f,.57f,.94f,1.24f),b=hold(.88f,1.16f,1.65f,2.14f);
            p.roll=s*(.56f*a+.17f*b*std::sin(16*t));p.pitch=-.30f*a;
            p.stretch=.06f*a-.082f*b;p.eyeWide=1+.19f*a;p.gazeY=-look;
            p.gazeX=s*.61f*a;p.orbRadius=.11f*a;eyes(b,-1);break;}
        case 3:{ // wind rushing past, overcorrect, check where it went
            float gust=beat(.03f,.32f,.95f)-.45f*beat(.58f,.94f,1.37f);
            p.roll=-s*.65f*gust;p.bend=s*.062f*gust;
            p.stretch=-.126f*gust;p.orbAngle=-1.37f*s*gust;
            p.yaw=s*.76f*reach;p.eyeOpen=1-.79f*std::max(0.f,gust)+.35f*reach;
            p.gazeX=s*look;p.orbPulse=.18f*reach;break;}
        case 4:{ // pats wind the satellite up before one fast lap
            const float squish=hold(.04f,.37f,.95f,1.25f);
            p.stretch=-squish*(.133f+.026f*std::sin(18*t))+.079f*beat(1.09f,1.34f,1.89f);
            p.roll=.19f*squish*std::sin(12*t);
            p.orbPulse=.19f*squish;p.orbAngle=6.2831853f*ease((t-.54f)/1.28f);
            eyes(hold(.15f,.37f,1.55f,1.99f),-1);break;}
        case 5:{ // reach up, short lobes trailing behind the cap
            float pull=hold(.23f,.73f,1.05f,1.61f);
            p.gazeY=look;p.pitch=.185f*pull;p.eyeOpen=1+.29f*pull;
            p.stretch=.119f*pull-.105f*beat(0,.22f,.47f)-.07f*beat(1.28f,1.58f,1.88f);
            p.bend=.063f*x*pull;p.lag=.72f*beat(.12f,.37f,.63f)-.51f*beat(1.23f,1.51f,1.95f);
            p.tapLeft=p.tapRight=.63f*pull;p.mouth=.56f*pull;eyes(laugh*.87f,-1);break;}
        case 6:{ // cup the near skirt then answer with two pats
            float listen=hold(.06f,.46f,.99f,1.35f);
            foot(s,.90f*listen-.92f*beat(1.18f,1.32f,1.44f)+.65f*beat(1.4f,1.51f,1.63f)
                    -.94f*beat(1.61f,1.73f,1.92f));
            p.yaw=.34f*s*listen;p.roll=-.13f*s*listen;p.bend=.063f*s*listen;
            p.eyeOpen=1-.39f*listen;p.pitch=.04f*listen;
            p.stretch=.046f*listen-.079f*(beat(1.18f,1.32f,1.52f)+beat(1.6f,1.73f,1.97f));break;}
        case 7:{ // first that foot, then the other, giggles run up the dome
            auto tickle=[&](float u){return hold(u,u+.14f,u+.27f,u+.41f);};
            float a=tickle(.04f)+tickle(.68f)+tickle(1.32f),b=tickle(.36f)+tickle(1);
            foot(s,a);foot(-s,b);
            p.bend=s*.064f*(b-a);p.roll=-s*.119f*(b-a);p.stretch=-.086f*(a+b);
            p.lag=.43f*(a-b);eyes(hold(.37f,.67f,1.68f,2),-1);break;}
        case 8:{ // dive, keep one lobe out, look back
            // Tuck uniformly scales the full mesh. Put the crouch into the
            // volume-preserving squash so the feet spread under the load.
            float crouch=hold(.04f,.35f,.92f,1.57f);
            p.tuck=.065f*crouch;p.stretch=-.16f*crouch+.061f*beat(1.28f,1.61f,1.92f);
            p.lag=std::clamp(-ring+.49f*crouch,-1.f,1.f);
            p.bend=-s*.063f*crouch;p.yaw=.57f*s*hold(.69f,1.25f,1.71f,2.06f);
            foot(-s,.85f*crouch);eyes(hold(.01f,.19f,.71f,1.03f),1);
            p.eyeOpen+=.31f*beat(.96f,1.29f,1.7f);break;}
        case 9:{ // knead alternately, release from the outside in
            float flatten=hold(0,.34f,1.36f,1.64f);
            float wave=std::sin(12*t);
            p.tuck=.04f*flatten;p.stretch=-.156f*flatten+.10f*beat(1.49f,1.71f,2.03f);
            p.lag=.7f*flatten*wave;p.bend=.06f*wave*flatten;
            p.tapLeft=flatten*wave;p.tapRight=-p.tapLeft;eyes(flatten,1);break;}
        case 10:{ // take turns trying to be closest to the pointer
            const float a=little?beat(.65f,1.23f,1.68f):beat(.08f,.57f,1.12f)+.62f*beat(1.19f,1.56f,1.94f);
            p.yaw=.47f*d*look;p.gazeX=.84f*d*look;p.stretch=.101f*a-.066f*(look-a);
            p.roll=-d*(little?.13f:.32f)*a;p.bend=d*.063f*a;
            if(little)foot(d,a);
            p.eyeOpen=1+.27f*a-.42f*(look-a);eyes(beat(1.6f,1.81f,2.08f),-1);break;}
        case 11:{
            float up=hold(little?.40f:.03f,little?.82f:.45f,little?1.5f:1.13f,little?1.92f:1.6f);
            p.gazeY=up;p.pitch=.18f*up;p.stretch=.105f*up;
            p.yaw=.47f*d*(look-up);p.roll=.13f*d*up;p.eyeOpen=1+.22f*up;
            if(little){p.tapLeft=p.tapRight=.79f*up;p.mouth=.76f*up;}
            else p.orbAngle=.96f*up;
            eyes(beat(1.54f,1.83f,2.09f),-1);break;}
        case 12:{
            float pinch=hold(.22f,.51f,.88f,1.24f)-.65f*beat(.98f,1.34f,1.89f);
            p.roll=-d*(little?.13f:.38f)*pinch;p.bend=d*.067f*pinch;
            p.pitch=-.15f*pinch;p.gazeY=-.72f*pinch;
            p.yaw=d*.49f*look;p.stretch=-.14f*pinch;
            if(little)foot(d,pinch);else p.orbRadius=-.13f*pinch;
            eyes(hold(.24f,.41f,.87f,1.27f),1);p.eyeOpen+=.34f*beat(1.21f,1.43f,1.83f);break;}
        case 13:{
            float a=beat(.07f,.30f,.62f)-beat(.5f,.79f,1.06f)+beat(.93f,1.19f,1.47f);
            p.yaw=s*(little?.62f:.79f)*a;p.roll=-s*.137f*a;p.gazeX=s*a;
            p.eyeOpen=1-.45f*std::abs(a);p.stretch=-.11f*beat(1.48f,1.73f,1.98f);
            eyes(hold(1.46f,1.67f,1.78f,2.13f),-1);break;}
        case 14:{
            float delay=(s*d>0?0:.32f);
            const float follow=hold(.04f+delay,.51f+delay,.94f+delay,1.61f+delay);
            float sweep=2*ease((t-delay)/.91f)-1;
            p.yaw=s*sweep*follow*(little?.62f:.89f);p.pitch=.18f*follow;
            p.gazeX=s*sweep*follow;p.gazeY=follow;
            p.stretch=.087f*follow-.108f*beat(1.11f+delay,1.3f+delay,1.53f+delay);
            p.bend=s*.06f*follow;p.orbAngle=1.3f*s*follow;
            if(little)foot(s,follow);
            eyes(beat(1.4f+delay,1.61f+delay,1.92f+delay),-1);break;}
        }
        return p;
    }
};
}
