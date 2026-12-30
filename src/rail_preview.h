#pragma once
#include "terrain_graph.h"
#include "capture.h"
#include <algorithm>
#include <cmath>
#include <windows.h>

namespace prune::terrain {
// Transient hints use only the clipped segments already published by Desktop.
// A few thin, alpha-blended strips avoid a full-monitor readback or bitmap.
class RailPreview {
    struct Strip {
        HWND window=nullptr;
        int longSide=0,radius=0,growth=-1,x=0,y=0;
        bool standing=false,side=false;
    };
    std::vector<Strip> cache;
    Window showing=0;
    double fade=0,stamp=0,next=0;
    size_t visible=0;
    static bool paint(Strip& slot,int length,int radius,bool standing,bool side){
        int width=side?2*radius+1:length,height=side?length:2*radius+1;
        if(length>32768||length<2*radius+1)return false;
        if(slot.longSide==length&&slot.radius==radius&&slot.standing==standing&&slot.side==side)return true;
        BITMAPINFO info{};
        auto& h=info.bmiHeader;
        h.biSize=sizeof h;h.biWidth=width;h.biHeight=-height;h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;
        void* data=nullptr;
        HDC dc=CreateCompatibleDC(nullptr);
        if(!dc)return false;
        HBITMAP map=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&data,nullptr,0);
        if(!map){DeleteDC(dc);return false;}
        auto old=SelectObject(dc,map);
        auto* pixels=static_cast<DWORD*>(data);
        auto color=[](int a,int r,int g,int b){
            return DWORD(a)<<24|DWORD(a*r/255)<<16|DWORD(a*g/255)<<8|DWORD(a*b/255);
        };
        const double unit=radius/4.;
        for(int x=0;x<length;++x){
            const double end=std::min(x,length-x-1);
            const double dx=std::max(0.,radius-end);
            for(int y=-radius;y<=radius;++y){
                double d=std::sqrt(dx*dx+y*y)/unit;
                if(end<2*radius)d=std::min(d,std::hypot(end-radius,double(y))/unit*.52);
                const int a=int(232*std::clamp(1.4-d,0.,1.));
                DWORD pixel=a>32?(standing?color(a,119,237,193):color(a,234,186,255)):
                    color(int(122*std::clamp(2.4-d,0.,1.)),45,27,54);
                pixels[side?x*width+y+radius:(y+radius)*width+x]=pixel;
            }
        }
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};POINT zero{};SIZE size{width,height};
        const bool ok=UpdateLayeredWindow(slot.window,nullptr,nullptr,&size,dc,&zero,0,&blend,ULW_ALPHA);
        SelectObject(dc,old);DeleteObject(map);DeleteDC(dc);
        if(ok){slot.growth=-1;slot.longSide=length;slot.radius=radius;slot.standing=standing;slot.side=side;}
        return ok;
    }
public:
    ~RailPreview(){close();}
    void close(){
        for(auto& s:cache)if(s.window)DestroyWindow(s.window);
        cache.clear();visible=0;fade=stamp=next=0;showing=0;
    }
    bool draw(HWND menu,Window target,const Snapshot& scene,const Graph& graph,double now,bool test){
        if(!target&&!showing)return false;
        if(target!=showing&&fade<=.001){showing=target;next=0;}
        if(now<next)return true;
        const double dt=std::clamp(now-stamp,0.,.04);stamp=now;
        const bool enter=target&&showing==target;
        fade=std::clamp(fade+dt*(enter?6.5:-9.),0.,1.);
        if(fade<=.001){
            for(size_t i=0;i<visible;++i)ShowWindow(cache[i].window,SW_HIDE);
            visible=0;showing=target;next=0;return target!=0;
        }
        next=now+(fade>=1&&enter?.065:1./60);
        const double ease=fade*fade*(3-2*fade);
        size_t used=0;
        for(bool stand:{true,false})for(const auto& edge:graph.surfaces){
            if(used>=36||edge.host!=showing||edge.interior==Interior::None||
               stand!=(edge.kind==Kind::Shelf)||edge.display<0||edge.display>=int(scene.displays.size()))continue;
            const bool side=vertical(edge.kind);
            if(!stand&&edge.kind==Kind::Under&&std::any_of(graph.surfaces.begin(),graph.surfaces.end(),[&](const Surface& up){
                return up.hwnd==edge.hwnd&&up.kind==Kind::Shelf&&std::abs(up.a.y-edge.a.y)<6;
            }))continue;
            const auto radius=std::clamp(MulDiv(4,scene.displays[edge.display].dpi,96),3,16);
            const int span=int(edge.length());
            if(span<4*radius)continue;
            if(used==cache.size())cache.emplace_back();
            auto& slot=cache[used];
            if(!slot.window){
                slot.window=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,
                    L"STATIC",L"Prune.Edges",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
                if(!slot.window)break;
                if(backgroundTest(test))omitFromDesktop(slot.window);
            }
            if(!paint(slot,span,radius,stand,side))continue;
            const int growth=std::min(span/2-radius-1,int(std::round((1.-ease)*span*.49)));
            int start=int(edge.a.x)-(side?radius:0),top=int(edge.a.y)-(side?0:radius);
            if(slot.growth!=growth){
                HRGN region=growth?CreateRectRgn(side?0:growth,side?growth:0,side?radius*2+1:span-growth,
                                                  side?span-growth:radius*2+1):nullptr;
                if(SetWindowRgn(slot.window,region,FALSE))slot.growth=growth;
                else if(region)DeleteObject(region);
            }
            if(used>=visible||slot.x!=start||slot.y!=top){
                SetWindowPos(slot.window,menu,start,top,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOOWNERZORDER);
                slot.x=start;slot.y=top;
            }
            ++used;
        }
        for(size_t i=used;i<visible;++i)ShowWindow(cache[i].window,SW_HIDE);
        visible=used;
        return true;
    }

};
}
