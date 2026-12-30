#include "../src/pair_moves.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
using prune::PairMoves;
using prune::Pose;
int id=0;
float t=0;
bool little=false;
#define CHECK(a) do { if(!(a)) { \
    std::fprintf(stderr,"Pair %d, zy=%d, t=%.4f: %s\n",id,little,t,#a); \
    std::exit(1); \
} } while(false)
constexpr auto fields={&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::stretch,&Pose::lift,
                       &Pose::sway,&Pose::bend,&Pose::eyeOpen,&Pose::eyeWide,&Pose::gazeX,
                       &Pose::gazeY,&Pose::curl,&Pose::lag,&Pose::mouth,&Pose::irritation,
                       &Pose::tapLeft,&Pose::tapRight,&Pose::orbAngle,&Pose::orbRadius,&Pose::orbPulse};

Pose sample(int scene,bool zy,float seconds,float ratio=1.f) {
    return PairMoves::sample(zy,scene,seconds,1,.27f,ratio);
}
void stationary(Pose p) {
    for(auto f:fields)CHECK(p.*f==Pose{}.*f);
}
void sweep(float gap,float ratio) {
    Pose last;
    const float end=PairMoves::duration(id);
    CHECK(end>=3 && end<=6);
    stationary(sample(id,little,0));
    stationary(sample(id,little,end));
    stationary(sample(id,little,-.1f));
    stationary(sample(id,little,end+.25f));
    stationary(sample(id,little,std::numeric_limits<float>::quiet_NaN()));
    float travel=0;
    for(int i=0;i<=int(end*240)+1;++i) {
        t=i/240.f;
        const Pose p=PairMoves::sample(little,id,t,1,gap,ratio);
        const Pose mirrored=PairMoves::sample(little,id,t,-1,gap,ratio);
        for(auto f:fields) {
            CHECK(std::isfinite(p.*f));
            CHECK(std::abs(p.*f-last.*f)<.115f);
            const bool flip=f==&Pose::yaw||f==&Pose::roll||f==&Pose::bend||f==&Pose::gazeX||f==&Pose::orbAngle;
            auto g=f==&Pose::tapLeft?&Pose::tapRight:f==&Pose::tapRight?&Pose::tapLeft:f;
            CHECK(mirrored.*g==(flip?-(p.*f):p.*f));
        }
        CHECK(p.sway==0 && p.lift>=0 && p.lift<=.20f);
        CHECK(std::abs(p.yaw)<=(little?.70f:3.15f));
        CHECK(std::abs(p.roll)<=(little?.14f:.64f));
        CHECK(std::abs(p.bend)<=.068f);
        CHECK(p.stretch>=-.17f && p.stretch<=.12f);
        CHECK(p.eyeOpen>=.15f && p.eyeOpen<=1.42f && p.eyeWide>=.76f && p.eyeWide<=1.3f);
        CHECK(std::abs(p.gazeX)<=1 && std::abs(p.gazeY)<=1 && std::abs(p.curl)<=1);
        CHECK(p.mouth>=0 && p.mouth<=1 && std::abs(p.lag)<=1);
        CHECK(std::abs(p.tapLeft)<=1 && std::abs(p.tapRight)<=1);
        CHECK(std::abs(p.orbRadius)<=.15f && std::abs(p.orbPulse)<=.125f);
        if (little)CHECK(p.lift==0 && p.orbRadius==0 && p.orbPulse==0 && p.orbAngle==0);
        else CHECK(p.mouth==0 && p.tapLeft==0 && p.tapRight==0);
        travel+=std::abs(p.stretch-last.stretch)+std::abs(p.yaw-last.yaw)+std::abs(p.roll-last.roll);
        last=p;
    }
    CHECK(travel>1.2f);
}
void story() {
    CHECK(sample(0,true,1.30f).mouth>.85f && sample(0,false,3.27f).curl<-.91f);
    CHECK(sample(1,false,1.71f).stretch<-.12f && sample(1,true,3.30f).stretch<-.12f);
    CHECK(sample(2,false,.6f).stretch<0 && sample(2,false,2.0f).stretch>.1f);
    CHECK(sample(3,true,1.1f).tapRight>.9f && sample(3,true,1.97f).tapLeft>.9f);
    CHECK(sample(4,false,1.5f).yaw>0 && sample(4,true,1.5f).yaw<0);
    CHECK(sample(4,false,2.6f).yaw<0 && sample(4,true,2.6f).yaw>0);
    for(float u:{.2f,.45f,.7f,.92f}) {
        Pose forward=sample(5,false,.36f+1.67f*u),reverse=sample(5,false,2.35f+1.23f*(1-u));
        for(auto f:fields) CHECK(std::abs(forward.*f-reverse.*f)<.0001f);
    }
    CHECK(sample(6,true,1.23f).roll*sample(6,false,1.23f).roll<0);
    CHECK(sample(7,true,4.06f).tapLeft>.95f && sample(7,true,4.06f).tapRight>.95f);
    CHECK(sample(8,true,.64f).stretch<-.13f && sample(8,false,.64f).lift>.12f);
    CHECK(sample(9,true,2.50f).mouth>.76f && sample(9,false,1.33f).curl<-.9f);
    for(bool zy:{false,true})
        CHECK(sample(10,zy,3.56f,.42f).stretch<-.15f && sample(10,zy,3.56f,2.38f).stretch>.05f);
    CHECK(sample(11,true,2.7f).stretch<-.14f && sample(11,false,2.7f).stretch>.1f);
    CHECK(sample(12,true,1.17f).curl>.76f && sample(12,false,4.48f).stretch<-.13f);
    CHECK(sample(13,true,1.40f).tapRight<-.5f && sample(13,false,3.49f).pitch<-.26f);
    CHECK(sample(14,false,1.96f).yaw< -2 && sample(14,true,1.96f).curl<-.9f);
    constexpr const char* codes[]={"PZZP","ZPPZ","PPZZ","ZZPP"};
    for(id=15;id<19;++id) for(int k=0;k<4;++k) {
        const bool zy=codes[id-15][k]=='Z';
        t=.46f+.48f*k;
        CHECK(sample(id,zy,t).stretch<-.12f && sample(id,!zy,t).stretch>=0);
    }
    CHECK(sample(15,false,2.69f).lift>.18f);
    CHECK(sample(16,true,3.22f).tapLeft>.98f && sample(16,true,3.22f).tapRight>.98f);
    CHECK(sample(17,true,2.94f).tapRight>.96f && sample(17,true,3.34f).tapLeft>.96f);
    CHECK(sample(18,false,3.1f).yaw>3.f);
}
}
int main() {
    static_assert(PairMoves::count==19);
    for(id=0;id<PairMoves::count;++id) for(bool zy:{false,true}) {
        little=zy;
        for(float ratio:{.125f,.63f,.82f,1.f,1.24f,1.73f,8.f})
            for(float gap:{0.f,.12f,.32f,1.4f}) sweep(gap,ratio);
    }
    for(int invalid:{-1,19}) {
        CHECK(PairMoves::duration(invalid)==0);
        stationary(sample(invalid,true,.87f));
    }
    story();
    std::puts("PASS: 15 spontaneous duets + 4 click codes, 7 size ratios, 4 gaps, mirrored feet, 240 Hz continuity and story cues.");
}
