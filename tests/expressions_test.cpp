#ifdef NDEBUG
#error "Assertions required"
#endif
#include "expression_score.h"
#include "life.h"
#include "model.h"
#include "octopus.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <set>
using namespace prune;
using namespace prune::faces;
int main(){
    auto fruit=makeEyes(),zy=makeOctopus();
    float largest=0,minGap=1;
    int samples=0,meshes=0;
    for(int z:{0,1}){
        std::set<std::string> names,phrases;
        for(int i=0;i<count;++i){
            const auto& s=score(z,i);
            assert(names.insert(s.name).second);
            assert(phrases.insert(s.eyes).second);
            assert(std::strlen(s.eyes)==6);
            for(int side:{1,-1})for(int phase=0;phase<16;++phase){
                float start=phase*6.283185f/16;
                Take take{i,side,0,1,start};
                auto prev=Orbit::at(start);
                for(int k=0;k<=240;++k){
                    Pose p;
                    take.age=k*s.seconds/240;
                    auto o=Orbit::at(start+take.age*.72f);
                    auto rig=take.apply(z,p,o);
                    assert(rig.weight>=0&&rig.weight<=1);
                    assert(std::isfinite(p.bend)&&std::abs(p.stretch)<.23f);
                    if(k==0||k==240)assert(rig.weight<.0001f&&std::abs(p.roll)<.0001f);
                    if(!z)largest=std::max(largest,std::hypot(o.x-prev.x,o.y-prev.y,o.z-prev.z));
                    prev=o;
                    if(!phase&&k%24==0){
                        if(z)shapeOctopus(zy,p,take.age,.1f,0,0,rig);
                        else shapeEyes(fruit,p,rig);
                        for(const auto& v:(z?zy:fruit).vertices){
                            assert(std::isfinite(v.x+v.y+v.z+v.nx+v.ny+v.nz));
                        }
                        ++meshes;
                    }
                    auto tiny=rig;
                    tiny.fit(32,p);
                    for(const Lid& eye:tiny.eye)
                        assert(eye.h*5.12f*(1+p.stretch)>=1.49f);
                    float a=0,b=0,y=0;
                    rig.deform(z,0,1,0,p,a,y);
                    rig.deform(z,1,-1,0,p,b,y);
                    if(rig.weight>.99f)minGap=std::min(minGap,b-a);
                    ++samples;
                }
            }
        }
    }
    std::printf("samples=%d, native meshes=%d, largest hand step=%.5f, minimum open eye gap=%.5f\n",
        samples,meshes,largest,minGap);std::fflush(stdout);
    assert(minGap>.06f&&largest<.155f);
    life::Life sim(12397);
    faces::Actor pair[2];unsigned long long seen[2]{};
    for(int k=0;k<86400*10;++k){
        sim.now=k*.1;
        for(int i:{0,1}){
            auto& p=pair[i];
            bool free=(k/320)%4!=2;
            auto before=sim.m[i].random;
            p.tick(.1f,i,sim,free,i?-1:1,(k/500)%3,(k/500)%7==0,0,k/36000,&pair[1-i]);
            if(p.take.active()){
                assert(p.take.id<count);
                seen[i]|=1ull<<p.take.id;
            }
            if(!free&&k%320>=3)assert(!p.take.active());
            assert(before==sim.m[i].random);
        }
    }
    for(int i:{0,1}){
        std::printf("selector[%d] samples chosen=%u, mask=%llx\n",i,pair[i].draws,seen[i]);
        assert(seen[i]==(1ull<<count)-1);
    }
    int shift=0;
    for(int k=1;k<=200;++k){
        life::Life l(k);
        faces::Actor a,b;
        a.tick(1,false,l,true,1,false,false,0,12);
        l.remember(0,"被捉弄",1,-.16f);
        b.tick(1,false,l,true,1,false,false,0,12);
        shift+=(b.family==Protest)-(a.family==Protest);
    }
    assert(shift>50);
    std::printf("recent prank increased protest choices by %d/200 matched seeds\n",shift);
}
