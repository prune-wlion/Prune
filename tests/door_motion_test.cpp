// Synthetic screens only. No app window, desktop reads, or input.
#include "world_travel.h"
#include "nest_cube.h"
#include "room_space.h"
#include <cassert>
#include <cstdio>

namespace {
using namespace prune;
using namespace prune::world;

void angles(int hz){
    const float dt=1.f/hz;
    float a=0,b=1,c=1,peek=0;
    for(int j=0;j<=8*hz;++j){
        float t=j*dt;
        float push=doorMotion::open(t),pull=doorMotion::shut(t);
        assert(push>=a-1.e-6f&&pull<=b+1.e-6f);
        assert(push<=1&&push>=0&&pull<=1&&pull>=0);
        float coast=doorMotion::settle(c,dt);
        assert(coast<=c+1.e-6f&&coast>=0&&c-coast<3*dt);
        float entry=doorMotion::peek(t,7.2f);
        assert(entry>=0&&entry<=1&&std::abs(entry-peek)<3*dt);
        if(t>1.55f&&t<6.25f)assert(entry>.93f);
        if(t<.30f||t>6.94f)assert(!entry);
        peek=entry;a=push;b=pull;c=coast;
    }
    assert(a==1&&!b&&!c&&!peek);
}

// Measure the sculpted brass knobs themselves. The two caps of each
// ellipsoid are ordered first and opposite, independent of tessellation.
float knobs(){
    State s;
    sculpt::Mesh m;
    float error=0;
    for(bool left:{false,true})for(bool zy:{false,true})for(float k:{1.f,1.5f,2.f}){
        const float edge=left?0.f:432*k;
        const auto d=EdgeDoor::make(left,edge,410*k,94*k,zy,432*k);
        float last=0;
        for(int step=1;step<=40;++step){
            float angle=step*.025f;
            m.clear();const auto lens=cube::edgeDoor(m,s,d,edge/k,angle,k,zy);
            const auto latch=d.knob(angle);
            float best=1.e8f;
            int seen=0;bool inside=false;
            for(std::size_t q=0;q+1<m.vertices.size();++q){
                const auto& v=m.vertices[q];
                if(v.mat.rgb!=0xf4c47d){inside=false;continue;}
                if(inside)continue;
                inside=true;++seen;
                const auto c=(v.p+m.vertices[q+1].p)*.5f;
                const auto center=lens.project(c.x,c.y,c.z);
                best=std::min(best,std::hypot(center.x*k-latch.x,center.y*k-latch.y));
            }
            assert(seen==2&&best<.06f);
            error=std::max(error,best);
            assert(d.tip(angle)>last);
            last=d.tip(angle);
        }
    }
    return error;
}

void departure(int i,bool left,int hz,int layoutId){
    State s;layout(s,layoutId);
    s.prefs.docking=s.prefs.lastDock=left?-1:1;
    Nest n;n.state=&s;n.view=n.drawer.level=2;n.drawer.width=432;
    n.screen={0,0,1600,960,96};n.rect={left?0:1168,0,432,432,1};
    n.left=n.rect.x;n.visibleWidth=432;
    const RoomDoor panel(left?424.f:8.f);
    Placement pos;pos.screens({n.screen});
    Transit travel;
    auto& a=s.pet[i];auto& j=travel.route[i];
    a.site=Leaving;a.worldY=412;a.depth=space::aisle;a.x=216;
    j.stage=Journey::WalkFloor;
    terrain::Ride r(i!=0);
    bool pulled=false,clear=false;
    float old=0;
    for(int k=0;k<hz*10&&a.site==Leaving;++k){
        travel.advance(i,s,n,1.f/hz,pos,48,n.screen,r,{},{},{});
        assert(j.swing>=old-.00001f&&j.swing<=old+2.3f/hz);
        old=j.swing;
        if(j.stage==Journey::Unlatch){
            assert(a.depth==space::aisle&&a.worldY==412);
            assert(space::Floor(s,i).free({a.x,a.depth}));
            if(j.t<=.24f)assert(!j.swing);
            if(j.swing>.1f)pulled=true;
        }
        if(j.stage==Journey::WalkOut){
            assert(pulled&&j.swing==1&&a.depth==36);
            clear=true;
        }
        if(a.site!=Leaving)break;
        const float sn=std::sin(j.swing*RoomDoor::turn),cs=std::cos(j.swing*RoomDoor::turn);
        const float x=panel.dir*(a.x-panel.hingeX),z=a.depth-RoomDoor::hingeZ;
        float at=std::clamp(x*sn+z*cs,0.f,RoomDoor::width);
        float distance=std::hypot(x-at*sn,z-at*cs);
        assert(distance>space::radius(i)+2);
    }
    assert(a.site==Returning&&pulled&&clear);
}
}

int main(){
    for(int hz:{30,60,144}){
        angles(hz);
        for(int layout=0;layout<3;++layout)for(bool left:{false,true})
            for(int i:{0,1})departure(i,left,hz,layout);
    }
    std::printf("PASS 36 door sweeps, 30/60/144 Hz, 480 projected latch samples, max error %.5f px\n",knobs());
}
