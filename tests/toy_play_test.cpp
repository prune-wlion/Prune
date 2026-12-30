#include "life_lab.h"
#include "toy_mesh.h"
#include <cstdio>
#include <cassert>
#include <array>
#include <algorithm>
using namespace prune;
using namespace prune::life;
int main(){
    int n=0,air=0,ground=0,held=0,tracks=0;
    float speed=0,scale=0,penetration=0,dyaw=0;
    sculpt::Mesh geo;
    for(int reverse:{0,1})for(int player:{0,1})for(int solo:{0,1})
    for(auto sizes:{std::array<int,2>{64,53},{32,220},{220,32}}) {
        Lab lab(42);
        auto world=lab.world();
        int gap=int((.53f*sizes[0]+.76f*sizes[1])*1.6f);
        for(int i:{0,1}){
            auto& pos=world[i].pos;
            pos.restore(720+((i==reverse)?-1:1)*gap/2,880,sizes[i],true);
            pos.restore(pos.x(),pos.floorY(),sizes[i],true);
        }
        for(int id=0;id<20;++id){
            ++tracks;
            auto& life=lab.brain;
            const int lead=solo?player:1-player;
            life.link={};life.prop={};
            life.link.goal=solo?Use:Share;life.link.lead=lead;
            life.prop.home=lead;life.prop.owner=lead;life.prop.item=id;
            life.joint(world,Open,signals::PropUnpack,solo?-1:signals::Curious);
            const float shape=solo?float(sizes[player]):float(std::min(sizes[0],sizes[1]));
            float previousYaw[2]{};
            Possession prior;
            int frames=0;
            for(;life.link.active()&&frames<3600;++frames){
                constexpr float dt=1.f/120;
                for(auto& a:life.m)a.node.t+=dt;
                life.advance(world);
                if(!life.link.active())break;
                life.updateProp(world,dt);
                const auto& p=life.prop;
                if(p.present){
                    ++n;
                    assert(std::isfinite(p.x+p.y+p.above+p.turn+p.tilt+p.bank));
                    if(prior.present){
                        float ds=std::hypot(p.x-prior.x,p.y-prior.y)/shape;
                        speed=std::max(speed,ds/dt);
                        scale=std::max(scale,std::abs(p.size-prior.size));
                        if(ds>.40f){
                            std::printf("Jump %.3f, toy %d, phase %d u=%.4f dir=%d %d/%d\n",ds,id,int(life.link.step),p.u,p.direction,sizes[0],sizes[1]);
                            return 1;
                        }
                        assert(p.direction==prior.direction);
                    }
                    for(int i:{0,1})if(!solo||i==player){
                        Pose pose{}; OrbPoint ball{};
                        assert(life.pose(world,i,pose,ball));
                        assert(std::isfinite(pose.stretch+pose.yaw+pose.bend));
                        if(prior.present)dyaw=std::max(dyaw,std::abs(previousYaw[i]-pose.yaw));
                        previousYaw[i]=pose.yaw;
                    }
                    if(frames%23==0&&(!reverse||sizes[0]==64)){
                        toy::build(geo,p,life.link.step==Using?p.u:0);
                        float low=-1e6f;
                        for(auto& v:geo.vertices)low=std::max(low,v.p.y+p.y);
                        penetration=std::max(penetration,low-p.floor);
                        assert(low-p.floor<.005f);
                        if(p.grip==0&&p.above==0){assert(p.floor-low<.005f);++ground;}
                        if(p.grip>.999f)++held;
                        if(p.above>.06f*shape)++air;
                    }
                }
                prior=p;
            }
            if(frames>=3600){
                std::printf("Did not finish toy %d at step %d with t %.4f and d %.4f\n",id,int(life.link.step),life.m[lead].node.t,life.m[lead].node.d);
                return 1;
            }
        }
    }
    std::printf("%d tracks / %d live samples, peak center speed %.3f heights/s, max yaw delta %.4f, diameter drift %.6f px\n",tracks,n,speed,dyaw,scale);
    std::printf("Grounded %d, airborne %d, gripped %d geometry samples, max ground penetration %.6f px\n",ground,air,held,penetration);
    assert(ground&&air&&held&&scale<.0001f&&dyaw<.20f);
    std::puts("PASS 20 complete tool sequences, both actors and directions, solo and paired, 3 size ratios.");
}
