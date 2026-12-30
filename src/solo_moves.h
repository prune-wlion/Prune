#pragma once
#include "motion.h"
#include <algorithm>
#include <cmath>

namespace prune {

// Local choreography, in seconds. No movement of the desktop window, no
// particles or second model. The same timeline can face either direction.
struct SoloMoves {
    static constexpr int count=15;
    static constexpr float duration(bool little,int id) {
        constexpr float plum[]={3.18f,4.35f,3.42f,3.72f,3.20f,3.82f,3.55f,3.80f,
                                3.90f,3.24f,3.55f,4.20f,3.85f,4.34f,3.64f};
        constexpr float bean[]={4.08f,3.86f,3.55f,4.10f,3.90f,3.80f,4.36f,3.53f,
                                4.40f,3.32f,3.50f,3.82f,3.62f,3.65f,3.88f};
        return id>=0&&id<count ? (little?bean[id]:plum[id]) : 0;
    }
    static Pose sample(bool little,int id,float seconds,int sign) {
        if(!(seconds>0&&seconds<duration(little,id)))return {};
        Pose p=little?bean({seconds},id):plum({seconds},id);
        if(sign<0) {
            p.yaw=-p.yaw; p.roll=-p.roll; p.bend=-p.bend;
            p.gazeX=-p.gazeX; p.dentX=-p.dentX; p.rub=-p.rub;
            std::swap(p.tapLeft,p.tapRight);
        }
        return p;
    }

private:
    struct Cue {
        float t;
        float ease(float a,float b) const {
            const float x=std::clamp((t-a)/(b-a),0.f,1.f);
            return x*x*(3-2*x);
        }
        // Attack, settle, release and exit. A single beat has no hold.
        float operator()(float a,float b,float c,float d) const {
            return ease(a,b)*(1-ease(c,d));
        }
        float operator()(float a,float b,float c) const {return (*this)(a,b,b,c);}
    };

    static Pose plum(Cue q,int id) {
        Pose p;
        const float t=q.t;
        switch(id) {
        case 0: { // Two hiccups. The third one never comes.
            const float small=q(.32f,.43f,.62f),big=q(1.04f,1.17f,1.39f);
            const float hic=.65f*small+big;
            const float gulp=q(.10f,.32f,.42f)+q(.79f,1.04f,1.16f)+q(1.68f,1.98f,2.34f,2.74f);
            const float relax=q(2.42f,2.63f,2.79f,3.10f);
            p.pitch=.30f*hic-.15f*gulp; p.stretch=.12f*hic-.093f*gulp-.08f*relax;
            p.roll=.12f*small-.20f*big; p.eyeOpen=1+.32f*hic-.39f*gulp-.76f*relax;
            p.gazeY=.93f*hic-.56f*gulp; p.curl=.86f*relax;
            p.orbPulse=.12f*hic; p.orbRadius=.093f*(q(.44f,.58f,.96f)+q(1.18f,1.37f,1.74f));
            break;
        }
        case 1: { // Show the back, peek over one shoulder, play innocent.
            const float back=q(.25f,1.09f,1.54f,2.10f);
            const float peek=q(1.54f,2.10f,2.42f,2.90f);
            const float caught=q(2.42f,2.90f,3.07f,3.51f), sweet=q(3.14f,3.39f,3.86f,4.28f);
            p.yaw=2.98f*back+1.11f*peek-.12f*caught;
            p.gazeX=-.97f*peek; p.roll=.16f*peek-.071f*caught;
            p.stretch=-.066f*q(.12f,.37f,.74f)+.09f*caught-.047f*sweet;
            p.eyeOpen=1-.37f*peek+.32f*caught-.82f*sweet;
            p.curl=-sweet; p.eyeWide+=.15f*sweet;
            break;
        }
        case 2: { // Almost tip over. Each recovery carries less momentum.
            const float lean=q(.14f,1.06f,1.24f,1.72f);
            const float right=q(1.24f,1.80f,2.30f),left=q(1.83f,2.30f,2.74f);
            const float tip=lean-.53f*right+.25f*left-.085f*q(2.31f,2.75f,3.23f);
            p.roll=-.93f*tip; p.bend=.033f*tip; p.gazeX=-.83f*tip;
            p.stretch=-.075f*std::abs(tip);
            p.eyeOpen=1+.32f*q(.76f,1.11f,1.39f,1.56f)-.76f*q(1.41f,1.76f,2.09f);
            p.orbAngle=.50f*q(.45f,1.31f,1.90f)-.27f*q(1.50f,2.05f,2.94f);
            break;
        }
        case 3: { // Three clicks of an imaginary spring scale, then release.
            const float load=.27f*q(.10f,.38f,2.03f,2.25f)+.32f*q(.75f,.98f,2.03f,2.25f)
                            +.41f*q(1.39f,1.63f,2.03f,2.25f);
            const float boing=q(2.03f,2.29f,2.58f)-.52f*q(2.30f,2.59f,2.84f)+.23f*q(2.61f,2.88f,3.21f);
            p.stretch=-.16f*load+.12f*boing; p.pitch=-.22f*load+.18f*boing;
            p.gazeY=-.82f*load+.69f*boing; p.eyeOpen=1-.77f*load+.23f*boing;
            p.orbRadius=.115f*load; p.orbPulse=-.11f*load+.09f*boing;
            break;
        }
        case 4: { // A tiny unseen thing zips overhead, doubles back and dives.
            const float track=q(.14f,.44f,.68f,1.11f)-q(.68f,1.11f,1.40f,1.92f);
            const float up=q(.43f,.88f,1.66f,1.98f),duck=q(1.74f,1.96f,2.26f,2.75f);
            const float check=q(2.31f,2.62f,2.82f,3.16f);
            p.yaw=.72f*track+.54f*check; p.gazeX=.88f*track+.59f*check;
            p.pitch=.38f*up-.26f*duck; p.gazeY=.92f*up-.67f*duck;
            p.eyeOpen=1+.24f*up-.82f*duck-.30f*check; p.stretch=.06f*up-.145f*duck;
            p.roll=.22f*check;
            break;
        }
        case 5: { // Rehearsing a straight face between failed smiles.
            const float grin=q(.14f,.51f,.88f,1.18f)+q(2.34f,2.61f,3.20f,3.72f);
            const float stern=q(.88f,1.21f,2.22f,2.58f);
            const float crack=q(1.48f,1.63f,1.88f);
            const float laugh=q(2.39f,2.75f,3.03f,3.48f)*std::sin(21*t);
            p.curl=-grin-.76f*crack; p.eyeOpen=1-.815f*grin-.69f*stern-.12f*crack;
            p.eyeWide+=.23f*grin+.12f*stern; p.pitch=.16f*grin-.12f*stern;
            p.yaw=.43f*stern; p.gazeX=-.82f*stern;
            p.roll=.17f*grin+.12f*crack; p.stretch=.044f*grin-.066f*stern+.047f*laugh;
            break;
        }
        case 6: { // A dent travels round the cheek before springing out.
            const float press=q(.22f,.56f,1.72f,1.91f),follow=q(.36f,1.62f,1.94f,2.31f);
            const float pop=q(1.76f,1.98f,2.32f),check=q(2.20f,2.61f,2.95f,3.48f);
            p.dent=.94f*press; p.dentX=.49f*press*(1-2*follow); p.dentY=-.24f*press;
            p.gazeX=.86f*press*(1-2*follow)+.84f*check; p.gazeY=-.89f*press;
            p.pitch=-.17f*press+.19f*pop; p.yaw=.27f*p.gazeX-.69f*check;
            p.stretch=.09f*pop-.052f*press; p.eyeOpen=1-.53f*press+.33f*pop-.51f*check;
            p.orbPulse=.12f*pop;
            break;
        }
        case 7: { // Wind the top one way. It overshoots twice on release.
            const float wind=q(.17f,.95f,1.18f,1.82f);
            const float spin=q(1.18f,1.87f,2.56f),settle=q(1.91f,2.64f,3.48f);
            const float dizzy=q(2.15f,2.62f,3.24f,3.75f);
            p.yaw=-1.33f*wind+2.31f*spin-.65f*settle;
            p.roll=.12f*wind-.19f*spin+.17f*dizzy*std::sin(10*t);
            p.stretch=-.11f*wind+.095f*spin-.06f*settle;
            p.eyeOpen=1-.52f*wind-.68f*dizzy; p.gazeX=.84f*dizzy*std::sin(10*t);
            p.orbAngle=-.72f*wind+1.42f*spin-.19f*settle; p.orbRadius=.09f*spin;
            break;
        }
        case 8: { // Power saving mode. A sluggish boot followed by a double blink.
            const float nod=q(.14f,.61f,.88f),off=q(.89f,1.33f,2.16f,2.45f);
            const float boot=q(2.16f,2.48f,2.75f,3.13f);
            const float blink=q(2.92f,3.04f,3.22f)+q(3.27f,3.37f,3.60f);
            p.stretch=-.06f*nod-.14f*off+.108f*boot;
            p.pitch=-.16f*nod-.31f*off+.16f*boot; p.roll=.20f*off;
            p.eyeOpen=1-.50f*nod-.845f*off+.32f*boot-.84f*blink;
            p.eyeWide+=.20f*off; p.orbPulse=-.14f*off+.11f*boot;
            p.orbAngle=-.65f*q(1.31f,2.22f,3.15f);
            break;
        }
        case 9: { // Grand curtain call, with a tiny second bow.
            const float proud=q(.09f,.41f,.64f,.96f);
            const float bow=q(.64f,1.23f,1.69f,2.15f)+.46f*q(2.23f,2.49f,2.95f);
            const float smile=q(.24f,.58f,2.58f,3.15f);
            p.pitch=.26f*proud-.68f*bow; p.stretch=.094f*proud-.13f*bow;
            p.eyeOpen=1-.82f*smile; p.eyeWide+=.23f*smile; p.curl=-.97f*smile;
            p.orbRadius=.07f*proud; p.orbAngle=.54f*bow;
            break;
        }
        case 10: { // Inspect the imaginary front glass. Nose meets glass.
            const float close=q(.09f,.73f,1.61f,1.91f),squint=q(.45f,.79f,1.10f,1.52f);
            const float bump=q(1.38f,1.61f,1.82f),back=q(1.61f,1.92f,2.31f);
            const float cross=q(2.12f,2.40f,2.95f,3.50f);
            p.dent=.96f*bump; p.dentY=.085f*bump;
            p.eyeWide+=.18f*close; p.eyeOpen=1-.56f*squint-.83f*bump+.35f*back-.67f*cross;
            p.gazeX=.63f*squint-.83f*cross; p.stretch=.076f*close-.12f*bump-.08f*back;
            p.pitch=-.16f*close+.24f*back; p.yaw=.58f*cross; p.roll=.26f*squint;
            break;
        }
        case 11: { // Three irregular downbeats cue the little green satellite.
            const float beat=q(.27f,.54f,.99f)+q(1.10f,1.33f,1.74f)+q(2.08f,2.41f,2.94f);
            const float turn=q(.15f,.47f,.67f,1.10f)-q(.89f,1.26f,1.53f,2.14f);
            const float finish=q(2.52f,2.98f,3.56f,4.08f);
            p.roll=.33f*turn; p.pitch=-.21f*beat+.29f*finish; p.stretch=-.10f*beat+.09f*finish;
            p.gazeY=.87f*finish; p.gazeX=-.8f*turn;
            p.eyeOpen=1-.50f*beat-.84f*finish; p.curl=-finish;
            p.orbAngle=.86f*q(.40f,.78f,1.25f)-.72f*q(1.26f,1.63f,2.22f)+1.76f*q(2.25f,3.03f,4.15f);
            p.orbPulse=.125f*beat; p.orbRadius=.13f*finish;
            break;
        }
        case 12: { // Refuse twice, sneak a glance, then cave.
            const float no=q(.09f,.41f,.87f)-q(.42f,.88f,1.43f)+q(.89f,1.46f,2.32f,2.88f);
            const float huff=q(.13f,.42f,2.20f,2.73f),peek=q(1.75f,2.12f,2.56f);
            const float grin=q(2.47f,2.90f,3.29f,3.80f);
            p.yaw=.81f*no; p.gazeX=-.95f*peek; p.pitch=.19f*huff;
            p.stretch=.044f*huff-.08f*grin; p.roll=-.21f*grin;
            p.eyeOpen=1-.66f*huff+.45f*peek-.806f*grin; p.curl=-grin;
            break;
        }
        case 13: { // Trace a big circle with the eyes, then lose the trail.
            const float r=q(.09f,.47f,2.64f,3.01f),angle=6.2831853f*q.ease(.47f,2.68f);
            const float x=r*std::cos(angle),y=r*std::sin(angle);
            const float lost=q(2.95f,3.24f,3.75f,4.28f);
            p.yaw=.84f*x-.29f*lost; p.pitch=.39f*y; p.roll=-.19f*x+.33f*lost;
            p.gazeX=.91f*x; p.gazeY=.93f*y; p.eyeOpen=1+.19f*r-.62f*lost;
            p.stretch=.068f*y; p.orbRadius=.077f*r;
            break;
        }
        case 14: { // A slow body wave passes from the flank to the crown.
            const float wave=q(.08f,.56f,2.52f,3.05f);
            const float phase=(t-.55f)*5.41f;
            const float settle=q(2.78f,3.01f,3.18f,3.57f);
            p.bend=.065f*wave*std::sin(phase); p.roll=-.33f*wave*std::sin(phase-.69f);
            p.yaw=.47f*wave*std::sin(phase-1.32f);
            p.stretch=-.084f*wave*std::cos(phase*2)-.092f*settle;
            p.curl=.93f*wave; p.eyeOpen=1-.82f*wave+.24f*settle;
            p.orbAngle=.57f*wave*std::sin(phase-1.5f);
            break;
        }
        }
        return p;
    }

    static Pose bean(Cue q,int id) {
        Pose p;
        const float t=q.t;
        switch(id) {
        case 0: { // Count the feet. Lose count, start again, then give up.
            const float l=q(.43f,.71f,.98f,1.18f)+q(2.08f,2.23f,2.42f);
            const float r=q(1.15f,1.46f,1.78f,2.03f)+q(2.36f,2.49f,2.70f);
            const float count=q(.09f,.40f,2.56f,2.94f),lost=q(2.66f,2.96f,3.49f,4.03f);
            p.tapLeft=.84f*l+.48f*lost; p.tapRight=.84f*r+.48f*lost;
            p.gazeX=.95f*(r-l); p.gazeY=-.96f*count; p.pitch=-.17f*count;
            p.yaw=.19f*(r-l); p.roll=.14f*lost;
            p.eyeOpen=1-.33f*count+.29f*lost; p.mouth=.67f*lost;
            p.stretch=-.065f*count+.08f*lost;
            break;
        }
        case 1: { // Hail a ride. One flap waves faster as it gets away.
            const float see=q(.08f,.35f,2.48f,3.24f),miss=q(2.75f,3.06f,3.39f,3.80f);
            const float wave=q(.31f,.64f,.95f)+q(.88f,1.14f,1.41f)+q(1.36f,1.57f,1.76f)
                           +q(1.71f,1.89f,2.07f)+q(2.02f,2.26f,2.47f,2.71f);
            p.tapRight=.97f*wave; p.tapLeft=-.53f*see; p.gazeX=.91f*see;
            p.yaw=.26f*see; p.pitch=.10f*see-.16f*miss; p.roll=-.098f*see;
            p.bend=.053f*see; p.stretch=.069f*see+.042f*wave-.106f*miss;
            p.mouth=.63f*wave; p.eyeOpen=1+.12f*see-.69f*miss;
            break;
        }
        case 2: { // Nestle into a folded lobe; one small rub, then another.
            const float fold=q(.27f,.89f,2.66f,3.28f),lean=q(.17f,1.01f,2.51f,3.43f);
            const float scrub=q(1.07f,1.29f,1.64f)+q(1.64f,1.97f,2.39f);
            p.rub=.89f*fold+.10f*scrub; p.dab=.16f*fold;
            p.bend=.055f*lean; p.roll=-.118f*lean; p.pitch=-.11f*lean;
            p.yaw=.17f*lean-.28f*scrub; p.stretch=-.12f*lean+.038f*scrub;
            p.curl=.90f*lean; p.eyeOpen=1-.82f*lean;
            break;
        }
        case 3: { // Stifle a small yawn, finally give in.
            const float yawn=.39f*q(.16f,.52f,.80f,1.23f)+q(1.28f,1.96f,2.45f,3.08f);
            const float shut=q(.33f,.64f,.81f,1.20f)+q(1.34f,1.97f,2.89f,3.71f);
            const float sigh=q(2.60f,3.12f,3.38f,4.03f);
            p.mouth=.98f*yawn; p.stretch=.117f*yawn-.13f*sigh;
            p.tapLeft=.66f*yawn; p.tapRight=.64f*yawn; p.pitch=.18f*yawn-.13f*sigh;
            p.lag=-.53f*yawn+.45f*sigh; p.eyeOpen=1-.811f*shut; p.curl=.90f*shut;
            break;
        }
        case 4: { // Curl up into a bean. Check if the coast is clear.
            const float shrink=q(.17f,.79f,2.51f,2.89f);
            const float peek=q(1.12f,1.43f,1.80f,2.05f);
            const float out=q(2.58f,2.94f,3.24f),settle=q(3.04f,3.29f,3.78f);
            p.tuck=.135f*shrink; p.stretch=-.131f*shrink+.10f*out-.045f*settle;
            p.lag=-.72f*shrink+.60f*out; p.pitch=-.11f*shrink+.12f*peek;
            p.eyeOpen=1-.84f*shrink+.50f*peek+.31f*out; p.gazeX=.89f*peek;
            p.yaw=.38f*peek; p.tapRight=p.tapLeft=.84f*out-.61f*settle;
            break;
        }
        case 5: { // Jellyfish swimming lessons. The hem follows the crown.
            const float pump=q(.11f,.46f,.94f)+q(1.24f,1.58f,2.11f)+q(2.40f,2.73f,3.22f);
            const float canopy=q(.36f,.77f,1.25f)+q(1.49f,1.92f,2.42f)+q(2.66f,3.13f,3.68f);
            p.stretch=.117f*pump-.117f*canopy;
            p.tapLeft=p.tapRight=.88f*canopy-.38f*pump;
            p.lag=.81f*canopy-.60f*pump; p.pitch=.17f*pump-.072f*canopy;
            p.eyeOpen=1-.79f*canopy; p.curl=.97f*canopy;
            break;
        }
        case 6: { // Hum two short notes and one long, gently swaying note.
            const float song=q(.19f,.51f,3.73f,4.27f);
            const float note=.52f*q(.32f,.58f,.76f,1.06f)+.70f*q(1.15f,1.37f,1.69f,1.89f)
                           +q(1.99f,2.39f,3.29f,3.76f);
            const float sway=std::sin(t*3.96f)*song;
            p.bend=.061f*sway; p.roll=-.126f*sway; p.yaw=.30f*sway;
            p.stretch=.115f*note-.060f*song; p.pitch=.17f*note;
            p.eyeOpen=1-.81f*song; p.curl=-.96f*song;
            p.mouth=note*(.80f+.09f*std::sin(15*t));
            break;
        }
        case 7: { // A shiver runs from the left foot all the way across.
            const float l=q(.09f,.36f,.70f,.91f),r=q(1.32f,1.57f,1.88f,2.16f);
            const float storm=q(.42f,.82f,1.41f,1.84f),shake=storm*std::sin(23*t);
            const float calm=q(1.91f,2.38f,2.68f,3.43f);
            p.tapLeft=.98f*l-.57f*calm; p.tapRight=.98f*r-.57f*calm;
            p.bend=.045f*(l-r)+.021f*shake; p.yaw=.27f*(r-l)+.15f*shake;
            p.lag=.52f*shake; p.stretch=.078f*(l+r)-.042f*shake-.117f*calm;
            p.eyeOpen=1+.22f*(l+r)-.79f*storm-.51f*calm;
            p.roll=-.105f*shake; p.mouth=.55f*storm;
            break;
        }
        case 8: { // Two good press-ups. The third one ends on the floor.
            const float brace=q(.08f,.35f,3.00f,3.26f);
            const float down=q(.37f,.67f,.81f,1.18f)+q(1.34f,1.66f,1.84f,2.23f)
                            +q(2.41f,2.75f,3.03f,3.28f);
            const float shake=q(2.54f,2.73f,3.03f,3.20f)*std::sin(t*26);
            const float flat=q(3.03f,3.28f,3.85f,4.30f);
            p.tapLeft=p.tapRight=-.77f*brace+.13f*shake; p.gazeY=-.70f*brace;
            p.stretch=.088f*brace-.18f*down+.018f*shake-.16f*flat;
            p.pitch=-.15f*down; p.lag=.52f*down+.72f*flat;
            p.eyeOpen=1-.26f*brace-.36f*down-.82f*flat;
            p.curl=.96f*flat; p.mouth=.26f*down+.55f*flat;
            break;
        }
        case 9: { // Whistle glissando, squeak, embarrassed side glance.
            const float whistle=q(.21f,1.52f,1.74f,1.91f);
            const float squeak=q(1.69f,1.86f,2.13f),hide=q(2.04f,2.45f,2.86f,3.26f);
            p.mouth=.47f*q(.13f,.36f,1.74f,1.96f)+.49f*squeak;
            p.pitch=.18f*whistle-.14f*hide; p.stretch=.11f*whistle-.13f*squeak-.06f*hide;
            p.gazeY=.86f*whistle; p.gazeX=-.80f*hide; p.yaw=.56f*hide;
            p.tapLeft=p.tapRight=.91f*squeak;
            p.eyeOpen=1-.58f*whistle+.39f*squeak-.63f*hide;
            break;
        }
        case 10: { // Try using the lateral folds as rabbit ears.
            const float left=q(.26f,.66f,2.25f,2.75f),right=q(1.06f,1.42f,2.69f,3.11f);
            const float twitch=q(1.71f,1.84f,2.02f)+q(2.01f,2.15f,2.29f);
            const float listen=q(.09f,.46f,.74f,1.13f)-q(1.04f,1.30f,1.47f,1.85f);
            p.tapLeft=left-.54f*twitch; p.tapRight=right-.54f*twitch;
            p.roll=.137f*listen; p.gazeX=-.96f*listen; p.bend=-.053f*listen;
            p.stretch=.045f*(left+right)-.066f*twitch;
            p.eyeOpen=1+.28f*q(1.30f,1.64f,2.19f,2.96f)-.82f*q(2.76f,2.90f,3.17f);
            break;
        }
        case 11: { // Throw a tiny tantrum. Get startled by the loud last stomp.
            const float frown=q(.15f,.49f,2.13f,2.48f);
            const float foot=q(.45f,.73f,.86f)-q(.72f,.91f,1.27f)
                            +q(1.39f,1.72f,2.06f,2.23f)-q(2.08f,2.24f,2.54f);
            const float shock=q(2.21f,2.44f,2.79f,3.17f),sorry=q(2.86f,3.14f,3.41f,3.75f);
            p.tapRight=foot; p.tapLeft=-.51f*frown+.67f*shock;
            p.irritation=.83f*frown; p.eyeOpen=1-.56f*frown+.31f*shock-.61f*sorry;
            p.roll=.11f*foot; p.stretch=.09f*foot+.08f*shock-.08f*sorry;
            p.gazeY=-.73f*sorry; p.pitch=.16f*shock-.16f*sorry; p.mouth=.81f*shock;
            break;
        }
        case 12: { // Shadowbox using only the two folds of the original skin.
            const float l=q(.39f,.66f,.79f,1.22f),r=q(1.24f,1.48f,1.65f,2.00f);
            const float pose=q(2.05f,2.44f,2.97f,3.56f),focus=q(.08f,.31f,1.78f,2.40f);
            p.rub=.90f*(r-l); p.dab=.94f*(l+r);
            p.yaw=.47f*(l-r); p.bend=.064f*(r-l); p.roll=.11f*(l-r);
            p.stretch=-.09f*focus+.103f*(l+r)+.095f*pose;
            p.eyeOpen=1-.47f*focus-.81f*pose; p.curl=-.96f*pose;
            p.tapLeft=.87f*pose; p.tapRight=-.50f*pose; p.pitch=.13f*pose;
            break;
        }
        case 13: { // Test the water with a single pad, recoil, try again.
            const float test=q(.16f,.60f,.91f,1.28f)+q(2.08f,2.43f,2.77f,3.28f);
            const float touch=q(.73f,.96f,1.12f)+q(2.29f,2.62f,2.97f);
            const float cold=q(1.03f,1.29f,1.60f,2.13f),relief=q(2.74f,3.10f,3.59f);
            p.tapLeft=.74f*test-1.31f*touch+.88f*cold; p.tapRight=-.53f*cold;
            p.roll=.09f*test-.139f*cold; p.bend=-.047f*test+.064f*cold;
            p.stretch=-.057f*test+.114f*cold; p.gazeX=-.95f*test;
            p.pitch=-.14f*test+.15f*cold; p.eyeOpen=1-.36f*test*(1-relief)+.38f*cold-.81f*relief;
            p.curl=-relief;
            break;
        }
        case 14: { // Runway turn. Both profiles, a coy curtsy, a proud pose.
            const float l=q(.12f,.58f,1.05f,1.56f),r=q(1.05f,1.67f,2.00f,2.48f);
            const float dip=q(2.01f,2.38f,2.64f,2.99f),proud=q(2.64f,3.03f,3.42f,3.83f);
            p.yaw=.69f*(r-l); p.roll=.124f*(l-r); p.gazeX=.84f*(l-r);
            p.pitch=.11f*(l+r)-.159f*dip+.167f*proud;
            p.stretch=.043f*(l+r)-.14f*dip+.103f*proud;
            p.tapRight=.69f*l+.68f*dip; p.tapLeft=.69f*r+.68f*dip;
            p.eyeOpen=1-.30f*(l+r)-.81f*(dip+proud); p.curl=-.96f*(dip+proud);
            break;
        }
        }
        return p;
    }
};

} // namespace prune
