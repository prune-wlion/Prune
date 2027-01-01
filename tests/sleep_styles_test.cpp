#include "night.h"
#include "life.h"
#include "octopus.h"
#include "renderer.h"
#include "world_life.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <string>
#include <array>
#include <fcntl.h>
#include <io.h>

namespace {
using namespace prune;
using namespace slumber;

Night::Track track(Style style,float time=6.32f,float out=0,int h=140,int k=115,int side=1){
    Night::Track bed;
    bed.kind=style<Fan?Night::Pillow:style<Foreheads?Night::Stars:style%2?Night::Sofa:Night::Bonnet;
    bed.side=side;bed.style=style;bed.time=time;bed.out=out;
    bed.stage={float(h),float(k),std::ceil(.53f*h+.76f*k),float(bed.support(h,k)),float(bed.support(k,h))};
    return bed;
}

void habits(){
    for(int group:{0,1,2}){
        auto n=group==2?pairCount:soloCount;
        life::Life life(123);
        Album a;
        a.conditions(life,22,true);
        for(int pass=0;pass<12;pass++){
            std::set<Style> picks;
            for(int j=0;j<=n;j++){
                auto item=a.draw(group);
                assert(!picks.count(item));
                picks.insert(item);
                assert(item==Classic||(item<Fan?0:item<Foreheads?1:2)==group);
            }
        }
        a.conditions(life,12,false);
        for(int j=0;j<44;j++){
            auto item=a.draw(group);
            assert(item!=ChinRest&&item!=WatchHand&&item!=LongReach&&item!=SidePocket);
            assert(item!=Pinky&&item!=Shelter&&item!=Cloud&&item!=Lullaby);
        }
    }
    int changed=0;
    for(unsigned i=1;i<=50;i++){
        life::Life lives(i*829);
        Album calm,busy;
        lives.m[0].needs={.02f,.13f,.12f,.1f,.8f,.97f};
        calm.conditions(lives,23,true);
        lives.m[0].needs={.99f,.99f,.88f,.92f,.2f,.06f};
        busy.conditions(lives,12,true);
        changed+=calm.draw(0)!=busy.draw(0);
    }
    assert(changed>22);
    printf("PASS three non-repeating bags with classics, orb hidden, habit and mood response %d/50\n",changed);
}

void supports(){
    float narrow[2]={10,10},overhang[2]={-10,-10};
    int cases=0;
    // Four classic tickets, both sleeping directions, new solos and duets.
    for(int id=-3;id<Count;id++)for(int side:{-1,1})for(int frame=0;frame<91;frame++){
        auto bed=track(Style(std::max(0,id)),6.f+frame*.127f,0,140,115,side);
        if(id<=0)bed.kind=id==0?Night::Stars:id==-1?Night::Pillow:id==-2?Night::Sofa:Night::Bonnet;
        for(int j:{0,1}){
            if((!j&&bed.kind==Night::Stars)||(j&&bed.kind==Night::Pillow))continue;
            Pose p;OrbPoint orb{};
            bed.apply(j,p,orb);
            auto b=bearing(p,j);
            float span=b.right-b.left,edge=std::max(b.left-b.mid,b.mid-b.right);
            narrow[j]=std::min(narrow[j],span);overhang[j]=std::max(overhang[j],edge);
            assert(std::isfinite(span+edge)&&span>(j?.48f:.24f));
            // Projected centre must have cloth under it on both sides.
            assert(edge<-.025f);
            if(j)assert(std::abs(p.wallTurn)<.12f);
            ++cases;
        }
    }
    std::printf("Footprint %d samples, minimum span %.3f / %.3f, max overhang %.3f / %.3f\n",
                cases,narrow[0],narrow[1],overhang[0],overhang[1]);
}

// Independent reference: shape the entire skin and project it as the vertex
// shader does. Comparing two calls to bearing() misses sparse-sample errors.
struct Skin {
    float bottom=2,left=2,right=-2,orbDistance=2;
    std::array<float,1024> edge;
    Skin(const Pose& p,bool little,const Night::Track& bed,const OrbPoint& ball){
        static auto plum=makeBody(),octopus=makeOctopus();
        if(little)shapeOctopus(octopus,p,bed.time,.025f);
        edge.fill(-1000);
        const float sy=1+p.stretch,sx=1/std::sqrt(sy);
        const float h=little?bed.stage.k:bed.stage.h;
        const float rise=little?bed.stage.zRise:bed.stage.pRise;
        const float side=bed.side*(little?-1:1);
        const sculpt::V hand{ball.x+.52f*p.sway+p.bend,ball.y+2*p.lift+1.25f*p.stretch,ball.z};
        for(auto& v:(little?octopus:plum).vertices){
            auto foot=sculpt::rotateY({v.x,v.y,v.z},p.yaw);
            auto q=sculpt::rotateZ(sculpt::rotateX(foot,-p.pitch),p.roll);
            if(little){
                q=q+(foot-q)*(1-sculpt::step(v.y,-.91f,-.30f));
                q.y=std::max(q.y,std::min(-1.f,v.y));
            }
            q.x=q.x*sx+.5f*p.bend*(1+q.y)*(1+q.y);
            q.y=(1+q.y)*sy-1;
            q.z*=sx;
            if(little)q=sculpt::rotateZ(q,p.wallTurn);
            q.x+=2*p.sway;q.y+=2*p.lift;
            float x=.5f*q.x*(1-p.tuck),y=.5f*(q.y+1)*(1-p.tuck);
            bottom=std::min(bottom,y);
            left=std::min(left,x);right=std::max(right,x);
            int row=std::clamp(int(3*(y*h+rise)+12),0,int(edge.size())-1);
            edge[row]=std::max(edge[row],x*h*side);
            if(!little)orbDistance=std::min(orbDistance,sculpt::dot(q-hand,q-hand));
        }
    }
    float overlap(const Skin& other,float apart)const{
        float worst=-1000;
        for(size_t j=0;j<edge.size();j++)worst=std::max(worst,edge[j]+other.edge[j]-apart);
        return worst;
    }
};

void contact(){
    float overlap=0,groundError=0,orbDepth=0,margin=10;
    int cases=0;
    for(int id=1;id<Count;id++)for(int side:{-1,1}){
        for(auto [h,k]:{std::pair{32,144},std::pair{144,32},std::pair{140,115},std::pair{144,144}}){
            for(int gap:{0,1,2}){
                if(id<Foreheads&&gap)continue;
                for(float t:{1.26f,3.23f,5.13f,7.71f,21.37f,32.81f}){
                    auto bed=track(Style(id),t,std::max(0.f,t-32.6f),h,k,side);
                    auto& s=bed.stage;
                    s.recallCatch=true;s.dreamSeed=1741;
                    if(gap==1)s.apart=std::ceil(.9f*std::round((side>0?.4f:.414f)*h+.66f*k));
                    if(gap==2)s.apart=std::floor(1.21f*s.apart);
                    Pose p,z;OrbPoint ball=Orbit::at(t*.81f+2.36f);
                    if(bed.kind!=Night::Stars)bed.apply(false,p,ball);
                    if(bed.kind!=Night::Pillow)bed.apply(true,z,ball);
                    Skin f(p,false,bed,ball),g(z,true,bed,ball);
                    for(bool little:{false,true}){
                        if((little&&bed.kind==Night::Pillow)||(!little&&bed.kind==Night::Stars))continue;
                        const auto& skin=little?g:f;
                        const auto& pose=little?z:p;
                        float height=little?s.k:s.h;
                        float error=bearing(pose,little).bottom+pose.lift*(1-pose.tuck)-skin.bottom;
                        groundError=std::max(groundError,std::abs(error)*height);
                        float inset=std::ceil(.81f*height)-std::max(-skin.left,skin.right)*height;
                        margin=std::min(margin,inset);
                    }
                    if(bed.kind!=Night::Stars)
                        orbDepth=std::max(orbDepth,orbRadius*(1+p.orbPulse)-std::sqrt(f.orbDistance));
                    if(bed.shared()&&!bed.out&&t>3)
                        overlap=std::max(overlap,f.overlap(g,s.apart));
                    cases++;
                }
            }
        }
    }
    std::printf("Native skins %d frames, overlap %.3f px, support error %.3f px, inset %.3f px, hand depth %.4f\n",
                cases,overlap,groundError,margin,orbDepth);
    assert(overlap<1.f&&groundError<1.f&&margin>1.f&&orbDepth<.02f);
}

void loftSupport(){
    float worst=0;
    int cases=0;
    for(int id=1;id<Count;id++)for(int side:{-1,1}){
        Loft loft;
        if(id<Fan)loft.solo[0]=Style(id);
        else if(id<Foreheads)loft.solo[1]=Style(id);
        else{
            // Begin together, then let one sleeper gradually roll back
            // to their own posture while the other is getting up.
            loft.solo[0]=Headstand;loft.solo[1]=Slump;loft.pair=Style(id);
        }
        for(int actor:{0,1}){
            if(!loft.solo[actor])continue;
            for(int frame=0;frame<96;frame++){
                Pose p;
                loft.settle(p,actor,7.f+frame*.05f,12.f,5.f,std::max(0.f,4.4f-frame*.05f),side,61.f,1.f);
                auto b=bearing(p,actor);
                const float gap=b.bottom+(1-p.tuck)*p.lift;
                assert(std::isfinite(gap));
                if(std::abs(gap)>.005f)std::fprintf(stderr,"loft %d, actor %d, frame %d gap %.5f\n",id,actor,frame,gap);
                worst=std::max(worst,std::abs(gap));
                ++cases;
            }
        }
    }
    std::printf("Loft %d samples, maximum mattress offset %.6f heights\n",cases,worst);
    assert(worst<.005f);
    // Check both faces of the transition on the closest bed berths. During
    // a roll a flank can swing well outside its final sleeping outline.
    float overlap=0;
    for(int id=Foreheads;id<Count;id++)for(int side:{-1,1}){
        Loft loft;loft.pair=Style(id);
        loft.solo[0]=Headstand;loft.solo[1]=Muffle;
        for(float t:{.84f,1.27f,1.55f,2.21f,3.18f,5.42f,5.93f,6.19f}){
            auto bed=track(Style(id),t,0,54,45,side);
            bed.stage={54,45,56,0,0,true};
            Pose p,z;
            loft.settle(p,0,5+t,12-t,t,7-t,side,56,1);
            loft.settle(z,1,t,7-t,5+t,12-t,side,56,1);
            Skin f(p,false,bed,{}),g(z,true,bed,{});
            overlap=std::max(overlap,f.overlap(g,56));
        }
    }
    std::printf("Loft native skins, maximum overlap %.3f px during a roll\n",overlap);
    assert(overlap<.75f);
}

void geometry(){
    sculpt::Mesh mesh;
    for(int i=1;i<Count;++i)for(int side:{-1,1}){
        auto style=Style(i);
        for(int ratio:{0,1,2}){
            int h=ratio==0?140:ratio==1?32:144,k=ratio==0?115:ratio==1?144:32;
            for(float t:{.5f,1.26f,2.12f,3.74f,6.32f,8.1f}){
                auto bed=track(style,t,0,h,k,side);
                const auto& stage=bed.stage;
                const float unit=bed.shared()?float(std::max(h,k)):bed.kind==Night::Stars?k:h;
                float floor=226,cx=bed.shared()?200:104;
                float px=bed.shared()?cx-side*.5f*(stage.apart+.56f*k-.455f*h)*100/unit:cx;
                float zx=bed.shared()?px+side*stage.apart*100/unit:cx;
                Night::Rest p{px,h*100/unit,stage.pRise*100/unit,{}};
                Night::Rest z{zx,k*100/unit,stage.zRise*100/unit,{}};
                OrbPoint orb;
                if(bed.kind!=Night::Stars)bed.apply(false,p.pose,orb);
                if(bed.kind!=Night::Pillow)bed.apply(true,z.pose,orb);
                mesh.clear();
                bedding(mesh,bed,cx,floor,p,z);
                assert(mesh.indices.size()>=3000);
                for(auto& v:mesh.vertices){
                    assert(std::isfinite(v.p.x+v.p.y+v.p.z+v.n.x+v.n.y+v.n.z));
                    assert(v.p.y>0&&v.p.y<230&&v.p.x>0&&v.p.x<cx*2);
                }
            }
        }
    }
    puts("PASS dynamic bedding across 40 postures, both orientations, independent sizes");
}

void continuity(){
    for(int i=1;i<Count;++i){
        Pose prev[2];
        auto style=Style(i);
        for(int f=0;f<=300;++f){
            float t=f/30.f;
            auto tr=track(style,t,std::max(0.f,t-9.05f));
            for(int j:{0,1}){
                if((!j&&tr.kind==Night::Stars)||(j&&tr.kind==Night::Pillow))continue;
                Pose p;
                OrbPoint hand=Orbit::at(t);
                tr.apply(j,p,hand);
                if(t>3.3f&&t<9)assert(p.eyeOpen<.25f);
                if(t>9.99f)assert(std::abs(p.roll)+std::abs(p.wallTurn)<.001f);
                float max=0;
                for(auto field:{&Pose::eyeOpen,&Pose::pitch,&Pose::roll,&Pose::yaw,&Pose::wallTurn,&Pose::lift,&Pose::sway,
                             &Pose::tapLeft,&Pose::tapRight,&Pose::lag,&Pose::rub,&Pose::dab,&Pose::tuck,&Pose::stretch}){
                    assert(std::isfinite(p.*field));
                    max=std::max(max,std::abs(p.*field-prev[j].*field));
                }
                if(max>.4f)printf("style %d actor %d second %.3f delta %.3f\n",i,j,t,max);
                assert(max<.4f);
                prev[j]=p;
            }
        }
    }
    puts("PASS continuous entry, closed-eye dreams and wake across 40 postures");
    float speed=0;
    for(auto id:{Stargazer,Headstand,Snuggled,Shelter})for(int side:{-1,1}){
        for(float phase:{.5f,3.14f,4.71f})for(bool rising:{false,true}){
            sculpt::V previous;
            for(int j=0;j<=96;j++){
                float t=j/60.f;
                auto bed=track(id,t+(rising?8:0),rising?t:0,144,32,side);
                Pose p;OrbPoint hand=Orbit::at(phase+t*.27f);
                bed.apply(false,p,hand);
                sculpt::V q{hand.x+.52f*p.sway+p.bend,hand.y+2*p.lift+1.25f*p.stretch,hand.z};
                if(j)speed=std::max(speed,30*sculpt::length(q-previous));
                previous=q;
            }
        }
    }
    std::printf("Maximum hand speed at approach and release %.2f heights/s\n",speed);
    assert(speed<7.f);
}

void napRhythm(){
    life::Life lives(84);
    Character p,z;
    z.little=true;z.pos.crawler(true);
    Friendship f;
    life::Context w{p,z,f,true,true,false,false,false,13};
    for(int i:{0,1}){
        auto& a=w[i];
        a.pos.screens({{0,0,1600,960,96}});
        a.pos.gravity(true);a.pos.restore(i?885:810,940,64,true);
        a.motion=Motion(527+11*i);
        auto& mind=lives.m[i];
        mind.needs[life::Quiet]=.4f;
        for(int j=0;j<=1000;++j){
            float u=j/1000.f;
            mind.needs[life::Energy]=.95f;
            float light=mind.napSeconds(13,u,false,false);
            mind.needs[life::Energy]=.1f;
            float deep=mind.napSeconds(13,u,false,false);
            assert(light>=9&&deep>light+15&&deep<70);
            assert(mind.napSeconds(1,u,false,false)>deep+8);
            assert(mind.napSeconds(13,u,true,true)>deep);
        }
        assert(mind.napSeconds(13,.95f,false,false)>mind.napSeconds(13,.05f,false,false)+15);
        mind.needs[life::Energy]=i?.95f:.1f;
        a.requestSleep();
    }
    f.scene=Friendship::Nap;
    Night night;
    night.conditions(lives,13,true);
    unsigned firstUp=0;
    float initial[2]={},wake[2]={};
    for(int tick=0;tick<72*60;++tick){
        const float dt=1.f/60;
        lives.tick(dt,w);
        f.tick(dt,p,z,true,true,false,false,false);
        for(int i:{0,1}){
            auto& m=w[i].motion;
            m.quiet(true);m.tick(dt,0,0,false,0,0);
            if(!tick){assert(!m.needsNapPlan()); initial[i]=m.napSeconds();}
            if(!w[i].asleep()&&!wake[i])wake[i]=dt*tick;
            if(!wake[i])assert(m.napSeconds()==initial[i]);
        }
        night.tick(dt,p,z,true,f);
        if(night.plum.hush)firstUp|=night.plum.firstUp;
        if(tick==120)w.hour=23; // crossing bedtime cannot extend an existing nap
    }
    for(int i:{0,1})assert(std::abs(wake[i]-initial[i])<.05f);
    assert(wake[0]>wake[1]+5);
    assert(firstUp==2);
    std::printf("PASS naps: 2002 fatigue/day/night/comfort comparisons, paired actual wake times %.2fs / %.2fs\n",wake[0],wake[1]);
    for(int i:{0,1}){
        auto loft=[&](float energy,int hour){
            world::State room;
            world::layout(room,0);
            room.open=true;room.autonomous=false;room.hour=hour;
            auto& resident=room.pet[i];
            resident.site=world::Inside;
            life::Life brain(777);
            brain.m[i].needs[life::Energy]=energy;
            world::WorldLife home;
            home.use(room,i,world::Bed);
            int slept=0;
            for(int k=0;k<90*30;k++){
                room.time+=1.f/30;
                home.tick(room,brain,1.f/30);
                if(resident.action==world::Sleep)++slept;
                else if(slept)return slept/30.f;
            }
            return -1.f;
        };
        const auto light=loft(.94f,13),deep=loft(.1f,13),night=loft(.1f,1);
        std::printf("Loft %d: rested %.2fs / tired %.2fs / tired night %.2fs\n",i,light,deep,night);
        assert(light>=8.9f&&deep>light+15&&night>deep+7&&night<=70.1f);
    }
}

void quietWake(){
    int runs=0;
    for(int side:{-1,1})for(int actor:{0,1})for(int mode:{0,1,2,3})for(int fps:{24,60,144,0}){
        Character p,z;
        z.little=true;z.pos.crawler(true);
        const bool shared=mode>=2,close=mode==3&&fps==0;
        const int h=close?176:actor?64:130,k=close?220:actor?124:62;
        const int distance=close?int(std::ceil(.90f*std::round((side>0?.4f:.414f)*h+.66f*k))):
                                 int(std::ceil(.53f*h+.76f*k));
        p.pos.restore(760,900-h/2,h,true);
        z.pos.restore(760+side*distance,900-k/2,k,true);
        Friendship f;f.scene=shared?Friendship::Nap:Friendship::Free;f.act=-1;
        Night night;
        p.requestSleep();z.requestSleep();
        night.tick(.01f,p,z,true,f);
        assert(night.plum.shared()==shared);
        night.plum.style=close?Burrow:mode==1?Headstand:mode==3?Spoons:Classic;
        night.bean.style=mode==1?OnSide:Classic;
        if(mode==2)night.plum.kind=Night::Bonnet;
        auto advance=[&](float dt){
            for(auto* guest:{&p,&z}){
                guest->motion.tick(dt,0,0,false,0,0);
                guest->beanTick(dt,false,false,false);
            }
            night.tick(dt,p,z,true,f);
        };
        for(int j=0;j<80;j++)advance(.1f);
        assert(!night.animating());
        auto& awake=actor?z:p;auto& sleeper=actor?p:z;
        awake.motion.trigger(Action::Wake);
        const int toward=actor?-side:side;
        float elapsed=0;bool seen=false;
        for(int j=0;elapsed<1.1f;j++){
            constexpr float jitter[]={.012f,.040f,.018f,.072f,.008f};
            float dt=fps?1.f/fps:jitter[j%5];
            advance(dt);elapsed+=dt;
            const auto& bed=night.forActor(actor);
            assert(sleeper.asleep()&&awake.motion.action()==Action::Wake);
            if(elapsed>.95f){assert(!bed.kind&&!bed.hush);continue;}
            if(elapsed>.93f)continue;
            assert(bed.firstUp==unsigned(actor+1)&&bed.hush==1);
            auto control=bed;control.hush=0;
            Pose caught=awake.pose(),plain=caught;
            OrbPoint hand=Orbit::at(3.7f+elapsed),ordinary=hand;
            bed.apply(actor,caught,hand);control.apply(actor,plain,ordinary);
            auto feet=[&](Pose a){return bearing(a,actor).bottom+a.lift*(1-a.tuck);};
            assert(std::abs(feet(caught)-feet(plain))<.0001f);
            if(close&&elapsed<.51f){
                Pose other=sleeper.pose();OrbPoint spare;
                bed.apply(!actor,other,spare);
                Skin fruit(actor?other:caught,false,bed,actor?spare:hand);
                Skin octo(actor?caught:other,true,bed,{});
                assert(fruit.overlap(octo,distance)<1.3f);
            }
            if(elapsed>.42f&&elapsed<.51f){
                assert(caught.gazeX*toward>.69f&&caught.gazeY<-.22f);
                if(actor){
                    assert((caught.tapLeft-caught.tapRight)*toward>.78f);
                    assert(caught.mouth>.32f);
                }else assert(hand.x*toward<-.11f&&hand.z>1);
                if(shared){
                    Pose asleep=sleeper.pose(),undisturbed=asleep;
                    OrbPoint a,b;
                    bed.apply(!actor,asleep,a);control.apply(!actor,undisturbed,b);
                    assert(asleep.eyeOpen<.25f&&asleep.eyeOpen==undisturbed.eyeOpen&&asleep.roll==undisturbed.roll&&
                           asleep.lift==undisturbed.lift&&a.x==b.x&&a.z==b.z);
                }
                seen=true;
            }
        }
        assert(seen);
        runs++;
    }
    // A tap, simultaneous wake, house transition, different height or
    // screen must never start the quiet response.
    for(int event=0;event<10;event++){
        Character p,z;Friendship f;Night night;
        p.pos.restore(800,900,100,true);z.pos.restore(916,909,82,true);
        f.scene=Friendship::Nap;f.act=-1;
        p.requestSleep();z.requestSleep();
        night.tick(.02f,p,z,true,f);
        night.plum.time=event==6?1.f:8.f;
        p.motion.trigger(event==1?Action::Click:Action::Wake);
        if(event==2)z.motion.trigger(Action::Wake);
        if(event==3)z.pos.restore(916,828,82,true);
        if(event==4)z.pos.restore(1220,909,82,true);
        if(event==5)z.pos.screens({{880,0,1720,960,96}});
        if(event==7)z.pos.grab(916,909);
        night.tick(.03f,p,z,event!=8,f,event==0?2u:0u);
        if(event!=9)assert(!night.plum.hush);
        else{
            assert(night.plum.hush==1);
            z.motion.trigger(Action::Wake);
            night.tick(.05f,p,z,true,f);
            assert(night.plum.hush>0&&night.plum.hush<1);
            night.tick(.12f,p,z,true,f);
            assert(night.plum.hush==0);
        }
    }
    printf("PASS quiet first wake in %d shared/solo naps, irregular frames and cancellation\n",runs);
}

void timing(){
    life::Life lives(84);
    Character p,z;
    z.little=true;z.pos.crawler(true);
    p.pos.restore(800,900,100,true);z.pos.restore(916,909,82,true);
    p.motion.trigger(Action::Sleep);z.motion.trigger(Action::Sleep);
    Friendship friends;
    friends.scene=Friendship::Nap;friends.act=-1;
    Night night;
    night.conditions(lives,17,true);
    night.tick(.02f,p,z,true,friends);
    assert(night.plum.shared());
    Style first=night.plum.style;
    for(int f=0;f<480;f++){
        night.conditions(lives,23,false);
        night.tick(1.f/60,p,z,true,friends);
        assert(night.forActor(true).style==first&&night.forActor(false).style==first);
    }
    assert(!night.animating());
    z.motion.trigger(Action::Wake);
    for(int f=0;f<90;f++)night.tick(1.f/60,p,z,true,friends);
    assert(p.asleep()&&!night.active());
    p.motion.trigger(Action::Wake);
    night.tick(.02f,p,z,true,friends);
    assert(!night.finishing);
    p.motion.trigger(Action::Sleep);z.motion.trigger(Action::Sleep);
    z.pos.restore(1210,909,82,true);
    night.tick(.02f,p,z,true,friends);
    assert(night.plum.kind==Night::Pillow&&night.bean.kind==Night::Stars);
    puts("PASS menu pair, late changes do not reselect, independent wake and separated sleepers");
}

struct Studio {
    Renderer plum,bean,cloth;
    sculpt::Mesh mesh;
    static constexpr int w=420,h=316;
    std::vector<uint32_t> canvas;
    Studio(){plum.init();bean.share(plum);cloth.share(plum);}
    static void checkEdges(const Frame& f,int id,float time,bool little){
        int edge=0;
        for(int i=0;i<f.width;i++)edge+=f.alpha(i,0)+f.alpha(i,f.height-1);
        for(int j=0;j<f.height;j++)edge+=f.alpha(0,j)+f.alpha(f.width-1,j);
        if(edge)std::fprintf(stderr,"edge %d style %d time %.2f actor %d\n",edge,id,time,little);
        assert(edge==0);
    }
    void over(const Frame& f,int x,int y){
        for(int j=0;j<f.height;j++)for(int i=0;i<f.width;i++){
            int xx=x+i,yy=y+j;
            if(xx<0||xx>=w||yy<0||yy>=h)continue;
            unsigned src=f.pixels[i+j*f.width],&dest=canvas[xx+w*yy];
            unsigned c=0;
            for(int shift:{0,8,16})
                c|=std::min(255u,((src>>shift)&255)+((dest>>shift)&255)*(255-(src>>24))/255)<<shift;
            dest=c;
        }
    }
    void capture(Style style,float t,float out,const std::string& file){
        canvas.assign(w*h,0xf8f4f0);
        auto bed=track(style,t,out);
        int h1=int(bed.stage.h),h2=int(bed.stage.k);
        const bool showP=bed.kind!=Night::Stars,showZ=bed.kind!=Night::Pillow;
        float k=(bed.kind==Night::Stars?h2:h1)/100.f;
        int span=bed.shared()?400:208;
        int ground=h-14;
        int gap=bed.shared()?int(bed.stage.apart):0;
        int px=(w-gap)/2,zx=px+gap;
        int py=ground-h1/2-int(bed.stage.pRise),zy=ground-h2/2-int(bed.stage.zRise);
        int width=std::lround(k*span),height=std::lround(k*230);
        int dx=(w-width)/2,dy=ground-int(std::lround(226*k));
        Pose p,z;
        OrbPoint hand=Orbit::at(t*.21f),other{};
        if(showP){
            bed.apply(false,p,hand);
            auto& f=plum.render(p,h1,true,hand);
            checkEdges(f,style,t,false);
            over(f,px-f.cx,py-f.cy);
        }
        if(showZ){
            bed.apply(true,z,other);
            auto& f=bean.octopus(z,h2,t,.025f);
            checkEdges(f,style,t,true);
            over(f,zx-f.cx,zy-f.cy);
        }
        Blocker P{&plum,&p,float(px-dx),float(py-dy),float(h1),false,true,hand};
        Blocker Z{&bean,&z,float(zx-dx),float(zy-dy),float(h2),true,false,other};
        Night::Rest a{P.cx/k,h1/k,bed.stage.pRise/k,p};
        Night::Rest b{Z.cx/k,h2/k,bed.stage.zRise/k,z};
        mesh.clear();
        bedding(mesh,bed,span*.5f,226,a,b);
        if(!mesh.indices.empty()){
            auto& f=cloth.sculpted(mesh,width,height,span,230,1,showP?&P:nullptr,showZ?&Z:nullptr,bed.cap()?-1.f:226);
            over(f,dx,dy);
        }
        if(file.empty()){
            if(std::fwrite(canvas.data(),sizeof(uint32_t),canvas.size(),stdout)!=canvas.size())std::abort();
            return;
        }
        FILE* fp=std::fopen(file.c_str(),"wb");
        assert(fp);
        std::fprintf(fp,"P6\n%d %d\n255\n",w,h);
        for(auto v:canvas)for(int shift:{16,8,0})std::fputc((v>>shift)&255,fp);
        std::fclose(fp);
    }
};
}
int main(int argc,char** argv){
    if(argc==2&&std::string(argv[1])=="--film"){
        _setmode(_fileno(stdout),_O_BINARY);
        Studio studio;
        for(int page=0;page<4;page++)for(int f=0;f<24*8;f++){
            float t=f/24.f;
            for(int i=1;i<=10;i++)studio.capture(Style(10*page+i),t,std::max(0.f,t-7),"");
        }
        return 0;
    }
    if(argc==2){
        Studio studio;
        for(int i=1;i<Count;i++)
            studio.capture(Style(i),5.9f,0,std::string(argv[1])+"/"+std::to_string(i)+".ppm");
        for(int i:{SidePocket,TentUp,Foreheads,Cradle,Pinky,Somersault}){
            int j=0;
            for(float t:{.23f,1.02f,1.67f,2.45f,4.9f,6.18f,7.44f,7.81f}){
                auto file=std::string(argv[1])+"/t"+std::to_string(i)+"-"+std::to_string(j++)+".ppm";
                studio.capture(Style(i),t,std::max(0.f,t-7),file);
            }
        }
        puts("PASS Direct3D frames, no actor clipping at the sampled sizes");
        return 0;
    }
    napRhythm();quietWake();supports();contact();loftSupport();habits();timing();geometry();continuity();
}
