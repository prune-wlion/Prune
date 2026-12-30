#include "door_gestures.h"
#include "octopus.h"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace prune;
using namespace prune::world;

namespace {
constexpr float seconds=5.8f;
bool performer(int id,int actor){return doorGroup(id)==2||actor==doorGroup(id);}
void timeline(int hz){
    int count=int(seconds*hz+.5f);
    float speed=0;
    for(int id=0;id<doorCount;++id){
        DoorPose prev[2];
        for(int f=0;f<=count;++f){
            float u=float(f)/count;
            for(int i:{0,1})if(performer(id,i)){
                auto m=doorPose(id,i,u),b=doorPose(id,i,u,-1);
                assert(m.height>0&&m.center<-.03f*m.height);
                assert(m.onJamb==bool(i)&&m.above>=m.height*.5f&&m.above+m.height*.5f<=1);
                assert(m.center==b.center&&m.pose.yaw==-b.pose.yaw&&m.pose.roll==-b.pose.roll);
                assert(std::abs(m.pose.gazeX)<=1&&std::abs(m.pose.gazeY)<=1);
                assert(m.pose.eyeOpen>.04f&&m.pose.eyeOpen<=1);
                assert(m.reach>=0&&m.reach<=1.0001f);
                if(!f||f==count)assert(m.reach==0);
                if(f){
                    speed=std::max(speed,std::abs(prev[i].center-m.center)*hz);
                    assert(std::abs(prev[i].center-m.center)*hz<4);
                    assert(std::abs(prev[i].hand.y-m.hand.y)*hz<12);
                }
                prev[i]=m;
            }
            if(doorGroup(id)==2)assert(prev[1].above-.5f*prev[1].height>prev[0].height+.07f);
        }
    }
    std::cout<<hz<<" Hz, peak travel in aperture heights/s "<<speed<<"\n";
}
void motifs(){
    for(int i=0;i<doorCount;++i)for(int j=0;j<i;++j){
        float delta=0;
        for(int k:{0,1})for(int f=0;f<60;++f){
            auto a=doorPose(i,k,f/60.f),b=doorPose(j,k,f/60.f);
            delta+=std::abs(a.center-b.center)+std::abs(a.hand.y-b.hand.y)+
                   std::abs(a.pose.roll-b.pose.roll)+std::abs(a.pose.eyeOpen-b.pose.eyeOpen);
        }
        assert(delta>.5f);
    }
    std::cout<<"PASS 45 supported leaning gestures, mirrored grip, duet clearance\n";
}
void nativeGeometry(){
    auto zy=makeOctopus(),eyes=makeEyes();
    size_t checks=0;
    for(int id=0;id<doorCount;++id)for(int f=0;f<=64;++f){
        float u=f/64.f;
        if(performer(id,0)){
            shapeEyes(eyes,doorPose(id,0,u).pose);
            for(auto& v:eyes.vertices)assert(std::isfinite(v.x+v.y+v.z));
        }
        if(!performer(id,1))continue;
        auto z=doorPose(id,1,u);
        shapeOctopus(zy,z.pose,seconds*u,.24f,0,0);
        for(auto& v:zy.vertices){
            assert(std::isfinite(v.x+v.y+v.z+v.nx+v.ny+v.nz));
            ++checks;
        }
    }
    std::cout<<"PASS native eyes and "<<checks<<" zy vertex samples\n";
}
}
int main(){
    for(int rate:{30,60,144})timeline(rate);
    motifs();nativeGeometry();
    return 0;
}
