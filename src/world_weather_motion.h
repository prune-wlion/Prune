#pragma once
#include "world_weather.h"
#include "orbit.h"
#include "world_weather_detail.h"

namespace prune::world::pane {
// The pane is outside the walkable volume. Nothing is caught through glass.
// Each response uses local, grounded gestures. Externally timed accents
// follow the same falling point or light as the window renderer.
constexpr float durations[]={0,6.8f,6.1f,7.5f,7.8f,8.9f,8.3f,7.7f,9.25f};
constexpr float pi=3.14159265f;
inline float ease(float f){
    f=std::clamp(f,0.f,1.f);
    return f*f*(3-2*f);
}
inline float bell(float u,float start,float peak,float end){
    return ease((u-start)/(peak-start))*ease((end-u)/(end-peak));
}
struct Response {
    float lean=0,lift=0,nod=0,look=0,pupil=0;
    float close=0,smile=0,wide=0;
    float left=0,right=0,tuck=0;
    float pulse=0,follow=0,yaw=0;
    OrbPoint hand{};
};
inline Response score(const State& s,Weather sky,int actor,bool together,bool front,float u,unsigned motif=0){
    Response r;
    const bool zy=actor!=0;
    auto beat=[&](float a,float b,float c){return bell(u,a,b,c);};
    double delay=zy?.072:.146;
    if(together&&sky==Shooting&&zy==front)delay+=.37+.46*std::max(0.,std::sin(std::floor(s.time/5.7)));
    auto cue=paneCue(s,front,delay);
    const float signal=s.weather==sky?cue.strength:0;
    const float wave=std::sin(2*pi*u);
    const float swing=std::sin(4*pi*u);
    const float trace=cue.u*signal,fall=cue.v*signal;
    const float side=s.pet[1-actor].x>s.pet[actor].x?1.f:-1.f;
    // Ball path in room coordinates, not screen space. The return to the
    // orbit passes over the fruit; the hand never tunnels through it.
    auto point=[&](float x,float y,float depth,float pulse){
        r.hand={x,y,front?depth:-depth};
        r.pulse=pulse;
    };
    if(motif)detail(motif,r,zy,u,signal,trace,fall,side,point,beat,ease);
    else if(!together&&!zy)switch(sky){
    case Rain:{ // Race a droplet down the pane, then pick up a fresh one.
        float drop=signal*ease((cue.v+.38f)/.95f);
        r.nod=-.31f*drop;r.pupil=-.48f*fall;r.lift=-.57f*drop;r.wide=.19f*signal;
        point(.55f+.51f*trace,1.04f-1.58f*drop,1.12f,.16f*drop);break;
    }
    case Wind:{ // A flag that gets ahead of the gust and trails on recovery.
        float gust=signal*(.69f+.28f*std::sin(6*pi*u));
        r.lean=-.96f*gust+.23f*swing;r.close=.48f*gust;r.lift=-.48f*gust;
        point(.78f-1.91f*gust,1.f+.26f*swing,.83f+.38f*gust,.1f*gust);break;
    }
    case Leaves:{ // Draw a floating leaf's two-sided wobble.
        float flutter=std::sin(6*pi*u+.9f);
        r.lean=.5f*flutter;r.nod=-.24f*fall;r.smile=.7f*beat(.64f,.75f,.89f);
        point(.97f*flutter+.3f*trace,.89f-.89f*u+.32f*std::cos(6*pi*u),1.09f,.07f*swing);break;
    }
    case Snow:{ // Offer the back of the green hand and inspect the empty spot.
        float cup=beat(.14f,.47f,.76f),inspect=beat(.47f,.7f,.87f);
        r.lift=.62f*cup-.5f*inspect;r.look=.36f*inspect;r.pupil=-.92f*inspect;
        r.wide=.28f*inspect;r.nod=-.58f*inspect;
        point(.44f+.35f*inspect+.21f*trace,.27f+.7f*cup,1.19f,.19f*cup);break;
    }
    case Shooting:{
        float blink=beat(.68f,.76f,.86f);
        r.lean=.71f*trace;r.lift=.55f*signal;r.wide=.35f*signal;r.close=.91f*blink;
        point(.29f+1.26f*trace,1.08f-.48f*fall-.43f*blink,.89f+.16f*blink,.23f*signal);break;
    }
    case Rainbow:{ // One continuous arch; look back for the other end.
        float arc=ease((u-.15f)/.60f),back=beat(.67f,.78f,.89f);
        r.lean=-.56f*std::cos(pi*arc)-.61f*back;r.look=.59f*r.lean;r.smile=.64f*back;
        point(-1.18f*std::cos(pi*arc),.19f+1.18f*std::sin(pi*arc),.93f,.13f*back);break;
    }
    case Fireflies:{ // Two light acknowledgements, with the second deliberately late.
        float reply=weatherCue(s,.41).strength;
        r.lean=.53f*trace;r.lift=.42f*reply;r.close=.69f*(1-reply);
        point(.84f*trace,.55f+.6f*reply-.31f*fall,1.19f,.24f*reply);break;
    }
    case Moonlight:{
        float settle=ease((u-.17f)/.4f),air=std::sin(4*pi*u+.7f);
        r.close=.91f*settle;r.nod=.19f*air;r.lift=.33f*air-.25f*settle;
        point(.89f+.21f*air,.8f-1.29f*settle+.13f*air,.83f,.055f*air);break;
    }
    default:break;
    }
    else if(!together)switch(sky){
    case Rain:{ // Alternate soft answers to the window patter.
        r.left=beat(.12f,.21f,.30f)+.72f*beat(.42f,.50f,.57f);
        r.right=.85f*beat(.22f,.32f,.43f)+beat(.57f,.69f,.81f);
        r.nod=-.43f*signal;r.lift=-.53f*(r.left+r.right);r.lean=.53f*(r.left-r.right);break;
    }
    case Wind:{
        float brace=beat(.15f,.26f,.56f)+.78f*beat(.54f,.66f,.82f);
        r.tuck=.55f*brace;r.lean=.68f*brace-.41f*signal;r.close=.81f*brace;
        r.left=-.87f*brace;r.right=.72f*signal;r.lift=.61f*beat(.73f,.82f,.93f)-.73f*brace;break;
    }
    case Leaves:{
        float pounce=beat(.43f,.54f,.63f),hide=beat(.56f,.66f,.81f);
        r.lean=.89f*trace;r.left=.82f*pounce;r.right=.93f*beat(.21f,.34f,.45f);
        r.lift=.83f*pounce-.89f*hide;r.tuck=.71f*hide;r.wide=.32f*beat(.68f,.78f,.9f);break;
    }
    case Snow:{
        float catchIt=beat(.28f,.53f,.72f),shiver=beat(.57f,.7f,.84f);
        r.left=catchIt;r.right=.93f*beat(.36f,.55f,.74f);r.pupil=-.54f*fall;
        r.lift=.78f*catchIt-.51f*shiver;r.lean=.39f*shiver*std::sin(28*pi*u);
        r.close=.79f*shiver;break;
    }
    case Shooting:{
        float chase=weatherCue(s,.34).strength;
        r.wide=.39f*signal;r.lean=.86f*trace;r.lift=.73f*signal-.46f*chase;
        r.left=.9f*chase;r.right=.68f*signal;r.pupil=.27f*signal;
        r.smile=.79f*beat(.7f,.79f,.9f);break;
    }
    case Rainbow:{
        r.left=.96f*beat(.1f,.24f,.6f);r.right=.96f*beat(.39f,.69f,.83f);
        r.lean=.74f*(r.right-r.left);r.look=.53f*r.lean;
        r.lift=.71f*beat(.28f,.48f,.7f);r.smile=.71f*beat(.51f,.61f,.73f);break;
    }
    case Fireflies:{
        float peek=beat(.12f,.29f,.42f)+beat(.51f,.69f,.81f);
        r.tuck=.79f*(1-peek);r.wide=.32f*peek;r.lift=.49f*peek-.56f*r.tuck;
        r.lean=.79f*trace;r.left=peek*std::max(0.f,-2*trace);
        r.right=peek*std::max(0.f,2*trace);break;
    }
    case Moonlight:{
        float settle=ease((u-.22f)/.46f);
        r.left=.55f*beat(.12f,.32f,.6f);r.right=.61f*beat(.19f,.46f,.71f);
        r.lean=.42f*wave;r.close=.94f*settle;r.tuck=.47f*settle;
        r.lift=-.83f*settle+.21f*swing;break;
    }
    default:break;
    }
    else switch(sky){
    case Rain:{ // The green hand conducts; the two folds supply the offbeats.
        float a=beat(.12f,.2f,.29f)+beat(.46f,.55f,.64f);
        float b=beat(.24f,.32f,.43f),c=beat(.57f,.68f,.79f);
        r.follow=beat(.29f,.42f,.54f)+.81f*beat(.71f,.81f,.94f);
        if(!zy){point(.42f,.96f-1.28f*a,1.12f,.14f*a);r.nod=-.53f*a;r.smile=.62f*c;}
        else {r.left=.95f*b;r.right=.97f*c;r.lift=-.56f*(b+c);r.lean=.58f*(b-c);}
        break;
    }
    case Wind:{
        float shove=beat(.15f,.38f,.57f),brace=beat(.28f,.49f,.69f);
        r.follow=beat(.41f,.58f,.74f);
        if(!zy){r.lean=-.91f*shove+.53f*brace;r.close=.52f*shove;point(-.91f*shove,.97f,1.08f,.18f*brace);}
        else {r.lean=side*.8f*brace;r.left=-.86f*brace;r.right=.91f*brace;r.lift=-.75f*brace;}
        break;
    }
    case Leaves:{
        float loop=beat(.23f,.37f,.53f),reply=beat(.44f,.63f,.83f);
        r.follow=zy?loop:reply;
        if(!zy){float a=2*pi*ease((u-.18f)/.36f);point(.79f*std::cos(a),.69f+.53f*std::sin(a),1.11f,.12f*loop);r.lean=.72f*loop;}
        else {r.lean=.76f*reply*std::sin(9*pi*u);r.left=.92f*beat(.44f,.57f,.68f);r.right=.92f*beat(.59f,.7f,.84f);}
        break;
    }
    case Snow:{
        float sneeze=beat(.38f,.46f,.55f),startle=beat(.46f,.55f,.67f);
        r.follow=beat(.52f,.63f,.84f);r.smile=.67f*beat(.68f,.79f,.9f);
        if(!zy){r.wide=.39f*startle;r.lean=-.8f*side*startle;r.lift=.86f*startle;point(.08f-.66f*startle,.64f+.65f*startle,1.09f,.22f*startle);}
        else {r.lift=.79f*beat(.18f,.34f,.44f)-.99f*sneeze;r.close=.97f*sneeze;r.tuck=.65f*sneeze;r.left=r.right=.75f*startle;}
        break;
    }
    case Shooting:{
        float late=paneCue(s,front,.36).strength,wish=beat(.62f,.78f,.92f);
        if(!zy){r.follow=.65f*beat(.11f,.23f,.36f);r.wide=.23f*late;r.close=.91f*wish;point(.35f+.64f*trace,1.33f-.68f*wish,.96f,.17f*late);}
        else {r.follow=beat(.28f,.39f,.51f);r.right=.86f*signal;r.close=.96f*beat(.68f,.82f,.96f);r.lift=.69f*signal-.31f*wish;}
        break;
    }
    case Rainbow:{
        float bridge=beat(.32f,.53f,.78f);
        r.follow=bridge;r.smile=.65f*beat(.55f,.72f,.89f);
        if(!zy){point(side*(1.04f*bridge-.48f),.56f+.83f*bridge,.99f,.15f*bridge);r.lean=.7f*side*bridge;}
        else {r.right=beat(.09f,.31f,.51f);r.left=.94f*bridge;r.lean=.67f*side*bridge;r.lift=.71f*bridge;}
        break;
    }
    case Fireflies:{
        float flash=weatherCue(s,.19).strength,answer=weatherCue(s,.75).strength;
        r.follow=.74f*(zy?flash:answer);
        if(!zy){point(.45f*flash,.19f+.91f*flash,1.17f,.27f*flash);r.lift=.39f*flash;}
        else {r.close=.86f*answer;r.left=.84f*answer;r.right=.7f*(1-answer);r.lean=.52f*side*flash;}
        break;
    }
    case Moonlight:{
        float settle=zy?ease((u-.27f)/.46f):ease((u-.15f)/.48f);
        r.follow=.7f*settle;r.lean=.54f*side*settle;r.close=.87f*settle;
        r.lift=-.42f*settle+.19f*std::sin(4*pi*u-(zy?.7f:0));
        if(!zy)point(-.66f,.64f-1.24f*settle,1.07f,.045f*swing);
        else {r.left=.69f*beat(.35f,.54f,.81f);r.tuck=.43f*settle;}
        break;
    }
    default:break;
    }
    // Look toward the actual pane, then turn toward the partner's actual
    // position. Unwrap the rear bearing about its initial side, not zero.
    const auto& p=s.pet[actor];const auto& q=s.pet[1-actor];
    float x=(front?216.f:238.f)-p.x,depth=(front?214.f:-214.f)-p.depth;
    float angle=std::atan2(x,depth);
    float dx=x+trace*75;
    const float yaw=angle+std::remainder(std::atan2(dx,depth)-angle,2*pi);
    const float elevation=std::atan2(p.worldY-26-(front?151.f:166.5f)-fall*(front?78.f:103.f),
                                     std::hypot(dx,depth));
    if(together&&sky==Shooting&&zy!=front){
        float call=std::max(0.f,paneCue(s,front,.49).strength-signal);
        r.follow=std::max(r.follow,call*.93f);r.wide+=.19f*call;
    }
    const float face=std::atan2(q.x-p.x,q.depth-p.depth);
    const float turn=ease((u-.03f)/.18f)*ease((.98f-u)/.18f);
    r.yaw=turn*(yaw+std::remainder(face-yaw,2*pi)*r.follow*(front?.67f:1.f));
    // The shader applies pitch after yaw. The same positive pitch would
    // lower a rear-facing head and lift a front-facing one.
    r.nod=(.37f*elevation+.21f*r.nod)*(1-.83f*r.follow)*std::cos(r.yaw);
    r.look=std::clamp((r.look+.71f*trace)*std::cos(r.yaw)+.71f*side*r.follow,-1.f,1.f);
    r.pupil=std::clamp(.68f-.51f*fall+r.pupil-.69f*r.follow,-1.f,1.f);
    if(!zy){
        const float z2=1.53f-r.hand.x*r.hand.x-r.hand.y*r.hand.y;
        if(z2>r.hand.z*r.hand.z)r.hand.z=(front?1:-1)*std::sqrt(z2);
    }
    return r;
}
} // namespace prune::world::pane
