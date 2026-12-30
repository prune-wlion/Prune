#include "life_lab.h"
#include "life_props.h"
#include <iostream>
#include <iomanip>
#include <sstream>

namespace prune::life {
namespace {
const char* actor(int i){return i==0?"Prune":i==1?"zy":"桌面";}
template<class T>void numbers(std::ostream& s,const T& list){
    s<<"[";
    for(size_t i=0;i<list.size();++i)s<<(i?",":"")<<list[i];
    s<<"]";
}
}
Text Life::report(Context w)const{
    std::ostringstream s;
    s<<std::fixed<<std::setprecision(4)<<"{\"time\":"<<now<<",\"seed\":"<<seed<<",\"hour\":"<<w.hour
     <<",\"focus\":"<<(w.focus?"true":"false")<<",\"actors\":[";
    for(int i:{0,1}){
        auto& a=m[i];const auto& n=a.node;
        bool sleep=w[i].asleep(), away=i&&!w.both;
        const char* doing=away?"已隐藏":sleep?"睡眠":n.id>=0?name(n.id):w.focus?"安静陪伴":w[i].pos.moving()?"移动":name(-1);
        s<<(i?",":"")<<"{\"name\":\""<<actor(i)<<"\",\"needs\":";
        numbers(s,a.needs);s<<",\"traits\":";numbers(s,a.traits);
        s<<",\"action\":\""<<doing<<"\",\"goal\":\""<<(sleep?"补充精力":purpose(n.id))
         <<"\",\"stage\":\""<<(sleep?"休息":phase(n))<<"\",\"reason\":"<<std::quoted(a.reason)
         <<",\"intent\":\""<<(n.id>=0?motive(n.goal):w.focus?"专注":sleep?"休息":"观察")<<"\",\"scores\":[";
        bool comma=false;
        for(auto [score,key]:a.candidates){
            s<<(comma?",":"")<<"[\""<<motive(key)<<"\","<<score<<"]";comma=true;
        }
        s<<"],\"memory\":[";comma=false;
        for(const auto& e:a.memory){
            s<<(comma?",":"")<<"["<<e.at<<","<<std::quoted(e.what)<<",\""<<actor(e.from)<<" → "<<actor(e.to)
              <<"\","<<e.change<<","<<std::quoted(e.result)<<","<<e.weight*std::exp((e.at-now)/52.)<<"]";comma=true;
        }
        s<<"]}";
    }
    s<<"],\"bond\":";numbers(s,bond);
    Text obj=prop.item>=0?propName(prop.item):w.green?"轨道绿球":"无";
    Text holder=prop.item>=0?(prop.owner<0?"交接中":actor(prop.owner)):w.green?"Prune":"无";
    if(w.f.scene==Friendship::Secret){obj=name(65+w.f.secret);holder="共同使用";}
    if(w.f.scene==Friendship::Rally){obj="绿球";holder=w.f.passing?"传递中":"Prune";}
    if(w.p.asleep()||w.z.asleep()){
        Text bed=w.f.act==Deck::TwinCap?"双人睡帽":w.f.act==Deck::SleepBoth?"懒人沙发":
            w.p.asleep()&&w.z.asleep()?"靠枕和星星帽":w.p.asleep()?"柔毛靠枕":"星星帽";
        obj=prop.item>=0?obj+" · "+bed:bed;
        if(prop.item<0)holder=w.p.asleep()&&w.z.asleep()?"两只":w.p.asleep()?"Prune":"zy";
    }
    Text lock=link.active()?Text(actor(link.lead))+" · "+stage(link.step):"自由";
    if(prop.receiver>=0)lock+=" → "+Text(actor(prop.receiver));
    s<<",\"message\":"<<std::quoted(message)<<",\"item\":"<<std::quoted(obj)<<",\"owner\":"<<std::quoted(holder)
     <<",\"lock\":"<<std::quoted(lock)<<",\"interrupt\":"<<std::quoted(interruption)<<",\"trace\":[";
    for(size_t k=0;k<trace.size();++k)s<<(k?",":"")<<std::quoted(trace[k]);
    s<<"]}";
    return s.str();
}
Lab::Lab(unsigned seed):brain(seed){
    z.little=true;z.pos.crawler(true);f.rng=brain.seed;
    p.motion=Motion(brain.seed);z.motion=Motion((brain.seed^0x6ca9u)|1);
    for(int i:{0,1}){
        auto& a=i?z:p;
        a.pos.screens({{0,0,1440,900,96}});a.pos.gravity(true);
        a.pos.restore(i?815:665,880,i?53:64,true);
        a.pos.restore(a.pos.x(),a.pos.floorY(),a.pos.height(),true);
    }
}
void Lab::tick(float dt){
    auto w=world();brain.tick(dt,w);
    f.tick(dt,p,z,both,true,true,false,focus,green);
    for(int i=0;i<=int(both);++i){
        auto& a=w[i];a.sleepTick();a.pos.tick(dt);
        if(!i&&green)p.orbit.tick(dt,p.asleep()||focus,p.pos.moving());
        a.motion.quiet(true);a.motion.tick(dt,0,0,false,0,0);
        if(i)z.beanTick(dt,false,focus,brain.active());else p.sleepTick();
        a.bounce.tick(a.pos,true,dt,!i&&a.motion.action()==Action::Jump&&a.motion.pose().lift>0);
    }
}
void Lab::advance(double duration){
    // Smaller residual substeps preserve the exact time in imported recordings.
    while(duration>1.e-8){double dt=std::min(1./30.,duration);tick(float(dt));duration-=dt;}
}
void Lab::inject(const Text& kind,int i){
    auto w=world();
    const char* actions[]={"invite","greet","borrow","use","share","help","comfort","tease","sorry","rest","rhythm"};
    for(int k=0;k<11;++k)if(kind==actions[k]){
        if(!brain.request(w,i,k+PlayTogether,true))brain.log("当前占用，暂缓意向");
        return;
    }
    if(kind=="key"){
        brain.pulse();if(!p.asleep())p.motion.engaged();if(!z.asleep())z.motion.engaged();return;
    }
    if(kind=="night"||kind=="day"){hour=((kind=="night"?23:12)-int(brain.now/3600)%24+24)%24;return;}
    if(kind=="lose"){brain.forceLose=true;return;}
    brain.interrupt(w,"事件介入");
    if(kind=="interrupt"||kind=="hide"||kind=="focus"||kind=="far"||kind=="close")f.stop();
    if(kind=="focus")focus=true;
    else if(kind=="unFocus"||kind=="finish"){
        focus=false;if(kind=="finish"){brain.event(kind,i);f.start(Friendship::Celebrate,p,z,both);}
    }else if(kind=="sleep")w[i].requestSleep();
    else if(kind=="wake")w[i].motion.trigger(Action::Wake);
    else if(kind=="show"||kind=="hide"){
        if(kind=="show"&&!both){
            // Match the desktop's parkFriend() placement on reappearance.
            int d=p.pos.x()<720?1:-1;
            int x=p.pos.x()+d*int(.55f*p.pos.height()+.83f*z.pos.height());
            z.pos.restore(x,p.pos.y()+(p.pos.height()-z.pos.height())/2,z.pos.height(),true);
            z.motion=Motion(brain.seed);z.resetBean();z.bounce={};
        }
        both=kind=="show";
    }
    else if(kind=="orbOff"||kind=="orbOn")green=kind=="orbOn";
    else if(kind=="close"||kind=="far"){
        int d=kind=="far"?800:Friendship::gap(p,z);
        for(int k:{0,1}){auto& a=w[k];a.pos.freeze();a.pos.restore(720+(k?1:-1)*d/2,a.pos.floorY(),a.pos.height(),true);}
    }else brain.event(kind,i);
}
int laboratory(){
    Lab lab;
    Text row;
    while(std::getline(std::cin,row)){
        std::istringstream s(row);Text cmd;s>>cmd;
        int i,n;unsigned seed;double v;
        if(cmd=="reset"&&s>>seed)lab=Lab(seed);
        else if(cmd=="tick"&&s>>v&&std::isfinite(v)&&v>=0&&v<=60)lab.advance(v);
        else if(cmd=="set"&&s>>i>>n>>v&&i>=0&&i<2&&n>=0&&n<6&&std::isfinite(v))lab.brain.m[i].needs[n]=std::clamp(v,0.,1.);
        else if(cmd=="event"&&s>>cmd>>i&&i>=0&&i<2)lab.inject(cmd,i);
        std::cout<<lab.brain.report(lab.world())<<std::endl;
    }
    return 0;
}
}

