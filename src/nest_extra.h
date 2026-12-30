#pragma once
#include "nest_play_api.h"
#include "nest_duo.h"
#include "nest_prune.h"
#include "nest_zy.h"
#include "animation_detail.h"
#include "nest_workshop.h"
#include "flourishes.h"

namespace prune::world {
// Ten folding mechanisms on the carpet. One mechanism per scene, with two
// controls on opposite ends. The helpers below are also used by the offline sampler.
namespace carpet {
using namespace workshop;
struct Score {
    int kind,group;
    float t;
    float press(int actor,float dt=0)const{
        if(group!=2&&actor!=group)return 0;
        // Each gesture has a contact, a dwell and a release. In a duet the
        // second control is reachable before the first resident lets go.
        flourish::Beats b{t+dt};
        const float shift=group!=2?0:((kind%2)==actor?-.045f:.085f);
        auto hit=[&](float centre,float width){
            return b(centre+shift-width,centre+shift,centre+shift+width*1.29f);
        };
        switch(kind){
        case 0:return hit(.29f,.07f)+.73f*hit(.49f,.065f)+hit(.68f,.075f);
        case 1:return hit(.36f,.176f)+.46f*hit(.68f,.084f);
        case 2:return hit(.26f,.058f)+hit(.54f,.105f);
        case 3:return b.hold(.18f+shift,.32f+shift,.56f+shift,.72f+shift);
        case 4:return .55f*hit(.29f,.078f)+hit(.59f,.095f);
        case 5:return hit(.35f,.12f)+hit(.65f,.092f);
        case 6:return hit(.25f,.06f)+hit(.425f,.06f)+hit(.60f,.096f);
        case 7:return b.hold(.22f+shift,.33f+shift,.462f+shift,.56f+shift)+.58f*hit(.70f,.07f);
        case 8:return hit(.29f,.108f)+.84f*hit(.545f,.086f)+.36f*hit(.704f,.05f);
        default:return b.hold(.195f+shift,.32f+shift,.46f+shift,.61f+shift)+.91f*hit(.69f,.063f);
        }
    }
    float spring(float at,float rate=47)const{
        float dt=std::max(t-at,0.f);
        return std::sin(dt*rate)*std::exp(-12*dt);
    }
    float dial()const{
        return group==2?press(0)-press(1):press(group);
    }
    V key(int actor)const{return {actor?15.f:-15.f,-9+3*press(actor),-4};}
    void draw(Maker k)const{
        const float e=std::max(press(0),press(1)),d=dial();
        const float a=step(t,.17f,.43f),b=step(t,.47f,.80f),u=gate(t,.19f,.39f,.72f,.88f);
        const float turn=tau*(.62f*a+.38f*b);
        k.oval({0,-2.5f,0},{20,2.5f,9},wood);
        for(int i:{0,1})if(group==2||i==group){
            V q=key(i);k.link({q.x,-3,-4},q,1.75f,wood);
            k.oval(q,{4.85f,2.75f,4.5f},i?rose:grape);
        }
        switch(kind){
        case 0: // star chimes, struck from low to high
            for(int j=-1;j<=1;++j){
                float h=13+3*j+2.2f*spring(.285f+.19f*(j+1));
                k.link({7.f*j,-4,1},{7.f*j,-h,1},1.35f,slate);
                k.oval({7.f*j,-h,1},{3.6f,5,3.6f},j==0?honey:j<0?blue:rose);
                k.bead({7.f*j,-h-4,1},1.45f,pearl);
            }break;
        case 1:{ // six passenger cups stay level as their axle rotates
            V hub={0,-19,1};
            k.link({0,-3,0},hub,1.9f,wood);k.wheel(hub,11,1.17f,moss);
            for(int j=0;j<6;++j){
                V arm=rotateZ({0,-11,0},j*tau/6+turn+.15f*d);
                k.link(hub,hub+arm,.76f,honey);
                k.oval(hub+arm+V{0,1,1},{3.8f,2.85f,3},j%2?rose:pearl);
            }k.bead(hub+V{0,0,2},2.8f,grape);break;
        }
        case 2:{ // paper theatre with two little fish swapping places
            for(int j:{-1,1}){
                V fish={j*8.f*std::cos(turn),-15+4*j*std::sin(turn),4*j*std::sin(turn)};
                k.link({0,-4,0},fish,1,honey);
                k.oval(fish,{6.3f,4.55f,3.8f},j==1?blue:rose,.21f*d);
                k.oval(fish+V{7.f*j,0,0},{2.35f,4.25f,2},pearl);
                k.bead(fish+V{-2.9f*j,-.42f,3.5f},.85f,slate);
            }break;
        }
        case 3:{ // sprout lifts its seed shell and opens
            V top={3*d,-9-13*u,0};
            k.link({0,-3,0},top,1.35f,moss);
            for(int j:{-1,1}){
                k.oval(top+V{5.f*j*u,4,0},{6.4f,2.73f,3.55f},moss,-.41f*j);
                k.oval(top+V{j*(2+3.7f*u),0,0},{4.5f,7.5f,4.65f},rose,j*u*.96f);
            }k.bead(top+V{0,-4*u,0},3.9f,honey);break;
        }
        case 4:{ // two spring mushrooms on a common bellows
            for(int j:{-1,1}){
                float lift=std::max(0.f,j<0?e+.6f*spring(.606f):std::max(press(0,-.095f),press(1,-.095f)));
                V tip={7.9f*j,-10-10*lift,1};
                k.link({tip.x,-4,1},tip,2.65f,pearl);
                k.oval(tip,{7.15f,4.4f,6.9f},j<0?rose:grape,j*.14f*lift);
                k.bead(tip+V{1,-2,5.3f},1.67f,pearl);
            }break;
        }
        case 5:{ // rocker with a tiny sailing boat
            V pin={0,-10,1};float tilt=.36f*d+.16f*spring(.49f);
            k.bead({0,-6,0},4.5f,wood);
            k.oval(pin,{14,4.4f,6},blue,tilt);
            k.link(pin,pin+rotateZ({0,-16,0},tilt),.91f,wood);
            k.oval(pin+rotateZ({4,-9,0},tilt),{4.24f,7.4f,1.9f},pearl,tilt-.34f);break;
        }
        case 6:{ // plunger makes a silk bud hop, under gravity
            float z=std::clamp((t-.505f)/.32f,0.f,1.f);
            k.oval({0,-7,0},{12,4.5f,8},grape);
            k.oval({0,-10+1.53f*e,0},{11,2.45f,8.3f},pearl);
            k.bead({0,-16+1.5f*e-64*z*(1-z),0},5.1f,honey);break;
        }
        case 7:{ // two-lobed folding butterfly
            k.link({0,-4,0},{0,-15,0},1.36f,moss);
            float v=.42f+.51f*e+.17f*std::sin(t*42)*u;
            for(int j:{-1,1}){
                k.oval({j*(4+6*v),-17,0},{3+3.7f*v,8,2.7f},j<0?blue:rose,j*v);
                k.oval({j*(3+4*v),-10,0},{3.9f,4.7f,2.4f},pearl,-j*.33f);
            }k.oval({0,-14,1},{2.6f,6.6f,2.3f},grape);break;
        }
        case 8:{ // colour sorter: slide three beads over an arch
            for(int j:{-1,1})k.link({11.f*j,-4,0},{11.f*j,-16,0},1.35f,wood);
            k.link({-11,-16,0},{11,-16,0},1.2f,honey);
            for(int j=-1;j<=1;++j){
                float v=step(t,.18f+.09f*(1-j),.31f+.09f*(1-j))-step(t,.53f+.07f*j,.67f+.07f*j);
                k.bead({5.8f*j+7*v-3.5f,-16,0},2.77f,j==0?rose:j<0?blue:honey);
            }break;
        }
        case 9:{ // four-pointed lantern rises and turns
            V hub={0,-12-12*u,1};
            k.link({0,-3,0},hub,2,wood);
            for(int j=0;j<4;++j){
                float r=turn+j*tau/4;
                k.oval(hub+rotateZ({0,-5,0},r),{3.43f,5.2f,3},honey,r);
            }
            k.bead(hub+V{0,0,2},4.8f,pearl,Glow);break;
        }
        }
    }
};

inline void play(Play& v){
    if(v.w<=0)return;
    auto& p=v.b;
    const bool zy=v.actor,pair=v.id>=80;
    float t=v.u,w=v.w,dir=zy?-1.f:1.f;
    Score score{(v.id-60)%10,playGroup(v.id),t};
    const float a=score.press(v.actor),ahead=score.press(v.actor,.045f),after=score.press(v.actor,-.036f);
    const float partner=pair?score.press(!v.actor,-.055f):0;
    const float prep=gate(t,.03f,.15f,.77f,.945f),finish=bump(t,.725f,.846f,.986f);
    const float rock=score.dial(),wind=std::sin(17*t)*prep;
    const float cx=pair?(v.s.pet[0].x+v.s.pet[1].x)*.5f:v.x+dir*31;
    const V base={cx,v.y,v.z+25};
    if(v.mesh&&(!zy||!pair)){
        Maker kit{*v.mesh,base,w};
        score.draw(kit);
    }
    float look=0,tilt=0,bow=0,smile=0,reply=0,blink=0;
    switch(score.kind){
    case 0:bow=.13f*a;tilt=.077f*(after-ahead);reply=.73f*finish;smile=after;break;
    case 1:look=std::sin(tau*t*1.4f);tilt=.15f*look;reply=.57f*rock;smile=finish;break;
    case 2:look=.79f*std::cos(tau*t*1.33f);bow=.17f*a;tilt=-.17f*look;blink=finish;break;
    case 3:look=-1+1.72f*prep;bow=.16f*(1-prep);smile=.72f*finish;reply=.75f*after;break;
    case 4:look=after-.4f;tilt=.19f*wind;bow=.22f*after;smile=finish;reply=.78f*wind;break;
    case 5:tilt=.24f*rock;look=-.4f+rock;reply=-.74f*rock;blink=finish;break;
    case 6:look=1.6f*bump(t,.49f,.654f,.859f)-.59f;bow=.23f*after;reply=finish;smile=finish;break;
    case 7:look=.74f*wind;tilt=.11f*std::sin(32*t)*prep;smile=.54f*after;reply=-.81f*wind;break;
    case 8:tilt=.147f*wind;look=-.77f;bow=.14f*after;reply=ahead-after;blink=finish;break;
    case 9:look=prep-.3f;tilt=-.13f*rock;bow=.14f*finish;reply=.81f*prep;smile=finish;break;
    }
    // The control is a contact constraint, not the character's whole
    // performance. Keep legs and pivots planted while the crown reacts.
    const float recoil=score.spring(.516f),puff=bump(t,.47f,.61f,.78f);
    float crouch=0,peek=0,twist=0,joy=0;
    switch(score.kind){
    case 0: // lean into a chord, then listen to the resonating last tongue
        crouch=.092f*after;twist=.21f*(ahead-after);
        peek=zy?.16f*std::sin(22*t)*prep:.26f*finish;joy=finish;break;
    case 1: // follow a single passenger up and around
        twist=.39f*std::sin(tau*t)*prep;peek=.16f*std::cos(tau*t)*prep;
        crouch=.099f*std::cos(tau*t)*prep;
        if(zy)p.tapRight+=.66f*finish;
        break;
    case 2: // hide low, then swerve after the other fish
        crouch=(zy?.129f:.075f)*puff;peek=.21f*std::sin(11*t)*prep;
        twist=.47f*std::sin(11*t-.53f)*prep;
        if(zy)p.mouth+=.72f*puff;
        break;
    case 3: // uncoil with the sprout, then smell it
        crouch=.10f*bump(t,.10f,.22f,.34f)-.088f*puff+.05f*finish;
        peek=.14f*prep;twist=.23f*finish;joy=finish;break;
    case 4: // delayed startle after the second cap springs out
        crouch=.085f*a-.12f*bump(t,.624f,.713f,.806f);
        twist=-.4f*bump(t,.64f,.745f,.89f);peek=.19f*finish;
        p.eyeWide+=.24f*bump(t,.64f,.72f,.84f);break;
    case 5: // counterweight the heel of the boat
        crouch=.063f*std::abs(rock);peek=-.16f*rock;twist=-.28f*rock;
        if(zy)p.tapRight+=.79f*std::max(0.f,-rock);
        break;
    case 6: // press down then follow the bud's ballistic apex
        crouch=.072f*a-.113f*puff;peek=.097f*recoil;twist=-.29f*puff;
        if(zy)p.mouth+=.81f*puff;
        break;
    case 7: // wing tips mirrored in the crown and the free fold
        peek=.21f*wind;twist=.19f*std::sin(32*t)*prep;
        crouch=(zy?.071f:.043f)*std::cos(24*t)*prep;joy=.83f*finish;break;
    case 8: // count to three, stop and check the far bead
        twist=.44f*wind;peek=-.19f*after;crouch=.063f*after;
        p.eyeWide+=.14f*finish;break;
    case 9: // lift and bow with the lit flower
        peek=.27f*(1-2*t)*prep;twist=.44f*bump(t,.48f,.67f,.84f);crouch=-.086f*prep+.115f*finish;
        joy=.82f*puff;break;
    }
    float checkIn=pair?bump(t,zy?.698f:.741f,zy?.81f:.842f,.957f):0;
    p.stretch-=w*crouch;p.roll+=dir*w*peek;p.yaw+=dir*w*(twist+.28f*checkIn);
    p.gazeX+=dir*.37f*checkIn;p.gazeY+=.35f*checkIn;
    if(zy){p.lag+=.17f*(after-ahead);p.bend+=.052f*dir*puff;}
    smile=std::max(smile,joy);
    // Eyes move to the key before the weight crosses it, then follow the other player.
    p.gazeX+=w*dir*(.56f*prep+.24f*partner);
    p.gazeY+=w*std::clamp(.76f*look-.42f*ahead+.57f*partner,-1.f,1.f);
    p.yaw+=dir*w*(.42f*prep+.12f*partner);
    p.pitch+=w*(.13f*look-bow);
    p.roll+=dir*w*(tilt-.079f*after);
    p.bend+=dir*w*(zy?.108f:.059f)*ahead;
    p.stretch+=w*((zy?-.099f:-.056f)*a+.042f*after+.043f*partner);
    p.eyeOpen*=1-.82f*w*std::max(smile,blink);p.curl+=w*(blink-smile);
    p.stretch=std::clamp(p.stretch,-.21f,.182f);
    p.gazeX=std::clamp(p.gazeX,-1.f,1.f);p.gazeY=std::clamp(p.gazeY,-1.f,1.f);
    if(zy){
        p.tapLeft+=w*(.73f*ahead-.88f*a);
        p.tapRight+=w*(.69f*reply-.38f*partner);
        p.lag+=w*.36f*(after-ahead);
        p.rub-=.58f*a*w;p.dab+=.53f*a*w;
        p.tuck+=.095f*finish;
    }else{
        // Invert the shader's elastic transform. This is the resident orb.
        V key=base+score.key(0)*w;
        key.y-=6.8f+5.3f*(1-a)+.72f*reply;
        key.x-=3*partner;
        float grip=gate(t,.038f,.171f,.792f,.944f)*w;
        v.hand.x+=grip*(2*(key.x-v.x)/v.h-.52f*p.sway-p.bend-v.hand.x);
        v.hand.y+=grip*(2*(v.y-.5f*v.h-key.y)/v.h-2*p.lift-1.25f*p.stretch-v.hand.y);
        v.hand.z+=grip*(2*(key.z-v.z)/v.h-v.hand.z);
        p.orbPulse+=.16f*a*w;
    }
}
}
}

namespace prune::world {
inline void scoreKeys(Play& v){
    if(v.id>=60)carpet::play(v);
    else if(v.id>=40)nestDuo(v);
    else if(v.actor)zySolo(v);
    else pruneSolo(v);
}
inline void playScore(Play& v){
    if(v.w<=0)return;
    // Only the live key emits geometry. The adjacent keys use the same world
    // anchor, so moving the house never contaminates the follow-through.
    auto sample=[&](float dt){
        float u=std::clamp(v.u+dt/6.f,0.f,1.f);
        auto b=v.b;auto h=v.hand;
        Play key{v.s,v.actor,v.id,u,sculpt::gate(u,0,.13f,.87f,1),v.h,v.x,v.y,v.z,b,h,nullptr};
        scoreKeys(key);
        return b;
    };
    auto earlier=sample(v.actor?-.102f:-.074f),later=sample(.085f);
    scoreKeys(v);
    detail::phrase(v.b,earlier,later,v.actor,v.w);
}
}
