#include "vine_fall.h"
#include <cassert>
#include <iostream>
#include <cmath>

using namespace prune;
using namespace prune::world;
using vine::Scatter;

namespace {
void checkContact(int i,int hz,float scale,bool flower,int dir){
    Scatter physics;
    Nest n;
    Scatter::Shower f{};
    f.screen={-1920,-200,0,1100,96};
    f.edge=dir>0?-1920:0;f.top=-200;f.unit=scale;f.frame=true;f.direction=float(dir);
    const float x=244,y=220,h=i?52:64;
    auto& b=physics.pet[i];
    b.update(f.edge+x*scale*dir,f.top+y*scale,h*scale,i,false);
    Scatter::Flake fl{};
    fl.free=true;fl.pos={x,42,0};fl.part.length=9;fl.part.width=3;fl.part.flower=flower;
    fl.vy=fl.terminal=274;fl.period=5;fl.phase=.6f;fl.spin=.4f;
    f.parts.push_back(fl);
    float step=1.f/hz;
    float strongest=0,notice=0;
    for(int j=0;j<11*hz&&!f.parts.empty();++j){
        b.decay(step);
        physics.stepFall(f,n,step);
        if(f.parts.empty())break;
        auto& l=f.parts.front();
        float dx=(l.pos.x-x)/(b.rx/scale+9*(flower?1:.49f));
        float dy=(l.pos.y-y)/(b.ry/scale+9*(flower?1:.49f));
        assert(dx*dx+dy*dy>=.995f);
        Pose pose{};OrbPoint hand{};
        b.react(i,pose,hand,false);
        if(b.hit)strongest=std::max(strongest,i?std::abs(pose.tapRight):std::abs(hand.y));
        else notice=std::max(notice,pose.eyeWide);
    }
    assert(b.seen>0&&b.hits==1&&b.bloom==flower);
    assert(strongest>.1f&&notice>.01f);
    assert(f.parts.empty());
}
// The body moves past the leaf between two samples. Checking only the end
// position would miss this collision, on both the desktop and indoor rigs.
void sweep(){
    Scatter physics;
    Nest n;
    for(int i:{0,1}){
        Scatter::Shower f{};f.screen={0,0,1024,768,96};
        f.top=f.edge=0;f.frame=true;f.unit=f.direction=1;
        auto& p=physics.pet[i];p.update(152,281,50,i,true);p.update(260,281,50,i,true);
        Scatter::Flake fl{};fl.free=true;fl.pos={206,266,0};fl.part.length=9;
        f.parts.push_back(fl);
        physics.stepFall(f,n,.009f);
        assert(p.hits==1);
        p.visible=false;
    }
}
void closePair(){
    Scatter physics;
    Nest n;
    int slow=0,stuck=0;
    for(float gap:{50.f,56.f,58.f,62.f,72.f})for(int k=0;k<120;++k){
        Scatter::Shower f{};f.screen={0,0,640,700,96};
        f.top=f.edge=0;f.frame=true;f.unit=f.direction=1;
        physics.pet[0].update(185,371,54,0,true);
        physics.pet[1].update(185+gap,375,45,1,true);
        Scatter::Flake fl{};fl.free=true;fl.pos={185+gap*.5f+(k%9)-4,322,0};
        fl.part.length=8+k%6;fl.part.flower=k%3==0;
        fl.vy=fl.terminal=268;fl.phase=k*.123f;fl.period=3.2f+k*.021f;fl.spin=-1;
        f.parts.push_back(fl);
        for(int j=0;j<600&&!f.parts.empty();++j){
            physics.stepFall(f,n,1.f/60);
            if(j==240)++slow;
        }
        if(!f.parts.empty()){
            auto& l=f.parts.front();
            std::cerr<<"gap "<<gap<<" trial "<<k<<" pos "<<l.pos.x<<" "<<l.pos.y<<" vx "<<l.vx<<" vy "<<l.vy<<" contacts "<<l.contacts<<" escape "<<l.escape<<"\n";
            ++stuck;
        }
    }
    std::cout<<"paired contact: over 4s "<<slow<<" stuck after 10s "<<stuck<<" of 600"<<std::endl;
    assert(!stuck);
}
void slide(){
    State s;Nest n;n.state=&s;
    n.dragUnit=1.5f;n.scale=1.5f;n.screen={-100,0,1800,1200,144};
    Scatter scatter;scatter.seed=12345;
    n.pull.beginSlide(45);
    n.pull.slide(63,1.5f);
    assert(n.pull.swept<n.pull.threshold);
    for(int k=0;k<100;++k){
        n.pull.slide(k%2?0:300,1.5f);
        if(n.pull.released<4&&n.pull.swept>=n.pull.threshold)scatter.detach(n,false,true);
    }
    assert(n.pull.brushed==4&&scatter.count()==4);
    for(int j=0;j<4;++j){
        auto& bud=n.pull.buds[j];
        assert(bud.index>=0&&n.pull.sprout(bud.index)==0);
        for(int k=0;k<j;++k)assert(n.pull.buds[k].index!=bud.index);
    }
    n.pull.grow(1.85f);
    assert(n.pull.sprout(n.pull.buds[0].index)>0&&n.pull.sprout(n.pull.buds[0].index)<1);
    n.pull.grow(.6f);
    for(auto& bud:n.pull.buds)assert(bud.index<0);
}
}
void catchLeaf(bool allowed){
    Scatter physics;Nest n;Scatter::Shower f{};
    f.screen={0,0,1280,720,96};f.top=f.edge=0;f.unit=f.direction=1;f.frame=true;
    auto& z=physics.pet[1];z.update(300,270,64,true,false);z.canCup=allowed;
    Scatter::Flake fl{};fl.free=true;fl.pos={345,277,0};fl.part.length=9;fl.part.width=3;
    fl.vy=fl.terminal=173;fl.phase=1.57f;f.parts.push_back(fl);
    bool tapped=false;
    for(int k=0;k<120&&f.parts.size();++k){
        z.decay(1.f/120);physics.stepFall(f,n,1.f/120);
        Pose p{};OrbPoint orb{};z.react(true,p,orb,false);
        tapped|=p.tapRight<-.42f;
    }
    assert(z.catches==unsigned(allowed)&&tapped==allowed&&!z.cupping);
    assert(f.parts.empty()||(!f.parts[0].tucked&&f.parts[0].pos.y>290));
}
int main(){
    catchLeaf(true);catchLeaf(false);
    puts("PASS zy catches a glancing leaf on a free lobe, releases it, ignores when occupied");
    for(int i:{0,1})for(int hz:{24,60,120})for(float scale:{1.f,1.5f,2.f})
        for(bool blossom:{false,true})for(int sign:{-1,1})checkContact(i,hz,scale,blossom,sign);
    sweep();slide();closePair();
    std::cout<<"PASS 72 contact trajectories, two swept bodies and vertical shed cap/regrowth\n";
}
