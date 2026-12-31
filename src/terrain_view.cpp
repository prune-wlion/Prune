#include "terrain_view.h"
#include "ui_language.h"
#include "capture.h"
#include <cmath>
#include <algorithm>

namespace prune::terrain {
std::string englishReason(const std::string& reason){
    static constexpr struct {const char* zh;const char* en;} reasons[]={
        {"任务栏","Taskbar"},
        {"稳定支撑","Supported"},
        {"沿可见边行进","Moving along edge"},
        {"支撑关闭、遮挡或移出可见区","Support lost or covered"},
        {"面板收起 · 重新落脚","Panel closed · landing"},
        {"下方改变 · 就近落地","Ground changed · landing"},
        {"航线改变 · 按惯性落地","Path changed · coasting"},
        {"转角改变 · 重新抓取","Corner moved · regrip"},
        {"可用空间不足","Too little space"},
        {"横沿靠近 · 往旁边挪","Ledge approaching · step aside"},
        {"分隔线变短 · 往里抓","Divider shrank · regrip"},
        {"窗沿变窄 · 往里挪","Ledge shrank · moving in"},
        {"等待地形稳定","Waiting for terrain"},
        {"目标消失","Target lost"},
        {"到达 · 观察","Arrived · observing"},
        {"躲到卡片后面 · 探头看看","Hiding behind card"},
        {"攀爬已禁用","Climbing off"},
        {"没有回程 · 松开触手","No return · releasing"},
        {"出门 · 寻找落脚处","Stepping out · finding ground"},
        {"抓住侧沿 · 缓冲","Catching a side"},
        {"绿球扣住窗沿","Orb anchor"},
        {"轻放 · 落稳","Set down"},
        {"摸到下沿 · 翻身抓紧","Holding underside"},
        {"摸到侧沿 · 贴住","Holding side"},
        {"支点失效 · 松开","Lost grip"},
        {"吸附 · 抓稳","Attached"},
        {"绿球撑回窗台","Orb assisted recovery"},
        {"看着同伴落地","Watching partner land"},
        {"触地回弹","Landing bounce"},
        {"初探新窗","New window"},
        {"去更高处","Climb higher"},
        {"巡视窗沿","Patrol ledge"},
        {"跨屏散步","Cross displays"},
        {"寻找同伴","Find partner"},
        {"在高处等候","Wait above"},
        {"试跳邻窗","Jump to neighbor"},
        {"静处歇脚","Quiet rest"},
        {"跟随同伴","Follow partner"},
        {"探头看看","Peek out"},
        {"回到任务栏","Return to taskbar"},
        {"倒挂探险","Hang below"},
        {"新路连通","New route"},
        {"照看倒挂的同伴","Watch over partner"},
        {"沿侧面探路","Explore side"},
        {"用绿球试试边沿","Test edge with orb"},
        {"顺着分隔线攀爬","Climb divider"},
        {"探探面板边沿","Inspect panel"},
        {"去卡片上看看","Explore card"},
        {"沿卡片侧面攀爬","Climb card"},
        {"去浮层边沿看看","Inspect overlay"},
        {"放开触手","Release grip"},
        {"收好触手，松开边沿","Leave edge"},
        {"支撑异常 · 回到工作区","Return to work area"},
        {"在窗边会合","Meet by window"},
        {"等到同伴","Partner arrived"},
        {"隔着面板打招呼","Wave across panels"},
        {"绿球试稳 · 回头招呼 zy","Orb test · call zy"},
        {"看看小李子找到的路","Follow prune"},
        {"新路又变了","Route changed"},
        {"暂缓靠近","Wait to approach"},
        {"绿球领路 · 等到 zy","Lead with orb · wait for zy"},
        {"沿着绿球找到同伴","Follow orb"},
        {"留在窗沿 · 等一等","Waiting on ledge"},
        {"这次先不过去","Stay here"},
        {"会合","Meet"},
        {"隔空回应","Wave back"},
        {"走近一点 · 在下方向你挥手","Wave from below"},
        {"从这边过去 · 留好退路","Cross with return route"},
        {"邀请被拒","Invitation declined"},
        {"探索桌面","Explore desktop"},
        {"暂无安全落脚点","No safe landing"},
        {"没有安全返程 · 自然落下","No safe return · falling"},
        {"让开指针 · 换个吸附点","Avoid cursor · regrip"},
        {"让开指针 · 往旁边挪","Avoid cursor · step aside"},
    };
    for(const auto& item:reasons)if(reason==item.zh)return item.en;
    if(reason.rfind("路线不可用",0)==0)return "Route unavailable";
    return reason;
}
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
        if(ui::language.english){
            msg=i==0?"  PRUNE   /   "+std::to_string(windows)+" windows  ·  "+std::to_string(graph.surfaces.size())+
                " edges  ·  "+std::to_string(d.dpi)+" DPI    Green ledges   Blue walls   Yellow undersides   Purple inside   Red hidden":
                (i==1?"  prune   ":"  zy   ")+marks[i-1].reason;
        }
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
