#pragma once
#include "life.h"
#include "life_props.h"

namespace prune::life::toy {
using sculpt::V;
using sculpt::step;
using sculpt::bump;
using sculpt::gate;
using sculpt::pi;
inline float duration(int id){
    constexpr float length[]={4.8f,4.7f,4.6f,4.4f,5.2f,5.f,5.8f,4.3f,5.6f,4.7f,
                              4.3f,4.35f,4.9f,5.2f,4.6f,4.4f,4.7f,5.1f,5.f,4.95f};
    return id>=0&&id<20?length[id]:1.f;
}
inline float arc(float u,float start,float end){
    const float t=std::clamp((u-start)/(end-start),0.f,1.f);
    return 4*t*(1-t);
}
inline float tail(float u,float start,float freq,float drag){
    float dt=std::max(0.f,u-start);
    return std::sin(freq*dt)*std::exp(-drag*dt)*(1-step(u,.91f,1));
}
inline float glide(float t){return t*(2-t);}
inline V angles(const Possession& p){return {p.tilt,p.turn,p.bank};}
inline void settle(Possession& p) {
    const auto c=lifePropContact(p.item,p.age,p.u);
    auto grip=sculpt::rotate(c.grip,angles(p));
    p.x+=(p.anchorX-p.direction*grip.x*.01f*p.size-p.x)*p.grip;
    p.above=std::max(0.f,p.above+(p.floor-p.anchorY+(grip.y-c.bottom.y)*.01f*p.size-p.above)*p.grip);
    p.y=p.floor-p.above-.01f*c.bottom.y*p.size;
}
// Local angles, table height and handle socket are animated together.
// Keep shape at full scale when passing behind the owner or returning.
inline void place(Possession& p,Context w,const Exchange& link,float u){
    const int id=p.item,home=p.home;
    const bool solo=link.goal==Use;
    const auto stage=link.step;
    const auto& start=w[home].pos;
    float H=float(start.height()),other=float(w[1-home].pos.height());
    float h=solo?H:std::min(H,other);
    float unit=w.pair()?std::max(H,other):H;
    p.floor=start.floorY()+.5f*H;
    p.size=h*(id==5||id==11?.53f:id==9||id==19||id==4?.56f:.50f);
    if(!p.direction){
        int d=w.side(home);
        if(solo){
            if(!w.pair())d=start.x()>(start.minX()+start.maxX())/2?-1:1;
            else if(w.distance()<w.gap()+p.size*2)d=-d;
            if((d>0?start.maxX()-start.x():start.x()-start.minX())<.80f*H)d=-d;
        }
        p.direction=d;
    }
    int sign=p.direction;
    const int returning=stage==Returning;
    const bool passing=returning||stage==Give;
    const bool play=stage==Using;
    const int player=solo?home:1-home;
    const float lane=std::max(0.f,float(w.distance())-.39f*w.p.pos.height()-.57f*w.z.pos.height());
    auto dock=[&](int who){
        const auto& a=w[who].pos;
        int d=who==home?sign:-sign;
        const float radius=(who?.55f:.364f)*a.height();
        return a.x()+d*(radius+.255f*p.size);
    };
    const float left=dock(home),right=solo?left:dock(1-home);
    const float run=std::clamp((u-.30f)/.42f,0.f,1.f);
    const bool tossed=id==2||id==13||id==14||id==15||id==17;
    float travel=tossed?run:glide(run)*step(u,.255f,.37f);
    float a=passing?(returning?1-travel:travel):play&&!solo?1:0;
    p.owner=a<=.001f?home:a>=.999f?1-home:-1;
    p.x=left+(right-left)*a;
    p.depth=32.f*h/unit;p.above=0;p.turn=p.bank=p.tilt=p.grip=0;
    p.anchorX=p.x;p.anchorY=p.floor;
    float emerge=stage==Open?step(u,.17f,.82f):stage==Pack?1-step(u,.21f,.82f):1;
    if(stage==Open||stage==Pack){
        p.x=start.x()+(left-start.x())*emerge;
        p.depth=(-80+112*step(emerge,.35f,1))*H/unit;
        p.above=(1-emerge)*.23f*H+.064f*h*arc(emerge,.46f,.89f);
        p.bank=-.26f*std::sin(pi*emerge);
        p.turn=-.82f*(1-emerge);
    }
    p.present=emerge>.022f;
    if(passing){
        if(tossed){
            const float jump=id==13?.48f:id==2?.16f:.30f;
            p.above=jump*h*arc(run,0,1)+h*jump*.10f*arc(u,.72f,.846f);
            p.turn=.63f*std::sin(pi*run)*(returning?-1:1);
            p.bank=(id==2?0:.43f)*std::sin(run*2*pi);
        }else{
            p.bank=(returning?-1:1)*(.082f*tail(u,.30f,41,14)-.052f*tail(u,.72f,39,15));
            p.turn=.24f*std::sin(pi*travel);
        }
    }
    // Rolling yarn rotates by distance along the floor, even on the way out.
    if(id==2)p.bank=sign*(p.x-left)/(.402f*p.size);
    if(play){
        const auto& body=w[player].pos;
        const float size=float(body.height());
        const int d=player==home?sign:-sign;
        const float r=player?.54f:.355f;
        const float span=solo?.68f*h:std::clamp(lane-.26f*h,.20f*h,1.12f*h);
        const float hold=gate(u,.08f,.30f,.78f,.95f);
        const float hit=bump(u,.425f,.505f,.595f)+.72f*bump(u,.59f,.66f,.785f);
        const float recoil=tail(u,.51f,42,8)+.64f*tail(u,.66f,45,10);
        auto lift=[&](float at,float up,float grip){
            p.anchorX=body.x()+d*at*size;
            p.anchorY=p.floor-up*size;
            p.grip=grip;
            p.depth+=(55*size/unit-p.depth)*grip;
        };
        auto push=[&](float distance){p.x+=d*span*distance;};
        auto roll=[&](float angle){p.bank+=angle*d*sign;};
        switch(id){
        case 0: // A breath, a stronger second breath, then a freewheeling rotor.
            if(link.goal==Help){
                float tryTurn=bump(u,.28f,.35f,.48f);
                float corrected=link.tryingAgain?-.30f:.15f;
                float pin=float(w.p.pos.x())+w.side(0)*.55f*w.p.pos.height();
                p.anchorX=pin;
                p.anchorY=p.floor-h*(.27f+.038f*hit);
                p.grip=hold;
                p.bank=corrected*hold+.07f*tryTurn;
                p.turn=.084f*tryTurn;
                // A stuck rotor rocks only a few degrees on the first puff.
                // A freed rotor accelerates then coasts to a whole revolution.
                p.rotor=link.mended&&u>=.48f?.448f+.548f*step(u,.48f,.995f):
                    .448f+.025f*(tryTurn+(link.mended?0:.72f*hit));
                p.depth+=(52-p.depth)*hold;
                break;
            }
            lift(r+.033f,.223f+.017f*hit,hold);
            roll((.48f+.32f*d*sign)*hold+.14f*hit+.12f*recoil);p.turn=.22f*recoil;
            break;
        case 1: // Let the sail fill and coast to the waiting partner.
            push(.87f*gate(u,.33f,.68f,.72f,.97f));
            roll(.10f*tail(u,.44f,34,6)-.12f*tail(u,.71f,31,9));
            p.turn=-.42f*gate(u,.65f,.78f,.87f,.97f);break;
        case 2:{ // Bat the ball away. The partner (or the tensioned tail) sends it back.
            float away=glide(std::clamp((u-.32f)/.295f,0.f,1.f));
            float back=glide(std::clamp((u-.625f)/.295f,0.f,1.f));
            float dist=span*(away-back);
            p.x+=d*dist;roll(dist/(.402f*p.size));
            p.above=.073f*h*arc(u,.32f,.455f)+.044f*h*arc(u,.625f,.73f);
            break;}
        case 3: // Swing on the ring; the heavier clapper lags behind.
            lift(r,.51f+.056f*hit,hold);roll(.52f*std::sin(30*(u-.23f))*hold+.22f*recoil);
            break;
        case 4:
            lift(r-.018f,.138f,hold);p.tilt=.30f*hold;
            p.turn=.31f*hold*std::sin((u-.51f)*10);roll(.105f*hit);break;
        case 5:{ // Bring the lens to one eye, refocus and offer a peek.
            float look=gate(u,.15f,.37f,.56f,.79f);
            lift(r-.14f*look,.26f+.075f*look,hold);
            p.turn=-.32f*hit;roll(-.21f*hold+.14f*recoil);break;}
        case 6:
            // Nudge the glass and steady its base. Gravity keeps the sand level.
            roll(.143f*recoil);p.turn=.55f*gate(u,.15f,.38f,.72f,.96f);break;
        case 7:
            p.turn=.87f*bump(u,.08f,.275f,.46f)-.18f*hit;
            push(.12f*hit);roll(-.08f*recoil);break;
        case 8:{ // The spindle precesses, falls onto its rim and is righted.
            float spin=gate(u,.28f,.42f,.69f,.86f),fall=gate(u,.715f,.83f,.895f,.981f);
            float wobble=spin*(.042f+.21f*step(u,.56f,.78f));
            roll(std::sin(50*u)*wobble+1.24f*fall+.13f*tail(u,.83f,70,15));
            p.tilt=std::cos(50*u)*wobble;
            push(.43f*spin+.53f*fall);break;}
        case 9:
            p.turn=-.45f*hold+.25f*hit;roll(.07f*tail(u,.565f,29,12));break;
        case 10:
            roll(-.05f*recoil);p.tilt=.101f*hit;break;
        case 11: // Hinge about the handle, cushioning both impacts at the head.
            lift(r,.26f-.128f*hit,hold);
            roll((.32f-.54f*d*sign)*hold+1.34f*hit-.22f*recoil);
            break;
        case 12:
            p.turn=-.58f*gate(u,.41f,.63f,.75f,.96f);roll(.085f*tail(u,.58f,33,12));break;
        case 13:{
            float flight=std::clamp((u-.315f)/.50f,0.f,1.f);
            push(.91f*std::sin(pi*flight));
            p.above=h*(.72f*arc(flight,0,1)+.065f*arc(u,.815f,.914f));
            p.turn=.96f*std::sin(pi*flight);roll(.39f*std::sin(-2*pi*flight));break;}
        case 14:
            lift(r,.235f+.063f*hit,hold);p.turn=.85f*hold*std::sin((u-.24f)*27);
            roll(.62f*hold*std::cos((u-.24f)*27));break;
        case 15:
            p.above=h*(.46f*arc(u,.325f,.66f)+.123f*arc(u,.66f,.837f)+.023f*arc(u,.837f,.917f));
            roll(2*pi*step(u,.29f,.695f));p.turn=.65f*hit;break;
        case 16:
            roll(.21f*recoil+.15f*bump(u,.4f,.49f,.58f));
            push(.16f*gate(u,.45f,.58f,.74f,.89f));break;
        case 17:
            lift(r+.016f,.149f+.041f*hit,hold);roll(-.20f*hold+.13f*hit);
            p.turn=-.42f*gate(u,.545f,.655f,.758f,.89f);break;
        case 18:
            push(.44f*gate(u,.18f,.465f,.79f,.94f));p.turn=.55f*hold;
            roll(.08f*tail(u,.485f,31,11));break;
        case 19:
            push(.14f*gate(u,.48f,.60f,.76f,.96f));roll(.103f*tail(u,.553f,41,9));
            break;
        }
    }
    settle(p);
    p.x=std::clamp(p.x,start.minX()-.083f*H,start.maxX()+.083f*H);
}
} // namespace prune::life::toy

