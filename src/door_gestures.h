#pragma once
#include "motion.h"
#include "orbit.h"
#include <algorithm>
#include <cmath>

namespace prune::world {
inline constexpr int doorCount=45;
inline int doorGroup(int id){return id<15?id/5:(id-15)/10;}
inline int doorSlot(int group,int k){return k<5?group*5+k:15+10*group+k-5;}
inline bool zyFirst(int id){return id==11||id==14||(id>=35&&id%2);}
// All 45 visits are supported from *inside* the doorway. The leaf is
// behind the visitors. Its angle and its lower edge are never supports.
struct DoorPose {
    Pose pose{};
    OrbPoint hand{};
    float reach=0,depth=0,height=0,center=0,above=0;
    bool onJamb=false;
};
// Pointer coordinates are relative to the centre of the opening, in door
// heights. A glance blends over any visit without releasing its support.
struct PeekLook {
    float attention=0,up=0,away=0,startle=0;
    bool noticed=false;
    void sample(float age,float distance,float y,float dt){
        float alpha=1-std::exp(-12.f*dt);
        float goal=(age>.88f&&age<6.15f)?std::clamp((1.85f-distance)/1.16f,0.f,1.f):0.f;
        if(!noticed&&goal>.42f){noticed=true;startle=1;}
        attention+=(goal-attention)*alpha;
        up+=(std::clamp(y,-1.f,1.f)*goal-up)*alpha;
        away+=((noticed&&goal<.08f?1.f:0.f)-away)*alpha;
        startle=std::max(0.f,startle-dt*1.41f);
    }
    void play(DoorPose& key,int i,float out)const{
        auto& b=key.pose;
        float w=key.reach,look=attention*w,back=away*w;
        const float shy=std::sin(startle*3.141593f)*look;
        b.gazeX+=(out-b.gazeX)*look*.82f;
        b.gazeX+=(-out-b.gazeX)*back*.84f;
        b.gazeY+=w*up*.78f-b.gazeY*.7f*look;
        b.pitch+=.19f*up*w;b.yaw-=out*.94f*back;
        b.eyeWide+=.32f*look;b.eyeOpen*=1-.58f*shy;
        if(i){
            key.center-=key.height*(.26f*shy+.095f*back);
            b.bend+=out*(.042f*look-.089f*shy);
            b.lag+=.48f*shy;b.tuck+=.075f*shy;
            (out>0?b.tapRight:b.tapLeft)+=.4f*(look-shy);
        }else{
            key.hand.x+=(out*1.27f-key.hand.x)*look;
            key.hand.y+=(.36f-key.hand.y)*look+.39f*up*w;
            key.hand.z+=(.74f-key.hand.z)*look;
            b.orbPulse+=.18f*look;
            b.roll+=out*.19f*back;
        }
    }
};
inline DoorPose doorPose(int id,int actor,float u,float out=1){
    DoorPose r;
    if(id<0||id>=doorCount||!std::isfinite(u)||u<0||u>1||actor<0||actor>1||
       (doorGroup(id)!=2&&doorGroup(id)!=actor))return r;
    const bool zy=actor!=0,pair=doorGroup(id)==2;
    auto& b=r.pose;
    auto ease=[](float t,float a,float b){float q=std::clamp((t-a)/(b-a),0.f,1.f);return q*q*(3-2*q);};
    auto hold=[&](float a,float c,float d,float e){return ease(u,a,c)*(1-ease(u,d,e));};
    auto beat=[&](float a,float t,float c){return hold(a,t,t,c);};
    auto blink=[&](float t){return beat(t-.023f,t,t+.035f);};
    bool lead=!pair||zy==zyFirst(id);
    float delay=lead?0:.113f;
    float reach=hold(.012f+delay,.216f+delay,.771f+(lead?.06f:0),.911f+(lead?.083f:0));
    float look=0,vertical=0,lean=0,press=0,lids=0,curl=0,touch=0;
    float hx=.43f,hy=.99f,hz=.69f;
    const float a=beat(.18f,.295f,.425f),m=beat(.338f,.478f,.606f),
        c=beat(.50f,.644f,.777f),end=beat(.693f,.765f,.85f);
    const float wave=std::sin(28*u)*hold(.23f,.33f,.62f,.764f);
    switch(id){
    case 0:{ // Peep cautiously, let the hand scout first.
        reach*=1-.34f*beat(.29f,.393f,.53f);
        look=beat(.16f,.32f,.43f)-.62f*beat(.47f,.61f,.74f);
        vertical=-beat(.31f,.43f,.57f);hx+=.78f*beat(.07f,.27f,.57f);
        lean=beat(.44f,.65f,.83f);lids=blink(.72f);break;
    }
    case 1:{ // Follow the orb drawing a little loop.
        float t=ease(u,.24f,.73f)*6.283185f;
        hx=.87f+.43f*std::sin(t);hy=.76f+.48f*std::cos(t);
        look=.75f*std::sin(t);vertical=.83f*std::cos(t);lean=.65f*std::sin(t-.4f);
        lids=blink(.78f);break;
    }
    case 2:{ // Two low nods, soft smile.
        float v=beat(.21f,.303f,.413f)+.8f*beat(.462f,.548f,.66f);
        press=v;lean=-.63f*v;vertical=-v;hy-=.37f*v;
        lids=hold(.24f,.29f,.57f,.68f);curl=-lids;hx+=.48f*lids;break;
    }
    case 3:{ // Look down the drop, recoil, look again.
        float dip=hold(.16f,.31f,.37f,.45f)+.74f*hold(.53f,.635f,.69f,.83f);
        vertical=-dip;lean=dip;hx+=.74f*dip;hy-=1.26f*dip;
        reach*=1-.72f*beat(.37f,.468f,.65f);b.eyeWide+=.21f*beat(.35f,.43f,.54f);
        lids=blink(.51f);break;
    }
    case 4:{ // Orb as a sleepy visor.
        float v=hold(.23f,.35f,.59f,.75f);
        hx+=.33f*v;hy-=.44f*v;hz+=.61f*v;press=.64f*v;
        lean=-.8f*v;lids=.96f*v;curl=v;vertical=beat(.63f,.74f,.82f);break;
    }
    case 5:{ // Trace something overhead, near fold raised.
        vertical=hold(.17f,.32f,.52f,.72f);look=.72f*std::sin(8.5f*u);
        touch=beat(.25f,.4f,.56f)+beat(.5f,.61f,.72f);
        lean=.67f*vertical;lids=blink(.59f);break;
    }
    case 6:{ // Tip a cheek against the inside jamb.
        float rest=hold(.26f,.4f,.61f,.76f);
        lean=-rest;press=.65f*rest;look=-.71f*rest;touch=-rest;
        lids=rest;curl=rest;reach*=1-.22f*rest;break;
    }
    case 7:{ // A silent yawn with a settling skirt.
        float v=beat(.256f,.49f,.695f);
        b.mouth=.88f*v;vertical=.74f*v;press=-.58f*v+.89f*beat(.5f,.65f,.75f);
        lids=hold(.32f,.4f,.57f,.68f);curl=lids;lean=.52f*std::sin(11*u);break;
    }
    case 8:{ // Peek, nearly hide, cautiously push out again.
        reach*=1-.89f*hold(.26f,.36f,.445f,.615f);
        look=beat(.14f,.23f,.35f)-.65f*beat(.43f,.59f,.78f);
        lean=beat(.5f,.68f,.82f);b.eyeWide+=.21f*reach;touch=-look;break;
    }
    case 9:{ // Three increasingly small fingertip waves.
        touch=beat(.19f,.267f,.342f)+.86f*beat(.361f,.434f,.5f)+.61f*beat(.52f,.59f,.676f);
        press=.51f*touch;lean=touch;lids=hold(.49f,.56f,.655f,.74f);curl=-lids;break;
    }
    case 10:{ // Prune looks up. zy answers from its inside grip.
        float a=beat(.25f,.38f,.48f),c=beat(.435f,.55f,.7f);
        vertical=zy?-c:a;lean=zy?c:a;press=zy?.4f*c:.69f*a;
        hx+=.38f*a;touch=c;lids=blink(zy?.66f:.51f);break;
    }
    case 11:{ // Follow a dangling arm, then let the hand reply.
        float a=beat(.18f,.31f,.43f),q=beat(.38f,.54f,.73f);
        touch=a;vertical=zy?-q:a;hx+=.96f*q;hy-=.4f*q;
        lean=zy?-q:a;press=zy?.53f*a:.62f*q;lids=blink(zy?.61f:.373f);break;
    }
    case 12:{ // Hide in turn, eventually look together.
        float v=zy?beat(.45f,.528f,.64f):beat(.205f,.33f,.48f);
        reach*=1-.89f*v;lean=.9f*beat(.55f,.7f,.8f);
        vertical=(zy?-1:1)*beat(.54f,.695f,.82f);lids=blink(.737f);break;
    }
    case 13:{ // A contagious drowsy nod.
        float v=zy?hold(.39f,.49f,.666f,.766f):hold(.195f,.355f,.548f,.703f);
        lids=v;curl=v;press=v;lean=-.84f*v;vertical=-.77f*v;
        hy-=.6f*v;touch=-v;break;
    }
    case 14:{ // zy spies something, both duck then grin.
        float v=zy?beat(.28f,.4f,.558f):beat(.348f,.47f,.62f);
        b.eyeWide+=.24f*beat(.23f,.331f,.438f);
        press=v;reach*=1-.53f*v;lean=-v;look=.78f*(1-v);
        lids=hold(.56f,.65f,.729f,.81f);curl=-lids;touch=v;hx+=.61f*lids;break;
    }
    case 15: hx+=.84f*a;hy-=.83f*m;look=a;vertical=-m;lean=.7f*m;lids=blink(.67f);break;
    case 16: hy-=.27f*wave;hx+=.5f*m;press=.78f*a+.4f*c;vertical=wave;lean=-c;break;
    case 17: hz+=.48f*m;hx+=.51f*c;look=-a+c;reach*=1-.58f*m;lids=c;curl=-c;break;
    case 18: look=wave;lean=.7f*wave;hy-=.83f*c;press=c;lids=blink(.343f)+blink(.68f);break;
    case 19: hx+=.56f*wave;hy-=.44f*(a+c);vertical=-a+c;lids=m;curl=m;lean=-a;break;
    case 20: hx+=a;hy-=a;look=-m;lean=m;reach*=1-.67f*c;b.eyeWide+=.32f*end;break;
    case 21: hx-=.58f*m;hy-=.96f*m;press=m;lids=.87f*m;curl=-m;vertical=c;lean=-end;break;
    case 22: hx+=.46f*a+.7f*c;hz+=.32f*wave;look=.8f*c;lean=a-c;vertical=m;press=end;break;
    case 23: hy-=.99f*(a+.64f*c);hx+=.62f*m;vertical=-a;lean=-c;lids=.83f*c;curl=c;break;
    case 24: hx+=.32f*a+.63f*m+.93f*c;hy-=.6f*c;reach*=1-.52f*a-.25f*m;lean=c;lids=end;curl=-end;break;
    case 25: touch=a-c;lean=m;vertical=-c;press=.62f*wave;b.mouth=.67f*c;break;
    case 26: touch=-a+.74f*m;look=-m;reach*=1-.53f*c;lean=-end;lids=blink(.71f);break;
    case 27: press=.87f*a-.41f*m;touch=wave;vertical=m;lean=-c;lids=c;curl=-c;break;
    case 28: touch=.79f*c;lean=a-m;look=m-a;vertical=-m;press=c;b.eyeWide+=.28f*end;break;
    case 29: touch=-m;press=.54f*c;lean=-.75f*m;vertical=wave;look=-a;lids=.51f*c;break;
    case 30: touch=a+.66f*c;vertical=-a;lean=-.7f*wave;b.mouth=.74f*m;reach*=1-.43f*end;break;
    case 31: press=-.5f*a+.95f*m;vertical=a-m;touch=-m;lean=c;lids=m;curl=m;break;
    case 32: touch=wave;lean=wave*.44f;press=.7f*std::abs(wave);look=c;vertical=-c;lids=end;curl=-end;break;
    case 33: look=-a+c;vertical=.81f*wave;reach*=1-.45f*(a+c);touch=m;lean=-m;break;
    case 34: touch=-a+c;b.mouth=.82f*a;lean=-.8f*c;press=m;lids=.76f*m;curl=-m;break;
    case 35: touch=a;hy-=.8f*m;vertical=zy?-a:m;lean=zy?a:-c;press=zy?c:m;break;
    case 36: look=zy?-m:a;vertical=zy?-c:a;reach*=1-.55f*(zy?c:m);hx+=.54f*a;touch=end;break;
    case 37: touch=wave;hy-=.52f*c;lean=zy?wave:-.52f*wave;press=zy?a:c;lids=end;curl=-end;break;
    case 38: hx+=.6f*a;hy-=.65f*a;vertical=zy?-m:-a;lean=zy?c:a;touch=m;lids=zy?end:c;curl=lids;break;
    case 39: press=zy?a-m:m-c;vertical=zy?m:-m;touch=c;hx-=.4f*m;look=zy?c:-c;break;
    case 40: hx+=.7f*c;look=zy?-m:-a;lean=zy?-c:m;reach*=1-.64f*(zy?m:a);touch=c;lids=blink(.73f);break;
    case 41: vertical=zy?-wave:wave;lean=zy?m:-a;hy-=.42f*wave;touch=a+c;lids=zy?end:c;curl=-lids;break;
    case 42: hx+=.82f*a;vertical=zy?-m:c;touch=-m;press=zy?m:c;lids=zy?c:end;curl=-lids;break;
    case 43: touch=-a;hy-=.8f*c;lean=zy?-a:-m;look=zy?m:c;vertical=-c;reach*=1-.33f*(zy?c:end);break;
    case 44: touch=m+.61f*end;hx+=.73f*wave;press=zy?c:a;lean=zy?c-m:a-c;lids=zy?end:c;curl=-lids;break;
    }
    float w=r.reach=reach;
    // Tiny inertia after the jamb takes the weight. Keep the centre of mass inside.
    float load=beat(.16f+delay,.226f+delay,.34f+delay)-.36f*beat(.29f+delay,.36f+delay,.43f+delay);
    press+=.19f*load;lean-=.12f*load;
    b.eyeWide+=.055f*load*w;
    hy-=.105f*load;
    r.onJamb=zy;
    // Units are fractions of aperture height. Front and upper visitors
    // occupy disjoint bands. The COM never crosses the interior support.
    r.height=pair?(zy?.334f:.477f):.708f;
    r.center=r.height*(-1.08f+(zy?1.025f:1.013f)*w);
    r.above=r.onJamb?(pair?.762f:.537f):r.height*.5f;
    r.depth=r.onJamb?.14f:.28f;
    b.yaw=out*(.734f+.196f*look)*w;b.pitch=vertical*.245f*w;
    b.gazeX=out*(.38f+.57f*look)*w;b.gazeY=.92f*vertical*w;
    b.roll=-out*(.30f+.185f*lean)*w;
    b.bend=out*(.095f+.056f*lean)*w;
    b.stretch=-press*(zy?.124f:.083f)*w;
    b.eyeOpen=1-.943f*lids*w;b.curl=curl*w;
    if(zy){
        b.lag=(.32f*press-.21f*touch)*w;
        b.rub=out*touch*.68f*w;b.dab=.31f*std::abs(touch)*w;
        (out>0?b.tapRight:b.tapLeft)=touch*.78f*w;
        (out>0?b.tapLeft:b.tapRight)=-.36f*w;
        if(r.onJamb){
            b.wallTurn=-out*(pair?1.025f:.96f);
            b.roll=out*(.51f-.13f*lean)*w;
            b.bend=out*(.058f+.04f*lean)*w;
        }
    }else{
        r.hand.x=hx*out;r.hand.y=pair?std::min(hy,.79f):hy;r.hand.z=hz;
        b.orbPulse=.07f*press;
    }
    return r;
}
}
