#include "solo_moves.h"
#include "trick_moves.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace prune;

namespace {
constexpr auto plumCount=SoloMoves::count;
constexpr auto total=plumCount*2+TrickMoves::count;
constexpr bool bean(int i) {
    return i>=plumCount && (i<plumCount*2 || i==32 || i==33 || i==35);
}
float length(int i){
    return i<2*plumCount ? SoloMoves::duration(bean(i),i%plumCount) : TrickMoves::duration(i-2*plumCount);
}
Pose get(int i,float t,int sign=1){
    return i<2*plumCount ? SoloMoves::sample(bean(i),i%plumCount,t,sign) :
                           TrickMoves::sample(i-2*plumCount,t,sign);
}
constexpr float Pose::*channels[]={
    &Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::stretch,&Pose::gazeX,&Pose::gazeY,&Pose::bend,
    &Pose::eyeOpen,&Pose::eyeWide,&Pose::curl,&Pose::lift,&Pose::sway,&Pose::mouth,&Pose::tuck,
    &Pose::irritation,&Pose::lag,&Pose::tapLeft,&Pose::tapRight,&Pose::rub,&Pose::dab,
    &Pose::dent,&Pose::dentX,&Pose::dentY,&Pose::orbAngle,&Pose::orbRadius,&Pose::orbPulse
};
float difference(Pose a,Pose b){
    float d=0;
    for(auto c:channels) {
        assert(std::isfinite(a.*c)&&std::isfinite(b.*c));
        d=std::max(d,std::abs(a.*c-b.*c));
    }
    return d;
}
void check(bool pass,int i,float t,const char* name) {
    if(!pass){std::fprintf(stderr,"case %d at %.3f: %s\n",i,t,name);std::exit(1);}
}
}
int main(){
    static_assert(plumCount==15&&total==36);
    int samples=0;
    for(int i=0;i<total;i++){
        const float d=length(i);
        assert(d>=2.3f&&d<=5.f);
        assert(difference(get(i,-1),{})==0 && difference(get(i,d),{})==0);
        assert(difference(get(i,d+.1f),{})==0);
        float peak=0;
        for(int sign:{-1,1}){
            Pose prev;
            for(int step=0;step<=int(d*240)+1;step++){
                const float t=step/240.f;
                const Pose p=get(i,t,sign);
                ++samples;
                check(difference(p,prev)<.135f,i,t,"discontinuous");
                check(p.sway==0 && p.lift==0 && p.wallTurn==0,i,t,"lost floor");
                check(p.eyeOpen>=.145f&&p.eyeOpen<=1.45f&&p.eyeWide>=.77f&&p.eyeWide<=1.3f,i,t,"eye aperture");
                check(std::abs(p.gazeX)<=1&&std::abs(p.gazeY)<=1&&std::abs(p.curl)<=1,i,t,"gaze");
                check(p.stretch>=-.17f&&p.stretch<=.122f&&std::abs(p.bend)<.069f,i,t,"volume");
                check(p.dent>=0&&p.dent<=1&&p.mouth>=0&&p.mouth<=1,i,t,"face");
                check(std::abs(p.orbPulse)<=.15f&&std::abs(p.orbRadius)<=.15f,i,t,"orb");
                if(bean(i)){
                    check(std::abs(p.yaw)<=.70f&&std::abs(p.roll)<=.14f&&p.pitch>=-.17f&&p.pitch<=.19f,i,t,"dome");
                    check(std::abs(p.tapLeft)<=1&&std::abs(p.tapRight)<=1&&std::abs(p.rub)<=1&&
                          p.dab>=0&&p.dab<=1&&p.tuck>=0&&p.tuck<=.15f&&std::abs(p.lag)<=1,i,t,"feet");
                    check(p.rub==0 || (p.tapLeft==0 && p.tapRight==0),i,t,"fold overdraw");
                }
                if(sign<0) {
                    Pose b=get(i,t);
                    if(i>=30&&i<34)check(difference(p,b)==0,i,t,"winding");
                    else check(p.yaw==-b.yaw && p.roll==-b.roll && p.gazeX==-b.gazeX&&
                              p.tapLeft==b.tapRight && p.tapRight==b.tapLeft && p.dentX==-b.dentX,i,t,"mirror");
                }
                Pose unassisted=p;
                unassisted.orbPulse=unassisted.orbAngle=unassisted.orbRadius=0;
                peak=std::max(peak,difference(unassisted,{}));
                prev=p;
            }
        }
        check(peak>.51f,i,0,"reads without orb");
        for(int j=0;j<i;j++){
            float sum=0;
            for(int s=1;s<50;s++)sum+=difference(get(i,d*s/50),get(j,length(j)*s/50));
            check(sum>6,i,0,"duplicate");
        }
    }
    assert(SoloMoves::duration(true,-1)==0 && TrickMoves::duration(6)==0);
    std::printf("PASS 30 solo timelines and six special responses, %d poses at 240 Hz, mirrored, planted, distinct.\n",samples);
}
