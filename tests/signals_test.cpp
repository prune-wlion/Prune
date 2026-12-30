#include "signals.h"
#include "octopus.h"
#include "renderer.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

using namespace prune;
namespace {
constexpr float Pose::*fields[]={
    &Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::stretch,&Pose::gazeX,&Pose::gazeY,&Pose::bend,
    &Pose::eyeOpen,&Pose::eyeWide,&Pose::curl,&Pose::lift,&Pose::sway,&Pose::mouth,&Pose::tuck,
    &Pose::irritation,&Pose::lag,&Pose::tapLeft,&Pose::tapRight,&Pose::rub,&Pose::dab,
    &Pose::dent,&Pose::dentX,&Pose::dentY,&Pose::orbAngle,&Pose::orbRadius,&Pose::orbPulse
};
float difference(const Pose& a,const Pose& b){
    float d=0;
    for(auto f:fields){
        assert(std::isfinite(a.*f));
        d=std::max(d,std::abs(a.*f-b.*f));
    }
    return d;
}
void check(bool ok,int id,float u,const char* what){
    if(!ok){std::fprintf(stderr,"signal %d at %.4f failed %s\n",id,u,what);std::exit(1);}
}
Pose sample(int id,bool zy,float u,int side=1) {
    Pose p;
    auto orb=Orbit::at(2*u);
    signals::apply(id,zy,u,side,1,p,orb);
    return p;
}

void verify(){
    static_assert(signals::Count==100);
    unsigned count=0;
    std::set<std::string> names,goals;
    for(int id=0;id<signals::Count;++id){
        const auto& info=signals::info(id);
        assert(names.insert(info.name).second&&goals.insert(info.goal).second);
        assert(info.duration>1&&info.duration<=6);
        for(bool zy:{false,true}){
            Pose rest;
            rest.eyeOpen=.71f;rest.lift=.11f;rest.stretch=-.072f;rest.gazeX=.38f;
            for(float u:{-.1f,0.f,.5f,1.f,1.2f}){
                Pose p=rest;
                auto ball=Orbit::at(u);
                signals::apply(id,zy,u,-1,u==.5f?0:1,p,ball);
                check(difference(p,rest)==0&&ball.x==Orbit::at(u).x,id,u,"endpoint");
            }
            const int n=int(std::ceil(info.duration*240));
            float peak=0;
            Pose prev;
            for(int i=0;i<=n;++i){
                const float u=float(i)/n;
                auto p=sample(id,zy,u),m=sample(id,zy,u,-1);
                ++count;
                check(difference(p,prev)<.14f,id,u,"continuity");
                check(p.yaw==-m.yaw&&p.sway==-m.sway&&p.gazeX==-m.gazeX&&p.pitch==m.pitch
                    &&p.roll==-m.roll&&p.tapLeft==m.tapRight&&p.rub==-m.rub,id,u,"reflection");
                check(p.lift==0&&std::abs(p.sway)<=.0281f&&p.wallTurn==0,id,u,"support");
                check(p.eyeOpen>=.16f&&p.eyeOpen<=1.4f&&p.eyeWide>=.77f&&p.eyeWide<=1.30f,id,u,"eyelids");
                check(std::abs(p.gazeX)<=1&&std::abs(p.gazeY)<=1&&std::abs(p.curl)<=1,id,u,"gaze");
                check(p.stretch>=-.16f&&p.stretch<=.12f&&std::abs(p.bend)<=.065f,id,u,"strain");
                check(std::abs(p.orbRadius)<=.11f&&std::abs(p.orbPulse)<=.12f,id,u,"orb");
                if(zy){
                    check(std::abs(p.rub)<=1&&p.dab>=0&&p.dab<=1&&std::abs(p.tapLeft)<=1&&
                          std::abs(p.tapRight)<=1&&p.tuck<=.12f&&p.tuck>=0,id,u,"hem");
                    check(!p.rub||(!p.tapLeft&&!p.tapRight),id,u,"double fold");
                }
                prev=p;p.orbRadius=p.orbAngle=p.orbPulse=0;
                peak=std::max(peak,difference(p,{}));
            }
            check(peak>.49f,id,0,"visible without orbit");
            for(int j=0;j<id;++j){
                float total=0;
                for(int k=1;k<24;++k){
                    const float t=k/24.f;
                    total+=difference(sample(j,zy,t),sample(id,zy,t));
                }
                check(total>2.5f,id,j,"distinct timeline");
            }
        }
    }
    check(difference(sample(-1,0,.5f),{})==0&&difference(sample(100,1,.5f),{})==0,0,0,"range");
    std::printf("PASS %u paired-direction samples at 240 Hz, 100 distinct signals x 2 actors, continuous blend, gaze and grounded hem\n",count);
}

void checkSurfaces(){
    Mesh bean=makeOctopus(),eyes=makeEyes();
    auto checkMesh=[](const Mesh& m,int id,float t){
        for(auto& v:m.vertices){
            // The tiny dome on the plum eye uses a gradient normal. It is
            // normalized by the vertex shader after projection onto the face.
            float len=v.nx*v.nx+v.ny*v.ny+v.nz*v.nz;
            check(std::isfinite(v.x+v.y+v.z)&&
                  (v.eye==1?(len>.36f&&len<2.25f):std::abs(len-1)<.0001f),id,t,"normal");
        }
        for(size_t k=0;k<m.indices.size();k+=3){
            auto& a=m.vertices[m.indices[k]];
            auto& b=m.vertices[m.indices[k+1]];
            auto& c=m.vertices[m.indices[k+2]];
            float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
            float u=c.x-a.x,v=c.y-a.y,w=c.z-a.z;
            check((y*w-z*v)*a.nx+(z*u-x*w)*a.ny+(x*v-y*u)*a.nz>0,id,t,"inverted surface");
        }
    };
    for(int id=0;id<signals::Count;++id)for(int side:{-1,1})for(int k=1;k<=9;++k){
        const float t=k*.1f;
        shapeOctopus(bean,sample(id,true,t,side),t*signals::info(id).duration,.35f);
        shapeEyes(eyes,sample(id,false,t,side));
        checkMesh(bean,id,t);checkMesh(eyes,id,t);
    }
    std::puts("PASS 1800 mirrored poses on each of native zy and plum eyes, valid normals and positive triangle orientation");
}

// Optional native renderer audit. Laid out in increasing ID order, twenty
// actions per sheet. In each row Prune and zy each play six successive frames.
void render(){
    checkSurfaces();
    Renderer g;
    g.init();
    int frames=0;
    for(int size:{32,48,64,96}){
        const int cell=2*size,row=size*3/2,w=cell*12,h=row*20;
        std::vector<unsigned char> rgb(w*h*3);
        float minimum=1;
        for(int id=0;id<signals::Count;++id){
            int changed[2]={};
            for(int actor=0;actor<=1;++actor)for(int k=0;k<6;++k){
                float t=.15f+.13f*k;
                auto orb=Orbit::at(t*3+.3f);
                Pose p{};
                const Frame& rest=actor?g.octopus(p,size,t*signals::info(id).duration,.35f):g.render(p,size,true,orb);
                std::vector<uint32_t> reference(rest.pixels,rest.pixels+rest.width*rest.height);
                signals::apply(id,actor,t,actor?-1:1,1,p,orb);
                if(!actor)p.lift-=g.floorGap(p);
                const Frame& f=actor?g.octopus(p,size,t*signals::info(id).duration,.35f):g.render(p,size,true,orb);
                ++frames;
                int ink=0,bottom=-1;
                for(int j=0;j<f.height;++j)for(int i=0;i<f.width;++i){
                    const int n=j*f.width+i;
                    for(int shift:{0,8,16,24}) {
                        int a=(reference[n]>>shift)&255,b=(f.pixels[n]>>shift)&255;
                        if(std::abs(a-b)>24){++changed[actor];break;}
                    }
                    if(f.alpha(i,j)<64)continue;
                    check(i>0&&j>0&&i+1<f.width&&j+1<f.height,id,t,"clipped");
                    ++ink;bottom=std::max(bottom,j-f.cy);
                }
                check(ink>size*size*.45f&&std::abs(bottom-size/2)<=2,id,t,"coverage");
                for(int y=0;y<row;++y)for(int x=0;x<cell;++x){
                    const int xx=x-cell/2+f.cx,yy=y-size*7/8+f.cy;
                    const int a=f.alpha(xx,yy);
                    const auto color=a?f.pixels[yy*f.width+xx]:0;
                    int d=((id%20*row+y)*w+(actor*6+k)*cell+x)*3;
                    for(int n=0;n<3;++n){
                        int paper=(id%2?243:252)-2*(n==1);
                        rgb[d+n]=((color>>(16-8*n))&255)+(255-a)*paper/255;
                    }
                }
            }
            const float contrast=std::min(changed[0],changed[1])/(6.f*size*size);
            minimum=std::min(minimum,contrast);
            check(contrast>.028f,id,0,"too few changed pixels");
            if(id%20==19){
                char path[100];
                std::snprintf(path,sizeof path,"build/signals-%d-%d.ppm",size,id/20);
                FILE* file=std::fopen(path,"wb");assert(file);
                std::fprintf(file,"P6\n%d %d\n255\n",w,h);
                assert(std::fwrite(rgb.data(),1,rgb.size(),file)==rgb.size());std::fclose(file);
            }
        }
        std::printf("PASS %d px minimum mean changed area %.2f%% of H x H (channel delta >24, 6 frames)\n",size,100*minimum);
    }
    std::printf("PASS %d native offscreen renders at 32, 48, 64, 96 px, coverage and edges\n",frames);
}
}
int main(int argc,char** argv){
    verify();
    if(argc==2&&std::string(argv[1])=="--render")render();
}
