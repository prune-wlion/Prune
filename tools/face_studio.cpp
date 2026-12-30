// Runs the same GPU mesh and morphs as the desktop. Output opaque BGR24.
#include "renderer.h"
#include "expression_score.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <vector>
using namespace prune;
struct Canvas{
    int w,h;
    std::vector<unsigned char> pixels;
    Canvas(int w,int h):w(w),h(h),pixels(3*w*h){}
    void paper(){
        for(int i=0;i<w*h;++i){
            float v=float(i/w)/h;
            pixels[i*3]=245-8*v;pixels[i*3+1]=247-16*v;pixels[i*3+2]=251-12*v;
        }
    }
    void pet(Renderer& gpu,bool little,int id,float t,int x,int y,int size){
        float age=faces::score(little,id).seconds*t;
        Pose p;OrbPoint orb=Orbit::at(.22f+age*.72f);
        faces::Take take{id,1,age,1,.22f};
        auto rig=take.apply(little,p,orb);
        gpu.eyelids(little,rig);
        if(!little)p.lift-=gpu.floorGap(p);
        const auto& f=little?gpu.octopus(p,size,age,.24f):gpu.render(p,size,true,orb);
        for(int j=0;j<f.height;++j)for(int i=0;i<f.width;++i){
            int u=x+i-f.cx,v=y+j-f.cy;
            if(u<0||u>=w||v<0||v>=h)continue;
            auto src=f.pixels[j*f.width+i];
            for(int c=0;c<3;++c){
                auto& b=pixels[(v*w+u)*3+c];
                b=std::min(255u,((src>>(8*c))&255)+b*(255-(src>>24))/255);
            }
        }
    }
    void write(FILE* out){std::fwrite(pixels.data(),1,pixels.size(),out);}
};
int main(int argc,char** argv){
    Renderer gpu;gpu.init();
    if(argc==1){
        for(int z:{0,1}){
            Canvas sheet(1320,620);sheet.paper();
            FILE* f=std::fopen(z?"build/face7/zy.bgr":"build/face7/prune.bgr","wb");
            for(int i=0;i<50;++i)sheet.pet(gpu,z,i,.48f,66+132*(i%10),67+124*(i/10),z?70:78);
            sheet.write(f);std::fclose(f);
        }
        return 0;
    }
    if(std::strcmp(argv[1],"--small")==0){
        Canvas rows(900,1000);rows.paper();
        for(int z:{0,1})for(int i=0;i<50;++i){
            rows.pet(gpu,z,i,.42f,45+90*(i%10),26+100*(i/10+5*z),32);
            rows.pet(gpu,z,i,.73f,45+90*(i%10),75+100*(i/10+5*z),32);
        }
        auto f=std::fopen("build/face7/compact.bgr","wb");
        if(!f)return 1;
        rows.write(f);std::fclose(f);
        return 0;
    }
    Canvas movie(960,424);
    FILE* f=std::fopen(argv[1],"wb");
    for(int page=0;page<10;++page){
        float length=0;
        for(int i=0;i<5;++i)for(int z:{0,1})length=std::max(length,faces::score(z,page*5+i).seconds);
        for(int frame=0;frame<int((length+.28f)*30);++frame){
            movie.paper();
            for(int i=0;i<5;++i)for(int z:{0,1}){
                int id=page*5+i;
                float u=(frame/30.f-.1f)/faces::score(z,id).seconds;
                movie.pet(gpu,z,id,std::clamp(u,0.f,1.f),96+i*192,z?302:126,z?100:116);
            }
            movie.write(f);
        }
    }
    std::fclose(f);
}
