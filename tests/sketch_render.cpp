// Offscreen. Actual model deformation, lighting and shared depth buffer.
#include "sketch.h"
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <cstdlib>
#include <cassert>
#if CAST==0
#include "sketch_plum.h"
namespace cast=prune::sketch::plum;
#elif CAST==1
#include "sketch_bean.h"
namespace cast=prune::sketch::bean;
#else
#include "sketch_duo.h"
namespace cast=prune::sketch::duo;
#endif
using namespace prune;
int main(int argc,char** argv){
    _setmode(_fileno(stdout),_O_BINARY);
    int round=argc>1?std::atoi(argv[1]):1;
    const int side=argc>2?std::atoi(argv[2]):1;
    const int S=round?64:132,H=round?148:288,W=round?(CAST==2?280:184):(CAST==2?572:384);
    int floor=H-(round?11:16),gap=std::lround(S*1.57),zh=CAST==2?std::lround(.825*S):S;
    int x=W/2-side*(CAST==2?gap/2:S/5),z=CAST==2?x+side*gap:x;
    Renderer fruit,bean,object;fruit.init();bean.share(fruit);object.share(fruit);
    std::vector<unsigned> image(W*H);
    auto lay=[&](const Frame& f,int px,int py){
        int ox=px-f.cx,oy=py-f.cy;
        for(int j=std::max(0,-oy);j<std::min(f.height,H-oy);++j){
            for(int i=std::max(0,-ox);i<std::min(f.width,W-ox);++i){
                auto src=(const unsigned char*)(f.pixels+j*f.width+i);
                if(!src[3])continue;
                auto dest=(unsigned char*)(&image[(j+oy)*W+i+ox]);
                for(int k=0;k<3;++k)dest[k]=std::min(255,src[k]+(dest[k]*(255-src[3])+127)/255);
            }
        }
    };
    sketch::Stage s;
    const int frames=round?5:CAST==2?168:144;
    for(int n=round?(round-1)*10:0;n<(round?round*10:50);n++){
        for(int j=0;j<frames;j++){
            const float u=round?.15f+.175f*j:float(j)/frames,k=100.f/S;
            std::fill(image.begin(),image.end(),0xfffaf7f3);
            std::fill(image.begin()+W*floor,image.end(),0xffeee8eb);
            s.reset(n,u,gap*k,zh*k);cast::act(s);
            auto hand=Orbit::at(n*.67f+3.5f*u);
            s.finish(side,hand);
            s.p.lift-=fruit.floorGap(s.p);
            Blocker a{&fruit,&s.p,float(x),float(floor-S/2),float(S),false,true,hand};
            Blocker b{&bean,&s.z,float(z),float(floor-zh/2),float(zh),true,false,{}};
            if(CAST!=1)lay(fruit.render(s.p,S,true,hand),x,floor-S/2);
            if(CAST!=0)lay(bean.octopus(s.z,zh,u*5,.04f),z,floor-zh/2);
            if(!s.m.indices.empty()){
                for(auto& v:s.m.vertices){
                    v.p.x+=(W*.5f+side*(x-W*.5f))*k;
                    v.p.y+=floor*k;
                }
                lay(object.sculpted(s.m,W,H,k*W,k*H,side,CAST==1?nullptr:&a,CAST==0?nullptr:&b,k*floor),W/2,H/2);
            }
            if(std::fwrite(image.data(),4,image.size(),stdout)!=image.size())return 1;
        }
    }
}
