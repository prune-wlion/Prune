#include "../src/secret_pair.h"
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
using prune::Pose;
using prune::secretPair;
int scene=0;
bool zy=false;
float when=0;
#define CHECK(test) do { if(!(test)) { \
    std::fprintf(stderr,"Scene %d, zy=%d, t=%.4f: %s\n",scene,zy,when,#test); \
    std::exit(1); \
} } while(false)
constexpr auto fields={&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::stretch,&Pose::lift,
                       &Pose::sway,&Pose::bend,&Pose::eyeOpen,&Pose::eyeWide,&Pose::gazeX,
                       &Pose::gazeY,&Pose::dent,&Pose::dentX,&Pose::dentY,&Pose::curl,
                       &Pose::lag,&Pose::tuck};
Pose sample(float t,bool little,int dir=1) {
    Pose p;
    secretPair(scene,t,little,dir,p);
    return p;
}
void envelope() {
    Pose idle;
    idle.roll=.04f;idle.pitch=-.09f;idle.eyeOpen=.7f;idle.gazeX=-.12f;
    idle.dent=.12f;idle.dentX=.4f;idle.dentY=-.6f;idle.tuck=.10f;
    for(float t:{-1.f,0.f,5.5f,7.f,std::numeric_limits<float>::quiet_NaN()}) {
        Pose p=idle;
        secretPair(scene,t,zy,-1,p);
        for(auto f:fields) CHECK(p.*f==idle.*f);
    }
    for(float t:{.001f,5.499f}) {
        Pose p=idle;
        secretPair(scene,t,zy,1,p);
        for(auto f:fields) CHECK(std::abs(p.*f-idle.*f)<.0001f);
    }
    for(int id:{-1,5,14}) {
        Pose p=idle;
        secretPair(id,2.4f,zy,-1,p);
        for(auto f:fields) CHECK(p.*f==idle.*f);
    }
    secretPair(scene,2.4f,zy,1,idle);
    CHECK(idle.dent==.12f && idle.dentX==.4f && idle.dentY==-.6f && idle.tuck==.10f);
}
void limits() {
    Pose last;
    for(int i=0;i<=5500;++i) {
        when=i*.001f;
        auto p=sample(when,zy),other=sample(when,zy,-1);
        for(auto f:fields) {
            CHECK(std::isfinite(p.*f));
            CHECK(std::abs(p.*f-last.*f)<.025f);
            bool flip=f==&Pose::roll||f==&Pose::yaw||f==&Pose::gazeX||
                      f==&Pose::sway||f==&Pose::bend;
            CHECK(other.*f==(flip?-(p.*f):p.*f));
        }
        last=p;
        CHECK(std::abs(p.sway)<=.12f && p.lift>=0 && p.lift<=.21f);
        CHECK(!zy || (p.lift==0 && p.sway==0));
        CHECK(std::abs(p.yaw)<=.70f && std::abs(p.bend)<=.068f);
        CHECK(std::abs(p.roll)<=(zy?.14f:.81f));
        CHECK(p.pitch>=(zy?-.17f:-.62f) && p.pitch<=.19f);
        CHECK(p.stretch>=-.17f && p.stretch<=.12f);
        CHECK(p.eyeOpen>=.15f && p.eyeOpen<=1.5f && p.eyeWide>=.76f && p.eyeWide<=1.3f);
        CHECK(std::abs(p.gazeX)<=1 && std::abs(p.gazeY)<=1 && std::abs(p.curl)<=1);
        CHECK(std::abs(p.lag)<=1);
    }
}
void choreography() {
    scene=0;
    CHECK(sample(1.5f,false).eyeOpen>.5f && sample(1.5f,true).eyeOpen<.25f);
    CHECK(sample(2.4f,true).eyeOpen>.5f && sample(2.4f,false).eyeOpen<.25f);
    for(bool little:{true,false}) CHECK(sample(3.8f,little).eyeOpen>1.2f);
    scene=1;
    for(float t:{2.86f,3.22f})
        CHECK(sample(t,true).eyeOpen<.21f && sample(t,false).eyeOpen>1.1f);
    CHECK(sample(3.04f,true).eyeOpen>1 && sample(3.9f,false).curl<-.8f);
    scene=2;
    int steps=0;
    bool raised=false;
    for(int i=0;i<550;++i) {
        auto p=sample(i*.01f,false);
        if(p.lift>.06f&&!raised)++steps;
        raised=p.lift>.06f;
    }
    CHECK(steps==7 && sample(.8f,true).stretch<-.10f);
    scene=3;
    CHECK(sample(1,true).stretch<-.12f && sample(1,false).yaw>.55f);
    CHECK(sample(2.4f,false).pitch<-.44f && sample(2.4f,true).yaw>.55f);
    for(bool little:{true,false})CHECK(sample(4.3f,little).stretch<-.12f);
    scene=4;
    CHECK(sample(2.7f,false).lift>.16f && sample(2.7f,false).roll>.75f);
    CHECK(sample(2.7f,true).gazeY>.9f && sample(4.22f,false).stretch<-.16f);
    CHECK(sample(4.4f,true).stretch<-.13f);
}
}

int main() {
    for(scene=0;scene<5;++scene)
        for(bool little:{false,true}) {zy=little;envelope();limits();}
    choreography();
    std::puts("PASS: five paired scenes, both directions, grounded zy, smooth endpoints and timing.");
}
