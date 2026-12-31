#include "mark_rail.h"
#include "ui_strings.h"
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <shellscalingapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace prune {
#ifdef PRUNE_MARK_CAPTURE
// Private test executable only. These pixels come from our own ink DIBs.
void saveMarkInk(const void* pixels,int stride,int w,int h,int x,int y,BYTE alpha);
#endif
namespace {
using namespace Gdiplus;
using Box=terrain::Box;
constexpr wchar_t pickerClass[]=L"Prune.RailPicker";
constexpr DWORD extras=WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST;
constexpr UINT escapeId=0x43;
constexpr double lifetime=25.;
Box box(const RECT& r){return {int(r.left),int(r.top),int(r.right),int(r.bottom)};}
bool same(Box a,Box b){
    return a.left==b.left&&a.right==b.right&&a.top==b.top&&a.bottom==b.bottom;
}
bool visible(HWND w){
    DWORD cloak=0;
    return IsWindowVisible(w)&&!IsIconic(w)&&
        (FAILED(DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloak,sizeof(cloak)))||!cloak);
}
bool frame(HWND w,RECT& r){
    return SUCCEEDED(DwmGetWindowAttribute(w,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof(r)))||
           GetWindowRect(w,&r);
}
float density(POINT p){
    UINT x=96,y=96;
    if(FAILED(GetDpiForMonitor(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),MDT_EFFECTIVE_DPI,&x,&y)))x=96;
    return std::clamp(x/96.f,.75f,4.f);
}
double smooth(double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);}

struct Mask {
    HRGN r=CreateRectRgn(0,0,0,0);
    ~Mask(){if(r)DeleteObject(r);}
    bool add(RECT b,int op){
        HRGN q=CreateRectRgnIndirect(&b);
        if(!q)return false;
        const bool ok=CombineRgn(r,r,q,op)!=ERROR;
        DeleteObject(q);return ok;
    }
    bool covers(Box b)const{
        if(!r||b.width()<1||b.height()<1)return false;
        HRGN q=CreateRectRgn(b.left,b.top,b.right,b.bottom);
        if(!q)return false;
        const bool all=CombineRgn(q,q,r,RGN_DIFF)==NULLREGION;
        DeleteObject(q);return all;
    }
    static BOOL CALLBACK monitor(HMONITOR m,HDC,LPRECT,LPARAM ptr){
        MONITORINFO mi{};mi.cbSize=sizeof(mi);
        return GetMonitorInfoW(m,&mi)&&reinterpret_cast<Mask*>(ptr)->add(mi.rcWork,RGN_OR);
    }
};

// Two thin, click-through canvases. Never copy pixels from a desktop DC
// and never allocate a per-frame, full-screen backing store.
struct Ink {
    HWND w=nullptr;
    HDC dc=nullptr;
    HBITMAP bitmap=nullptr;
    HGDIOBJ original=nullptr;
    void* bits=nullptr;
    int width=0,height=0;
    ~Ink(){close();}
    void close(){
        if(w){DestroyWindow(w);w=nullptr;}
        clear();
    }
    void clear(){
        if(dc&&original)SelectObject(dc,original);
        if(bitmap)DeleteObject(bitmap);
        if(dc)DeleteDC(dc);
        bitmap=nullptr;dc=nullptr;original=nullptr;bits=nullptr;
    }
    bool init(){
        w=CreateWindowExW(extras|WS_EX_TRANSPARENT,L"STATIC",L"",WS_POPUP,
            0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
        return w!=nullptr;
    }
    bool allocate(int x,int y){
        if(bitmap&&x<=width&&y<=height)return true;
        clear();
        width=(x+63)&~63;height=(y+63)&~63;
        BITMAPINFO info{};
        auto& h=info.bmiHeader;h.biSize=sizeof(h);h.biWidth=width;h.biHeight=-height;
        h.biPlanes=1;h.biBitCount=32;
        dc=CreateCompatibleDC(nullptr);
        if(dc)bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!bitmap)return false;
        original=SelectObject(dc,bitmap);
        return original!=nullptr;
    }
    template<class Paint> bool draw(Box b,HRGN region,BYTE alpha,Paint paint){
        if(b.width()<=0||b.height()<=0||!allocate(b.width(),b.height()))return false;
        {
            Bitmap img(b.width(),b.height(),width*4,PixelFormat32bppPARGB,static_cast<BYTE*>(bits));
            Graphics g(&img);g.Clear(Color(0));
            OffsetRgn(region,-b.left,-b.top);
            auto status=g.SetClip(region);
            OffsetRgn(region,b.left,b.top);
            if(status!=Ok)return false;
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            paint(g);
        }
        POINT dst{b.left,b.top},src{};
        SIZE size{b.width(),b.height()};
        BLENDFUNCTION blend{AC_SRC_OVER,0,alpha,AC_SRC_ALPHA};
        if(!UpdateLayeredWindow(w,nullptr,&dst,&size,dc,&src,0,&blend,ULW_ALPHA))return false;
#ifdef PRUNE_MARK_CAPTURE
        saveMarkInk(bits,width*4,b.width(),b.height(),b.left,b.top,alpha);
#endif
        if(!IsWindowVisible(w))ShowWindow(w,SW_SHOWNOACTIVATE);
        return true;
    }
};
void line(Graphics& g,float x,float y,float u,float v,ARGB tone,float thickness){
    Pen pen(tone,thickness);
    pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    g.DrawLine(&pen,x,y,u,v);
}
void dot(Graphics& g,float x,float y,float radius,ARGB tone){
    SolidBrush brush(tone);g.FillEllipse(&brush,x-radius,y-radius,2*radius,2*radius);
}
}

struct RailPicker::State {
    HWND root=nullptr,hit=nullptr,foreground=nullptr;
    DWORD pid=0,thread=0;
    ULONG_PTR atom=0;
    Ink ink,hint;
    Mask mask;
    Box client{},rail{};
    POINT anchor{},cursor{};
    bool pink=false,drag=false,vertical=false,valid=false,blocked=false,hotkey=false;
    bool dirty=true,ready=false,closing=false,success=false,fadeLine=false;
    float scale=1;
    double first=-1,last=0,finish=0,review=0,retry=0;
    ~State(){close();}
    bool owner()const{
        DWORD p=0;
        return thread&&GetWindowThreadProcessId(root,&p)==thread&&p==pid&&
            GetAncestor(root,GA_ROOT)==root&&GetClassLongPtrW(root,GCW_ATOM)==atom&&visible(root);
    }
    // Exact visible set in physical screen pixels. Subtract the entire
    // extended frame of every higher window, including ineligible popups.
    bool survey(bool initial){
        Mask m;
        RECT c{},border{};
        if(!owner()||!m.r||!GetClientRect(root,&c)||!frame(root,border))return false;
        SetLastError(0);
        if(!MapWindowPoints(root,nullptr,reinterpret_cast<POINT*>(&c),2)&&GetLastError())return false;
        if(!EnumDisplayMonitors(nullptr,nullptr,Mask::monitor,LPARAM(&m))||
           !m.add(c,RGN_AND)||!m.add(border,RGN_AND)||GetRgnBox(m.r,&c)<=NULLREGION)return false;
        if(!initial&&!same(client,box(c)))return false; // never move a mark onto another layout
        client=box(c);
        int budget=512;
        for(HWND other=GetWindow(root,GW_HWNDPREV);other;other=GetWindow(other,GW_HWNDPREV)){
            if(!--budget)return false;
            if(other==hit||other==ink.w||other==hint.w||!visible(other))continue;
            DWORD p=0;
            GetWindowThreadProcessId(other,&p);
            const auto style=GetWindowLongW(other,GWL_EXSTYLE);
            if(p==GetCurrentProcessId()&&(style&WS_EX_TRANSPARENT))continue;
            BYTE opacity=255;DWORD flags=0;
            if((style&WS_EX_LAYERED)&&GetLayeredWindowAttributes(other,nullptr,&opacity,&flags)&&
               (flags&LWA_ALPHA)&&!opacity)continue;
            RECT bounds{},overlap{};
            if(!frame(other,bounds))return false;
            if(IntersectRect(&overlap,&c,&bounds)&&!m.add(overlap,RGN_DIFF))return false;
        }
        RECT shown{};
        if(GetRgnBox(m.r,&shown)<=NULLREGION||!owner())return false;
        if(!initial&&EqualRgn(mask.r,m.r))return true;
        Mask local;
        if(!local.r||CombineRgn(local.r,m.r,nullptr,RGN_COPY)==ERROR||
           OffsetRgn(local.r,-client.left,-client.top)==ERROR||
           !SetWindowRgn(hit,local.r,TRUE))return false;
        local.r=nullptr; // Windows owns the region after a successful call
        std::swap(mask.r,m.r);dirty=true;
        return true;
    }
    void release(){
        drag=false;
        if(hit&&GetCapture()==hit)ReleaseCapture();
        if(hotkey){UnregisterHotKey(hit,escapeId);hotkey=false;}
    }
    void close(){
        release();
        if(hit){DestroyWindow(hit);hit=nullptr;}
        hint.close();ink.close();
    }
    void end(bool accept=false){
        if(closing)return;
        fadeLine=drag;
        closing=true;finish=last;success=ready=accept;dirty=true;
        release();
        if(hit)ShowWindow(hit,SW_HIDE); // input goes through immediately
    }
    int minimum()const{return int(std::ceil(56*scale));}
    void project(POINT p){
        cursor=p;dirty=true;
        const auto dx=std::abs(p.x-anchor.x),dy=std::abs(p.y-anchor.y);
        // Hysteresis avoids chatter around diagonals.
        if(dx>1.23*dy)vertical=false;
        else if(dy>1.23*dx)vertical=true;
        const int x=anchor.x,y=anchor.y;
        int a=vertical?y:x,b=vertical?p.y:p.x;
        const int lo=vertical?client.top:client.left,hi=(vertical?client.bottom:client.right)-1;
        const int snap=int(std::lround(7*scale));
        auto segment=[&](int start,int stop){
            if(start>stop)std::swap(start,stop);
            return vertical?Box{x,start,x+1,stop+1}:Box{start,y,stop+1,y+1};
        };
        auto extend=[&](int v){
            int edge=v-lo<=snap?lo:hi-v<=snap?hi:v;
            return v!=edge&&mask.covers(segment(v,edge))?edge:v;
        };
        rail=segment(extend(a),extend(std::clamp(b,lo,hi)));
        blocked=p.x<client.left-snap||p.x>=client.right+snap||
            p.y<client.top-snap||p.y>=client.bottom+snap||!mask.covers(rail)||
            !PtInRegion(mask.r,std::clamp<int>(p.x,client.left,client.right-1),
                                std::clamp<int>(p.y,client.top,client.bottom-1));
        valid=!blocked&&std::max(rail.width(),rail.height())>=minimum();
    }
    void down(POINT p){
        if(closing||drag)return;
        if(!survey(false)){end();return;}
        if(!PtInRegion(mask.r,p.x,p.y))return;
        scale=density(p);anchor=p;drag=true;vertical=false;retry=0;
        SetCapture(hit);
        if(GetCapture()!=hit){end();return;}
        project(p);
    }
    void up(POINT p){
        if(!drag||closing)return;
        if(!survey(false)){end();return;}
        project(p);
        if(valid){end(true);return;}
        drag=false;retry=last+1.35;
        if(GetCapture()==hit)ReleaseCapture();
    }
    LRESULT message(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        if(closing)return DefWindowProcW(w,msg,wp,lp);
        const POINT p{client.left+GET_X_LPARAM(lp),client.top+GET_Y_LPARAM(lp)};
        switch(msg){
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_SETCURSOR:SetCursor(LoadCursorW(nullptr,IDC_CROSS));return TRUE;
        case WM_LBUTTONDOWN:down(p);return 0;
        case WM_MOUSEMOVE:
            // A non-activating window can miss the button release if the
            // pointer left the whole desktop. Never keep a stale drag.
            if(drag){if(wp&MK_LBUTTON)project(p);else end();}
            return 0;
        case WM_LBUTTONUP:up(p);return 0;
        case WM_RBUTTONUP:case WM_CANCELMODE:case WM_TIMER:end();return 0;
        case WM_CAPTURECHANGED:if(drag)end();return 0;
        case WM_HOTKEY:if(wp==escapeId)end();return 0;
        case WM_KEYDOWN:if(wp==VK_ESCAPE)end();return 0;
        case WM_ERASEBKGND:{
            RECT r{0,0,client.width(),client.height()};
            FillRect(reinterpret_cast<HDC>(wp),&r,GetSysColorBrush(COLOR_WINDOWTEXT));return 1;
        }
        }
        return DefWindowProcW(w,msg,wp,lp);
    }
    static LRESULT CALLBACK dispatch(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        if(msg==WM_NCCREATE){
            auto c=reinterpret_cast<CREATESTRUCTW*>(lp);
            SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(c->lpCreateParams));
        }
        auto* s=reinterpret_cast<State*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        return s?s->message(w,msg,wp,lp):DefWindowProcW(w,msg,wp,lp);
    }
    bool open(HWND target,bool coral){
        pink=coral;root=target;thread=GetWindowThreadProcessId(root,&pid);
        atom=GetClassLongPtrW(root,GCW_ATOM);
        if(!owner()||GetCapture())return false;
        WNDCLASSW wc{};wc.lpfnWndProc=dispatch;wc.lpszClassName=pickerClass;
        wc.hInstance=GetModuleHandleW(nullptr);wc.hCursor=LoadCursorW(nullptr,IDC_CROSS);
        if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
        hit=CreateWindowExW(extras,pickerClass,L"",WS_POPUP,0,0,1,1,
                             nullptr,nullptr,wc.hInstance,this);
        if(!hit||!survey(true)||!SetLayeredWindowAttributes(hit,0,4,LWA_ALPHA)||!ink.init()||!hint.init())return false;
        foreground=GetForegroundWindow();
        scale=density({(client.left+client.right)/2,(client.top+client.bottom)/2});
        if(!SetWindowPos(hit,HWND_TOPMOST,client.left,client.top,client.width(),client.height(),
                         SWP_NOACTIVATE|SWP_SHOWWINDOW))return false;
        if(!SetTimer(hit,1,UINT(lifetime*1000),nullptr))return false;
        // Reserve just the cancel command while the explicit tool is open.
        // No text, keyboard hook or application input is collected.
        if(foreground)hotkey=RegisterHotKey(hit,escapeId,MOD_NOREPEAT,VK_ESCAPE)!=FALSE;
        return true;
    }
    // Keep the hint entirely inside an exposed patch. During a drag the
    // label sits clear of the selected line and its two contact points.
    Box caption(int width,int height,int lift){
        RECT r{};GetRgnBox(mask.r,&r);
        const Box bounds=box(r);
        if(bounds.width()<width||bounds.height()<height)return {};
        const int inset=std::min({int(std::lround(10*scale)),(bounds.width()-width)/2,(bounds.height()-height)/2});
        auto place=[&](int x,int y){
            x=std::clamp(x,bounds.left+inset,bounds.right-width-inset);
            y=std::clamp(y,bounds.top+inset,bounds.bottom-height-inset);
            return Box{x,y,x+width,y+height};
        };
        const int gap=int(std::lround(15*scale));
        if(drag||fadeLine){
            for(int sign:{-1,1}){
                const int x=vertical?anchor.x+(sign>0?gap:-gap-width):cursor.x-width/2;
                const int y=vertical?cursor.y-height/2:anchor.y+(sign>0?gap:-gap-height);
                auto b=place(x,y+lift);
                if((vertical?(b.right<anchor.x||b.left>anchor.x):(b.bottom<anchor.y||b.top>anchor.y))
                    &&mask.covers(b))return b;
            }
        }
        auto center=place((r.left+r.right-width)/2,r.top+gap+lift);
        if(mask.covers(center))return center;
        DWORD bytes=GetRegionData(mask.r,0,nullptr);
        if(!bytes||bytes>65536)return {};
        std::vector<BYTE> data(bytes);
        auto region=reinterpret_cast<RGNDATA*>(data.data());
        if(!GetRegionData(mask.r,bytes,region))return {};
        auto rectangles=reinterpret_cast<RECT*>(region->Buffer);
        for(DWORD i=0;i<region->rdh.nCount;++i){
            auto patch=box(rectangles[i]);
            auto b=place((patch.left+patch.right-width)/2,patch.top);
            if(mask.covers(b))return b;
        }
        return {};
    }

    bool render(double show,double fade){
        const bool chosen=drag||fadeLine;
        const bool warn=chosen?blocked:last<retry;
        const ARGB accent=warn?(pink?0xffb84b33:0xffffbd8e):(pink?0xffb44263:0xffdabdf6);
        const ARGB paper=pink?0xffffe8ed:0xff30263a;
        const ARGB text=pink?0xff582b3d:0xfffdf7fb;
        const BYTE alpha=BYTE(std::lround(255*show*(1-fade)));
        if(chosen&&rail.width()>0&&rail.height()>0){
            int pad=int(std::ceil(10*scale));
            Box b{rail.left-pad,rail.top-pad,rail.right+pad,rail.bottom+pad};
            if(!ink.draw(b,mask.r,alpha,[&](Graphics& g){
                float x=float(pad),y=float(pad);
                auto u=x+rail.width()-1,v=y+rail.height()-1;
                if(x==u&&y==v)u+=.01f;
                auto main=warn?0xffb36555:valid?(pink?0xffc85572:0xff70448f):0xff81788a;
                line(g,x,y,u,v,0xbffffbff,4.f*scale);
                line(g,x,y,u,v,main,1.85f*scale);
                auto endcap=[&](float px,float py){
                    float radius=(valid?4.2f:3.2f)*scale;
                    dot(g,px,py,radius+scale,0xe6fffaff);
                    dot(g,px,py,radius,main);
                    dot(g,px,py,radius*.48f,0xfffffaf5);
                    if(success){
                        Pen ring(Color(BYTE(170*(1-fade)),BYTE(main>>16),BYTE(main>>8),BYTE(main)),scale);
                        const float r=float((5+4*fade)*scale);
                        g.DrawEllipse(&ring,px-r,py-r,2*r,2*r);
                    }
                };
                // The rail touches the screen edge. Move only its marker
                // inward at the rim so a flush endpoint stays a whole ring.
                const float margin=6*scale;
                if(vertical&&v-y>2*margin){
                    y+=std::max(0.f,margin-(rail.top-client.top));
                    v-=std::max(0.f,margin-(client.bottom-rail.bottom));
                }else if(!vertical&&u-x>2*margin){
                    x+=std::max(0.f,margin-(rail.left-client.left));
                    u-=std::max(0.f,margin-(client.right-rail.right));
                }
                endcap(x,y);endcap(u,v);
            }))return false;
        }else if(IsWindowVisible(ink.w))ShowWindow(ink.w,SW_HIDE);
        const wchar_t* label=success?(vertical?L"已选中竖边":L"已选中横沿"):
            closing?L"已取消":warn?(blocked?L"边沿被遮挡 · 请重画":L"再长一点 · 至少 56 DIP"):
            drag?(valid?(vertical?L"竖边 · 松开确认":L"横沿 · 松开确认"):L"继续拖动 · 至少 56 DIP"):
            L"沿边拖动 · Esc 取消";
        const int h=int(std::ceil(33*scale)),lift=int((1-show-fade)*6*scale);
        const float width=warn||(!valid&&drag)?174:chosen?135:153;
        Box b=caption(int(std::ceil(width*scale)),h,lift);
        if(!b.width()){
            b=caption(int(std::ceil(90*scale)),h,lift);
            label=chosen?(blocked?L"遮挡":valid?(vertical?L"竖边":L"横沿"):L"太短"):L"沿边拖";
        }
        if(!b.width()){ShowWindow(hint.w,SW_HIDE);return true;}
        return hint.draw(b,mask.r,alpha,[&](Graphics& g){
            g.ScaleTransform(scale,scale);
            float w=b.width()/scale,mid=b.height()/(2*scale);
            float d=2*(mid-1.2f);
            GraphicsPath path;
            path.AddArc(1.2f,1.2f,d,d,90,180);path.AddArc(w-d-1.2f,1.2f,d,d,270,180);
            path.CloseFigure();
            SolidBrush base(paper);g.FillPath(&base,&path);
            Pen outline(pink?0x698a2846:0x6abfa3ce,1.f);g.DrawPath(&outline,&path);
            float vx=chosen&&vertical?0:5.5f,vy=chosen&&vertical?5.5f:0;
            line(g,19-vx,mid-vy,19+vx,mid+vy,accent,1.5f);
            dot(g,19-vx,mid-vy,2.6f,accent);dot(g,19+vx,mid+vy,2.6f,accent);
            dot(g,19-vx,mid-vy,1.1f,paper);
            Font font(L"Microsoft YaHei UI",12.f,FontStyleRegular,UnitPixel);
            StringFormat fmt(StringFormat::GenericTypographic());
            fmt.SetAlignment(StringAlignmentCenter);fmt.SetLineAlignment(StringAlignmentCenter);
            fmt.SetFormatFlags(StringFormatFlagsNoWrap);
            SolidBrush fg(text);
            g.DrawString(ui::caption(label,ui::language.english),-1,&font,PointF(w*.5f+10,mid-.4f),&fmt,&fg);
        });
    }
    void tick(double now){
        if(!hit)return;
        if(first<0)first=now;
        last=now;
        if(!closing){
            if(now-first>=lifetime||(foreground&&foreground!=GetForegroundWindow())||
               (!hotkey&&foreground&&(GetAsyncKeyState(VK_ESCAPE)&0x8000)))end();
            else if(now>=review){
                review=now+.13;
                if(!survey(false))end();
                else if(drag&&dirty)project(cursor);
            }
        }
        if(retry>0&&now>=retry){retry=0;dirty=true;}
        const double show=closing?1:smooth((now-first+.014)/.19);
        const double fade=closing?smooth((now-finish)/.24):0;
        if(dirty||show<1||closing){
            dirty=show<1;
            if(fade>=1||!render(show,fade))close();
        }
    }
};

RailPicker::RailPicker()=default;
RailPicker::~RailPicker()=default;
bool RailPicker::begin(terrain::Window root,bool pink){
    cancel();
    auto s=std::make_unique<State>();
    if(!s->open(reinterpret_cast<HWND>(root),pink))return false;
    state_=std::move(s);
    return true;
}
void RailPicker::cancel(){state_.reset();}
bool RailPicker::active()const{return state_&&state_->hit;}
void RailPicker::tick(double now){
    if(!active())return;
    state_->tick(now);
    if(!state_->hit&&!state_->ready)state_.reset();
}
bool RailPicker::take(terrain::Window& root,Box& screen,unsigned* dpi){
    if(!state_||!state_->ready)return false;
    auto& s=*state_;s.ready=false;
    const bool alive=s.owner();
    if(alive){
        root=reinterpret_cast<terrain::Window>(s.root);
        screen=s.rail;
        if(dpi)*dpi=unsigned(std::lround(96*s.scale));
    }
    if(!s.hit)state_.reset();
    return alive;
}
} // namespace prune
