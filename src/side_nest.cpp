#include "side_nest.h"
#include <windowsx.h>
#include <shellscalingapi.h>
#include "nest_camera.h"
#include <cstring>
namespace prune::world {
namespace gfx {
void setup(gd::Graphics& g){
    g.SetSmoothingMode(gd::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(gd::PixelOffsetModeHalf);
    g.SetInterpolationMode(gd::InterpolationModeHighQualityBicubic);
    g.SetTextRenderingHint(gd::TextRenderingHintAntiAliasGridFit);
}
void box(gd::Graphics& g,float x,float y,float w,float h,float r,Ink fill,Ink edge,float stroke){
    if(w<=0||h<=0)return;
    float d=std::min({2*r,w,h});
    gd::GraphicsPath p;
    if(d<=0)p.AddRectangle(gd::RectF(x,y,w,h));
    else {
        p.AddArc(x,y,d,d,180.f,90.f);p.AddArc(x+w-d,y,d,d,270.f,90.f);
        p.AddArc(x+w-d,y+h-d,d,d,0.f,90.f);p.AddArc(x,y+h-d,d,d,90.f,90.f);p.CloseFigure();
    }
    if(fill){gd::SolidBrush b(fill);g.FillPath(&b,&p);}
    if(edge){gd::Pen pen(edge,stroke);g.DrawPath(&pen,&p);}
}
void line(gd::Graphics& g,float x,float y,float xx,float yy,float w,Ink c){
    gd::Pen p(c,w);p.SetLineCap(gd::LineCapRound,gd::LineCapRound,gd::DashCapRound);g.DrawLine(&p,x,y,xx,yy);
}
void dot(gd::Graphics& g,float x,float y,float r,Ink c){
    gd::SolidBrush b(c);g.FillEllipse(&b,x-r,y-r,r*2,r*2);
}
void text(gd::Graphics& g,std::wstring s,float x,float y,float w,float h,float size,Ink c,bool bold,int align){
    gd::Font font(L"Microsoft YaHei UI",size,bold?gd::FontStyleBold:gd::FontStyleRegular,gd::UnitPixel);
    gd::SolidBrush b(c);gd::StringFormat f;
    f.SetLineAlignment(gd::StringAlignmentCenter);f.SetAlignment(gd::StringAlignment(align));
    f.SetFormatFlags(gd::StringFormatFlagsNoWrap);f.SetTrimming(gd::StringTrimmingEllipsisCharacter);
    g.DrawString(s.c_str(),-1,&font,gd::RectF(x,y,w,h),&f,&b);
}
void leaf(gd::Graphics& g,float x,float y,float s,Ink color){
    gd::GraphicsPath p;
    p.AddBezier(x,y,x-s*.08f,y-s*.75f,x+s*.38f,y-s,x+s,y-s);
    p.AddBezier(x+s,y-s,x+s*1.08f,y-s*.34f,x+s*.66f,y,x,y);
    gd::SolidBrush b(color);g.FillPath(&b,&p);
}
}
using namespace gfx;
WindowPixels::~WindowPixels(){clear();}
void WindowPixels::clear(){
    if(old&&dc)SelectObject(dc,old);
    if(image)DeleteObject(image);
    if(dc)DeleteDC(dc);
    dc=nullptr;old=image=nullptr;pixels=nullptr;width=height=0;
}
bool WindowPixels::reserve(int w,int h){
    if(w==width&&h==height&&pixels)return true;
    clear();
    if(w<=0||h<=0||w>6000||h>7000)return false;
    BITMAPINFO info{};auto& b=info.bmiHeader;
    b.biSize=sizeof b;b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
    dc=CreateCompatibleDC(nullptr);
    image=CreateDIBSection(dc,&info,DIB_RGB_COLORS,reinterpret_cast<void**>(&pixels),nullptr,0);
    if(!image||!dc){clear();return false;}
    old=SelectObject(dc,image);width=w;height=h;return true;
}
bool WindowPixels::submit(HWND wnd,int x,int y,BYTE alpha,int cropWidth,int source){
    POINT to{x,y},src{source,0};SIZE sz{cropWidth>0?cropWidth:width,height};BLENDFUNCTION blend{AC_SRC_OVER,0,alpha,AC_SRC_ALPHA};
    return UpdateLayeredWindow(wnd,nullptr,&to,&sz,dc,&src,0,&blend,ULW_ALPHA)!=FALSE;
}
Nest::~Nest(){close();}
void Nest::close(){
    if(mapping)UnmapViewOfFile(mapping);
    if(output)CloseHandle(output);
    mapping=nullptr;output=nullptr;
    if(hwnd&&IsWindow(hwnd)){
        if(shortcutReady&&!verify)UnregisterHotKey(hwnd,208);
        DestroyWindow(hwnd);
    }
    hwnd=nullptr;shortcutReady=false;
}
bool Nest::init(State& s,HWND,bool test){
    state=&s;verify=test;
    WNDCLASSW c{};c.style=CS_DBLCLKS;c.lpszClassName=L"Prune.SideNest";c.hInstance=GetModuleHandleW(nullptr);
    c.lpfnWndProc=proc;c.hCursor=LoadCursorW(nullptr,IDC_HAND);
    if(!RegisterClassW(&c)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    hwnd=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_TOPMOST,
           c.lpszClassName,L"Prune.LittleWorld",WS_POPUP,0,0,1,1,nullptr,nullptr,c.hInstance,this);
    if(hwnd&&backgroundTest(test))omitFromDesktop(hwnd);
    if(!s.prefs.docking){drawer.level=2;drawer.width=float(s.prefs.width);pull.shed=true;}
    if(hwnd)shortcut();
    return hwnd!=nullptr;
}
void Nest::shortcut(){
    if(!hwnd||hotkey==state->prefs.hotkey)return;
    if(shortcutReady&&!verify)UnregisterHotKey(hwnd,208);
    hotkey=state->prefs.hotkey;
    shortcutReady=hotkey!=0&&(verify||RegisterHotKey(hwnd,208,MOD_ALT|MOD_SHIFT|MOD_NOREPEAT,hotkey==1?'N':'P'));
}
void Nest::fit(Monitor m,float visualWidth){
    auto previous=screen;screen=m;
    int oldX=rect.x,oldY=rect.y,oldW=rect.w;
    rect.fit(m.left,m.top,m.right,m.bottom,m.dpi,*state);
    // Keep one target allocation for the whole transition. Only the
    // presentation rectangle eases toward the new square.
    renderSide=rect.w;
    if(visualWidth>0)rect.fit(m.left,m.top,m.right,m.bottom,m.dpi,*state,visualWidth);
    if(floating()){
        pixelHint=-1;
        if(previous.left==m.left&&previous.top==m.top&&previous.right==m.right&&previous.bottom==m.bottom&&
                oldW==rect.w&&xPercent==state->prefs.floatX&&yPercent==state->prefs.floatY){
            rect.x=hintLeft;rect.y=hintTop;
        }else xPercent=-1;
    }else xPercent=-1;
    if(floating())pixelHint=-1;
    else if(top!=m.top||bottom!=m.bottom||rect.h!=surface.height||pixelHint!=state->prefs.doorY)pixelHint=-1;
    else rect.y=pixelY;
    right=m.right;top=m.top;bottom=m.bottom;dpi=m.dpi/96.f;
    dragUnit=float(rect.w)/state->prefs.width;
    if(oldX!=rect.x||oldW!=rect.w||rect.h!=surface.height){dirty=true;haveFrame=false;}
    if(oldY!=rect.y&&!drawer.held)dirty=true;
    if(state->time>=rateCheck){
        rateCheck=state->time+10;
        DEVMODEW mode{};mode.dmSize=sizeof mode;
        if(EnumDisplaySettingsW(nullptr,ENUM_CURRENT_SETTINGS,&mode))refresh=std::clamp(int(mode.dmDisplayFrequency),60,120);
    }
}
namespace {
double clockSeconds(){
    LARGE_INTEGER f,t;
    QueryPerformanceFrequency(&f);QueryPerformanceCounter(&t);
    return double(t.QuadPart)/f.QuadPart;
}
constexpr float limit=90*radian;
// Wrap the angle, never the accumulated drag or its velocity.
float wrapYaw(float a){return std::remainder(a,360*radian);}
constexpr float epsilon=.00045f;
}
bool Nest::turning()const{
    return rotating||returning||std::abs(yawRate)>.001f||std::abs(pitchRate)>.001f||queued>=0||snap>.001f;
}
void Nest::resetAngle(float degrees){
    goalYaw=wrapYaw(degrees*radian);returning=true;yawRate=pitchRate=0;dirty=true;
    if(wake)wake();
}
void Nest::turn(float dt){
    if(rotating){state->prefs.cameraYaw=int(std::round(state->yaw/radian));return;}
    float &a=state->yaw,&b=state->pitch;
    if(returning){
        auto approach=[dt](float& q,float& v,float goal){
            float x=q-goal,u=v+19*x,r=std::exp(-19*dt);
            q=goal+(x+u*dt)*r;
            v=(v-19*u*dt)*r;
            if(std::abs(q-goal)<epsilon&&std::abs(v)<.014f){q=goal;v=0;}
            return q==goal&&v==0;
        };
        bool level=approach(b,pitchRate,0);
        a=goalYaw+wrapYaw(a-goalYaw);
        bool aligned=approach(a,yawRate,goalYaw);
        if(aligned&&level){
            returning=false;dirty=true;
            if(queued>=0){int q=queued;queued=-1;fold(q,true);}
        }
    }else{
        // Integrate both angular velocities without a time step dependency.
        // Brake into the hemisphere limits without bouncing through the floor.
        auto coast=[this,dt](float& q,float& v,float low){
            if(!v)return;
            float decay=std::exp(-6.8f*dt);
            float room=v>0?limit-q:q-low;
            float step=v*(1-decay)/6.8f;
            if(room<.085f)step*=.25f+.75f*smooth(room/.085f);
            q=std::clamp(q+step,low,limit);v*=decay;
            if(std::abs(v)<.006f||q==limit||q==low){v=0;dirty=true;}
        };
        if(yawRate){
            const float decay=std::exp(-6.8f*dt);
            a=wrapYaw(a+yawRate*(1-decay)/6.8f);
            yawRate*=decay;
            if(std::abs(yawRate)<.006f){yawRate=0;dirty=true;}
        }
        coast(b,pitchRate,0);
    }
    state->prefs.cameraYaw=int(std::round(a/radian));
}
int Nest::cornerAt(float x,float y)const{
    if(editLock||view!=2||drawer.level!=2||drawer.moving(*state)||queued>=0)return -1;
    int i=(y>216?2:0)+(x>216);
    if(std::min(x,W-x)<49&&std::min(y,H-y)<49)return i;
    NestCamera camera(*state);
    for(int j=0;j<4;++j){
        for(float z:{-205.f,175.f,207.f}){
            auto pt=camera.project((j&1)?412:20,(j&2)?414:20,z);
            if(std::hypot(x-pt.x,y-pt.y)<32)return j;
        }
    }
    return -1;
}
void Nest::endMove(bool cancelled){
    bodyDrag=false;
    if(cancelled||axis!=3)return;
    auto& p=state->prefs;
    const auto monitor=MonitorFromPoint({dragLeft+rect.w/2,dragTop+rect.h/2},MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(mi),{},{},0};
    Monitor m=screen;
    if(GetMonitorInfoW(monitor,&mi)){
        UINT x=96,y=96;
        if(FAILED(GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&x,&y)))x=96;
        auto rc=mi.rcWork;m={rc.left,rc.top,rc.right,rc.bottom,int(x)};
    }
    p.monitorX=(m.left+m.right)/2;p.monitorY=(m.top+m.bottom)/2;
    int cx=dragLeft+rect.w/2,cy=dragTop+rect.h/2;
    int gapLeft=dragLeft-m.left,gapRight=m.right-(dragLeft+rect.w);
    p.lastDock=gapLeft<=gapRight?-1:1;
    p.docking=0;
    Bounds size;size.fit(m.left,m.top,m.right,m.bottom,m.dpi,*state);
    int dx=std::max(0,m.right-m.left-size.w),dy=std::max(0,m.bottom-m.top-size.h);
    dragLeft=std::clamp(cx-size.w/2,m.left,m.left+dx);
    dragTop=std::clamp(cy-size.h/2,m.top,m.top+dy);
    p.floatX=MulDiv(100,dragLeft-m.left,std::max(1,dx));
    p.floatY=MulDiv(100,dragTop-m.top,std::max(1,dy));
    p.doorY=p.floatY;
    fit(m);
    xPercent=p.floatX;yPercent=p.floatY;
    rect.x=hintLeft=dragLeft;rect.y=hintTop=dragTop;
    if(std::min(gapLeft,gapRight)<=MulDiv(24,m.dpi,96))set(0);
    if(moved)moved();
}
void Nest::fold(int value,bool user){
    auto& p=state->prefs;
    if(value==0&&!p.docking){
        slideFrom=left;p.docking=p.lastDock;p.doorY=p.floatY;
        slideTo=p.docking<0?screen.left:screen.right-rect.w;
        snap=1;
        if(moved)moved();
    }
    drawer.set(value,state->time,user);dirty=true;
    if(wake)wake();
}
void Nest::set(int value,bool user){
    corner=-1;queued=-1;
    value=value==2?2:0;
    if(!value&&drawer.width>=state->prefs.width-.5f){
        if(std::abs(state->yaw)+state->pitch>epsilon){
            queued=0;resetAngle();return;
        }
    }
    if(value==2){
        if(drawer.width<gripWidth+1){
            state->yaw=state->pitch=0;
            state->prefs.cameraYaw=0;
        }
        edgeReach=0;
    }
    returning=false;yawRate=pitchRate=0;
    fold(value,user);
}
Point Nest::port()const{
    const auto d=doorFor(*state);
    auto pt=view==2?NestCamera(*state).project(d.x>216?424.f:8.f,412,36):d;
    if(view==0){
        if(edgeReach>0&&leaf.span>0)return {leaf.edge,leaf.base};
        const float offset=gripWidth*dragUnit-4*scale;
        return {leftDock()?screen.left+offset:right-offset,origin+410*scale};
    }
    return {left-inset()+pt.x*scale,origin+pt.y*scale};
}
LRESULT CALLBACK Nest::proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto* n=reinterpret_cast<Nest*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(msg==WM_NCCREATE){
        n=static_cast<Nest*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(n));
    }
    if(!n)return DefWindowProcW(w,msg,wp,lp);
    int px=GET_X_LPARAM(lp),py=GET_Y_LPARAM(lp);
    auto signal=[&](Pointer what){
        if(n->input)n->input(what,px/n->scale,py/n->scale);
        n->dirty=true;if(n->wake)n->wake();
    };
    auto& d=n->drawer;
    // A painted stem can only be moved up and down. Keep both the
    // transparent gutter and the gaps between leaves available to Windows.
    auto onStem=[&](int x,int y){
        if(n->view||d.level||!n->pull.nearEdge||n->peeking||n->edgeReach>0||
           !n->haveFrame||!n->surface.pixels||x<0||x>=n->visibleWidth||y<0||y>=n->surface.height)
            return false;
        int u=n->leftDock()?x:n->visibleWidth-1-x;
        return u<gripWidth*n->dragUnit&&n->surface.pixels[4*(n->surface.width*y+n->inset()+x)+3]>=48;
    };
    switch(msg){
    case WM_NCHITTEST:
        if(!n->pressed&&!d.level&&!n->view)
            return (n->ringHit(px-n->left,py-n->origin)||onStem(px-n->left,py-n->origin))?HTCLIENT:HTTRANSPARENT;
        break;
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_CLOSE:n->set(0);return 0;
    case WM_HOTKEY:signal(Shortcut);return 0;
    case WM_KEYDOWN:if(wp==VK_ESCAPE)signal(Dismiss);return 0;
    case WM_RBUTTONUP:signal(Right);return 0;
    case WM_MOUSEWHEEL:px=GET_WHEEL_DELTA_WPARAM(wp)>0?1:-1;px*=4;signal(Wheel);return 0;
    case WM_LBUTTONDBLCLK:
        if(n->cornerAt(px/n->scale,py/n->scale)>=0){
            n->rotating=n->pressed=false;n->resetAngle();
            if(GetCapture()==w)ReleaseCapture();
            return 0;
        }
        [[fallthrough]];
    case WM_LBUTTONDOWN:{
        bool handle=!d.level&&n->ringHit(px,py);
        if(!d.level&&((!handle&&!onStem(px,py))||d.moving(*n->state)))return 0;
        n->pressed=true;SetCapture(w);
        n->axis=0;n->startY=n->origin+py;n->startTop=n->origin;
        n->grabPX=n->left+px;n->grabPY=n->origin+py;n->startLeft=n->left;
        float x=px/n->scale,y=py/n->scale;
        int corner=n->cornerAt(x,y);
        bool beam=NestCamera(*n->state).beam(x,y);
        const bool flat=std::cos(n->state->yaw)*std::cos(n->state->pitch)>.998f;
        bool rail=flat&&std::min({x,y,W-x,H-y})<18;
        bool leading=flat&&!n->floating()&&(n->leftDock()?W-x:x)<24;
        if(corner>=0){
            n->corner=corner;n->rotating=true;n->turned=n->returning=false;
            n->orbitX=n->left+px;n->orbitY=n->origin+py;n->orbitPitch=n->state->pitch;n->recentAngle=n->orbitYaw=n->state->yaw;
            n->yawRate=n->pitchRate=0;n->lastOrbit=clockSeconds();
        }else if(n->view==2&&d.level==2&&!n->editLock&&!d.moving(*n->state)&&
                 (beam||(rail&&!leading))&&n->queued<0){
            n->bodyDrag=true;n->dragLeft=n->left;n->dragTop=n->origin;
            n->yawRate=n->pitchRate=0;n->returning=false;n->queued=-1;
            n->corner=-1;
        }else if(n->view==0||(leading&&!n->editLock)){
            if(n->view==0){
                if(handle)n->pull.press();
                else n->axis=2;
                n->pull.beginSlide(n->origin);n->state->yaw=n->state->pitch=n->edgeReach=0;
                // The transparent gutter under the flipped ring is not part
                // of the drawer. A full pull must land on the original rail.
                if(!n->leftDock())n->startLeft=n->screen.right-int(std::lround(gripWidth*n->dragUnit));
                n->dirty=true;
            }else if(std::abs(n->state->yaw)+n->state->pitch>epsilon){
                n->set(0);n->pressed=false;ReleaseCapture();return 0;
            }
            d.begin((n->left+px)/n->dragUnit*(n->leftDock()?-1:1));
        }else signal(Press);
        if(n->wake)n->wake();
        return 0;
    }
    case WM_MOUSELEAVE:
        if(!n->pressed&&n->editLock&&n->input){
            n->input(MovePointer,-1,-1);
            if(n->wake)n->wake();
        }
        if(!n->pressed&&n->corner>=0){
            n->corner=-1;n->dirty=true;if(n->wake)n->wake();
        }
        return 0;
    case WM_MOUSEMOVE:
        if(!n->pressed&&n->view==2){
            if(n->editLock&&n->input){
                // Offscreen input comes from the verifier. Observing the
                // real cursor there would immediately post a spurious leave.
                if(!n->verify){
                    TRACKMOUSEEVENT leave{sizeof(leave),TME_LEAVE,w,0};TrackMouseEvent(&leave);
                }
                n->input(MovePointer,px/n->scale,py/n->scale);
                if(n->wake)n->wake();
                return 0;
            }
            n->cursor={px/n->scale,py/n->scale};n->cursorAt=n->state->time;
            int j=n->cornerAt(n->cursor.x,n->cursor.y);
            if(j!=n->corner){
                n->corner=j;n->dirty=true;if(n->wake)n->wake();
                TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,w,0};TrackMouseEvent(&t);
            }
            if(j>=0)SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));
        }
        if(n->pressed){
            if(n->rotating){
                float dx=(n->left+px-n->orbitX)/n->scale;
                float dy=(n->origin+py-n->orbitY)/n->scale;
                if(!n->turned&&std::hypot(dx,dy)<2)return 0;
                n->turned=true;
                double stamp=clockSeconds();
                float dt=float(std::clamp(stamp-n->lastOrbit,.001,.15));
                auto drag=[dt](float& q,float& rate,float target,float lo){
                    float next=std::clamp(target,lo,limit);
                    float speed=std::clamp((next-q)/dt,-4.2f,4.2f);
                    rate+=(speed-rate)*(1-std::exp(-dt*30));
                    q=next;
                };
                const float target=wrapYaw(n->orbitYaw+dx*(radian*.30f));
                const float speed=std::clamp(wrapYaw(target-n->state->yaw)/dt,-4.2f,4.2f);
                n->yawRate+=(speed-n->yawRate)*(1-std::exp(-dt*30));
                n->state->yaw=target;
                drag(n->state->pitch,n->pitchRate,n->orbitPitch+dy*(radian*.32f),0);
                n->lastOrbit=stamp;
                n->dirty=true;
                if(n->wake)n->wake();
            }else if(n->bodyDrag){
                int dx=n->left+px-n->grabPX,dy=n->origin+py-n->grabPY;
                if(n->axis||std::abs(dx)+std::abs(dy)>3){
                    n->axis=3;n->dragLeft=n->startLeft+dx;n->dragTop=n->startTop+dy;
                    n->followDrag();
                }
            }else if(d.held){
                const auto sx=(n->left+px)/n->dragUnit*(n->leftDock()?-1:1);
                float dx=sx-d.dragX,dy=(n->origin+py-n->startY)/n->dpi;
                if(!n->axis&&std::max(std::abs(dx),std::abs(dy))>=4)
                    n->axis=std::abs(dy)>std::abs(dx)?2:1;
                if(d.initial>=n->state->prefs.width-1&&(n->axis==2||(n->axis==1&&dx<0))){
                    // Pull the free side away from a dock to move the whole room.
                    // Pushing that same rail back toward the dock closes it.
                    d.held=false;n->bodyDrag=true;n->axis=3;
                    n->dragLeft=n->startLeft+n->left+px-n->grabPX;
                    n->dragTop=n->startTop+n->origin+py-n->grabPY;
                    n->followDrag();if(n->wake)n->wake();return 0;
                }
                if(n->axis==2){
                    int span=std::max(1,n->bottom-n->top-n->rect.h);
                    n->pixelY=std::clamp(n->startTop+(n->origin+py-n->startY),n->top,n->top+span);
                    n->pull.slide(n->pixelY,n->dragUnit);
                    n->pixelHint=n->state->prefs.doorY=MulDiv(100,n->pixelY-n->top,span);
                }else if(n->axis==1){
                    d.drag(sx,n->state->prefs);
                    // The free edge under the finger is the room's actual edge.
                    // Continue the same capture in desktop coordinates at full reveal.
                    if(d.initial<n->state->prefs.width-1&&d.width>=n->state->prefs.width){
                        int px0=int(std::lround(d.initial*n->dragUnit));
                        d.held=false;d.set(2,n->state->time);
                        n->axis=3;n->bodyDrag=true;
                        if(n->leftDock())n->startLeft-=n->rect.w-px0;
                        n->dragLeft=n->startLeft+n->left+px-n->grabPX;
                        n->dragTop=n->startTop;n->grabPY=n->origin+py;
                        n->dirty=true;
                    }
                }
                if(n->axis)n->followDrag();
                if(n->wake)n->wake();
            }else signal(MovePointer);
        }
        return 0;
    case WM_LBUTTONUP:
        if(n->pressed){
            n->pressed=false;
            if(n->rotating){
                n->rotating=false;n->corner=-1;
                float held=float(std::exp(-std::max(0.,clockSeconds()-n->lastOrbit-.020)*29));
                n->yawRate*=held;n->pitchRate*=held;
                if(!n->turned)n->yawRate=n->pitchRate=0;
            }else if(n->bodyDrag)n->endMove();
            else if(d.held){
                if(n->axis==2){d.held=false;if(n->moved)n->moved();}
                else {
                    d.release(n->state->time,n->state->prefs);
                    if(d.level==2&&n->state->invitation)signal(Release);
                    n->set(d.level);
                }
            }else signal(Release);
            n->axis=0;n->dirty=true;if(n->wake)n->wake();
            if(GetCapture()==w)ReleaseCapture();
        }
        return 0;
    case WM_CAPTURECHANGED:case WM_CANCELMODE:
        if(n->pressed){
            n->pressed=false;
            if(n->bodyDrag)n->endMove(true);
            else if(n->rotating){n->rotating=false;n->yawRate=n->pitchRate=0;n->corner=-1;}
            else if(d.held&&n->axis==2){d.held=false;if(n->moved)n->moved();}
            else if(d.held){d.held=false;d.velocity=0;}
            else if(n->cancel)n->cancel();
            n->axis=0;n->dirty=true;if(n->wake)n->wake();
        }
        return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
bool Nest::enableCapture(){
    if(mapping)return true;
    if(!verify)return false;
    output=FrameCapture::create(L"Nest",24+4096*1536*4);
    if(!output)return false;
    mapping=static_cast<LONG*>(MapViewOfFile(output,FILE_MAP_WRITE,0,0,0));return mapping;
}
void Nest::publish(){
    if(!mapping||size_t(visibleWidth)*surface.height>4096*1536)return;
    InterlockedIncrement(mapping);mapping[1]=visibleWidth;mapping[2]=surface.height;
    mapping[3]=left;mapping[4]=origin;mapping[5]=view;
    if(visibleWidth==surface.width)
        std::memcpy(mapping+6,surface.pixels,surface.width*surface.height*4);
    else for(int row=0;row<surface.height;++row)
        std::memcpy(mapping+6+row*visibleWidth,surface.pixels+(row*surface.width+inset())*4,visibleWidth*4);
    InterlockedIncrement(mapping);
}
void Nest::followDrag(){
    if(!haveFrame||!revealed||(!drawer.held&&!bodyDrag)||surface.width!=rect.w)return;
    LARGE_INTEGER freq,stamp;
    QueryPerformanceFrequency(&freq);QueryPerformanceCounter(&stamp);
    double now=double(stamp.QuadPart)/freq.QuadPart;
    // On rapid drags submit the latest completed DIB, without blocking the
    // cursor on another round-trip through the D3D picking/animation pass.
    if(!bodyDrag&&now-lastSlide<.54/refresh)return;
    // A stale cropped ring must never be scaled into an empty room.
    if(pull.visible()||drawer.width<gripWidth+90||priorWidth<gripWidth+90){
        dirty=true;return;
    }
    if(!view&&drawer.width>gripWidth+.5f){dirty=true;return;}
    const int w=cropWidth();
    int y=bodyDrag?dragTop:axis==2?pixelY:rect.y;
    int x=bodyDrag?dragLeft:leftDock()?screen.left:right-w;
    if(w==visibleWidth&&origin==y&&x==left)return;
    if(bodyDrag&&visibleWidth==w){
        if(!SetWindowPos(hwnd,nullptr,x,y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE))return;
    }else if(!surface.submit(hwnd,x,y,255,w,leftDock()?rect.w-w:0))return;
    lastSlide=now;visibleWidth=w;left=x;origin=y;
    int next=drawer.width<=gripWidth+.5f?0:2;
    if(next!=view)dirty=true;
    view=next;
    publish();
}
void Nest::dynamics(float dt,int x,int y){
    if(dt<=0)return;
    strike=std::max(0.f,strike-dt);
    float px=bodyDrag?float(x-startLeft):0,py=bodyDrag?float(y-startTop):0;
    if(bodyDrag){
        // Use total pointer travel. followDrag can have already submitted
        // several intermediate positions between two physics ticks.
        px=(px-cursorDrag.x)/scale;py=(py-cursorDrag.y)/scale;
        cursorDrag={float(x-startLeft),float(y-startTop)};
    }else cursorDrag={};
    auto damp=[dt](float dx,float& v,float& amount,float& speed){
        float target=std::clamp(dx/std::max(.006f,dt),-1900.f,1900.f);
        float dv=(target-v)*(1-std::exp(-dt*22));
        v+=dv;
        speed=std::clamp(speed-dv*.044f,-37.f,37.f);
        for(float t=std::min(.15f,dt);t>0;){
            float h=std::min(t,.007f);t-=h;
            speed+=(-213*amount-13.6f*speed)*h;
            amount=std::clamp(amount+h*speed,-1.f,1.f);
        }
        if(std::abs(speed)+std::abs(amount)+std::abs(v)<.002f)v=amount=speed=0;
    };
    damp(px,oldVX,weightX,rateX);damp(py,oldVY,weightY,rateY);
    if(responding()||std::abs(px)+std::abs(py)>.001f)dirty=true;
    float angle=std::acos(std::clamp(std::cos(state->yaw)*std::cos(state->pitch),-1.f,1.f));
    if(!stripped&&angle>.023f){
        stripped=true;pluck=flowers;
        if(flowers>.02f&&drawer.width>state->prefs.width-1)++shedFrame;
        flowers=0;dirty=true;
    }
    if(stripped&&angle<.009f&&!rotating){stripped=false;heldAge=0;}
    if(!stripped){
        float travel=drawer.width-gripWidth;
        if(travel<25){flowers=heldAge=0;}
        else if((!drawer.level&&!drawer.held)||travel<130){
            float before=flowers;
            flowers=std::min(flowers,smooth((travel-25)/105));
            if(flowers!=before)dirty=true;
        }
        else if(flowers<1&&travel>44){
            heldAge+=dt;
            flowers=std::min(smooth((travel-25)/105),smooth((heldAge-.08f)/.56f));
            dirty=true;
        }
    }
}
void Nest::update(float dt,bool suppress,bool motion,int hz){
    if(!hwnd)return;
    auto& s=*state;
    if(suppress){
        pull.reset();
        if(revealed){ShowWindow(hwnd,SW_HIDE);revealed=false;dirty=true;}
        return;
    }
    if(drawer.level&&!verify){
        bool key=(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0;
        if(key&&!escape&&!petMenuOpen&&input)input(Dismiss,0,0);
        escape=key;
    }else escape=false;
    bool cameraFrame=turning();
    turn(dt);
    if(snap>0){
        float span=std::abs(slideFrom-slideTo)/std::max(.01f,dragUnit);
        float duration=span<1?0.f:.12f+.32f*std::min(1.f,span/600);
        snap=duration>0?std::max(0.f,snap-std::min(dt,.036f)/duration):0.f;
    }
    // Sample the thin edge at a gentler speed. Substep the same spring in
    // both directions, even when animation wakes from the 20 Hz idle rate.
    // Manual travel stays 1:1. A stall cannot skip the entire hand-over.
    const float initialTravel=drawer.width-gripWidth;
    for(float rest=std::min(dt,initialTravel<90?.026f:.043f);rest>0;){
        float h=std::min(.004f,rest);rest-=h;
        float ramp=smooth((drawer.width-gripWidth-4)/94);
        float speed=drawer.level?.44f:.58f;
        float dock=drawer.level?1.f:1-smooth(snap/.32f);
        if(dock>0)drawer.tick(h*dock*(speed+(1-speed)*ramp),s);
    }
    float impulse=std::clamp((drawer.width-priorWidth)/std::max(.004f,dt)/1750,-1.f,1.f);
    priorWidth=drawer.width;
    // Under-damped weight transfer. Leave the geometry and floor locked.
    for(float rem=std::min(dt,.15f);rem>0;){
        const float step=std::min(.008f,rem);
        swayRate+=((impulse-inertia)*230-20*swayRate)*step;
        inertia+=step*swayRate;rem-=step;
    }
    // A single fixed-size scene slides behind the edge of the work area.
    // Only the submitted crop changes width. Geometry, projection and grip stay put.
    const bool sliding=drawer.moving(s);
    if(pull.grow(dt))dirty=true;
    if(pull.unfold(dt,drawer.width-gripWidth,drawer.level||drawer.held))dirty=true;
    if(drawer.width>=gripWidth+52){
        if(pull.visible())dirty=true;
        pull.reset();
    }else if(!drawer.level&&!drawer.held){
        POINT pt=sample;
        if(!verify&&!GetCursorPos(&pt))pt={-100000,-100000};
        const float u=(leftDock()?pt.x-screen.left:right-pt.x)/dragUnit;
        const float v=(pt.y-rect.y)/dragUnit;
        if(pull.tick(dt,u,v,float(s.prefs.width),freezeVine))dirty=true;
    }
    const float reserve=peeking?leaf.span*1.82f:leaf.span+6*rect.scale;
    const float edge=(drawer.level==0&&!sliding)?edgeReach*reserve:0;
    const int w=std::max(cropWidth(),std::clamp(int(std::round(drawer.width*dragUnit+edge)),1,rect.w));
    const int v=drawer.width<=gripWidth+.5f?0:2;
    const int x=bodyDrag?dragLeft:floating()?rect.x:(leftDock()?screen.left:right-w)+int(std::lround(smooth(snap)*(slideFrom-slideTo)));
    const int y=bodyDrag?dragTop:rect.y;
    dynamics(dt,x,y);
    const bool shifted=visibleWidth!=w||origin!=y||left!=x;
    const bool settling=wasSliding&&!sliding;
    const bool animating=motion&&(v!=0||edgeReach>0);
    int renderHz=sliding?std::min(refresh,90):hz;
    const bool repaint=(shifted&&(!v||edgeReach>0||view!=v||drawer.width<gripWidth+90))||(cameraFrame&&!rotating)||dirty||!haveFrame||settling||(animating&&s.time+.001>=nextPaint);
    wasSliding=sliding;
    if(!repaint&&!shifted&&revealed)return;
    scale=rect.scale;left=x;origin=y;visibleWidth=w;view=v;
    if(!surface.reserve(rect.w,rect.h))return;
    if(repaint){
        gd::Bitmap dst(rect.w,rect.h,rect.w*4,PixelFormat32bppPARGB,surface.pixels);
        gd::Graphics g(&dst);setup(g);
        g.ScaleTransform(rect.w/W,rect.h/H);
        if(paint)paint(g,v);
        haveFrame=true;
        const double step=1./std::max(1,renderHz);
        nextPaint=std::clamp(nextPaint+step,s.time+.2*step,s.time+step);
    }
    if(!surface.submit(hwnd,left,origin,255,w,inset()))return;
    publish();
    if(!revealed){ShowWindow(hwnd,SW_SHOWNOACTIVATE);revealed=true;}
    last=s.time;dirty=false;
}
}
