#include "life.h"
#include "life_props.h"
#include "toy_gestures.h"
#include <cstdio>

namespace prune::life {
using namespace signals;
namespace {
float sat(float v){return std::clamp(v,0.f,1.f);}
float ease(float t){t=sat(t);return t*t*(3-2*t);}
float mix(float a,float b,float t){return a+(b-a)*t;}
bool nearWall(Context w){
    const auto& z=w.z.pos;
    const int d=w.pair()?-w.side(1):(z.x()>(z.minX()+z.maxX())/2?1:-1);
    return std::abs((d<0?z.minX():z.maxX())-z.x())<std::max(4*z.height(),(z.maxX()-z.minX())/7);
}
float screenU(const Placement& pos){
    return sat(float(pos.x()-pos.minX())/std::max(1,pos.maxX()-pos.minX()));
}
int sector(float u){return std::clamp(int(u*12),0,11);}
// Sample short and long trips in the available lane. A recently explored
// patch loses its novelty for a while. Never force a return to one home X.
int destination(Context w,int i,Mind& a,bool visit){
    auto& p=w[i].pos;
    int lo=p.minX(),hi=p.maxX(),x=p.x(),span=std::max(1,hi-lo);
    if(w.pair()){
        const int d=w.side(i);
        int end=w[1-i].pos.moving()?x:w[1-i].pos.x()-d*w.gap();
        if(d>0)hi=std::min(end,hi);else lo=std::max(end,lo);
    }
    if(hi<=lo)return x;
    const float unit=float(p.height()),edge=sat((a.edgeSeconds-3)/11);
    const float length=std::min(span*.45f,std::max(unit*(i?5.4f:3.9f),span*(.19f+.075f*edge)));
    // Reaching the end of the desk is still a valid excursion. Make it an
    // occasional choice instead of the default destination for every climb.
    const bool tour=edge==0&&a.draw()<.21f;
    int outward=x<(lo+hi)/2?-1:1;
    float best=-100;int result=x;
    for(int k=0;k<12;++k){
        const int d=(k&1)?1:-1;
        const int t=std::clamp(x+d*int(length*(.20f+.8f*a.draw())),lo,hi);
        const float distance=float(std::abs(x-t));
        if(distance<std::min(unit*.75f,.09f*span))continue;
        const float u=float(t-p.minX())/span;
        const float away=sat((.16f-std::min(u,1-u))/.16f);
        const float stale=a.visited[sector(u)];
        float score=a.draw()*.91f+.24f*distance/length-.56f*sat(stale/12.f)
                   -(.06f+edge)*away + (visit&&d==w.side(i)?.82f:0.f)
                   + (tour&&d==outward?.69f:0.f);
        if(score>best){best=score;result=t;}
    }
    return result;
}
const char* who(int i){return i==0?"Prune":i==1?"zy":"桌面";}
bool nap(int n){return n==Deck::SleepBoth||(n>=Deck::PlumNap&&n<original);}
bool collaborative(int goal){return goal>=PlayTogether&&goal<=Concert&&goal!=Use;}
int interact(int item){
    switch(item){
    case 4:case 17:return PropRead;
    case 5:case 6:case 18:return PropInspect;
    case 0:case 2:case 7:case 8:case 14:case 15:return PropSpin;
    default:return PropTap;
    }
}
const char* originals[]={
 "连打两个嗝","背过身偷看","差点翻倒","三级压簧","躲飞虫","憋笑挑战","脸怎么凹了","拧发条","重启一下","谢幕两次","撞到屏幕","绿点指挥家","不行就不行","绕晕了","果冻波浪",
 "数脚数乱了","等等我","软垫蹭蹭","哈欠没忍住","缩成一颗豆","水母练习生","哼两句","打了个寒战","第三个俯卧撑","口哨破音","假装有耳朵","跺脚吓到自己","章鱼拳","试试水温","迷你走秀",
 "耳边坏主意","回旋喷嚏","按一下长一截","脚心怕痒","绝交三秒","倒带重来","空气拔河","拍合照","软弹跷跷板","互相扇风","比比谁高","气跑哪去了","木头人","地板暗号","你看后面",
 "李子待机","李子开心","李子好奇","李子倾听","李子专注","李子小憩","李子惊讶","李子疲惫","李子害羞","李子放松",
 "豆豆待机","豆豆开心","豆豆好奇","豆豆倾听","豆豆专注","豆豆小憩","豆豆惊讶","豆豆疲惫","豆豆害羞","豆豆放松",
 "装睡偷瞄","谁先眨眼","指挥与舞步","鞠躬谢幕","假装失重","落叶盖帽","吹泡泡","静电噼啪","纸飞机兜圈","追萤火虫","陀螺旋风","喷墨乌龙","同撑一把伞","星座连线","缩小魔法",
 "追逐","问候","呼唤","回访","躲猫猫","照镜子","双人伸展","接绿球","切磋","滚动巡游","并肩趴卧","懒人沙发","起跳","翻滚","李子休息","李子雀跃","李子扭捏","李子冷脸",
 "豆豆休息","豆豆雀跃","豆豆扭捏","豆豆冷脸","柔毛靠枕","星星睡帽","双人睡帽"};
static_assert(std::size(originals)==original);
}
const char* name(int n){return n>=added?flourish::names[n-added]:n<0?"留白":n<original?originals[n]:info(n-original).name;}
const char* purpose(int n){
    if(n<0)return "观察周围";
    if(n>=added)return n>=added+20?"回应伙伴的动作":"独自玩耍";
    if(n>=original)return info(n-original).goal;
    if(nap(n))return "恢复精力";
    if(n>=45&&n<65)return "表达感受";
    if(n>=65&&n<80)return "与同伴探索新事物";
    return Deck::cast(n)==3?"培养默契":"独自找乐子";
}
const char* motive(int n){
    static const char* words[]={"四处看看","放慢呼吸","自己玩","换个地方","睡一会儿","邀请玩耍","去找同伴","玩绿球","探索物品","分享发现","请你帮忙","安慰同伴","小恶作剧","好好道歉","一起休息","跟着节拍","静静陪伴","回应经历"};
    return words[n];
}
const char* phase(const Node& n){
    return n.id<0?"观察":n.walk?"移动":n.phase()<.18f?"准备":n.phase()<.45f?"执行":n.phase()<.75f?"接触":"恢复";
}
const char* stage(Step s){
    static const char* words[]={"自由","会合","提议","等一等","回应","婉拒","一起做","合作演出","反应","道歉","修复","告别","取出","观察","传递","使用","收好","借出","接住","掉落","寻找","找回","归还","回到轨道","藏起"};
    return words[s];
}
float Mind::draw(){random^=random<<13;random^=random>>17;random^=random<<5;return (random>>8)/16777216.f;}
// Plan from the energy and need for quiet accumulated before falling
// asleep. Never retime the nap as those needs recover or a friend wakes.
float Mind::napSeconds(int hour,float roll,bool together,bool home)const{
    const float tired=1-sat(needs[Energy]);
    const float dark=sat((std::abs(hour-13)-6.f)/3.f);
    const float comfort=(home?2.5f:0.f)+(together?3.f*traits[Affection]:0.f);
    const float base=11.f+27.f*tired+6.f*sat(needs[Quiet])+9.f*dark+
                     4.f*traits[Patience]-2.f*traits[Activity]+comfort;
    // A restless doze has a shorter tail than a deeply tired sleeper.
    const float u=2.f*sat(roll)-1.f;
    return std::clamp(base+(6.f+7.f*tired)*u*(.7f+.3f*std::abs(u)),9.f,70.f);
}
float Mind::recall(const Text& what,double now)const{
    float v=0;
    for(const auto& a:memory)if(a.what==what)v=std::max(v,float(a.weight*std::exp((a.at-now)/52.)));
    return v;
}
bool Context::ready(int i)const{
    auto& a=(*this)[i];
    return !(reserved&(1u<<i))&&(!i||both)&&!a.pos.projected()&&!a.wantsSleep()&&!a.pos.dragging()&&!a.pos.moving()&&
        a.pos.grounded()&&!a.bounce.spinning()&&a.motion.action()==Action::Idle;
}
Life::Life(unsigned s):seed(s?s:1){
    pauses.random=(seed^0x91dcaf87u)|1u;
    m[0].traits={.33f,.91f,.44f,.60f,.14f};
    m[1].traits={.86f,.39f,.91f,.89f,.77f};
    m[0].needs={.82f,.74f,.48f,.42f,.49f,.47f};
    m[1].needs={.90f,.8f,.78f,.73f,.72f,.21f};
    for(int i:{0,1}){
        auto& a=m[i];a.random=seed^(i?0x61b46d57u:0x8fa1210du);
        if(!a.random)a.random=1;
        a.last.fill(-600);a.wait=(i?2.1f:3.4f)+a.draw()*1.8f;
        a.reason="刚到桌面";
    }
}
void Life::log(const Text& t){
    if(trace.size()>=20) trace.pop_front();
    trace.push_back(std::to_string(int(now))+"s  "+t);
}
void Life::say(int i,const Text& t){message=Text(who(i))+" → "+who(1-i)+"  "+t; log(message);}
void Life::alter(int k,float delta){bond[k]=sat(bond[k]+delta);}
void Life::remember(int i,const Text& what,int from,float delta,const Text& result,float weight){
    auto& a=m[i];auto& mood=a.needs[Mood];
    const float before=mood;
    mood=sat(mood+delta*(.78f+.39f*a.traits[Activity]));
    if(a.memory.size()>=16)a.memory.pop_front();
    a.memory.push_back({now,what,result,from,i,mood-before,weight,link.active()?link.serial:++seq});
}
void Life::event(const Text& kind,int i){
    auto& a=m[i];
    if(kind=="key"){pulse();return;}
    if(kind=="finish"){
        for(int k:{0,1}){
            remember(k,"专注完成",2,.11f);
            m[k].deferred=k?Cheer:Relieved;
            m[k].needs[Play]=sat(m[k].needs[Play]+.14f);
        }
    }else if(kind=="startle"||kind=="drag"){
        bool startled=kind=="startle";
        remember(i,startled?"吓一跳":"被拎起",2,startled?-.23f:i?-.11f:-.035f);
        a.deferred=startled?Startled:i?Sulk:Recover;
        a.needs[Quiet]=sat(a.needs[Quiet]+.21f);
        a.flinch=4;
    }else if(kind=="click"){
        remember(i,"被轻触",2,.08f);
        a.needs[Curiosity]=sat(a.needs[Curiosity]+.16f);
        a.deferred=i?Curious:Bashful;
    }else if(kind=="lose"){forceLose=true;}
    else if(kind=="pointer"){
        remember(i,"发现指针",2,.055f);
        a.needs[Curiosity]=sat(a.needs[Curiosity]-.18f);
    }
}
void Life::pulse(){
    const double pause=now-lastInput;
    lastInput=now;activity=sat(activity+.118f);
    if(pause>4&&now-lastLog>8){
        lastLog=now;
        for(int i:{0,1}){remember(i,"新节拍",2,i?.04f:.012f);m[i].needs[Curiosity]=sat(m[i].needs[Curiosity]+.12f);}
    }
}
void Life::updateMind(Context w,int i,float dt){
    auto& a=m[i];auto& v=a.needs;auto& tr=a.traits;
    bool sleeping=w[i].asleep();
    auto& body=w[i].motion;
    if(body.needsNapPlan()){
        const bool together=w.pair()&&(w.f.scene==Friendship::Nap||
            (w[1-i].wantsSleep()&&w.distance()<=w.gap()*1.6f));
        body.planNap(a.napSeconds(w.hour,body.napRoll(),together,false));
    }
    if(a.sleeping!=sleeping){
        a.sleeping=sleeping;
        if(sleeping){remember(i,"入睡",i,.02f);++stats.naps;
            if(w.pair()){remember(1-i,"同伴睡着",i,0);m[1-i].wait=std::min(m[1-i].wait,1.35f);}}
        else {
            a.napLock=68;
            const bool night=w.hour>=22||w.hour<7;
            const bool near=w.pair()&&w.distance()<4*w.gap();
            body.lookOnWake(w.side(i),night,near);
            const bool touch=body.touchedAwake();
            remember(i,"睡醒",touch?2:i,touch&&night?.006f:.09f,touch?"被轻触":"自然醒");
            a.deferred=touch?(night?RestEyes:Curious):
                near?(w[1-i].wantsSleep()?KeepWatch:CheckIn):WakeStretch;
            a.wait=.88f;
        }
    }
    a.flinch=std::max(0.f,a.flinch-dt);
    a.napLock=std::max(0.f,a.napLock-dt);
    a.wait=std::max(0.f,a.wait-dt);
    const float rate=std::exp(-dt/46.f);
    for(float& freq:a.frequency)freq*=rate;
    const bool night=w.hour>=22||w.hour<7;
    const bool rest=w.focus||a.node.goal==Relax||a.node.goal==Stay;
    v[Energy]=sat(v[Energy]+dt*(sleeping?.029f:rest?.002f:-(.00125f+.0009f*tr[Activity]+(night?.00072f:0)+.0015f*w[i].pos.moving())));
    v[Mood]=mix(v[Mood],i?.75f:.70f,1-std::exp(-dt*(a.recall("收到安慰",now)>.35f?.044f:.009f)));
    v[Curiosity]=sat(v[Curiosity]+dt*(sleeping?-.003f:(.002f+.005f*tr[Interest])*(1+.65f*activity)));
    v[Play]=sat(v[Play]+dt*(sleeping?-.005f:(.003f+.004f*tr[Activity])*(night?.68f:1)));
    v[Social]=sat(v[Social]+dt*(sleeping?-.002f:.002f+.004f*tr[Affection]+(w.distance()>5*w.gap()?.001f:0)));
    v[Quiet]=sat(v[Quiet]+dt*(sleeping?-.028f:rest?-.009f:.00095f+tr[Patience]*.0011f+activity*.003f+(night?.0017f:0)));
}
int Life::pick(int i,const std::vector<int>& options){
    auto& a=m[i];
    if(std::none_of(options.begin(),options.end(),[&](int id){return !used[id];}))
        for(int id:options)used[id]=false;
    int id=-1;float best=-1e6f;
    for(int n:options)if(!used[n]){
        float value=a.draw()-.9f*std::exp(float(a.last[n]-now)/45.f);
        if(n==a.repeat)value-=2;
        if(value>best){id=n;best=value;}
    }
    if(id>=0)used[id]=true;
    return id;
}
int Life::playTicket(Context w,int i){
    std::vector<int> tickets;
    for(int n=0;n<Deck::Count;++n)if(Deck::cast(n)==3&&!nap(n)&&Deck::eligible(n,w.pair(),w.green)){
        if((n==76||n==Deck::Spar||n==34)&&(bond[Friction]>.3f||bond[Trust]<.52f))continue;
        tickets.push_back(lifeID(n));
    }
    return pick(i,tickets);
}
void Life::schedule(Context w,int i,int id,int goal,float seconds){
    auto& a=m[i];
    if(id<0){a.node={};return;}
    float pace=1.14f-.25f*a.traits[Activity]+.09f*(1-a.needs[Energy]);
    if(seconds<=0)seconds=id>=added?Performance::duration(previewID(id)):id>=original?info(id-original).duration*pace:id<65?Performance::duration(id):2.f;
    const int toward=w.pair()?w.side(i):w[i].pos.x()<(w[i].pos.maxX()+w[i].pos.minX())/2?1:-1;
    a.node={id,goal,toward,0,seconds,false};
    a.last[id]=now;a.repeat=id;++stats.started[id];
    log(Text(who(i))+" · "+name(id));
}
void Life::move(Context w,int i,int at,float speed){
    auto& pos=w[i].pos;
    if(w[i].wantsSleep()||pos.moving())return;
    int lo=pos.minX(),hi=pos.maxX();
    if(w.pair()){
        // A travelling partner owns the lane between us. A second pet may
        // walk outwards independently, but cannot target the same gap.
        if(w[1-i].pos.moving()&&w.side(i)*(at-pos.x())>0)return;
        const int limit=w[1-i].pos.x()-w.side(i)*w.gap();
        if(w.side(i)>0)hi=std::min(hi,limit);else lo=std::max(lo,limit);
    }
    if(lo>hi)return;
    at=std::clamp(at,lo,hi);
    if(std::abs(at-pos.x())<3)return;
    const float tempo=m[i].walkingTempo(activity);
    if(i)pos.walkTo(at,speed*tempo);else pos.rollTo(at,tempo*std::min(1.f,speed/2.35f));
    m[i].node.walk=pos.moving();
}

void Life::solo(Context w,int i,int goal){
    auto& a=m[i];auto& v=a.needs;
    auto set=[&](int id){schedule(w,i,S(id),goal);};
    auto select=[&](std::initializer_list<int> ids){
        std::vector<int> choices;for(int id:ids)choices.push_back(S(id));
        schedule(w,i,pick(i,choices),goal);
    };
    if(goal==React){set(a.deferred);a.deferred=-1;return;}
    if(goal==Stay){
        if(w[1-i].wantsSleep()){
            if(w.distance()<w.gap()*1.4f&&a.recall("同伴睡着",now)>.86f){
                set(Tiptoe);move(w,i,w[i].pos.x()-w.side(i)*w[i].pos.height(),1.25f);
            }else select({KeepWatch,EnjoyQuiet,Shush,KeepCompany});
        }else if(activity>.32f)select({Listen,CountBeats,CheckIn});
        else select({KeepCompany,KeepWatch,Nestle,CheckIn,Listen});
    }else if(goal==Walk){
        auto& pos=w[i].pos;
        const bool far=w.pair()&&w.distance()>4*w.gap();
        bool visit=far&&v[Social]>.37f&&!w[1-i].wantsSleep();
        if(i&&pos.screenGrip()&&climbDelay<=0&&nearWall(w)&&a.edgeSeconds<16&&
           (!w.pair()||!w[0].wantsSleep())&&a.draw()<.49f){
            int d=w.pair()?-w.side(i):(pos.x()>(pos.maxX()+pos.minX())/2?1:-1);
            set(PeekAhead);climb=d;climbDelay=95+75*a.draw();
            int edge=d<0?pos.minX():pos.maxX();
            if(pos.x()!=edge)pos.walkTo(edge,3.32f*a.walkingTempo(activity));
            a.node.walk=true;
        }else{
            if(visit)set(SeekFriend);
            else if(!i&&a.draw()<.30f)schedule(w,i,Deck::Roam,goal);
            else select({Sidestep,Follow,TurnBack,Stalk,PeekAhead});
            int dest=destination(w,i,a,visit);
            if(dest!=pos.x())move(w,i,dest,2.53f+a.draw()*.72f);
        }
    }else if(goal==Relax){
        if(v[Energy]<.27f)set(Yawn);
        else select({MorningStretch,Unwind,RestEyes,Daydream,EnjoyQuiet,Settle,CatchBreath,Recover});
    }else if(goal==Nap){
        schedule(w,i,i?Deck::BeanNap:Deck::PlumNap,goal,.7f);
    }else if(goal==Explore){
        if(a.flinch>.2f)select({Wary,Flinch,Brace});
        else if(activity>.32f)select({Listen,CountBeats,Curious});
        else if(w.green&&!i&&a.draw()<.32f)select({OrbGuard,OrbGuide,OrbShow,TakeAim});
        else select({Survey,Listen,InspectGround,SkyWatch,Sniff,ShakeOff,Groom,Balance,Stalk,Daydream,PeekAhead});
    }else if(goal==Perform){
        std::vector<int> list;
        for(int n=0;n<Deck::Count;++n)
            if(Deck::cast(n)==(1<<i)&&!nap(n)&&n!=Deck::Roam&&(w.green||n!=11))list.push_back(lifeID(n));
        const int id=pick(i,list);
        if(id>=Deck::Jump&&id<original){
            constexpr Action actions[]={Action::Jump,Action::Roll,Action::Rest,Action::Happy,
                Action::Shy,Action::Deadpan,Action::Rest,Action::Happy,Action::Shy,Action::Deadpan};
            constexpr float length[]={1.12f,2.48f,13,1.62f,2.95f,3.18f,13,1.62f,2.95f,3.18f};
            w[i].motion.perform(actions[id-Deck::Jump]);
            schedule(w,i,id,goal,length[id-Deck::Jump]);
        }else schedule(w,i,id,goal);
    }
}
void Life::finish(Context w,int i){
    Mind& a=m[i];int goal=a.node.goal,id=a.node.id;
    auto& v=a.needs;
    a.node={};a.wait=1.45f+2.4f*a.draw()+1.7f*a.traits[Patience];
    if(goal==Nap){w[i].requestSleep();a.napLock=85;}
    if(goal==Relax||goal==Stay){
        v[Energy]=sat(v[Energy]+(goal==Relax?.086f:.026f));
        v[Quiet]=sat(v[Quiet]-.21f);
        if(goal==Stay)v[Social]=sat(v[Social]-.11f);
    }
    if(goal==Walk||goal==Explore||goal==Perform){
        v[Energy]=sat(v[Energy]-(goal==Walk?.048f:.030f));
        v[Curiosity]=sat(v[Curiosity]-(goal==Explore?.28f:.104f));
        v[Play]=sat(v[Play]-(goal==Perform?.32f:.061f));
    }
    if(goal!=React)remember(i,name(id),i,goal==Relax?.033f:.014f,"完成",.44f);
    if(id==S(Startled))a.deferred=a.draw()<.45f?Wary:Flinch;
    if(id==S(Flinch))a.deferred=Brace;
    if(id==S(LetDown)&&(v[Mood]<.60f||v[Social]>.76f))a.deferred=Lonely;

    if(goal==Walk&&w.pair()&&w.distance()>5*w.gap()&&v[Social]>.65f)a.deferred=SeekFriend;
    // A completed action already owns a rest interval. Spend part of it
    // on a quiet afterthought, without changing anyone's next decision.
    if(goal!=Nap&&goal!=React&&a.deferred<0&&v[Energy]>.21f&&activity<.57f&&
       !link.active()&&w.f.scene==Friendship::Free&&w.ready(i)&&(i||w.green)){
        const int family=goal==Walk?1:goal==Perform?2:goal==Relax||goal==Stay?3:0;
        const auto& pos=w[i].pos;
        int side=pos.x()<(pos.maxX()+pos.minX())/2?1:-1;
        if(w.pair()&&w.distance()<w.gap()*1.5f)side=-w.side(i);
        if(pauses.start(i,family,side,w.p.orbit.phase,a.wait,now))
            log(Text(who(i))+" · "+flair::catalogue[pauses.scene[i].id].name);
    }
    ++stats.completions;lastProgress=now;
}
void Life::decide(Context w,int i){
    auto& a=m[i];const auto& v=a.needs;auto& b=m[1-i];auto& tr=a.traits;
    auto& scores=a.candidates;scores.clear();
    const bool night=w.hour>=22||w.hour<7;
    const bool sleeping=w.pair()&&w[1-i].wantsSleep();
    const float far=sat((float(w.distance())/w.gap()-1.7f)/4);
    const bool social=w.pair()&&!sleeping&&!link.active()&&socialDelay<=0&&!w[1-i].pos.moving();
    // A later offer belongs to the resident who put it off. Re-evaluate
    // its resources now, without stealing a sleeping or busy partner.
    if(a.promised>=0&&now>=a.expires)a.promised=-1;
    if(a.promised>=0&&now>=a.revisit&&social&&receptive(w,1-i)&&
       a.deferred<0&&b.node.goal!=Nap&&w.f.scene==Friendship::Free){
        int g=a.promised;
        bool game=v[Energy]>.38f&&v[Quiet]<.7f&&b.needs[Energy]>.18f;
        bool valid=g==JoinNap?(v[Energy]<.68f&&b.needs[Energy]<.75f&&
            a.napLock<=0&&b.napLock<=0&&w.f.napCooldown<=0):
            game&&(g!=Pass||w.green)&&((g!=Pass&&g!=Share)||propDelay<=0);
        if(valid&&request(w,i,g)){
            scores.push_back({1.5f,g});++stats.selected[g];
            a.frequency[g]+=1;a.ready[g]=now+12;
            a.reason=Text("想起刚才的约定 · ")+motive(g);
            remember(i,"回访",1-i,.022f,motive(g));a.promised=-1;
            return;
        }
    }
    const float hesitate=a.recall("邀请被拒",now), fear=a.recall("被捉弄",now);
    const float need=v[Social]*.62f+.28f*tr[Affection]+.19f*bond[Closeness]-.64f*hesitate-.32f*fear;
    const float fun=v[Play]*.55f+.29f*v[Energy]+.18f*v[Mood]-.23f*v[Quiet];
    const float fatigue=1-v[Energy];
    auto offer=[&](int k,float value){
        if(a.ready[k]>now&&k!=React)return;
        value-=.20f*a.frequency[k];
        if(collaborative(k)&&b.node.id>=0)value-=b.node.interruptible()?.04f:.23f;
        scores.push_back({value,k});
    };
    if(a.deferred>=0)offer(React,3);
    offer(Explore,.22f+.55f*v[Curiosity]+.16f*tr[Interest]+.20f*activity);
    offer(Relax,.14f+.46f*v[Quiet]+.42f*fatigue+.18f*tr[Patience]+.14f*night);
    offer(Perform,.23f+fun*.75f+.06f*tr[Activity]-.29f*sleeping);
    const auto& pos=w[i].pos;
    bool clear=!w.pair()||w.side(i)*(pos.maxX()+pos.minX()-2*pos.x())<=0
          ||(!w[1-i].pos.moving()&&w.distance()>w.gap()+pos.height());
    float edge=clear?.80f*sat((a.edgeSeconds-11)/18):0.f;
    if(w.pair()&&b.edgeSeconds>17&&w.distance()<2*w.gap()&&
       w.side(i)*(pos.maxX()+pos.minX()-2*pos.x())<0)edge+=.69f;
    if(w[i].pos.grounded())offer(Walk,.37f+.26f*tr[Activity]+.28f*v[Energy]+.13f*far+edge-.27f*sleeping);
    if(a.napLock<=0&&w.f.napCooldown<=0&&v[Energy]<.39f)
        offer(Nap,.01f+fatigue*1.02f+.33f*v[Quiet]+.17f*night-.45f*activity);
    if(w.pair())offer(Stay,.07f+.32f*tr[Patience]+.34f*v[Social]+.17f*bond[Closeness]+.55f*sleeping-.17f*far);
    if(!link.active()&&propDelay<=0&&!sleeping)
        offer(Use,.24f+.48f*v[Curiosity]+.24f*tr[Interest]+.1f*fun);
    if(social){
        float joint=.5f*need+.36f*fun+.17f*bond[Trust]-.28f*bond[Friction]+.28f*(tr[Activity]-.60f);
        offer(PlayTogether,joint+.11f*bond[Duet]);
        const float postponed=a.recall("暂缓",now);
        const bool returnVisit=postponed>.24f&&postponed<.78f&&v[Energy]>.4f&&v[Quiet]<.66f;
        offer(Meet,.62f*need+.47f*far+.09f*bond[Closeness]+.46f*returnVisit);
        if(w.green&&propDelay<=0)offer(Pass,joint+.07f*(1-i)+.09f*bond[Duet]);
        if(propDelay<=0)offer(Share,joint+.18f*v[Curiosity]);
        if(v[Mood]<.57f||a.flinch>0||a.recall("吓一跳",now)>.51f||a.recall("物品探索",now)>.62f)
            offer(Help,.58f+need*.28f+(1-v[Mood])*.56f+.21f*tr[Interest]);
        if(b.needs[Mood]<.6f||b.flinch>0)offer(Console,.44f+.94f*(1-b.needs[Mood])+.22f*tr[Affection]);
        if(bond[Trust]>.45f&&bond[Friction]<.24f)offer(Joke,joint+.42f*tr[Mischief]-.17f-.2f*fear);
        if(bond[Friction]>.15f&&a.recall("惹恼同伴",now)>.09f)offer(Repair,.83f+bond[Friction]);
        if(v[Energy]<.47f&&b.needs[Energy]<.64f&&a.napLock<=0&&b.napLock<=0&&w.f.napCooldown<=0)
            offer(JoinNap,.38f+.52f*fatigue+.24f*need+.31f*night);
        if(activity>.25f||a.recall("新节拍",now)>.75f)offer(Concert,.36f+.78f*activity+.28f*bond[Duet]);
    }
    std::sort(scores.rbegin(),scores.rend());
    if(scores.empty())return;
    float best=-100;int chosen=scores.front().second;
    for(auto [score,k]:scores){
        if(score<scores.front().first-.29f)break;
        float s=score+a.draw()*.27f;
        if(s>best){best=s;chosen=k;}
    }
    if(chosen==React)a.reason="回应刚才的经历";
    else if(chosen==Walk)a.reason=edge>.3f?"往空旷的地方走走":far>.45f?"想缩短距离":"去没逛过的地方";
    else if(chosen==Stay)a.reason=sleeping?"放轻动作，别吵醒同伴":"想靠近一点";
    else if(chosen==Console)a.reason="同伴情绪低落";
    else if(chosen==Concert)a.reason="听见连续节拍";
    else if(chosen==Meet&&a.recall("暂缓",now)>.24f)a.reason="刚才没空，现在想去找它";
    else if(chosen==Repair)a.reason="还记得上次的摩擦";
    else if(chosen==Relax||chosen==Nap||chosen==JoinNap)a.reason=night?"夜深，想歇一会儿":"想安静或恢复精力";
    else if(collaborative(chosen))a.reason=hesitate>.3f?"等了一会儿再试试":"想和同伴一起";
    else a.reason=hesitate>.5f?"刚被婉拒，自己找点事":"好奇与玩心";
    a.frequency[chosen]+=1;
    a.ready[chosen]=now+(chosen==React?0:chosen==Walk?7:chosen==Repair?6:chosen==Joke?65:chosen==Perform?6:12);
    ++stats.selected[chosen];
    if(collaborative(chosen)||chosen==Use){
        if(!request(w,i,chosen))a.wait=1;
    }else solo(w,i,chosen);
}

bool Life::receptive(Context w,int i)const{
    return w.ready(i)&&m[i].node.interruptible()&&!w.focus&&!w.busy;
}
void Life::joint(Context w,Step step,int leader,int partner){
    link.step=step;link.time=0;
    const int i=link.lead,j=1-i;
    schedule(w,i,leader<0?-1:S(leader),link.goal);
    if(link.goal!=Use)schedule(w,j,partner<0?-1:S(partner),link.goal);
    // The action's contact phase sets the handover clock for both performers.
    if(leader>=0&&partner>=0){
        float d=std::max(m[i].node.d,m[j].node.d);
        m[i].node.d=m[j].node.d=d;
    }
    if(prop.item>=0&&!prop.orb()){
        // Leave more time for the actual toy. Keep handling short, but allow
        // for the table distance instead of whipping props across a wide gap.
        float d=step==Using?toy::duration(prop.item):0;
        if(step==Inspect)d=link.goal==Share&&link.round?toy::duration(prop.item):1.17f;
        if(step==Open||step==Pack)d=1.52f;
        if(step==Give||step==Returning)
            d=std::clamp(1.32f+.186f*w.distance()/std::min(w.p.pos.height(),w.z.pos.height()),1.6f,3.8f);
        if(d>0){
            m[i].node.d=d;
            if(link.goal!=Use)m[j].node.d=d;
        }
    }
    link.deadline=std::max(m[i].node.d,m[j].node.d)+1.7f;
}
void Life::approach(Context w){
    int i=link.lead,j=1-i;
    joint(w,Coming,Approach,Wait);
    float room=(1-bond[Closeness])*.38f+bond[Friction]*.37f;
    if(link.goal==Share||link.goal==Help||link.goal==Pass||link.goal==Use)room+=.49f;
    if(link.goal==PlayTogether||link.goal==JoinNap)room=0;
    if(link.goal==Console)room*=.24f;
    int space=int((1+room)*w.gap());
    if(w.distance()>3*w.gap()&&w.distance()>space+3){
        // Close long distances from both ends. Neither can cross the other
        // since the endpoints reserve the whole final interaction space.
        int remaining=w.distance()-space;
        // Share the distance in proportion to each partner's willingness.
        // Neither pet inherits the other's pace, even on a shared approach.
        const float willing0=m[0].walkingTempo(activity),willing1=m[1].walkingTempo(activity);
        const float share=(i?willing1:willing0)/(willing0+willing1);
        int dx=int(std::round(remaining*(share+.14f*(m[i].draw()-.5f))));
        int aim[2]{};
        aim[i]=w[i].pos.x()+w.side(i)*dx;
        aim[j]=w[j].pos.x()+w.side(j)*(remaining-dx);
        w.p.pos.rollTo(aim[0],willing0);w.z.pos.walkTo(aim[1],3.12f*willing1);
        for(int k:{0,1})m[k].node.walk=w[k].pos.moving();
        link.deadline=std::clamp(6.f+remaining/(3.8f*std::min(w.p.pos.height(),w.z.pos.height())),8.f,62.f);
        return;
    }
    int goal=w[j].pos.x()-w.side(i)*space;
    if(goal<w[i].pos.minX()||goal>w[i].pos.maxX()){
        move(w,j,w[i].pos.x()-w.side(j)*space,2.52f);
    }else move(w,i,goal,2.84f);
    link.deadline=std::clamp(5.f+float(w.distance())/(2*w[i].pos.height()),8.f,62.f);
}
bool Life::request(Context w,int i,int goal,bool forced){
    int j=1-i;
    if(!w.enabled||link.active()||w.focus||w.busy||w.f.scene!=Friendship::Free||
       !w.ready(i)||(!forced&&m[i].node.id>=0)||(goal==Pass&&!w.green)||
       (goal!=Use&&(!w.pair()||w[j].wantsSleep())))return false;
    // On stage a hand or a fold already has a physical prop. Allow
    // independent decisions, but wait for the grip to be released before
    // starting another shared activity or taking over the prop layer.
    if(!forced)for(const auto& turn:pauses.scene)
        if(turn.active()&&turn.duration>=4.f)return false;
    if(goal==Use||goal==Share||goal==Help){
        if(std::all_of(pulled.begin(),pulled.end(),[](bool used){return used;}))pulled.fill(false);
        // Draw without replacement. Favourites bias the order, never
        // eligibility. The giver usually thinks of the recipient first.
        const int taste=goal==Share&&m[i].draw()<.77f?j:i;
        float best=-1;
        for(int k=0;k<20;++k)if(!pulled[k]){
            float score=m[i].draw()+m[taste].toyLikes[k]*.23f;
            if(goal==Help&&k==0)score+=3; // a jammed pinwheel
            if(score>best){best=score;prop.item=k;}
        }
        prop.home=prop.owner=i;
    }
    link={};link.serial=++seq;link.goal=goal;link.lead=i;
    if(forced)m[i].reason="外部情境触发意图";
    if(goal==Use){joint(w,Open,PropUnpack,-1);return true;}
    ++stats.meetings[i];
    int ask=goal==Help?AskHelp:goal==Repair?Apologize:goal==Console?Comfort:goal==Share?Offer:
        goal==Pass?(i?OrbAsk:OrbShow):goal==Meet?Beckon:goal==Concert?CountBeats:goal==JoinNap?Yawn:Invite;
    // Don't take control of the recipient until a reply is possible.
    link.step=Asking;link.deadline=6.f+m[i].traits[Patience]*3.8f;
    schedule(w,i,S(ask),goal);
    say(i,motive(goal));remember(j,"收到邀请",i,.01f,"待回应");
    return true;
}
void Life::advance(Context w){
    const int i=link.lead,j=1-i,goal=link.goal;
    const bool local=goal==Use;
    auto& a=m[i];auto& b=m[j];auto& v=b.needs;
    auto pair=[&](Step step,int l,int r){joint(w,step,l,r);};
    auto done=[&](int k){return m[k].node.id<0||(m[k].node.phase()>=1&&!w[k].pos.moving());};
    if(link.step==OldScene){
        if(w.f.scene==Friendship::Nap||w.f.scene==Friendship::Free){
            if(link.ticket==76||link.ticket==34){
                int trickster=link.ticket==76?1:i;
                link.lead=trickster;link.goal=Joke;
                pair(Reaction,Guilty,Hurt);
                remember(1-trickster,"被捉弄",trickster,-.18f);remember(trickster,"惹恼同伴",1-trickster,-.06f);
                alter(Friction,.23f);
            }else release(w,true);
        }
        return;
    }
    if(link.step==Asking){
        // Allow a brief exchange across the end of a rest. If the other
        // resident is settling in, lower the greeting and yield the lane.
        if(link.time>=.3f&&(w[j].motion.restLeft()>1.9f||b.node.goal==Nap)){
            remember(i,"轻声收手",j,0,motive(goal));
            a.reason="先让同伴歇一会儿";socialDelay=4;
            prop={};link={};forceLose=false;
            schedule(w,i,S(i?Shush:KeepWatch),Stay,1.68f);
            a.wait=.75f;
            return;
        }
        if(!done(i))return;
        if(!receptive(w,j)){
            if(a.node.id!=S(Wait))schedule(w,i,S(Wait),goal);
            return;
        }
        if(b.node.id>=0){
            if(b.node.goal==Nap)return;
            b.deferred=b.node.id>=original&&b.node.id<added?b.node.id-original:b.deferred;
            b.node={};
        }
    }else if(!done(i)||(!local&&!done(j)))return;
    switch(link.step){
    case Asking: case Thinking:{
        const float comfort=goal==Console||goal==Repair||goal==Help?.35f:goal==Meet?.20f:0.f;
        float score=.25f*v[Energy]+.18f*v[Mood]+.19f*v[Social]+.15f*v[Play]+
               .13f*b.traits[Affection]+.24f*bond[Trust]+.10f*bond[Duet]+comfort-
               .30f*v[Quiet]-.35f*bond[Friction]-.23f*b.recall("被捉弄",now);
        if(goal==JoinNap)score+=.6f*(.56f-v[Energy])+.48f*v[Quiet]-.18f;
        if(goal==Joke)score-=.16f*b.traits[Patience];
        if(goal==Share||goal==Pass)score+=.13f*v[Curiosity];
        if(link.step==Asking&&score>.37f&&score<.78f&&b.draw()<.31f+.40f*b.traits[Patience]){
            say(j,"让我想想");b.reason="想玩，也想歇一会儿";
            ++stats.hesitated;pair(Thinking,Wait,Hesitate);break;
        }
        bool exhausted=v[Energy]<.14f&&goal!=JoinNap&&goal!=Console;
        link.accepted=!exhausted&&score>.35f+.39f*b.draw();
        if(link.accepted){
            ++stats.accepted;say(j,"好呀");b.reason="愿意回应同伴";
            if(a.promised==goal)a.promised=-1;
            if(b.promised==goal)b.promised=-1;
            remember(i,"邀请被接受",j,.066f);remember(j,"接受邀请",i,.03f);
            pair(Reply,Acknowledge,goal==Help?Encourage:goal==Repair?Forgive:Accept);
        }else{
            ++stats.refused;say(j,"想先歇歇");b.reason="精力或回应意愿不足";
            remember(i,"邀请被拒",j,-.094f,"婉拒");remember(j,"暂缓",i,-.012f,"婉拒");
            if(goal==Pass||goal==JoinNap||goal==Share||goal==PlayTogether){
                b.promised=goal;b.revisit=now+12;b.expires=now+96;
                b.memory.back().result=motive(goal);
            }
            b.needs[Social]=sat(v[Social]+.09f);a.ready[goal]=now+32;
            pair(Declined,LetDown,Refuse);
        }
        break;}
    case Declined:
        pair(Part,GiveSpace,Retreat);
        move(w,i,w[i].pos.x()-w.side(i)*int(w[i].pos.height()*.71f),1.72f);
        break;
    case Reply: approach(w);break;
    case Coming:
        if(w.distance()>w.gap()*2.7f||w.distance()<Friendship::contact(w.p,w.z)-2){interrupt(w,"会合位置不足");return;}
        if(goal==PlayTogether||goal==JoinNap){
            int id=goal==JoinNap?pick(i,{Deck::SleepBoth,Deck::TwinCap}):playTicket(w,i);
            if(id<0){interrupt(w,"无可用活动");return;}
            link.ticket=id;link.step=OldScene;link.time=0;link.deadline=65;
            w.f.schedule(ticketID(id),w.p,w.z,true,w.green);
            a.node=b.node={id,goal,1,0,(id<65||id>=added)?Performance::duration(previewID(id)):id==76?9.6f:5.5f,false};
            ++stats.started[id];a.last[id]=b.last[id]=now;log(Text("一起 · ")+name(id));
        }else if(goal==Pass){
            prop.item=20;prop.owner=prop.home=0;prop.receiver=1;
            pair(Lend,i?OrbCatch:OrbLend,i?OrbLend:OrbCatch);
        }else if(goal==Share||goal==Help)pair(Open,PropUnpack,Curious);
        else if(goal==Joke)pair(Contact,Tease,Puzzled);
        else if(goal==Repair)pair(Apology,Apologize,Hesitate);
        else if(goal==Console)pair(Contact,Comfort,Bashful);
        else if(goal==Concert)pair(Contact,CountBeats,Ready);
        else pair(Contact,Greet,CheckIn);
        break;
    case Contact:
        if(goal==Joke){
            if(b.draw()<.24f+.45f*bond[Duet]&&v[Mood]>.54f){
                pair(Reaction,Proud,Delighted);
            }else{
                remember(j,"被捉弄",i,-.23f);remember(i,"惹恼同伴",j,-.065f);
                alter(Friction,.27f);alter(Trust,-.069f);say(j,"有点过分啦");
                pair(Reaction,Guilty,v[Mood]<.40f?Sulk:Hurt);
            }
        }else if(goal==Console){
            remember(j,"收到安慰",i,.20f);say(j,"谢谢你");pair(Reaction,KeepCompany,Thank);
        }else if(goal==Concert){
            pair(Reaction,YieldTurn,CountBeats);
        }else pair(Reaction,KeepCompany,Nestle);
        break;
    case Reaction:
        if(goal==Joke&&b.recall("被捉弄",now)>.78f){
            if(a.draw()<bond[Closeness]+.16f){pair(Apology,Apologize,Listen);say(i,"对不起");}
            else {link.accepted=false;pair(Part,GiveSpace,TurnBack);}
        }else if(goal==Concert&&link.round<2&&(!link.round||activity>.23f)){++link.round;pair(Contact,CountBeats,RequestTurn);}
        else pair(Part,Goodbye,Acknowledge);
        break;
    case Apology:
        if(b.draw()<.21f+.46f*bond[Trust]+.35f*v[Mood]){
            remember(j,"收到道歉",i,.14f);remember(i,"被原谅",j,.08f);
            alter(Friction,-.29f);alter(Trust,.08f);++stats.repairs;
            say(j,"和好啦");pair(Mending,Relieved,Forgive);
        }else{link.accepted=false;say(j,"再等一等");pair(Part,Retreat,GiveSpace);}
        break;
    case Mending:pair(Part,Reconcile,KeepCompany);break;
    case Part:release(w,link.accepted);break;
    case Open:
        pulled[prop.item]=true;++stats.objects[prop.item];
        // Sometimes the giver can't resist trying a favourite once
        // before passing it on. The open toy stays in its owner's hand.
        if(goal==Share&&a.toyLikes[prop.item]>b.toyLikes[prop.item]&&
           a.draw()<.22f+.48f*a.traits[Mischief]){
            link.round=1;
            pair(Inspect,interact(prop.item),RequestTurn);
        }else pair(Inspect,PropInspect,local?-1:PeekAhead);
        break;
    case Inspect:
        if(local)pair(Using,interact(prop.item),-1);
        else {prop.receiver=j;say(i,goal==Help?"能帮忙看看吗":"给你玩");pair(Give,PropOffer,PropReceive);}
        break;
    case Give:
        if(goal==Help){
            link.mended=b.draw()<.16f+.36f*bond[Duet]+.22f*v[Energy]+.13f*b.traits[Patience];
        }
        prop.owner=j;prop.receiver=-1;++stats.transfers;
        remember(j,"收到物品",i,.083f);
        pair(Using,PropShare,goal==Help?PropMend:interact(prop.item));
        break;
    case Using:
        if(goal==Help&&!link.mended&&!link.tryingAgain){
            link.tryingAgain=true;
            link.mended=b.draw()<.30f+.38f*bond[Trust]+.24f*v[Energy];
            remember(j,"换个角度",i,0,"再试一次");
            pair(Using,Encourage,PropMend);break;
        }
        if(goal==Help){
            for(int k:{i,j})remember(k,link.mended?"修好了":"仍然卡住",j,link.mended?.08f:-.018f);
        }
        if(local||goal==Share){
            auto& likes=m[local?i:j].toyLikes;
            int k=prop.item;
            const int affinity=local?i:j;
            // Books, paper boats and light for prune, spinning and
            // percussive toys for zy. Mood and success reinforce familiarity.
            bool familiar=affinity?(k==0||k==3||k==8||k==10):(k==1||k==4||k==6||k==17);
            int gain=(m[affinity].needs[Mood]>.54f?1:0)+int(familiar)+int(!local);
            int old=*std::max_element(likes.begin(),likes.end());
            if(old==7&&gain>0)for(auto& n:likes)if(n)--n;
            likes[k]=static_cast<unsigned char>(std::min(7,int(likes[k])+gain));
        }
        if(!local){prop.receiver=i;say(j,goal==Help?(link.mended?"修好啦":"还没修好"):"还给你");pair(Returning,PropReceive,PropOffer);}
        else pair(Pack,PropStow,-1);
        break;
    case Pack:release(w,true);break;
    case Lend:
        ++stats.transfers;prop.owner=1;prop.receiver=-1;
        remember(1,"借到绿球",0,.08f);pair(Catching,i?OrbVolley:TakeAim,i?TakeAim:OrbVolley);break;
    case Catching:
        if(forceLose||b.draw()<.16f+.24f*(1-bond[Duet])){
            forceLose=false;remember(1,"弄丢绿球",1,-.13f,"意外");say(1,"帮我找找");
            // The slipping hand determines which way the ball rolls.
            // Keep the catch on this monitor and assign it to the nearer pet.
            const auto& pos=w.z.pos;
            float h=float(pos.height()),d=float(w.side(0));
            float x=pos.x()-d*.53f*h;
            float speed=m[1].draw();
            float target=x+d*(speed<.47f?-(.37f+speed*.93f):.62f+speed*1.04f)*h;
            link.spill=std::clamp(target,float(pos.minX()),float(pos.maxX()));
            link.boundary=target!=link.spill;
            link.finder=link.boundary?0:
                (std::abs(link.spill-w.p.pos.x())<std::abs(link.spill-w.z.pos.x())?0:1);
            pair(Missing,i?OrbLose:Warn,i?Warn:OrbLose);
        }else if(!link.round++&&m[1].draw()<m[1].traits[Mischief]){
            link.hidden=true;link.finder=1;
            pair(HideBall,i?OrbHide:Puzzled,i?Puzzled:OrbHide);
        }else {
            prop.receiver=0;pair(Returning,i?OrbReturn:OrbRecall,i?OrbRecall:OrbReturn);
        }
        break;
    case HideBall:case Missing:{
        ++stats.searches;
        int seeker=link.hidden?OrbSeek:link.boundary?OrbRecall:OrbChase;
        int watching=link.hidden?Puzzled:Warn;
        int k=link.finder;
        pair(Seeking,i==k?seeker:watching,i==k?watching:seeker);
        if(!link.hidden&&!link.boundary){
            auto& pos=w[k].pos;
            int d=link.spill>pos.x()?1:-1;
            float advance=std::abs(link.spill-pos.x())-.52f*pos.height();
            if(advance>pos.height()*.12f)move(w,k,pos.x()+d*int(advance),2.6f);
        }
        break;}
    case Seeking:{
        int k=link.finder;
        remember(0,"找到绿球",k,.085f,link.boundary?"边沿召回":link.hidden?"在触手下":"接住");
        if(k)remember(1,"接住绿球",1,.08f);
        pair(Found,i==k?OrbFind:Determined,i==k?Determined:OrbFind);break;}
    case Found:prop.receiver=0;pair(Returning,i?OrbReturn:OrbRecall,i?OrbRecall:OrbReturn);break;
    case Returning:
        ++stats.returns;prop.owner=prop.home;prop.receiver=-1;
        remember(prop.home,"物归原主",1-prop.home,.068f);
        if(prop.orb()){prop={};pair(Home,i?Thank:OrbSoothe,i?OrbSoothe:Thank);}
        else pair(Pack,PropStow,Thank);
        break;
    case Home:release(w,true);break;
    default:break;
    }
}

void Life::release(Context w,bool ok){
    const int i=link.lead;
    bool local=link.goal==Use;
    const bool comfort=link.goal==Console;
    const bool effort=link.goal==PlayTogether||link.goal==Concert||link.goal==Pass;
    const int tired=m[0].needs[Energy]<=m[1].needs[Energy]?0:1;
    const bool settle=ok&&effort&&m[tired].needs[Energy]<.43f;
    if(local)propDelay=8;
    else{
        socialDelay=ok?5.5f:9.f;
        if(ok){
            alter(Closeness,comfort?.043f:.022f);alter(Trust,comfort?.054f:.013f);
            alter(Duet,effort?.047f:comfort?.004f:.012f);alter(Friction,comfort?-.075f:-.035f);
        }
    }
    for(int k:{0,1})if(!local||k==i){
        auto& a=m[k];auto& n=a.needs;
        a.wait=1.75f+a.draw()*2.2f;
        if(ok){
            remember(k,local?"物品探索":"一起完成",local?i:1-k,.044f);
            n[Play]=sat(n[Play]-(comfort?.028f:.21f));
            float cost=local?.034f:comfort?(k==i?.023f:-.039f):
                effort?(.079f+.027f*a.traits[Activity]+(k==i?.014f:0)):.036f;
            n[Energy]=sat(n[Energy]-cost);
            if(comfort){
                a.wait=k==i?.92f:.24f;
                a.deferred=k==i?KeepCompany:Relieved;
                n[Quiet]=sat(n[Quiet]-(k==i?.04f:.16f));
            }else if(settle){
                a.wait=k==tired?.14f:.86f;
                a.deferred=k==tired?CatchBreath:Nestle;
                n[Quiet]=sat(n[Quiet]+(k==tired?.23f:.11f));
            }
            n[Curiosity]=sat(n[Curiosity]-(local?.29f:.1f));
            if(!local)n[Social]=sat(n[Social]-.39f);
            if(link.goal==Concert)n[Quiet]=sat(n[Quiet]+.13f);
            if(link.ticket>=0)remember(k,name(link.ticket),i,.024f);
            if(link.goal==JoinNap)a.napLock=75;
            if(local||link.goal==Repair)a.deferred=Content;
            if(link.goal==Help)a.deferred=link.mended?Proud:Puzzled;
        }else if(k==i)a.deferred=LetDown;
        if(!local)a.ready[link.goal]=std::max(a.ready[link.goal],now+19);
        if(!w[k].wantsSleep())a.reason=ok?"心满意足，缓一缓":"留点空间";
        a.node={};
    }
    log(ok?"收势，释放占用":"各自安静一会儿");
    if(ok&&!local&&!comfort&&!settle&&link.goal!=JoinNap&&w.pair()&&w.green&&w.ready(0)&&w.ready(1)&&
       w.f.scene==Friendship::Free&&activity<.64f&&w.distance()>=Friendship::contact(w.p,w.z)&&
       w.distance()<=2.65f*w.gap()){
        const int family=link.goal==Concert?2:(link.goal==PlayTogether||link.goal==Joke)?1:
            (link.goal==Console||link.goal==Help||link.goal==Repair)?3:0;
        if(pauses.start(2,family,w.side(0),w.p.orbit.phase,std::min(m[0].wait,m[1].wait),now))
            log(Text("一起 · ")+flair::catalogue[pauses.scene[0].id].name);
    }
    ++stats.completions;lastProgress=now;
    prop={};link={};
}
void Life::interrupt(Context w,const char* why){
    interruptActors(w,3,why);
}
void Life::interruptActors(Context w,unsigned actors,const char* why){
    actors&=3u;
    if(!actors)return;
    // A proposed invitation owns only the initiator until the reply. A
    // solo prop has a single owner for its whole lifetime. An accepted
    // joint routine must release both tracks and reclaim any shared prop.
    const unsigned leader=1u<<link.lead;
    const bool cancelLink=link.active()&&(link.goal!=Use||(actors&leader));
    if(cancelLink&&link.goal!=Use)actors|=link.step==Asking?leader:3u;
    if(actors==3||(pauses.scene[0].active()&&pauses.scene[0].pair()))pauses.stop();
    else pauses.scene[actors==2]={};
    if(cancelLink||((actors&2)&&(climb||m[1].node.id>=0))||((actors&1)&&m[0].node.id>=0)){
        if(prop.item>=0&&(link.step==Catching||link.step==Missing||link.step==HideBall||
           link.step==Seeking||link.step==Found||link.step==Returning||
           (link.step==Using&&link.goal!=Use))){
            ++stats.reclaimed;
            remember(prop.home,"收回物品",prop.home,0,why);
        }
        interruption=why;log(Text("暂停 · ")+why);++stats.interruptions;
        // Peek and close-up ink wiping both bring their projected centres
        // together. Release that contact before returning to free movement.
        const bool closeContact=link.step==OldScene&&w.pair()&&
            (w.f.scene==Friendship::Peek||
             (w.f.scene==Friendship::Secret&&w.f.secret==11&&!w.f.orbWipe))&&
            w.distance()<Friendship::contact(w.p,w.z);
        if(link.step==OldScene&&w.f.automaticAct&&w.f.scene!=Friendship::Nap)w.f.stop();
        for(int i:{0,1})if(actors&(1u<<i)){
            auto& a=m[i];
            if(a.node.id>=0){
                if(a.node.walk||link.step==OldScene)w[i].stopTravel();
                remember(i,"中断",2,-.01f,why,.48f);
                if(!w[i].wantsSleep()&&a.deferred<0)a.deferred=Recover;
            }
            a.node={};a.wait=.57f+.75f*a.draw();
        }
        lastProgress=now;
        if(actors&2)climb=0;
        if(cancelLink||actors==3){
            link={};prop={};forceLose=false;
            socialDelay=2;
        }
        if(closeContact&&w.f.scene==Friendship::Free&&!w.p.pos.dragging()&&!w.z.pos.dragging())
            w.f.scene=Friendship::Withdraw;
    }
}
void Life::updateProp(Context w,float dt){
    auto& p=prop;
    if(p.item<0)return;
    Step s=link.step;
    if(!p.orb()&&s!=Open&&s!=Inspect&&s!=Give&&s!=Using&&s!=Pack&&s!=Returning)return;
    p.age+=dt;
    float u=m[link.lead].node.phase();p.u=u;
    const float h=float(w.p.pos.height()),z=float(w.z.pos.height());
    const float unit=w.pair()?std::min(h,z):h;
    const int dir=w.side(0);
    float floor=w.p.pos.floorY()+.5f*h;
    float f=sat((u-.28f)/.36f);
    p.present=true;
    if(p.orb()){
        // Use the same posed orbit as the character pass, including the
        // preparatory lean and the catch. Never draw a second satellite.
        Pose plum=w.p.pose();OrbPoint orb=w.p.orbit.point();
        pose(w,0,plum,orb);
        float x=w.p.pos.x()+h*(.5f*orb.x+.26f*plum.sway+.5f*plum.bend);
        float y=w.p.pos.y()-h*(.5f*orb.y+plum.lift+.625f*plum.stretch);
        const float bx=w.z.pos.x()-dir*.53f*z,by=w.z.pos.y()+.122f*z;
        p.floor=floor;p.direction=dir;
        p.size=.2075f*h;
        p.x=bx;p.y=by;
        if(s==Lend||s==Returning){
            float a=s==Lend?f:1-f;
            // Launch from the orbit once. A free ball keeps its horizontal
            // speed instead of following the moving orbit throughout flight.
            if(s==Lend&&(f==0||p.anchorY==0)){p.anchorX=x;p.anchorY=y;}
            if(s==Lend){x=p.anchorX;y=p.anchorY;}
            float loft=.57f*std::max(h,z)+.06f*w.distance();
            bool direct=s==Returning&&link.finder==0;
            float fromX=direct?w.p.pos.x()+dir*.47f*h:bx;
            float fromY=direct?w.p.pos.y()+.11f*h:by;
            p.x=mix(x,fromX,a);p.y=mix(y,fromY,a)-4*a*(1-a)*(direct?.16f*h:loft);
            p.depth=mix(orb.z*50*h/std::max(h,z),46.f,ease(a*3.5f));
            p.present=a>.001f;
            p.owner=direct||a<.02f?0:a>.98f?1:-1;
        }else if(s==Catching){
            p.depth=46;
            float volley=toy::arc(u,.14f,.537f)+.62f*toy::arc(u,.537f,.858f);
            p.x-=dir*unit*.145f*volley;p.y-=unit*.73f*volley;
        }else if(s==HideBall||s==Missing||s==Seeking||s==Found){
            // A deliberate tuck leaves the green rim peeking from under
            // the near skirt. A slip rolls across its front instead.
            const float rim=w.z.pos.x()-dir*(.70f*z+p.size*.5f);
            const float cover=w.z.pos.x()-dir*.615f*z;
            const float ground=floor-.5f*p.size;
            if(!link.hidden){
                const float a=s==Missing?u:1.f;
                const float drop=sat(a/.36f);
                const float roll=toy::glide(sat((a-.23f)/.76f));
                p.x=mix(bx,link.spill,.21f*drop+.79f*roll);
                p.y=mix(by,ground,drop*drop)-unit*(.13f*toy::arc(a,.36f,.635f)+.04f*toy::arc(a,.635f,.80f));
                p.depth=46;p.owner=a>.15f?-1:1;
                if(s==Found){
                    float catchUp=ease((u-.11f)/.77f);
                    float cx=link.finder?bx:w.p.pos.x()+dir*.47f*h;
                    float cy=link.finder?by:w.p.pos.y()+.11f*h;
                    p.x=mix(link.spill,cx,catchUp);
                    p.y=mix(ground,cy,catchUp)-unit*(link.boundary?.73f:.39f)*toy::arc(u,.11f,.88f);
                    p.depth+=26*toy::arc(u,.11f,.88f);
                    if(catchUp>.86f)p.owner=link.finder;
                }
                return;
            }
            // Retrieval is a nudge out of hiding followed by a lift, not a
            // reversed recording of a falling ball.
            if(s==Found){
                float lift=ease((u-.51f)/.38f);
                p.x=mix(mix(cover,rim,ease(u/.54f)),bx,lift);
                p.y=mix(ground,by,lift)-unit*.06f*toy::arc(u,.51f,.89f);
                p.depth=mix(-58,46,ease((u-.24f)/.36f));
                p.owner=u>.53f?1:-1;
            }else{
                float a=s==Seeking?1.f:u;
                float impact=sat(a/.355f),roll=toy::glide(sat((a-.355f)/.623f));
                p.x=mix(mix(bx,rim,impact),cover,roll);
                p.y=mix(by,ground,impact*impact);
                if(s!=HideBall)p.y-=unit*(.079f*toy::arc(a,.355f,.615f)+.016f*toy::arc(a,.615f,.734f));
                p.depth=mix(46,-58,ease((a-.255f)/.24f));
                p.owner=a>.35f?-1:1;
            }
        }
        return;
    }
    if(s==Inspect&&link.goal==Share&&link.round){
        Exchange demonstrate=link;
        demonstrate.goal=Use;demonstrate.step=Using;
        toy::place(p,w,demonstrate,u);
        if(p.item==0)p.rotor=u;
    }else toy::place(p,w,link,u);
}
void Life::tick(float dt,Context w){
    now+=dt;
    activity*=std::exp(-dt*.65f);
    socialDelay=std::max(0.f,socialDelay-dt);propDelay=std::max(0.f,propDelay-dt);
    climbDelay=std::max(0.f,climbDelay-dt);
    alter(Friction,-dt*(.0018f+.004f*bond[Friction]));
    for(int k:{Closeness,Trust,Duet})bond[k]=mix(bond[k],k==Duet?.40f:.66f,1-std::exp(-dt*.0017f));
    if(wasFocus!=w.focus){
        wasFocus=w.focus;
        for(int i:{0,1}){remember(i,w.focus?"进入专注":"结束安静",2,0);m[i].reason=w.focus?"陪你安静工作":"恢复自主活动";}
    }
    if(wasVisible!=w.both){interrupt(w,"同伴可见性改变");wasVisible=w.both;remember(0,w.both?"再次见面":"同伴离开",1,w.both?.085f:-.052f);}
    if(!(w.reserved&1))updateMind(w,0,dt);
    if(w.both&&!(w.reserved&2))updateMind(w,1,dt);
    const bool external=w.f.scene!=Friendship::Free&&w.f.scene!=Friendship::Nap&&link.step!=OldScene;
    if(!w.enabled||w.focus||w.busy||external||w.f.queued){
        interrupt(w,!w.enabled?"自主玩耍关闭":w.focus?"专注优先":external?"已有演出":"用户互动");
        wasEnabled=false;lastProgress=now;return;
    }
    wasEnabled=true;
    // The handoff can also start between ticks (e.g. a pointer response).
    // Repeated masks are inert once their actor has relinquished the node.
    if(w.reserved)interruptActors(w,w.reserved,"交给独立交互");
    for(int i:{0,1}){
        auto& scene=pauses.scene[i];
        if(!scene.active())continue;
        if(link.active()||!w.ready(i)||w.f.scene!=Friendship::Free||m[i].node.id>=0||
           (!i&&!w.green)||(scene.pair()&&(!w.pair()||w.side(i)!=scene.side))){
            if(scene.pair())pauses.stop();
            else scene={};
        }else scene.age+=dt;
    }
    for(int i=0;i<=int(w.both);++i){
        if(w.reserved&(1u<<i))continue;
        auto& a=m[i];const float u=screenU(w[i].pos);
        for(float& v:a.visited)v*=std::max(0.f,1-dt/76.f);
        a.visited[sector(u)]+=dt;
        a.edgeSeconds=(u<.116f||u>.884f)?std::min(40.f,a.edgeSeconds+dt):0;
    }
    if(link.active()&&((!w.pair()&&link.goal!=Use)||(link.goal==Pass&&!w.green)||
       (link.step!=OldScene&&(w[link.lead].wantsSleep()||(link.goal!=Use&&w[link.other()].wantsSleep()))))){
        interruptActors(w,1u<<link.lead,"同伴休息或资源不可用");return;
    }
    if(link.active()){
        link.time+=dt;
        if(link.time>link.deadline){
            ++stats.timeouts;remember(link.lead,"等待超时",link.other(),-.056f,"未完成");
            // An unanswered offer can expire while the other pet is still
            // resting. Only an accepted activity owns both residents.
            interruptActors(w,1u<<link.lead,"等待超时");return;
        }
    }
    for(int i:{0,1}){
        auto& a=m[i];auto& n=a.node;
        if(n.id<0)continue;
        if(link.step==OldScene){n.t=w.f.time;continue;}
        if(!n.walk||!w[i].pos.moving())n.t+=dt;
        if(n.walk&&!w[i].pos.moving()&&i&&climb){
            w.z.pos.climb(climb,2.5f+2*a.draw());climb=0;
        }
        const bool bound=link.active()&&(i==link.lead||(link.goal!=Use&&link.step!=Asking));
        if(!bound){
            if(w[i].wantsSleep()){a.node={};continue;}
            if(n.phase()>=1&&!w[i].pos.moving())finish(w,i);
        }
    }
    if(link.active())advance(w);
    updateProp(w,dt);
    if(link.active()&&link.goal!=Use)return;
    if(w.pair()&&w.distance()<Friendship::contact(w.p,w.z)-1&&!w.p.wantsSleep()&&!w.z.wantsSleep()){
        if(w.ready(0)&&w.ready(1)){
            // A restored companion can be wedged between Prune and the
            // monitor boundary. Move the other pet first if necessary.
            Friendship::makeRoom(w.p,w.z,w.gap());
            if(!w.p.pos.moving())move(w,1,Friendship::beside(w.p,w.z,w.gap()),1.8f);
        }
        return;
    }
    for(int k=0;k<2;k++){
        int i=(next+k)%2;
        if((link.active()&&link.lead==i)||!w.ready(i)||m[i].node.id>=0||m[i].wait>0)continue;
        decide(w,i);
        if(link.active()&&link.goal!=Use)break;
    }
    if(!link.active()&&m[0].node.id>=0&&m[1].node.id>=0)++stats.simultaneous;
    next=1-next;
    stats.longest=std::max(stats.longest,now-lastProgress);
}
bool Life::pose(Context w,int i,Pose& pose,OrbPoint& ball)const{
    if(w.reserved&(1u<<i))return false;
    const auto& n=m[i].node;
    if(n.id<0){
        const auto& scene=pauses.scene[i];
        if(!scene.active()||!w.enabled||w.busy||w.focus||w.f.queued||link.active()||
           w.f.scene!=Friendship::Free||!w.ready(i)||(!i&&!w.green))return false;
        if(scene.pair()&&(!w.pair()||!w.green||!w.ready(1-i)||m[1-i].node.id>=0||w.side(i)!=scene.side))return false;
        return scene.apply(i,pose,ball);
    }
    if(w[i].wantsSleep()||w[i].pos.moving()||link.step==OldScene||w[i].pos.dragging())return false;
    if(n.id>=original&&n.id<added){
        int side=n.side;
        if(prop.present&&link.goal==Use&&i==prop.home)side=prop.x>w[i].pos.x()?1:-1;
        bool involved=link.goal!=Use||i==prop.home;
        bool playing=involved&&prop.present&&(link.step==Using||
            (link.step==Inspect&&link.goal==Share&&link.round));
        if(prop.item>=0&&!prop.orb()&&involved&&prop.direction)
            side=i==prop.home?prop.direction:-prop.direction;
        signals::apply(n.id-original,i,n.phase(),side,(playing?.32f:1.f)*(.80f+.2f*m[i].needs[Energy]),pose,ball);
        if(prop.present&&involved&&(n.id>=S(OrbShow)||link.step==Seeking||link.step==Found)){
            const float k=ease(n.phase()/.16f)*ease((1-n.phase())/.2f);
            const auto& pos=w[i].pos;
            pose.gazeX=mix(pose.gazeX,std::clamp((prop.x-pos.x())/pos.height(),-1.f,1.f),.66f*k);
            pose.gazeY=mix(pose.gazeY,std::clamp((pos.y()-prop.y)*1.65f/pos.height(),-1.f,1.f),.78f*k);
        }
        if(playing){
            if(link.goal==Help){
                toy::mend(prop,link,i,side,pose);
                if(i==0&&w.green&&prop.item==0)toy::assist(prop,w.p.pos,pose,ball);
            }else{
                toy::respond(prop,i,prop.owner==i,side,pose);
                if(i==0&&prop.owner==0&&w.green)toy::assist(prop,w.p.pos,pose,ball);
            }
        }
        return true;
    }
    if(n.id>=65&&n.id<added)return false;
    Performance solo;solo.preview=previewID(n.id);solo.stamp=n.t;
    return solo.apply(w.f,w.p,w.z,i,0,0,pose,ball);
}
} // namespace prune::life
