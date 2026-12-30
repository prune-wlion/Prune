// g++ -std=c++17 -O2 -Isrc tests/continuity_test.cpp src/motion.cpp src/placement.cpp src/signals.cpp
#include "performance.h"
#include "signals.h"
#include <cstdio>
#include <cstdlib>

using namespace prune;

namespace {
struct Peak {
    const char* name;
    float value=0;
    int id=0;
    float when=0;
    bool bean=false;
    void observe(float x,int n,bool little,float t) {
        if(!std::isfinite(x)) std::abort();
        if(x>value) {value=x;id=n;when=t;bean=little;}
    }
    void print()const{std::printf("%-26s %.5f   %s %03d at %.4f s\n",name,value,bean?"zy":"prune",id,when);}
};
Peak body{"crown speed (heights/s)"},yaw{"yaw (rad/s)"},roll{"roll (rad/s)"},taps{"tap rate (/s)"},tuck{"zy uniform shrink"},pressure{"stretch magnitude"},flight{"sustained airborne (s)"},weightless{"negative lift"},launch{"missing preload"},recoil{"missing landing"},orb{"orb speed (rad/s)"},end{"unsettled endpoint"};
Peak whipYaw{"cursor frame yaw (rad)"},whipBend{"cursor frame bend"},whipRoll{"cursor frame roll (rad)"},whipEye{"cursor frame gaze"};
constexpr float hz=240;
int samples=0, flights=0, motions=0;
void score(int n,bool little,int dir,float ratio){
    bool signal=n>=100;
    float d=signal?signals::info(n-100).duration:Performance::duration(n);
    int start=0;
    Pose prev;
    auto sample=[&](float t){
        if(!signal)return Performance::at(n,little,t,dir,dir,.22f,ratio,.65f*dir,.7f);
        OrbPoint ball;Pose p;signals::apply(n-100,little,t/d,dir,1,p,ball);
        return p;
    };
    auto compressed=[&](float t,int side){
        float low=0;
        for(int i=0;i<40;++i)low=std::min(low,sample(t+side*i/hz).stretch);
        return low;
    };
    ++motions;
    for(int i=0;i<=std::ceil(hz*d);++i){
        float t=i/hz;
        auto p=sample(t);
        ++samples;
        auto h=[](Pose v){return (v.lift+1+v.stretch)*(1-v.tuck);};
        auto change=[&](float Pose::*channel){return std::abs(p.*channel-prev.*channel)*hz;};
        body.observe(std::abs(h(p)-h(prev))*hz,n,little,t);
        yaw.observe(change(&Pose::yaw),n,little,t);
        roll.observe(change(&Pose::roll),n,little,t);
        taps.observe(std::max(change(&Pose::tapLeft),change(&Pose::tapRight)),n,little,t);
        pressure.observe(std::abs(p.stretch),n,little,t);
        tuck.observe(p.tuck,n,little,t);
        orb.observe(std::abs(std::remainder(p.orbAngle-prev.orbAngle,6.2831853f))*hz,n,little,t);
        weightless.observe(-p.lift,n,little,t);
        if(t>=d)end.observe(std::abs(p.lift)+std::abs(p.roll)+std::abs(p.stretch)+std::abs(p.yaw)+std::abs(p.bend)+std::abs(p.lag),n,little,t);
        if(p.lift>0 && prev.lift<=0){
            start=i;launch.observe(std::max(0.f,.03f+compressed(t,-1)),n,little,t);
        }
        if(p.lift<=0 && prev.lift>0){
            ++flights;
            flight.observe((i-start)/hz,n,little,t);
            recoil.observe(std::max(0.f,.03f+compressed(t,1)),n,little,t);
        }
        prev=p;
    }
}
void whip(){
    Character p,z;z.little=true;
    p.pos.screens({{0,0,1920,1080,96}});
    z.pos.screens({{0,0,1920,1080,96}});
    p.pos.restore(840,1040,80,true);z.pos.restore(979,1048,64,true);
    Friendship f;
    for(int n=65;n<80;++n){
        Performance show;
        show.begin(n,1);
        Pose last[2];
        for(int i=0;i<135;++i){
            float xy=i%24<12?120.f:1800.f;
            show.tick(1/60.f,xy,xy,p,z,true,true,false);
            for(int a=0;a<2;++a)if(Performance::cast(n)&(1<<a)){
                Pose pose;OrbPoint ball;
                if(!show.apply(f,p,z,a,xy,xy,pose,ball))std::abort();
                auto delta=[&](float Pose::*field){return std::abs(pose.*field-last[a].*field);};
                float t=(i+1)/60.f;
                whipYaw.observe(delta(&Pose::yaw),n,a,t);
                whipBend.observe(delta(&Pose::bend),n,a,t);
                whipRoll.observe(delta(&Pose::roll),n,a,t);
                whipEye.observe(std::max(delta(&Pose::gazeX),delta(&Pose::gazeY)),n,a,t);
                last[a]=pose;
            }
        }
    }
}
}
int main(){
    for(int dir:{1,-1})for(int little:{0,1}){
        for(int i=0;i<90;++i)if(Performance::cast(i)&(1<<little))
            for(float scale:{.32f,1.f,3.125f})score(i,little,dir,scale);
        for(int i=0;i<signals::Count;++i)score(100+i,little,dir,1);
    }
    whip();
    std::printf("%d tracks, %d samples at 240 Hz, %d landings, 15 live pointer moves at 60 Hz\n",motions,samples,flights);
    for(auto p:{body,yaw,roll,taps,tuck,pressure,flight,weightless,launch,recoil,orb,end,whipYaw,whipBend,whipRoll,whipEye})p.print();
    if(body.value>3.6f||yaw.value>11||roll.value>8||orb.value>12||taps.value>22||
        tuck.value>.15f||pressure.value>.17f||weightless.value>0||end.value>.0002f||
        flight.value>.41f||!flights||launch.value>0||recoil.value>0||
        whipYaw.value>.19f||whipBend.value>.026f||whipRoll.value>.15f||whipEye.value>.24f)return 1;
    std::puts("PASS contact, recoil, settling, rate limits and live cursor reversals.");
}
