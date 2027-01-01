// Isolated fixtures for the ten home audit cases. No user world or input.
#include "home_attention.h"
#include "room_space.h"
#include "door_gestures.h"
#include "world_memory.h"
#include "world_weather.h"
#include "world_travel.h"
#include "life.h"
#include <cassert>
#include <iostream>
#include <set>

namespace prune::world {
struct HomeProbe {
    State s;
    WorldLife w;
    life::Life life{45};
    HomeProbe(){
        layout(s,0);s.autonomous=false;s.open=true;
        for(int i:{0,1}){
            auto& p=s.pet[i];p.site=Inside;p.x=i?263:174;p.depth=63;
            auto& a=w.r[i];a.inside=true;
        }
        tick(1);
    }
    void tick(int count){
        for(int i=0;i<count;++i){
            s.time+=1./60;w.tick(s,life,1.f/60);
            assert(s.pet[0].toy<0||s.pet[0].toy!=s.pet[1].toy);
        }
    }
    void meet(){
        for(int i:{0,1})for(int d:{-1,1}){
            PeekLook look;
            auto idle=doorPose(doorSlot(i,2),i,.45f,float(d));
            auto nearby=idle;
            for(int j=0;j<20;++j)look.sample(2,0.57f,1.f,1.f/60);
            look.play(nearby,i,float(d));
            assert(nearby.center<=0&&nearby.pose.gazeY>idle.pose.gazeY);
            if(i)assert(nearby.center<idle.center);
            else assert(std::abs(nearby.hand.x)>1);
            for(int j=0;j<40;++j)look.sample(3,4,0,1.f/60);
            look.play(idle,i,float(d));assert(idle.pose.gazeX*d<0);
        }
        std::cout<<"11 door approach / withdraw both sides\n";
    }
    void gift(bool sleepy,bool interrupt){
        w.pair={0,Shell,Souvenir};s.pet[0].toy=Shell;
        life.m[1].needs[life::Energy]=sleepy?.23f:.92f;
        for(int i:{0,1}){
            auto& a=w.r[i];a.partner=1-i;a.working=true;a.face=i?-1:1;
            a.plan={Sofa,i?-1:Shell,i?Receive:PassTo};
            w.begin(s,i,a.plan.act,.3f,s.pet[i].x,s.pet[i].y);
        }
        tick(21);
        assert(s.pet[1].toy==Shell&&w.pair.response==(sleepy?2:1));
        tick(60);
        if(interrupt){
            w.use(s,0,Rug);
            assert(s.pet[1].toy==Shell&&w.pair.lead==-1);
        }else{
            for(int i=0;i<300&&w.pair.lead>=0;i++)tick(1);
            assert(w.pair.lead<0&&s.pet[sleepy?1:0].toy==Shell);
        }
        std::cout<<"12 ownership and gift ending "<<sleepy<<" cancelled "<<interrupt<<"\n";
    }
    void misplaced(){
        auto& k=s.keepsakes;
        k.spot[0]={Spindle,3};k.spot[1]={Bell,1};
        auto& a=w.r[0];a.plan={Chest,Spindle,Search};a.working=true;
        w.begin(s,0,Search,2,s.pet[0].x,s.pet[0].y);tick(85);
        assert(w.r[1].hintUntil>s.time&&w.r[1].hintX==toyHome(s,Spindle).x);
        tick(45);
        assert(a.plan.item==Spindle&&a.plan.act==SpinTop);
        for(int i=0;i<900&&s.pet[0].action!=SpinTop;i++)tick(1);
        assert(s.pet[0].action==SpinTop&&s.pet[0].toy==Spindle&&k.where(Spindle)<0);
        assert(k.where(Bell)==1);
        std::cout<<"13 empty basket -> witnessed corner -> unique pickup\n";
    }
    void seats(){
        for(int seat:{Sofa,Cushion,Pouf}){
            bool saw=false;
            for(int n=1;n<600&&!saw;n++){
                HomeProbe h;
                h.s.autonomous=true;h.s.time=30;
                h.w.rng=n*12346;
                for(auto& a:h.s.pet)a.likes[seat]=1;
                h.w.coordinate(h.s,h.life,.02f);
                if(h.w.pair.event!=Rivalry)continue;
                saw=true;
                assert(h.w.pair.favored==seat);
                h.s.autonomous=false;
                for(int t=0;t<1800&&h.s.pet[0].action!=YieldSeat&&h.s.pet[1].action!=YieldSeat;++t)h.tick(1);
                assert(h.s.pet[0].action==YieldSeat||h.s.pet[1].action==YieldSeat);
                assert(h.s.pet[0].furniture==seat&&h.s.pet[1].furniture==(seat==Sofa?Sofa:Rug));
                assert(std::hypot(h.s.pet[0].x-h.s.pet[1].x,h.s.pet[0].depth-h.s.pet[1].depth)>=50);
            }
            assert(saw);
        }
        std::cout<<"14 sofa, cushion and pouf reservations\n";
    }
    void entrance(){
        Journey lead;
        for(int i=0;i<60;i++)lead.holdForFollower(false,1.f/60);
        assert(lead.opening(0)==0);
        for(int i=0;i<60;i++)lead.holdForFollower(true,1.f/60);
        assert(lead.opening(0)>.17f&&lead.opening(1)==1);
        for(int i=0;i<60;i++)lead.holdForFollower(false,1.f/60);
        assert(lead.opening(0)==0);
        std::cout<<"15 no follower, next in line, footing lost\n";
    }
    void sky(){
        s.weather=Shooting;s.time=1;
        assert(paneCue(s,false).strength>.9f&&paneCue(s,true).strength==0);
        s.time=2.8;
        assert(paneCue(s,true).strength>.6f&&paneCue(s,false).strength==0);
        std::cout<<"16 two independent trail samples\n";
    }
    void interruption(){
        auto& k=s.keepsakes;
        s.lastDay=100;k.carers=3;k.watered=99;
        s.open=false;tick(240);assert(!k.flourish&&w.r[0].residence>3);
        s.open=true;s.roomObscured=true;tick(120);assert(!k.flourish);
        s.roomObscured=false;tick(55);
        auto point=[&]{OrbPoint ball{0,0,0};w.hand(s,ball);return ball.y;};
        const float full=point(),age=k.flourish;
        assert(full>1&&age>.89f&&age<.94f);
        s.pet[1].site=Desktop;tick(1);
        assert(point()<full&&point()>.7f);
        tick(50);assert(point()<.005f&&k.flourish==age);
        s.pet[1].site=Inside;tick(1);assert(point()<.3f);
        tick(180);assert(k.flourish>=2.8f);
        std::cout<<"17 closed and obscured pause, orb release on zy exit at "<<age<<" and resume\n";
    }
    void pin(int i){
        auto& p=s.pet[i];const auto& q=s.pet[1-i];
        const float start=q.x,depth=q.depth;
        bool moved=false;
        for(int j=0;j<1200&&!(s.keepsakes.party&(1<<i));j++){
            const float x=p.x,z=p.depth,y=p.worldY;
            tick(1);moved|=p.action==Travel;
            assert(std::hypot(x-p.x,y-p.worldY,z-p.depth)<7.f);
            assert(q.x==start&&q.depth==depth);
        }
        assert(moved&&(s.keepsakes.party&(1<<i))&&p.action==Polish);
        if(!i){
            OrbPoint ball{};w.hand(s,ball);
            auto& b=p.pose;
            assert(std::abs(p.x+27*(ball.x+.52f*b.sway+b.bend)-218)<1);
            assert(std::abs(p.worldY-27-27*(ball.y+2*b.lift+1.25f*b.stretch)-300)<1);
            assert(std::abs(p.depth+27*ball.z+170)<1);
        }else{
            assert(std::hypot(p.x-224,p.worldY-299,p.depth+177)<32);
            assert(p.pose.tapRight>.5f);
        }
        tick(156);assert(p.worldY>406);
    }
    void missedPin(){
        s.souvenirDue=true;
        s.pet[1].site=Desktop;
        for(int n=0;n<1200&&(s.pet[0].action!=Polish||s.pet[0].phase<.33f);++n)tick(1);
        assert(s.pet[0].action==Polish);
        s.open=false;tick(210);
        assert(s.souvenirDue&&!s.keepsakes.party&&!s.keepsakes.ceremony[0]);
        s.open=true;tick(240);
        assert(s.souvenirDue&&s.keepsakes.party==1);
        std::cout<<"20 interrupted card approach, one leaf on next visible contact\n";
    }
    void dates(){
        namespace fs=std::filesystem;
        auto root=fs::current_path()/("experience-"+std::to_string(GetCurrentProcessId()));
        assert(fs::create_directory(root));
        WorldSave data;assert(data.load(s,life,root,true));
        auto& k=s.keepsakes;
        std::tm date{};date.tm_year=126;date.tm_mon=2;date.tm_mday=1;date.tm_hour=12;
        Clock clock;clock.set(s,date);
        for(int i:{0,1,0}){
            auto& a=w.r[i];a.plan={Plant,-1,TendPlant};a.step=TendPlant;a.working=true;
            w.complete(s,life,i);
        }
        assert(k.carers==3&&k.watered==s.lastDay);
        s.open=false;
        date.tm_mday=9;clock.set(s,date); // seventh day passed entirely offline
        tick(480);assert(s.souvenirDue&&!k.party&&!k.flourish);
        assert(data.save(s,life));
        HomeProbe shut;assert(data.load(shut.s,shut.life,root,true));
        assert(shut.s.souvenirDue&&!shut.s.keepsakes.party);
        date.tm_mday=10;clock.set(s,date);assert(s.souvenirDue);
        s.pet[1].site=Desktop;s.open=true;pin(0);assert(k.party==1);
        for(int i:{0,1})for(int j=0;j<20;j++)life.m[i].toyLikes[j]=i?7-j%8:j%8;
        k.spot[1]={Bell,3};
        assert(data.save(s,life));
        HomeProbe next;assert(data.load(next.s,next.life,root,true));
        next.s.autonomous=false;
        clock.set(next.s,date);auto& mem=next.s.keepsakes;
        assert(mem.watered==k.watered&&mem.carers==3&&mem.party==1&&mem.where(Bell)==1);
        assert(mem.spot[1].seen==3);
        for(int i:{0,1})assert(life.m[i].toyLikes==next.life.m[i].toyLikes);
        assert(next.s.souvenirDue);
        // Resume on the real floor, matching Engine::start and the entry.
        for(int i:{0,1}){
            auto& p=next.s.pet[i];
            auto at=space::landing(next.s,i,{i?125.f:p.x,space::aisle});
            p.x=at.x;p.depth=at.y;p.site=Inside;
        }
        next.s.open=true;next.pin(1);
        assert(mem.party==3&&mem.flourish>=2.8f&&!next.s.souvenirDue);
        assert(data.save(next.s,next.life));
        HomeProbe again;
        assert(data.load(again.s,again.life,root,true));
        assert(again.s.keepsakes.flourish>=1.84f&&again.s.keepsakes.party==3);
        auto n=next.s.events.size();next.tick(240);
        assert(next.s.events.size()==n);
        date.tm_mday=11;clock.set(next.s,date);assert(!mem.party&&mem.carers==3);
        fs::remove(root/"world.bin");fs::remove(root/"world.prev");fs::remove(root);
        std::cout<<"05,17,20 reload toy affinity, plant, witnessed toy and anniversary across dates\n";
    }
    void radio(){
        std::set<int> rhythms;
        for(unsigned station=0;station<4;station++){
            HomeAttention h;Room::Feedback f;f.x=119;f.y=246;f.z=-97;f.station=station;
            assert(h.hear(f,s));int sum=0;
            for(int j=0;j<100;j++){
                h.tick(.016f,s);Pose b;FaceRig lids;
                h.look(s,1,b,lids);
                sum+=int(j*100*(b.tapRight+b.tapLeft));
            }
            rhythms.insert(sum);
        }
        assert(rhythms.size()==4);
        s.phase=Midnight;
        HomeAttention h;Room::Feedback f;f.x=119;f.y=246;f.z=-97;
        h.hear(f,s);h.tick(.9f,s);
        Pose b;FaceRig lids;h.look(s,1,b,lids);
        assert(!b.tapRight&&!b.tapLeft);
        std::cout<<"18 four distinct beats and silent night gaze\n";
    }
    void overhead(){
        CeilingLook c;
        for(int i:{0,1}){
            c={};s.pitch=0;
            for(int j=0;j<120;j++)c.sample(s,i,.016f,1,true);
            assert(c.weight==0);
            s.pitch=1.57f;
            for(int j=0;j<120;j++)c.sample(s,i,.016f,1,true);
            Pose p;OrbPoint ball{};c.apply(s,i,p,ball);assert(p.pitch>.7f);
            if(!i)assert(ball.y>1.f);
            for(int skip:{0,1}){
                s.pet[i].action=skip?Sleep:Idle;s.pet[i].toy=skip?-1:Bell;
                Pose a;c.apply(s,i,a,ball);assert(!a.pitch);
            }
        }
        std::cout<<"19 top view and sleep / item priority\n";
    }
};
}
int main(){
    using prune::world::HomeProbe;
    HomeProbe{}.meet();
    for(bool t:{false,true})for(bool cancel:{false,true})HomeProbe{}.gift(t,cancel);
    HomeProbe{}.misplaced();HomeProbe{}.seats();HomeProbe{}.entrance();
    HomeProbe{}.sky();HomeProbe{}.interruption();HomeProbe{}.missedPin();HomeProbe{}.dates();HomeProbe{}.radio();HomeProbe{}.overhead();
}
