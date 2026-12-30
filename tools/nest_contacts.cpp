// D3D11 contact proofs. Draw the complete model first, then sample the carpet.
#include "nest_extra.h"
#include "world_life.h"
#include "renderer.h"
#include <windows.h>
#include <gdiplus.h>
#include <cassert>
#include <filesystem>
#include <cstdio>
using namespace prune;
using namespace prune::world;
namespace gd=Gdiplus;
int main(){
    CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    gd::GdiplusStartupInput in;
    ULONG_PTR token{};
    if(gd::GdiplusStartup(&token,&in,nullptr)!=gd::Ok)return 1;
    std::filesystem::create_directories("verification/world/contacts");
    Renderer renderer;renderer.init();
    Room room;State s;layout(s,0);s.open=true;
    sculpt::Mesh fixed,active,front;
    room.shell(fixed,s);cube::foundation(fixed,s);
    constexpr int cellW=242,cellH=140,res=864;
    for(int page=0;page<6;++page){
        gd::Bitmap board(cellW*5,cellH*15,PixelFormat32bppPARGB);
        gd::Graphics g(&board);
        for(int j=0;j<15;++j){
            int id=15*page+j,mask=1+playGroup(id);
            for(int step=0;step<5;++step){
                s.time=6*(.19f+.157f*step);s.yaw=.19f;s.pitch=.368f;
                for(int i:{0,1}){
                    auto& a=s.pet[i];a={};
                    if(!(mask&(1<<i)))continue;
                    a.furniture=Rug;a.play=id;a.phase=float(s.time/6);a.site=Inside;
                    a.action=mask==3?CozyPair:CozySolo;
                    a.x=s.furniture[Rug].gx()+(mask==3?(i?36.f:-36.f):0);
                    a.worldY=409;a.depth=63;
                }
                room.model(active,s,false);cube::rug(active,s);cube::entry(active,s,0);room.model(front,s,true);
                NestActor actors[2];
                for(int i:{0,1})if(mask&(1<<i)){
                    auto& a=s.pet[i];auto& pose=a.pose;auto h=i?45.f:54.f;
                    auto hand=Orbit::at(float(s.time*.97));
                    Play key{s,i,id,a.phase,sculpt::gate(a.phase,0,.13f,.87f,1),h,a.x,a.worldY,a.depth,pose,hand,&front};
                    playScore(key);
                    if(!i)pose.lift-=renderer.floorGap(pose);
                    actors[i]={&pose,hand,key.x,key.y-h*.5f,key.z,h,float(s.time)};
                }
                auto& f=renderer.nest(fixed,active,front,res,s.yaw,NestCamera(s).k,mask&1?actors:nullptr,mask&2?actors+1:nullptr,1,s.pitch);
                gd::Bitmap frame(res,res,res*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(f.pixels));
                auto center=NestCamera(s).project(s.furniture[Rug].gx(),374,63);
                g.DrawImage(&frame,gd::Rect(cellW*step,cellH*j,cellW,cellH),
                    int(center.x*2)-cellW/2,int(center.y*2)-cellH/2,cellW,cellH,gd::UnitPixel);
            }
        }
        auto file=L"verification/world/contacts/carpet-"+std::to_wstring(page)+L".png";
        if(board.Save(file.c_str(),&png,nullptr)!=gd::Ok)return 2;
        std::printf("PASS native poses %d-%d\n",15*page,15*page+14);
    }
    gd::GdiplusShutdown(token);
}
