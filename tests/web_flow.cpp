// Offline Edge fixture. Read only the BGRA of tests/web_flow.py's own HTML.
// Memory DC -> production GDI sparse sweeps -> tracking -> graph -> real motor
// -> D3D renderer. Expected DOM bounds are used for assertions only.
#include "contrast_edges.h"
#include "interior_terrain.h"
#include "playground.h"
#include "renderer.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <iostream>
using namespace prune;
using namespace prune::terrain;
constexpr int W=1705,H=970,FPS=30;
int main(){
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
    BITMAPINFO bi{};auto& b=bi.bmiHeader;
    b.biSize=sizeof b;b.biWidth=W;b.biHeight=-H;b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
    HDC dc=CreateCompatibleDC(nullptr);void* bits{};
    auto bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
    auto old=SelectObject(dc,bitmap);
    assert(old&&bits);
    Box client{0,0,W,H};
    InteriorTracks tracked;
    std::uint64_t serial=500;
    Window id=0,fixed=0;
    InteriorFrame previous;int fast=0;
    int pos[2],n=0,changes=0,hidden=0,worst=0;
    Ride p{false},z{true};
    Placement body[2];
    for(int i=0;i<2;++i){
        auto& a=body[i];a.crawler(i);a.screens({{0,0,W,H,96}});a.gravity(true);a.restore(840,H-50,68,true);
    }
    Renderer gpu;gpu.init();
    Graph graph;
    Options opt;opt.climb=145;
    std::vector<std::uint32_t> background(W*H);
    std::vector<Box> cover;
    std::vector<double> ms;
    while(fread(pos,sizeof(pos),1,stdin)==1){
        if(pos[1])assert(fread(background.data(),W*H*4,1,stdin)==1);
        memcpy(bits,background.data(),W*H*4);
        InteriorFrame f;f.client=client;
        const auto start=std::chrono::steady_clock::now();
        contrast::Occlusion cut{GetForegroundWindow(),client,true,false,cover,cover};
        contrast::Outlines outline;
        std::vector<contrast::Boundary> lines;
        if(!contrast::sweep(dc,cut,96,false,lines,outline))return 2;
        std::vector<contrast::Card> panels;
        std::vector<contrast::Boundary> walls;
        if(n%3&&contrast::followRows(outline.horizontal,previous,96,panels,walls)){
            lines.insert(lines.end(),walls.begin(),walls.end());
            contrast::append(lines,f,96,outline,0,0,&panels);
            ++fast;
        }else{
            if(!contrast::sweep(dc,cut,96,true,lines,outline))return 2;
            contrast::append(lines,f,96,outline);
        }
        previous=f;
        if(!n)tracked.accept(f,96,serial);
        bool changed=tracked.acceptMotion(f,96,serial);
        ms.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
        Snapshot s{{{{0,0,W,H},client,{},96}},{}};
        tracked.append(s.windows,88,client);
        s.windows.push_back({88,98,client,L"fixture"});
        auto dump=[&]{
            std::cerr<<"n="<<n<<" expected "<<pos[0]<<"\n";
            for(auto& w:s.windows)std::cerr<<int(w.interior)<<" "<<w.hwnd<<" ["<<w.rect.left<<","<<w.rect.top<<".."<<w.rect.right<<","<<w.rect.bottom<<"]\n";
        };
        auto prev=graph;
        graph.build(s);
        int idx=-1,tool=-1;
        for(int j=0;j<int(graph.surfaces.size());++j){
            const auto& a=graph.surfaces[j];
            if(a.kind!=Kind::Shelf)continue;
            if(a.interior==Interior::Card&&a.a.x<860&&a.b.x>900&&std::abs(a.a.y-pos[0])<=3)idx=j;
            if(a.a.x<500&&a.b.x>1210&&std::abs(a.a.y-85)<=2)tool=j;
        }
        if(idx<0||tool<0){dump();return 3;}
        auto& top=graph.surfaces[idx];
        if(!n){
            id=top.hwnd;fixed=graph.surfaces[tool].hwnd;
            if(!p.place(body[0],s,graph,idx,{770.,top.a.y}))return 4;
            Point at{top.b.x,top.a.y+188};
            int side=nearest(graph,at);
            if(!z.place(body[1],s,graph,side,at)||z.foot.owner!=id){dump();return 5;}
            if(!z.route(body[1],s,graph,idx,{983.,top.a.y},opt)){dump();return 6;}
        }else if(changed){
            if(top.a.y!=p.foot.point.y)++changes;
            p.refresh(body[0],s,graph,opt,&prev,1./FPS);
            z.refresh(body[1],s,graph,opt,&prev,1./FPS);
        }
        if(top.hwnd!=id||fixed!=graph.surfaces[tool].hwnd){dump();return 7;}
        cover.clear();
        auto buf=static_cast<std::uint32_t*>(bits);
        for(int i=0;i<2;++i){
            auto& ride=i?z:p;auto& a=body[i];
            for(int k=0;k<2;k++){ride.tick(.5/FPS,a,s,graph,opt);a.tick(.5f/FPS);}
            if(ride.foot.owner!=id||ride.freefall){dump();return 8;}
            const float gait=ride.routing()?.72f:0.f,stride=n*.23f;
            Pose pose;ride.shape(pose,stride,gait);
            auto orb=Orbit::at(n*.064+pose.orbAngle);
            ride.hand(orb,&pose);
            auto& render=i?gpu.octopus(pose,a.height(),n/float(FPS),0,gait,stride):
                         gpu.render(pose,a.height(),true,orb);
            const int duck=int(std::lround(a.height()*ride.conceal()));
            const int x=a.x()-render.cx,y=a.y()-render.cy+duck;
            if(duck)++hidden;
            cover.push_back({x,y,x+render.width,y+render.height});
            for(int j=0;j<render.height;++j){
                if(y+j<0||y+j>=H||(duck&&y+j>=std::lround(ride.foot.point.y)))continue;
                for(int k=0;k<render.width;++k){
                    if(x+k<0||x+k>=W)continue;
                    const auto q=render.pixels[j*render.width+k];
                    auto& d=buf[(y+j)*W+x+k];
                    unsigned a=255-(q>>24),acc=0;
                    for(int shift:{0,8,16})acc|=std::min(255u,((q>>shift)&255)+((d>>shift)&255)*a/255)<<shift;
                    d=acc;
                }
            }
        }
        worst=std::max(worst,std::abs(int(p.foot.point.y)-pos[0]));
        if(fwrite(bits,4*W*H,1,stdout)!=1||fflush(stdout))return 9;
        ++n;
    }
    std::sort(ms.begin(),ms.end());
    if(!n)return 10;
    std::cerr<<"samples "<<n<<", rows "<<fast<<", moving "<<changes<<", card error max "<<worst
             <<" px, stable toolbar, hidden actor-frames "<<hidden<<", climbs "<<z.legs[int(Move::Climb)]
             <<", corners "<<z.legs[int(Move::Corner)]<<", strip+tracker p50/p95 "<<ms[n/2]<<"/"<<ms[n*95/100]<<" ms\n";
    SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
    return fast>=50&&changes>=24&&hidden&&z.legs[int(Move::Corner)]&&z.legs[int(Move::Climb)]&&worst<=2?0:11;
}
