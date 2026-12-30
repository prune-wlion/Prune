#include "life_lab.h"
#include <chrono>
#include <iostream>
#include <cassert>
#include <set>
#include <charconv>
#include <string_view>
using namespace prune;
using namespace prune::life;
int main(int argc, char** argv){
    unsigned seed=182603;
    if(argc>1){
        std::string_view arg(argv[1]);
        auto end=arg.data()+arg.size();
        auto parsed=std::from_chars(arg.data(),end,seed);
        if(argc!=2||parsed.ec!=std::errc{}||parsed.ptr!=end||!seed){
            std::cerr<<"Expected one seed in 1..4294967295\n";
            return 2;
        }
    }
    Lab world(seed);
    std::cout<<std::unitbuf;
    auto& l=world.brain;
    auto start=std::chrono::steady_clock::now();
    int lastDone=0,quiet=0,maxGap=0,independent=0,moves[2]{},old=-1;
    int asleep=0,interactive=0,first=0,repeats=0,decisions=0,prior[2]={-1,-1};
    float maxReserved=0,reserved=0;
    int conflict=0,overlap=0,episode=0,longestOverlap=0;
    for(int sec=0;sec<86400;sec++){
        int h=sec%3600;
        if(sec%7200==250)world.inject("focus",0);
        if(sec%7200==610)world.inject("finish",0);
        if(h==1312)world.inject("hide",1);
        if(h==1398)world.inject("show",1);
        if(h==1442)world.inject("orbOff",0);
        if(h==1588)world.inject("orbOn",0);
        if(sec%1217==56)world.inject("startle",sec%2);
        if(sec%987==52)world.inject("drag",sec%2);
        for(int f=0;f<30;f++){
            if(sec%413<8&&f%4==0)world.inject("key",0);
            world.tick(1.f/30);
            if(l.link.active()){
                reserved+=1.f/30;maxReserved=std::max(maxReserved,reserved);
                if(l.link.goal!=Use&&(!world.both||world.focus))++conflict;
            }else reserved=0;
            if(l.prop.present){
                assert(l.link.active()&&l.prop.item>=0&&l.prop.home>=0&&l.prop.owner<=1);
                assert(std::isfinite(l.prop.x+l.prop.y+l.prop.size)&&l.prop.size>=.9f);
                if(l.prop.orb()&&!world.green)++conflict;
            }
            if(l.link.step==OldScene&&old!=l.link.ticket){++first;old=l.link.ticket;}
            if(l.link.step!=OldScene)old=-1;
            if(!l.link.active()&&world.f.scene==Friendship::Free&&world.both&&
               world.world().distance()<Friendship::contact(world.p,world.z)-3){
                if(!episode)std::cout<<"clearance "<<sec<<"s  "<<world.p.pos.x()<<" "<<world.z.pos.x()<<" after "
                  <<(l.trace.empty()?"":l.trace.back())<<"\n";
                ++overlap;longestOverlap=std::max(longestOverlap,++episode);
            }else episode=0;
            for(int i:{0,1}){
                auto& a=l.m[i];
                if(!l.link.active()&&a.node.id>=0&&a.node.t==0&&!a.node.walk){
                    repeats+=prior[i]==a.node.id;
                    prior[i]=a.node.id;++decisions;
                }
                for(float v:a.needs)assert(std::isfinite(v)&&v>=0&&v<=1);
                for(float v:l.bond)assert(v>=0&&v<=1);
                assert(a.memory.size()<=16);
            }
        }
        if(l.m[0].node.id>=0&&l.m[1].node.id>=0&&!l.link.active())++independent;
        for(int i:{0,1})moves[i]+=world.world()[i].pos.moving();
        if(world.p.asleep()||world.z.asleep())++asleep;
        if(l.link.active())++interactive;
        if(world.focus||l.stats.completions!=lastDone){quiet=0;lastDone=l.stats.completions;}
        maxGap=std::max(maxGap,++quiet);
        if(quiet==90){
            std::cout<<"STALL "<<sec<<" "<<world.p.pos.x()<<" / "<<world.z.pos.x()<<" "<<world.f.scene<<" "<<world.world().ready(0)<<world.world().ready(1)<<" "<<l.report(world.world())<<std::endl;
            return 1;
        }
    }
    auto& s=l.stats;
    int oldCount=0,newCount=0,props=0;
    for(int n=0;n<count;++n){
        if(s.started[n])(n<original?oldCount:newCount)++;
        else std::cout<<"not sampled "<<n<<" "<<name(n)<<"\n";
    }
    for(int n:s.objects)props+=n>0;
    std::cout<<"86400 s, 2592000 steps, 30 Hz. seed "<<l.seed<<" CPU simulation elapsed "
             <<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<" s\n";
    std::cout<<"original "<<oldCount<<" / 105, signals + added "<<newCount<<" / 130, props "<<props<<"/20, original joint shows "<<first<<"\n";
    std::cout<<"completed "<<s.completions<<", accepted "<<s.accepted<<", refused "<<s.refused<<", delayed "<<s.hesitated
             <<", timeouts "<<s.timeouts<<", interruptions "<<s.interruptions<<", repairs "<<s.repairs<<"\n";
    std::cout<<"social initiators "<<s.meetings[0]<<" / "<<s.meetings[1]<<", transfers "<<s.transfers<<", returns "<<s.returns
             <<", reclaimed on interruption "<<s.reclaimed<<", searches "<<s.searches<<", naps "<<s.naps<<"\n";
    std::cout<<"independent concurrent s "<<independent<<", reserved s "<<interactive<<", moving s "<<moves[0]<<" / "<<moves[1]
             <<", sleeping s "<<asleep<<", max gap s "<<maxGap<<", max reservation s "<<maxReserved<<"\n";
    std::cout<<"repeats "<<repeats<<"/"<<decisions<<", conflicts "<<conflict<<", free overlap frames "<<overlap
             <<", longest clearance recovery "<<longestOverlap/30.<<" s\n";
    for(int i=0;i<NumMotives;++i)std::cout<<motive(i)<<" "<<s.selected[i]<<"\n";
    assert(s.completions>1000&&independent>100&&s.refused>0&&s.accepted>0&&s.searches>0&&props==20);
    assert(maxGap<90&&conflict==0&&s.meetings[0]&&s.meetings[1]);
    assert(overlap==0&&s.transfers==s.returns+s.reclaimed);
}
