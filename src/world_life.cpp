#include "nest_reach.h"
#include "room_space.h"
#include "world_life.h"
#include "world_weather_motion.h"
#include "life.h"
#include "nest_camera.h"
#include <cmath>

namespace prune::world {
namespace {
constexpr float pi=3.14159265f;
constexpr float ladder=60.f;
constexpr float seat[FurnCount]={25,10,0,15,1,0,0,0,0,12};
constexpr float clearance[FurnCount]={0,0,46,0,0,48,56,54,36,0};
constexpr int playsAt[ToyCount]={Rug,Rug,Plant,Sofa,Desk,Pouf,Sofa,Cushion,Desk,Rug,Plant,Bed};
constexpr HomeMove onFurniture[FurnCount]={Sleep,BouncePouf,SwitchLamp,Lounge,PatRug,TendPlant,Polish,Sort,Draw,CurlUp};
constexpr Tale weatherTales[8]={Cover,Breeze,Autumn,Frost,Stargaze,Prism,Sparks,Evening};
constexpr const wchar_t* sharedView[8]={
    L"Prune 的绿球点着雨滴，zy 在两声之间轻轻补了一拍。",
    L"Prune 被风牵得一歪，zy 伏下身子，往它那边靠了靠。",
    L"绿球绕出了落叶打转的样子，zy 也试着左右摇了一圈。",
    L"zy 忍不住打了个喷嚏，Prune 吓了一跳。后来两只都笑了。",
    L"zy 指给 Prune 看那道流星。它们先后闭上眼睛许了愿。",
    L"Prune 举起绿球，zy 抬起一侧的触手，比划彩虹的两端。",
    L"绿球跟着窗外的小光点起伏，zy 眨了眨眼睛回应它。",
    L"Prune 收低了绿球。zy 缩起触手，两只挨在一起安静地听着彼此呼吸。"
};
constexpr int weatherToy[8]={Umbrella,Kite,Flower,Shell,Star,Book,Lantern,Lantern};
constexpr const wchar_t* gestures[]={
    L"歇脚",L"赶路",L"爬上睡阁",L"攀上软座",L"滑下座沿",L"取出",L"放回",L"等一等",L"打招呼",L"递过去",L"接过来",
    L"钻进被窝",L"试试弹性",L"轻触灯罩",L"陷进沙发",L"踩一踩",L"理叶片",L"擦架子",L"整理玩具",L"照看绿球停靠处",L"抱着软枕",
    L"捻陀螺",L"放线",L"拨风铃",L"逐行读",L"推纸船",L"许愿",L"张伞",L"听海",L"顶积木",L"敲切分音",L"闻花",L"提灯照路",
    L"追着雨滴看",L"迎风",L"扫落叶",L"接初雪",L"追流星",L"寻找虹的另一端",L"跟随萤光",L"沐浴月光",
    L"让个位子",L"轻轻安抚",L"找一找",L"晨起舒展",L"引绿球画弧",L"伸触手碰绿球",L"绒毯上的独处时光",L"一起玩小把戏"
};
constexpr const wchar_t* titles[]={
    L"第一次见面",L"留一道门缝",L"小陀螺去哪里了",L"给家里腾个空",L"只剩一个好位子",
    L"分你一半",L"窗台上的雨",L"星星划过去了",L"别吵醒它",L"回家碰头",
    L"醒来的第一件事",L"风从窗边来",L"一片秋色",L"收下雪花",L"彩虹的另一端",
    L"一点一点的光",L"今夜有灯",L"地毯上的伴奏",L"和好如初",L"老地方",L"轻轻击掌"
};
static_assert(std::size(gestures)==HomeMoveCount&&std::size(titles)==TaleCount);
float sat(float x){return std::clamp(x,0.f,1.f);}
float smooth(float u){u=sat(u);return u*u*(3-2*u);}
float ramp(float u,float a,float b){return smooth((u-a)/(b-a));}
float pulse(float u,float a,float peak,float b){return ramp(u,a,peak)*(1-ramp(u,peak,b));}
float mix(float a,float b,float u){return a+(b-a)*u;}
HomeMove toyAct(int item){return HomeMove(SpinTop+item);}
std::wstring who(int i){return i?L"zy":L"Prune";}
float xBound(float x){return std::clamp(x,34.f,W-34.f);}
bool atHome(const State& s,int i){return s.pet[i].site==Inside&&s.pet[i].intent>=0;}
bool quiet(const State& s){return (s.focus&&s.prefs.focusQuiet)||s.busy||(s.fullscreen&&s.prefs.fullscreen);}
bool dark(const State& s){return s.phase==Midnight||s.phase==Dusk;}
bool doorAvailable(const State& s){
    return s.autonomous&&!s.fullscreen&&!s.busy&&!s.focus&&!s.invitation&&(s.open||s.prefs.autoDoor);
}
// The host excludes home residents from the desktop Mind tick. Here a nap,
// a quiet afternoon, an active climb and being left alone have different costs.
void indoorNeeds(const State& s,life::Life& life,int i,HomeMove step,float dt){
    auto& m=life.m[i];auto& n=m.needs;
    if(step==Sleep){
        n[life::Energy]=sat(n[life::Energy]+.020f*dt);
        n[life::Quiet]=sat(n[life::Quiet]-.009f*dt);
        return;
    }
    if(!s.autonomous)return;
    const auto& t=m.traits;
    const bool rest=step==Lounge||step==CurlUp||step==MoonBath||step==Read;
    const bool active=step==Stride||step==Travel||step==CozyPair||step==CozySolo;
    m.flinch=std::max(0.f,m.flinch-dt);
    n[life::Energy]=sat(n[life::Energy]+dt*(rest?.002f:-(.0007f+.0017f*active+.0005f*dark(s))));
    n[life::Quiet]=sat(n[life::Quiet]+dt*(rest?-.008f:.0006f+.001f*active+.0012f*life.activity));
    n[life::Social]=sat(n[life::Social]+dt*(.0007f+.0024f*t[life::Affection]+.001f*!atHome(s,1-i)));
    n[life::Curiosity]=sat(n[life::Curiosity]+dt*(.002f+.005f*t[life::Interest]));
    n[life::Play]=sat(n[life::Play]+dt*(.002f+.005f*t[life::Activity])*(dark(s)?.72f:1.f));
    n[life::Mood]=mix(n[life::Mood],i?.75f:.70f,1-std::exp(-dt*.009f));
}
// Logical Y distinguishes the living area and the foreground for the
// scheduler. Only the loft changes elevation. All distances below are in
// room units, before camera rotation. No screen projection enters the route.
constexpr float floorPlane=412.f,loftPlane=178.f;
// The rung is behind the torso. Keep enough clearance for the curved
// surface while the orbit or a skirt fold reaches back to it.
constexpr float rungZ=-38.f,ladderZ=space::ladder,loftLanding=space::loft,aisle=space::aisle,entryZ=36.f;
using space::supportY;
using space::supportZ;
// Fraction of the remaining path to cover this tick. This integrates the
// step's original easing curve without an extra origin in the save file.
float advance(float phase,float dtPhase,float start=0,float end=1){
    const float before=ramp(phase-dtPhase,start,end);
    return phase>=end?1.f:sat((ramp(phase,start,end)-before)/std::max(.000001f,1-before));
}
float rugRise(float x,float z,float center){
    const float dx=(x-center)/131.f,dz=(z-4)/100;
    return 3*(1-ramp(dx*dx+dz*dz,.54f,1));
}
float leg(float elapsed,float span,int i){
    const float v=sat(elapsed/span);
    float r=std::min(.28f,(i?.26f:.22f)/span);
    auto edge=[&](float z){z/=r;return r*z*z*z*(1-.5f*z);};
    return (v<r?edge(v):v>1-r?1-r-edge(1-v):v-.5f*r)/(1-r);
}
float travelDepth(int place,float x,float floor){
    if(floor==loftPlane)return loftLanding;
    if(x==ladder&&floor==door.y&&place==Bed)return ladderZ;
    if(place==Sofa||place==Cushion||place==Pouf)return aisle;
    if(place==FurnCount&&x>=100&&x<=332)return aisle;
    return place>=0&&place<FurnCount?supportZ[place]:entryZ;
}
void physicalStep(Person& p,HomeMove step,int destination,float targetY,
                  float fromY,float phase,float duration,float dt,float matX){
    const float d=dt/std::max(duration,.01f);
    auto depth=[&](float z,float fraction){
        // A short horizontal trip between a high shelf and the front
        // basket can span almost the entire room along the other axis.
        p.depth+=std::clamp((z-p.depth)*fraction,-425*dt,425*dt);
    };
    const bool valid=destination>=0&&destination<FurnCount;
    if(step==Travel){
        if(targetY==loftPlane)p.worldY=loftPlane;
        else{
            // Lift over the two-unit hem and step off it gradually when
            // approaching the plant stand or the inner lip of the doorway.
            float rise=rugRise(p.x,p.depth,matX);
            if(destination==Plant||destination==FurnCount)rise*=1-ramp(phase,.62f,.96f);
            p.worldY=mix(p.worldY,floorPlane-rise,std::max(1-std::exp(-dt*27),ramp(phase,.88f,.99f)));
        }
    }else if(step==Stride){
        const float progress=sat((p.y-loftPlane)/(door.y-loftPlane));
        const float end=1-ramp(progress,0,.177f);
        depth(mix(ladderZ,loftLanding,end),1);
        // Clear the leading edge before the weight passes over the apron.
        p.worldY=mix(loftPlane,floorPlane,std::clamp((progress-.145f)/.855f,0.f,1.f));
    }else if(step==Mount&&valid){
        const float f=advance(phase,d,.09f,.48f);
        p.worldY=mix(p.worldY,supportY[destination],f);
        depth(supportZ[destination],advance(phase,d,.22f,.84f));
    }else if(step==Dismount){
        const bool loft=targetY==loftPlane;
        // A redirected shelf climb also uses Dismount. Its land point is
        // under the shelf, never the similarly elevated mattress.
        bool shelf=targetY==door.y&&(targetY-fromY>35||p.depth<-83);
        if(!shelf)depth(loft?loftLanding:aisle,advance(phase,d,.12f,.79f));
        const float y=loft?loftPlane:floorPlane-rugRise(p.x,p.depth,matX);
        p.worldY=mix(p.worldY,y,advance(phase,d,.46f,.9f));
    }else if(p.furniture>=0&&p.furniture<FurnCount){
        depth(supportZ[p.furniture],1-std::exp(-dt*17));
        if(p.furniture==Shelf&&(step==PickUp||step==PutAway))
            p.worldY=floorPlane+p.y-door.y;
        else p.worldY=supportY[p.furniture];
    }else if(step==Beckon){
        depth(travelDepth(FurnCount,p.x,door.y),1-std::exp(-dt*17));
        p.worldY=floorPlane;
    }
    // Idle without a contact retains the position handed over by Transit.
}
void physicalToy(Person& p,const Person& friendPet,HomeMove step,float phase){
    if(p.toy<0){p.propY=p.propZ=0;return;}
    p.propY=p.worldY+(p.toyY-p.y);
    float carry=std::min(p.depth+31.f,200.f);
    if(step==PassTo){
        p.propZ=mix(carry,friendPet.depth+31.f,ramp(phase,.20f,.81f));
    }else{
        float contact=ramp(phase,.075f,.22f)*(1-ramp(phase,.765f,.916f));
        switch(step){
        case Balance:
            p.propZ=mix(carry,p.depth+1.8f*std::sin(phase*4*pi),p.weight);
            break;
        case Wish:case Shelter:
            p.propZ=mix(carry,p.depth+4,p.weight);break;
        case SpinTop:case DrumBeat:
            p.propZ=mix(carry,p.depth+9,contact);break;
        case Listen:case Smell:case GuideLight:case Chime:
            p.propZ=mix(carry,p.depth+13+3*std::sin(phase*4*pi),p.weight);break;
        case Sail:
            p.propZ=mix(carry,anchorDepth(Desk)+24,contact);break;
        case Fly:
            p.propZ=mix(carry,p.depth+27+11*std::sin(phase*4*pi),p.weight);break;
        default:p.propZ=carry;
        }
    }
}
}

const wchar_t* homeMoveName(int move){return move>=0&&move<HomeMoveCount?gestures[move]:L"";}
const wchar_t* taleName(int tale){return tale>=0&&tale<TaleCount?titles[tale]:L"";}
float WorldLife::random(){
    rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
    return (rng>>8)/16777216.f;
}

void WorldLife::story(State& s,life::Life& life,Tale tale,int actors,const std::wstring& text,bool good){
    const bool first=s.stories[tale]++==0;
    // A failed negotiation leaves time to cool off. Keep it until an
    // unoccupied moment, even if the pair briefly went to different rooms.
    if(tale==Rivalry&&!good){repairUntil=s.time+155;sharedAt=std::min(sharedAt,s.time+6);}
    if(tale==Peace)repairUntil=0;
    for(int k:{0,1})if(actors&(1<<k)){
        life.remember(k,"家园/"+std::to_string(tale),actors==3?1-k:k,good?.018f:-.02f,good?"有了新回忆":"改天再试");
        if(actors==3)life.m[k].needs[life::Social]=sat(life.m[k].needs[life::Social]-.14f);
    }
    if(actors==3){
        life.alter(life::Closeness,good?.016f:-.005f);
        life.alter(life::Trust,good?.012f:-.01f);
        life.alter(life::Friction,good?-.07f:.13f);
        if(good)life.alter(life::Duet,.02f);
    }
    // Throttle repeated notices independently from internal memories.
    if(!first&&(s.time<eventAt||s.time<last[tale]+5400||
       (!s.open&&random()>.085f)))return;
    if(first&&s.time+15<eventAt&&tale!=Find&&tale!=Stargaze&&tale!=Souvenir)return;
    last[tale]=s.time;
    eventAt=s.time+(first?28:s.open?990:2010);
    Event type=tale==Find?Discovery:tale==Souvenir?Gift:tale==Cover||tale==Stargaze||
        (tale>=Breeze&&tale<=Evening)?Environment:Story;
    s.emit(type,actors,titles[tale],text);
}

void WorldLife::weather(State& s,Weather w){
    if(w<Clear||w>Moonlight)return;
    if(w!=s.weather)s.weatherPower=0;
    s.weather=w;
    weatherStart=s.time;weatherPairAt=s.time+.24;
    weatherEnd=s.time+(w==Shooting?37+13*random():66+54*random());
    nextWeather=weatherEnd+(160+280*random())/(s.prefs.environment==2?1.8f:1.f);
    if(w!=Clear)restWeather[w]=weatherEnd+320;
    for(auto& a:r)a.noticed=Clear;
}
bool WorldLife::observeWeather(State& s,int actors,bool front){
    if(actors<1||actors>3||s.weather<=Clear||s.weather>Moonlight||
       !s.prefs.environment||s.editing||pair.lead>=0||queuedPair>=0)return false;
    for(int i:{0,1})if(actors&(1<<i)){
        const auto& a=r[i];const auto& p=s.pet[i];
        if(!a.inside||!atHome(s,i)||a.step!=Idle||a.plan.place>=0||a.next.place>=0||
           a.partner>=0||p.toy>=0||p.intent!=0)return false;
    }
    if(actors==3){
        pair={s.weather==Shooting||s.weather==Snow?1:0,-1,weatherTales[s.weather-1]};
        lastSharedWeather=s.weather;
    }
    for(int i:{0,1})if(actors&(1<<i)){
        auto& a=r[i];
        a.plan={front?Rug:Plant,-1,HomeMove(RainWatch+s.weather-1),actors==3?(i?1:-1):0};
        a.plan.sky=s.weather;a.plan.front=front;
        a.pause=0;a.lastFront=front;
        if(actors==3)a.partner=1-i;
    }
    return true;
}
void WorldLife::environment(State& s,life::Life& life,float dt){
    if(s.prefs.environment<=0){
        s.weather=Clear;s.weatherPower=0;nextWeather=s.time+60;return;
    }
    if(s.weather!=Clear&&s.time>=weatherEnd){
        bool rainbow=s.weather==Rain&&s.phase==Day&&random()<.4f;
        s.weather=Clear;s.weatherPower=0;
        if(rainbow)weather(s,Rainbow);
    }
    if(s.weather==Clear&&s.time>=nextWeather){
        // A weighted reservoir avoids selecting a rare night event in daylight.
        float total=0;
        Weather pick=Wind;
        for(int k=1;k<=Moonlight;++k){
            if(s.time<restWeather[k])continue;
            if((k==Shooting||k==Moonlight||k==Fireflies)&&!dark(s))continue;
            if(k==Rainbow&&dark(s))continue;
            float w=k==Shooting?.52f:k==Snow?.70f:k==Moonlight&&s.phase==Midnight?2.f:1.f;
            total+=w;
            if(random()*total<w)pick=Weather(k);
        }
        if(total)weather(s,pick);else nextWeather=s.time+50;
    }
    if(s.weather==Clear)return;
    const float peak=(s.prefs.environment==2?1.f:.78f)*(quiet(s)?.55f:1);
    const float target=peak*smooth(float((weatherEnd-s.time)/3.));
    s.weatherPower+=std::clamp(target-s.weatherPower,-.56f*dt,.37f*dt);
    for(int i:{0,1}){
        auto& m=life.m[i];
        if(s.weather==Rain||s.weather==Moonlight){
            m.needs[life::Quiet]=sat(m.needs[life::Quiet]+.0015f*dt);
        }else{
            const int n=s.weather==Wind||s.weather==Leaves?life::Play:life::Curiosity;
            m.needs[n]=sat(m.needs[n]+dt*.0025f*m.traits[life::Interest]);
        }
    }
}
void WorldLife::respond(State& s,bool accepted){
    if(!s.invitation)return;
    replyMask=s.inviter;answer=accepted;
    s.responses=std::clamp(s.responses+(accepted?1:-1),-5,5);
    inviteAt=s.time+(accepted?485:800)*(4-s.prefs.frequency)+random()*175;
    s.invitation=s.inviter=0;s.inviteTime=0;
}
void WorldLife::invitations(State& s,life::Life& life,float dt){
    if(replyMask){
        for(int i:{0,1})if(replyMask&(1<<i)){
            life.remember(i,answer?"你接受了邀请":"下次再来",2,answer?.062f:0);
            if(answer)life.m[i].needs[life::Social]=sat(life.m[i].needs[life::Social]-.22f);
        }
        if(answer)story(s,life,Welcome,replyMask,L"轻轻推开门，你也探头看了看。");
        replyMask=0;
    }
    const bool blocked=!s.autonomous||!s.prefs.frequency||s.focus||s.busy||s.fullscreen||
        s.open||s.editing||life.activity>.65f||!s.prefs.autoDoor;
    if(s.invitation){
        // An injected invitation has the same reservation priority as a
        // naturally selected invitation, even on the first tick after idle.
        if(s.inviteTime>=12.f)invitedAt=s.time;
        s.inviteTime=std::max(0.f,s.inviteTime-dt);
        if(blocked||s.inviteTime<=0){
            s.invitation=s.inviter=0;s.inviteTime=0;
            // Silence is not a refusal.
            inviteAt=std::max(inviteAt,s.time+180);
        }
        return;
    }
    if(blocked||s.time<inviteAt||life.link.active())return;
    int mask=0;
    for(int i:{0,1}){
        const auto& a=s.pet[i];const auto& mind=life.m[i];
        if(a.site==Inside&&(a.toy>=0||r[i].partner>=0||r[i].next.place>=0||
           r[i].step==PickUp||r[i].step==PutAway||r[i].step==CozySolo))continue;
        if((a.site==Desktop||a.site==Inside)&&!a.intent&&r[i].step!=Sleep&&!mind.sleeping&&
           mind.needs[life::Energy]>.18f&&mind.needs[life::Quiet]<.94f)mask|=1<<i;
    }
    if(!mask){inviteAt=s.time+40;return;}
    if(mask==3&&random()>.3f*life.bond[life::Trust]){
        float desire=life.m[1].needs[life::Social]-life.m[0].needs[life::Social];
        mask=random()<.66f+.28f*desire?2:1;
    }
    s.invitation=1;s.inviter=mask;s.inviteTime=12;
    invitedAt=s.time;
    inviteAt=s.time+(4-s.prefs.frequency)*(360+100*random())*std::clamp(1-.08f*s.responses,.72f,1.55f);
}

int WorldLife::drawPlay(int group){
    auto& b=plays[group];
    if(!b.remaining){
        for(int k=0;k<playsPerGroup;++k)b.ids[k]=playSlot(group,k);
        for(int k=playsPerGroup-1;k>0;--k)std::swap(b.ids[k],b.ids[int(random()*(k+1))]);
        if(b.ids.back()==b.last)std::swap(b.ids[0],b.ids.back());
        b.remaining=playsPerGroup;
    }
    return b.last=b.ids[--b.remaining];
}
bool WorldLife::perform(State& s,int id){
    if(id<0||id>=playCount||s.editing||pair.lead>=0||queuedPair>=0)return false;
    for(int i:{0,1}){
        if(playGroup(id)!=2&&i!=playGroup(id))continue;
        const auto& p=s.pet[i];const auto& a=r[i];
        if(!atHome(s,i)||p.toy>=0||p.play>=0||p.action==Sleep||
           a.step!=Idle||a.plan.place>=0||a.next.place>=0)return false;
    }
    if(playGroup(id)==2)queuedPair=id;
    else{
        auto& a=r[playGroup(id)];
        a.next={Rug,-1,CozySolo,0,true,id};a.pause=0;
    }
    return true;
}
void WorldLife::startPair(int id){
    pair={0,-1,Reunion};
    for(int k:{0,1}){
        auto& a=r[k];
        a.partner=1-k;a.pause=0;
        a.plan={Rug,-1,CozyPair,k?1:-1,id>=0,id};
    }
}
void WorldLife::use(State& s,int i,int place,int item){
    if(i<0||i>1||item>=ToyCount||item< -1||place>=FurnCount)return;
    if(place<0){if(item<0)return;place=playsAt[item];}
    queuedPair=-1;
    if(pair.lead>=0)cancelPair(s);
    // A prop cannot be pulled out of someone else's grip. Ask its current
    // holder to demonstrate it, even if the other character was selected.
    const auto& b=r[1-i];
    if(item>=0&&(s.pet[1-i].toy==item||b.plan.item==item||b.next.item==item))i=1-i;
    auto& p=s.pet[i];auto& a=r[i];
    a.next={place,item,item>=0?toyAct(item):onFurniture[place],0,true};
    a.pause=0;a.settleUntil=std::max(a.settleUntil,a.residence+20);
    if(p.site==Desktop)p.intent=1;
}
void WorldLife::peek(State& s,int i){
    if(i<0||i>1||!atHome(s,i)||s.editing)return;
    const auto& p=s.pet[i];auto& a=r[i];
    if(p.toy>=0||p.action==Sleep||a.partner>=0||a.step==Sleep||
       (a.plan.item>=0&&a.step!=Idle&&a.step!=Travel)||a.next.place>=0||a.plan.act==Beckon||a.step==Beckon)return;
    // The doorway occupies its own stretch of floor. Never credit furniture
    // preferences or wake a sleeper just to stage a greeting.
    a.next={FurnCount,-1,Beckon,0,true};
    a.pause=0;a.settleUntil=std::max(a.settleUntil,a.residence+19);
    a.quiet=float(invitedAt);
}
void WorldLife::begin(State& s,int i,HomeMove step,float duration,float x,float y){
    auto& p=s.pet[i];auto& a=r[i];
    // Draw at the seat, never while walking or waiting. Both partners
    // use the first resident's draw. Leave the behaviour RNG untouched.
    if(a.plan.sky!=Clear&&step==a.plan.act){
        const bool both=a.partner>=0;
        if(!both||!i){
            unsigned group=both?2:i;
            unsigned seed=unsigned(std::fmod(std::abs(weatherStart),86400.)*7)+
                unsigned(s.phase)*5+unsigned(a.plan.front)*2+unsigned(both?pair.lead:i);
            auto w=a.plan.sky;
            a.plan.motif=both?pane::choose(sharedViews,w,group,seed):
                              pane::choose(a.soloViews,w,group,seed);
            if(both)r[1].plan.motif=a.plan.motif;
        }
    }
    a.step=step;a.age=0;a.length=std::max(duration,.13f);
    a.fromX=p.x;a.fromY=p.y;a.targetX=x;a.targetY=y;
    if(step==Travel||step==Stride)a.face=x>p.x?1.f:-1.f;
    p.play=(step==CozySolo||step==CozyPair)?a.plan.play:-1;
    p.action=step;p.phase=p.weight=0;
}
void WorldLife::consider(State& s,life::Life& life,int i){
    auto& a=r[i];auto& p=s.pet[i];
    auto& b=r[1-i];const auto& q=s.pet[1-i];
    auto& m=life.m[i];const auto& n=m.needs;
    const bool hushed=quiet(s)||b.step==Sleep;
    const float drive=m.initiative(life.activity);
    const float fatigue=1-ramp(n[life::Energy],.18f,.42f);
    const float rest=1-n[life::Energy]+.46f*n[life::Quiet]+.21f*(s.phase==Midnight)+
        .24f*quiet(s)+.72f*fatigue;
    const float play=(n[life::Play]+m.traits[life::Activity]*.34f)*(.62f+.54f*drive);
    const float seek=n[life::Curiosity]+m.traits[life::Interest]*.32f;
    float score=-5;
    auto offer=[&](int place,int toy,HomeMove move,float benefit){
        if(place==Rug&&b.plan.act==CozySolo)return;
        if(toy>=0&&(q.toy==toy||b.plan.item==toy||b.next.item==toy))return;
        if(hushed&&(move==DrumBeat||move==Chime||move==SpinTop||move==BouncePouf||move==PatRug))return;
        float u=benefit+.25f*p.likes[place]+.52f*random();
        if(toy>=0){
            u+=.23f*p.favorites[toy];
            // Novelty never disappears completely once favourites have formed.
            if(random()<.12f)u+=.32f*(1-p.favorites[toy]);
        }
        if(q.site==Inside&&(q.furniture==place||b.plan.place==place))u-=place==Sofa||place==Bed?.05f:.59f;
        const int layer=s.furniture[place].tier;
        u-=.058f*std::abs(tierAt(p.y)-layer);
        if(layer==1)u+=.15f;
        if((i&&place==Pouf)||(!i&&place==Cushion))u+=.09f;
        if(move==a.last)u-=.85f;
        if(move==a.previous)u-=.33f;
        if(u>score){score=u;a.plan={place,toy,move};}
    };
    offer(Bed,-1,Sleep,rest+.19f*(n[life::Energy]<.24f)-.22f);
    offer(Pouf,-1,BouncePouf,play*.69f);
    offer(Lamp,-1,SwitchLamp,.42f*seek+.36f*dark(s));
    offer(Sofa,-1,Lounge,.73f*rest+.13f*n[life::Social]);
    offer(Rug,-1,PatRug,.52f*play+.26f*life.activity);
    offer(Plant,-1,TendPlant,.58f*seek+.12f*(s.phase==Dawn));
    offer(Shelf,-1,Polish,.53f*seek+.23f*m.traits[life::Patience]+.13f*(tierAt(p.y)==1));
    offer(Chest,-1,Sort,.42f*play+.31f*seek);
    // Give an unfamiliar hand dock a first look before familiarity with
    // the cushions dominates every quiet decision.
    const float dockNovelty=.29f*(1-ramp(p.likes[Desk],.02f,.10f));
    offer(Desk,-1,Draw,.57f*seek+.25f*n[life::Quiet]+(!i?.31f+dockNovelty:0));
    if(!i&&!quiet(s))offer(Rug,-1,HandWave,.51f*seek+.46f*play+.06f);
    offer(Cushion,-1,CurlUp,.71f*rest+.25f*(n[life::Mood]<.6f));
    if(s.phase==Dawn)offer(Rug,-1,Stretch,1.02f);
    if(s.weather!=Clear&&s.weatherPower>.08f&&s.weather!=a.noticed&&
       weatherEnd-s.time>10&&n[life::Energy]>.24f){
        int w=s.weather-1;
        // Visiting a window uses a real floor spot. When the other one is
        // already reserved, take the free view instead of stacking bodies.
        bool front=b.plan.sky!=Clear?!b.plan.front:random()<(a.lastFront?.31f:.67f);
        auto action=HomeMove(RainWatch+w);
        offer(front?Rug:Plant,-1,action,1.27f+.29f*seek+.13f*n[life::Mood]);
        if(a.plan.act==action){a.plan.front=front;a.plan.sky=s.weather;}
        if(!hushed)offer(playsAt[weatherToy[w]],weatherToy[w],toyAct(weatherToy[w]),.78f+.21f*seek);
    }
    if(!hushed&&s.time>=a.searchAfter&&n[life::Curiosity]>.29f){
        for(auto& corner:s.keepsakes.spot)if(corner.toy>=0){
            offer(toyStorage(corner.toy),corner.toy,Search,1.08f+.21f*seek);
        }
    }
    // The common rug is a real reservation. A nearby nap or demonstration
    // leaves the floor quiet and never displaces a sleeping companion.
    if(!hushed&&s.time>=a.nextPlay&&n[life::Energy]>.18f&&b.plan.place!=Rug&&
       q.play<0&&b.next.place!=Rug&&q.toy<0&&random()<(s.open?.68f:.42f))
        offer(Rug,-1,CozySolo,.76f+.32f*play+.22f*seek+.15f*s.open);
    for(int k=0;k<ToyCount;++k){
        if(s.keepsakes.where(k)>=0)continue;
        const bool calm=k==Book||k==Shell||k==Flower||k==Lantern||k==Star;
        if(quiet(s)&&!calm)continue;
        float u=calm?.37f*seek+.31f*rest:.46f*play+.25f*seek;
        if((k==Book&&!i)||(k==Kite&&i))u+=.08f;
        if(k==Lantern&&dark(s))u+=.11f;
        if(k==Drum)u+=.28f*m.recall("专注完成",life.now);
        offer(playsAt[k],k,toyAct(k),u);
    }
    // The door is not a furniture index. Opening this option doesn't
    // displace the best indoor plan unless going outside wins on utility.
    if(doorAvailable(s)&&a.residence>=a.settleUntil&&n[life::Energy]>.26f&&n[life::Quiet]<.89f){
        // A greeting or furniture request postpones going out, but does
        // not reset how long this visit has felt. Otherwise a well-rested
        // pet can be kept inside by successive short invitations.
        const float novelty=.78f*ramp(a.residence,0,164)+.44f*ramp(a.residence,150,320);
        const float change=novelty*(1-fatigue);
        const float company=q.site==Desktop?n[life::Social]*life.bond[life::Closeness]:0;
        const float outside=.22f+.75f*drive+.24f*seek+.16f*play+.19f*company+
            .14f*n[life::Energy]+change+.51f*m.draw()-.28f*n[life::Quiet]-
            .14f*dark(s)-.12f*p.habits[s.phase]-.15f*(s.weather==Rain||s.weather==Snow)-
            .35f*fatigue;
        if(outside>score){
            a.plan={FurnCount,-1,Idle};
            m.reason=company>.42f?"想去桌面找同伴":drive>.65f?"精力充足，出去转转":"换个地方探索";
        }
    }
}
// The reading area and the rug share a floor. The short ladder on the
// left is the only transfer that needs exclusive use.
bool WorldLife::approach(State& s,int i,float x,float y,int place,float tempo){
    auto& p=s.pet[i];auto& a=r[i];
    int here=tierAt(p.y),there=tierAt(y);
    const float floor=floorY(here);
    const float contact=a.plan.card?-125.f:place>=0&&place<FurnCount?supportZ[place]:travelDepth(place,x,door.y);
    if(std::abs(x-p.x)<.5f&&std::abs(y-p.y)<.5f&&std::abs(p.depth-contact)<.5f)return true;
    p.furniture=-1;
    if(std::abs(p.y-floor)>.5f){
        // Wait on the cushion if a companion is just crossing the landing.
        const auto& b=r[1-i];
        if(here!=0&&atHome(s,1-i)&&b.step==Travel&&b.targetY>200){
            auto occupied=space::Box{p.x-52,p.x+52,p.depth-51,aisle+52,0,0,0};
            auto& other=s.pet[1-i];
            if(occupied.crosses({other.x,other.depth},{b.targetX,b.targetZ})){
                a.pause=.1f;return false;
            }
        }
        begin(s,i,Dismount,.45f,p.x,floor);return false;
    }
    const bool transit=(here==0)!=(there==0);
    float target=transit?ladder:x;
    const float ground=transit?(here==2?door.y:floor):floorY(there);
    if(transit){
        const auto& other=r[1-i];
        if(atHome(s,1-i)&&(other.step==Stride||
           (other.step==Travel&&other.targetX==ladder)||
           (std::abs(s.pet[1-i].x-ladder)<2&&other.step==Idle&&other.plan.place>=0&&
            (i==1||std::abs(p.x-ladder)>2)))){
            a.pause=.15f;return false;
        }
    }
    float targetZ=a.plan.card&&!transit?-125.f:travelDepth(place,target,ground);
    if(here!=0){
        space::Floor map(s,i);
        auto& other=s.pet[1-i];auto& busy=r[1-i];
        const bool together=atHome(s,1-i);
        // The single-file access to the high shelf stays reserved until
        // the climbing resident has come back down and left the aisle.
        bool incoming=place==Shelf&&p.depth>=0&&!transit;
        bool usingShelf=other.depth<0&&other.x>275&&
            (busy.step==PickUp||busy.step==PutAway||busy.step==Polish||
             (busy.step==Travel&&busy.targetZ>=0)||other.toy>=0);
        if(incoming&&together&&usingShelf){
            // If the other pet needs our old spot (for example to read the
            // book it just picked up), make room instead of waiting on it.
            if(p.x<146&&p.depth>96){a.pause=.13f;return false;}
            target=118;targetZ=109;
        }
        Point reserved{};
        if(together&&busy.step==Travel&&busy.targetY>200)reserved={busy.targetX,busy.targetZ};
        if(together&&busy.plan.berth&&busy.plan.floor!=0&&busy.step!=Travel)
            reserved={float(busy.plan.berth),busy.plan.sky!=Clear?supportZ[busy.plan.place]:
                busy.plan.floor==1?aisle:other.depth};
        if(together&&busy.step==Dismount)reserved={other.x,aisle};
        if(together&&other.worldY>365&&busy.step!=Wait&&
           (busy.step!=Idle||(busy.plan.place>=0&&a.restTime<.85f))&&
           std::hypot(p.x-other.x,p.depth-other.depth)>52&&
           std::hypot(target-other.x,targetZ-other.depth)<51&&
           !(busy.step==Travel&&std::hypot(busy.targetX-other.x,busy.targetZ-other.depth)>65)){
            a.pause=.11f;return false;
        }
        auto v=map.waypoint({p.x,p.depth},{target,targetZ},together?&other:nullptr,reserved);
        target=v.x;targetZ=v.y;
        if(together&&busy.step==Travel&&busy.targetY>200&&
           std::hypot(target-busy.targetX,targetZ-busy.targetZ)<52){
            a.pause=.08f;return false;
        }
        if(together&&busy.step!=Travel&&other.worldY>362&&
           std::hypot(p.x-other.x,p.depth-other.depth)>52){
            space::Box blocker{other.x-51,other.x+51,other.depth-51,other.depth+51,0,0,0};
            if(!blocker.inside({p.x,p.depth})&&blocker.crosses({p.x,p.depth},v)&&busy.step!=Idle&&busy.step!=Wait){
                a.pause=.12f;return false;
            }
        }
    }
    const float dx=target-p.x,dz=targetZ-p.depth;
    const float direct=std::hypot(dx,dz);
    float distance=std::max(direct,std::hypot(dx,ground-p.y));
    if(distance>.5f){
        a.fromZ=p.depth;a.targetZ=targetZ;
        a.travelYaw=std::atan2(dx,dz);
        a.arcX=a.arcZ=0;
        // The complete swept footprint has been checked. An untested
        // bow at this point would steer a clear leg back into the shelf.
        const bool hurry=a.plan.act==Beckon;
        const float pace=hurry?(i?137.f:165.f):(i?109.f:151.f)*tempo;
        a.lengthXZ=std::hypot(direct,2.1f*std::hypot(a.arcX,a.arcZ));
        const float turn=std::abs(a.travelYaw)/pi;
        const float spin=a.lengthXZ/25.9f;
        // Preserve the direction of angular momentum until translation
        // stops. Only then can a partial turn settle into the front pose.
        a.rollEnd=std::remainder(spin,2*pi);
        a.pre=i?.10f+.24f*turn:.148f;
        a.post=i?.14f+.24f*turn:.16f+.151f*std::abs(a.rollEnd);
        const float seconds=a.pre+.20f+distance/(pace*(quiet(s)?.81f:1.f))+a.post;
        // Both paths have explicit clocks. Wait before pushing off if the
        // two swept capsules would occupy the same time and place.
        const auto& b=r[1-i];
        if(here!=0&&atHome(s,1-i)&&b.step==Travel&&b.targetY>200){
            const float startGap=std::hypot(p.x-s.pet[1-i].x,p.depth-s.pet[1-i].depth);
            for(float t=.02f;t<std::min(seconds,b.length-b.age);t+=.035f){
                const float f=leg(t-a.pre,seconds-a.pre-a.post,i);
                const float g=leg(b.age+t-b.pre,b.length-b.pre-b.post,1-i);
                const float span=std::hypot(p.x+f*dx-mix(b.fromX,b.targetX,g),p.depth+f*dz-mix(b.fromZ,b.targetZ,g));
                if(span<std::min(53.f,startGap-.2f)){a.pause=.09f;return false;}
            }
        }
        begin(s,i,Travel,seconds,target,ground);
        return false;
    }
    if(transit){
        float level=floorY(there==0?0:1);
        const float pace=(i?129.f:156.f)*(quiet(s)?.84f:1.f)*tempo;
        begin(s,i,Stride,.46f+std::abs(level-floor)/pace,ladder,level);
        a.face=-1;return false;
    }
    begin(s,i,Mount,.53f,x,y);return false;
}
void WorldLife::route(State& s,life::Life& life,int i){
    auto& a=r[i];auto& p=s.pet[i];auto& b=r[1-i];auto& q=s.pet[1-i];
    // Sample at the start of each leg. Never retime a trajectory that the
    // companion already checked against its own swept footprint.
    float tempo=s.autonomous&&!a.plan.direct?life.m[i].walkingTempo(life.activity):1.f;
    if(a.plan.card){
        if(!s.watchingRoom()||!s.souvenirDue||s.invitation||p.intent){
            a.plan={};a.pause=.38f;return;
        }
        // Adjacent landings below the pinned photograph. Keep the first
        // visitor's spot clear when the other resident arrives much later.
        const float x=i?205.f:261.f;
        a.plan.floor=1;a.plan.berth=short(x);
        if(!approach(s,i,x,door.y,Plant,tempo))return;
        a.face=i?1:-1;p.furniture=-1;a.working=true;
        begin(s,i,Polish,i?3.84f:2.85f,p.x,p.y);
        return;
    }
    if(a.plan.place==FurnCount){
        const bool greet=a.plan.act==Beckon;
        if(!greet&&(!doorAvailable(s)||life.m[i].needs[life::Energy]<.21f)){
            a.plan={};a.pause=.32f;return;
        }
        // Leave a passage outside the other resident’s swept footprint,
        // even if zy reaches the inner slot first.
        const float dock=i?116.f:56.f;
        const float x=greet?(doorFor(s).x>W/2?W-dock:dock):doorFor(s).x;
        a.plan.berth=short(x);a.plan.floor=1;
        if(!approach(s,i,x,door.y,FurnCount,tempo))return;
        p.furniture=-1;
        if(!greet){
            a.plan={};
            p.intent=-1;
            return;
        }
        a.face=doorFor(s).x>W/2?1.f:-1.f;a.working=true;a.quiet=float(invitedAt);
        begin(s,i,Beckon,i?4.32f:4.83f,x,door.y);return;
    }
    const bool put=p.toy>=0&&p.toy!=a.plan.item;
    const bool get=!put&&a.plan.item>=0&&p.toy<0&&a.plan.act!=Search;
    const int item=put?p.toy:a.plan.item;
    const int place=put||get?toyStorage(s,item):a.plan.place;
    const bool single=pair.event==Rivalry&&a.partner>=0&&(pair.favored==Pouf||pair.favored==Cushion);
    if(place<0)return;
    if(get&&q.toy==item){
        if(a.partner>=0)cancelPair(s);
        a.plan={};a.pause=.5f;return;
    }
    auto f=s.furniture[place];
    float off=clearance[place];
    if(off>0)off*=f.x>W/2?-1:1;
    // Each has a pillow. Leave the other one free even when arriving first.
    // Picking an object from a basket still uses the basket contact below.
    if(place==Bed||place==Sofa)off=(i?1.f:-1.f)*(place==Bed?32.f:29.f);
    if(put||get){
        const float offset=toyHome(s,item).x-f.gx();
        // The upper row is reached from a continuous lip on the cabinet.
        // Leave the picked slot exposed to the side of the head.
        off=place==Rug?offset:place==Shelf?(i?(offset>0?9.f:offset<0?-9.f:-14.f):-71.f):
            (i?offset*.52f:(place==Chest?-69.f:70.f));
    }
    float target=xBound(f.gx()+off);
    const bool solo=a.plan.act==CozySolo;
    if(solo&&atHome(s,1-i)){
        // Leave space for the other body and its hand, even directly in
        // front of the sofa. Never move the companion to manufacture space.
        float other=b.plan.berth?float(b.plan.berth):q.x;
        if(std::abs(other-f.gx())<91)target=xBound(f.gx()+(other<f.gx()?47.f:-47.f));
    }
    const bool sideBySide=!put&&!get&&a.plan.slot;
    if(sideBySide)target=xBound(f.gx()+a.plan.slot*(a.plan.act==CozyPair?36.f:place==Sofa?29.f:32.f));
    if(single)target=s.furniture[pair.favored].gx();
    if(a.plan.sky!=Clear&&!put&&!get){
        const float half=sideBySide?(a.plan.sky==Moonlight?30.f:35.f):19.f;
        // Stand just to the right of the foreground tea tray. The front
        // pane's centre line otherwise hides a third of Prune at zero yaw.
        target=(a.plan.front?234.f:238.f)+(i?half:-half);
    }
    // A prop is reached from its own docking spot, never from a berth
    // reserved for an unrelated activity by the previous trip.
    const float height=put||get?0:seat[place];
    const float y=f.y()-height;
    // Reserve a second berth instead of competing for the same contact
    // point. Sleeping or stationary residents never get pushed off seats.
    const bool booked=b.plan.berth!=0&&b.plan.floor==f.tier;
    const float occupied=booked?float(b.plan.berth):q.x;
    const bool blocked=atHome(s,1-i)&&std::abs(occupied-target)<54&&
        (booked||(std::abs(q.y-y)<42&&b.step!=Travel&&b.step!=Stride&&b.step!=Mount&&b.step!=Dismount));
    if(a.plan.berth&&a.plan.floor==f.tier&&std::abs(a.visited-f.gx())<.01f)target=float(a.plan.berth);
    else if(solo&&blocked){
        target=xBound(occupied+(occupied<f.gx()?74.f:-74.f));
    }else if(!sideBySide&&blocked&&!single){
        if((place==Sofa||place==Bed)&&q.furniture!=place&&!booked){
            // A passing or idle companion can be on the rug in front of the
            // cushion. Keep the reserved pillow within the furniture footprint.
            const float other=xBound(f.gx()-off);
            if(std::abs(other-occupied)>std::abs(target-occupied))target=other;
        }else if((place==Sofa||place==Bed||place==Rug)&&std::abs(occupied-f.gx())<64)
            target=xBound(occupied+((occupied>f.gx())?-56:56));
        else if(off){
            const float left=xBound(occupied-57),right=xBound(occupied+57);
            target=std::abs(left-f.gx())<std::abs(right-f.gx())?left:right;
            if(std::abs(target-occupied)<54)target=target==left?right:left;
        }
        else if(!put&&!get&&!a.plan.direct){
            if(b.step==Sleep){a.plan={};a.pause=1.4f;return;}
            a.plan={Rug,-1,YieldSeat,(q.x>=s.furniture[Rug].gx()?-1:1)};
            if(b.step!=Sleep){
                bool polite=life.bond[life::Trust]+.28f*random()>.76f;
                story(s,life,Rivalry,3,who(i)+(polite?L"也看中了这里，想了想又把位置留给了朋友。":
                    L"没抢到心仪的位置，有点不开心。"),polite);
            }
            a.pause=.2f;return;
        }else target=xBound(occupied+(occupied>W/2?-57:57));
    }
    if(put||get)target=std::clamp(f.gx()+off,46.f,386.f);
    if(place==Plant)target=std::max(target,200.f);
    if(place==Desk&&!put&&!get&&a.plan.act!=Search)target=f.gx()+(i?-8.f:66.f);
    if(place!=Bed&&place!=Sofa&&place!=Cushion&&place!=Pouf){
        auto clear=space::Floor(s,i).nearest({target,supportZ[place]});
        target=clear.x;
    }
    // Resolve this destination once. Re-evaluating after every step makes
    // simultaneous arrivals mirror one another and swap sides endlessly.
    a.plan.berth=short(std::lround(target));
    target=float(a.plan.berth);
    a.plan.floor=short(f.tier);
    a.visited=f.gx();
    if(!approach(s,i,target,y,place,tempo))return;
    const float x=target;
    p.furniture=place;a.visited=f.gx();
    a.face=sideBySide?-float(a.plan.slot):off!=0?(target<f.gx()?1.f:-1.f):(target>W/2?-1.f:1.f);
    if(put||get){
        if(get)p.toy=item;
        const float reach=place==Shelf?(i?(item<6?5.35f:3.72f):2.52f):
            (i?2.14f:1.81f);
        begin(s,i,get?PickUp:PutAway,reach,p.x,p.y);return;
    }
    if(a.partner>=0){
        pair.ready|=1u<<i;begin(s,i,Wait,1.8f,p.x,p.y);return;
    }
    const auto move=a.plan.act;
    if(move==CozySolo){
        if(a.plan.play<0)a.plan.play=drawPlay(i);
        a.working=true;
        begin(s,i,move,6.f,x,y);return;
    }
    float seconds=4.7f+random()*2.5f;
    if(move==Sleep){
        const bool joined=r[1-i].step==Sleep&&s.pet[1-i].site==Inside;
        seconds=life.m[i].napSeconds(s.hour,random(),joined,true);
        loftSleep.choose(life,s.hour,i,joined);
    }
    if(move==CurlUp||move==Lounge||move==Read)seconds=7+random()*5;
    if(move==SwitchLamp||move==YieldSeat)seconds=3.5f;
    a.working=true;
    begin(s,i,move,move==Sleep?seconds:a.plan.sky!=Clear?pane::durations[a.plan.sky]*(i?.97f:1.03f):
          seconds*(i?.93f:1.08f),x,y);
}

void WorldLife::cancelPair(State& s){
    pair={};
    for(int i:{0,1}){
        auto& a=r[i];a.partner=-1;a.plan={};a.working=false;s.pet[i].play=-1;
        if(a.step!=Travel&&a.step!=Stride&&a.step!=Mount&&a.step!=Dismount&&a.step!=PutAway&&a.step!=PickUp){
            a.step=Idle;a.age=0;s.pet[i].action=Idle;a.pause=.12f;
        }
    }
}
// Each resident makes a bid using its own Mind stream. After saying
// "later" the recipient has the initiative to come back when rested.
int WorldLife::propose(const State& s,life::Life& life,bool sky,bool repair){
    float best=0;
    int lead=-1;
    for(int i:{0,1}){
        auto& m=life.m[i];const auto& n=m.needs;
        if(n[life::Energy]<=.24f||n[life::Quiet]>.86f||m.flinch>.20f)continue;
        const float curiosity=sky?.23f*n[life::Curiosity]+.08f*(s.weather==Shooting):
            .13f*n[life::Play]+.07f*s.open;
        const float bid=.09f+.26f*n[life::Social]+.19f*m.traits[life::Affection]+
            .20f*m.initiative(life.activity)+.12f*life.bond[life::Trust]+curiosity-
            .22f*n[life::Quiet]+.44f*repair+.18f*m.recall("小屋/等我一下",life.now)-
            .36f*m.recall("小屋/留点空间",life.now)-.16f*(sky&&s.weather==lastSharedWeather)-
            .90f*m.draw();
        if(bid>best){best=bid;lead=i;}
    }
    return lead;
}
bool WorldLife::agree(const State& s,life::Life& life,int lead,HomeMove response,Weather sky){
    // No resource, seat or route is assigned during the decision. A
    // refusal never costs trust, even after a quarrel or during a meteor.
    const int j=1-lead;
    auto& m=life.m[j];const auto& n=m.needs;
    const bool repair=response==CurlUp;
    const bool energetic=response==CozyPair||response==PatRug||response==Sort;
    const float affinity=sky!=Clear?.22f*n[life::Curiosity]:repair?.30f:
        energetic?.20f*(n[life::Play]-.35f):.10f*(1-n[life::Energy]);
    const float interest=.13f+.28f*n[life::Social]+.32f*m.initiative(life.activity)+
        .14f*m.traits[life::Affection]+.22f*life.bond[life::Trust]+.08f*life.bond[life::Duet]+
        affinity-.24f*n[life::Quiet]-.19f*life.bond[life::Friction];
    const bool refuse=n[life::Energy]<=.24f||n[life::Quiet]>.86f||interest<.32f;
    if(!refuse&&n[life::Energy]>(energetic?.39f:.32f)&&n[life::Quiet]<.72f&&
       m.flinch<=.20f&&m.draw()<interest){
        life.m[lead].reason=sky==Clear?"邀同伴一起活动":"想让同伴也看看窗外";
        m.reason=repair?"愿意靠近和好":sky!=Clear?"一起去窗边看看":"接受同伴的邀请";
        return true;
    }
    const char* reply=refuse?"我想自己休息":"待会儿再来";
    m.reason=reply;
    life.remember(j,refuse?"小屋/婉拒":"小屋/等我一下",lead,0,reply);
    life.remember(lead,"小屋/留点空间",j,0,reply,refuse?1.f:.48f);
    sharedAt=s.time+(refuse?55:14)+8*m.draw();
    weatherPairAt=sharedAt;
    return false;
}
void WorldLife::coordinate(State& s,life::Life& life,float dt){
    if(pair.lead>=0){
        pair.elapsed+=dt;
        if(!atHome(s,0)||!atHome(s,1)||pair.elapsed>(pair.response?44:36)){
            cancelPair(s);sharedAt=s.time+30;return;
        }
        if(pair.ready==3&&r[0].step==Wait&&r[1].step==Wait){
            bool duet=r[0].plan.act==CozyPair;
            if(duet&&r[0].plan.play<0)r[0].plan.play=r[1].plan.play=drawPlay(2);
            float duration=r[0].plan.sky!=Clear?pane::durations[r[0].plan.sky]+.38f:
                duet?6.f:pair.event==Souvenir?3.3f:6.5f;
            for(int k:{0,1}){
                auto& a=r[k];a.working=true;
                begin(s,k,a.plan.act,duration,s.pet[k].x,s.pet[k].y);
            }
        }
        return;
    }
    if(queuedPair>=0){
        if(atHome(s,0)&&atHome(s,1))startPair(queuedPair);
        queuedPair=-1;return;
    }
    if(!s.autonomous||!atHome(s,0)||!atHome(s,1)||quiet(s)||s.invitation)return;
    for(int i:{0,1}){
        const auto& a=r[i];
        if(a.next.place>=0||s.pet[i].toy>=0||a.step==Sleep||a.plan.act==Sleep||
           s.pet[i].intent!=0||a.plan.direct)return;
    }
    if(s.weather!=Clear&&s.time>=weatherPairAt&&weatherEnd-s.time>12&&
       s.weatherPower>.08f&&r[0].noticed!=s.weather&&r[1].noticed!=s.weather&&
       life.bond[life::Friction]<.10f&&r[0].step==Idle&&r[1].step==Idle&&
       r[0].plan.place<0&&r[1].plan.place<0){
        weatherPairAt=s.time+13;
        const int lead=propose(s,life,true,false);
        if(lead>=0){
            if(agree(s,life,lead,HomeMove(RainWatch+s.weather-1),s.weather)&&
               observeWeather(s,3,random()<(r[lead].lastFront?.29f:.71f)))pair.lead=lead;
            return;
        }
    }
    if(s.time<sharedAt)return;
    for(int k:{0,1}){
        const auto& here=r[k];
        // If a companion is already taking a bow, wait for the nearby
        // closing beat rather than beginning a new routine over them.
        if(here.step!=Idle||here.plan.place>=0){
            float left=here.length-here.age;
            auto& other=r[1-k];
            if(here.working&&left>0&&left<1.85f&&other.step==Idle&&
               other.plan.place<0&&other.next.place<0&&s.pet[1-k].toy<0)
                other.pause=std::max(other.pause,left+.2f);
            return;
        }
    }
    sharedAt=s.time+24+random()*15;
    const bool friction=s.time<repairUntil||life.bond[life::Friction]>.07f;
    const int i=propose(s,life,false,friction);
    if(i<0)return;
    const auto& a=life.m[i];const auto& b=life.m[1-i];
    const bool repair=friction||b.needs[life::Mood]<.5f;
    int place=Sofa,item=-1;
    Tale focus=Reunion;
    HomeMove giver=Lounge,friendMove=Lounge;
    auto favorite=[](const auto& v){return int(std::max_element(v.begin(),v.end())-v.begin());};
    int best=favorite(s.pet[0].likes);
    bool rival=(best==Sofa||best==Cushion||best==Pouf||best==Rug||best==Bed)&&
        best==favorite(s.pet[1].likes)&&std::min(s.pet[0].likes[best],s.pet[1].likes[best])>.15f;
    if(repair){
        focus=Peace;giver=Comfort;friendMove=CurlUp;
    }else if(s.weather==Rain&&r[0].noticed!=Rain&&r[1].noticed!=Rain){
        focus=Cover;giver=Shelter;item=Umbrella;friendMove=RainWatch;
    }
    else if(a.recall("家园/4",life.now)>.18f&&random()<.7f){
        focus=Peace;giver=Comfort;friendMove=CurlUp;
    }
    else if(a.needs[life::Energy]>.36f&&random()<(s.open?.58f:.37f)){
        if(agree(s,life,i,CozyPair)){startPair(-1);pair.lead=i;}
        return;
    }
    else if(!dark(s)&&random()<.10f+.28f*s.pet[i].favorites[Drum]+.12f*life.bond[life::Duet]){
        focus=Accompaniment;place=Rug;giver=DrumBeat;item=Drum;friendMove=PatRug;
    }
    else if(random()<.30f){
        focus=Handshake;place=Rug;giver=i?FollowHand:HandWave;friendMove=i?HandWave:FollowHand;
    }
    else if(rival&&random()>.43f){
        focus=Rivalry;place=best;giver=YieldSeat;
        if(best==Cushion||best==Pouf)friendMove=CurlUp;
    }
    else if(random()<.40f){focus=Souvenir;giver=PassTo;friendMove=Receive;
        item=favorite(s.pet[i].favorites);
        if(s.pet[i].favorites[item]==0)item=int(random()*ToyCount);
    }else if(random()<.52f){focus=Tidy;place=Rug;giver=Sweep;friendMove=Sort;}
    if(!agree(s,life,i,friendMove))return;
    pair={i,item,focus};
    if(focus==Rivalry)pair.favored=place;
    for(int k:{0,1}){
        r[k].partner=1-k;r[k].pause=0;
        if(focus==Rivalry&&(place==Cushion||place==Pouf)){
            // One resident occupies the pad, the other rests directly in front of it.
            r[k].plan={k?Rug:place,-1,k?CurlUp:YieldSeat};
        }else r[k].plan={place,k==i?item:-1,k==i?giver:friendMove,k?1:-1};
    }
}
void WorldLife::complete(State& s,life::Life& life,int i){
    auto& a=r[i];auto& p=s.pet[i];auto& b=r[1-i];
    const auto step=a.step;
    a.step=Idle;a.age=0;p.action=Idle;
    if(step==CozySolo||step==CozyPair){
        if(p.play>=0)life.remember(i,"小屋/绒毯/"+std::to_string(p.play),a.partner>=0?1-i:i,.025f);
        p.play=-1;a.nextPlay=s.time+15+random()*9;
    }
    if(step==Travel||step==Stride||step==Mount||step==Dismount){
        p.x=a.targetX;p.y=a.targetY;return;
    }
    if(step==Wait)return;
    if(step==Polish&&a.plan.card){
        s.keepsakes.ceremony[i]=0;
        a.plan={};a.working=false;a.pause=1.8f;return;
    }
    if(step==Beckon){
        a.plan={};a.working=false;a.pause=.6f;return;
    }
    if(step==PutAway){
        int spot=s.keepsakes.where(p.toy);
        if(spot>=0){
            bool saw=atHome(s,1-i)&&b.step!=Sleep&&std::abs(s.pet[1-i].x-p.x)<181;
            s.keepsakes.spot[spot].seen=(1<<i)|(saw?2>>i:0);
        }
        a.plan.berth=0;p.toy=-1;p.toyScale=0;if(a.plan.place<0)a.pause=1.4f;return;}
    if(step==PickUp){
        int spot=s.keepsakes.where(p.toy);
        if(spot>=0)s.keepsakes.spot[spot]={};
        a.plan.berth=0;
        if(p.toy>=0&&p.favorites[p.toy]==0){
            story(s,life,Find,1<<i,who(i)+L"从"+furnName(toyStorage(p.toy))+L"取出了"+toyName(p.toy)+L"，打算试试看。");
            p.favorites[p.toy]=.025f;
        }
        return;
    }
    if(!a.working)return;
    a.working=false;
    auto& m=life.m[i];auto& n=m.needs;
    const int item=a.plan.item,place=a.plan.place;
    a.previous=a.last;a.last=step;
    auto learn=[](float& x,float rate){x=sat(x+(1-x)*rate);};
    // Reinforce only completed use. Walking past a place never creates a preference.
    if(place>=0){
        for(auto& x:p.likes)x*=.988f;
        learn(p.likes[place],a.plan.direct?.21f:.095f);
    }
    if(item>=0&&step!=Search){
        for(auto& x:p.favorites)x*=.994f;
        learn(p.favorites[item],a.plan.direct?.24f:.14f);
    }
    learn(p.habits[s.phase],.04f);
    const bool relaxing=step==Sleep||step==CurlUp||step==Lounge||step==MoonBath;
    n[life::Mood]=sat(n[life::Mood]+.024f);
    n[life::Curiosity]=sat(n[life::Curiosity]-(item>=0?.29f:.12f));
    n[life::Play]=sat(n[life::Play]-(relaxing?.035f:.19f));
    if(relaxing){
        n[life::Quiet]=sat(n[life::Quiet]-.43f);
        n[life::Energy]=sat(n[life::Energy]+(step==Sleep?.23f:.11f));
    }
    if(a.partner>=0){
        pair.done|=1u<<i;
        if(pair.done!=3)return;
        int lead=pair.lead;
        std::wstring detail;
        switch(pair.event){
        case Souvenir:{
            if(pair.response==2){
                detail=who(lead)+L"有点困了，抱紧"+toyName(pair.item)+L"才舍得松开。";break;
            }
            auto& giver=s.pet[lead];auto& receiver=s.pet[1-lead];
            receiver.toy=giver.toy;receiver.toyX=giver.toyX;receiver.toyY=giver.toyY;
            receiver.propY=giver.propY;receiver.propZ=giver.propZ;
            receiver.toyScale=giver.toyScale;giver.toy=-1;giver.toyScale=0;
            const bool sleepy=life.m[1-lead].needs[life::Energy]<.34f||quiet(s);
            learn(receiver.favorites[pair.item],.14f);
            if(!pair.response){
                pair.done=0;pair.response=sleepy?2:1;
                pair.lead=1-lead;
                for(int k:{0,1}){
                    auto& actor=r[k];actor.working=true;
                    actor.plan.item=k==pair.lead?pair.item:-1;
                    begin(s,k,k==pair.lead?Receive:PassTo,sleepy?2.18f:3.85f,s.pet[k].x,s.pet[k].y);
                }
                return;
            }
            detail=who(lead)+L"把"+toyName(pair.item)+L"轻轻推回给了朋友。";break;
        }
        case Stargaze:detail=L"它们一起抬头，直到那道细光消失在窗外。";break;
        case Cover:detail=who(lead)+L"撑起小伞，朋友把身子朝伞下挪了挪。";break;
        case Peace:detail=who(lead)+L"轻轻碰了碰朋友，刚才的别扭慢慢化开了。";break;
        case Handshake:detail=L"绿球绕了一小圈，刚好碰到 zy 伸出的触手。";break;
        case Accompaniment:detail=who(lead)+L"打鼓，另一位在毯子上跟拍。";break;
        case Rivalry:detail=pair.favored==Cushion||pair.favored==Pouf?
            std::wstring(furnName(pair.favored))+L"只能坐一只。zy 在垫子旁趴下，绿球也跟了过去。":
            who(lead)+L"往旁边挪了一点，两只都坐进了"+furnName(pair.favored)+L"。";break;
        case Tidy:detail=who(lead)+L"把绒毛拢到一起，搭档顺着毯边理平。";break;
        default:detail=step==CozyPair?L"两只一起在绒毯上配合着玩了一阵。":L"两只在家里碰了头，挨着彼此坐了一会儿。";break;
        }
        if(a.plan.sky!=Clear){
            detail=a.plan.motif?pane::detailName(a.plan.motif):sharedView[a.plan.sky-1];
            for(auto& resident:r)resident.noticed=a.plan.sky;
        }
        story(s,life,pair.event,3,detail);
        cancelPair(s);sharedAt=s.time+34+random()*46;return;
    }
    if(step==Search){
        int location=s.keepsakes.where(item);
        bool helped=location>=0&&atHome(s,1-i)&&b.step!=Sleep&&
            (s.keepsakes.spot[location].seen&(2>>i))&&b.hintUntil>s.time;
        bool found=location>=0&&(helped||random()<.68f);
        a.searchAfter=s.time+(found?16:35);
        story(s,life,Lost,helped?3:1<<i,who(i)+(found?L"顺着毯边找到了":L"找了一圈，暂时没看到")+toyName(item)+L"。",found);
        if(found){a.plan={playsAt[item],item,toyAct(item)};return;}
        a.plan={};a.pause=1.85f;return;
    }
    if(s.weather!=Clear&&a.noticed!=s.weather&&
       (step==RainWatch+s.weather-1||item==weatherToy[s.weather-1])){
        int w=s.weather-1;a.noticed=s.weather;
        story(s,life,weatherTales[w],1<<i,a.plan.motif?std::wstring(pane::detailName(a.plan.motif)):
              who(i)+L"在"+furnName(place)+L"旁"+homeMoveName(step)+L"。");
    }else if(step==SwitchLamp&&dark(s))story(s,life,Evening,1<<i,who(i)+L"去碰了碰小夜灯的开关。");
    else if(step==Stretch)story(s,life,Sunrise,1<<i,who(i)+L"在地毯上慢悠悠地伸了个懒腰。");
    else if(step==Sort||step==Polish)story(s,life,Tidy,1<<i,who(i)+L"把"+furnName(place)+L"又整理了一遍。");
    else if(b.step==Sleep)story(s,life,Hush,3,who(i)+L"把动静放轻，没吵醒熟睡的朋友。");
    else if(place>=0&&p.likes[place]>.48f)story(s,life,Familiar,1<<i,who(i)+L"又挑中了"+furnName(place)+L"。");
    if(step==Sleep)m.napLock=30;
    if(step==TendPlant&&s.lastDay>0){
        auto& plant=s.keepsakes;
        if(!plant.watered)plant.watered=int(s.lastDay);
        plant.carers|=1<<i;
    }
    // A loose toy needs a real pickup target on the rug. Reserve it
    // through the normal PutAway path, with just one owner throughout.
    if(!a.plan.direct&&p.toy>=0&&p.toy<3&&step==toyAct(p.toy)&&a.searchAfter<=s.time&&
       !quiet(s)&&random()<.48f){
        int k=p.x<s.furniture[Rug].gx()?0:1;
        if(s.keepsakes.spot[k].toy>=0)k=1-k;
        if(s.keepsakes.spot[k].toy<0)s.keepsakes.spot[k]={p.toy,1<<i};
    }
    a.plan={};a.pause=(p.toy>=0?.27f:1.2f+random()*3.5f);
}

void WorldLife::keepsakes(State& s,float dt){
    auto& k=s.keepsakes;
    const auto days=s.lastDay-s.firstDay;
    const bool special=s.firstDay&&days>0&&(days==1||days==7||days==30||days%100==0||days%365==0);
    auto available=[&](int i){
        auto& a=s.pet[i];
        return a.site==Inside&&a.toy<0&&a.play<0&&(a.action==Idle||a.action==Lounge||a.action==Wait)
            &&!s.focus&&!s.busy&&!a.intent;
    };
    const bool visible=s.watchingRoom();
    const bool opening=visible&&k.watered>0&&s.lastDay>k.watered&&k.carers==3&&k.flourish<2.8f&&
        available(0)&&available(1)&&!r[0].plan.card&&!r[1].plan.card;
    for(auto& a:r)a.bloomWeight+=((opening?1.f:0.f)-a.bloomWeight)*(1-std::exp(-dt*10));
    if(opening){
        // Finish one shared opening. Neither subsequent clicks nor
        // restarting the application can turn a bloom back into a bud.
        if(k.flourish<1.84f&&k.flourish+dt>=1.84f)
            s.emit(Decorate,3,L"新花开了",L"它们拨开叶片，一起看了看。");
        k.flourish+=dt;
        for(int i:{0,1}){
            auto& p=s.pet[i];
            if(r[i].step==Idle)r[i].pause=std::max(r[i].pause,.19f);
            float f=r[i].bloomWeight*pulse(k.flourish,i?.42f:0,i?1.72f:1.25f,2.8f);
            float dir=p.x>s.furniture[Plant].gx()?-1.f:1.f;
            p.pose.yaw+=dir*.39f*f;p.pose.gazeX+=(dir-p.pose.gazeX)*f;p.pose.eyeWide+=.19f*f;
            if(i)p.pose.tapLeft+=.58f*f;
            else p.pose.orbPulse+=.21f*f;
        }
    }
    if(special&&k.party!=3)s.souvenirDue=true;
    if(!visible||opening)return;
    for(int i:{0,1})if(r[i].plan.card){
        auto& a=r[i];auto& p=s.pet[i];
        auto& other=r[1-i];
        if(available(1-i)&&other.step==Idle&&other.next.place<0&&other.plan.place<0){
            // Watch from the current seat, without reserving a second path.
            other.pause=std::max(other.pause,.17f);
            auto& q=s.pet[1-i];auto& b=q.pose;
            const float look=a.step==Polish?std::sin(pi*p.phase):0;
            const float aim=mix(p.x,221,look)-q.x;
            b.gazeX=mix(b.gazeX,std::clamp(aim/57,-1.f,1.f),.42f);
            b.gazeY=mix(b.gazeY,.74f,look*.36f);
        }
        if(a.step!=Polish||!a.working||(k.party&(1<<i)))return;
        k.ceremony[i]=ramp(p.phase,.43f,.56f);
        // A hidden contact, including a click interrupted before contact,
        // cannot award a leaf on the way down.
        if(p.phase>=.56f&&p.phase<=.65f){
            k.party|=1<<i;
            if(k.party==3)s.souvenirDue=false;
            s.emit(Decorate,1<<i,L"相框上的花",k.party==3?L"两片叶子凑齐了。":L"今天先别上一片叶子。");
        }else if(p.phase>.65f)k.ceremony[i]=0;
        return;
    }
    if(!s.souvenirDue||s.invitation||pair.lead>=0)return;
    for(int i:{0,1})if(available(i)&&!(k.party&(1<<i))){
        auto& a=r[i];
        if(a.step!=Idle||a.next.place>=0||a.plan.place>=0||a.partner>=0)continue;
        const auto& peer=s.pet[1-i];
        if(atHome(s,1-i)&&peer.worldY>357&&std::hypot(peer.x-(i?205.f:261.f),peer.depth+125)<53)
            continue;
        a.plan={Plant,-1,Polish,0,true};a.plan.card=true;a.pause=.06f;return;
    }
}

void WorldLife::tick(State& s,life::Life& life,float dt){
    if(!(dt>0)||!std::isfinite(dt))return;
    dt=std::min(dt,.25f);
    if(!started){
        started=true;rng^=life.seed;
        if(!rng)rng=41;
        for(int k:{0,1})nextHome[k]=s.time+nextHome[k]+random()*32;
        inviteAt=s.time+68+random()*85;nextWeather=s.time+34+random()*60;
        if(s.weather!=Clear&&!weatherEnd)weather(s,s.weather);
    }
    environment(s,life,dt);invitations(s,life,dt);
    for(int i:{0,1}){
        auto& p=s.pet[i];auto& a=r[i];
        if(!a.inside||!atHome(s,i)||p.furniture<0||p.furniture>=FurnCount)continue;
        const float x=s.furniture[p.furniture].gx(),dx=x-a.visited;
        if(std::abs(dx)<.01f)continue;
        if(s.editing&&std::abs(dx)<std::min(18.f,285*dt)){
            // A seated resident follows small drag updates. Replacing the
            // entire layout instead releases the old seat in place.
            p.x=xBound(p.x+dx);a.visited=x;a.plan.berth=short(std::lround(p.x));
            if(p.toy>=0)p.toyX+=dx;
        }else{
            if(a.partner>=0)cancelPair(s);
            const float ground=s.furniture[p.furniture].y();
            p.furniture=-1;a.working=false;a.plan.berth=0;
            begin(s,i,Dismount,std::max(.45f,std::max(std::abs(p.worldY-412),std::abs(p.y-ground))/100),p.x,ground);
        }
    }
    if(s.editing)return;
    for(int i:{0,1}){
        auto& a=r[i];auto& p=s.pet[i];
        if(a.inside!=atHome(s,i)){
            Plan pending=a.next;p.play=-1;
            const auto views=a.soloViews;
            a=Resident{};a.inside=atHome(s,i);a.soloViews=views;
            if(a.inside){
                a.next=pending;
                const float drive=life.m[i].initiative(life.activity);
                a.settleUntil=25+26*(1-drive)+17*p.habits[s.phase]+10*dark(s);
                a.pause=.28f;
                p.toy=-1;p.toyScale=0;p.furniture=-1;
                life.remember(i,"进了小屋",i,.02f);
            }else {
                p.toy=-1;p.toyScale=0;p.furniture=-1;
                nextHome[i]=s.time+105+130*random()+(i?0:26);
            }
        }
        if(p.site!=Desktop||!s.autonomous||p.intent||s.time<nextHome[i])continue;
        auto& m=life.m[i];auto& n=m.needs;
        if(!doorAvailable(s)||m.sleeping||life.link.active()||!m.node.interruptible()){
            nextHome[i]=s.time+8;continue;
        }
        bool join=atHome(s,1-i);
        const float utility=.26f+.32f*(1-m.initiative(life.activity))+.28f*(1-n[life::Energy])+
            .21f*n[life::Quiet]+.13f*p.habits[s.phase]+.32f*join*n[life::Social]*life.bond[life::Trust]+
            .1f*dark(s)+.12f*(s.weather==Rain);
        if(m.draw()<utility)p.intent=1;
        nextHome[i]=s.time+22+random()*38;
        if(p.intent&&s.pet[1-i].site==Desktop&&life.bond[life::Closeness]>.54f&&random()<.43f)
            nextHome[1-i]=std::min(nextHome[1-i],s.time+3.2+random()*4.5);
    }
    // Claim the doorway before a fresh toy trip or a new pair routine
    // can take this frame. A resident already holding a toy finishes first.
    if(s.invitation)for(int i:{0,1})
        if((s.inviter&(1<<i))&&r[i].quiet<invitedAt)peek(s,i);
    // A closing sky cancels the intention, never a physical step. Finish
    // walking to the current waypoint, then reconsider with both feet down.
    for(int i:{0,1}){
        auto& a=r[i];
        if(a.plan.sky==Clear||a.plan.sky==s.weather)continue;
        if(a.partner>=0){cancelPair(s);break;}
        if(a.working){a.step=Idle;a.working=false;s.pet[i].action=Idle;}
        a.plan={};a.pause=.55f;
    }
    coordinate(s,life,dt);
    for(int i:{0,1}){
        auto& a=r[i];auto& p=s.pet[i];
        if(!atHome(s,i))continue;
        a.residence+=dt;
        indoorNeeds(s,life,i,a.step,dt);
        bool idle=a.step==Idle;
        if(a.next.place>=0&&a.partner<0&&a.step!=CozySolo&&!(a.plan.card&&a.step==Polish)&&(idle||a.working)){
            // Finish a physical step before redirecting; wake gently from a contact.
            if(!idle&&p.weight>.05f){
                a.age=std::max(a.age,a.length-.38f);a.working=false;
            }else{
                a.working=false;a.plan=a.next;a.next={};a.pause=0;a.step=Idle;
            }
        }
        if(a.step==Idle){
            a.pause=std::max(0.f,a.pause-dt);
            if(a.pause<=0){
                if(s.invitation&&(s.inviter&(1<<i))&&a.quiet<invitedAt&&a.partner<0&&
                   a.plan.place<0&&p.toy<0&&a.next.place<0){
                    peek(s,i);
                    if(a.next.act==Beckon){a.plan=a.next;a.next={};}
                }else if(a.plan.place<0&&p.toy<0&&s.autonomous&&a.partner<0){
                    consider(s,life,i);
                }
                if(a.plan.place>=0||p.toy>=0)route(s,life,i);
            }
        }
        if(a.step!=Idle){
            a.age=std::min(a.age+dt,a.length);
            paint(s,i,dt,life.m[i]);
            if(a.age>=a.length)complete(s,life,i);
        }else paint(s,i,dt,life.m[i]);
    }
    keepsakes(s,dt);
}

void WorldLife::hand(const State& s,OrbPoint& hand)const{
    const auto& p=s.pet[0];
    if(!atHome(s,0))return;
    if(p.toy>=0){reach::carry(p,p.pose,hand);return;}
    if(p.action==Sleep){
        slumber::guide(hand,loftSleep.hand,loftSleep.reach);
        return;
    }
    const auto& resident=r[0];
    if(p.action==Polish&&resident.plan.card){
        const float u=p.phase;
        const float reach=ramp(u,.09f,.45f)*(1-ramp(u,.60f,.93f));
        const auto& b=p.pose;
        // Offset the tip by the radius of the green orb, on the front
        // face of the card (cord pin at 212, 296, -180).
        hand.x=mix(hand.x,(218-p.x)/27-.52f*b.sway-b.bend,reach);
        hand.y=mix(hand.y,(p.worldY-27-300)/27-2*b.lift-1.25f*b.stretch,reach);
        hand.z=mix(hand.z,(-170-p.depth)/27,reach);
        return;
    }
    if(p.action==Travel&&p.toy<0)resident.walks.hand(hand,p.weight);
    if(p.action==Idle||p.action==Wait||p.action==Lounge){
        auto& k=s.keepsakes;
        float point=resident.bloomWeight*pulse(k.flourish,.01f,.91f,2.55f);
        if(point>.001f){
            float x=std::clamp((s.furniture[Plant].gx()-p.x)/27.f,-1.38f,1.38f);
            hand.x=mix(hand.x,x,point);
            hand.y=mix(hand.y,1.09f,point);
            hand.z=mix(hand.z,-.81f,point);
        }
    }
    if(resident.weatherReach>.001f){
        const auto& dest=resident.weatherHand;
        const auto f=resident.weatherReach;
        const auto radius=[](OrbPoint v){return std::hypot(v.x,v.y,v.z);};
        const auto start=radius(hand),end=radius(dest);
        const float alignment=(hand.x*dest.x+hand.y*dest.y+hand.z*dest.z)/std::max(.01f,start*end);
        hand.x=mix(hand.x,dest.x,f);
        // Opposite directions travel via the top of the fruit. Interpolate
        // the radius separately so descending past the equator never snaps.
        hand.y=mix(hand.y,dest.y,f)+5.28f*f*(1-f)*smooth((.66f-alignment)/1.33f);
        hand.z=mix(hand.z,dest.z,f);
        const float scale=mix(start,end,f)/std::max(.01f,radius(hand));
        hand.x*=scale;hand.y*=scale;hand.z*=scale;
        return;
    }
    const float u=p.phase;
    float x=0,y=0,z=1.12f,f=p.weight;
    if(p.action==HandWave){
        float flick=pulse(u,.17f,.31f,.44f)+pulse(u,.51f,.68f,.84f);
        float tap=pulse(u,.27f,.38f,.53f)+pulse(u,.63f,.75f,.90f);
        x=std::min(1.36f,.65f+.36f*flick+.52f*tap);
        y=1.08f-.74f*flick-1.29f*tap;
    }else if(p.action==Stride){
        // Hold one real rung, then release and arc over to the next one.
        // Reverse traversal samples exactly the same four contacts.
        constexpr float interval=(floorPlane-loftPlane)/4;
        const float pos=std::clamp((floorPlane-p.worldY)/interval,0.f,4.f);
        const int current=std::min(4,int(pos)+1);
        const float transfer=current<4?ramp(pos-(current-1),.58f,1.f):0;
        const float rung=current+transfer;
        const float reach=std::sin(pi*transfer);
        x=(ladder-p.x+11*std::cos(pi*rung))/27-.52f*p.pose.sway-p.pose.bend;
        y=(p.worldY-27-(floorPlane-rung*interval))/27-1.25f*p.pose.stretch;
        z=(rungZ-p.depth)/27+.13f*reach;
    }else if(p.furniture>=0&&p.furniture<FurnCount){
        // Aim at physical surfaces, not the object's screen-space centre.
        // Negate the soft deformation applied to the hand in prune.hlsl.
        auto aim=[&](float targetX,float targetY,float targetZ){
            const auto& b=p.pose;
            x=(targetX-p.x)/27-.52f*b.sway-b.bend;
            y=std::clamp((p.worldY-27-targetY)/27-2*b.lift-1.25f*b.stretch,-1.04f,1.32f);
            z=(targetZ-p.depth)/27;
        };
        const int place=p.furniture;
        const float base=baseHeight(place),depth=anchorDepth(place);
        const float tx=s.furniture[place].gx();
        const float dir=tx<p.x?-1.f:1.f;
        switch(p.action){
        case Draw:
            aim(tx,base-32,depth);
            f=ramp(u,.02f,.28f)*(1-ramp(u,.73f,.98f));
            break;
        case SwitchLamp:{
            float touch=pulse(u,.27f,.427f,.58f);
            aim(tx-dir*(22-10*touch),base-47+8*touch,depth+6+11*(1-touch));
            break;
        }
        case PatRug:{
            float tap=pulse(u,.11f,.18f,.25f)+pulse(u,.26f,.33f,.42f)
                     +pulse(u,.52f,.61f,.71f)+pulse(u,.71f,.77f,.90f);
            aim(p.x+22*std::cos(4*pi*u),p.worldY-25+19*tap,p.depth+21);
            break;
        }
        case TendPlant:
            aim(tx-dir*17,base-48+6*std::sin(4*pi*u),depth+10*std::cos(2*pi*u));break;
        case Polish:
            aim(tx-dir*32+8*std::cos(6*pi*u),base-43-17*std::sin(6*pi*u),depth+23);break;
        case Search:case Sort:{
            float sift=pulse(u,.13f,.31f,.52f)+pulse(u,.49f,.7f,.92f);
            aim(tx-dir*(29-7*sift),base-39+11*sift,depth+18+6*std::sin(4*pi*u));
            break;
        }
        case SnowCatch:case NightWatch:
            aim(p.x+29*std::sin(2*pi*u),p.worldY-50+9*std::cos(4*pi*u),p.depth+16);break;
        case Comfort:case YieldSeat:{
            float touch=pulse(u,.16f,.31f,.44f)+pulse(u,.5f,.64f,.8f);
            float side=s.pet[1].x>p.x?1.f:-1.f;
            if(p.action==YieldSeat&&pair.event==Rivalry&&
               (pair.favored==Pouf||pair.favored==Cushion)){
                float contact=pulse(u,.12f,.43f,.85f);
                aim(p.x+side*(16-6*contact),p.worldY-20-6*touch,p.depth+29+9*contact);
            }else aim(p.x+side*(24+10*touch),p.worldY-27-5*touch,p.depth+18);
            break;
        }
        default:return;
        }
    }else return;
    hand.x=mix(hand.x,x,f);hand.y=mix(hand.y,y,f);hand.z=mix(hand.z,z,f);
}

void WorldLife::paint(State& s,int i,float dt,const life::Mind& mind){
    auto& a=r[i];auto& p=s.pet[i];const auto& q=s.pet[1-i];
    const auto step=a.step;
    const float u=step==Idle?0:sat(a.age/a.length);
    const float d=a.face;
    const float t=a.residence+(i?3.19f:1.13f);
    const float oldX=p.x,oldY=p.y,oldDepth=p.depth;
    const Pose lastPose=p.pose;
    const bool walking=step==Travel;
    const bool seated=step==Sleep||step==CurlUp||step==Lounge;
    const float soft=quiet(s)?.66f:1.f;
    const float phase=a.age*(i?3.7f:2.85f);
    const float lungs=(i?2.06f:1.58f)*t+.12f*std::sin(.71f*t);
    const float breath=.82f*std::sin(lungs)-.18f*std::sin(2*lungs+.4f);
    const float fade=std::min(.22f,.63f/std::max(a.length,.1f));
    const float w=ramp(u,0,fade)*(1-ramp(u,1-fade,1));
    p.phase=u;p.weight=w;p.pose={};
    auto& b=p.pose;
    b.stretch=(i?.021f:.016f)*breath;
    b.orbAngle=.063f*std::sin(lungs-.45f);
    if(i)b.lag=.075f*std::sin(lungs-.67f);
    // A slight drift varies blink intervals without consuming decision RNG.
    const float blink=std::fmod(t+.31f*std::sin(.64f*t),i?4.31f:5.77f);
    const float twice=i&&std::sin(.22f*t)>.52f?.71f*pulse(blink,.44f,.51f,.63f):0;
    b.eyeOpen-=.94f*pulse(blink,.12f,.19f,.32f)+twice;
    float traveled=0;
    if(walking){
        // Wait for the weight shift before advancing. Use the same integrated
        // velocity on both floor axes, even for a step straight into the room.
        const float length=a.length-a.pre-a.post;
        traveled=leg(a.age-a.pre,length,i);
        const float bend=std::sin(pi*traveled);
        p.x=mix(a.fromX,a.targetX,traveled)+bend*a.arcX;
        p.depth=mix(a.fromZ,a.targetZ,traveled)+bend*a.arcZ;
        p.y=mix(a.fromY,a.targetY,traveled);
    }else if(step==Stride){
        // A short preload, an integrated ease on either side of the
        // traverse, then a planted rebound on the receiving ledge.
        const float v=sat((u-.075f)/.82f),r=.19f;
        auto edge=[&](float x){x/=r;return r*x*x*x*(1-.5f*x);};
        const float f=(v<r?edge(v):v>1-r?1-r-edge(1-v):v-.5f*r)/(1-r);
        const float envelope=std::sin(pi*f);
        const float up=a.targetY<a.fromY?1.f:-1.f;
        // Four rungs up to the loft. Ease the pace over each foothold.
        constexpr float n=4;
        const float passage=f-.19f*std::sin(2*pi*n*f)/(2*pi*n);
        p.y=mix(a.fromY,a.targetY,passage);
        float index=(up>0?1-passage:passage)*n;
        const float pad=4*std::sin(pi*index);
        p.x=ladder+envelope*envelope*(i?.57f:.31f)*pad;
    }else if(step==Dismount||step==Mount){
        // Gather on the support before releasing it, then absorb the impact
        // after the contact point has reached its new height.
        const float f=ramp(u,.15f,.81f);
        p.y=mix(a.fromY,a.targetY,f);
    }
    // Only zy moves up the rack. A climb does not change logical floors.
    const bool shelf=reach::reaching(p)&&p.furniture==Shelf&&p.toy>=0;
    const bool returning=p.toy>=0&&p.toy!=a.plan.item;
    const bool fetching=!returning&&a.plan.item>=0&&p.toy<0&&a.plan.act!=Search;
    const int destination=returning?toyStorage(s,p.toy):fetching?toyStorage(s,a.plan.item):a.plan.place;
    physicalStep(p,step,destination,a.targetY,a.fromY,u,a.length,dt,s.furniture[Rug].gx());
    if(walking&&a.targetY>200){
        float stepUp=space::onPad(s,p.x,p.depth);
        if(stepUp>.001f){
            p.worldY=std::min(p.worldY,floorPlane-stepUp);
            b.stretch-=.026f*std::sin(stepUp/28*pi);
        }
    }
    if(i&&shelf){
        const float t=reach::progress(p),height=reach::climb(t);
        float surface=reach::wall(p);
        p.worldY=floorPlane-(door.y-toyHome(s,p.toy).y-9)*height-5*surface;
        p.depth=supportZ[Shelf]-6.5f*surface;
        p.worldY-=7*reach::arc(surface);
        a.stride=reach::climb(t)*pi*6;
    }
    const float distance=std::hypot(p.x-oldX,p.depth-oldDepth);
    a.walks.tick(dt,i,walking&&p.toy<0?d*distance/(std::max(dt,.001f)*(i?45.f:54.f)):0,
        mind,a.partner>=0||q.action==Wait,q.action==Sleep||s.focus);
    if(i){
        float path=std::hypot(p.x-oldX,walking?p.depth-oldDepth:p.y-oldY);
        if(walking)a.stride=std::fmod(a.stride+path*.16f,2*pi);
        a.gait=walking?d*.92f*sat(path/(std::max(dt,.001f)*101)):0.f;
        if(shelf){
            float t=reach::progress(p);
            a.gait=reach::side(p)*(step==PickUp?1.f:-1.f)*(t<.5f?1.f:-1.f)*.57f*reach::arc(reach::climb(t));
        }
    }
    a.restTime=step==Idle?a.restTime+dt:0.f;
    // The carried object rests at one continuous point in front of the body,
    // including turns on a doorway. A reach peels away from that point.
    float hx=p.x,hy=p.y-(i?14.f:17.f);
    float tx=hx,ty=hy,scale=1,angle=0;
    auto gaze=[&](float x,float y){
        b.gazeX+=x*w;b.gazeY+=y*w;
        b.yaw+=.31f*x*w;b.pitch+=.15f*y*w;
    };
    auto eyes=[&](float k,float curl=-1){
        b.curl+=curl*k;b.eyeOpen=mix(b.eyeOpen,.18f,k);b.eyeWide+=.10f*k;
    };
    auto lean=[&](float x){
        b.bend+=(i?.063f:.043f)*x;b.roll-=(i?.155f:.225f)*x;
        b.sway+=.027f*x;
    };
    auto reach=[&](float side,float amount){
        if(i){
            b.rub+=side*.81f*amount;b.dab+=amount*.34f;
            (side>0?b.tapRight:b.tapLeft)+=.62f*amount;
        }else{
            b.orbPulse+=.14f*amount;b.orbRadius+=.16f*amount;
            b.orbAngle-=side*.41f*amount;
        }
        lean(.52f*side*amount);
    };
    auto press=[&](float k){
        b.stretch-=.096f*k;b.pitch-=.108f*k;
        if(i)b.lag+=.44f*k;
    };
    const float wave=std::sin(phase);
    const float beat1=pulse(u,.11f,.18f,.25f),beat2=pulse(u,.26f,.33f,.42f);
    const float beat3=pulse(u,.52f,.61f,.71f),beat4=pulse(u,.71f,.77f,.90f);
    const float push=beat1+beat2+beat3+beat4;
    const bool sky=a.plan.sky!=Clear&&step==a.plan.act;
    const float power=sky?std::min(1.f,s.weatherPower*1.42f):0;
    a.weatherGain+=(power-a.weatherGain)*(1-std::exp(-dt*8));
    if(!i&&!sky)a.weatherReach*=std::exp(-dt*13);
    if(p.toy>=0&&step!=PickUp&&step!=PutAway){
        tx=hx+d*23*w;ty-=5*w;
    }
    if(sky){
        const float k=w*a.weatherGain*soft*(r[1-i].step==Sleep?.61f:1.f);
        const auto view=pane::score(s,a.plan.sky,i,a.partner>=0,a.plan.front,u,a.plan.motif);
        b.yaw+=view.yaw*a.weatherGain;
        b.pitch+=view.nod*k;
        b.gazeX+=view.look*k;b.gazeY+=view.pupil*k;
        b.eyeWide+=view.wide*k;
        if(view.smile>0)eyes(k*view.smile);
        if(view.close>0)eyes(k*view.close,1);
        lean(view.lean*k);
        b.stretch+=.092f*view.lift*k;
        if(i){
            b.tapLeft+=std::clamp(view.left,-1.f,1.f)*k;
            b.tapRight+=std::clamp(view.right,-1.f,1.f)*k;
            // The shell uses tuck as a proportional scale around the feet.
            // Let most of the effort travel through the skirt, not the size.
            b.tuck+=.12f*view.tuck*k;
            b.stretch-=.041f*view.tuck*k;
            b.rub+=.58f*(view.right-view.left)*k;
            b.dab+=.28f*std::max({0.f,view.left,view.right})*k;
            b.lag+=.44f*(view.lean-view.lift)*k;
        }else{
            b.orbPulse+=view.pulse*k;
            a.weatherHand=view.hand;
            a.weatherReach=ramp(u,0,.18f)*(1-ramp(u,.82f,1))*a.weatherGain;
        }
    }else switch(step){
    case CozySolo:case CozyPair:
        // The authored action is applied by the renderer after placement.
        // Keep breathing and let approach channels settle independently.
        break;
    case Idle:{
        // Look, shift weight, answer with the orbit or one fold, then rest.
        // The two characters have different settling delays and rest cycles.
        const float f=std::fmod(a.restTime,i?3.94f:5.83f);
        const float glance=pulse(f,.11f,.39f,1.27f);
        const float shift=pulse(f,.26f,.64f,1.64f);
        const float nod=pulse(f,.71f,.87f,1.19f);
        const float tail=pulse(f,1.37f,1.62f,2.07f);
        const float side=std::sin(t*.47f)>.0f?1.f:-1.f;
        const float invite=s.invitation&&(s.inviter&(1<<i))?1.f:0.f;
        float eye=soft*(.71f*glance-.40f*tail)*side;
        b.gazeX=mix(.14f*std::sin(t*.71f)+eye,doorFor(s).x>W/2?.83f:-.83f,invite);
        b.gazeY=soft*(.30f*glance-.38f*nod);
        b.yaw=.21f*b.gazeX;b.pitch=.10f*b.gazeY;
        lean(soft*side*(.46f*shift-.24f*tail));
        press(.32f*nod-.21f*tail);
        if(i){
            (side>0?b.tapRight:b.tapLeft)+=soft*(.69f*shift-.33f*nod);
            b.lag+=.20f*soft*tail;
        }else{
            b.orbAngle-=soft*side*(.6f*shift-.25f*tail);
            b.orbPulse+=.20f*nod;b.orbRadius+=.14f*shift;
        }
        break;
    }
    case Travel:{
        const float dx=p.x-a.fromX;
        const float cross=1-ramp(std::abs(p.x-ladder),0,82);
        const float travelTime=a.length-a.pre-a.post;
        const float rolling=sat((a.age-a.pre)/travelTime);
        const float release=ramp(a.age,a.length-a.post,a.length);
        const float gather=pulse(a.age,0,a.pre,a.pre+.17f);
        const float brake=pulse(a.length-a.age,.03f,a.post,a.post+.23f);
        if(i){
            // First turn the planted skirt to the tangent. A second beat
            // brings the gaze back to the user only after the last step.
            float turn=pi*std::cos(pi*traveled);
            float heading=std::atan2(a.targetX-a.fromX+turn*a.arcX,
                                     a.targetZ-a.fromZ+turn*a.arcZ);
            heading=a.travelYaw+std::remainder(heading-a.travelYaw,2*pi);
            float align=ramp(a.age,0,a.pre)*(1-release);
            const float stride=a.stride,pace=std::abs(a.gait);
            b.yaw=align*(heading-.42f*std::sin(heading));
            b.gazeX=.43f*std::sin(heading)*align;
            b.gazeY=(.16f*cross-.21f*pace)*align;
            b.pitch=(.056f*cross-.061f*pace)*align;
            b.tapLeft=.42f*std::sin(stride)*pace;b.tapRight=-b.tapLeft;
            b.lag+=.27f*pace*std::sin(2*stride-.75f);
            b.stretch+=.028f*pace*std::sin(stride*2);
            b.bend=.026f*pace*std::sin(stride-.4f)+.038f*a.gait;
            b.roll=-.044f*pace*std::cos(stride);
            lean(.20f*d*(brake-gather));
        }else{
            // Roll about the normal of the x/z path. The native deformation
            // shader takes Y, X, Z angles, so decompose the wheel rotation
            // in that order. This also rolls into depth, without side slip.
            const float spin=traveled*a.lengthXZ/25.9f-a.rollEnd*release;
            const float side=std::sin(a.travelYaw),fore=std::cos(a.travelYaw);
            const float c=std::cos(spin),sn=std::sin(spin);
            if(std::abs(side)<.11f)b.pitch=std::remainder(-spin*(fore>0?1:-1),2*pi);
            else{
                b.pitch=-std::asin(std::clamp(fore*sn,-1.f,1.f));
                b.yaw=std::atan2(side*fore*(1-c),c+(1-c)*side*side);
                b.roll=std::atan2(-side*sn,c);
            }
            b.orbAngle-=d*(.53f+.31f*cross)*w;
            b.orbRadius+=w*(.07f+.12f*cross);
            b.orbPulse+=.09f*gather+.12f*brake;
            b.gazeX+=side*.52f*(1-rolling)*w;
        }
        press(.37f*gather+.29f*brake);
        if(p.toy>=0){
            // A carried object travels independently of the rolling mesh.
            float swing=i?a.stride:dx/25.9f;
            angle=w*(d*(7*gather-9*brake)+5*std::sin(swing-.44f));
            ty-=w*(1.25f+1.4f*std::cos(2*swing-.64f));
            tx+=d*(3*brake-2*gather);
        }
        if(p.toy<0&&a.walks.apply(b,a.stride,w)&&i)a.gait=a.walks.drive(a.gait,a.stride,w);
        break;
    }
    case Stride:{
        const float up=a.targetY<a.fromY?1.f:-1.f;
        const float release=pulse(u,.0f,.085f,.21f);
        const float brake=pulse(u,.78f,.895f,.99f);
        const float rebound=pulse(u,.89f,.948f,1);
        const float lift=ramp(u,.06f,.24f)*(1-ramp(u,.73f,.90f));
        constexpr float n=4;
        const float phase=pi*n*std::abs((p.y-a.fromY)/(a.targetY-a.fromY));
        press((i?.21f:.28f)*lift*std::cos(2*phase));
        gaze(-.26f+.25f*std::cos(phase),.92f*up);
        press(.78f*release+.92f*brake-.28f*rebound);
        if(i){
            float grip=std::cos(phase);
            b.tapLeft=lift*(.18f+.72f*grip);
            b.tapRight=lift*(.18f-.72f*grip);
            b.rub=.65f*lift*grip;b.dab=.32f*lift;
            b.wallTurn=.075f*lift*grip;
            b.yaw-=.78f*lift;
            b.bend+=.05f*lift*grip;b.stretch+=.062f*lift*grip;
            b.lag+=.36f*lift*std::cos(phase-.58f);
        }else{
            float arc=std::sin(pi*u);
            b.stretch+=.084f*lift;
            b.roll+=lift*(up*.23f-.19f*std::sin(phase));
            b.orbAngle-=up*.53f*arc;b.orbPulse+=.15f*lift;
        }
        tx=hx+24*lift;ty=hy+lift*(up*5+2*std::sin(phase));
        angle=lift*(-11*up+4*std::sin(phase));break;
    }
    case Mount:case Dismount:{
        const float launch=pulse(u,0,.14f,.33f);
        const float flight=pulse(u,.16f,.43f,.81f);
        const float contact=pulse(u,.69f,.82f,.97f);
        const float spring=pulse(u,.83f,.925f,1);
        const float span=std::abs(a.targetY-a.fromY);
        float rise=flight*std::min(1.f,span/18)*(step==Mount?(i?.115f:.153f):.068f);
        b.lift+=rise;
        press(.85f*launch-.64f*flight+.97f*contact-.32f*spring);
        lean(d*(.49f*launch-.40f*flight+.32f*contact));
        gaze(.60f*d,step==Mount?.56f:-.68f);
        if(i){
            b.tapLeft=.75f*pulse(u,.09f,.41f,.79f)-.38f*contact;
            b.tapRight=.84f*pulse(u,.18f,.55f,.87f)-.22f*spring;
            b.lag+=.26f*spring;
        }else b.orbAngle+=d*(.24f*launch-.45f*flight+.17f*spring);
        ty-=rise*(i?45:54);angle=d*(8*launch-15*flight+6*contact);break;
    }
    case PickUp:case PutAway:{
        const Point slot=toyHome(s,p.toy);
        const float t=reach::progress(p),side=slot.x>p.x?1.f:-1.f;
        float prepare=pulse(t,.01f,.135f,.29f);
        float take=pulse(t,.275f,.445f,.59f);
        float tuck=pulse(t,.64f,.84f,.995f);
        if(!i){
            // Hold the floor, glance up first, then send the single green hand.
            float load=pulse(t,.39f,.61f,.86f);
            gaze(side*(.56f+.36f*take),shelf?.94f-.75f*tuck:.24f-.48f*tuck);
            lean(side*(.24f*prepare+.61f*take-.53f*load+.18f*tuck));
            press(.54f*prepare-.26f*take+.42f*load-.17f*tuck);
            b.orbPulse+=.21f*take+.11f*load;
            b.eyeWide+=.13f*take;
            if(step==PutAway)eyes(.68f*prepare);
        }else if(shelf){
            const float grip=reach::wall(p),level=reach::climb(t);
            const float phase=level*pi*(p.toy<6?6:4);
            const float left=std::sin(phase),right=-left;
            const float work=reach::arc(level);
            const float pinch=pulse(t,.37f,.505f,.64f);
            // Both feet point into the shelf. Keep the eyes turned toward
            // the selected side and turn the head up before the next pull.
            const float sideFace=reach::side(p);
            b.wallTurn=sideFace*grip*pi*.5f;
            b.yaw=sideFace*grip*(.44f*std::cos(pi*t)+.14f*work*left);
            b.pitch=.75f*grip+.075f*work*right;
            b.gazeX+=side*grip*(.29f+.55f*pinch);
            b.gazeY+=.76f*grip*std::cos(t*pi);
            b.tapLeft+=grip*(.17f+.62f*work*left)+(side<0?.76f:0)*pinch;
            b.tapRight+=grip*(.17f+.62f*work*right)+(side>0?.76f:0)*pinch;
            b.rub=grip*(.42f*work*left+.64f*side*pinch);
            b.dab=.51f*pinch+.14f*work;
            b.lag+=.37f*work*std::sin(phase-.74f);
            b.stretch+=work*.058f*std::sin(2*phase)-.062f*pinch;
            b.bend+=work*.048f*left;
            press(.64f*pulse(t,.015f,.058f,.13f)+.79f*pulse(t,.87f,.942f,.999f));
            eyes(.44f*pulse(t,.47f,.515f,.58f));
        }else{
            float drape=pulse(t,.065f,.38f,.73f);
            float takeBack=pulse(t,.465f,.63f,.89f);
            gaze(side*.63f,-.52f*drape+.24f*takeBack);
            reach(side,.83f*drape);
            b.pitch+=.24f*drape;b.lag+=.45f*takeBack;
            b.dab+=.46f*take;b.rub+=side*.52f*takeBack;
            b.tapLeft+=.45f*pulse(t,.17f,.37f,.54f);
            b.tapRight+=.45f*pulse(t,.27f,.45f,.6f);
            press(.64f*prepare-.45f*take+.54f*tuck);
        }
        break;
    }
    case Beckon:{
        // Look around the jamb, lean through the opening, then wave twice.
        const float leanOut=pulse(u,.04f,.24f,.81f);
        const float hello=pulse(u,.21f,.30f,.37f)+.83f*pulse(u,.39f,.47f,.59f);
        const float shy=pulse(u,.56f,.71f,.93f);
        gaze(d*(.89f-.38f*shy),.33f+.24f*hello);
        lean(d*(.74f*leanOut-.30f*shy));
        b.sway+=d*.085f*leanOut;
        b.stretch+=.10f*leanOut-.06f*hello;
        eyes(.84f*shy);
        if(i){b.rub=d*.91f*hello;b.dab=.32f*hello;(d<0?b.tapLeft:b.tapRight)=.65f*leanOut;}
        else{b.orbAngle+=d*1.12f*hello;b.orbPulse+=.22f*hello;b.orbRadius+=.19f*leanOut;}
        break;
    }
    case Wait:
        gaze(q.x>p.x?.74f:-.74f,.22f);
        lean(.38f*w*d);
        if(i)b.tapLeft=.60f*w*std::abs(wave);
        else b.orbPulse+=.13f*w;
        break;
    case PassTo:{
        if(pair.response){
            float nod=pulse(u,.29f,.48f,.66f),accept=pulse(u,.63f,.82f,.97f);
            gaze(d*.85f,-.3f);lean(d*.46f*nod);
            if(pair.response==2){press(.25f*nod);eyes(.75f*accept);}
            else {reach(d,.72f*accept);eyes(.62f*beat2);b.eyeWide+=.24f*nod;}
            break;
        }
        const float v=ramp(u,.20f,.81f);
        tx=mix(hx,q.x,v);
        ty=mix(hy,q.y-(i?17.f:14.f),v)-18*std::sin(pi*v);
        angle=-26*std::sin(2*pi*v);
        gaze(d*.92f,.25f*std::sin(pi*v));reach(d,pulse(u,.07f,.38f,.78f));
        press(beat1-.6f*beat2);eyes(.85f*beat4);
        break;
    }
    case Receive:
        if(pair.response&&p.toy>=0){
            bool hug=pair.response==2,listen=p.toy==Shell;
            float hold=pulse(u,.01f,.33f,.68f),offer=hug?0:ramp(u,.57f,.94f);
            tx=mix(hx+d*(listen?21:8)*hold,q.x,offer);
            ty=mix(hy-(listen?12:3)*hold,q.y-(i?17.f:14.f),offer)-12*std::sin(pi*offer);
            angle=d*(listen?31:13)*hold;
            gaze(d*(.36f+.47f*offer),-.37f*hold);lean(d*(.52f*offer-.34f*hold));
            press((hug?.95f:.44f)*hold);eyes((hug?.94f:.8f)*hold,hug?1:-1);
            if(i){b.tuck+=.11f*hold;b.dab+=.39f*hold;b.tapLeft+=.41f*hold;b.tapRight+=.41f*hold;}
            break;
        }
        gaze(d*.9f,.72f-u);reach(d,pulse(u,.36f,.68f,.91f));
        press(.86f*beat4);eyes(.67f*beat4);break;
    case HandWave:case FollowHand:{
        const float flick=pulse(u,.17f,.31f,.44f)+pulse(u,.51f,.68f,.84f);
        const float catchIt=pulse(u,.27f,.38f,.53f)+pulse(u,.63f,.75f,.90f);
        gaze(i?-.90f:.88f,.62f-flick*.98f);
        if(i){
            lean(-.74f*catchIt);press(.53f*catchIt-.34f*flick);
            b.rub=-.92f*catchIt;b.dab=.57f*catchIt;
            b.tapLeft=.72f*flick;b.tapRight=-.42f*catchIt;
            b.lag=.22f*flick-.34f*catchIt;
        }else{
            lean(.52f*flick-.42f*catchIt);
            b.orbPulse+=.19f*catchIt;
            press(.31f*catchIt);
        }
        eyes(.81f*pulse(u,.75f,.87f,.97f));break;
    }
    case Sleep:{
        const float nestle=pulse(a.age,.34f,.72f,1.57f);
        const float wake=pulse(a.length-a.age,.0f,.44f,.89f);
        const float dream=pulse(std::fmod(a.age+.62f*i,7.63f),4.32f,4.70f,5.65f);
        eyes(w,1);
        lean(d*(.36f*w+.32f*nestle-.30f*wake));
        b.pitch+=-.17f*w+.13f*wake;
        b.stretch+=w*(-.155f+.024f*breath-.045f*nestle)+.103f*wake;
        if(!i){
            b.roll-=d*(.99f*w+.08f*dream);
            b.orbRadius-=.31f*w;
        }else{
            b.tapRight=.37f*dream+.56f*wake;
            b.tapLeft=.74f*wake;b.lag-=.16f*nestle;
        }
        const auto& other=r[1-i];
        const bool joined=other.step==Sleep&&q.site==Inside&&q.furniture==Bed;
        const int bedSide=(p.x<s.furniture[Bed].gx()?1:-1)*(i?-1:1);
        loftSleep.settle(b,i,a.age,a.length-a.age,joined?other.age:0,
                         joined?other.length-other.age:0,bedSide,
                         std::abs(p.x-q.x),w);
        break;
    }
    case BouncePouf:{
        const float spring=pulse(u,.16f,.26f,.39f)+.60f*pulse(u,.42f,.5f,.58f)+.23f*pulse(u,.61f,.66f,.71f);
        press(.86f*push-.54f*spring);b.lift+=spring*(i?.075f:.14f);lean(.38f*d*spring);
        eyes(.74f*spring);break;
    }
    case SwitchLamp:{
        float click=pulse(u,.27f,.427f,.58f);
        float squint=pulse(u,.43f,.51f,.72f);
        float wonder=pulse(u,.48f,.63f,.80f);
        b.eyeWide+=.16f*wonder;
        b.stretch+=.063f*click-.021f*wonder;
        gaze(.86f*d,.55f-.26f*squint);
        reach(d,.55f*beat1+.97f*click);
        press(.52f*click-.39f*squint);
        lean(-d*.62f*squint);eyes(.88f*squint,1);break;
    }
    case Lounge:{
        float sink=pulse(a.age,.10f,.50f,.85f);
        float settle=pulse(a.age,.47f,.72f,1.35f);
        float nestle=pulse(u,.25f,.38f,.62f);
        b.stretch-=.136f*w+.050f*sink-.033f*settle;
        lean(d*(.58f*w+.29f*nestle-.32f*settle));
        eyes(.48f*w+.37f*nestle,1);
        b.pitch+=.11f*w-.08f*sink;b.orbRadius-=.19f*w;
        if(i){b.tapLeft=.33f*settle;b.tapRight=.48f*nestle;}
        break;
    }
    case PatRug:
        gaze(.3f*d,-.71f);press(.75f*push);
        if(i){
            float left=pulse(u,.05f,.12f,.177f)+pulse(u,.46f,.53f,.60f);
            float right=pulse(u,.19f,.25f,.32f)+pulse(u,.62f,.70f,.76f);
            b.tapLeft=.82f*left-.65f*(beat1+beat3);b.tapRight=.82f*right-.65f*(beat2+beat4);
            b.contactLeft=.012f*(beat1+beat3);b.contactRight=.012f*(beat2+beat4);
            b.lag+=.14f*(left-right);
        }
        else lean(.52f*(beat1-beat2+beat3-beat4));
        break;
    case TendPlant:
        gaze(.74f*d,.52f-.34f*std::sin(4*pi*u));
        reach(d,w*(.48f+.22f*std::sin(4*pi*u))+.28f*(beat2+beat4));
        b.stretch+=.047f*beat2-.031f*beat3;
        eyes(.51f*beat4);break;
    case Polish:
        if(a.plan.card){
            const float pressLeaf=ramp(u,.38f,.47f)*(1-ramp(u,.60f,.71f));
            gaze(.47f*d,.83f-.28f*pressLeaf);
            b.yaw+=d*1.97f*w;
            if(i){
                // Grip the front of the cabinet first. Only lean toward
                // the cord after the skirt clears the wooden lip.
                const float grip=ramp(u,.03f,.19f)*(1-ramp(u,.82f,.99f));
                const float climb=ramp(u,.15f,.42f)*(1-ramp(u,.63f,.88f));
                const float stroke=std::sin(6*pi*climb);
                p.worldY=floorPlane-111*climb;
                p.depth=-125-12*grip-17*pressLeaf;
                b.lag+=.21f*stroke;b.stretch+=.07f*grip;
                b.tapLeft+=.49f*grip*(1-stroke);
                b.tapRight+=.47f*grip*(1+stroke)+.29f*pressLeaf;
                b.yaw+=.27f*pressLeaf;
                b.bend+=.11f*pressLeaf;
            }else{
                b.orbPulse+=.19f*pressLeaf;
                b.stretch+=.07f*pressLeaf;
            }
            break;
        }
        gaze(.87f*d,.47f+.4f*std::sin(6*pi*u));
        reach(d,(.62f+.26f*std::cos(6*pi*u))*w);
        b.stretch+=.084f*w*std::sin(6*pi*u-.4f);
        b.lag+=i?.17f*w*std::cos(6*pi*u):0;break;
    case Sort:
        gaze(.79f*d,.24f-.57f*(beat2+beat4));press(.64f*(beat2+beat4));
        reach(d,.72f*(pulse(u,.13f,.31f,.52f)+pulse(u,.49f,.7f,.92f)));
        lean(-.36f*d*(beat1+beat3));break;
    case Draw:
        gaze(.82f*d,.03f+.19f*std::cos(phase));
        lean(.38f*d*w+.19f*wave*w);
        if(i)reach(d,.78f*(beat2+beat4));
        else {b.orbPulse+=.16f*(beat2+beat3);eyes(.54f*beat3);}
        break;
    case CurlUp:
        press(.91f*w);eyes(w*.92f,1);lean(-.53f*d*w);b.orbRadius-=.23f*w;
        b.pitch-=.12f*w;b.stretch+=.024f*breath*w;
        if(i){b.tuck=.078f*w;b.tapLeft=.31f*beat1;b.tapRight=.24f*beat3;}
        break;
    case SpinTop:{
        // Put the tip on the rug before winding the stem. A slowing top
        // precesses in a widening circle until the pet steadies it again.
        const float contact=ramp(u,.035f,.16f)*(1-ramp(u,.84f,.97f));
        const float turn=sat((u-.17f)/.66f);
        const float wobble=turn*turn;
        const float phi=2*pi*(5*turn-1.8f*turn*turn);
        angle=d*(-16*pulse(u,.03f,.11f,.17f)+(3+22*wobble)*std::sin(phi)*contact);
        const float tip=12*std::cos(angle*pi/180);
        tx=hx+d*contact*(34+(2+8*wobble)*std::cos(phi));
        ty=mix(hy,p.y-tip,contact);
        gaze(d*.73f,-.76f);
        const float tug=pulse(u,.04f,.155f,.22f)+pulse(u,.78f,.865f,.965f);
        press(.74f*tug);reach(d,tug);
        b.eyeWide+=.11f*pulse(u,.53f,.79f,.91f);
        break;
    }
    case Fly:{
        float gust=pulse(u,.18f,.36f,.52f)+.78f*pulse(u,.5f,.68f,.82f);
        float tug=pulse(u,.33f,.44f,.61f)+.76f*pulse(u,.66f,.76f,.91f);
        b.eyeWide+=.15f*gust;lean(-.41f*d*tug);
        const float line=(63+19*gust-14*tug)*w;
        float tilt=.55f+.20f*std::sin(phase*.61f)+.18f*gust;
        tx=hx+d*line*std::sin(tilt);ty=hy-line*std::cos(tilt);
        angle=d*(22+15*std::sin(phase*.61f-.68f)+15*gust-12*tug)*w;
        gaze(d*(.57f+.37f*gust),.83f);lean(-d*(.32f*w+.61f*tug));reach(d,.58f*gust);
        break;
    }
    case Chime:{
        // Swing around the hanging loop. Two short flicks supply impulses.
        auto swing=[&](float at){
            float elapsed=std::max(0.f,a.age-at*a.length);
            return std::exp(-2.42f*elapsed)*std::sin(11.8f*elapsed);
        };
        angle=d*w*(49*swing(.18f)-39*swing(.61f));
        tx=hx+d*30*w-10*std::sin(angle*pi/180);
        ty=hy-22*w+10*(std::cos(angle*pi/180)-1);
        gaze(.78f*d,.19f);reach(d,beat1+beat3);eyes(.66f*beat4,1);break;
    }
    case Read:
        tx=hx+12*d*w;ty=hy+3*w;angle=d*w*(-6+13*beat3);
        gaze(.62f*std::sin(phase*.78f),-.45f-.19f*u);press(.38f*beat2+.29f*beat4);
        reach(d,.62f*beat3);break;
    case Sail:{
        float shove=ramp(u,.17f,.37f)-ramp(u,.39f,.58f)+ramp(u,.6f,.78f);
        float slide=ramp(u,.08f,.19f)*(1-ramp(u,.80f,.94f));
        const float deck=s.furniture[Desk].gx();
        tx=mix(hx,deck+d*(shove*40-20),slide);
        ty=mix(hy,s.furniture[Desk].y()-24.f,slide)-31*std::sin(pi*slide);
        angle=slide*(3*wave-6*d*(beat1+beat3));
        gaze(d*(.55f+.37f*shove),.29f);reach(d,.77f*beat1+.91f*beat3);break;
    }
    case Wish:
        ty=hy-(45+6*wave)*w;angle=u*360;gaze(.47f*d,.78f);
        eyes(.98f*pulse(u,.3f,.48f,.64f),1);b.stretch+=.061f*w;break;
    case Shelter:
        tx=hx+d*(a.partner>=0?31:5)*w;ty=hy-(i?45:51)*w;
        angle=-d*w*(5+4*wave);scale=1+w*(a.partner>=0?3.25f:1.52f);
        ty-=w*(a.partner>=0?13:7);
        gaze(d*.45f,.49f);reach(d,.68f*w);break;
    case Listen:
        tx=hx+d*(25+3*std::sin(phase*.64f))*w;
        ty=hy-(16+2*std::sin(phase*.98f))*w;angle=-d*(23+6*wave)*w;
        lean(.46f*d*w);eyes(.76f*w,1);b.tapRight=.23f*wave*w;break;
    case Balance:{
        const float off=.36f*wave+.76f*beat2-.95f*beat3;
        const float correct=.34f*std::sin(phase-.59f)+.68f*pulse(u,.32f,.42f,.54f)-.8f*pulse(u,.57f,.70f,.83f);
        tx=hx+off*w*7;ty=hy-(i?41.f:46.f)*w;
        angle=15*off*w;lean(-.66f*correct*w);
        gaze(.52f*off,.80f);b.eyeOpen+=.21f*beat3;b.eyeWide+=.13f*beat2;
        break;
    }
    case DrumBeat:{
        const float place=ramp(u,.02f,.15f)*(1-ramp(u,.84f,.97f));
        const float tap=pulse(u,.135f,.18f,.24f)+pulse(u,.28f,.33f,.41f)+
                        pulse(u,.56f,.61f,.68f)+pulse(u,.72f,.77f,.84f);
        tx=hx+d*25*place;scale=1-.079f*tap;
        ty=mix(hy,p.y-11*scale,place);
        press(.75f*tap);reach(d,.73f*(beat1+beat3));b.tapLeft+=.78f*(beat2+beat4);
        gaze(.45f*d,-.61f);break;
    }
    case Smell:
        ty=hy-10*w;angle=d*(-8+12*wave)*w;
        eyes(.85f*w,1);lean(d*w*(.45f+.34f*push));b.stretch+=.048f*push;break;
    case GuideLight:
        tx=hx+d*(29+5*wave)*w;ty=hy-(17+11*std::cos(.5f*phase))*w;
        angle=11*w*wave;gaze(.83f*d,.49f*wave);reach(d,.57f*w);break;
    case RainWatch:
        gaze(d*(.28f+.57f*wave),.73f*std::cos(phase*.84f));
        lean(.33f*d*w);eyes(.65f*beat3,1);break;
    case LeanInWind:
        lean(-.89f*d*w*(.81f+.18f*wave));press(.43f*w);gaze(d*.68f,.59f);break;
    case Sweep:
        gaze(.80f*wave,-.74f);press(.48f*w);reach(wave,w*std::abs(wave));break;
    case SnowCatch:
        gaze(.62f*wave,.7f);reach(d,.85f*(beat1+beat3));
        eyes(.72f*(beat2+beat4));b.stretch+=.071f*(beat1+beat3);break;
    case FollowStar:
        gaze(1-2*ramp(u,.19f,.76f),.84f-.26f*u);lean((1-2*u)*w*.48f);
        b.eyeOpen+=.22f*w;b.stretch+=.044f*w;break;
    case FollowColors:
        gaze(.91f*std::cos(pi*u),.85f*std::sin(pi*u));lean(w*.65f*std::cos(pi*u));break;
    case NightWatch:
        gaze(.84f*std::sin(phase*.8f),.27f+.63f*std::cos(phase*.6f));
        reach(-d,.44f*beat3);b.orbPulse+=.18f*wave*w;break;
    case MoonBath:
        eyes(.92f*w,1);b.pitch+=.18f*w;b.stretch+=.045f*breath*w;lean(.40f*wave*w);break;
    case YieldSeat:
        lean(-.85f*d*beat2);gaze(.85f*d,.15f);press(.76f*beat3);eyes(.72f*beat4);break;
    case Comfort:
        lean(.77f*d*w);reach(d,.53f*beat2+.60f*beat3);eyes(.73f*w,1);break;
    case Search:
        if(a.plan.item>=0&&s.keepsakes.where(a.plan.item)>=0){
            auto& helper=r[1-i];auto& seen=s.keepsakes.spot[s.keepsakes.where(a.plan.item)];
            if((seen.seen&(2>>i))&&q.site==Inside&&u>.38f&&u<.92f&&
                (helper.step==Idle||helper.step==Lounge||helper.step==Wait)&&q.toy<0){
                helper.hintUntil=s.time+1.35;helper.hintX=toyHome(s,a.plan.item).x;
            }
            if(helper.hintUntil>s.time)gaze((helper.hintX>p.x?1.f:-1.f)*ramp(u,.4f,.69f),.68f);
        }
        press(.88f*w);gaze(.69f*d+.26f*wave,-.54f);lean(.57f*w*wave);
        if(i){reach(d,.75f*beat2+.85f*beat4);}
        b.eyeWide+=.20f*beat4;b.stretch+=.10f*beat4;break;
    case Stretch:
        b.stretch+=.127f*w;lean(d*wave*.81f*w);eyes(.74f*w,1);
        b.tapLeft=.81f*w;b.tapRight=.91f*w;b.orbAngle+=.68f*w;break;
    default:break;
    }
    if(a.hintUntil>s.time&&p.toy<0&&(step==Idle||step==Wait||step==Lounge)){
        float v=ramp(float(a.hintUntil-s.time),0,.61f),dir=a.hintX>p.x?1.f:-1.f;
        b.gazeX+=v*(.86f*dir-b.gazeX);b.gazeY-=.43f*v;b.yaw+=dir*.37f*v;
        if(!i)b.orbAngle+=dir*.76f*v;
        reach(dir,.74f*v);
    }
    // Residual effort follows the actual task, never the camera or frame rate.
    // Grip, floor, ladder and carried-item transforms are left to their solvers.
    if(step==PickUp||step==PutAway){
        const float contact=pulse(reach::progress(p),.38f,.51f,.65f);
        b.eyeOpen*=1-.23f*contact;b.eyeWide+=.069f*contact;
        if(i)b.lag+=.23f*contact;else b.orbPulse+=.067f*contact;
    }else if(step==Stride||step==Mount||step==Dismount){
        float up=a.targetY<a.fromY?1.f:-1.f;
        b.gazeY+=.21f*up*pulse(u,.02f,.18f,.39f);
        b.eyeWide+=.09f*pulse(u,.66f,.805f,.96f);
        if(i)b.lag+=.15f*pulse(u,.78f,.86f,.98f);
    }else if(step==Sleep){
        float drift=pulse(std::fmod(a.age+(i?.9f:0),10.74f),6.63f,7.2f,8.41f)*w;
        if(i)b.tapLeft+=.18f*drift;else b.orbAngle+=.29f*drift;
    }else if(step>=SpinTop&&step<=GuideLight){
        // Follow the manipulated item instead of staring straight ahead.
        float weight=.44f*w;
        b.gazeX+=weight*(std::clamp((tx-p.x)/26.f,-1.f,1.f)-b.gazeX);
        b.gazeY+=weight*(std::clamp((p.y-23.f-ty)/28.f,-1.f,1.f)-b.gazeY);
        if(i)b.lag+=.14f*(beat1-beat2+beat3-beat4);
        else b.orbPulse+=.064f*push;
    }else if(sky){
        // Pane accents and blinks are already staged with the weather.
    }else if(step>=RainWatch&&step<=MoonBath){
        b.eyeWide+=.08f*beat1;
        b.eyeOpen*=1-.33f*beat4;
    }else if(step!=Idle&&!walking&&step!=CozySolo&&step!=CozyPair){
        float inspect=pulse(u,.04f,.14f,.31f);
        b.eyeWide+=.055f*inspect;
        if(i)b.lag+=.13f*(beat1-beat4);else b.orbPulse+=.045f*beat2;
    }
    // A moving companion draws the eyes first, then the head. Keep a short
    // follow-through when the other resident has just passed. Someone resting
    // in bed stays asleep and the visitor softens its own motion instead.
    const bool visit=atHome(s,1-i);
    const bool passing=visit&&(q.action==Travel||q.action==Stride);
    const float separation=visit?std::hypot(q.x-p.x,q.y-p.y):W;
    const float nearby=1-ramp(separation,52,214);
    const float interest=step==Sleep||sky?0:soft*nearby*(passing?1.f:walking?.44f:0);
    auto follow=[&](float old,float value,float speed){
        return mix(old,value,1-std::exp(-dt*speed));
    };
    a.attention=follow(a.attention,interest,interest>a.attention?8.2f:3.9f);
    a.look=follow(a.look,std::clamp((q.x-p.x)/52.f,-1.f,1.f),11.4f);
    a.approach=follow(a.approach,a.look*a.attention,6.4f);
    if(a.attention>.001f||std::abs(a.approach)>.001f){
        float freedom=(step==Sleep||step==CozyPair||step==CozySolo)?0.f:walking?.13f:step==Beckon?.16f:step==Idle||step==Wait||step==Lounge?1.f:.58f;
        if(walking&&q.action==Sleep){
            b.stretch-=.06f*a.attention;
            b.orbRadius-=.24f*a.attention;
        }
        b.gazeX=mix(b.gazeX,.94f*a.look,freedom*a.attention);
        b.gazeY+=freedom*a.attention*std::clamp((p.y-q.y)/72.f,-.42f,.32f);
        b.yaw+=.41f*freedom*a.approach;
        b.eyeWide+=.09f*freedom*a.attention;
        b.sway+=freedom*.032f*a.approach;
        if(i){
            b.lag+=freedom*.18f*a.approach;
            b.tapLeft+=.34f*freedom*std::max(0.f,-a.approach);
            b.tapRight+=.34f*freedom*std::max(0.f,a.approach);
        }else b.orbAngle+=.53f*freedom*a.approach;
    }
    if(!sky&&s.weather!=Clear&&(step==Idle||step==Lounge||step==CurlUp||step==Sleep)){
        // A brief first notice is possible before a seat becomes free. No
        // locomotion, open eyes or cup reach is imposed on a sleeping pet.
        float noticed=pulse(float(s.time-weatherStart),i?.18f:.39f,i?.81f:1.27f,i?2.6f:3.2f);
        auto cue=weatherCue(s,i?.08:.18);
        const float impulse=std::min(1.f,s.weatherPower*1.7f)*noticed*soft;
        if(step==Sleep){
            if(i)b.tapRight+=.12f*impulse;else b.orbRadius-=.08f*impulse;
        }else{
            float bearing=std::clamp((228+57*cue.u*cue.strength-p.x)/90,-1.f,1.f);
            b.gazeX+=impulse*(.82f*bearing-b.gazeX);
            b.gazeY+=impulse*(.73f-.31f*cue.v-b.gazeY);
            b.yaw+=.34f*impulse*bearing;b.pitch+=.16f*impulse;
            b.eyeWide+=.15f*impulse;
            if(i)b.tapLeft+=.27f*impulse;else b.orbPulse+=.091f*impulse;
        }
    }
    if(a.working&&a.partner<0&&!seated&&!sky&&step!=PassTo&&step!=CozySolo){
        // A small preparatory bow and a softer release tie the changing
        // point of contact to the same body that just walked up to it.
        float prepare=pulse(a.age,.02f,.19f,.42f);
        float recover=pulse(a.length-a.age,.03f,.22f,.55f);
        lean(.34f*d*(prepare-.65f*recover));
        press(.28f*prepare-.23f*recover);
    }
    // Frame-time independent follow-through. Body channels lag the eyes
    // slightly. Contacts, tips and the lift curve remain analytically pinned.
    b.gazeX=follow(lastPose.gazeX,b.gazeX,31);
    b.gazeY=follow(lastPose.gazeY,b.gazeY,31);
    b.eyeOpen=follow(lastPose.eyeOpen,std::clamp(b.eyeOpen,.04f,1.28f),49);
    b.eyeWide=follow(lastPose.eyeWide,b.eyeWide,28);
    b.curl=follow(lastPose.curl,b.curl,30);
    if(walking&&!i&&a.age<=a.pre){
        // A long look at the next object must unwind during anticipation,
        // before handing all three axes to the rolling transform.
        b.yaw=follow(lastPose.yaw,b.yaw,26);
        b.pitch=follow(lastPose.pitch,b.pitch,26);
        b.roll=follow(lastPose.roll,b.roll,26);
    }
    if(!walking||i){
        b.yaw=follow(lastPose.yaw,b.yaw,walking?38.f:17.f);
        // A tight detour can require a half-turn. Keep the skirt planted
        // while the head catches up, including on low-refresh displays.
        if(i&&walking)b.yaw=lastPose.yaw+std::clamp(b.yaw-lastPose.yaw,-9.4f*dt,9.4f*dt);
        b.pitch=follow(lastPose.pitch,b.pitch,22);
    }
    b.stretch=follow(lastPose.stretch,b.stretch,walking?44.f:32.f);
    b.bend=follow(lastPose.bend,b.bend,25);
    b.sway=follow(lastPose.sway,b.sway,23);
    b.lag=follow(lastPose.lag,b.lag,21);
    b.rub=follow(lastPose.rub,b.rub,26);
    b.dab=follow(lastPose.dab,b.dab,26);
    b.tuck=follow(lastPose.tuck,b.tuck,19);
    b.tapLeft=follow(lastPose.tapLeft,b.tapLeft,30);
    b.tapRight=follow(lastPose.tapRight,b.tapRight,30);
    if(!walking)b.roll=follow(std::remainder(lastPose.roll,2*pi),b.roll,27);
    b.orbAngle=follow(lastPose.orbAngle,b.orbAngle,19);
    b.orbPulse=follow(lastPose.orbPulse,b.orbPulse,23);
    b.orbRadius=follow(lastPose.orbRadius,b.orbRadius,21);
    if(p.toy<0){p.toyScale=0;a.item=-1;}
    else{
        if(step!=PickUp&&step!=PutAway&&a.item==p.toy&&u<.97f&&step!=SpinTop&&step!=DrumBeat&&step!=Sail){
            const float response=walking?38.f:31.f;
            tx=follow(hx+a.itemX,tx,response);
            ty=follow(hy+a.itemY,ty,response);
            angle=follow(angle+std::remainder(a.itemAngle-angle,360.f),angle,response);
            scale=follow(a.itemScale,scale,response);
        }
        a.item=p.toy;a.itemX=tx-hx;a.itemY=ty-hy;a.itemAngle=angle;a.itemScale=scale;
        const float margin=std::max(12.f,scale*12);
        p.toyX=std::clamp(tx,margin,W-margin);p.toyY=std::max(ty,margin);
        p.toyAngle=angle;p.toyScale=scale;
    }
    if(reach::reaching(p)&&p.toy>=0)reach::transfer(s,p,i);
    else {
        physicalToy(p,q,step,u);
        if(step==Receive&&pair.response&&p.toy>=0){
            float present=pair.response==1?ramp(u,.57f,.94f):0;
            p.propZ=mix(p.depth+31,q.depth+31,present);
        }
    }
    if(i&&walking&&p.toy>=0){
        // Turn the held object with the gripping folds, not the camera.
        p.toyX=p.x+32*std::sin(b.yaw);
        p.propZ=p.depth+31*std::cos(b.yaw);
        p.propY-=5*w;
    }
}
} // namespace prune::world
