// Exercise the production decision engine at 30 Hz, with no desktop windows.
// Propose goals or inject external events. Never assign a decision or an outcome.
#ifdef NDEBUG
#error "Build life_scenarios without NDEBUG so scenario assertions run."
#endif
#include "life_lab.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <algorithm>
#include <cmath>
#include <string>

using namespace prune;
using namespace prune::life;
namespace {
constexpr float dt=1.f/30;
int tests=0;
void pass(const char* msg) {
    std::printf("PASS %02d  %s\n",++tests,msg);
    std::fflush(stdout);
}
template<class Predicate> bool until(Lab& l,Predicate done,int seconds=45) {
    for(int i=0;i<=seconds*30;++i){
        if(done())return true;
        l.tick(dt);
        auto& b=l.brain;
        if(b.prop.present){
            assert(b.link.active()&&b.prop.item>=0&&b.prop.item<=20);
            assert(std::isfinite(b.prop.x+b.prop.y+b.prop.size+b.prop.depth));
            assert(b.prop.owner>=-1&&b.prop.owner<=1);
            assert(!b.prop.orb()||l.green);
        }
    }
    return false;
}
void reach(Lab& l,Step step,int seconds=45){
    bool ok=until(l,[&]{return l.brain.link.step==step;},seconds);
    if(!ok)std::fprintf(stderr,"no %s, %s\n",stage(step),l.brain.report(l.world()).c_str());
    assert(ok);
}
void freeOfProps(const Lab& l){
    const auto& b=l.brain;
    assert(!b.link.active()&&!b.prop.present&&b.prop.item==-1&&b.prop.owner==-1);
}
bool recalls(const Lab& l,int i,const char* what){
    return l.brain.m[i].recall(what,l.brain.now)>0;
}
void prepare(Lab& l){
    // Occupancy on entry should be identical for both possible initiators.
    for(auto& m:l.brain.m)m.needs={.95f,.93f,.90f,.91f,.90f,.08f};
    l.brain.bond={.81f,.90f,.83f,.02f};
    assert(l.world().ready(0)&&l.world().ready(1));
}
void ask(Lab& l,const char* intent,int from=0) {
    l.inject(intent,from);
    assert(l.brain.link.active()&&l.brain.link.lead==from);
}
void choices(){
    for(int lead:{0,1}){
        Lab l; prepare(l);
        ask(l,"greet",lead);
        reach(l,Reply);
        assert(l.brain.stats.accepted==1&&recalls(l,lead,"邀请被接受"));
        const auto it=l.brain.m[lead].memory.back().cause;
        assert(it==l.brain.m[1-lead].memory.back().cause);
        reach(l,Contact);
        assert(l.world().distance()<l.world().gap()*1.7f);
        reach(l,None);assert(l.brain.bond[Closeness]>.81f&&recalls(l,lead,"一起完成"));
        pass(lead?"zy 发起会合，Prune 接受，双方记忆关联且亲密度增加":
                  "Prune 主动靠近 zy，确认接纳、距离、共同完成和亲密度");
    }
    {
        Lab l; prepare(l);l.brain.m[0].needs[Energy]=.06f;
        ask(l,"invite",1);reach(l,Declined);
        assert(l.brain.stats.refused==1&&l.brain.m[1].ready[PlayTogether]>l.brain.now+20);
        assert(recalls(l,1,"邀请被拒")&&recalls(l,0,"暂缓"));
        reach(l,None);assert(!l.brain.stats.accepted&&!recalls(l,1,"一起完成"));
        pass("低精力婉拒，发起者暂缓邀约，双方留出空间");
    }
    {
        bool thought=false;
        for(unsigned k=1;k<=40&&!thought;k++){
            Lab l(k);
            l.brain.m[0].needs={.53f,.62f,.42f,.56f,.48f,.52f};
            ask(l,"invite",1);
            l.advance(10);
            thought=l.brain.stats.hesitated>0;
            if(thought)assert(l.brain.stats.accepted+l.brain.stats.refused==1);
        }
        assert(thought);pass("回应意愿居中，先犹豫再给出唯一答复");
    }
    {
        Lab l;prepare(l);l.z.motion.perform(Action::Rest);
        ask(l,"invite");reach(l,None,14);
        assert(l.brain.stats.timeouts==0&&recalls(l,0,"轻声收手")&&!l.brain.stats.accepted);
        assert(l.brain.stats.started[S(signals::KeepWatch)]>0&&l.z.motion.restLeft()>11.f);
        freeOfProps(l);pass("同伴仍在长休息，轻声收手并释放预约");
    }
    {
        Lab l;prepare(l);l.inject("far",0);
        const int before=l.world().distance();
        ask(l,"greet");reach(l,Contact);
        assert(l.world().distance()<before/3&&l.brain.stats.started[S(signals::Approach)]);
        pass("相距八百像素时重新会合，经过真实落地移动");
    }
}
void objects(){
    for(int lead:{0,1}){
        Lab l;prepare(l);
        ask(l,lead?"help":"share",lead);
        const int id=l.brain.prop.item;assert(id>=0&&id<20);
        reach(l,Give);
        assert(until(l,[&]{return l.brain.prop.present&&l.brain.prop.owner<0;}));
        assert(l.brain.prop.item==id&&l.brain.prop.receiver==1-lead);
        reach(l,Using);
        assert(l.brain.prop.owner==1-lead&&recalls(l,1-lead,"收到物品"));
        const auto action=l.brain.m[1-lead].node.id;
        if(lead)assert(action==S(signals::PropMend));
        else assert(action>=S(signals::PropInspect)&&action<=S(signals::PropRead));
        reach(l,Returning);reach(l,Pack);
        assert(l.brain.prop.owner==lead&&l.brain.prop.item==id&&recalls(l,lead,"物归原主"));
        reach(l,None);freeOfProps(l);assert(l.brain.stats.returns==1);
        pass(lead?"zy 请求帮忙，Prune 修整并交还原物":"Prune 分享物件，zy 使用后归还，交接途中不重复占有");
    }
    {
        Lab l;prepare(l);l.brain.m[1].needs[Energy]=.01f;
        ask(l,"share");reach(l,Declined);assert(!l.brain.prop.present);
        reach(l,None);freeOfProps(l);assert(!l.brain.stats.transfers);
        pass("拒绝分享时未展示或转移物件，最终释放");
    }
    {
        Lab l;prepare(l);ask(l,"share");reach(l,Give);l.advance(.9);
        assert(l.brain.prop.present);
        l.inject("hide",1);l.advance(.2);freeOfProps(l);
        assert(recalls(l,0,"同伴离开")&&!l.brain.stats.returns);
        l.inject("show",1);l.advance(.1);assert(recalls(l,0,"再次见面"));
        pass("交接时隐藏 zy，清理物件并在重现后记住重逢");
    }
    {
        Lab l;prepare(l);ask(l,"use",1);reach(l,Inspect);
        const int object=l.brain.prop.item;
        l.inject("borrow",0);
        assert(l.brain.link.goal==Use&&l.brain.prop.item==object);
        reach(l,None);freeOfProps(l);assert(recalls(l,1,"物品探索"));
        pass("独处使用物件时，第二个借球请求不能抢占正在用的物品");
    }
    {
        Lab l;prepare(l);l.inject("hide",1);l.advance(.1);
        std::set<int> seen,read,inspect,spin,tap;
        for(int i=0;i<20;++i){
            ask(l,"use");
            reach(l,Using);assert(l.brain.prop.present);
            int item=l.brain.prop.item;
            assert(seen.insert(item).second);
            switch(l.brain.m[0].node.id){
            case S(signals::PropRead):read.insert(item);break;
            case S(signals::PropInspect):inspect.insert(item);break;
            case S(signals::PropSpin):spin.insert(item);break;
            case S(signals::PropTap):tap.insert(item);break;
            default:assert(false);
            }
            reach(l,None);freeOfProps(l);
        }
        assert(read==std::set<int>({4,17})&&inspect==std::set<int>({5,6,18}));
        assert(spin==std::set<int>({0,2,7,8,14,15})&&tap.size()==9);
        assert(seen.size()==20);pass("单宠探索二十件实物，阅读、近看、拨动和轻拍分类正确，轮内不重复");
    }
    {
        Lab l;prepare(l);ask(l,"borrow",1);l.inject("lose",1);
        reach(l,Catching);assert(l.brain.prop.orb()&&recalls(l,1,"借到绿球"));
        reach(l,Missing);assert(recalls(l,1,"弄丢绿球"));
        reach(l,Seeking);reach(l,Found);assert(recalls(l,0,"找到绿球"));
        reach(l,Returning);reach(l,Home);assert(recalls(l,0,"物归原主"));
        reach(l,None);freeOfProps(l);assert(l.brain.stats.searches==1&&l.brain.stats.returns==1);
        pass("借绿球后意外脱手，一同寻找、发现、归还并回轨");
    }
    {
        bool hide=false,direct=false;
        for(unsigned seed=1;seed<=64&&!(hide&&direct);++seed){
            Lab l(seed);prepare(l);ask(l,"borrow");
            reach(l,None);freeOfProps(l);
            if(l.brain.stats.started[S(signals::OrbHide)]>0){
                hide=true;assert(l.brain.stats.searches==1&&recalls(l,0,"找到绿球"));
            }
            if(!l.brain.stats.searches)direct=true;
            assert(l.brain.stats.returns==1);
        }
        assert(hide&&direct);pass("同一借球意图在不同种子下分成藏球找回和直接归还");
    }
    {
        Lab l;prepare(l);ask(l,"borrow");reach(l,Catching);
        assert(l.brain.prop.present);l.inject("orbOff",0);freeOfProps(l);
        l.inject("borrow",1);assert(!l.brain.link.active());
        assert(recalls(l,0,"中断"));pass("传球中关闭绿球，轨道占用清空，后续借球受限");
    }
}

void feelings(){
    {
        Lab l;prepare(l);auto& sad=l.brain.m[0];sad.needs[Mood]=.23f;
        ask(l,"comfort",1);reach(l,Reaction);
        assert(recalls(l,0,"收到安慰")&&sad.needs[Mood]>.36f);
        assert(sad.node.id==S(signals::Thank));reach(l,None);
        assert(recalls(l,1,"一起完成"));pass("安慰低落同伴，心情上升并主动道谢");
    }
    {
        Lab l;prepare(l);l.brain.m[0].needs[Mood]=.25f;
        ask(l,"tease",1);reach(l,Reaction);
        assert(recalls(l,0,"被捉弄")&&recalls(l,1,"惹恼同伴"));
        assert(l.brain.bond[Friction]>.2f&&l.brain.bond[Trust]<.88f);
        pass("心情不佳时玩笑失手，双方分别记住缘由，摩擦上升");
    }
    {
        bool accepted=false,declined=false;
        for(unsigned seed=1;seed<=64&&!(accepted&&declined);++seed){
            Lab l(seed);prepare(l);l.brain.bond[Friction]=.36f;l.brain.bond[Trust]=.57f;
            l.brain.m[0].needs[Mood]=.36f;
            ask(l,"sorry",1);reach(l,Apology);reach(l,None);
            if(l.brain.stats.repairs){
                assert(recalls(l,0,"收到道歉")&&recalls(l,1,"被原谅")&&l.brain.bond[Friction]<.11f);
                accepted=true;
            }else{
                assert(!recalls(l,1,"被原谅")&&l.brain.bond[Friction]>.19f);declined=true;
            }
        }
        assert(accepted&&declined);pass("道歉后存在原谅和希望再等等两种结果，关系变化不同");
    }
    {
        Lab l;prepare(l);l.inject("click",0);l.inject("click",1);
        assert(until(l,[&]{
            auto& a=l.brain.stats.started;return a[S(signals::Bashful)]&&a[S(signals::Curious)];
        },10));
        assert(l.brain.stats.simultaneous);pass("同一轻触，Prune 害羞、zy 好奇，两条动作同时推进");
    }
    {
        Lab l;prepare(l);l.brain.socialDelay=20;l.inject("startle",1);
        assert(until(l,[&]{auto& a=l.brain.stats.started;
            return a[S(signals::Wary)]||a[S(signals::Flinch)];},12));
        assert(recalls(l,1,"吓一跳")&&l.brain.stats.started[S(signals::Startled)]>0);
        pass("受惊后转为警惕或退缩，原因仍在短期记忆中");
    }
    {
        Lab l;l.inject("focus",0);l.inject("click",0);
        auto& a=l.brain.m[0];
        float before=a.recall("被轻触",l.brain.now);l.advance(52);
        float after=a.recall("被轻触",l.brain.now);
        assert(before>after&&after>0&&after<.5f*before);
        for(int n=0;n<20;n++)l.inject("pointer",0);
        assert(a.memory.size()==16&&!recalls(l,0,"被轻触")&&!recalls(l,1,"发现指针"));
        pass("旧事件随时间减弱，新经历只挤出该角色最旧的记忆");
    }
}
void context(){
    {
        Lab l;prepare(l);ask(l,"use");reach(l,Using);
        l.inject("focus",0);l.advance(12);
        freeOfProps(l);assert(!l.brain.active()&&recalls(l,1,"进入专注"));
        l.inject("invite",1);assert(!l.brain.link.active());
        pass("专注中断正在使用的物件，专注期间不再接受新邀约");
    }
    {
        Lab l;prepare(l);l.inject("focus",0);l.advance(5);l.inject("finish",0);
        assert(l.f.scene==Friendship::Celebrate);
        for(int i:{0,1})assert(recalls(l,i,"专注完成"));
        assert(until(l,[&]{auto& a=l.brain.stats.started;
            return a[S(signals::Cheer)]&&a[S(signals::Relieved)];},12));
        pass("专注结束先庆祝，随后各自回应，Prune 放松、zy 喝彩");
    }
    {
        Lab l;prepare(l);ask(l,"rhythm");
        for(int n=0;n<30*23;++n){if(n%4==0)l.inject("key",0);l.tick(dt);}
        assert(recalls(l,1,"新节拍")&&l.brain.stats.started[S(signals::RequestTurn)]>0);
        assert(l.brain.stats.started[S(signals::YieldTurn)]>0);
        reach(l,None);pass("连续键鼠节拍带来换手、领拍和回应，停下后结束");
    }
    {
        Lab day,night;day.inject("day",0);night.inject("night",0);
        day.advance(1.5);night.advance(1.5);
        for(int i:{0,1}){
            auto& a=day.brain.m[i].needs;auto& b=night.brain.m[i].needs;
            assert(b[Energy]<a[Energy]&&b[Play]<a[Play]&&b[Quiet]>a[Quiet]);
        }
        pass("相同初始需求下，夜间精力下降更快、玩心增长更慢、更想安静");
    }
    {
        Lab l;prepare(l);l.inject("sleep",1);l.advance(.5);
        assert(l.z.asleep()&&recalls(l,0,"同伴睡着"));
        int x=l.z.pos.x(),y=l.z.pos.y();l.advance(14);
        assert(l.z.asleep()&&x==l.z.pos.x()&&y==l.z.pos.y());
        assert(l.brain.stats.completions>0&&!l.brain.stats.meetings[0]);
        assert(until(l,[&]{return recalls(l,1,"睡醒");},35));
        pass("zy 睡着时不移动，Prune 能独处，随后 zy 自然苏醒");
    }
    {
        Lab l;prepare(l);l.brain.m[0].needs[Energy]=.3f;l.brain.m[1].needs[Energy]=.28f;
        ask(l,"rest");reach(l,OldScene);assert(l.brain.link.ticket==Deck::SleepBoth||l.brain.link.ticket==Deck::TwinCap);
        assert(until(l,[&]{return l.z.asleep()&&l.p.asleep();}));
        l.inject("wake",1);l.advance(.2);assert(!l.z.asleep()&&l.p.asleep());
        pass("双人合睡选择共同寝具，提前叫醒一方后另一方继续睡");
    }
    {
        Lab a(1918),b(1918);
        for(int n=0;n<60;n++){
            if(n%13==0){a.inject("key",0);b.inject("key",0);}
            a.advance(1);b.advance(1);
            assert(a.brain.report(a.world())==b.brain.report(b.world()));
        }
        assert(a.brain.stats.completions>0);
        pass("固定种子与事件流重放一分钟，逐秒比对完整观察数据");
    }
}
void branching(){
    {
        Lab remembered;prepare(remembered);remembered.brain.m[0].needs[Energy]=.06f;
        ask(remembered,"invite",1);reach(remembered,Declined);reach(remembered,None);
        assert(recalls(remembered,1,"邀请被拒"));
        // Compare the same post-rejection state under identical eligibility
        // and random stream. Remove only the event in the control copy.
        Lab control=remembered;
        auto& events=control.brain.m[1].memory;
        events.erase(std::remove_if(events.begin(),events.end(),[](const Memory& event){
            return event.what=="邀请被拒";
        }),events.end());
        for(auto* l:{&remembered,&control}){
            l->brain.socialDelay=0;
            l->brain.decide(l->world(),1);
        }
        auto utility=[](const Lab& l,Motive goal){
            for(auto [score,target]:l.brain.m[1].candidates)if(target==goal)return score;
            assert(false);return 0.f;
        };
        assert(utility(remembered,Meet)<utility(control,Meet));
        assert(utility(remembered,Explore)==utility(control,Explore));
        pass("保留婉拒记忆会降低再次会合的分数，独自探索的分数不变");
    }
    {
        Lab l;prepare(l);ask(l,"borrow");l.inject("lose",1);
        reach(l,Catching);const auto size=l.brain.prop.size;
        assert(l.brain.prop.present&&l.brain.prop.depth>0);
        reach(l,Seeking);
        assert(l.brain.prop.present&&l.brain.prop.size==size&&l.brain.prop.depth>0);
        assert(l.brain.prop.owner<0&&l.brain.prop.x==l.brain.link.spill&&!l.brain.link.hidden);
        l.inject("hide",1);l.advance(.2);freeOfProps(l);
        assert(!l.brain.stats.returns&&!recalls(l,0,"找到绿球"));
        assert(l.green&&recalls(l,0,"中断"));
        pass("绿球保持原尺寸滚到真实落点，中止搜寻，清除占用且不误报找回");
    }
}
}
int main(){
    choices();objects();feelings();context();branching();assert(tests==30);
    std::printf("PASS %d 个生活情境，30 Hz 状态与轨迹断言通过。\n",tests);
}
