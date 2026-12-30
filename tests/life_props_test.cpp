#include "life_props.h"
#include "renderer.h"
#include <windows.h>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <set>
#include <string>
#include <vector>

namespace {
using namespace prune;
using namespace prune::sculpt;
using Solid=prune::sculpt::Mesh;

// Exact D3D renders with 100, 22 and 16 px nominal object diameters.
// No desktop or test instance is required. Leave the proof in build/.
void gallery(const char* file,float phase) {
    constexpr int tileW=144,tileH=164,columns=7,w=tileW*columns,h=tileH*3;
    std::vector<uint32_t> pixels(w*h,0xfff7f3f0);
    Renderer renderer;
    renderer.init();
    Solid m;
    for(int i=0;i<=lifePropCount;++i){
        sculptLifeProp(m,i,12*phase,phase);
        for(auto& v:m.vertices)v.p=v.p+V{64,64,0};
        const int left=tileW*(i%columns),top=tileH*(i/columns);
        for(const int s:{128,28,20}){
            const Frame& f=renderer.sculpted(m,s,s,128,128,s==20?-1:1);
            const int x0=left+(s==128?8:s==28?34:90),y0=top+(s==128?2:s==28?130:134);
            int cover=0;
            for(int y=0;y<s;y++)for(int x=0;x<s;x++) {
                const unsigned pixel=f.pixels[y*s+x],a=pixel>>24;
                if(x==0||x==s-1||y==0||y==s-1)assert(a==0);
                if(a)++cover;
                auto& dst=pixels[(y0+y)*w+x0+x];
                dst=pixel+(((dst&255)*(255-a)+127)/255)+
                    (((((dst>>8)&255)*(255-a)+127)/255)<<8)+
                    (((((dst>>16)&255)*(255-a)+127)/255)<<16);
            }
            assert(cover>s*s/11);
        }
    }
    BITMAPFILEHEADER head{};
    BITMAPINFOHEADER info{};
    head.bfType=0x4d42;head.bfOffBits=sizeof(head)+sizeof(info);
    head.bfSize=head.bfOffBits+pixels.size()*4;
    info.biSize=sizeof(info);info.biWidth=w;info.biHeight=-h;
    info.biPlanes=1;info.biBitCount=32;info.biCompression=BI_RGB;
    FILE* fp=std::fopen(file,"wb");
    assert(fp);
    std::fwrite(&head,sizeof(head),1,fp);
    std::fwrite(&info,sizeof(info),1,fp);
    std::fwrite(pixels.data(),4,pixels.size(),fp);
    std::fclose(fp);
}

void inspect() {
    std::set<std::string> names;
    Solid m;
    for(int id=0;id<=lifePropCount;++id) {
        assert(names.insert(propName(id)).second);
        float extent=0,volume=0,movement=0,supportError=0,gripError=0;
        std::vector<unsigned> topology;
        V previous{};
        for(int frame=0;frame<=120;frame++) {
            const float u=frame/120.f;
            sculptLifeProp(m,id,4.3f*u,u);
            assert(!m.vertices.empty()&&m.vertices.size()<7000);
            assert(m.indices.size()%3==0&&!m.indices.empty());
            if(!frame)topology=m.indices;
            assert(m.indices==topology);
            float low=200,high=-200;
            V moment{};
            const auto contact=lifePropContact(id,4.3f*u,u);
            float ground=-1e4f,gripDistance=1e4f;
            float scale=1;
            for(const auto& v:m.vertices){
                ground=std::max(ground,v.p.y);
                gripDistance=std::min(gripDistance,length(v.p-contact.grip));
                assert(std::isfinite(v.p.x)&&std::isfinite(v.p.y)&&std::isfinite(v.p.z));
                assert(std::abs(length(v.n)-1)<.0002f);
                assert(v.mat.alpha==1&&v.mat.finish>=Matte&&v.mat.finish<=Plush);
                assert((id==lifePropCount)==(v.mat.finish==Lime));
                extent=std::max({extent,std::abs(v.p.x),std::abs(v.p.y)});
                high=std::max(high,v.p.z);low=std::min(low,v.p.z);
                moment=moment+v.p*scale;
                scale+=1;
            }
            volume=std::max(volume,high-low);
            supportError=std::max(supportError,std::abs(ground-contact.bottom.y));
            gripError=std::max(gripError,gripDistance);
            if(frame)movement+=length(previous-moment);
            previous=moment;
            for(size_t j=0;j<m.indices.size();j+=3){
                for(int k=0;k<3;k++)assert(m.indices[j+k]<m.vertices.size());
                auto a=m.vertices[m.indices[j]].p;
                auto b=m.vertices[m.indices[j+1]].p;
                auto c=m.vertices[m.indices[j+2]].p;
                assert(length(cross(b-a,c-a))>1e-8f);
            }
        }
        std::printf("id %02d: %zu vertices, radius %.2f, depth %.2f, floor err %.3f, grip distance %.2f\n",id,m.vertices.size(),extent,volume,supportError,gripError);
        std::fflush(stdout);
        assert(extent<63&&extent>34&&volume>10);
        assert(supportError<.002f&&gripError<.002f);
        if(id!=lifePropCount)assert(movement>2.f);
        // Continuity across an action boundary at the same elapsed time.
        sculptLifeProp(m,id,6.75f,0);
        auto before=m.vertices;
        sculptLifeProp(m,id,6.75f,1);
        for(size_t k=0;k<m.vertices.size();++k)
            assert(length(before[k].p-m.vertices[k].p)<.0001f);
        // A second sweep freezes the age. Every toy must have its own
        // response to actual use, even when its independent clock is held.
        float response=0;
        for(float phase:{.505f,.55f,.65f,.735f}){
            sculptLifeProp(m,id,6.75f,phase);
            assert(before.size()==m.vertices.size());
            for(size_t k=0;k<m.vertices.size();++k)
                response=std::max(response,length(before[k].p-m.vertices[k].p));
        }
        assert(id==lifePropCount?response==0.f:response>.5f);
    }
    for(int id:{-1,lifePropCount+1}){
        sculptLifeProp(m,id,1,.4f);
        assert(m.vertices.empty()&&m.indices.empty()&&!*propName(id));
    }
}
}

int main(int argc,char** argv){
    inspect();
    if(argc>1&&std::strcmp("--matter",argv[1])==0){
        gallery("verification/matter/objects/rest.bmp",.23f);
        gallery("verification/matter/objects/contact.bmp",.51f);
        gallery("verification/matter/objects/impulse.bmp",.557f);
        gallery("verification/matter/objects/response.bmp",.68f);
    }
    if(argc>1&&std::strcmp("--gallery",argv[1])==0){
        gallery("build/life-props.bmp",.23f);
        gallery("build/life-props-contact.bmp",.50f);
    }
    std::puts("PASS: 20 toys + original orb, 2541 poses, grip and floor contacts, fixed topology, phase response and clear margins.");
}
