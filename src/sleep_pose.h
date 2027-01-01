#pragma once
#include "sleep_styles.h"
#include "sculpt.h"
#include "life.h"
#include "octopus.h"
#include <array>

// Implementation is included by cushion.cpp, the single bedding translation
// unit shared by the desktop and the loft. No timer or mesh per character.
namespace prune::slumber {
using sculpt::step;
using sculpt::bump;
using sculpt::pi;

void Album::conditions(const life::Life& life,int hour,bool green){
    if(!random)random=life.seed|1u;
    orb=green; dark=hour>=21||hour<7;
    recallCatch=green&&(life.m[1].recall("借到绿球",life.now)>.11f||
                       life.m[0].recall("找到绿球",life.now)>.11f);
    affection=std::clamp(.53f*life.bond[life::Closeness]+.47f*life.bond[life::Trust]-
                         .57f*life.bond[life::Friction],0.f,1.f);
    for(int i:{0,1}){
        auto& m=life.m[i];
        auto& n=m.needs;
        auto& t=m.traits;
        tired[i]=1-n[life::Energy];
        quiet[i]=.65f*n[life::Quiet]+.35f*t[life::Patience];
        cheer[i]=.55f*n[life::Mood]+.24f*n[life::Play]+.21f*t[life::Mischief];
        curious[i]=.58f*n[life::Curiosity]+.42f*t[life::Interest];
        company[i]=.29f*n[life::Social]+.31f*t[life::Affection]+.4f*affection;
    }
}

Style Album::draw(int group){
    auto& b=bag[group];
    const int first=group==2?Foreheads:group?Fan:ChinRest;
    const int n=group==2?pairCount:soloCount;
    // The classic bedding shares the bag. A favourite is likely to be drawn
    // early. Even the rare postures get a turn before refilling the bag.
    unsigned allowed=(2u<<n)-1;
    if(!orb&&group!=1){
        auto omit=[&](int s){allowed&=~(2u<<(s-first));};
        if(group==0){omit(ChinRest);omit(WatchHand);omit(SidePocket);omit(LongReach);}
        else {omit(Pinky);omit(Shelter);omit(Cloud);omit(Lullaby);}
    }
    if(!(allowed&~b.used))b.used=0;
    float best=-1;
    int winner=0;
    const int i=group==2?0:group;
    const float sleepy=tired[i]+.34f*dark,peace=quiet[i]+.22f*dark;
    const float play=cheer[i]+.36f*curious[i],snug=company[i]+.53f*(1-cheer[i]);
    for(int j=0;j<=n;++j){
        if(!(allowed&~b.used&(1u<<j)))continue;
        Style s=j?Style(first+j-1):Classic;
        if(!b.used&&s==b.last)continue;
        float urge=.57f;
        switch(s){
        case ChinRest:case BackCurl:case NestEgg:case Muffle:
            urge=snug+.35f*peace;break;
        case SidePocket:case FruitLoaf:case Cheek:case Curl:
            urge=peace+.26f*sleepy;break;
        case FaceDown:case Pancake:case Slump:case OnSide:
            urge=sleepy+.39f*peace;break;
        case WatchHand:case Stargazer:case Fan:
            urge=curious[i]+.25f*dark+.24f*cheer[i];break;
        case LongReach:case Headstand:case RollOver:case TentUp:case Starfish:
            urge=play+.31f*(1-sleepy);break;
        case Foreheads:case Spoons:case Pinky:case Snuggled:case Squeeze:
            urge=.69f*(snug+company[1]);break;
        case Cradle:case Shoulder:case Lullaby:
            urge=.37f*snug+.70f*tired[0]+.31f*company[1];break;
        case Crook:case Shelter:case Burrow:
            urge=.39f*company[0]+.59f*tired[1]+.33f*(1-cheer[1]);break;
        case Bookends:case Arch:case Cloud:case Rocking:case Moon:
            urge=.52f*(peace+quiet[1])+.28f*dark;break;
        case Upside:case Somersault:case TouchPad:case Canopy:
            urge=.48f*(play+cheer[1])+.28f*curious[1];break;
        default:break;
        }
        random=random*1664525u+1013904223u;
        float roll=(1+(random>>8))*(1.f/16777217.);
        float score=std::pow(roll,1.f/(.09f+urge*urge*urge));
        if(score>best){best=score;winner=j;}
    }
    b.used|=1u<<winner;
    return b.last=winner?Style(first+winner-1):Classic;
}

void blend(Pose& p,const Pose& q,float w){
    for(auto f:{&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::stretch,&Pose::lift,
        &Pose::sway,&Pose::bend,&Pose::eyeOpen,&Pose::eyeWide,&Pose::gazeX,&Pose::gazeY,
        &Pose::curl,&Pose::mouth,&Pose::lag,&Pose::tuck,&Pose::tapLeft,&Pose::tapRight,
        &Pose::orbPulse,&Pose::irritation,&Pose::rub,&Pose::dab,&Pose::wallTurn,
        &Pose::orbAngle,&Pose::orbRadius})
        p.*f+=w*(q.*f-p.*f);
}
void guide(OrbPoint& ball,const OrbPoint& hand,float w){
    if(w<=0)return;
    const float across=step(-(ball.x*hand.x+ball.y*hand.y+ball.z*hand.z),-1.f,1.3f);
    const float behind=step(-ball.z,0,.96f);
    const float arch=across+behind*(1-across);
    // Crossing the centre line takes the high route around the plum.
    const float height=std::max(.28f,1.14f-.5f*(ball.y+hand.y));
    ball.x+=w*(hand.x-ball.x);
    ball.y+=w*(hand.y-ball.y)+4*height*w*(1-w)*arch;
    ball.z+=w*(hand.z-ball.z);
    const float crest=std::clamp((ball.y-1.08f)/.32f,0.f,1.f);
    ball.y=std::min(ball.y,1.40f)-.16f*crest*crest;
}

namespace {
// The main action has its own phrasing. Secondary waves follow whichever
// sleeper leads a particular contact. The clocks coincide at the embrace
// and drift apart again, so two breaths never look mechanically linked.
struct Phrase {
    float t,out;
    float breath,echo,wake;
    unsigned seed=0;
    float land(float start,float end)const{return step(t,start,end);}
    float arc(float a,float b,float c)const{return bump(t,a,b,c);}
    float dream(float period,float at,float attack,float fade)const{
        // Keep the first settling phrase. Then separate dreams with
        // quiet, unequal breathing intervals. All limbs share the same
        // interval, even if sampled in a different render order.
        float local=t;
        if(t>=period){
            float elapsed=t-period;
            float span=period+12.f;
            unsigned n=unsigned(elapsed/span);
            unsigned k=seed^(0x9e3779b9u*(n+1));
            k^=k>>16;k*=0x7feb352du;k^=k>>15;
            if((k%5u)==0u)return 0;
            local=std::fmod(elapsed,span)-5.f-5.f*float((k>>12)&255)/255.f;
        }
        return bump(local,at,at+attack,at+attack+fade)*(1-step(out,0,.36f));
    }
    Phrase(float time,float exit):t(time),out(exit){
        breath=std::sin(1.38f*t+.16f*std::sin(.56f*t));
        echo=std::sin(1.55f*t-.43f+.13f*std::cos(.88f*t));
        wake=bump(out,.01f,.34f,.79f);
    }
};
enum class Hold { Body, Seam, Crown, Tip };
struct Action {
    Pose p,z;
    // Hold coordinates are measured in pet heights from the body centre.
    float hx=.38f,hy=-.16f,hz=.40f;
    float seatP=.157f,seatZ=.15f,draw=1,bias=.62f;
    Hold hold=Hold::Body;
    void hand(float x,float y,float z){hx=x;hy=y;hz=z;}
};
void pruneSolo(Action& a,Style style,const Phrase& c){
    Pose& p=a.p;
    const float b=c.breath;
    switch(style){
    case ChinRest:{
        // Try the pillow twice, then cup the chin from underneath.
        float test=c.arc(.62f,.91f,1.23f)+.7f*c.arc(1.08f,1.35f,1.76f);
        float nod=c.dream(8.4f,4.6f,.74f,1.6f);
        p.pitch=-.29f-.12f*test-.10f*nod;p.roll=.11f*nod;
        p.stretch=-.083f-.063f*test-.047f*nod;
        a.hand(.12f*test,-.25f-.03f*nod,.428f+.026f*b);
        a.seatP=.217f;break;
    }
    case SidePocket:{
        // Tip into one armrest. The hand stops against the outside cheek.
        float squeeze=c.arc(1.31f,2.35f,3.05f)+c.dream(9.1f,4.8f,.38f,1.32f);
        p.roll=-1.61f-.18f*squeeze;p.pitch=.17f;p.yaw=.23f;
        p.sway=.081f;p.bend=-.057f*squeeze;
        a.hand(.437f-.04f*squeeze,.047f+.032f*b,.29f);break;
    }
    case Stargazer:{
        // Rest on the broad back and look straight up. Trace a final
        // half-circle overhead before the hand comes to rest.
        float follow=c.land(.55f,2.84f),sigh=c.dream(11,5.4f,1.63f,2.4f);
        float sweep=pi*(1-follow)+.2f*b;
        p.pitch=.78f+.14f*sigh;p.roll=.17f*std::sin(sweep);
        p.stretch=-.132f+.053f*sigh;
        a.hand(.42f*std::cos(sweep),.255f+.26f*std::sin(sweep),.26f);break;
    }
    case FaceDown:{
        // Dive forwards into the bolster, nose just above the front welt.
        float sink=c.arc(1.2f,1.81f,2.66f)+c.dream(7.8f,4.4f,.38f,1.4f);
        p.pitch=-.76f-.076f*sink;p.yaw=.55f;p.roll=.35f;
        p.stretch=-.178f-.036f*sink;p.bend=.068f;
        a.hand(-.52f,.101f+.05f*b,.167f);break;
    }
    case Headstand:{
        // Roll over the shoulder into a broad, padded hollow.
        float wobble=c.arc(1.14f,2.17f,2.88f)-c.arc(2.49f,2.87f,3.54f);
        float tip=c.dream(10.4f,5.1f,.52f,1.59f);
        p.roll=pi-.048f+.23f*wobble+.19f*tip;p.stretch=-.07f-.053f*tip;
        p.sway=.059f*wobble;
        a.seatP=.117f;
        a.hand(-.17f*wobble-.12f*tip,.508f+.013f*b,.148f);break;
    }
    case BackCurl:{
        // Turn towards the back cushion. Only one closed eyelid peeks out.
        float peek=c.dream(12.4f,7.1f,.68f,1.15f);
        p.yaw=-1.13f+.52f*peek;p.roll=.48f;p.pitch=-.11f;
        p.sway=-.091f;p.bend=-.065f;p.stretch=-.116f;
        a.hand(-.395f+.10f*peek,.172f,.32f+.10f*peek);break;
    }
    case WatchHand:{
        // A slow pendulum. Each return gets shorter in the first seconds.
        float swing=(.12f+.37f*(1-c.land(.14f,3.42f)))*std::sin(3.6f*c.t);
        float catchUp=c.dream(9.8f,4.9f,.91f,1.84f);
        p.yaw=.48f+.55f*swing;p.roll=-.38f+.12f*catchUp;p.pitch=.28f;
        p.stretch=.042f-.055f*catchUp;
        a.hand(.51f-.15f*catchUp,.11f+swing+.21f*catchUp,.29f+.10f*catchUp);break;
    }
    case FruitLoaf:{
        // Tuck almost flat under a quilt and hold down the front fold.
        float burrow=c.arc(1.62f,2.01f,2.68f)+c.dream(8.1f,4.4f,.61f,1.25f);
        p.stretch=-.254f-.024f*burrow;p.pitch=.16f+.072f*b;p.bend=.053f*burrow;
        a.hand(.372f,-.047f-.02f*burrow,.417f);break;
    }
    case LongReach:{
        // A long diagonal stretch, curl back, keep the hand above the temple.
        float stretch=c.arc(.52f,1.26f,2.52f)+c.dream(13.5f,7.05f,1.14f,2.6f);
        p.roll=.71f+.19f*stretch;p.stretch=.063f+.053f*stretch;
        p.bend=-.10f;p.sway=-.043f;p.pitch=.30f;
        a.hand(-.416f-.035f*stretch,.354f+.081f*stretch,.21f);break;
    }
    case RollOver:{
        // Drift over the shoulder and settle on the wide flank.
        float turn=c.land(1.98f,3.22f),roll=c.dream(10.2f,5.2f,1.18f,1.42f);
        p.roll=-1.08f-1.25f*turn+.39f*roll;p.pitch=.26f;
        p.sway=.126f*(1-2*turn)+.06f*roll;p.stretch=-.12f;
        a.hand(-.14f+.3f*(1-turn),-.19f+.10f*roll,.462f);break;
    }
    default:break;
    }
}

void zySolo(Action& a,Style style,const Phrase& c){
    Pose& z=a.z;
    const float e=c.echo;
    switch(style){
    case Fan:{
        // Let the two outer folds fan out in sequence.
        float left=c.dream(9,4.1f,.26f,.79f),right=c.dream(9,4.6f,.37f,.96f);
        z.tapLeft=.71f+.27f*left;z.tapRight=(.79f+.21f*right)*c.land(1.05f,2.55f);
        z.pitch=.23f;z.lag=.53f+.16f*e;z.stretch=-.118f;
        z.mouth=.6f*right;break;
    }
    case Cheek:{
        // Fold one pad up under the cheek and rub in a small figure eight.
        float rub=c.arc(.58f,1.21f,2.44f)+c.dream(8.9f,5.1f,.53f,1.1f);
        z.rub=.8f+.18f*rub;z.dab=.41f+.39f*rub;
        z.roll=-.22f-.08f*rub;z.wallTurn=-.043f;z.yaw=.53f;
        z.bend=.061f;z.pitch=-.127f;z.lag=.32f*e;break;
    }
    case OnSide:{
        // One side tucks under the cheek; the far skirt stays down.
        float flick=c.dream(7.69f,4.27f,.35f,.66f);
        z.wallTurn=.058f;z.roll=.49f+.035f*e;z.pitch=-.18f;
        z.yaw=-.42f;z.bend=-.089f;z.tapLeft=-.73f;
        z.tapRight=.24f+.53f*flick;z.tuck=.052f;z.stretch=-.155f;
        z.lag=.32f*flick;z.sway=-.07f;break;
    }
    case TentUp:{
        // Two drowsy paddles on the front hem. Never balance on the crown.
        float kick=c.dream(9.8f,5.73f,.23f,.94f);
        z.pitch=.49f-.08f*kick;z.stretch=-.099f;z.roll=.066f*e;
        z.tapLeft=.87f*kick;z.tapRight=.75f*c.dream(9.8f,6.09f,.28f,.67f);
        z.lag=-.22f+.29f*kick;z.mouth=.39f*kick;break;
    }
    case Muffle:{
        // Turn the cheek into the lifted pad. The chin disappears behind it.
        float hide=c.dream(11.3f,6.41f,.8f,1.34f);
        z.yaw=-.80f-.21f*hide;z.rub=-.95f;z.dab=.94f;z.pitch=-.084f;
        z.stretch=-.176f;z.roll=.16f;z.bend=-.058f;z.mouth=.42f*hide;break;
    }
    case Pancake:{
        // Eight quiet feet lying flat. Two small sighs compress the crown.
        float sigh=c.dream(8.2f,4.4f,.36f,.73f)+.6f*c.dream(8.2f,5.27f,.33f,.9f);
        z.stretch=-.236f-.036f*sigh;z.tuck=.064f;z.lag=.63f+.22f*e;
        z.tapLeft=z.tapRight=-.78f;z.pitch=.096f-.13f*sigh;break;
    }
    case NestEgg:{
        // Draw the hem underneath. Keep the crown tall in the cotton collar.
        float tuck=c.dream(10.32f,5.21f,.74f,1.7f);
        z.tuck=.108f+.05f*tuck;z.stretch=.098f;z.lag=-.74f;
        z.yaw=-.24f;z.tapLeft=.22f;z.tapRight=.41f;
        z.pitch=-.19f+.072f*e;z.mouth=.4f+.23f*tuck;break;
    }
    case Slump:{
        // The visible cheek droops onto a pad after the hem settles.
        float nod=c.arc(1.66f,2.34f,3.11f)+c.dream(8.1f,4.46f,.44f,1.67f);
        z.roll=-.19f-.14f*nod;z.bend=.094f+.045f*nod;z.sway=-.02f;z.tuck=.06f;
        z.yaw=-.52f;z.pitch=-.26f-.084f*nod;
        z.tapRight=-.78f;z.tapLeft=-.24f+.44f*c.dream(8.1f,5.21f,.28f,.75f);
        z.stretch=-.179f-.053f*nod;z.lag=.32f*nod;a.seatZ=.116f;break;
    }
    case Starfish:{
        // The inside lobe floats up, the belly and the other side carry it.
        float toe=c.dream(10.7f,6.25f,.72f,.85f);
        z.pitch=.21f;z.roll=-.29f;z.tuck=.052f;z.bend=.049f;
        z.tapLeft=.87f-.54f*toe;z.tapRight=-.62f;z.yaw=.71f;
        z.stretch=-.105f;z.lag=.24f*e;break;
    }
    case Curl:{
        float pull=c.dream(11.6f,5.8f,1.2f,1.9f);
        z.roll=.28f;z.tuck=.077f;z.pitch=-.26f-.05f*pull;
        z.rub=-.59f-.36f*pull;z.dab=.63f+.25f*pull;
        z.stretch=-.176f;z.yaw=.51f;z.bend=-.09f;z.tapRight=-.61f;
        a.seatZ=.125f;break;
    }
    default:break;
    }
}
void together(Action& a,Style style,const Phrase& c){
    auto& p=a.p;auto& z=a.z;
    const float b=c.breath,e=c.echo;
    auto pat=[&](float delay){return c.arc(1.34f+delay,1.93f+delay,2.52f+delay)+
                                  c.dream(8.7f,4.28f+delay,.46f,.98f);};
    switch(style){
    case Foreheads: // Eye lines meet. zy nudges, then Prune answers.
        p.roll=-.54f+.16f*pat(.53f);p.yaw=.58f;p.bend=.071f;
        z.wallTurn=.041f;z.roll=.285f;z.bend=-.053f;z.yaw=-.53f;z.tapLeft=.84f*pat(0);
        a.hand(-.43f,-.17f,.28f);break;
    case Bookends: // Back to back, tucked against opposite outer armrests.
        p.yaw=-.93f;p.roll=-.52f;p.pitch=.092f*e;
        z.yaw=.98f;z.roll=-.17f;z.bend=.047f;z.stretch=-.104f;z.tapLeft=-.74f;z.tapRight=.5f+.42f*pat(.19f);
        a.hand(-.49f,-.138f+.058f*b,.228f);break;
    case Spoons: // Follow the same side roll with a delayed second curl.
        p.roll=-.92f-.20f*pat(.44f);p.yaw=.22f;p.stretch=-.039f;
        z.wallTurn=-.048f;z.roll=-.26f;z.stretch=-.106f;z.bend=.058f;z.rub=.61f+.36f*pat(0);z.dab=.49f;
        z.tuck=.059f;a.seatP=.156f;a.hold=Hold::Crown;break;
    case Cradle: // zy raises a pad, then accepts the weight of the plum's cheek.
        p.roll=-1.52f;p.pitch=.27f;p.stretch=-.214f+.043f*pat(.18f);
        z.wallTurn=-.07f;z.yaw=-.57f;z.tapLeft=.95f-.34f*pat(0);
        z.stretch=.029f;z.bend=-.061f;
        a.hand(-.136f,-.167f,.459f);a.seatZ=.139f;break;
    case Crook: // zy settles sideways in the crook of the fruit.
        p.stretch=.018f;p.roll=.29f;p.yaw=.69f;p.pitch=-.27f-.13f*pat(.33f);
        z.yaw=-.34f;z.roll=.39f;z.bend=-.086f;z.pitch=-.21f;z.stretch=-.175f;z.tapLeft=-.73f;z.tapRight=.81f*pat(0);z.tuck=.102f;
        a.hand(-.39f,.14f,.22f);a.seatP=.168f;break;
    case Pinky: // Hold the near pad between the knees of the two silhouettes.
        p.yaw=.50f;p.pitch=-.31f;p.roll=.14f;
        z.yaw=-.42f;z.rub=-.81f-.17f*pat(.58f);z.dab=.71f+.28f*pat(.26f);
        z.pitch=-.12f;z.roll=-.19f;
        a.hold=Hold::Tip;a.draw=.83f+.15f*pat(.74f);break;
    case Snuggled: // zy snuggles up under Prune's high shoulder.
        p.roll=-.89f;p.stretch=.06f;p.bend=.083f;
        z.stretch=-.201f;z.tuck=.115f;z.tapLeft=.78f;z.tapRight=.63f*pat(.33f);
        z.pitch=.17f;z.yaw=-.41f;z.roll=.15f;
        a.seatP=.184f;a.hold=Hold::Crown;break;
    case Arch: // Head to head, mirror the slow arc down to the middle.
        p.roll=-1.41f;p.pitch=.42f;p.sway=-.04f;
        z.wallTurn=.04f;z.roll=.34f;z.pitch=.18f;z.yaw=-.28f;z.bend=-.079f;z.tapRight=.61f+.31f*pat(.15f);
        z.tuck=.07f;a.hand(-.45f,.19f,.25f);a.seatZ=.11f;break;
    case TouchPad: // The hand meets the skirt and gives with each pad flick.
        p.roll=1.64f+.18f*pat(.31f);p.pitch=.24f;
        z.yaw=-.49f;z.pitch=.11f;z.roll=.12f;z.tapLeft=.83f*pat(0);z.tapRight=-.76f;z.tuck=.068f;
        a.draw=1-.16f*pat(.17f);a.hold=Hold::Tip;break;
    case Shoulder: // zy sits tall. Prune slides down along the far shoulder.
        p.roll=-2.34f+.41f*(1-c.land(2.12f,3.57f));p.stretch=-.158f;
        z.roll=.09f;z.stretch=.057f;z.yaw=-.33f;z.pitch=-.13f*pat(.18f);
        z.tapLeft=-.81f;z.tapRight=.54f;
        a.seatZ=.142f;a.hand(-.41f,.145f,.315f);break;
    case Burrow: // The plum burrows below zy's tilted crown.
        p.pitch=.36f;p.yaw=.2f;p.stretch=-.24f;p.roll=.22f;
        z.wallTurn=.042f;z.roll=.235f;z.pitch=-.092f;z.bend=-.051f;z.stretch=-.064f;z.rub=-.87f;z.dab=.48f+.48f*pat(0);
        a.seatZ=.143f;a.seatP=.11f;a.hand(.263f,-.159f,.464f);break;
    case Rocking:{ // Both lean back, then right the little boat together.
        float wave=.17f*std::sin(.97f*c.t);
        p.roll=.87f+wave;p.pitch=.21f;p.yaw=-.28f;
        z.roll=.095f+wave;z.bend=-.22f*wave;z.stretch=-.091f;z.tapRight=.75f+.21f*e;z.tapLeft=-.33f;z.yaw=-.61f;
        a.hand(-.376f,.306f+.12f*wave,.254f);break;
    }
    case Shelter: // The green hand stands guard over a tucked, sleeping zy.
        p.roll=.19f;p.pitch=-.44f-.13f*pat(.52f);p.yaw=.62f;p.stretch=.067f;
        z.wallTurn=.031f;z.roll=.13f;z.tuck=.151f;z.yaw=-.64f;z.pitch=.19f;
        z.tapRight=.41f+.56f*pat(0);z.tapLeft=-.65f;z.stretch=-.136f;
        a.hold=Hold::Crown;a.seatP=.205f;break;
    case Cloud: // Two chins lifted to the same hovering green light.
        p.pitch=.69f;p.yaw=.26f;p.roll=.13f*e;p.stretch=-.18f;
        z.pitch=.245f;z.yaw=-.21f;z.tapLeft=.91f-.29f*pat(0);z.tapRight=.93f;
        z.stretch=-.106f;z.mouth=.55f*pat(.42f);
        a.hand(.43f+.1f*b,.38f+.071f*e,.24f);break;
    case Lullaby: // The hand and pad take turns patting each other's cheeks.
        p.roll=.66f+.11f*pat(.53f);p.pitch=-.41f;p.yaw=.52f;
        z.wallTurn=.026f;z.rub=-.96f+.34f*pat(.17f);z.dab=.81f;
        z.roll=.13f;z.yaw=-.21f;a.hold=Hold::Seam;
        a.seatZ=.147f;break;
    case Upside: // Prune nests upside down. The near pad gives on the exhale.
        p.roll=pi-.071f+.14f*pat(0);p.stretch=-.126f;a.seatP=.116f;
        z.roll=.29f;z.tapLeft=-.87f;z.tapRight=.48f*pat(.33f);z.yaw=-.65f;
        z.bend=-.088f;z.stretch=-.101f;
        a.hand(.31f,.39f,.212f);break;
    case Somersault: // Catch the tip of the hand, then tuck the cheek into it.
        p.pitch=.41f;p.roll=-.21f;p.stretch=-.19f;
        z.yaw=-.25f;z.roll=.14f*e;z.pitch=.28f-.11f*pat(.15f);z.tuck=.095f;
        z.tapRight=-.74f;z.tapLeft=.63f*pat(0);z.stretch=-.136f;
        a.hold=Hold::Tip;a.seatP=.12f;break;
    case Moon: // Curl away at the top and touch in the hollow of a crescent.
        p.roll=1.1f;p.bend=.082f;p.pitch=-.28f;p.yaw=-.26f;
        z.wallTurn=-.028f;z.roll=-.26f;z.rub=-.49f-.44f*pat(.45f);z.dab=.71f;
        z.yaw=.72f;z.bend=-.074f;
        a.hand(-.424f,.152f,.31f);break;
    case Squeeze: // Shoulder squeeze. The skirt fans out during the exhale.
        p.stretch=-.214f+.053f*b;p.pitch=.21f;p.roll=-.17f*e;
        z.stretch=-.185f+.049f*b;z.tuck=.101f;z.tapLeft=-.46f;z.tapRight=-.82f;
        z.lag=.43f-.39f*b;z.pitch=.13f;
        a.hand(-.34f,-.178f,.373f);break;
    case Canopy: // A sleepy fold reaches up the flank, the opposite skirt is planted.
        p.roll=-1.16f;p.pitch=.028f;p.stretch=-.195f;
        z.yaw=-.76f;z.roll=.37f;z.bend=-.055f;z.rub=-.87f;
        z.dab=.57f+.27f*pat(0);z.tapRight=-.68f;z.tuck=.043f;
        a.seatZ=.148f;a.hand(-.33f,.15f,.34f);break;
    default:break;
    }
}
// Support planes on the deformed original mesh. A circle proxy misses the
// tapered side of the fruit and the three distinct lobes below zy's cheek.
// All coordinates are canonical (Prune to the left). Reflection is last.
// Sparse samples of the actual model and its native pad deflections. At
// sleep speed the linear combination is sufficient for support queries and
// avoids re-running normal deformation for 13k vertices on every logic tick.
struct Node {
    sculpt::V neutral,lag,lift,plant,spread,rub,dab;
    float cushion=0;
};
std::vector<Node> cage(bool little){
    Mesh mesh=little?makeOctopus():makeBody();
    std::vector<Node> points;
    // Avoid repeating the same longitude on neighbouring rings. The little
    // one's narrow, mobile pads need denser samples than a smooth flank.
    const size_t stride=little?5:13;
    auto read=[&](size_t j){
        const auto& v=mesh.vertices[j];
        return sculpt::V{v.x,v.y,v.z};
    };
    for(size_t j=0;j<mesh.vertices.size()&&mesh.vertices[j].eye<4.5f;j+=stride){
        Node q{};q.neutral=read(j);points.push_back(q);
    }
    if(little){
        auto record=[&](Pose p,sculpt::V Node::*channel){
            shapeOctopus(mesh,p,0,0);
            for(size_t i=0;i<points.size();i++)points[i].*channel=read(i*stride)-points[i].neutral;
        };
        Pose p;p.lag=1;record(p,&Node::lag);
        p={};p.tapLeft=p.tapRight=1;record(p,&Node::lift);
        p.tapLeft=p.tapRight=-1;record(p,&Node::plant);
        // The foot stops descending at .36 pressure but keeps spreading.
        // Capture those two displacements separately from the native rig.
        p.tapLeft=p.tapRight=-.36f;record(p,&Node::spread);
        p.tapLeft=p.tapRight=-.18f;shapeOctopus(mesh,p,0,0);
        for(size_t i=0;i<points.size();i++){
            auto& node=points[i];
            node.spread=(node.plant-node.spread)/.64f;
            node.plant=node.plant-node.spread;
            // Halfway down, the elastic underside is already bearing
            // some weight. Measure that compression on the real pad.
            node.cushion=read(i*stride).y-node.neutral.y-.5f*node.plant.y-.18f*node.spread.y;
        }
        p={};p.rub=-1;record(p,&Node::rub);p.dab=1;record(p,&Node::dab);
        p={};p.rub=1;
        for(auto channel:{&Node::rub,&Node::dab}){
            shapeOctopus(mesh,p,0,0);
            for(size_t i=0;i<points.size();i++)if(points[i].neutral.x>0)
                points[i].*channel=read(i*stride)-points[i].neutral;
            p.dab=1;
        }
    }else points.push_back({read(mesh.vertices.size()-1),{},{},{},{},{},{}});
    return points;
}
const std::vector<Node>& surface(bool little){
    if(little){static const auto octopus=cage(true);return octopus;}
    static const auto fruit=cage(false);return fruit;
}
struct Footprint {
    float bottom=1,top=-1,left=1,right=-1;
    static constexpr int n=17;
    std::array<float,n> edge;
    static float slope(int i){float x=(i-8)*.125f;return x*(.88f+x*x);}
    float bound(bool room,float height)const{
        // Reserve an antialiased edge in physical pixels, even on the
        // smallest independent actor window. The loft has no such window.
        float limit=room?.655f:std::min(.78f,.81f-1.5f/height);
        return std::max(limit,.5f*(right-left)+.001f);
    }
    Footprint(const Pose& p,bool little,bool pair=true,Bearing* check=nullptr){
        const float cy=std::cos(p.yaw),sy=std::sin(p.yaw);
        const float cp=std::cos(p.pitch),sp=std::sin(p.pitch);
        const float cr=std::cos(p.roll),sr=std::sin(p.roll);
        const float ct=std::cos(p.wallTurn),st=std::sin(p.wallTurn);
        const float wide=1/std::sqrt(1+p.stretch);
        const float free=1-std::abs(p.rub);
        const float tap[]={p.tapLeft*free,p.tapRight*free};
        const float plant[]={step(-tap[0],0,.36f),step(-tap[1],0,.36f)};
        float nx[n],ny[n];
        for(int j=0;j<n;++j){edge[j]=-8;nx[j]=little?-1:1;ny[j]=nx[j]*slope(j);}
        for(auto& node:surface(little)){
            auto v=node.neutral;
            if(little&&v.y<.2f){
                const int side=v.x<0?0:1;
                v=v+node.lag*p.lag;
                if(tap[side]>=0)v=v+node.lift*tap[side];
                else{
                    float w=plant[side];
                    v=v+node.plant*w-node.spread*tap[side];
                    v.y+=4*w*(1-w)*node.cushion;
                }
                if(v.x*p.rub>0)v=v+node.rub*std::abs(p.rub)+(node.dab-node.rub)*p.dab;
            }
            float x0=v.x*cy+v.z*sy,y0=v.y*cp+(v.z*cy-v.x*sy)*sp;
            float x=x0*cr-y0*sr,y=y0*cr+x0*sr;
            if(little){
                float grip=1-step(v.y,-.91f,-.30f);
                x+=grip*(x0-x);y+=grip*(v.y-y);
                y=std::max(y,std::min(-1.f,v.y));
            }
            float u=.5f*(1+y);
            x=x*wide+2*p.bend*u*u;
            y=(y+1)*(1+p.stretch)-1;
            float px=.5f*(x*ct-y*st)*(1-p.tuck);
            float py=.5f*(1+y*ct+x*st)*(1-p.tuck);
            left=std::min(left,px);right=std::max(right,px);
            top=std::max(top,py);bottom=std::min(bottom,py);
            if(check&&py<=check->bottom+.07f){
                check->left=std::min(check->left,px);
                check->right=std::max(check->right,px);
            }
            if(pair)for(int j=0;j<n;++j)edge[j]=std::max(edge[j],nx[j]*px+ny[j]*py);
        }
    }
};

// Maximum combined travel toward each other, in the same units as the
// actor centres. A small allowance covers the unsampled skin between nodes.
float clearance(const Footprint& f,const Footprint& g,const Stage& s,float p,float z){
    float touch=s.h+s.k;
    float dy=p*s.h+s.pRise-z*s.k-s.zRise;
    for(int j=0;j<f.n;++j)
        touch=std::min(touch,s.h*f.edge[j]+s.k*g.edge[j]+f.slope(j)*dy);
    return s.apart-touch-.002f*(s.h+s.k);
}

void placePair(Pose& p,Pose& z,const Footprint& f,const Footprint& g,
               const Stage& s,float gap,float preferred){
    // Either guest can run out of room, including while moving away
    // from a much larger neighbour. Transfer the unsatisfied distance
    // before clamping the other guest. All three moves are in pixels.
    const float h=s.h,k=s.k,bp=f.bound(s.room,h),bz=g.bound(s.room,k);
    const float low=(-bp-f.left)*h,high=(bp-f.right)*h;
    const float dx=std::clamp(preferred,low,high);
    const float dz=std::clamp(gap-dx,(-bz+g.right)*k,(bz+g.left)*k);
    p.sway=std::clamp(gap-dz,low,high)/h;
    z.sway=-dz/(k*(1-z.tuck));
}

void reflect(Pose& p){
    p.yaw=-p.yaw;p.roll=-p.roll;p.sway=-p.sway;p.bend=-p.bend;
    p.gazeX=-p.gazeX;p.wallTurn=-p.wallTurn;p.rub=-p.rub;
    std::swap(p.tapLeft,p.tapRight);
}

void prepare(Pose& p,bool little,bool duo,const Phrase& c,float arrive){
    const float breath=little?c.echo:c.breath;
    const float d=little?-1.f:1.f;
    float check=c.arc(.12f,.62f,1.41f);
    float delay=duo&&little?.37f:0;
    float yawn=c.arc(.61f+delay,1.13f+delay,1.92f+delay);
    float close=c.land(1.32f+delay,2.58f+delay);
    float push=c.arc(.17f,.46f,1.25f);
    float sink=c.arc(.92f+delay,1.57f+delay,2.25f+delay);
    float turn=arrive*(1-step(c.out,.02f,.76f));
    float catchUp=c.arc(1.37f+delay,1.69f+delay,2.27f+delay);
    Pose rest=p;
    p={};
    p.yaw=d*(.45f*check-.21f*push);
    p.roll=d*(.14f*push-.13f*sink);
    p.pitch=-.17f*push+.176f*yawn;
    p.stretch=-.083f*push+.064f*yawn-.084f*sink;
    if(little){
        p.tapLeft=.83f*push;p.tapRight=.92f*yawn;
        p.lag=.51f*catchUp;
    }
    blend(p,rest,turn);
    p.stretch+=.016f*breath+.071f*c.wake;
    p.pitch+=.023f*breath+.083f*c.wake;
    p.eyeOpen=1-.82f*close-.46f*yawn-.41f*push;
    p.eyeOpen=std::clamp(p.eyeOpen,.145f,1.f);
    p.curl=close+.58f*yawn;p.eyeWide=1+.13f*close;
    p.gazeX=d*(.76f*check-.42f*push);p.gazeY=-.85f*push+.6f*yawn;
    p.mouth=std::min(1.f,p.mouth+.91f*yawn);
    if(little){
        p.lag+=.11f*breath;p.tapLeft+=.48f*c.wake;p.tapRight+=.63f*c.wake;
        p.tapLeft=std::clamp(p.tapLeft,-1.f,1.f);
        p.tapRight=std::clamp(p.tapRight,-1.f,1.f);
    }
}
} // namespace

void separate(Pose& p,Pose& z,int side,const Stage& stage,float weight){
    // Blending two safe endpoint poses needn't give a safe intermediate
    // silhouette. Use the final roll and pad positions, in canonical order.
    Pose a=p,b=z;
    if(side<0){reflect(a);reflect(b);}
    Footprint f(a,false),g(b,true);
    float gap=a.sway*stage.h-b.sway*(1-b.tuck)*stage.k;
    float dy=stage.room?-f.bottom:a.lift;
    float dz=stage.room?-g.bottom:b.lift*(1-b.tuck);
    float excess=gap-clearance(f,g,stage,dy,dz);
    if(excess<=0)return;
    placePair(a,b,f,g,stage,gap-excess,a.sway*stage.h-.6f*excess);
    p.sway+=weight*(side*a.sway-p.sway);
    z.sway+=weight*(side*b.sway-z.sway);
}

void clearHand(OrbPoint& ball,const Pose& p,float weight){
    if(weight<=0)return;
    using namespace sculpt;
    // The shader translates the satellite less than the plum. Query the
    // support plane in their common deformed space, about the plum's centre.
    V hand{ball.x-1.48f*p.sway+.5f*p.bend,ball.y+.25f*p.stretch,ball.z};
    V n=unit(hand);
    const float sy=1+p.stretch,sx=1/std::sqrt(sy);
    auto local=[&](V axis){
        return rotateY(rotateX(rotateZ(axis,-p.roll),p.pitch),-p.yaw);
    };
    const V axis=local({n.x*sx,n.y*sy+n.x*p.bend,n.z*sx});
    const V up=local({0,1,0});
    float reach=0;
    for(auto& point:surface(false)){
        float y=dot(point.neutral,up);
        reach=std::max(reach,dot(point.neutral,axis)+.5f*p.bend*n.x*y*y);
    }
    const float missing=reach+orbRadius*(1+p.orbPulse)-length(hand);
    if(missing<=0)return;
    // Favour depth at the cheek. A horizontal correction alone would
    // make the orbital hand slide across the eyes during a slow roll.
    V push{n.x,n.y,(1+4*step(weight,.7f,1.f))*n.z};
    push=push*(missing*step(weight,0,.16f)/dot(push,n));
    ball.x+=push.x;ball.y+=push.y;ball.z+=push.z;
}

Bearing bearing(const Pose& p,bool little){
    Bearing result;
    Footprint f(p,little,false);
    result.bottom=f.bottom;
    result.mid=(f.left+f.right)*.5f;
    Footprint(p,little,false,&result);
    return result;
}

void keepSeat(Pose& p,const Pose& previous,bool little,float height){
    // Recheck the footprint after a wake gesture. A planted pad spreads
    // outside the tilted head even when its centre hasn't moved at all.
    Footprint before(previous,little,false),after(p,little,false);
    float y=before.bottom+previous.lift*(1-previous.tuck);
    p.lift=(y-after.bottom)/(1-p.tuck);
    float limit=after.bound(false,height);
    p.sway=std::clamp(p.sway,(-limit-after.left)/(1-p.tuck),(limit-after.right)/(1-p.tuck));
}

Duet sample(Style style,float seconds,float leaving,int side,const Stage& s){
    const bool duo=style>=Foreheads;
    const bool fruit=duo||style<Fan,octo=style>=Fan;
    Phrase c(seconds,leaving);
    c.seed=s.dreamSeed;
    Action a;
    if(duo)together(a,style,c);
    else if(fruit)pruneSolo(a,style,c);
    else zySolo(a,style,c);
    Pose& p=a.p;Pose& z=a.z;
    if(s.recallCatch){
        // A single replay of the last catch. Pose first, then solve
        // both bearing surfaces and all contact offsets as usual.
        float at=19.f+float(s.dreamSeed%431)*.01f;
        float catchIt=c.arc(at,at+.31f,at+1.18f)*(1-step(leaving,0,.42f));
        float answer=c.arc(at+.24f,at+.56f,at+1.36f)*(1-step(leaving,0,.4f));
        if(octo){z.tapLeft+=.43f*catchIt;z.tapRight+=.23f*answer;z.lag+=.22f*answer;}
        if(fruit){p.stretch-=.036f*answer;p.bend+=.028f*catchIt;a.hy+=.053f*catchIt;}
    }
    const float part=1-step(leaving,.02f,.77f);
    const bool lead=style==Spoons||style==Shoulder||style==Foreheads||
                    style==Cradle||style==Somersault||style==Moon;
    float early=c.land(.64f,2.12f);
    float late=c.land(1.26f,3.33f);
    float landP=duo?(lead?late:early):c.land(.64f,2.54f);
    float landZ=duo?(lead?early:late):c.land(.69f,2.66f);
    if(fruit)prepare(p,false,duo,c,landP);
    if(octo)prepare(z,true,duo,c,landZ);
    const float move=c.land(1.14f,3.49f)*part;
    const float h=s.h,k=s.k;
    // Solve supports before the lean. The standing window origin stays put
    // even when the contact moves from the feet to a cheek or the crown.
    auto sit=[&](Pose& body,const Footprint& footprint,float seat,float delay,bool little){
        float up=seat*c.land(.44f+delay,1.18f+delay)+.063f*c.arc(.48f+delay,1.13f+delay,1.82f+delay);
        // Lower the bearing surface on each exhale; take the load off
        // before the pillow folds away. The room uses the mattress itself.
        const float unload=1-step(leaving,.08f,.67f);
        const float exhale=step(-(little?c.echo:c.breath),0.f,1.f);
        up=(up-.009f*c.land(1.52f,2.36f)*exhale)*unload;
        float rise=s.room?0:std::min(up,1.415f-footprint.top+footprint.bottom);
        body.lift=(rise-footprint.bottom)/(1-body.tuck);
        const float bound=footprint.bound(s.room,little?k:h);
        body.sway=std::clamp(body.sway,-bound-footprint.left,bound-footprint.right);
        return rise-footprint.bottom;
    };
    float P=0,Z=0,highZ=0;
    if(duo){
        Footprint f(p,false),g(z,true);
        // At extreme relative sizes both windows can reach their outside
        // edges. Gather just the surplus skirt instead of clipping a pad.
        if(!s.room){
            float excess=(f.right-f.left-f.bound(false,h))*h+
                         (g.right-g.left-g.bound(false,k))*k-s.apart+.002f*(h+k);
            if(excess>0){
                z.tuck+=(1-z.tuck)*std::min(.08f,excess/((g.right-g.left)*k));
                g=Footprint(z,true);
            }
        }
        P=sit(p,f,a.seatP,lead?.27f:0,false);Z=sit(z,g,a.seatZ,lead?0:.27f,true);
        highZ=(g.top+Z)*k+s.zRise;
        // Let the bodies just kiss at their closest support plane. Do not
        // pull them through one another when the requested gap is narrow.
        float missing=clearance(f,g,s,P,Z);
        float gap=missing>0?missing*move*a.draw:missing;
        placePair(p,z,f,g,s,gap,gap*a.bias);
    }else if(fruit)P=sit(p,Footprint(p,false,false),a.seatP,0,false);
    else {
        Z=sit(z,Footprint(z,true,false),a.seatZ,0,true);
        z.sway/=1-z.tuck;
    }
    OrbPoint dest{};
    float reach=0;
    if(fruit){
        float tap=c.dream(8.7f,4.53f,.38f,1.12f);
        float x=p.sway+a.hx,y=.5f+P+.5f*p.stretch+a.hy;
        float seam=(s.apart+z.sway*(1-z.tuck)*k-.51f*k)/h;
        switch(a.hold){
        case Hold::Seam:
            x=.5f*(p.sway+.46f+seam);y=P+.44f+.10f*tap;a.hz=.37f;break;
        case Hold::Crown:
            x=seam+.018f;y=(highZ-s.pRise)/h+.015f+.044f*tap;a.hz=.235f;break;
        case Hold::Tip:
            x=.5f*(p.sway+.36f+seam);y=P+.322f+.074f*tap;a.hz=.412f;break;
        default:break;
        }
        float take=c.land(.37f,1.86f);
        // First approach the exposed edge, then follow the body downwards.
        // A hand crossing the centre during the approach (notably the
        // headstand wobble) must not switch sides in a single frame.
        float edge=2*step(x,-.21f,.21f)-1;
        x=x*take+(1-take)*.49f*edge;
        y=y*take+(1-take)*(.82f+.15f*(1-edge*edge));
        float range=s.room?.53f:.666f;
        dest.x=2*std::clamp(x,-range,range)-.52f*p.sway-p.bend;
        dest.y=2*std::clamp(y-.5f,-.335f,.756f)-2*p.lift-1.25f*p.stretch;
        dest.z=2*a.hz;
        p.orbPulse=-.09f+.038f*c.breath+.061f*tap;
        reach=c.land(.05f,1.37f)*(1-step(leaving,.02f,.92f));
    }
    if(side<0){reflect(p);reflect(z);dest.x=-dest.x;}
    return {p,z,dest,reach};
}

void Loft::choose(const life::Life& life,int hour,int i,bool together){
    album.conditions(life,hour,true);
    solo[i]=album.draw(i);
    pair=together?album.draw(2):Classic;
}
void Loft::settle(Pose& pose,int actor,float seconds,float left,float otherAge,float otherLeft,
                  int side,float apart,float weight){
    Stage stage{54,45,apart,0,0,true,album.recallCatch,album.random};
    float overlap=std::min(seconds,otherAge);
    float remain=std::min(left,otherLeft);
    float together=pair?step(overlap,0,2.44f)*step(remain,0,1.62f):0;
    // The first sleeper never replays the approach, yawn, or opening of
    // the eyes. Slide into the duet over the newcomer's settling gesture.
    Duet single;
    if(solo[actor]&&together<1)
        single=sample(solo[actor],seconds,std::max(0.f,.92f-left),actor?-side:side,stage);
    Pose& target=actor?single.z:single.p;
    if(!solo[actor])target=pose;
    if(together>0){
        Duet both=sample(pair,3.62f+overlap,0,side,stage);
        blend(target,actor?both.z:both.p,together);
        single.hand.x+=together*(both.hand.x-single.hand.x);
        single.hand.y+=together*(both.hand.y-single.hand.y);
        single.hand.z+=together*(both.hand.z-single.hand.z);
        single.reach+=together*(1-single.reach);
        if(together<1){
            // An intermediate roll can be wider than either endpoint.
            // Reconstruct the same two silhouettes for both calls, even
            // when one guest has been asleep much longer than the other.
            Pose peer;
            if(solo[1-actor]){
                auto other=sample(solo[1-actor],otherAge,std::max(0.f,.92f-otherLeft),
                                  actor?side:-side,stage);
                peer=actor?other.p:other.z;
            }
            blend(peer,actor?both.p:both.z,together);
            Pose p=actor?peer:target,z=actor?target:peer;
            separate(p,z,side,stage,step(together,0,.12f));
            if(!actor)single.hand.x+=1.48f*(p.sway-target.sway);
            target.sway=actor?z.sway:p.sway;
        }
    }
    if(!actor){hand=single.hand;reach=weight*single.reach;}
    blend(pose,target,weight);
    // The contact height of a rolling asymmetrical fruit is nonlinear.
    // During a change of sleeping partner, solve the mattress contact
    // on the final blended shape. Fade out with the original wake pose.
    if(weight>0){
        Footprint f(pose,actor!=0,false);
        const float grounded=-f.bottom/(1-pose.tuck);
        pose.lift+=weight*(grounded-pose.lift);
    }
    if(!actor)clearHand(hand,pose,reach);
}
} // namespace prune::slumber
