#include "animation_detail.h"
#include "secret.h"
#include "secret_pair.h"
#include "dust.h"
#include "octopus.h"
#include <cmath>
#include <algorithm>

namespace prune {
namespace {
constexpr float tau=6.283185307f;
float step(float t,float a,float b){
    float u=std::clamp((t-a)/(b-a),0.f,1.f);
    return u*u*(3-2*u);
}
float gate(float t,float a,float b,float c,float d){return step(t,a,b)*(1-step(t,c,d));}
float bump(float t,float a,float b,float c){return gate(t,a,b,b,c);}
float planeX(float t){return 155-102*std::cos((t-.37f)*1.86f);}
float planeY(float t){return 41+17*std::sin((t-.37f)*3.72f);}
float fireX(float t){return 161+81*std::sin(1.7f*t);}
float fireY(float t){return 53+25*std::cos(2.17f*t);}
float leafX(float t){
    return 82+141*step(t,.31f,2.43f)+22*std::sin(5*t)*(1-step(t,1.8f,2.48f))
           +43*step(t,3.4f,5.18f);
}
float magic(float t){return gate(t,1.63f,2.07f,3.54f,3.93f);}
}

// The props and the faces use the same world-space trajectories and clock.
// Positive 'toward' always means the actor's partner is on the right.
void inkPose(float t,bool little,int toward,Pose& p,bool wipe,bool orb);
static void stagePose(int id,float t,bool little,int toward,Pose& p,bool wipe,bool orb){
    if(id==11){inkPose(t,little,toward,p,wipe,orb);return;}
    if(id<5){secretPair(id,t,little,toward,p);return;}
    if(id>14||t<=0||t>=5.5f)return;
    const int dir=little?-toward:toward;
    const float here=little?223:97;
    auto hold=[&](float a,float b,float c,float d){return gate(t,a,b,c,d);};
    auto hit=[&](float a,float b,float c){return bump(t,a,b,c);};
    Pose q;
    q.yaw=.34f*toward;q.gazeX=.62f*toward;q.gazeY=little?.25f:-.24f;
    auto follow=[&](float x,float y){
        q.gazeX=dir*std::clamp((x-here)/75.f,-1.f,1.f);
        q.gazeY=std::clamp((128-y)/89.f,-1.f,1.f);
        q.yaw=.48f*q.gazeX;q.pitch=.163f*q.gazeY;
    };
    auto smile=[&](float a){
        q.eyeOpen+=(.20f-q.eyeOpen)*a;
        q.curl=-a;q.eyeWide+=.20f*a;
    };
    switch(id){
    case 5: { // Leaf drifts down, lands on the bean, is blown away.
        follow(leafX(t),21+75*step(t,.3f,2.43f)-70*step(t,3.4f,5.1f));
        float puff=hit(2.64f,3.36f,3.88f),bonk=hit(2.36f,2.54f,2.94f);
        q.stretch=little?-.094f*bonk:.078f*hit(2.05f,2.72f,3.19f)-.12f*puff;
        q.roll=little?-.084f*toward*bonk:-.17f*toward*puff;
        q.bend=little?0:toward*.056f*puff;
        smile(little?std::max(bonk,hold(3.58f,3.98f,4.42f,4.85f)):puff);
        break;
    }
    case 6: { // zy inflates a bubble, Prune reaches for it. Pop.
        float blow=hold(.42f,.99f,2.27f,2.83f),reach=hit(2.29f,3.13f,3.36f);
        float pop=hit(little?3.22f:3.12f,little?3.42f:3.31f,little?4.06f:3.94f);
        float rise=step(t,.93f,3.12f);
        follow(195-45*rise,138-90*rise);
        if(little){
            float breath=hold(.32f,.66f,1.77f,2.29f);
            q.mouth=.91f*hold(.35f,.63f,1.69f,2.01f);
            q.yaw+=(toward*.595f-q.yaw)*breath;
            q.pitch+=(.085f-q.pitch)*breath;
        }
        q.stretch=little?-.11f*blow+.106f*pop:.082f*reach-.135f*pop;
        q.bend=toward*((little?.054f*blow:.061f*reach)-.048f*pop);
        q.lift=little?0:.148f*reach;
        q.roll=toward*(.14f*pop-(little?.05f*blow:.095f*reach));
        q.eyeOpen+=.23f*reach;
        smile(std::max(pop,hold(3.89f,4.32f,4.73f,5.12f)));
        break;
    }
    case 7: { // Static jumps the narrowing gap. Different recoil frequencies.
        float close=hold(.44f,1.49f,1.82f,2.14f);
        float zap=hold(1.8f,1.97f,2.68f,3.45f);
        float jitter=std::sin(t*(little?38:42))*zap;
        float dizzy=hit(2.81f,3.4f,4.95f);
        float flinch=little?hit(2.04f,2.14f,2.39f):hit(2.46f,2.58f,2.84f);
        q.stretch=-.061f*close+.08f*zap+.035f*jitter-.085f*dizzy-.115f*flinch;
        q.bend=toward*(.061f*close-.039f*zap+.019f*jitter-.052f*flinch);
        q.sway=little?0:toward*(.116f*close-.09f*zap+.016f*jitter);
        q.roll=toward*(-.119f*close+.059f*jitter+.106f*dizzy*std::sin(9*t));
        q.lag=.35f*jitter;q.eyeOpen+=.36f*zap;q.eyeWide+=.2f*zap;
        q.lift=little?0:.095f*hit(1.81f,2.07f,2.45f);
        smile(std::max(.88f*dizzy,.94f*flinch));
        break;
    }
    case 8: { // Track the plane through the turn, duck on the near pass.
        float x=planeX(t-.075f),duck=hit(little?2.1f:3.74f,little?2.41f:4.04f,little?2.88f:4.6f);
        // They try to copy the little roll, in a staggered wave.
        float delay=little?0:.19f;
        float echo=hit(2.54f+delay,2.84f+delay,3.09f+delay)-.77f*hit(3.09f+delay,3.34f+delay,3.72f+delay);
        follow(x,planeY(t));q.roll=-.12f*q.gazeX+.25f*toward*echo;
        q.eyeOpen+=.25f*std::abs(echo);
        q.bend=.042f*q.gazeX;q.stretch=.041f-.183f*duck;
        q.lag=.36f*duck-.29f*echo;smile(duck);
        break;
    }
    case 9: { // Slow, staggered attempts to catch a wandering firefly.
        float u=t-(little?.11f:.20f);
        follow(fireX(u),fireY(u));
        float catchIt=little?hit(.48f,1.04f,1.56f)+hit(4.06f,4.59f,5.18f):hit(2.04f,2.83f,3.32f);
        q.stretch=.106f*catchIt;q.bend=.067f*q.gazeX;
        q.lift=little?0:.144f*catchIt;
        q.eyeOpen+=.18f*catchIt;q.roll=-.116f*q.gazeX;
        smile(hit(4.61f,4.93f,5.4f));
        break;
    }
    case 10: { // Wind-up, two full turns, then a counter-lean to settle.
        float load=hit(.16f,.96f,1.34f),turn=hold(.84f,1.48f,2.92f,3.64f);
        float after=hit(3.12f,3.74f,4.94f);
        if(!little){
            q.yaw+=toward*(-.77f*load+2*tau*step(t,.89f,3.54f));
            q.lift=.081f*turn;q.stretch=-.123f*load+.07f*turn-.10f*after;
            q.roll=.18f*toward*after*std::sin(8*t);
        }else{
            q.bend=-toward*.064f*turn;q.roll=toward*.13f*turn;
            q.gazeX*=1-.58f*turn*std::sin(t*8);
            q.stretch=-turn*(.064f+.041f*std::sin(14*t));q.lag=.43f*turn;
        }
        smile(little?turn:after);
        break;
    }
    case 12: { // Rain, shiver, then lean in together beneath the canopy.
        float cold=hold(.4f,.91f,1.82f,2.24f),cover=hold(1.5f,2.36f,4.61f,5.23f);
        float shiver=cold*std::sin((little?26:22)*t);
        follow(160,47);
        q.bend=toward*(.066f*cover+.019f*shiver);
        q.roll=-toward*(.115f*cover+.044f*shiver);
        q.sway=little?0:toward*.103f*cover;
        q.stretch=-.083f*cold+.03f*shiver-.043f*cover;
        smile(hold(2.34f,3.08f,4.47f,5.1f));
        break;
    }
    case 13: { // Follow the tracing point, then admire the finished sky.
        follow(66+190*step(t,.5f,3.8f),24);
        float reply=little?hit(4.01f,4.29f,4.64f):hit(4.35f,4.64f,5.01f);
        q.stretch=.049f*std::sin(4*t)-.101f*reply;
        q.lift=little?0:.056f*hit(4.57f,4.86f,5.19f);
        q.lag=.34f*reply;
        q.roll=-dir*.10f*std::sin((t-(little?.45f:0))*1.34f);
        q.eyeWide+=.18f*hit(3.57f,4.07f,4.94f);
        smile(hold(4.08f,4.42f,4.9f,5.31f));
        break;
    }
    case 14: { // Prune casts a spell. zy shrinks from its planted base.
        float cast=hit(.63f,1.56f,2.14f)+hit(2.78f,3.49f,4.05f);
        float tiny=magic(t),spring=hit(3.69f,3.99f,4.34f);
        if(little){
            q.tuck=.48f*tiny;q.stretch=.096f*spring;
            q.eyeOpen+=.34f*tiny;q.eyeWide+=.13f*tiny;q.pitch=.16f*tiny;
            q.roll=-.11f*toward*tiny*std::sin(6*t);q.lag=-.34f*spring;
        }else {
            q.gazeY=-.22f-.71f*tiny;q.pitch=-.145f*tiny;
            q.stretch=-.081f*cast;q.roll=-.19f*toward*cast;
            q.bend=toward*.052f*cast;
        }
        smile(hit(4.15f,4.59f,5.22f));break;
    }
    }
    float mix=gate(t,0,.43f,5,5.5f);
    // A whole revolution ends on the same orientation.
    if(id==10&&!little&&t>=3.54f)q.yaw-=2*tau*toward;
    for(auto field:{&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::stretch,&Pose::lift,
                    &Pose::sway,&Pose::gazeX,&Pose::gazeY,&Pose::eyeOpen,&Pose::eyeWide,
                    &Pose::curl,&Pose::lag,&Pose::tuck,&Pose::bend,&Pose::mouth})
        p.*field+=mix*(q.*field-p.*field);
}

void secretPose(int id,float t,bool little,int toward,Pose& p,bool wipe,bool orb){
    const float length=id==11?9.6f:5.5f;
    Pose old=p,next=p;
    stagePose(id,t,little,toward,p,wipe,orb);
    if(t<=0||t>=length)return;
    stagePose(id,std::max(0.f,t-.074f),little,toward,old,wipe,orb);
    stagePose(id,std::min(length,t+.069f),little,toward,next,wipe,orb);
    detail::phrase(p,old,next,little,sculpt::gate(t,0,.16f,length-.28f,length));
    p.eyeWide=std::clamp(p.eyeWide,.5f,1.4f);
    p.eyeOpen=std::clamp(p.eyeOpen,.14f,1.5f);
}

// Same pose transform as the body vertex shader, in stage coordinates.
sculpt::V facePoint(const Pose& p,float height,float x,float y,int side){
    using namespace sculpt;
    V m=rotateZ(rotateX(rotateY({0,zyMouthY,zyMouthZ},p.yaw),-p.pitch),p.roll);
    float u=(m.y+1)*.5f,sy=1+p.stretch;
    float k=.5f*height/std::sqrt(sy);
    return {x+side*(k*m.x+height*(p.sway+u*u*p.bend)),
            y+height*(.5f-u*sy-p.lift),k*m.z};
}
void sculptNature(sculpt::Mesh&,int,float,sculpt::V,const SecretStage&);
void sculptTricks(sculpt::Mesh&,int,float,float);
void sculptInk(sculpt::Mesh&,float,bool,bool,OrbPoint,sculpt::V,const SecretStage&);
void sculptScene(sculpt::Mesh& out,int id,float t,bool wipe,bool orb,OrbPoint point,
                 const sculpt::V* mouth,const SecretStage* stage){
    out.clear();
    if(id==-1){sculptDust(out,t);return;}
    // Work in fruit-local space. Retarget the prop's physical contact
    // points, never stretch its silhouette to bridge different pet sizes.
    SecretStage s=stage?*stage:SecretStage{};
    float scale=s.ph/100;
    if(!(scale>0&&s.zh>0))return;
    sculpt::V offset={s.px-97*scale,s.py-127*scale,0},origin{};
    s.zx=(s.zx-offset.x)/scale;s.zy=(s.zy-offset.y)/scale;s.zh/=scale;
    s.px=97;s.py=127;s.ph=100;
    if(id==6||id==11){
        if(mouth)origin=(*mouth-offset)/scale;
        else{
            Pose zy;secretPose(id,t,true,-1,zy,wipe&&orb,orb);
            origin=facePoint(zy,s.zh,s.zx,s.zy,1);
        }
    }
    if(id!=11&&(t<=0||t>=5.5f))return;
    switch(id){
    case 5:case 6:case 8:case 9:case 12:sculptNature(out,id,t,origin,s);break;
    case 11:sculptInk(out,t,wipe&&orb,orb,point,origin,s);break;
    case 7:case 10:case 13:case 14:sculptTricks(out,id,t,s.zx-223);break;
    }
    float gap=s.zx-223,ceiling=std::min(0.f,s.zy-s.zh*.5f-85);
    if(id==8||id==9||id==13){
        // Shift each flight as a rigid volume. A constellation instead
        // lays its six stars out over both partners.
        float x=id==8?planeX(t):fireX(t);
        if(id!=13)offset.x+=scale*gap*step(x,80,240);
        offset.y+=scale*ceiling;
    }
    if(id==7){
        offset.x+=scale*gap*.5f;
        offset.y+=scale*std::clamp((s.zy-136)*.7f,-25.f,35.f);
    }
    for(auto& v:out.vertices){
        v.p=offset+v.p*scale;
    }
}
}
