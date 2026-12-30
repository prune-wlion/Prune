#include "moods.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace prune;

static float difference(Pose a,Pose b) {
    float d=0;
    for(auto f:{&Pose::stretch,&Pose::pitch,&Pose::yaw,&Pose::roll,&Pose::bend,
                &Pose::gazeX,&Pose::gazeY,&Pose::eyeOpen,&Pose::eyeWide,&Pose::curl,
                &Pose::tuck,&Pose::lag,&Pose::orbPulse,&Pose::orbRadius,&Pose::tapLeft,&Pose::tapRight}) {
        assert(std::isfinite(a.*f)&&std::isfinite(b.*f));
        d=std::max(d,std::abs(a.*f-b.*f));
    }
    return d;
}

int main() {
    int frames=0;
    for(bool little:{false,true}) {
        for(int id=0;id<10;++id) {
            const float duration=Moods::duration(little,id);
            assert(duration>=2&&duration<=5);
            auto at=[&](float fraction){return Moods::sample(little,id,duration*fraction,1);};
            assert(!difference(at(0),Pose{})&&!difference(at(1),Pose{}));
            Pose previous{},portrait=at(.34f);
            for(int other=0;other<id;++other) {
                const float t=.34f*Moods::duration(little,other);
                assert(difference(portrait,Moods::sample(little,other,t,1))>.058f);
            }
            float eyeMin=2,eyeMax=0,gazeTravel=0,motion=0;
            for(int i=0;i<=std::ceil(duration*240);++i) {
                float t=i/240.f;
                Pose p=Moods::sample(little,id,t,1);
                Pose mirror=Moods::sample(little,id,t,-1);
                mirror.roll=-mirror.roll;
                mirror.yaw=-mirror.yaw;
                mirror.bend=-mirror.bend;
                mirror.gazeX=-mirror.gazeX;
                std::swap(mirror.tapLeft,mirror.tapRight);
                assert(difference(p,mirror)<1.e-5f);
                assert(difference(p,previous)<.12f);
                assert(p.lift==0&&p.sway==0&&p.mouth==0&&p.irritation==0);
                assert(p.eyeOpen>=.15f&&p.eyeOpen<=1.41f);
                assert(p.eyeWide>=.76f&&p.eyeWide<=1.30f&&std::abs(p.curl)<=1);
                assert(std::abs(p.gazeX)<=1&&std::abs(p.gazeY)<=1);
                assert(std::abs(p.bend)<=.068f&&p.stretch>=-.17f&&p.stretch<=.12f);
                assert(std::abs(p.roll)<=(little?.14f:.2f)&&std::abs(p.yaw)<.70f);
                assert(p.pitch>=-.17f&&p.pitch<=.19f);
                assert(std::abs(p.lag)<=1&&p.tuck>=0&&p.tuck<=1);
                assert(std::abs(p.orbRadius)<=.15f&&std::abs(p.orbPulse)<=.15f);
                if(id==BeanMotion::Focused)assert(!p.roll&&!p.yaw&&p.curl>=0);
                previous=p;
                eyeMin=std::min(eyeMin,p.eyeOpen);
                eyeMax=std::max(eyeMax,p.eyeOpen);
                gazeTravel=std::max(gazeTravel,std::hypot(p.gazeX,p.gazeY));
                motion=std::max(motion,std::abs(p.stretch)+std::abs(p.pitch)+std::abs(p.yaw));
                ++frames;
            }
            assert(eyeMax-eyeMin>.24f&&gazeTravel>.16f&&motion>.025f);
            if(id==BeanMotion::Joy)assert(portrait.curl<-.95f&&portrait.eyeOpen<.27f);
            if(id==BeanMotion::Focused)assert(portrait.eyeOpen>.49f&&portrait.eyeOpen<.65f);
            if(id==BeanMotion::Surprise)assert(portrait.eyeOpen>1.29f);
            if(id==BeanMotion::Sleeping)assert(portrait.curl>.97f&&portrait.stretch<-.09f);
            if(id==BeanMotion::Relaxed)assert(portrait.curl>.6f&&portrait.stretch>0);
        }
    }
    for(int id:{-1,10}) {
        assert(!Moods::duration(true,id));
        assert(!difference(Moods::sample(false,id,.5f,1),Pose{}));
    }
    assert(!difference(Moods::sample(true,3,std::numeric_limits<float>::quiet_NaN(),-1),Pose{}));
    std::printf("PASS: 20 autonomous expressions, %d mirrored poses at 240 Hz, distinct faces, "
                "continuity, symmetric focus, grounded short naps and neutral endpoints.\n",2*frames);
}
