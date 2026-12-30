// Offscreen D3D11 regression checks. No desktop window or screen capture.
#include "renderer.h"
#include "motion.h"
#include <cassert>
#include <chrono>
#include <cmath>
#include <iostream>
#include <vector>

using namespace prune;
namespace {
std::vector<uint32_t> snapshot(const Frame& f){
    return {f.pixels,f.pixels+f.width*f.height};
}
unsigned green(const Frame& f,int x,int y){
    return (f.pixels[x+f.width*y]>>8)&255;
}
// Re-rasterization after resizing can round a shaded channel differently
// by one LSB. Coverage and the unshaded marker checks remain exact.
void sameRender(const std::vector<uint32_t>& a,const std::vector<uint32_t>& b){
    assert(a.size()==b.size());
    for(size_t i=0;i<a.size();++i){
        assert((a[i]>>24)==(b[i]>>24));
        for(int shift:{0,8,16}){
            int lhs=(a[i]>>shift)&255,rhs=(b[i]>>shift)&255;
            assert(std::abs(lhs-rhs)<=1);
        }
    }
}
void verify(bool forceSoftware){
    Renderer primary,nest,octo,props;
    primary.init(forceSoftware);
    nest.share(primary);
    octo.share(primary);
    props.share(primary);
    Pose a,b;
    b.tapRight=.35f;b.lag=.2f;a.yaw=.15f;
    NestActor p{&a,Orbit::at(.45f),151,220,10,54,14,0,0};
    NestActor z{&b,{},289,180,-15,45,8,.68f,3.2f};
    sculpt::Mesh shell,foreground,furniture,empty;
    shell.ellipsoid({216,220,-92},{173,166,29},{0xffe8da,1,sculpt::Contact});
    foreground.ellipsoid({151,220,82},{21,14,8},{0x00d6ef,1,sculpt::Contact});
    furniture.ellipsoid({235,303,0},{53,40,23},{0xf864a0,1,sculpt::Plush});
    auto fruit=snapshot(primary.render(a,108));
    auto octopus=snapshot(octo.octopus(b,90,z.seconds,.24f,z.gait,z.stride));
    auto item=snapshot(props.sculpted(furniture,432,432,432,432,1));
    auto render=[&](float yaw,const sculpt::Mesh& front){
        return &nest.nest(shell,furniture,front,432,yaw,1,&p,&z,1);
    };
    auto f=render(0,empty);
    std::cout<<(primary.software()?"WARP":"hardware")<<" MSAA "<<primary.samples()<<std::endl;
    assert(f->width==432&&f->height==432&&f->alpha(0,0)==0);
    assert(f->alpha(151,220)==255&&green(*f,151,220)<90);
    assert(f->alpha(289,180)==255&&green(*f,289,180)>80);
    auto withResident=snapshot(*f);
    f=&nest.nest(shell,furniture,empty,432,0,1,&p,nullptr,1);
    // zy has disappeared. The diagonally displaced patch of the rear
    // wall that received its shadow must brighten behind its old position.
    int lit=0;
    for(int y=219;y<264;++y)for(int x=305;x<342;++x)
        if(green(*f,x,y)>((withResident[432*y+x]>>8)&255)+5)++lit;
    assert(lit>100);
    f=render(0,foreground);
    assert(green(*f,151,220)>164);
    p.z=118;
    f=render(0,foreground);
    assert(green(*f,151,220)<90);
    std::cout<<"PASS clear alpha, pet shadow, foreground occlusion and depth reversal\n";

    // A narrow, uniquely colored survey point makes the centre projection
    // measurable without a facial feature or hand blocking the sight line.
    sculpt::Mesh marker;
    const sculpt::V mark{151,129,118};
    marker.ellipsoid(mark,{2,2,2},{0x09e117,1,sculpt::Contact});
    constexpr float right=sculpt::pi*.5f;
    struct Lens {float yaw,pitch;};
    constexpr Lens views[]={
        {-2*right,0},{-2.4f,.34f},{-2*right+.001f,right},{2*right-.001f,right},{2.4f,.65f},{2*right,0},
        {-right,0},{-.665f,0},{-.30543f,0},{0,0},{.30543f,0},{.665f,0},{right,0},
        {0,.35f},{0,right},{-.26f,.43f},{.23f,.155f},{-.681f,.454f},{.681f,.454f},
        {-right,.89f},{right,.89f},{-.71f,right},{.71f,right},{right,right}
    };
    for(auto lens:views){
        float yaw=lens.yaw, pitch=lens.pitch;
        float t=std::min(1.f,std::max(std::abs(yaw),pitch)/.610865f);
        float x=(mark.x-216)*std::cos(yaw)+mark.z*std::sin(yaw);
        float depth=mark.z*std::cos(yaw)-(mark.x-216)*std::sin(yaw);
        float unfold=t*t*(3-2*t);
        float y=(mark.y-216)*std::cos(pitch)+depth*std::sin(pitch);
        float z2=depth*std::cos(pitch)-(mark.y-216)*std::sin(pitch);
        float w=1-z2*unfold/1750;
        for(int pixels:{432,648}){
            const float zoom=.89f;
            int u=int((216+zoom*x/w)*pixels/432);
            int v=int((216+zoom*y/w)*pixels/432);
            f=&nest.nest(empty,marker,empty,pixels,yaw,zoom,nullptr,nullptr,77,pitch);
            assert((f->pixels[v*pixels+u]&0xffffff)==0x09e117&&f->alpha(u,v)==255);
        }
    }
    // At the side the nearest X plane changes with yaw. Overhead, the
    // smaller world Y must win regardless of horizontal rotation.
    auto depthCheck=[&](sculpt::V delta,float yaw,float pitch,unsigned expected){
        sculpt::Mesh pair;
        constexpr sculpt::V origin{216,216,0};
        pair.ellipsoid(origin+delta,{11,11,11},{0x18dc3c,1,sculpt::Contact});
        pair.ellipsoid(origin-delta,{11,11,11},{0x59399a,1,sculpt::Contact});
        const auto& check=nest.nest(empty,pair,empty,432,yaw,1,nullptr,nullptr,77,pitch);
        assert((check.pixels[216*432+216]&0xffffff)==expected);
    };
    depthCheck({68,0,0},right,0,0x59399a);
    depthCheck({68,0,0},-right,0,0x18dc3c);
    depthCheck({0,0,68},2*right,0,0x59399a);
    depthCheck({0,0,68},-2*right,0,0x59399a);
    depthCheck({0,68,0},0,right,0x59399a);
    depthCheck({0,68,0},-.84f,right,0x59399a);
    // Default pitch is level for the entire yaw range.
    auto upright=snapshot(*render(.58f,foreground));
    sameRender(upright,snapshot(nest.nest(shell,furniture,foreground,432,.58f,1,&p,&z,1,0)));
    assert(upright!=snapshot(nest.nest(shell,furniture,foreground,432,.58f,1,&p,&z,1,.44f)));
    auto first=snapshot(*render(.58f,foreground));
    auto gait=z.stride;
    z.stride+=1.52f;
    auto second=snapshot(*render(.58f,foreground));
    assert(first!=second);
    z.stride=gait;
    auto again=snapshot(primary.render(a,108));
    assert(fruit==again);
    assert(octopus==snapshot(octo.octopus(b,90,z.seconds,.24f,z.gait,z.stride)));
    assert(item==snapshot(props.sculpted(furniture,432,432,432,432,1)));
    sameRender(first,snapshot(*render(.58f,foreground)));
    f=&nest.nest(empty,empty,empty,432,0,1,nullptr,nullptr,2);
    assert(!f->alpha(151,220)&&!f->alpha(235,303));
    std::cout<<"PASS level orthographic, sides, both rear approaches, overhead, mixed yaw/pitch at 432/648 px, depth order, native gait, revision, desktop frame isolation\n";
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<32;++i){
        z.stride+=.2f;
        render((i-16)*.035f,foreground);
    }
    auto duration=std::chrono::steady_clock::now()-start;
    std::cout<<"Diagnostic scene (two characters + three ellipsoids, 432 px), 32 frames, mean ms "
        <<std::chrono::duration<double,std::milli>(duration).count()/32<<std::endl;
}
}
int main(){
    verify(false);
    verify(true);
}
