#pragma once
#include "life.h"
#include "orbit.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace prune {

// A layer over an existing roll or crawl. The motor still owns translation,
// orientation of the rolling contact, stride distance and all support points.
class GaitStyles {
public:
    static constexpr int count=20;
    static const char* name(bool little,int id) {
        constexpr const char* names[][2]={
            {"探路轻叩","伸尖试路"},{"举灯远望","仰头追光"},{"侧耳辨声","伏身听地"},{"开路先锋","领队快爬"},
            {"抱球潜行","收边潜行"},{"困得垂手","哈欠连天"},{"蓄力推滚","接力推行"},{"回头等你","扭头张望"},
            {"挥球招呼","单边招手"},{"扇风消暑","鼓腮吐气"},{"枕球漫游","摇摆兜风"},{"遮脸偷看","卷边害羞"},
            {"顶风护球","迎风伏低"},{"三拍指挥","左右合拍"},{"绕顶追球","扑看两侧"},{"沿边扫尘","拂地清路"},
            {"惊觉收手","侧身闪避"},{"捧球相迎","舒展相迎"},{"背手闲逛","故作镇定"},{"轻敲思索","托腮琢磨"}
        };
        static_assert(std::size(names)==count);
        return id>=0&&id<count?names[id][little]:little?"原有爬行":"原有滚动";
    }

    int id()const { return style_; }
    int encounter()const {return greeting_;}
    // Match a change of intent to the actual support cycle, independent
    // of the slower facial phrasing. Fade out before changing scores.
    void contact(float dt,float signedSpeed,float phase,bool nearby,bool asleep){
        if(!side_||std::abs(signedSpeed)<.035f){
            distance_=0;greeting_=0;pending_=0;lastPhase_=phase;return;
        }
        distance_+=std::abs(signedSpeed)*dt;
        const float delta=std::abs(phase-lastPhase_);
        bool plant=little_?std::sin(phase)*std::sin(lastPhase_)<=0&&delta>.001f:
            phase*lastPhase_<=0&&delta>.001f&&delta<3.14f;
        lastPhase_=phase;
        int intent=!nearby?0:asleep?2:1;
        if(distance_>1.54f&&plant&&intent!=greeting_){
            pending_=intent;changing_=true;
        }
    }
    // Feed signed resting heights per second. Zero releases the layer. A
    // momentary course reversal unwinds the reach before changing hands.
    void tick(float dt,bool little,float speed,const life::Mind& mind,bool social=false,bool cautious=false) {
        if(!(dt>0)||!std::isfinite(dt))return;
        const float v=std::isfinite(speed)?std::min(std::abs(speed),6.f):0.f;
        const int want=v>.035f?(speed<0?-1:1):0;
        if(side_&&(want!=side_||little_!=little)){
            const float remaining=envelope_*(little_?.15f:.29f);
            if(dt<remaining){
                envelope_-=dt/(little_?.15f:.29f);
                return;
            }
            dt-=remaining;
            side_=0;style_=-1;envelope_=0;
        }
        if(!want){changing_=false;greeting_=pending_=0;distance_=0;return;}
        if(!side_){
            side_=want;little_=little;phase_=0;
            changing_=false;greeting_=pending_=0;distance_=0;
            style_=choose(mind,social,cautious);
            tempo_=.84f+.23f*mind.needs[life::Energy]+.08f*mind.traits[life::Activity];
        }
        if(changing_){
            envelope_=std::max(0.f,envelope_-dt/.145f);
            if(envelope_==0){
                changing_=false;greeting_=pending_;phase_=0;
                style_=greeting_==2?4:greeting_==1?8:choose(mind,false,cautious);
            }
        }else envelope_=std::min(1.f,envelope_+dt/(little?.18f:.33f));
        // Slow intent beats over the faster distance-locked foot cycle.
        phase_=std::fmod(phase_+dt*tempo_*((little?.46f:.40f)+.056f*v),1.f);
    }

    // One normalized cycle, for reviewing a score at a fixed roll or stride.
    static GaitStyles preview(bool little,int id,float phase,int side=1,float envelope=1) {
        GaitStyles g;
        if(id<0||id>=count||!std::isfinite(phase))return g;
        g.little_=little;g.side_=side<0?-1:1;g.style_=id;
        g.phase_=phase-std::floor(phase);
        g.envelope_=std::clamp(envelope,0.f,1.f);
        return g;
    }

    bool apply(Pose& p,float stride,float weight=1,float wheel=0)const {
        const float w=gain(weight);
        if(w<=0)return false;
        const auto score=little_?crawl(stride):roll();
        const auto& q=score.p;
        const float side=side_*w;
        // Desktop ground roll is added after composition. Express a look in
        // the rolling face's local axes to keep it aimed at the moving hand.
        const float c=little_?1.f:std::cos(p.roll+wheel),s=little_?0.f:std::sin(p.roll+wheel);
        p.yaw+=c*side*q.yaw+s*w*q.pitch;
        p.pitch+=c*w*q.pitch-s*side*q.yaw;
        p.bend+=side*q.bend;p.stretch+=w*q.stretch;
        p.gazeX=std::clamp(p.gazeX+c*side*q.gazeX+s*w*q.gazeY,-1.f,1.f);
        p.gazeY=std::clamp(p.gazeY+c*w*q.gazeY-s*side*q.gazeX,-1.f,1.f);
        // Multiply the existing lids so even a very wide look can blink.
        p.eyeOpen=std::min(1.48f,p.eyeOpen*(1+w*(q.eyeOpen-1)));
        p.eyeWide=std::clamp(p.eyeWide+w*(q.eyeWide-1),.76f,1.31f);
        p.curl=std::clamp(p.curl+w*q.curl,-1.f,1.f);
        p.irritation=std::min(1.f,p.irritation+w*q.irritation);
        if(little_){
            p.roll+=side*q.roll;
            p.mouth=std::min(1.f,p.mouth+w*q.mouth);
            p.tuck+=w*q.tuck;
            p.lag=std::clamp(p.lag+w*q.lag,-1.f,1.f);
            p.tapLeft+=w*(side_>0?q.tapLeft:q.tapRight);
            p.tapRight+=w*(side_>0?q.tapRight:q.tapLeft);
            // A dab belongs to exactly one sector of the continuous mesh.
            if(p.rub==0){p.rub=side*q.rub;p.dab=w*q.dab;}
        }else p.orbPulse+=w*q.orbPulse;
        return true;
    }

    // Trade a little of the diagonal drive for the outer fold accepting
    // weight. Keep the motor phase and the sign of travel exactly intact.
    float drive(float gait,float stride,float weight=1)const {
        const float w=gain(weight);
        if(!little_||w<=0)return gait;
        return gait*(1-w*crawl(stride).unload);
    }

    void hand(OrbPoint& ball,float weight=1)const {
        const float w=gain(weight);
        if(little_||w<=0)return;
        const auto h=roll().orb;
        // Lift the hand over the crown when the free orbit is on the other
        // side. A straight cross-fade would send the ball through the fruit.
        const float from=std::hypot(ball.x,ball.y,ball.z),to=std::hypot(h.x,h.y,h.z);
        const float dx=side_*h.x-ball.x,dz=h.z-ball.z;
        const float arc=std::sqrt(dx*dx+dz*dz);
        ball.x+=w*dx;ball.z+=w*dz;
        ball.y+=w*(h.y-ball.y)+w*(1-w)*2.55f*arc;
        // Preserve depth on a low reach from behind. Ease into the margins
        // reserved by the layered window and by the rolling floor contact.
        const float radius=(from+w*(to-from))/std::max(.01f,std::hypot(ball.x,ball.y,ball.z));
        ball.x*=radius;ball.y*=radius;ball.z*=radius;
        if(std::abs(ball.x)>1.21f)ball.x=std::copysign(1.21f+.04f*std::tanh((std::abs(ball.x)-1.21f)/.04f),ball.x);
        if(ball.y>1.32f)ball.y=1.32f+.10f*std::tanh((ball.y-1.32f)/.10f);
        if(ball.y<-.42f)ball.y=-.42f+.08f*std::tanh((ball.y+.42f)/.08f);
    }

private:
    int style_=-1,side_=0,greeting_=0,pending_=0;
    float distance_=0,lastPhase_=0;
    bool changing_=false;
    bool little_=false;
    float phase_=0,envelope_=0,tempo_=1;
    std::array<unsigned char,count+1> since_{};
    unsigned serial_=0;
    static float smooth(float t){
        t=std::clamp(t,0.f,1.f);
        return t*t*(3-2*t);
    }
    float gain(float weight)const {
        return style_<0?0.f:smooth(envelope_)*std::clamp(weight,0.f,1.f);
    }
    int choose(const life::Mind& mind,bool social,bool cautious){
        const auto& n=mind.needs;
        const auto& t=mind.traits;
        const float investigate=.76f*n[life::Curiosity]+.24f*t[life::Interest];
        const float drive=.70f*n[life::Energy]+.30f*t[life::Activity];
        const float game=.40f*n[life::Mood]+.35f*n[life::Play]+.25f*t[life::Mischief];
        const float company=social?1.2f:.46f*n[life::Social]+.19f*t[life::Affection];
        const float watchful=cautious?1.23f:.35f*n[life::Quiet]+.54f*std::min(mind.flinch,1.f);
        const float quiet=.63f*n[life::Quiet]+.22f*t[life::Patience]+.15f*(1-drive);
        const float tired=.88f*(1-n[life::Energy])+.28f*n[life::Quiet];
        const float fit[]={
            investigate,.8f*investigate+.2f*drive,.64f*watchful+.36f*investigate,drive,
            .75f*watchful+.25f*quiet,tired,.73f*drive+.27f*game,.8f*company+.2f*quiet,
            .78f*company+.22f*game,.5f*tired+.5f*drive,.65f*quiet+.35f*n[life::Mood],.5f*company+.5f*watchful,
            .72f*watchful+.28f*drive,game,.74f*game+.26f*investigate,.58f*investigate+.42f*quiet,
            watchful,company,quiet,.62f*quiet+.38f*investigate,.54f
        };
        static_assert(std::size(fit)==count+1);
        // Reading the local seed never consumes a choice from Little Lives.
        // The last slot is the original unguided roll / alternating crawl.
        unsigned bits=mind.random^(++serial_*0x9e3779b9u)^(little_?0x8d12u:0x7ba9u);
        float best=-1;
        int pick=count;
        for(int k=0;k<=count;k++){
            auto& age=since_[k];
            if(age<250)++age;
            bits=bits*1664525u+1013904223u;
            if(age<=std::min(5u,serial_-1))continue;
            const float novelty=.015f*age+.11f*std::max(0,age-19);
            const float value=fit[k]+.68f*float(bits>>8)/16777216.f+novelty;
            if(value>best){best=value;pick=k;}
        }
        since_[pick]=0;
        return pick==count?-1:pick;
    }

    struct Score {
        Pose p{};
        OrbPoint orb{};
        float unload=0;
    };
    float beat(float a,float b,float c)const{
        return smooth((phase_-a)/(b-a))*smooth((c-phase_)/(c-b));
    }
    float hold(float a,float b,float c,float d)const{
        return smooth((phase_-a)/(b-a))*smooth((d-phase_)/(d-c));
    }
    Score roll()const;
    Score crawl(float stride)const;
};

// All scores face +X. A reach, a held attitude and a recovery share a
// continuous loop. Orb coordinates are in half-heights, like Orbit::at.
inline GaitStyles::Score GaitStyles::roll()const {
    Score out;
    auto& p=out.p;
    auto& h=out.orb;
    const float t=phase_*6.28318531f,s=std::sin(t),c=std::cos(t);
    const auto look=[&](float x,float y){
        p.gazeX=x;p.gazeY=y;p.yaw=.26f*x;p.pitch=.17f*y;
    };
    const auto smile=[&](float k){
        p.curl=-k;p.eyeOpen=1-.80f*k;p.eyeWide=1+.19f*k;
    };
    switch(style_){
    case 0:{ // Probe twice. Notice the second contact.
        const float a=beat(.04f,.22f,.43f),b=beat(.40f,.56f,.79f),up=beat(.52f,.73f,.98f);
        h={1.13f+.07f*a-.10f*up,.13f-.55f*a-.69f*b+.57f*up,.53f+.23f*b};
        look(.61f-.43f*up,-.54f-.31f*(a+b)+.96f*up);
        p.eyeOpen=.76f+.49f*up;p.bend=.036f*(a+b)-.03f*up;
        p.stretch=-.061f*(a+b)+.026f*up;p.orbPulse=.16f*(a+b);
        break;
    }
    case 1:{ // Raise a lantern, then peer a little farther than the hand.
        const float raise=hold(0,.30f,.61f,.97f),peer=beat(.26f,.55f,.88f);
        h={.97f-.70f*raise+.19f*peer,.66f+.58f*raise,.55f-.28f*raise};
        look(.58f-.56f*raise+.62f*peer,.26f+.53f*raise);
        p.stretch=.048f*raise;p.bend=.05f*peer;
        p.eyeWide=1+.21f*raise;p.eyeOpen=1+.28f*raise-.38f*peer;p.orbPulse=.13f*peer;
        break;
    }
    case 2:{ // Cup one side, hesitate, then turn back towards the sound.
        const float hush=hold(.03f,.21f,.52f,.74f),answer=beat(.54f,.75f,.99f);
        h={-1.12f+.19f*hush,.28f+.34f*hush-.22f*answer,.46f+.27f*hush};
        look(-.30f-.53f*hush-.25f*answer,.39f*answer-.31f*hush);
        p.yaw-=.18f*answer;p.bend=-.044f*hush+.027f*answer;
        p.eyeOpen=.94f-.48f*hush+.16f*answer;p.eyeWide=.94f;
        p.orbPulse=.14f*(beat(.18f,.29f,.40f)+beat(.34f,.45f,.57f));
        break;
    }
    case 3:{ // Cut a straight path. Reach first, then lean into the lead.
        const float set=beat(0,.12f,.36f),point=hold(.12f,.30f,.72f,1);
        h={.89f+.32f*point,.57f-.43f*point+.34f*set,.72f-.23f*point};
        look(.80f-.27f*set,.34f*set-.19f*point);
        p.bend=.022f+.039f*point-.036f*set;p.stretch=.042f*set-.047f*point;
        p.eyeOpen=.71f-.16f*point;p.irritation=.22f*point;p.orbPulse=.17f*point;
        break;
    }
    case 4:{ // Stow the ball close to the chest. Glance back before peeking.
        const float peek=beat(.38f,.57f,.84f),back=beat(.02f,.21f,.38f);
        h={.24f+.47f*peek-.18f*back,-.45f+.25f*peek,1.18f-.14f*peek};
        look(.33f-1.12f*back+.52f*peek,-.42f+.52f*peek);
        p.bend=.035f*peek-.023f*back;p.stretch=-.075f+.047f*peek;
        p.eyeOpen=.55f+.47f*peek;p.eyeWide=.91f;p.orbPulse=-.13f+.14f*peek;
        break;
    }
    case 5:{ // A dragging hand and a long droop, with a single catch.
        const float nod=hold(.04f,.41f,.61f,.80f),catchUp=beat(.65f,.78f,.98f);
        h={-1.14f+.18f*catchUp,.18f-.70f*nod+.44f*catchUp,.49f+.34f*catchUp};
        look(.21f+.56f*catchUp,-.32f-.52f*nod+.56f*catchUp);
        p.stretch=-.038f-.057f*nod+.045f*catchUp;p.bend=.045f*nod-.023f*catchUp;
        p.eyeOpen=.57f-.42f*nod+.49f*catchUp;p.curl=.68f*nod;p.orbPulse=-.13f*nod;
        break;
    }
    case 6:{ // Compress into the rear hand. Roll past it and take in the slack.
        const float wind=beat(.01f,.25f,.47f),push=beat(.21f,.47f,.83f);
        h={-.90f-.29f*push,.72f-.37f*wind-.98f*push,.61f-.13f*push};
        look(.37f+.42f*push,-.23f*wind+.26f*push);
        p.stretch=-.088f*wind+.043f*push;p.bend=.054f*push-.043f*wind;
        p.eyeOpen=.90f-.54f*wind+.24f*push;p.irritation=.42f*wind;
        p.orbPulse=.22f*wind-.12f*push;
        break;
    }
    case 7:{ // Wait for company. First the glance, then the beckoning hand.
        const float back=hold(0,.17f,.63f,.90f);
        const float call=beat(.22f,.35f,.48f)+beat(.45f,.59f,.73f);
        h={-1.16f+.38f*call,.12f+.39f*back+.27f*call,.47f+.25f*call};
        look(.41f-1.32f*back,.14f*back-.31f*call);
        p.yaw-=.22f*back;p.bend=-.05f*back+.024f*call;
        p.eyeWide=1+.17f*back;p.eyeOpen=1-.33f*call;p.orbPulse=.15f*call;
        break;
    }
    case 8:{ // A high, broad wave with a smaller return.
        const float a=beat(.03f,.25f,.46f),b=beat(.38f,.58f,.83f);
        h={.87f-.99f*a-.71f*b,.77f+.54f*a+.47f*b,.58f+.15f*s};
        look(.44f-.37f*(a+b),.39f*a+.23f*b);
        smile(.81f*hold(.12f,.31f,.65f,.94f));p.orbPulse=.19f*a+.11f*b;
        p.bend=.03f*(a-b);p.stretch=.033f*c;
        break;
    }
    case 9:{ // Two fanning strokes towards the cheek, then a sigh.
        const float fan=beat(0,.16f,.34f)+beat(.30f,.47f,.66f),sigh=beat(.58f,.77f,1);
        h={1.12f-.59f*fan,.42f+.34f*fan-.54f*sigh,.51f+.45f*fan};
        look(-.34f*fan,.34f-.71f*sigh);
        p.bend=-.043f*fan;p.stretch=.036f*fan-.073f*sigh;
        p.eyeOpen=.68f-.40f*sigh+.23f*fan;p.curl=.73f*sigh;p.orbPulse=.13f*fan;
        break;
    }
    case 10:{ // Lean into a cheek cushion and relax.
        const float rest=.5f-.5f*c;
        h={.97f-.28f*rest,.49f-.54f*rest,.62f+.38f*rest};
        look(.26f*rest,.26f-.44f*rest);
        p.bend=.061f*rest;p.stretch=.027f*s-.05f*rest;
        p.eyeOpen=.65f-.48f*rest;p.curl=.82f*rest;p.eyeWide=1+.12f*rest;
        p.orbPulse=.17f*rest;
        break;
    }
    case 11:{ // Hide one cheek, then peek around the screen-facing hand.
        const float cover=hold(.01f,.21f,.57f,.85f),peek=beat(.39f,.61f,.85f);
        h={-.72f+.48f*cover-.31f*peek,.68f-.47f*cover,.74f+.49f*cover};
        look(-.46f*cover+1.03f*peek,-.48f*cover+.42f*peek);
        p.bend=-.032f*cover+.071f*peek;p.stretch=-.054f*cover;
        p.eyeOpen=1-.68f*cover+.56f*peek;p.curl=-.58f*cover+.53f*peek;
        p.orbPulse=.19f*cover;
        break;
    }
    case 12:{ // A gust pushes the shield back and the body braces against it.
        const float gust=beat(.02f,.28f,.61f),brace=hold(.22f,.44f,.64f,.96f);
        h={1.11f-.68f*gust,.39f+.45f*gust+.17f*brace,.48f+.48f*gust};
        look(.72f-.88f*gust,-.39f*brace);
        p.bend=.06f*brace-.063f*gust;p.stretch=-.066f*brace;
        p.eyeOpen=.81f-.56f*gust;p.irritation=.56f*brace;p.orbPulse=.18f*gust;
        break;
    }
    case 13:{ // Downbeat, cross-beat and a longer, buoyant upbeat.
        const float a=beat(0,.15f,.34f),b=beat(.27f,.41f,.62f),up=beat(.54f,.78f,1);
        h={1.04f+.13f*a-.54f*b-.81f*up,.55f-.81f*a-.59f*b+.7f*up,.51f+.62f*b};
        look(.64f-.44f*(b+up),.63f*up-.71f*a-.42f*b);
        p.bend=.044f*a-.027f*b;p.stretch=.042f*up-.061f*a-.037f*b;
        smile(.72f*up);p.orbPulse=.19f*a+.14f*b;
        break;
    }
    case 14:{ // Follow a single high toss across the head and back.
        const float toss=hold(.01f,.41f,.56f,.99f),x=1-2*toss;
        h={1.09f*x,1.38f-.91f*x*x,.48f+.17f*s};
        look(.83f*x,.86f*(1-x*x));
        p.bend=.043f*s;p.stretch=.039f-.083f*x*x;
        p.eyeOpen=.83f+.50f*(1-x*x);p.eyeWide=1+.18f*(1-x*x);p.orbPulse=.16f*x*x;
        break;
    }
    case 15:{ // Trace a broad near-side arc just above the rolling surface.
        const float sweep=beat(.06f,.40f,.98f);
        h={1.10f-1.94f*sweep,-.29f-.29f*sweep,.55f+2.2f*sweep*(1-sweep)+.25f*sweep};
        look(.67f-1.38f*sweep,-.78f);
        p.bend=.042f-.069f*sweep;p.stretch=-.055f+.026f*c;
        p.eyeOpen=.69f+.20f*s;p.eyeWide=1.11f;p.orbPulse=-.08f*c;
        break;
    }
    case 16:{ // A flinch, hand drawn high, then check what just went past.
        const float jump=beat(.08f,.25f,.48f),back=hold(.18f,.42f,.61f,.94f);
        h={.82f-.62f*jump-.73f*back,.65f+.63f*jump+.47f*back,.66f+.32f*back};
        look(.48f-1.31f*back,-.27f+.81f*jump);
        p.bend=-.063f*jump+.029f*back;p.stretch=.065f*jump-.057f*back;
        p.eyeOpen=1+.39f*jump-.44f*back;p.eyeWide=1+.25f*jump;p.orbPulse=.18f*jump;
        break;
    }
    case 17:{ // Cradle the offering, then present it at a companion's height.
        const float offer=hold(.16f,.39f,.68f,.98f),bow=beat(.36f,.57f,.83f);
        h={.19f+.97f*offer,-.39f+.57f*offer-.29f*bow,1.18f-.53f*offer};
        look(.31f+.46f*offer,-.54f+.59f*offer);
        smile(.87f*bow);p.bend=.06f*bow;p.stretch=.034f*offer-.071f*bow;
        p.orbPulse=.17f*offer;
        break;
    }
    case 18:{ // Hand behind the back. Leave the gaze on the sky.
        h={-1.11f-.06f*c,.14f+.52f*s,-.63f+.09f*c};
        look(.37f+.25f*s,.53f+.21f*c);
        p.bend=-.031f-.022f*s;p.stretch=.017f*c;
        p.eyeOpen=.73f+.18f*s;p.curl=-.36f+.24f*c;
        break;
    }
    case 19:{ // Tap the temple. A delayed flash of recognition.
        const float tap=beat(.02f,.17f,.28f)+beat(.27f,.39f,.51f),aha=beat(.51f,.70f,.96f);
        h={-.86f+.24f*tap+.53f*aha,.77f-.12f*tap+.47f*aha,.56f+.33f*tap};
        look(.28f-.52f*tap+.31f*aha,.46f-.31f*tap+.26f*aha);
        p.eyeOpen=.66f-.30f*tap+.65f*aha;p.eyeWide=.96f+.26f*aha;
        p.bend=.038f*tap;p.stretch=-.039f*tap+.057f*aha;p.orbPulse=.22f*aha;
        break;
    }
    }
    return out;
}


// In motion +X is the leading lobe. The eye line moves independently of
// the stroke. Drive, weight transfer and fold recovery use the real stride.
inline GaitStyles::Score GaitStyles::crawl(float stride)const {
    Score out;
    auto& p=out.p;
    float& lead=p.tapRight;
    float& rear=p.tapLeft;
    const float s=std::sin(stride-.51f),c=std::cos(stride-.51f);
    const float load=.5f+.5f*s,release=1-load;
    const float drift=std::sin(phase_*6.28318531f);
    const auto look=[&](float x,float y){
        p.gazeX=x;p.gazeY=y;p.yaw=.32f*x;p.pitch=.15f*y;
    };
    const auto reach=[&](float fold,float depth){
        p.rub=fold;p.dab=std::abs(fold)*depth;
    };
    const auto smile=[&](float amount){
        p.eyeOpen=1-.79f*amount;p.eyeWide=1+.17f*amount;p.curl=-amount;
    };
    switch(style_){
    case 0:{ // Test the edge with a tip before committing weight.
        const float tip=beat(.02f,.23f,.48f),test=beat(.24f,.50f,.78f),pull=beat(.58f,.75f,.98f);
        look(.55f-.38f*pull,-.61f-.24f*test+.55f*pull);
        reach(.61f*tip+.29f*pull,.93f);lead=-.86f*test;rear=-.39f*tip+.35f*test*release;
        p.bend=.038f*tip-.052f*pull;p.lag=.48f*test-.25f*pull;
        p.stretch=-.036f*test;p.eyeOpen=.87f+.33f*pull;p.mouth=.59f*pull;
        out.unload=.12f+.35f*test;
        break;
    }
    case 1:{ // Anchor the trailing pad while watching something climb.
        const float up=hold(.03f,.35f,.67f,.98f),peer=beat(.33f,.59f,.83f);
        look(.57f-.84f*up,.12f+.79f*up);p.roll=.087f*up;
        p.bend=-.061f*up+.013f*c;p.stretch=.044f*up;
        p.eyeOpen=1+.22f*up;p.eyeWide=1+.15f*peer;p.mouth=.75f*peer;
        lead=.64f*up*release;rear=-.87f*up;reach(.42f*peer,.62f);
        p.lag=-.33f*up+.22f*c;out.unload=.41f*up;
        break;
    }
    case 2:{ // Put the low side down to listen. Pass a ripple across the hem.
        const float hear=hold(.03f,.24f,.55f,.84f),echo=beat(.49f,.73f,.96f);
        look(-.51f*hear+.62f*echo,-.41f*hear);
        p.bend=-.042f*hear+.023f*echo;p.roll=.121f*hear-.063f*echo;
        p.stretch=-.063f*hear;p.eyeOpen=1-.68f*hear;p.curl=.57f*hear;
        rear=-.93f*hear+.72f*echo;lead=.59f*hear-.84f*echo;
        p.lag=.44f*hear-.37f*echo;out.unload=.44f*hear+.36f*echo;
        break;
    }
    case 3:{ // Reach far ahead with a narrow cap. Plant the rear in opposition.
        const float point=hold(.04f,.28f,.61f,.95f);
        look(.81f,-.21f-.23f*point);p.irritation=.32f*point;
        p.eyeOpen=.75f-.19f*point;p.eyeWide=.91f;p.bend=.024f+.016f*c;
        p.roll=-.051f*point;p.stretch=-.034f;p.lag=-.34f*c;
        reach((.29f+.33f*point)*release,.97f);
        lead=-.72f*load;rear=-.55f*release;out.unload=.20f*load;
        break;
    }
    case 4:{ // A small, low silhouette. Unfurl one edge for a quick peek.
        const float peek=beat(.15f,.39f,.63f),check=beat(.58f,.76f,.93f);
        look(.72f*peek-.61f*check,-.43f+.76f*peek);
        p.stretch=-.062f+.024f*peek;p.tuck=.071f-.03f*peek;
        p.bend=.036f*peek-.044f*check;p.eyeOpen=.52f+.46f*peek;
        p.eyeWide=.86f;p.lag=-.42f+.24f*peek;
        lead=-.53f*load;rear=-.53f*release;reach(.64f*peek,.21f);
        out.unload=.47f-.18f*peek;
        break;
    }
    case 5:{ // A prolonged yawn. The rear fold draws up and slowly goes slack.
        const float yawn=hold(.04f,.30f,.50f,.85f),settle=beat(.48f,.78f,.99f);
        look(.32f-.39f*yawn,.55f*yawn-.59f*settle);
        p.eyeOpen=.67f-.51f*yawn;p.curl=.87f*yawn;p.mouth=.97f*yawn;
        p.bend=-.042f*yawn+.034f*settle;p.roll=.081f*yawn;
        p.stretch=-.031f+.027f*yawn-.028f*settle;
        reach(-.72f*yawn,.85f);lead=-.51f*yawn;rear=-.54f*settle;
        p.lag=.51f*settle;out.unload=.19f+.28f*yawn;
        break;
    }
    case 6:{ // Relay the weight from rear to front, then gather both sides.
        const float gather=beat(.56f,.78f,.99f),press=1-gather;
        look(.59f,-.17f-.39f*gather);
        p.bend=.027f*press*c-.035f*gather;p.roll=-.059f*press*s;
        p.stretch=-.037f*gather;p.eyeOpen=.89f-.43f*gather;p.irritation=.38f*gather;
        lead=.89f*press*s-.66f*gather;rear=-.89f*press*s-.66f*gather;
        p.lag=.49f*c;out.unload=.34f+.14f*gather;
        break;
    }
    case 7:{ // The eyes turn before the cap. Keep crawling on the inside folds.
        const float glance=hold(.02f,.17f,.56f,.78f),turn=hold(.09f,.32f,.59f,.92f);
        look(.38f-1.32f*glance,.25f*turn);
        p.yaw-=.37f*turn;p.bend=-.071f*turn;p.roll=.084f*turn;
        p.eyeOpen=1+.13f*glance;p.mouth=.47f*beat(.16f,.35f,.52f);
        reach(-.53f*turn*load,.55f);lead=-.73f*turn;rear=.38f*release;
        p.lag=-.24f*s;out.unload=.36f*turn;
        break;
    }
    case 8:{ // A broad side wave while the other pad braces in time.
        const float wave=beat(.03f,.25f,.47f)+.80f*beat(.39f,.60f,.84f);
        const float greet=hold(.02f,.17f,.68f,.96f);
        look(.55f*greet,.32f*wave);smile(.91f*greet);
        p.bend=-.045f*wave;p.roll=.086f*wave;
        reach(.89f*wave,.73f);rear=-.77f*greet*load;lead=.32f*greet;
        p.lag=-.37f*wave;out.unload=.30f*greet;
        break;
    }
    case 9:{ // Draw both edges in, puff out the cheeks and exhale.
        const float in=beat(.01f,.23f,.49f),puff=beat(.24f,.52f,.91f);
        look(.37f-.51f*puff,.36f*in-.43f*puff);
        p.stretch=.032f*in-.059f*puff;p.bend=-.021f*in+.028f*puff;
        p.eyeOpen=.82f+.31f*in-.54f*puff;p.curl=.73f*puff;p.mouth=.82f*puff;
        lead=.71f*in-.66f*puff;rear=.71f*in-.76f*puff;
        p.tuck=.042f*in;p.lag=.67f*puff-.38f*in;out.unload=.43f*in+.39f*puff;
        break;
    }
    case 10:{ // Alternate long banks over several short strokes.
        look(.52f*drift,.18f);smile(.65f+.26f*drift);
        p.bend=.05f*drift;p.roll=-.105f*drift;
        p.lag=.39f*drift-.21f*c;lead=-.80f*drift;rear=.80f*drift;
        out.unload=.31f+.14f*release;
        break;
    }
    case 11:{ // Curl a forward edge towards the cheek, then peep over it.
        const float hide=hold(.03f,.25f,.58f,.87f),peep=beat(.36f,.55f,.74f);
        look(.39f*hide-.96f*peep,-.57f*hide+.92f*peep);
        p.yaw+=.27f*hide;p.bend=.047f*hide-.053f*peep;p.roll=-.11f*hide;
        p.tuck=.068f*hide;p.stretch=-.04f*hide;
        p.eyeOpen=.84f-.58f*hide+.51f*peep;p.curl=-.68f*hide+.61f*peep;
        reach(.98f*hide-.26f*peep,.47f);rear=-.57f*hide;
        p.lag=-.38f*hide;out.unload=.41f*hide;
        break;
    }
    case 12:{ // A gust rolls down the skirt. Flatten, brace and crawl through.
        const float gust=beat(.03f,.26f,.57f),brace=hold(.19f,.41f,.66f,.99f);
        look(.67f-.73f*gust,-.39f*brace);
        p.stretch=-.064f*brace;p.bend=-.077f*gust+.043f*brace;p.roll=.095f*gust;
        p.eyeOpen=.81f-.58f*gust;p.irritation=.61f*brace;p.lag=.57f*gust-.48f*brace;
        reach(-.64f*gust,.26f);lead=-.91f*brace;rear=-.88f*load*brace;
        out.unload=.43f*brace;
        break;
    }
    case 13:{ // Right, left, then a paired accent on the outer pads.
        const float a=beat(0,.14f,.31f),b=beat(.26f,.40f,.60f),both=beat(.52f,.71f,.98f);
        const float rhythm=a-b;
        look(.51f*rhythm,-.31f*(a+b)+.35f*both);smile(.94f*both);
        p.roll=-.087f*rhythm;p.bend=.037f*rhythm;p.stretch=-.032f*both;
        lead=-.83f*rhythm-.88f*both;rear=.83f*rhythm-.88f*both;
        p.lag=.46f*(a+b)-.37f*both;out.unload=.15f+.39f*(a+b+both);
        break;
    }
    case 14:{ // Seek, pounce with one fold and switch sides.
        const float a=beat(.02f,.25f,.49f),b=beat(.46f,.71f,.98f);
        const float seek=beat(0,.14f,.38f)-beat(.36f,.57f,.84f);
        look(.85f*seek,.24f-.81f*(a+b));
        p.eyeOpen=1+.27f*(a+b);p.eyeWide=1+.21f*(a+b);p.mouth=.51f*b;
        p.roll=-.077f*(a-b);p.bend=.057f*(a-b);p.stretch=-.051f*(a+b);
        reach(.81f*(a-b),.97f);lead=-.66f*b;rear=-.66f*a;
        p.lag=.39f*(a-b);out.unload=.21f+.16f*(a+b);
        break;
    }
    case 15:{ // Brush outwards with the same pad twice. Trail a low cap.
        const float wipe=beat(.02f,.22f,.51f)+.82f*beat(.43f,.66f,.99f);
        look(.71f-.76f*wipe,-.72f);p.yaw+=.21f*(1-wipe);
        p.bend=.044f-.049f*wipe;p.stretch=-.048f;p.eyeOpen=.78f;p.eyeWide=1.13f;
        reach(.33f*wipe,2.37f);lead=-.96f*(1-wipe);rear=-.43f*wipe*release;
        p.lag=.27f*c;out.unload=.42f-.19f*wipe;
        break;
    }
    case 16:{ // Withdraw the leading pad. Flatten the rear and look again.
        const float shy=beat(.02f,.21f,.50f),check=hold(.33f,.49f,.70f,.99f);
        look(.29f-.92f*shy+.37f*check,.56f*shy-.31f*check);
        p.roll=.135f*shy;p.bend=-.077f*shy+.032f*check;
        p.eyeOpen=.93f+.42f*shy-.27f*check;p.eyeWide=1+.21f*shy;p.mouth=.81f*shy;
        p.tuck=.064f*shy;p.lag=-.51f*shy+.32f*check;
        reach(.81f*shy,.25f);rear=-.97f*shy;lead=-.78f*check*load;
        out.unload=.38f*shy+.29f*check;
        break;
    }
    case 17:{ // Open the hem in welcome. Press both edges for a shy nod.
        const float open=hold(.02f,.29f,.55f,.87f),bow=beat(.45f,.68f,.99f);
        look(.66f*open,.37f*open-.68f*bow);smile(.86f*bow);
        p.bend=.04f*open;p.roll=-.037f*bow;p.stretch=.024f*open-.051f*bow;
        p.lag=.69f*open-.27f*bow;lead=.83f*open-.92f*bow;rear=.71f*open-.80f*bow;
        out.unload=.39f*open+.25f*bow;
        break;
    }
    case 18:{ // Keep the chin up and the leading pad tucked. Sneak a glance.
        const float glance=beat(.34f,.50f,.78f);
        look(-.29f+.93f*glance,.54f-.79f*glance);p.yaw-=.18f;
        p.bend=-.032f;p.roll=.048f;p.stretch=.017f;
        p.eyeOpen=.56f+.61f*glance;p.eyeWide=.91f;p.irritation=.25f*(1-glance);
        reach(.52f-.33f*glance,.16f);rear=-.67f*load;
        p.lag=-.23f*c;out.unload=.27f*release;
        break;
    }
    case 19:{ // Rest on the rear fold. Tap out a thought, then perk up.
        const float rest=hold(0,.17f,.51f,.73f),tap=beat(.21f,.31f,.43f)+beat(.37f,.48f,.59f);
        const float aha=beat(.54f,.72f,.97f);
        look(-.41f*rest+.52f*aha,.56f*rest-.32f*tap+.26f*aha);
        p.bend=-.058f*rest+.039f*aha;p.roll=.092f*rest;
        p.stretch=-.031f*rest+.037f*aha;p.eyeOpen=.71f-.33f*tap+.57f*aha;
        p.eyeWide=1+.21f*aha;p.mouth=.58f*aha;
        reach(-.71f*rest,.61f);lead=.32f*rest-1.13f*tap;rear=-.42f*aha;
        p.lag=-.39f*rest+.38f*aha;out.unload=.52f*rest+.22f*aha;
        break;
    }
    }
    return out;
}
} // namespace prune
