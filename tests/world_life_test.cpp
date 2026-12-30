#include "nest_reach.h"
#include "world_life.h"
#include "world_clock.h"
#include "life.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <numeric>

using namespace prune;
using namespace prune::world;
struct Trial {
    WorldLife logic;
    State s;
    life::Life life{19881};
    Character p,z;
    Friendship friendship;
    std::array<unsigned,HomeMoveCount> moves{};
    std::array<unsigned,9> weather{};
    std::array<unsigned,3> floorTicks{};
    int events=0;
    unsigned seen[3]{};
    unsigned played[playCount]{};
    int prior[3]{-1,-1,-1};
    unsigned starts[3]{};
    void play(int id){
        int group=playGroup(id);
        unsigned bit=1u<<(id<60?id%20:20+(id-60)%10);
        assert(prior[group]!=id);
        if(seen[group]==(1u<<playsPerGroup)-1)seen[group]=0;
        assert(!(seen[group]&bit));
        seen[group]|=bit;
        prior[group]=id;
        ++starts[group];++played[id];
    }
    explicit Trial(int index=0){
        layout(s,index);
        z.little=true;z.pos.crawler(true);
        for(auto* a:{&p,&z}){
            a->pos.screens({{0,0,1600,960,96}});
            a->pos.gravity(true);a->pos.restore(a==&p?480:820,940,64,true);
        }
        s.open=true;
    }
    void tick(float dt){
        s.time+=dt;
        life::Context w{p,z,friendship,true,true,false,s.focus,s.busy,s.hour};
        life.tick(dt,w);
        auto before=s.pet[0];
        auto other=s.pet[1];
        logic.tick(s,life,dt);
        assert(s.weatherPower>=0&&s.weatherPower<=1);
        ++weather[s.weather];
        for(int i:{0,1}){
            auto& a=s.pet[i];
            auto& prev=i?other:before;
            if(a.site!=Inside)continue;
            assert(a.action>=0&&a.action<HomeMoveCount);
            ++moves[a.action];
            if(a.play>=0){
                assert(a.play<playCount&&a.toy<0&&a.furniture==Rug);
                if(playGroup(a.play)!=2)assert(a.action==CozySolo&&i==playGroup(a.play));
                else{
                    auto& partner=s.pet[1-i];
                    assert(a.action==CozyPair&&a.play==partner.play);
                    assert(a.phase==partner.phase&&a.weight==partner.weight);
                    assert(std::abs(std::abs(a.x-partner.x)-72)<.1f);
                }
                if(s.autonomous&&prev.play!=a.play&&(i==0||playGroup(a.play)!=2))play(a.play);
            }else assert(a.action!=CozyPair&&a.action!=CozySolo);
            ++floorTicks[tierAt(a.y)];
            assert(std::isfinite(a.pose.roll)&&std::isfinite(a.pose.stretch));
            assert(a.y>=floorY(0)-32&&a.y<=floorY(2)+.25&&a.x>=0&&a.x<=W);
            if(a.action==Travel)assert(std::abs(a.y-floorY(0))<.5f||
                (a.y>=floorY(1)-.01f&&a.y<=floorY(2)+.01f));
            if(a.action==Stride){
                assert(std::abs(a.x-60)<8);
                assert(s.pet[1-i].action!=Stride);
            }
            if(a.intent<0)assert(a.x==doorFor(s).x&&a.y==door.y);
            if(i==0){
                auto orb=Orbit::at(float(s.time));
                logic.hand(s,orb);
                assert(std::isfinite(orb.x+orb.y+orb.z));
                if(a.toy<0)assert(std::abs(orb.x)<4.5f);
                if(a.toy>=0&&reach::reaching(a)&&reach::progress(a)>.32f){
                    float dx=a.x+27*(orb.x+.52f*a.pose.sway+a.pose.bend)-a.toyX;
                    float dy=a.worldY-27*(1+orb.y+2*a.pose.lift+1.25f*a.pose.stretch)-a.propY;
                    float dz=a.depth+27*orb.z-a.propZ;
                    float grip=std::hypot(dx,dy,dz);
                    assert(grip>=8&&grip<15);
                }
                if(a.action==Draw&&a.phase>.30f&&a.phase<.70f){
                    float x=a.x+27*(orb.x+.52f*a.pose.sway+a.pose.bend);
                    float y=a.worldY-27*(1+orb.y+2*a.pose.lift+1.25f*a.pose.stretch);
                    assert(std::abs(x-s.furniture[Desk].gx())<.2f);
                    assert(std::abs(y-380)<.2f);
                }
            }
            assert(std::hypot(a.x-prev.x,a.y-prev.y)<dt*305+.1);
            assert(a.phase>=0&&a.phase<=1);
            assert(a.weight>=0&&a.weight<=1);
            if(a.toy>=0){
                assert(a.toy<ToyCount&&a.toy!=s.pet[1-i].toy);
                assert(a.toyX>=0&&a.toyX<=W&&a.toyY>0&&a.toyY<=H&&a.toyScale>=0);
            }
            for(float v:a.likes)assert(v>=0&&v<=1);
            for(float v:a.favorites)assert(v>=0&&v<=1);
            for(float v:a.habits)assert(v>=0&&v<=1);
            for(float v:life.m[i].needs)assert(v>=0&&v<=1);
            assert(life.m[i].memory.size()<=16);
        }
        assert(!s.invitation||(s.invitation==1&&s.inviter>=1&&s.inviter<=3));
        if(s.focus||s.busy||s.fullscreen||s.open||!s.prefs.autoDoor)assert(!s.invitation);
        events+=int(s.events.size());
        for(auto& e:s.events)assert(!e.title.empty()&&!e.detail.empty()&&e.actors!=0);
        s.events.clear();
    }
};

static void contacts(){
    for(int layout=0;layout<3;++layout)for(int i:{0,1}){
        Trial t(layout);auto& a=t.s.pet[i];
        a.site=Inside;t.s.autonomous=false;
        for(int k=0;k<FurnCount;++k){
            t.logic.use(t.s,i,k);
            for(int f=0;f<60*52&&a.likes[k]==0;++f)t.tick(1.f/60);
            if(a.likes[k]<=0)std::cerr<<"station "<<i<<"/"<<k<<" xyz "<<a.x<<","<<a.worldY<<","<<a.depth<<" step "<<a.action<<" y "<<a.y<<std::endl;
            assert(a.likes[k]>0);
            assert(a.furniture==k);
            assert(std::abs(a.x-t.s.furniture[k].gx())<=72);
            assert(tierAt(a.y)==t.s.furniture[k].tier);
            constexpr float rise[]={25,10,0,15,1,0,0,0,0,12};
            assert(std::abs(a.y-(t.s.furniture[k].y()-rise[k]))<.01f);
        }
        for(int k=0;k<ToyCount;++k){
            t.logic.use(t.s,i,-1,k);
            bool carry=false,play=false,put=false,high=false,returned=false;
            for(int f=0;f<60*58;++f){
                t.tick(1.f/60);
                carry|=a.toy==k;
                if(toyStorage(k)==Shelf&&a.toy==k&&(a.action==PickUp||a.action==PutAway)){
                    const auto target=toyHome(t.s,k);
                    if(a.phase>.46f&&a.phase<.54f){
                        assert(a.y==door.y);
                        if(!i)assert(std::abs(a.worldY-412)<.1f);
                        else {
                            assert(std::abs(a.worldY-(412+target.y-door.y+4))<.1f);
                            assert(std::abs(std::abs(a.pose.wallTurn)-1.5707963f)<.01f);
                        }
                        high|=a.action==PickUp;returned|=a.action==PutAway;
                    }
                    if((a.action==PickUp&&a.phase<.31f)||(a.action==PutAway&&a.phase>.69f)){
                        assert(a.toyX==target.x&&a.propY==target.y+412-door.y&&a.propZ==space::rackDepth(k));
                    }
                }
                play|=a.action==SpinTop+k&&a.weight>.5f;
                if(a.action==SpinTop&&a.phase>.2f&&a.phase<.8f){
                    const float tip=12*std::cos(a.toyAngle*3.14159265f/180);
                    assert(std::abs(a.toyY+tip-a.y)<.01f);
                }
                put|=carry&&a.action==PutAway;
                if(put&&a.toy==-1)break;
            }
            if(!play||!put||!carry||a.toy!=-1)std::cerr<<"item "<<i<<"/"<<k<<" xyz "<<a.x<<","<<a.worldY<<","<<a.depth<<" step "<<a.action<<" y "<<a.y<<std::endl;
            assert(carry&&play&&put&&a.toy==-1&&a.favorites[k]>.08f);
            if(toyStorage(k)==Shelf)assert(high&&returned);
        }
        assert(t.moves[Stride]>0&&t.moves[Travel]>0);
        // A direct request interrupts a nap at a contact boundary.
        t.logic.use(t.s,i,Bed);
        for(int f=0;f<60*20&&a.action!=world::Sleep;++f)t.tick(1.f/60);
        assert(a.action==world::Sleep);
        for(int f=0;f<80;++f)t.tick(1.f/60);
        t.logic.use(t.s,i,-1,Bell);
        for(int f=0;f<60*20&&a.action!=Chime;++f)t.tick(1.f/60);
        assert(a.action==Chime);
        t.s.editing=true;
        auto pos=a;
        for(int f=0;f<120;++f)t.tick(1.f/30);
        assert(a.x==pos.x&&a.y==pos.y&&a.phase==pos.phase);
    }
    std::cout<<"PASS both pets x 3 layouts x 10 contacts and 12 fetch/use/put-back cycles, direct interrupt, editing pause\n";
}
static void interruption(){
    Trial t;t.s.autonomous=false;
    auto& a=t.s.pet[0];a.site=Inside;
    t.logic.use(t.s,0,Shelf);
    for(int n=0;n<85;++n)t.tick(1.f/60);
    assert(a.action==Travel);
    a.site=Desktop;t.tick(1.f/60);
    a.x=321;a.y=door.y;a.action=Idle;
    a.site=Inside;
    t.tick(1.f/60);
    assert(a.x==321&&a.y==door.y&&a.action==Idle);
    t.logic.use(t.s,0,Sofa);
    for(int n=0;n<600&&a.action!=Lounge;++n)t.tick(1.f/60);
    assert(a.action==Lounge);
    t.s.editing=true;const float x=a.x;
    t.s.furniture[Sofa].x+=3;t.tick(1.f/60);
    assert(a.x==x+3);
    layout(t.s,2);t.tick(1.f/60);
    assert(a.x==x+3&&a.furniture<0);
    t.s.editing=false;
    for(int n=0;n<600&&a.action!=Lounge;++n)t.tick(1.f/60);
    assert(a.action==Lounge&&a.x==t.s.furniture[Sofa].gx()-29);
    Trial moving;moving.s.autonomous=false;
    auto& z0=moving.s.pet[1];z0.site=Inside;
    moving.logic.use(moving.s,1,Bed);
    for(int k=0;k<60*7&&z0.action!=Stride;++k)moving.tick(1.f/60);
    assert(z0.action==Stride);
    moving.s.editing=true;moving.s.furniture[Bed].x+=18;
    moving.tick(1.f/60);moving.s.editing=false;
    for(int k=0;k<60*10&&z0.action!=world::Sleep;++k)moving.tick(1.f/60);
    assert(z0.action==world::Sleep&&z0.x==moving.s.furniture[Bed].gx()+32);
    for(int layout=0;layout<3;++layout)for(int place:{Sofa,Bed}){
        Trial pair(layout);pair.s.autonomous=false;
        for(int k:{0,1}){
            pair.s.pet[k].site=Inside;
            pair.logic.use(pair.s,k,place);
        }
        for(int n=0;n<60*23;++n)pair.tick(1.f/60);
        const auto& p=pair.s.pet[0];const auto& z=pair.s.pet[1];
        assert(p.furniture==place&&z.furniture==place);
        assert(std::abs(p.x-z.x)>=54);
        const auto center=pair.s.furniture[place].gx();
        assert(std::abs((p.x+z.x)/2-center)<1);
        assert(std::abs(z.x-center)<=32&&std::abs(p.x-center)<=32);
    }
    std::cout<<"PASS desktop transfer, moving seat, destination edited mid-climb, layout replacement and simultaneous sofa/bed arrivals\n";
}
static float orientationChange(const Pose& a,const Pose& b){
    // Native rotations are Rz(roll) Rx(-pitch) Ry(yaw). Compare the actual
    // turn, as the Euler components can wrap near vertical rolling paths.
    auto rotation=[](const Pose& p){
        const float s=std::sin(p.yaw/2),c=std::cos(p.yaw/2);
        const float t=std::sin(-p.pitch/2),d=std::cos(p.pitch/2);
        const float h=std::sin(p.roll/2),e=std::cos(p.roll/2);
        return std::array<float,4>{e*d*c-h*t*s,e*t*c-h*d*s,e*d*s+h*t*c,e*t*s+h*d*c};
    };
    auto x=rotation(a),y=rotation(b);
    float dot=std::inner_product(x.begin(),x.end(),y.begin(),0.f);
    return 2*std::acos(std::min(1.f,std::abs(dot)));
}
static void performance(){
    // Full-width approaches at multiple refresh rates must agree on arrival
    // and keep angles continuous across whole turns.
    for(int side:{1,-1,0})for(int hz:{30,60,144}){
        Trial t;t.s.autonomous=false;t.s.prefs.docking=side;t.s.prefs.lastDock=-1;
        float maxTurn=0,maxStretch=0,maxBend=0,maxGait=0;
        int waving[2]{};bool walked[2]{};
        for(int k:{0,1}){
            auto& p=t.s.pet[k];p.site=Inside;p.x=139+93*k;p.y=floorY(k*2);
            t.logic.peek(t.s,k);
        }
        for(int f=0;f<hz*21;++f){
            auto before0=t.s.pet[0],before1=t.s.pet[1];
            float oldGait=t.logic.gait(1);
            t.tick(1.f/hz);
            maxGait=std::max(maxGait,std::abs(oldGait-t.logic.gait(1)));
            assert(std::abs(t.logic.gait(1))<1&&std::isfinite(t.logic.stride(1)));
            for(int k=0;k!=2;++k){
                auto& p=t.s.pet[k];auto& b=(k?before1:before0).pose;
                if(orientationChange(p.pose,b)>=10.f/hz)std::cerr<<"turn "<<k<<" "<<p.action<<" f "<<f<<" u "<<p.phase<<" yaw "<<b.yaw<<"/"<<p.pose.yaw<<" pitch "<<b.pitch<<"/"<<p.pose.pitch<<" roll "<<b.roll<<"/"<<p.pose.roll<<std::endl;
                maxTurn=std::max(maxTurn,orientationChange(p.pose,b));
                maxStretch=std::max(maxStretch,std::abs(p.pose.stretch-b.stretch));
                maxBend=std::max(maxBend,std::abs(p.pose.bend-b.bend));
                if(k==0&&p.action==Stride)walked[k]=true;
                if(k==1&&p.action==Travel&&p.y>door.y&&p.y<floorY(2))walked[k]=true;
                if(p.action==Beckon){
                    const float dock=k?116.f:56.f;
                    assert(p.x==(side==1?dock:W-dock)&&p.y==door.y&&p.furniture==-1);
                    if(p.phase>.38f&&p.phase<.52f)assert(p.pose.gazeX*(side==1?-1:1)>.45f);
                    ++waving[k];
                }
            }
        }
        for(int k:{0,1})assert(walked[k]&&waving[k]>=4*hz&&waving[k]<=5*hz);
        std::cout<<"PASS docking "<<side<<", crossing + greeting "<<hz<<" Hz. Peak changes in orientation, stretch, bend, gait: "
            <<maxTurn<<" "<<maxStretch<<" "<<maxBend<<" "<<maxGait<<std::endl;
        assert(maxTurn<10.f/hz&&maxStretch<2.4f/hz&&maxBend<1.6f/hz&&maxGait<8.5f/hz);
    }
    Trial t;t.s.autonomous=false;
    auto& p=t.s.pet[0];auto& z=t.s.pet[1];
    p.site=z.site=Inside;p.x=188;z.x=362;
    t.logic.peek(t.s,1);
    float low=1,high=-1;
    for(int frame=0;frame<6*60;++frame){
        t.tick(1.f/60);
        if(std::abs(p.x-z.x)<134){
            high=std::max(high,p.pose.yaw);low=std::min(low,p.pose.yaw);
        }
    }
    assert(low<-.13f&&high>.13f);
    t.logic.use(t.s,1,Bed);
    for(int n=0;n<960&&z.action!=world::Sleep;++n)t.tick(1.f/60);
    assert(z.action==world::Sleep);t.logic.peek(t.s,1);
    for(int n=0;n<90;++n)t.tick(1.f/60);
    assert(z.action==world::Sleep);
    std::cout<<"PASS crossing gaze follows both sides, and a sleeping resident ignores a greeting request\n";
}
static void shelfRedirect(){
    for(int i:{0,1}){
        Trial t;t.s.autonomous=false;
        auto& a=t.s.pet[i];a.site=Inside;
        t.logic.use(t.s,i,-1,Book);
        for(int n=0;n<60*18&&(a.action!=PickUp||a.phase<.50f);++n)t.tick(1.f/60);
        if(a.action!=PickUp)std::cerr<<"redirect "<<i<<" u "<<a.phase<<" step "<<a.action<<" y "<<a.y<<" Y "<<a.worldY<<std::endl;
        assert(a.action==PickUp&&a.y==door.y&&(!i?a.worldY==412:a.worldY<290));
        // A hand at the high shelf is level with the loft, but the resident's
        // support remains the living-room floor. Changing the layout must
        // bring it back down before accepting a new destination.
        t.s.editing=true;layout(t.s,1);t.s.furniture[Shelf].x-=9;t.tick(1.f/60);t.s.editing=false;
        assert(a.action==Dismount);
        for(int n=0;n<60*4&&a.action==Dismount;++n)t.tick(1.f/60);
        assert(a.action==Idle&&a.y==door.y);
        t.logic.use(t.s,i,Desk);
        for(int n=0;n<60*18&&a.action!=Draw;++n)t.tick(1.f/60);
        assert(a.action==Draw&&a.toy<0);
    }
    std::cout<<"PASS cancel and release the upper shelf on layout replacement, return book, then accept a new target\n";
}
static void reconciliation(){
    for(int side:{1,-1,0}){
        Trial t;auto& s=t.s;
        s.prefs.docking=side;s.prefs.lastDock=-1;
        s.time=25;
        for(auto& p:s.pet){p.site=Inside;p.x=doorFor(s).x;}
        t.life.alter(life::Friction,.40f);
        const float friction=t.life.bond[life::Friction];
        for(int n=0;n<8*22&&!s.stories[Peace];++n)t.tick(.125f);
        assert(s.stories[Peace]==1&&t.life.bond[life::Friction]<friction);
        assert(t.moves[Comfort]&&t.moves[CurlUp]);
        int exited=0;
        for(int n=0;n<8*280&&exited<2;++n){
            t.tick(.125f);
            for(auto& p:s.pet)if(p.intent<0){
                assert(p.x==doorFor(s).x&&p.y==door.y);
                p.site=Leaving;p.intent=0;++exited;
            }
        }
        assert(exited==2);
    }
    std::cout<<"PASS cooperative repair reduces friction, followed by both residents leaving through the correct doorway\n";
}
static void physicalRoom(){
    float largestY=0,largestZ=0;
    for(int hz:{30,60,144})for(int l:{0,1,2})for(int actor:{0,1}){
        Trial t(l);auto& s=t.s;auto& p=s.pet[actor];p.site=Inside;s.autonomous=false;
        p.depth=36;p.worldY=412;
        auto step=[&]{
            auto previous=p;
            t.tick(1.f/hz);
            assert(std::isfinite(p.worldY)&&std::isfinite(p.depth));
            assert(p.worldY>=152.9f&&p.worldY<=412.1f&&p.depth>=-116.1f&&p.depth<=177.1f);
            largestY=std::max(largestY,std::abs(previous.worldY-p.worldY)*hz);
            largestZ=std::max(largestZ,std::abs(previous.depth-p.depth)*hz);
            if(p.toy>=0)assert(std::isfinite(p.propY)&&std::isfinite(p.propZ));
            if(p.action==Travel&&p.y>=327)assert(p.worldY>=408.95f-space::onPad(s,p.x,p.depth));
            if(p.action==Stride&&p.worldY>188&&p.worldY<400){
                if(std::abs(p.depth-space::ladder)>=5)std::cerr<<"ladder "<<p.phase<<" y "<<p.y<<" z "<<p.depth<<" y3 "<<p.worldY<<std::endl;
                assert(std::abs(p.depth-space::ladder)<5);
                if(!actor&&p.toy<0&&p.weight>.9999f){
                    OrbPoint hand;
                    t.logic.hand(s,hand);
                    float level=(412-p.worldY)/58.5f;
                    if(level-std::floor(level)<.58f){
                        float rung=std::min(4.f,std::floor(level)+1);
                        assert(std::abs(p.depth+27*hand.z+38)<.1f);
                        float handY=p.worldY-27*(1+hand.y+1.25f*p.pose.stretch);
                        assert(std::abs(handY-(412-58.5f*rung))<.2f);
                    }
                }
            }
            if(p.action==Draw&&!actor&&p.phase>.31f&&p.phase<.69f){
                OrbPoint hand;
                t.logic.hand(s,hand);
                assert(std::abs(p.depth+27*hand.z-anchorDepth(Desk))<.1f);
            }
        };
        for(int n=0;n<60;++n){step();assert(p.depth==36&&p.worldY==412);}
        for(int k:{Shelf,Chest,Desk,Lamp,Plant,Desk,Sofa,Bed,Rug,Cushion,Pouf}){
            float prev=p.likes[k];t.logic.use(s,actor,k);
            for(int n=0;n<hz*48&&p.likes[k]==prev;n++)step();
            constexpr float y[]={153,402,412,397,409,412,412,412,412,400};
            constexpr float d[]={-97,12,106,12,63,-71,-97,113,118,12};
            assert(std::abs(p.worldY-y[k])<.01f&&std::abs(p.depth-d[k])<.05f);
        }
        for(int k=0;k<ToyCount;++k){
            bool taking=false,putting=false;
            t.logic.use(s,actor,-1,k);
            for(int n=0;n<hz*72;++n){
                step();
                if(p.toy<0&&putting)break;
                if(p.toy!=k)continue;
                if((p.action==PickUp&&p.phase<.14f)||(p.action==PutAway&&p.phase>.88f)){
                    if(p.action==PickUp)taking=true;
                    else putting=true;
                    int place=toyStorage(k);
                    float y=toyHome(s,k).y+412-s.furniture[place].y();
                    float z=space::rackDepth(k);
                    assert(std::abs(p.propY-y)<.5f&&std::abs(p.propZ-z)<.05f);
                }
            }
            assert(taking&&putting);
        }
        t.logic.peek(s,actor);
        for(int n=0;n<hz*19&&p.action!=Beckon;++n)step();
        assert(p.action==Beckon&&std::abs(p.depth-(actor?63.f:36.f))<.2f&&p.worldY==412);
    }
    assert(largestY<395&&largestZ<426);
    std::cout<<"PASS 30,60,144 Hz x both pets x 3 layouts: idle door, floor, ladder, seats, 12 toys, return. Peak Y/Z speed "<<largestY<<" "<<largestZ<<std::endl;
}
static void closedRoom(){
    Trial t;
    auto& s=t.s;
    s.open=false;s.prefs.autoDoor=false;
    for(int i:{0,1}){
        auto& p=s.pet[i];p.site=Inside;p.x=83+196*i;p.y=floorY(2*i);
    }
    for(int f=0;f<8*3600;++f){
        t.tick(.125f);
        for(auto& p:s.pet)assert(p.intent==0&&!s.invitation);
    }
    std::cout<<"Closed interior ticks, loft ladder "<<t.moves[Stride]<<", walking "<<t.moves[Travel]
        <<", hand "<<t.moves[HandWave]<<std::endl;
    assert(t.moves[Stride]>0&&t.moves[Travel]>400&&t.moves[HandWave]>60);
    std::cout<<"PASS closed room, one hour without automatic door, still moving and using the green hand\n";
}
static void staged(){
    for(int id=0;id<playCount;++id){
        Trial t(id%3);t.s.autonomous=false;
        auto& s=t.s;
        for(int i:{0,1}){
            auto& a=s.pet[i];
            a.site=Inside;a.x=i?363:65;a.depth=36;a.worldY=412;
        }
        assert(!t.logic.perform(s,-1)&&!t.logic.perform(s,playCount));
        assert(t.logic.perform(s,id));
        assert(!t.logic.perform(s,id));
        int performer=playGroup(id)!=2?playGroup(id):0;
        int visible=0;
        bool high=false;
        for(int n=0;n<60*24;++n){
            t.tick(1.f/60);
            auto& a=s.pet[performer];
            if(a.play<0){
                if(visible)break;
                continue;
            }
            assert(a.play==id&&a.worldY==409&&a.depth==63);
            if(playGroup(id)!=2)assert(s.pet[1-performer].play==-1);
            if(visible==0)assert(a.phase<.004f);
            high|=a.weight>.999f;
            ++visible;
        }
        assert(high&&visible>=358&&visible<=361&&s.pet[0].play==-1&&s.pet[1].play==-1);
    }
    Trial t;t.s.autonomous=false;
    for(auto& p:t.s.pet)p.site=Inside;
    assert(t.logic.perform(t.s,47));
    for(int i=0;i<60*16&&t.s.pet[0].play<0;++i)t.tick(1.f/60);
    assert(t.s.pet[1].play==47);
    t.s.pet[1].site=Desktop;t.tick(1.f/60);
    assert(t.s.pet[0].play==-1&&t.s.pet[1].play==-1);
    assert(!t.logic.perform(t.s,43));
    t.logic.use(t.s,0,Bed);
    for(int i=0;i<60*24&&t.s.pet[0].action!=world::Sleep;++i)t.tick(1.f/60);
    assert(t.s.pet[0].action==world::Sleep);
    t.s.pet[1].site=Inside;
    assert(!t.logic.perform(t.s,51));
    std::cout<<"PASS 90 six-second performances, synchronized pairs, no forced waking and interruption on departure\n";
}
static void forward(){
    // Every direction on the floor, including motion directly toward the back wall.
    int samples=0;
    for(int hz:{30,60,144})for(int dir=0;dir<16;++dir){
        Trial t;t.s.autonomous=false;auto& p=t.s.pet[1];p.site=Inside;
        float phi=dir*3.14159265f/8;
        p.x=t.s.furniture[Rug].gx()-93*std::sin(phi);
        p.depth=63-93*std::cos(phi);
        assert(t.logic.perform(t.s,25));
        for(int f=0;f<hz*6&&p.play<0;++f){
            float x=p.x,z=p.depth;
            t.tick(1.f/hz);
            float dx=p.x-x,dz=p.depth-z;
            float dist=std::hypot(dx,dz);
            if(p.action==Travel&&dist*hz>12){
                float alignment=(std::sin(p.pose.yaw)*dx+std::cos(p.pose.yaw)*dz)/dist;
                assert(alignment>.75f);
                ++samples;
            }
        }
        assert(p.play==25);
    }
    assert(samples>1500);
    std::cout<<"PASS zy faced travel across 16 bearings, "<<samples<<" moving samples at 30/60/144 Hz\n";
}
static void longRun(){
    Trial t;
    auto& s=t.s;
    s.prefs.frequency=2;
    constexpr int hz=8;
    int invitations=0,accepted=0,exits[2]{},tenure[2]{},maxTenure[2]{},toggles=0;
    for(int n=0;n<72*3600*hz;++n){
        const int sec=n/hz;
        s.open=sec%460<87;
        s.hour=(sec/3600+6)%24;s.phase=world::Clock::phase(s.hour);
        s.focus=sec%4200<540;
        s.busy=sec%270<21;
        s.fullscreen=sec%2100<40;
        if(n%997==0)t.life.pulse();
        if(n%(2000*hz)==0){layout(s,toggles++%3);s.editing=true;}else s.editing=false;
        t.tick(1.f/hz);
        if(s.invitation&&s.inviteTime<9){
            bool accept=(++invitations%3)!=0;
            accepted+=accept;
            t.logic.respond(s,accept);
            assert(!s.invitation&&s.responses>=-5&&s.responses<=5);
        }
        // Supply portal arrivals. Window routes are checked by world_transit_test.
        for(int i:{0,1}){
            auto& a=s.pet[i];
            if(a.intent<0)assert(a.y==door.y&&a.x==doorFor(s).x);
            if(a.site==Desktop&&a.intent==1){
                a.site=Inside;a.intent=0;a.x=doorFor(s).x;a.y=door.y;a.action=Idle;
                ++a.visits;
            }else if(a.site==Inside&&a.intent<0){
                a.site=Desktop;a.intent=0;tenure[i]=0;++exits[i];
            }
            if(tenure[i]==850*hz||(tenure[i]>950*hz&&!(tenure[i]%(900*hz)))){
                std::cerr<<"tenure "<<n/hz<<" ";
                for(auto& b:s.pet)std::cerr<<b.action<<"("<<b.x<<","<<b.worldY<<","<<b.depth<<") toy "<<b.toy<<" furniture "<<b.furniture<<" ; ";
                std::cerr<<std::endl;
            }
            if(a.site==Inside)maxTenure[i]=std::max(maxTenure[i],++tenure[i]);
        }
    }
    std::cout<<"72h / "<<hz<<" Hz: "<<72*3600*hz<<" ticks; events "<<t.events
        <<", invitations "<<invitations<<", accepted "<<accepted<<", exits "<<exits[0]<<" / "<<exits[1]
        <<", max stay "<<maxTenure[0]/hz<<" / "<<maxTenure[1]/hz<<"s\n";
    std::cout<< "Floor ticks loft/lounge/foreground: "<<t.floorTicks[0]<<" "<<t.floorTicks[1]<<" "<<t.floorTicks[2]
        <<"; ladder "<<t.moves[Stride]<<", hand motion "<<t.moves[HandWave]<<", zy follow "<<t.moves[FollowHand]<<"\n";
    assert(t.floorTicks[1]>t.floorTicks[0]&&t.floorTicks[1]>t.floorTicks[2]);
    std::cout<<"Tale counts:";
    for(int k=0;k<TaleCount;++k)std::cout<<" "<<s.stories[k];
    std::cout<<"\nAbsent poses:";
    for(int k=0;k<HomeMoveCount;++k)if(!t.moves[k])std::cout<<" "<<k;
    std::cout<<"\nAutonomous vignette starts "<<t.starts[0]<<" / "<<t.starts[1]<<" / "<<t.starts[2]<<"  Missing:";
    for(int k=0;k<playCount;++k)if(!t.played[k])std::cout<<" "<<k;
    std::cout<<"\nWeather ticks:";
    for(auto n:t.weather){std::cout<<" "<<n;assert(n>0);}
    std::cout<<std::endl;
    assert(exits[0]>80&&exits[1]>80&&invitations>20&&t.events<320);
    for(int k=0;k<TaleCount;++k)assert(s.stories[k]>0);
    for(auto frequency:t.moves)assert(frequency>0);
    for(auto frequency:t.played)assert(frequency>0);
    for(int i:{0,1})assert(maxTenure[i]<hz*950);
}
int main(){
    contacts();interruption();performance();shelfRedirect();reconciliation();physicalRoom();staged();forward();closedRoom();
    longRun();
}
