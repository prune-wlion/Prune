#include "focus.h"
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cstring>
#include <utility>

namespace prune {
namespace {
constexpr float barWidth=268,barHeight=40;
float smooth(float x) { return x*x*(3-2*x); }
// Preserve the current phase across reversals, even on the very first frame.
bool advance(float& value,bool target,float dt,float duration) {
    value=std::clamp(value+(target?dt:-dt)/duration,0.f,1.f);
    return value!=(target?1.f:0.f);
}
int button(float x,float y) {
    if(std::abs(y-20)>13) return 0;
    return std::abs(x-222)<=12?1:std::abs(x-249)<=12?2:0;
}
}

int Badge::hit(POINT p) const {
    if(!clickable||!visible||!w||!height) return 0;
    return button(p.x*barWidth/w,p.y*barHeight/height);
}
void Badge::release() {
    down=0;
    if(window&&GetCapture()==window) ReleaseCapture();
}
void Badge::enableButtons(bool enabled) {
    if(enabled==clickable) return;
    if(!enabled) release();
    LONG_PTR flags=GetWindowLongPtrW(window,GWL_EXSTYLE);
    SetWindowLongPtrW(window,GWL_EXSTYLE,enabled?flags&~LONG_PTR(WS_EX_TRANSPARENT):flags|WS_EX_TRANSPARENT);
    clickable=enabled;
}
LRESULT CALLBACK Badge::route(HWND bar,UINT msg,WPARAM wp,LPARAM lp) {
    auto& b=*reinterpret_cast<Badge*>(GetWindowLongPtrW(bar,GWLP_USERDATA));
    POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    switch(msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_NCHITTEST:
        ScreenToClient(bar,&p);
        return b.hit(p)?HTCLIENT:HTTRANSPARENT;
    case WM_SETCURSOR:
        if(LOWORD(lp)==HTCLIENT) {
            SetCursor(LoadCursorW(nullptr,IDC_HAND));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        b.down=b.hit(p);
        if(b.down&&!b.testing) SetCapture(bar);
        return 0;
    case WM_LBUTTONUP: {
        const int choice=b.hit(p);
        const bool invoke=choice&&choice==b.down;
        b.release();
        if(invoke) {
            const int command=b.dial.stopwatch?(choice==1?PauseWatch:EndWatch)
                                               :(choice==1?PauseFocus:EndFocus);
            PostMessageW(GetWindow(bar,GW_OWNER),WM_COMMAND,command,0);
        }
        return 0;
    }
    case WM_CAPTURECHANGED: b.down=0; break;
    case WM_CANCELMODE: b.release(); break;
    case WM_NCDESTROY:
        b.window=nullptr;
        SetWindowLongPtrW(bar,GWLP_WNDPROC,LONG_PTR(b.original));
        SetWindowLongPtrW(bar,GWLP_USERDATA,0);
        break;
    }
    return CallWindowProcW(b.original,bar,msg,wp,lp);
}

bool Badge::create(HWND parent,bool stopwatch) {
    window=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT,
        L"STATIC",stopwatch?L"Prune.Stopwatch":L"Prune.Focus",WS_POPUP,0,0,1,1,
        parent,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!window) return false;
    SetWindowLongPtrW(window,GWLP_USERDATA,LONG_PTR(this));
    original=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(window,GWLP_WNDPROC,LONG_PTR(route)));
    if(original) return true;
    DestroyWindow(window);
    window=nullptr;
    return false;
}
bool Badge::present(POINT where,SIZE size,const Dial& value,float time) {
    auto pixels=drawFocus(size.cx,size.cy,value,time,alpha);
    if(pixels.size()!=size_t(size.cx)*size.cy) return false;
    BITMAPINFO bi{};
    bi.bmiHeader={sizeof(BITMAPINFOHEADER),size.cx,-size.cy,1,32,BI_RGB,0,0,0,0,0};
    HDC dc=CreateCompatibleDC(nullptr);
    if(!dc) return false;
    void* data=nullptr;
    HBITMAP bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&data,nullptr,0);
    bool ok=false;
    if(bmp&&data) {
        std::memcpy(data,pixels.data(),pixels.size()*4);
        HGDIOBJ old=SelectObject(dc,bmp);
        POINT src{};
        BLENDFUNCTION blend{AC_SRC_OVER,0,BYTE(std::lround(255*alpha)),AC_SRC_ALPHA};
        ok=UpdateLayeredWindow(window,nullptr,&where,&size,dc,&src,0,&blend,ULW_ALPHA)!=FALSE;
        SelectObject(dc,old);
    }
    if(bmp) DeleteObject(bmp);
    DeleteDC(dc);
    if(ok) {
        ++count;
        if(testing) capture.write(pixels.data(),size.cx,size.cy,alpha);
    }
    return ok;
}

void Badge::close() {
    release();
    capture.hide();
    if(window) DestroyWindow(window);
    window=nullptr;
    visible=animating=clickable=false;
    phase=hover=pause=finish=alpha=0;
}
Badge::~Badge() { close(); }

void Badge::show(void* parent,const Focus& timer,double now,int x,int y,int petHeight,
                 bool top,bool pass,bool verify) {
    if(!timer.state()&&!open()) return;
    Dial value;
    value.state=timer.state();
    value.text=timer.label(now);
    value.rest=timer.rest();
    value.fraction=timer.fraction(now);
    value.round=timer.round();
    update(HWND(parent),std::move(value),now,x,y,petHeight,top,pass,verify,nullptr);
}
void Badge::show(void* parent,const Stopwatch& timer,double now,int x,int y,int petHeight,
                 bool top,bool pass,bool verify,const Badge& avoid) {
    if(!timer.active()&&!open()) return;
    Dial value;
    value.stopwatch=true;
    if(timer.state()==1&&timer.elapsed(now)>0){
        float s=60*timer.fraction(now);
        if(s>59.56f)value.seam=-std::clamp((s-59.56f)/.44f,0.f,1.f);
        else if(s<.42f)value.seam=1-s/.42f;
    }
    value.state=timer.state();
    value.text=timer.label(now);
    value.fraction=timer.fraction(now);
    update(HWND(parent),std::move(value),now,x,y,petHeight,top,pass,verify,&avoid);
}
void Badge::update(HWND parent,Dial value,double now,int x,int y,int petHeight,
                   bool top,bool pass,bool verify,const Badge* avoid) {
    const bool wanted=value.state!=0;
    if(!window) {
        if(!create(parent,value.stopwatch)) return;
        if(backgroundTest(verify)) omitFromDesktop(window);
    }
    if(!open()) previous=began=now;
    const float dt=float(std::max(0.,now-previous));
    previous=now;
    testing=verify;
    const float oldAlpha=alpha;
    animating=advance(phase,wanted,dt,wanted?.38f:.24f);
    alpha=smooth(phase);
    if(!wanted&&phase==0) {
        enableButtons(false);
        if(visible) ShowWindow(window,SW_HIDE);
        capture.hide();
        visible=false;
        hover=pause=finish=0;
        return;
    }
    if(!alpha) return;

    const auto dpi=verify&&testDpi>0?UINT(std::clamp(testDpi,48,576)):GetDpiForWindow(parent);
    const float scale=(dpi?dpi:96)/96.f;
    const SIZE size{LONG(std::lround(barWidth*scale*(.80f+.20f*alpha))),
                    LONG(std::lround(barHeight*scale*(.92f+.08f*alpha)))};
    const int inset=int(std::lround(8*scale*(1-alpha)));
    // Reserve the right-hand area for hover commands. Align the resting
    // strip, rather than its invisible input margin, above the pet.
    POINT dest{x-LONG(std::lround(size.cx*(style<7?.5f:105.f/barWidth))),y-int(petHeight*.61f)-size.cy+inset};
    const LONG centeredX=dest.x;
    MONITORINFO info{};
    info.cbSize=sizeof info;
    if(GetMonitorInfoW(MonitorFromPoint({x,y},MONITOR_DEFAULTTONEAREST),&info)) {
        auto r=info.rcWork;
        // Anchor for the full height so the expanding panel never switches sides.
        const int below=y+int(petHeight*.60f);
        const bool under=y-int(petHeight*.61f)-std::lround((barHeight+2)*scale)<r.top;
        if(under) dest.y=below-inset;
        dest.x=std::max(r.left,std::min(r.right-size.cx,dest.x));
        dest.y=std::max(r.top,std::min(r.bottom-size.cy,dest.y));
        // Keep both hover trays usable when the pets sit next to one another.
        // Prefer stacking on the current side and leave zy under its own bar.
        if(avoid&&avoid->visible&&dest.x<avoid->px+avoid->w&&dest.x+size.cx>avoid->px&&
           dest.y<avoid->py+avoid->height&&dest.y+size.cy>avoid->py) {
            const int higher=std::min(avoid->py,y-int(petHeight*.61f))-size.cy;
            const int lower=std::max(avoid->py+avoid->height,below);
            const bool up=higher>=r.top,down=lower+size.cy<=r.bottom;
            if(up&&(!under||!down)) dest.y=higher;
            else if(down) dest.y=lower;
            else if(avoid->px-size.cx>=r.left) dest.x=avoid->px-size.cx;
            else if(avoid->px+avoid->w+size.cx<=r.right) dest.x=avoid->px+avoid->w;
        }
    }

    float mx=-1000,my=-1000;
    const bool interactive=!pass&&(value.state==1||value.state==2);
    if(interactive) {
        POINT p{};
        if(verify) { mx=float(simulated.x); my=float(simulated.y); }
        else if(GetCursorPos(&p)) {
            mx=(p.x-dest.x)*barWidth/size.cx;
            my=(p.y-dest.y)*barHeight/size.cy;
        }
    }
    // Reclaim the hidden tray's margin at the right screen edge. Slide the
    // strip back into the window before the buttons become clickable.
    const float shift=style==9?std::clamp((centeredX-dest.x)*barWidth/size.cx,0.f,58.f):0.f;
    bool nearby=mx>=0&&mx<barWidth&&my>=0&&my<barHeight;
    if(style>=7) nearby=nearby&&my>=4&&my<36&&((mx>=shift&&mx<=208+shift)||hover>0);
    animating|=advance(hover,nearby,dt,.17f);
    animating|=advance(pause,value.state==2,dt,.18f);
    if(value.state!=3) finish=0;
    else animating|=advance(finish,true,dial.state==3?dt:0,.8f);

    if(wanted) {
        value.pause=smooth(pause);
        value.finish=smooth(finish);
    } else value=dial;
    value.style=style;
    value.hover=smooth(hover);
    value.shift=shift*(1-smooth(std::min(1.f,hover/.63f)));
    value.hot=interactive&&alpha>.85f&&value.hover>.70f?button(mx,my):0;
    if(down&&down!=value.hot) release();
    value.pressed=down;
    enableButtons(value.hot!=0);
    value.force=contactForce*(1-value.hover);
    if(value.force>0)value.touch=std::clamp((contactX-dest.x)*barWidth/size.cx-value.shift,15.f,195.f);
    const bool refresh=value.seam!=dial.seam||value.force!=dial.force||value.touch!=dial.touch||!visible||w!=size.cx||height!=size.cy||oldAlpha!=alpha||
        value.captions.position!=dial.captions.position||value.state!=dial.state||value.text!=dial.text||value.style!=dial.style||
        value.round!=dial.round||value.rest!=dial.rest||value.hover!=dial.hover||value.shift!=dial.shift||
        value.hot!=dial.hot||value.pressed!=dial.pressed||value.pause!=dial.pause||
        value.finish!=dial.finish||(value.fraction!=dial.fraction&&now-last>=.25);
    if(refresh) {
        if(!present(dest,size,value,float(now-began))) { animating=true; return; }
        last=now;
        w=size.cx; height=size.cy;
        dial=std::move(value);
    }
    if(!visible||previousTop!=top||px!=dest.x||py!=dest.y) {
        UINT flags=SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOSIZE;
        if(visible&&previousTop==top) flags|=SWP_NOZORDER;
        if(!SetWindowPos(window,top?HWND_TOPMOST:HWND_NOTOPMOST,dest.x,dest.y,0,0,flags)) return;
        px=dest.x; py=dest.y;
        previousTop=top;
        visible=true;
    }
}
} // namespace prune
