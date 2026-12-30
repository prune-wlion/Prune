// Only called by grid_probe.py on a fresh, isolated test page. Feed BGRA to
// the real GDI reduction and detector. Never pass DOM hints to the detector.
#include "contrast_edges.h"
#include "interior_terrain.h"
#include "playground.h"
#include <chrono>
#include <string>
#include <cstdio>
#include <fcntl.h>
#include <io.h>
using namespace prune;
using namespace prune::terrain;
int main(int argc,char** argv){
    const bool rails=argc==2&&std::string(argv[1])=="--rails";
    _setmode(_fileno(stdin),_O_BINARY);
    int header[8];
    while(fread(header,sizeof header,1,stdin)==1){
        const int w=header[0],h=header[1],dpi=header[2];
        if(w<100||w>8192||h<100||h>8192||dpi<72||dpi>384)return 2;
        BITMAPINFO bi{};
        auto& b=bi.bmiHeader;
        b.biSize=sizeof b;b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
        HDC dc=CreateCompatibleDC(nullptr);void* bits{};
        auto bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
        auto old=SelectObject(dc,bitmap);
        if(!old||!bits||fread(bits,4,w*h,stdin)!=std::size_t(w*h))return 3;
        Box client{0,0,w,h};
        InteriorTracks tracks;
        std::uint64_t serial=500;
        std::vector<Box> cover;
        const auto start=std::chrono::steady_clock::now();
        for(int k=0;k<2+(header[3]!=0);++k){
            if(k==2)cover.push_back({header[4],header[5],header[6],header[7]});
            contrast::Occlusion cut{GetForegroundWindow(),client,true,false,cover,cover};
            contrast::Outlines geometry;
            std::vector<contrast::Boundary> lines;
            if(!contrast::sweep(dc,cut,dpi,false,lines,geometry)||!contrast::sweep(dc,cut,dpi,true,lines,geometry))return 4;
            InteriorFrame f;f.client=client;
            contrast::append(lines,f,dpi,geometry);
            if(k)tracks.acceptMotion(f,dpi,serial);
            else tracks.accept(f,dpi,serial);
        }
        const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        SecureZeroMemory(bits,w*h*4);
        SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
        Snapshot s{{{{0,0,w,h},client,{},dpi}},{}};
        tracks.append(s.windows,88,client);s.windows.push_back({88,98,client,L"fixture"});
        Graph graph;graph.build(s);
        std::printf("%.3f",ms/(2+(header[3]!=0)));
        for(int i=0;i<int(graph.surfaces.size());++i){
            const auto& a=graph.surfaces[i];
            if(a.kind!=Kind::Shelf||(a.interior!=Interior::Card&&!(rails&&a.interior==Interior::Divider)))continue;
            int placed=0;
            for(bool octopus:{false,true}){
                Placement body;body.crawler(octopus);body.screens({{0,0,w,h,dpi}});
                body.gravity(true);body.restore(w/2,h-50,48,true);
                Ride rider{octopus};
                if(rider.place(body,s,graph,i,{(a.a.x+a.b.x)*.5,a.a.y})&&rider.foot.owner==a.hwnd)++placed;
            }
            int bottom=0;
            for(const auto& item:s.windows)if(item.hwnd==a.hwnd)bottom=item.rect.bottom;
            std::printf(" %d,%d,%d,%d,%d",int(a.a.x),int(a.a.y),int(a.b.x),bottom,placed);
        }
        std::puts("");std::fflush(stdout);
    }
}
