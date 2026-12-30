#include "nest_reach.h"
#include "life.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
using namespace prune::world;

static int sweeps=0,routes=0,visits=0;
void pathCheck(){
    State s;
    for(int style:{0,1,2})for(int i:{0,1}){
        layout(s,style);
        space::Floor floor(s,i);
        // Sweep every leg against the padded furniture. Random drop samples
        // include the backs of the shelf, the lamp and the upper deck.
        for(int x=0;x<432;x+=21)for(int z=-200;z<=200;z+=19){
            Point a=space::landing(s,i,{float(x),float(z)});
            assert(floor.free(a));
            for(Point b: {Point{52,36},Point{380,36},Point{60,space::ladder},Point{368,-97},Point{216,63}}){
                Point u=a;
                int n=0;
                while(space::distance(u,b)>.1f&&n++<18){
                    auto q=floor.next(u,b);
                    if(space::distance(q,u)<.1f)break;
                    assert(floor.free(q)&&floor.clear(u,q));
                    ++sweeps;u=q;
                }
                if(space::distance(u,b)>.1f){
                    printf("Unreachable from %.2f %.2f to %.2f %.2f, style %d actor %d\n",a.x,a.y,b.x,b.y,style,i);
                    fflush(stdout);assert(false);
                }
                ++routes;
            }
        }
    }
    printf("PASS %d navigation requests, %d collision-free swept segments\n",routes,sweeps);
    fflush(stdout);
}
static void sharedDoor(){
    // The pet nearest the exit can arrive first and block the other berth.
    for(int side:{-1,1})for(int style:{0,1,2}){
        State s;layout(s,style);s.prefs.docking=side;s.autonomous=false;
        WorldLife logic;prune::life::Life life{18394};
        for(int i:{0,1}){
            auto& p=s.pet[i];p.site=Inside;p.x=side==1?(i?162:232):(i?270:200);
            p.y=327;p.depth=space::aisle;
            logic.peek(s,i);
        }
        int active=0;
        for(int n=0;n<60*16;++n){
            constexpr float dt=1.f/60;
            s.time+=dt;logic.tick(s,life,dt);
            for(int i:{0,1})if(s.pet[i].action==Beckon){active|=1<<i;logic.holdDoor(i);}
            if(active==3)break;
        }
        assert(active==3);
    }
    printf("PASS both door berths available on either side, 3 layouts\n");
}

int main(){
    sharedDoor();
    pathCheck();
    int overlaps=0,bad=0,samples=0;
    float minD=99;
    std::map<int,int> hits;
    for(int style:{0,1,2}){
        State s;layout(s,style);s.open=true;s.autonomous=false;
        WorldLife logic;prune::life::Life life{18394};
        for(int i:{0,1}){
            auto& p=s.pet[i];p.site=Inside;p.x=i?380:52;p.y=327;p.depth=36;
        }
        for(int k=0;k<12;++k){
            for(int i:{0,1})logic.use(s,i,-1,(k+5*i)%12);
            bool done[2]{},seen[2]{};
            for(int n=0;n<60*58&&!(done[0]&&done[1]);n++){
                constexpr float dt=1.f/60;
                s.time+=dt;logic.tick(s,life,dt);
                for(int i:{0,1}){
                    auto& p=s.pet[i];
                    if(p.action==PickUp)seen[i]=true;
                    if(seen[i]&&p.toy<0&&!done[i]){done[i]=true;++visits;}
                    if(p.action==Travel&&p.worldY>370){
                        space::Floor floor(s,i);
                        floor.count=floor.hard;
                        assert(p.worldY<=412-space::onPad(s,p.x,p.depth)+.01f);
                        if(!floor.free({p.x,p.depth})){
                            if(bad++<3)printf("Blocked %d: %.2f %.2f %.2f\n",i,p.x,p.worldY,p.depth);
                        }
                    }
                }
                auto& p=s.pet[0];auto& q=s.pet[1];
                float dist=std::hypot(p.x-q.x,p.depth-q.depth,(p.worldY-27)-(q.worldY-22.5f));
                if(dist<49&&hits[100*p.action+q.action]==0)printf("first %d/%d cycle %d u %.2f %.2f at %.1f %.1f / %.1f %.1f\n",p.action,q.action,k,p.phase,q.phase,p.x,p.depth,q.x,q.depth);
                minD=std::min(minD,dist);
                if(dist<49){
                    if(overlaps++<2)printf("Overlap during %d / %d: %.2f,%.2f,%.2f / %.2f,%.2f,%.2f\n",p.action,q.action,p.x,p.worldY,p.depth,q.x,q.worldY,q.depth);
                    hits[100*p.action+q.action]++;
                }
                ++samples;
            }
            if(!done[0]||!done[1])printf("unfinished %d %d %d %d\n",style,k,s.pet[0].action,s.pet[1].action);
        }
    }
    for(auto h:hits)printf(" %d/%d=%d",h.first/100,h.first%100,h.second);
    printf("\n%d visits %d samples, %d blocked %d near contacts, min %.2f\n",visits,samples,bad,overlaps,minD);
    fflush(stdout);
    assert(visits==72&&bad==0&&overlaps==0);
}

