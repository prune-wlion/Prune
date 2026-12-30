#include "terrain_view.h"
#include "capture.h"
#include <cmath>
#include <algorithm>

namespace prune::terrain {
namespace {
constexpr COLORREF key=RGB(1,2,3);
constexpr COLORREF peach=RGB(255,146,147), mint=RGB(99,249,189), orchid=RGB(210,163,255);
void paint(HDC dc,const Display& d,const Snapshot& s,const Graph& graph,const std::array<Marker,2>& marks){
    const int unit=std::max(1,(d.dpi+60)/96);
    const auto& b=d.screen;
    SetViewportOrgEx(dc,-b.left,-b.top,nullptr);
    HBRUSH blank=CreateSolidBrush(key);
    RECT area{b.left,b.top,b.right,b.bottom};
    FillRect(dc,&area,blank); DeleteObject(blank);
    SelectObject(dc,GetStockObject(HOLLOW_BRUSH));
    auto to=[](Point p){return POINT{LONG(std::lround(p.x)),LONG(std::lround(p.y))};};
    auto line=[&](Point a,Point b){
        auto p=to(a),q=to(b); MoveToEx(dc,p.x,p.y,nullptr);LineTo(dc,q.x,q.y);
    };
    auto node=[&](Point a,int r){
        auto p=to(a); Ellipse(dc,p.x-r,p.y-r,p.x+r+1,p.y+r+1);
    };
    auto draw=[&](COLORREF tint,int weight,auto fn){
        HPEN pen=CreatePen(weight?PS_SOLID:PS_DOT,std::max(1,weight*unit),tint);
        auto old=SelectObject(dc,pen);
        fn();SelectObject(dc,old);DeleteObject(pen);
    };
    draw(RGB(153,173,218),0,[&]{
        for(const auto& w:s.windows){
            if(w.interior!=Interior::None)continue;
            auto r=w.rect;
            Rectangle(dc,r.left,r.top,r.right,r.bottom);
        }
    });
    draw(RGB(242,83,88),0,[&]{
        for(const auto& cut:graph.occluded)line(cut.a,cut.b);
    });
    for(const auto& seg:graph.surfaces){
        draw(seg.host?orchid:horizontal(seg.kind)?mint:vertical(seg.kind)?RGB(114,202,250):RGB(255,207,109),2,[&]{
            line(seg.a,seg.b);node(seg.a,3*unit);node(seg.b,3*unit);
        });
    }
    draw(RGB(207,221,251),0,[&]{
        for(const auto& edge:graph.links)if(edge.from<edge.to){
            // Most geometric joins are coincident corners. Draw their incident rays.
            for(int i:{edge.from,edge.to}){
                const auto& a=graph.surfaces[i];
                double dx=.5*(a.a.x+a.b.x)-edge.start.x,dy=.5*(a.a.y+a.b.y)-edge.start.y;
                double f=std::min(1.,22*unit/std::max(1.,std::hypot(dx,dy)));
                line(edge.start,{edge.start.x+dx*f,edge.start.y+dy*f});
            }
            node(edge.start,6*unit);
        }
    });
    for(int i:{0,1}){
        const auto& m=marks[i];
        draw(i?peach:orchid,2,[&]{
            node(m.center,9*unit);
            if(m.target)node(m.goal,7*unit);
            if(m.catching){line(m.center,m.contact);node(m.contact,12*unit);}
            for(const auto& step:m.path){
                if(step.lever)node(step.start,11*unit);
                Point prev=step.start;
                for(int n=1;n<=18;++n){
                    double u=n/18.;
                    Point p{step.start.x+(step.end.x-step.start.x)*u,step.start.y+(step.end.y-step.start.y)*u};
                    if(step.move==Move::Jump||step.move==Move::Drop)p.y-=.5*m.gravity*step.duration*step.duration*u*(1-u);
                    line(prev,p);prev=p;
                }
                node(step.end,4*unit);
            }
        });
    }
    int h=MulDiv(15,d.dpi,96);
    HFONT font=CreateFontW(-h,0,0,0,FW_MEDIUM,0,0,0,DEFAULT_CHARSET,0,0,NONANTIALIASED_QUALITY,0,L"Microsoft YaHei UI");
    auto old=SelectObject(dc,font);
    SetBkColor(dc,RGB(35,29,52));
    SetBkMode(dc,OPAQUE);
    const auto windows=std::count_if(s.windows.begin(),s.windows.end(),[](auto& w){return !w.host;});
    for(int i=0;i<3;++i){
        std::string msg=i==0?"  PRUNE   /   "+std::to_string(windows)+" 窗口   ·   "+std::to_string(graph.surfaces.size())+
          " 边   ·   "+std::to_string(d.dpi)+" DPI    绿 平台   蓝 墙面   黄 悬挂   紫 内部   红 遮挡  ":
          (i==1?"  Prune   ":"  zy   ")+marks[i-1].reason+"  ";
        wchar_t buf[384]{};
        MultiByteToWideChar(CP_UTF8,0,msg.c_str(),-1,buf,384);
        SetTextColor(dc,i==0?mint:i==1?orchid:peach);
        TextOutW(dc,b.left+h,b.top+h+i*(h+6),buf,int(wcslen(buf)));
    }
    SelectObject(dc,old);DeleteObject(font);
}
}
void View::close(){
    for(auto w:layers_)if(w)DestroyWindow(w);
    layers_.clear();next_=0;
}
void View::show(HWND owner,const Snapshot& s,const Graph& g,const std::array<Marker,2>& marks,double now,bool test){
    if(!enabled){close();return;}
    if(now<next_)return;
    next_=now+.102;
    if(layers_.size()!=s.displays.size()){close();layers_.resize(s.displays.size());}
    for(size_t i=0;i<s.displays.size();++i){
        const auto& d=s.displays[i];const auto& r=d.screen;
        auto& w=layers_[i];
        if(!w){
            w=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,
                L"STATIC",L"Prune.Terrain",WS_POPUP,0,0,1,1,owner,nullptr,GetModuleHandleW(nullptr),nullptr);
            if(!w)continue;
            if(backgroundTest(test))omitFromDesktop(w);
            SetLayeredWindowAttributes(w,key,228,LWA_COLORKEY|LWA_ALPHA);
        }
        SetWindowPos(w,nullptr,r.left,r.top,r.width(),r.height(),SWP_NOACTIVATE|SWP_NOZORDER|SWP_SHOWWINDOW);
        HDC out=GetDC(w),mem=CreateCompatibleDC(out);
        auto bitmap=CreateCompatibleBitmap(out,r.width(),r.height());
        if(mem&&bitmap){
            auto old=SelectObject(mem,bitmap);
            paint(mem,d,s,g,marks);
            BitBlt(out,0,0,r.width(),r.height(),mem,r.left,r.top,SRCCOPY);
            SelectObject(mem,old);
        }
        if(bitmap)DeleteObject(bitmap);
        DeleteDC(mem);ReleaseDC(w,out);
    }
}
}
