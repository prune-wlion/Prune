// Exercise the exact weather builder used by Room::model. No screen access.
#include "room_weather.h"
#include "room.h"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>

using namespace prune;
using namespace prune::world;
namespace {
using Mesh=sculpt::Mesh;
using Clock=std::chrono::steady_clock;
void checkGeometry(){
    Mesh m,clear;
    State s;
    s.time=3.62;
    glazing::render(clear,s);
    assert(!clear.vertices.empty());
    for(int w=0;w<=8;++w){
        int n[2]={},maxV=0;
        float largestSpan=0,depthMargin=999;
        s.weather=Weather(w);s.phase=Day;s.time=3.62;
        s.weatherPower=0;m.clear();glazing::render(m,s);
        assert(m.vertices.size()==clear.vertices.size()&&m.indices==clear.indices);
        // A newly selected weather may have zero power while it fades in.
        // The orbital backdrop must be bit-for-bit unchanged on that step.
        for(size_t j=0;j<clear.vertices.size();++j){
            const auto& a=clear.vertices[j];const auto& b=m.vertices[j];
            assert(a.mat.rgb==b.mat.rgb&&a.mat.alpha==b.mat.alpha);
            assert(sculpt::length(a.p-b.p)<1e-6f);
        }
        double usec=0;
        for(int i=0;i<720;++i){
            s.phase=Phase(i%4);
            s.time=i<600?i/30.:i<700?i*117.366:1e8+i*.05;
            s.weatherPower=i<600?1:.08f+.91f*(i-600)/119.f;
            const auto begin=Clock::now();
            m.clear();glazing::render(m,s);
            usec+=std::chrono::duration<double,std::micro>(Clock::now()-begin).count();
            maxV=std::max(maxV,int(m.vertices.size()));
            float zMin[2]={999,999},zMax[2]={};
            int active[2]={},hiddenLeft[2]={},hiddenRight[2]={},middle[2]={},foreground[2]={};
            for(auto& v:m.vertices){
                int j=(v.mat.rgb>>24)==9;
                const auto& p=glazing::panes[j];
                assert((v.mat.rgb>>24)==p.section&&v.mat.alpha>=0&&v.mat.alpha<=1);
                assert(v.mat.finish!=sculpt::Contact||v.mat.alpha<.97f);
                assert(std::isfinite(v.p.x+v.p.y+v.p.z+v.n.x+v.n.y+v.n.z));
                float z=v.p.z*(j?1:-1);
                depthMargin=std::min(depthMargin,z-214);
                assert(z>=215&&z<=480);
                if(v.mat.alpha>.001f){
                    ++active[j];
                    zMin[j]=std::min(zMin[j],z);zMax[j]=std::max(zMax[j],z);
                    // The side discoveries have solid geometry outside the
                    // orthographic outline. A flat card cannot pass this.
                    if(v.mat.alpha>.89f){
                        hiddenLeft[j]+=v.p.x<p.x-p.w-7;
                        hiddenRight[j]+=v.p.x>p.x+p.w+7;
                        foreground[j]+=z<270;
                        middle[j]+=z>290&&z<360;
                    }
                }
            }
            assert(m.indices.size()%3==0);
            for(size_t j=0;j<m.indices.size();j+=3){
                unsigned group=0;
                for(int t=0;t<3;++t){
                    auto idx=m.indices[j+t];assert(idx<m.vertices.size());
                    auto tag=m.vertices[idx].mat.rgb>>24;
                    if(t)assert(tag==group);
                    group=tag;
                }
            }
            for(int j=0;j<2;++j){
                assert(active[j]>0&&zMax[j]-zMin[j]>205);
                assert(hiddenLeft[j]>100&&hiddenRight[j]>100);
                assert(foreground[j]>100&&middle[j]>100);
                largestSpan=std::max(largestSpan,zMax[j]-zMin[j]);
                ++n[j];
            }
        }
        std::printf("weather=%d frames=%d/%d vertices<=%d mesh_us=%.2f span=%.3f glassGap=%.3f\n",
                          w,n[0],n[1],maxV,usec/720.,largestSpan,depthMargin);
    }
    std::puts("PASS 6480 states, true external depth, off-axis scenery and glass clearance");
}
void checkParallax(){
    State s;
    for(const auto& pane:glazing::panes){
        Mesh m;
        glazing::Orrery sky{m,pane,s,0};
        // A modelled sphere must be round along all three world axes.
        sky.body({0,0,-70},10,false,true);
        float radius=0;
        const auto center=pane.outside(0,0,70);
        for(auto& v:m.vertices){
            auto d=v.p-center;
            assert(std::abs(sculpt::length(d)-10)<.001f);
            radius=std::max(radius,std::abs(d.z));
        }
        assert(radius>9);
        s.yaw=pane.round?sculpt::pi:0;
        auto separation=[&]{
            const NestCamera camera(s);
            auto a=camera.project(pane.x,pane.y,pane.outside(0,0,18).z);
            auto b=camera.project(pane.x,pane.y,pane.outside(0,0,119).z);
            return std::abs(a.x-b.x);
        };
        assert(separation()<.01f);
        s.yaw+=25*radian;
        assert(separation()>19);
    }
    std::puts("PASS spherical mesh keeps full depth and gains parallax with yaw");
}
void checkIntegration(){
    State s;layout(s,0);
    s.time=2.43;s.weather=Rain;s.weatherPower=1;
    Mesh fixed,live,front,sky;
    Room room;
    room.shell(fixed,s);cube::foundation(fixed,s);
    room.model(live,s,false);room.model(front,s,true);
    glazing::render(sky,s);
    // The renderer must append both sets in room coordinates. A light
    // dimple on the actual pane must never shift the weather outside it.
    auto pos=std::find_if(live.vertices.begin(),live.vertices.end(),[&](auto& v){
        return sculpt::length(v.p-sky.vertices[0].p)<1.e-5f;
    });
    assert(pos!=live.vertices.end());
    const auto first=size_t(pos-live.vertices.begin());
    auto compare=[&]{
        assert(first+sky.vertices.size()<=live.vertices.size());
        for(size_t j=0;j<sky.vertices.size();++j){
            auto& a=live.vertices[first+j];auto& b=sky.vertices[j];
            assert(sculpt::length(a.p-b.p)<1.e-5f&&a.mat.rgb==b.mat.rgb);
        }
    };
    compare();
    for(auto& pane:glazing::panes){
        s.yaw=pane.round?sculpt::pi:0;s.pitch=0;
        room.model(live,s,false);compare();
        auto& tap=room.feedback;
        tap.x=pane.x+17;tap.y=pane.y-33;tap.z=pane.round?214:-214;tap.age=.085f;
        room.respond(live,front);compare();
    }
    for(int i=-4;i<=4;++i){
        s.yaw=i*sculpt::pi*.25f;s.pitch=.125f*(i+4);
        room.model(live,s,false);compare();
    }
    std::puts("PASS Room::model, both wall sections fixed across orbit and tap response");
}
}
int main(){
    checkParallax();
    checkGeometry();
    checkIntegration();
}
