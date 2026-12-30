// Continuous integration fixture. Test-only coordinates serve as independent
// ground truth at placement / comparison time. No input injection or desktop.
#include "contrast_edges.h"
#include "interior_terrain.h"
#include "playground.h"
#include "renderer.h"
#include <chrono>
#include <cstdio>
#include <io.h>
#include <string>
#include <fcntl.h>
using namespace prune;
using namespace prune::terrain;
int main(int argc,char** argv){
    bool film=false,race=false,seams=false;
    for(int i=1;i<argc;++i){
        film|=std::string(argv[i])=="--film";
        race|=std::string(argv[i])=="--race";
        seams|=std::string(argv[i])=="--seams";
    }
    Renderer gpu;
    if(film){_setmode(_fileno(stdout),_O_BINARY);gpu.init();}
    _setmode(_fileno(stdin),_O_BINARY);
    int input[8];
    if(fread(input,sizeof input,1,stdin)!=1)return 1;
    const int w=input[0],h=input[1],dpi=input[2];
    if(w<200||w>6400||h<200||h>4800||dpi<72||dpi>300)return 2;
    BITMAPINFO bi{};
    auto& b=bi.bmiHeader;
    b.biSize=sizeof b;b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
    HDC dc=CreateCompatibleDC(nullptr);void* bits{};
    auto bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
    auto old=SelectObject(dc,bitmap);if(!old||!bits)return 3;
    Box client{0,0,w,h};
    std::vector<Box> cover;
    std::uint64_t serial=1;
    InteriorTracks tracks;
    InteriorFrame prev;
    Graph graph;
    Ride riders[2]{Ride(false),Ride(true)};
    Placement body[2];
    int n=0,lastTop=input[4];
    do{
        if(fread(bits,4,w*h,stdin)!=std::size_t(w*h))return 4;
        const auto start=std::chrono::steady_clock::now();
        contrast::Occlusion cut{GetForegroundWindow(),client,true,false,cover,cover};
        contrast::Outlines geometry;
        std::vector<contrast::Boundary> lines,walls;
        std::vector<contrast::Card> cards;
        InteriorFrame f;f.client=client;
        f.watch=tracks.watch(riders[0].foot.owner,riders[1].foot.owner);
        if(!contrast::sweep(dc,cut,dpi,false,lines,geometry))return 5;
        // A browser may present another compositor frame between two
        // separate StretchBlts. Displace only the second (wall) pass.
        const int skew=race&&n%4!=0?std::clamp((lastTop-input[4])*2/3,-44,44):0;
        lastTop=input[4];
        bool fast=n%3&&contrast::followRows(geometry.horizontal,prev,dpi,cards,walls);
        if(fast)lines.insert(lines.end(),walls.begin(),walls.end());
        else{
            SetWindowOrgEx(dc,0,skew,nullptr);
            if(!contrast::sweep(dc,cut,dpi,true,lines,geometry))return 6;
            SetWindowOrgEx(dc,0,0,nullptr);
        }
        contrast::append(lines,f,dpi,geometry,0,0,fast?&cards:nullptr);
        if(!film)SecureZeroMemory(bits,w*h*4);
        f.sampledMs=1000+25*n;
        if(!n)tracks.accept(f,dpi,serial);
        tracks.acceptMotion(f,dpi,serial);
        if(race&&n%5==2){
            auto mixed=f;
            mixed.parts.push_back({44,InteriorKind::Toolbar,{0,0,w,64},true,{}});
            tracks.accept(mixed,dpi,serial,true);
        }
        prev=std::move(f);
        Snapshot s{{{client,client,{},dpi}},{}};
        tracks.append(s.windows,88,client);s.windows.push_back({88,98,client,L"fixture"});
        Graph last=std::move(graph);graph.build(s);
        cover.clear();
        std::printf("%d %d",n,int(fast));
        for(int i=0;i<2;++i){
            const int anchor=input[3+2*i],top=input[4+2*i];
            auto& r=riders[i];auto& p=body[i];
            int found=-1;
            for(int k=0;k<int(graph.surfaces.size());k++){
                const auto& edge=graph.surfaces[k];
                if(edge.interior==(seams?Interior::Divider:Interior::Card)&&edge.kind==Kind::Shelf&&edge.a.x<anchor&&
                   edge.b.x>anchor&&std::abs(edge.a.y-top)<=3){found=k;break;}
            }
            if(!n){
                p.crawler(i);p.screens({{0,0,w,h,dpi}});
                p.gravity(true);p.restore(anchor,top-20,std::clamp(input[7],32,220),true);
                if(found>=0)r.place(p,s,graph,found,{double(anchor),graph.surfaces[found].a.y});
            }else r.refresh(p,s,graph,{},&last,.025,false);
            r.tick(.025,p,s,graph,{},false);
            const int size=p.height();
            const int x=int(std::ceil(.81*size));
            if(r.bound&&!r.flight())cover.push_back({p.x()-x,p.y()-int(std::ceil(.95*size)),
                                                     p.x()+x,p.y()+int(std::ceil(.75*size))});
            if(film){
                Pose pose;
                r.shape(pose,0,0);
                auto orb=Orbit::at(n*.052+pose.orbAngle);
                r.hand(orb,&pose);
                auto& image=i?gpu.octopus(pose,size,n/40.f,0,0,0):gpu.render(pose,size,true,orb);
                auto dst=static_cast<std::uint32_t*>(bits);
                for(int py=0;py<image.height;++py)for(int px=0;px<image.width;++px){
                    int dx=p.x()-image.cx+px,dy=p.y()-image.cy+py;
                    if(dx<0||dx>=w||dy<0||dy>=h)continue;
                    auto color=image.pixels[py*image.width+px];
                    auto& background=dst[dy*w+dx];
                    unsigned alpha=255-(color>>24),mix=0;
                    for(int shift:{0,8,16})
                        mix|=std::min(255u,((color>>shift)&255)+((background>>shift)&255)*alpha/255)<<shift;
                    background=mix;
                }
            }
            std::printf(" %d %d %d %d",top,found<0?0:int(graph.surfaces[found].hwnd),
                      r.bound&&!r.flight()?int(r.foot.owner):0,p.y()+int(std::lround(.505*size)));
        }
        std::printf(" %.3f\n",std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
        if(film){
            if(fwrite(bits,4*w*h,1,stdout)!=1)return 7;
            SecureZeroMemory(bits,w*h*4);
        }
        std::fflush(stdout);++n;
    }while(fread(input,sizeof input,1,stdin)==1);
    SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
}
