#include "platform_play.h"

namespace prune::platform {
using namespace sculpt;
namespace {
const Set sets[]={
#include "platform_scores.inc"
};
int item(int g,int i) {
    if(g<Together)return i;
    if(g==Together)return i/2;
    return (i/3)*10+(g-FocusP)/2*3+i%3;
}
float mix(float a,float b,float t){return a+(b-a)*t;}
float sq(float v){return v*v;}
float arc(float u){return 4*u*(1-u);}
float sat(float a){return std::clamp(a,0.f,1.f);}
float ramp(float t,float a,float b){return sat((t-a)/(b-a));}

struct Gesture {
    Pose& p;
    bool zy;
    int s;
    float reach=0,up=0,speed=0;
    void tap(float u,float alt=0){
        float& a=s>0?p.tapRight:p.tapLeft;
        float& b=s>0?p.tapLeft:p.tapRight;
        a+=u;b+=alt;
        p.lag+=u*.13f;
        reach+=u;
    }
    void lean(float u){
        p.roll-=s*u*(zy?.26f:.39f);
        p.bend+=s*u*.095f;
        p.sway+=s*u*.076f;
    }
    void push(float u){
        p.stretch-=.21f*u;p.tuck+=.53f*u;p.pitch-=.23f*u;
    }
    void eyes(float u){
        p.eyeOpen-=.93f*std::abs(u);
        p.curl-=u;
    }
    // Same intent, different anatomy. The bean moves its folds after
    // the mantle. The fruit takes the weight through its orbit.
    void beat(char c,float x){
        float a=gate(x,-.28f,.27f,.63f,1.27f);
        if(!a)return;
        float k=bump(x,.04f,.39f,.71f),b=bump(x,.35f,.68f,1.08f);
        float wave=std::sin(tau*x)*a,twin=std::sin(tau*x*2)*a;
        switch(c){
        case 'a': // wind up and pitch
            lean(b-1.1f*k);push(.64f*k-.55f*b);tap(b-k,.62f*k);up+=b;break;
        case 'b': // brace
            lean(-.57f*a);push(a);tap(-a,-.64f*a);p.eyeOpen-=.39f*a;break;
        case 'c': // scoop
            push(.81f*k-.47f*b);lean(k);tap(1.1f*b-.8f*k,b);p.rub+=s*b;up+=b;break;
        case 'd': // double knock
            push(.29f*a-.28f*twin);tap(twin,-twin);p.pitch+=.16f*twin;speed+=twin;break;
        case 'e': // inspect underneath
            lean(.9f*a);p.pitch+=.43f*a;p.eyeWide+=.24f*a;tap(.8f*a);up+=a;break;
        case 'f': // blow
            lean(.98f*b-.73f*k);p.stretch+=.12f*k;p.mouth+=.92f*b;eyes(-b);tap(-b,k);break;
        case 'g': // quick look behind
            p.yaw-=s*1.38f*a;p.gazeX-=s*1.15f*a;lean(-.5f*a);tap(0,b);break;
        case 'h': // hide
            push(1.22f*a);eyes(-.92f*a);p.tuck+=.64f*a;tap(a,a);p.rub+=s*a;break;
        case 'i': // stand proud
            p.stretch+=.2f*a;p.pitch+=.29f*a;eyes(.69f*a);tap(-a,a);up+=a;break;
        case 'j': // tuck jump
            push(.72f*bump(x,-.16f,.08f,.23f)+.82f*bump(x,.7f,.83f,1.2f));
            p.lift+=(zy?.18f:.29f)*arc(ramp(x,.17f,.78f));tap(k,b);eyes(.94f*b);break;
        case 'k': // tip and rescue
            lean(1.46f*k-.62f*b);p.eyeWide+=.34f*k;tap(-k,b);p.dab+=b;break;
        case 'l': // lower to edge
            push(.6f*a);lean(.67f*a);p.pitch-=.42f*a;p.gazeY-=.6f*a;tap(-a);up-=a;break;
        case 'm': // hum along
            lean(.71f*wave);eyes(-.79f*a);p.mouth+=.65f*a;p.stretch+=.085f*twin;tap(wave,-wave);break;
        case 'n': // nod with delayed skirt
            p.pitch-=.44f*wave;push(.41f*k);tap(-b,k);break;
        case 'o': // overhead reach
            p.pitch+=.57f*a;p.stretch+=.18f*a;p.gazeY+=.71f*a;tap(a,.77f*a);up+=1.12f*a;break;
        case 'p': // deliberate shove
            lean(a);p.dab+=a;p.rub+=s*.86f*a;tap(k-b,-b);push(.45f*b);reach+=b;break;
        case 'q': // puzzled
            lean(-.9f*a);p.pitch+=.19f*wave;p.eyeOpen-=.39f*k;tap(a,-k);break;
        case 'r': // startle
            lean(-k);p.lift+=.11f*k;p.stretch+=.21f*k;p.eyeWide+=.44f*a;p.mouth+=k;tap(k,k);break;
        case 's': // spin the tool
            p.yaw+=s*.77f*wave;lean(.46f*twin);tap(twin,wave);speed+=wave;reach+=a;break;
        case 't': // tug back
            lean(-a);p.rub+=s*a;tap(.86f*a,-a);p.stretch+=.1f*a;eyes(-.7f*k);reach-=b;break;
        case 'u': // cover up and peek
            p.rub+=s*a;p.tuck+=.67f*a;p.dab+=a;eyes(-k);tap(.92f*a,.67f*k);lean(.41f*b);break;
        case 'v': // delighted
            eyes(a);p.stretch+=.103f*wave;lean(.31f*wave);tap(b,k);break;
        case 'w': // wave
            tap(.51f*a+.5f*twin,-.5f*wave);p.rub+=s*.82f*a;lean(-.43f*a);up+=wave;break;
        case 'x': // shake off
            p.yaw+=s*.69f*twin;p.bend+=.18f*wave;eyes(-.73f*a);tap(-twin,twin);speed+=twin;break;
        case 'y': // listen
            lean(.75f*a);p.yaw-=s*.61f*a;p.eyeOpen-=.49f*a;tap(0,-a);break;
        case 'z': // melt
            eyes(-a);push(.87f*a);lean(-.45f*a);p.lag+=.41f*b;tap(-a,-a);break;
        }
    }
};
}
int setCount(){return int(std::size(sets));}
int count(int g){return g<Together?setCount():g==Together?setCount()*2:setCount()/10*3;}
const Set& kit(int g,int i){return sets[item(g,i)];}
const Score& score(int g,int i){return kit(g,i).scores[g<2?g:g==2?2+i%2:4+(g-FocusP)%2];}
int participants(int g){return g<2?1<<g:g==2?3:1<<((g-FocusP)%2);}
void Frame::apply(int actor,Pose& out,OrbPoint& orb)const{
    auto& p=pose[actor];
    for(auto f:{&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::eyeOpen,&Pose::eyeWide,&Pose::gazeX,&Pose::gazeY,
                &Pose::curl,&Pose::tuck,&Pose::mouth,&Pose::rub,&Pose::dab,&Pose::tapLeft,&Pose::tapRight})
        out.*f=mix(out.*f,p.*f,weight);
    for(auto f:{&Pose::lift,&Pose::stretch,&Pose::bend,&Pose::lag,&Pose::sway,&Pose::orbPulse})
        out.*f+=p.*f*weight;
    if(bar>=0){
        // The strip has priority over a celebratory hop. Leave enough
        // space for the crown even on a smaller companion's clock.
        float excess=std::max(0.f,out.lift+out.stretch-headroom);
        float remove=std::min(std::max(0.f,out.lift),excess);
        out.lift-=weight*remove;
        out.stretch-=weight*(excess-remove);
    }
    if(!actor){
        // Take the outside route around the cheek instead of cutting
        // through the fruit when the hand starts behind its back.
        const float route=4*weight*(1-weight);
        orb.x=mix(orb.x,handX,weight);
        orb.y=mix(orb.y,handY,weight)+route*.45f;
        orb.z=mix(orb.z,.82f,weight)+route*.86f;
        fitOrb(out,orb);
    }
}
void Frame::fitOrb(const Pose& p,OrbPoint& orb)const{
    if(weight<=0)return;
    // Match the satellite branch of prune.hlsl, including the second
    // floor-contact correction in Actor::present. The ball has a radius.
    const float biasX=.52f*p.sway+p.bend,biasY=2*p.lift+1.25f*p.stretch;
    const float margin=.21f*(1+p.orbPulse)+.055f;
    const float top=std::min(1.88f,1+2*headroom);
    orb.x=std::clamp(orb.x,-1.60f+margin-biasX,1.60f-margin-biasX);
    orb.y=std::clamp(orb.y,-1+margin-biasY,top-margin-biasY);
}
Frame Play::sample(const Stage& stage,float t,float fade)const{
    Frame f;
    auto& s=score(group,index);
    const int mask=participants(group),owner=mask==2?1:0;
    const bool pair=mask==3, reverse=pair&&(index&1);
    auto& a=stage.seat[owner];
    auto& z=stage.seat[1];
    int dir=pair?(z.x>a.x?1:-1):side;
    float h=pair?std::min(a.h,z.h):a.h;
    float start=a.x+dir*a.h*(pair?.42f:.57f);
    float end=pair?z.x-dir*z.h*.48f:a.x+dir*1.35f*h;
    const float floor=pair?.5f*(a.floor+z.floor):a.floor;
    float minimum=a.left+.21f*h,maximum=a.right-.21f*h;
    if(minimum>maximum)minimum=maximum=a.x;
    start=std::clamp(start,minimum,maximum);
    end=std::clamp(end,minimum,maximum);
    if(!pair&&clock<0&&item(group,index)/10==2){
        float lip=dir>0?maximum:minimum;
        end=start+dir*std::min(1.25f*h,std::max(0.f,dir*(lip-start)));
    }
    if(reverse)std::swap(start,end);
    f.object=item(group,index);f.t=t;f.bar=clock;
    f.weight=gate(t,0,.13f,.86f,1)*fade;
    f.floor=floor;
    f.unit=h*.01f;f.side=reverse?-dir:dir;
    const float u=step(t,.20f,.72f),v=gate(t,.16f,.49f,.56f,.87f);
    float d=pair?u:v,y=0,r=0,sz=1;
    const float turn=std::sin(tau*u), wave=std::sin(tau*2*u);
    float hit=bump(t,.12f,.25f,.31f)+bump(t,.64f,.76f,.84f);
    f.press=hit;f.spin=u;
    // Ground paths stop at the measured shelf lip. Airborne paths have
    // a launch and a catch. Impact and prop articulation share a clock.
    switch(s.path){
    case 'A':y=.82f*arc(ramp(t,.25f,.71f));r=turn*.65f;break;
    case 'B':y=.52f*arc(ramp(t,.2f,.5f))+.26f*arc(ramp(t,.5f,.71f))+.09f*arc(ramp(t,.71f,.84f));r=wave*.28f;break;
    case 'C':r=tau*2*u;y=.24f*v;d*=.87f;break;
    case 'D':y=(1-step(t,.17f,.44f))*.96f+.23f*arc(ramp(t,.44f,.59f));r=.48f*turn;break;
    case 'E':r=tau*u;y=.98f*arc(ramp(t,.18f,.76f));break;
    case 'F':y=.64f*v+.16f*wave;r=.48f*turn;break;
    case 'G':d=pair?step(t,.27f,.64f):.18f*v;sz=.78f+.40f*step(t,.19f,.61f);break;
    case 'H':d=pair?u:.53f*v;sz=1-.60f*bump(t,.22f,.46f,.72f);y=.21f*hit;break;
    case 'I':r=.96f*wave;y=.13f*std::abs(wave);break;
    case 'J':y=.75f*arc(ramp(t,.16f,.47f))+.96f*arc(ramp(t,.47f,.79f));r=tau*u;break;
    case 'K':d+=.14f*wave;y=.46f*(1-std::cos(tau*2*u));r=-turn;break;
    case 'L':y=1.13f*gate(t,.24f,.46f,.56f,.84f);r=.33f*wave;break;
    case 'M':d=.5f+.12f*turn;y=.08f*hit;break;
    case 'N':d=.4f*step(t,.19f,.31f)+.6f*step(t,.46f,.69f);r=-.34f*hit;break;
    case 'O':d=.5f-.5f*std::cos(pi*u);y=1.09f*std::sin(pi*u);r=-.51f*turn;break;
    case 'P':d=.5f-.46f*std::cos(3*pi*u);y=.66f-.3f*sq(std::sin(3*pi*u));r=turn;break;
    case 'Q':y=.51f*std::abs(wave)*(1-.5f*u);sz=1-.24f*hit;break;
    case 'R':r=tau*1.36f*d;break;
    case 'S':d=gate(t,.16f,.36f,.43f,.62f)+step(t,.65f,.87f);r=-.38f*wave;break;
    case 'T':d=v;y=.63f*arc(ramp(t,.17f,.5f))+.52f*arc(ramp(t,.51f,.83f));r=turn;break;
    case 'U':d=v;r=.19f*wave;break;
    case 'V':y=.91f*(1-std::abs(turn)) * v;r=wave;break;
    case 'W':y=.19f*v+.19f*wave;r=.38f*wave;break;
    case 'X':d=v;y=.76f*bump(t,.4f,.64f,.85f);r=tau*step(t,.41f,.77f);break;
    case 'Y':y=.96f*gate(t,.13f,.31f,.67f,.89f)-.59f*bump(t,.36f,.51f,.67f);r=.32f*turn;break;
    case 'Z':d=step(t,.22f,.49f)-.19f*bump(t,.49f,.68f,.84f);r=.35f*wave;break;
    }
    if(f.object==81&&s.path=='Y')y*=.39f;
    // Small pets still need a readable silhouette, within the same shelf.
    float magnify=1+.13f*(1-step(h,40,80));
    f.angle=f.side*r;f.radius=sz*magnify*step(f.weight,0,.85f);
    f.x=mix(start,end,sat(d));f.y=floor-(.19f*f.radius+std::max(0.f,y))*h;
    if(clock>=0){
        // Play along the underside. Never cover the digits or operate
        // a timer. A pass follows the current progress direction.
        auto& b=stage.bar[clock];
        f.headroom=std::max(0.f,(a.floor-b.bottom)/h-1.028f);
        float lo=std::max(b.left+.18f*h,a.x-1.07f*h),hi=std::min(b.right-.18f*h,a.x+1.07f*h);
        if(hi<lo)lo=hi=(lo+hi)*.5f;
        float target=mix(lo,hi,.14f+.72f*b.progress);
        float from=std::clamp(a.x+dir*.46f*h,lo,hi);
        float path=b.kind==2?1-d:d;
        float reach=gate(t,.095f,.27f,.74f,.91f);
        float contact=std::clamp(mix(from,target,path)+dir*(.28f*wave+.24f*turn)*h,lo,hi);
        // Keep the ornament beside the face under the strip, above it
        // only if the gap is generous enough for both eyes to stay clear.
        if(a.floor-b.bottom<1.44f*h){
            contact=std::clamp(a.x+dir*(.48f+.44f*std::abs(contact-a.x)/h)*h,lo,hi);
        }
        contact=std::clamp(contact,a.x-.88f*h,a.x+.88f*h);
        f.x=mix(start,contact,reach);
        f.angle*=.63f;
        f.y=mix(floor-.48f*h,b.bottom+(.185f+.105f*std::max(0.f,y))*h,reach);
        f.contact=contact;f.strength=reach*f.weight*(.46f+.54f*std::max(hit,std::abs(wave)));
    }
    for(int i=0;i<2;i++)if(mask&(1<<i)){
        auto& pos=stage.seat[i];
        auto& p=f.pose[i];
        int sign=i&&pair?-dir:dir;
        Gesture g{p,bool(i),sign};
        float dx=(f.x-pos.x)/pos.h,dy=(pos.floor-f.y)/pos.h;
        p.gazeX=std::tanh(dx*2.f);p.gazeY=std::tanh((dy-.59f)*1.55f);
        p.yaw=.43f*p.gazeX;p.pitch=.19f*p.gazeY;
        // A poised, hanging or airborne object changes where weight is
        // planted. The trailing actor anticipates the incoming trajectory.
        const float close=1-step(std::abs(dx),.54f,.99f);
        const float planted=1-step(dy,.32f,.66f);
        const float catchWeight=close*planted;
        const float reachHigh=step(dy,.68f,1.18f);
        if(i){
            p.bend+=sign*.057f*catchWeight;
            p.stretch+=.073f*reachHigh-.038f*catchWeight;
            p.lag+=.137f*hit;
            g.tap(.42f*close*reachHigh-.34f*catchWeight,.12f*catchWeight);
        }else{
            p.roll-=.084f*sign*catchWeight;
            p.orbPulse+=.08f*catchWeight;
        }
        float beat=(t-.10f)*4.94f;
        if(pair&&i!=int(reverse))beat-=.23f;
        for(int j=0;j<4;j++)g.beat((i?s.bean:s.plum)[j],beat-j);
        p.eyeOpen=std::clamp(p.eyeOpen,.025f,1.27f);
        p.gazeX=std::clamp(p.gazeX,-1.f,1.f);p.gazeY=std::clamp(p.gazeY,-1.f,1.f);
        p.tuck=.54f*sat(p.tuck);p.stretch=std::clamp(p.stretch,-.15f,.19f);p.curl=std::clamp(p.curl,-1.f,1.f);
        p.tapLeft=std::clamp(p.tapLeft,-1.f,1.f);p.tapRight=std::clamp(p.tapRight,-1.f,1.f);
        if(!i){
            float hx=dx-sign*.25f;
            f.handX=2*std::clamp(hx,-.74f,.74f)+sign*(.13f*g.reach+.11f*g.speed);
            f.handY=std::clamp(2*dy-1+.22f*g.up+.23f*g.speed,-.73f,1.35f);
            if(std::abs(f.handX)<.82f&&std::abs(f.handY)<.63f)
                f.handY+=.52f*(1-step(std::abs(f.handX),.15f,.82f))*(1-step(std::abs(f.handY),.3f,.63f));
            f.handX=std::clamp(f.handX,-1.31f,1.31f);
            f.handY=std::clamp(f.handY,-.72f,1.34f);
            p.orbPulse+=.14f*hit+.065f*g.reach;
        }
    }
    return f;
}

int Director::draw(int group,bool nearEdge){
    auto& b=bag[group];
    if(!b.left){
        b.left=count(group);
        for(int i=0;i<b.left;i++)b.ids[i]=i;
        std::shuffle(b.ids.begin(),b.ids.begin()+b.left,rng);
        if(b.left>1&&b.ids[b.left-1]==b.prev)std::swap(b.ids[0],b.ids[b.left-1]);
    }
    if(nearEdge&&b.left>1){
        // Prefer probing the lip and fixing objects to the sill when one is
        // actually within reach. Still consume each ticket just once.
        for(int j=b.left-1;j>=0;j--){
            int collection=item(group,b.ids[j])/10;
            if((collection==2||collection==9)&&b.ids[j]!=b.prev){
                std::swap(b.ids[j],b.ids[b.left-1]);break;
            }
        }
    }
    return b.prev=b.ids[--b.left];
}
void Director::tick(float dt,const Stage& s){
    auto& p=s.seat[0];auto& z=s.seat[1];
    auto near=[](const Seat& a,const Bar& b){
        float gap=a.floor-a.h-b.bottom;
        return b.kind&&gap>=-.08f*a.h&&gap<a.h*.92f&&b.right>a.x&&b.left<a.x;
    };
    float distance=std::abs(p.x-z.x);
    bool together=p.ready&&z.ready&&p.support==z.support&&std::abs(p.floor-z.floor)<3&&
          distance>.56f*(p.h+z.h)&&distance<4.7f*std::min(p.h,z.h)&&
          std::min(p.right,z.right)>=std::max(p.x,z.x)&&std::max(p.left,z.left)<=std::min(p.x,z.x);
    if(active){
        int m=mask();stopping|=!s.enabled||(m==3&&!together);
        for(int i=0;i<2;i++)if(m&(1<<i)){
            auto& a=s.seat[i];
            auto& b=last.seat[i];
            stopping|=!a.ready||a.support!=b.support||std::abs(a.x-b.x)>a.h*.65f||std::abs(a.floor-b.floor)>a.h*.66f;
            if(play.clock>=0)stopping|=!near(a,s.bar[play.clock])||s.bar[play.clock].kind!=last.bar[play.clock].kind;
        }
        if(stopping)fade-=dt*5.8f;
        else {last=s;time+=std::min(dt,.05f);}
        if(fade<=0||time>=play.length){
            active=false;frame={};idle[0]=idle[1]=0;
            cooldown=stopping?1.7f:5.f+(rng()%95)*.1f;
            return;
        }
        frame=play.sample(last,time/play.length,fade);
        return;
    }
    cooldown-=dt;timerWait-=dt;
    bool ok[2]{};
    for(int i=0;i<2;i++){
        auto& a=s.seat[i];
        idle[i]=(s.enabled&&a.ready&&a.right-a.left>a.h*1.16f)?idle[i]+dt:0;
        ok[i]=idle[i]>.53f;
    }
    if(cooldown>0||(!ok[0]&&!ok[1]))return;
    int who=ok[0]&&ok[1]?int(rng()%2):int(ok[1]);
    int group=-1,bar=-1;
    bool timing=s.bar[0].kind||s.bar[1].kind;
    if(timing){
        if(timerWait>0)return;
        for(int owner:{who,1-who})if(ok[owner]){
            for(int j:{owner,1-owner})if(near(s.seat[owner],s.bar[j])){
                group=FocusP+2*(s.bar[j].kind-1)+owner;
                who=owner;bar=j;break;
            }
            if(group>=0)break;
        }
        if(group<0)return;
        timerWait=23.f+(rng()%280)*.1f;
    }else if(together&&ok[0]&&ok[1]&&rng()%100<62)group=Together;
    else group=who;
    auto& a=s.seat[who];
    int side=a.right-a.x>a.x-a.left?1:-1;
    if(std::min(a.x-a.left,a.right-a.x)>1.56f*a.h&&rng()%2)side=-side;
    float rim=std::min(a.x-a.left,a.right-a.x);
    bool nearEdge=group<Together&&rim>.55f*a.h&&rim<1.78f*a.h;
    int n=draw(group,nearEdge);
    if(nearEdge&&(item(group,n)/10==2||item(group,n)/10==9))side=-side;
    if(bar>=0){
        auto& b=s.bar[bar];
        side=b.right-a.x>a.x-b.left?1:-1;
    }else if(group<Together){
        const Seat& other=s.seat[1-who];
        if(other.h>0&&std::abs(other.floor-a.floor)<.7f*a.h&&std::abs(other.x-a.x)<2.16f*std::max(other.h,a.h))
            side=a.x>other.x?1:-1;
    }
    play={group,n,side,bar,(group==Together?4.45f:bar>=0?3.45f:3.72f)+(rng()%65)*.01f};
    active=true;last=s;time=0;fade=1;stopping=false;
    frame=play.sample(s,0);
}
}
