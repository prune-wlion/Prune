#pragma once
#include "motion.h"
#include <algorithm>
#include <cmath>

namespace prune {
// The performance clock is shared. Choreography is written facing right,
// then reflected for the partner on the opposite side of the stage.
inline void secretPair(int id,float time,bool little,int toward,Pose& p) {
    if(!(time>0 && time<5.5f) || id<0 || id>4) return;
    auto ease=[time](float from,float to) {
        float u=std::clamp((time-from)/(to-from),0.f,1.f);
        return u*u*(3-2*u);
    };
    auto hold=[&](float a,float b,float c,float d) {
        return ease(a,b)*(1-ease(c,d));
    };
    Pose q;
    switch(id) {
    case 0: { // 装睡偷瞄 — alternate two secret glances, then get caught.
        const float delay=little?.19f:0;
        float asleep=hold(.16f+delay,.76f+delay,3.04f,3.5f);
        float peek=little?hold(1.96f,2.19f,2.63f,2.85f):hold(1.02f,1.3f,1.69f,1.86f);
        float meet=hold(2.94f,3.29f,3.53f,3.78f);
        float caught=hold(3.49f,3.71f,3.98f,4.36f);
        float innocent=hold(4.07f,4.55f,4.93f,5.38f);
        float look=peek+meet;
        q.yaw=.14f+.45f*look-.53f*innocent;
        q.gazeX=.23f+.74f*look-.94f*innocent;
        q.gazeY=(little?.29f:-.25f)*look+.48f*innocent;
        q.pitch=-.10f*asleep+.073f*peek+.13f*innocent;
        q.roll=(little?.11f:.22f)*(asleep-look)-.086f*innocent;
        q.bend=-.036f*asleep+.062f*look-.053f*caught;
        q.sway=little?0:.068f*look-.074f*caught;
        q.stretch=-.119f*asleep+.052f*peek+.082f*caught-.044f*innocent;
        q.eyeOpen=1-.80f*asleep+.42f*peek+.32f*caught-.29f*innocent;
        q.eyeWide=1+.12f*asleep+.22f*caught;
        q.curl=asleep*(1-look);
        q.lag=.19f*asleep-.24f*caught;
        break;
    }
    case 1: { // 谁先眨眼 — zy falters twice. Prune holds out for both blinks.
        float close=hold(.33f,1.02f,3.22f,3.82f);
        float closer=hold(1.38f,2.21f,3.06f,3.48f);
        float strain=hold(1.85f,2.24f,2.71f,2.96f)*std::sin(time*28);
        float blink=little?hold(2.68f,2.83f,2.91f,3.03f)+hold(3.06f,3.18f,3.26f,3.43f):0;
        float slump=little?hold(3.31f,3.79f,4.23f,4.73f):0;
        float relief=little?hold(4.25f,4.62f,5,5.42f):hold(3.44f,3.8f,4.81f,5.32f);
        float chuckle=relief*std::sin((time-3.8f)*15);
        q.yaw=.34f+.22f*close+.084f*closer-.19f*relief;
        q.gazeX=.48f+.23f*close+.18f*closer;
        q.gazeY=(little?.33f:-.31f)*close-.40f*slump;
        q.pitch=(little?.076f:-.094f)*close-.134f*slump+.083f*relief;
        q.roll=-.082f*close+.12f*slump+.046f*chuckle;
        q.bend=.034f*close+.03f*closer-.043f*slump;
        q.sway=little?0:.062f*close+.045f*closer-.041f*relief;
        q.stretch=.044f*close+.038f*closer-.067f*blink-.14f*slump+.048f*chuckle;
        q.eyeOpen=1+.15f*close+.18f*closer+(little?.10f:.04f)*strain-.42f*slump;
        q.eyeOpen+=(.18f-q.eyeOpen)*blink;
        q.eyeOpen+=(.205f-q.eyeOpen)*relief;
        q.eyeWide=1+.14f*close+.11f*closer+.18f*relief;
        q.curl=.27f*slump-relief;
        break;
    }
    case 2: { // 指挥与舞步 — four broad beats, two short ones and a held finale.
        // zy conducts from the crown. Prune steps just behind each downbeat.
        constexpr float beats[]={.80f,1.52f,2.24f,2.96f,3.58f,3.98f,4.47f};
        float weight=0,press=0,step=0;
        for(int i=0;i<7;++i) {
            float at=beats[i]+(little?0:.105f);
            float span=i<4?.29f:i<6?.18f:.31f;
            float beat=hold(at-span,at,at+.025f,at+span);
            press+=beat;
            weight+=beat*(i%2?1:-1);
            step+=hold(at+.025f,at+span,at+span,at+2*span);
        }
        float upbeat=hold(.08f,.42f,.46f,.80f);
        float finish=hold(4.55f,4.87f,5.07f,5.45f);
        if(little) {
            q.yaw=.38f+.21f*weight;
            q.pitch=.08f-.158f*press+.084f*upbeat;
            q.roll=.137f*weight;
            q.bend=-.063f*weight;
            q.stretch=.078f*upbeat-.112f*press+.066f*step;
            q.lag=.32f*press-.24f*step;
            q.gazeX=.53f+.29f*weight;
            q.gazeY=.28f-.46f*press;
            q.eyeOpen=.87f-.27f*press;
        } else {
            q.sway=.103f*weight;
            q.roll=-.36f*weight+.18f*upbeat;
            q.yaw=.24f-.46f*weight;
            q.pitch=.11f*step-.069f*press;
            q.stretch=.067f*step-.097f*press;
            q.lift=.078f*step;
            q.gazeX=.47f-.39f*weight;
            q.eyeOpen=1-.73f*step;
            q.curl=-.81f*step;
        }
        q.eyeOpen+=(.20f-q.eyeOpen)*finish;
        q.curl+=(-1-q.curl)*finish;
        q.eyeWide=1+.15f*finish;
        break;
    }
    case 3: { // 鞠躬谢幕 — present one another, then bow to the viewer together.
        float first=hold(.42f,.91f,1.16f,1.63f);
        float second=hold(1.82f,2.31f,2.59f,3.05f);
        float present=little?second:first;
        float solo=little?first:second;
        float look=hold(2.9f,3.28f,3.49f,3.82f);
        float both=hold(3.58f,4.13f,4.51f,5.04f);
        float bow=.8f*solo+both;
        float smile=hold(4.56f,4.98f,5.19f,5.48f);
        q.yaw=.61f*present+.43f*look;
        q.gazeX=.76f*present+.78f*look;
        q.gazeY=-.73f*bow+.22f*smile;
        q.pitch=-(little?.167f:.61f)*bow+.072f*smile;
        q.roll=(little?.127f:.27f)*present;
        q.sway=little?0:-.102f*present;
        q.bend=-.062f*present;
        q.stretch=-(little?.163f:.132f)*bow+.045f*smile;
        q.eyeOpen=.20f+.80f*(1-solo-both)*(1-smile);
        q.eyeWide=1+.15f*bow;
        q.curl=.76f*bow-smile;
        q.lag=.32f*bow-.19f*smile;
        break;
    }
    case 4: { // 假装失重 — a slow drift, a sudden drop, then a ripple through zy.
        float load=hold(.06f,.47f,.58f,1.06f);
        float floatUp=hold(.64f,2.05f,3.73f,4.12f);
        float arc=hold(1.38f,2.68f,2.79f,3.96f);
        float drop=hold(3.64f,3.91f,3.98f,4.17f);
        float delay=little?.16f:0;
        float land=hold(4.01f+delay,4.20f+delay,4.24f+delay,4.55f+delay);
        float recover=hold(4.40f+delay,4.63f+delay,4.65f+delay,5.01f+delay);
        if(little) {
            q.yaw=.40f+.22f*floatUp-.19f*arc;
            q.pitch=.029f+.16f*floatUp-.155f*land;
            q.gazeX=.61f+.28f*floatUp-.32f*arc;
            q.gazeY=.12f+.84f*floatUp-.52f*land;
            q.bend=-.063f*floatUp+.046f*recover;
            q.roll=.137f*floatUp-.084f*recover;
            q.stretch=.106f*floatUp-.142f*land+.068f*recover;
            q.lag=-.20f*floatUp+.42f*land-.23f*recover;
            q.eyeOpen=1+.35f*floatUp-.78f*land;
        } else {
            q.lift=floatUp*(.194f-.029f*arc);
            q.sway=floatUp*(.07f-.18f*arc);
            q.roll=floatUp*(-.32f+1.12f*arc);
            q.yaw=.26f-.78f*arc+.21f*recover;
            q.pitch=.18f*floatUp-.33f*drop;
            q.gazeX=.54f-.93f*arc;
            q.gazeY=.68f*floatUp-.96f*drop;
            q.stretch=-.123f*load+.088f*drop-.167f*land+.061f*recover;
            q.eyeOpen=1-.65f*load-.78f*floatUp;
            q.eyeOpen+=(1.31f-q.eyeOpen)*drop;
            q.eyeOpen+=(.20f-q.eyeOpen)*land;
            q.curl=-floatUp*(1-drop)+.73f*land;
        }
        q.eyeWide=1+.17f*floatUp+.11f*land;
        break;
    }
    }
    const float side=toward<0?-1.f:1.f;
    for(auto axis:{&Pose::yaw,&Pose::roll,&Pose::sway,&Pose::bend,&Pose::gazeX})
        q.*axis*=side;
    // Suppress random idle blinks during the performance. Fade back into the
    // caller's current pose, including a blink or breath already in progress.
    const float amount=hold(0,.36f,5.01f,5.5f);
    for(auto field:{&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::stretch,&Pose::lift,
                    &Pose::sway,&Pose::bend,&Pose::eyeOpen,&Pose::eyeWide,
                    &Pose::gazeX,&Pose::gazeY,&Pose::curl,&Pose::lag})
        p.*field+=amount*(q.*field-p.*field);
}
} // namespace prune
