#include "terrain_win.h"
#include "terrain_apps.h"
#include "interior_terrain.h"
#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <string_view>
#include <unordered_map>

namespace prune::terrain {
namespace {
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
constexpr DWORD ranges[][2]={
    {EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND},
    {EVENT_SYSTEM_MENUPOPUPSTART,EVENT_SYSTEM_MENUPOPUPEND},
    {EVENT_SYSTEM_SCROLLINGSTART,EVENT_SYSTEM_SCROLLINGEND},
    {0x8015,0x8015}, // EVENT_OBJECT_CONTENTSCROLLED (also on older SDKs)
    {EVENT_SYSTEM_MOVESIZESTART,EVENT_SYSTEM_MOVESIZEEND},
    {EVENT_SYSTEM_MINIMIZESTART,EVENT_SYSTEM_MINIMIZEEND},
    {EVENT_SYSTEM_DESKTOPSWITCH,EVENT_SYSTEM_DESKTOPSWITCH},
    {EVENT_OBJECT_CREATE,EVENT_OBJECT_REORDER},
    {EVENT_OBJECT_LOCATIONCHANGE,EVENT_OBJECT_LOCATIONCHANGE},
    {EVENT_OBJECT_CLOAKED,EVENT_OBJECT_UNCLOAKED}
};
Box box(RECT r){return {int(r.left),int(r.top),int(r.right),int(r.bottom)};}
UINT railDpi(HWND w){
    UINT x=96,y=96;
    if(FAILED(GetDpiForMonitor(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),MDT_EFFECTIVE_DPI,&x,&y)))x=96;
    return std::clamp(x,72u,384u);
}
bool frameBounds(HWND w,Box& b){
    RECT raw{},frame{};
    if(!GetWindowRect(w,&raw))return false;
    b=box(raw);
    // The desktop physics and the fast path must use the same visible frame.
    if(SUCCEEDED(DwmGetWindowAttribute(w,DWMWA_EXTENDED_FRAME_BOUNDS,&frame,sizeof frame))
       && frame.right>frame.left && frame.bottom>frame.top)b=box(frame);
    return b.width()>0&&b.height()>0;
}
bool same(Box a,Box b){
    return a.left==b.left && a.top==b.top && a.right==b.right && a.bottom==b.bottom;
}
bool overlap(Box a,Box b){
    return a.left<b.right && a.top<b.bottom && a.right>b.left && a.bottom>b.top;
}
bool unchanged(const Snapshot& a,const Snapshot& b){
    return std::equal(a.displays.begin(),a.displays.end(),b.displays.begin(),b.displays.end(),
        [](const Display& x,const Display& y){
            return same(x.screen,y.screen)&&same(x.work,y.work)&&same(x.taskbar,y.taskbar)
                && x.dpi==y.dpi && x.autoHide==y.autoHide && x.fullscreen==y.fullscreen;
        }) && std::equal(a.windows.begin(),a.windows.end(),b.windows.begin(),b.windows.end(),
        [](const WindowInfo& x,const WindowInfo& y){
                return x.hwnd==y.hwnd && x.generation==y.generation && same(x.rect,y.rect)
                    && x.retiring==y.retiring && x.interior==y.interior && x.sliding==y.sliding && x.edges==y.edges && x.host==y.host
                    && std::equal(x.masks.begin(),x.masks.end(),y.masks.begin(),y.masks.end(),same)
                && x.eligible==y.eligible && x.occludes==y.occludes && x.app==y.app;
        });
}

BOOL CALLBACK monitor(HMONITOR handle,HDC,LPRECT,LPARAM data){
    MONITORINFO info{};
    info.cbSize=sizeof info;
    if(!GetMonitorInfoW(handle,&info))return TRUE;
    UINT dx,dy;
    if(FAILED(GetDpiForMonitor(handle,MDT_EFFECTIVE_DPI,&dx,&dy)))dx=96;
    Display d{box(info.rcMonitor),box(info.rcWork),{},int(dx)};
    auto& list=*reinterpret_cast<std::vector<Display>*>(data);
    if(info.dwFlags&MONITORINFOF_PRIMARY)list.insert(list.begin(),d);
    else list.push_back(d);
    return TRUE;
}
void displays(std::vector<Display>& list){
    EnumDisplayMonitors(nullptr,nullptr,monitor,reinterpret_cast<LPARAM>(&list));
    APPBARDATA bar{};
    bar.cbSize=sizeof bar;
    const bool autoHide=SHAppBarMessage(ABM_GETSTATE,&bar)&ABS_AUTOHIDE;
    auto assign=[&](Box r){
        for(auto& d:list){
            Box s=d.screen;
            if(!overlap(r,s))continue;
            d.taskbar={std::max(s.left,r.left),std::max(s.top,r.top),
                       std::min(s.right,r.right),std::min(s.bottom,r.bottom)};
        }
    };
    // ABM_GETTASKBARPOS describes the primary bar. Also locate Explorer's
    // secondary bars and handle a missing appbar response during a shell restart.
    RECT r;
    if(SHAppBarMessage(ABM_GETTASKBARPOS,&bar))assign(box(bar.rc));
    else if(HWND w=FindWindowW(L"Shell_TrayWnd",nullptr);w && GetWindowRect(w,&r))assign(box(r));
    HWND prev=nullptr;
    while((prev=FindWindowExW(nullptr,prev,L"Shell_SecondaryTrayWnd",nullptr)))
        if(GetWindowRect(prev,&r))assign(box(r));
    for(auto& d:list){
        d.autoHide=autoHide;
        if(autoHide)d.work=d.screen;
    }
}

std::wstring executable(DWORD pid){
    HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!h)return {};
    wchar_t path[1024];
    DWORD length=std::size(path);
    const bool ok=QueryFullProcessImageNameW(h,0,path,&length);
    CloseHandle(h);
    if(!ok)return {};
    std::wstring_view name(path,length);
    return std::wstring(name.substr(name.find_last_of(L"\\/")+1));
}
bool transparent(HWND w,DWORD ex){
    if(ex&WS_EX_TRANSPARENT)return true;
    if(!(ex&WS_EX_LAYERED))return false;
    BYTE alpha=255;
    DWORD flags=0;
    if(!GetLayeredWindowAttributes(w,nullptr,&alpha,&flags))
        return ex&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE); // per-pixel overlays
    return (flags&LWA_COLORKEY) || ((flags&LWA_ALPHA) && alpha<200);
}
} // namespace

bool fullscreenOn(const Display& display,const WindowPresentation& window){
    // Test the physical monitor, including the taskbar. A regular maximized
    // window can fill that rectangle when Explorer's taskbar auto-hides.
    if(!window.foreground || window.shell || (window.maximized && (window.style&WS_CAPTION)))return false;
    const Box s=display.screen,b=window.frame;
    // DWM may round a scaled frame edge by one physical pixel.
    return s.width()>0 && s.height()>0 && b.left<=s.left+1 && b.top<=s.top+1 &&
           b.right>=s.right-1 && b.bottom>=s.bottom-1;
}

struct Desktop::State {
    struct Identity {
        DWORD pid=0,thread=0;
        ULONG_PTR atom=0;
        std::uint64_t generation=0;
        std::wstring app;
        bool excluded=false,candidate=false,dead=false,skipInterior=false;
        bool transient=false;
    };
    std::unordered_map<HWND,Identity> known;
    std::uint64_t generation=0;
    Snapshot current;
    DesktopStats stats;
    std::wstring excluded;
    AppList blocked;
    HWND foreground=nullptr;
    // Auto-discovery follows one real foreground host, never a list of all
    // background processes. Manual grants have a separate lifetime.
    HWND requested=nullptr,automatic=nullptr;
    Clock::time_point focusSince{};
    bool ownMenu=false,considerActive=false;
    DWORD own=GetCurrentProcessId(),filter=0;
    bool running=false,dirty=true,refresh=true;
    std::array<HWND,2> supports{};
    unsigned moved=0;
    bool urgent=false;
    Clock::time_point scanned{},monitors{};
    std::array<HWINEVENTHOOK,std::size(ranges)> hooks{};
    inline static thread_local State* first=nullptr;
    State* next=nullptr;

    // Grants are for an exact generation of a window, not an executable
    // name. A separate ticket rejects results from a revoked/reissued grant.
    struct Stroke {
        Window token;
        Box line,client;
        UINT dpi;
        // Pin the perpendicular axis to its nearer client border in DIPs.
        // The two ends retain their fractional position along the other axis.
        Box place(Box c,UINT d)const{
            auto span=[](int p,int from,int length,int to,int size){
                return to+MulDiv(p-from,size,length);
            };
            auto inset=[&](int p,int a,int b,int lo,int hi){
                return p-a<=b-1-p ? lo+MulDiv(p-a,d,dpi):hi-1-MulDiv(b-1-p,d,dpi);
            };
            auto& f=client;
            if(line.width()==1){
                int x=inset(line.left,f.left,f.right,c.left,c.right);
                return {x,span(line.top,f.top,f.height(),c.top,c.height()),
                        x+1,span(line.bottom,f.top,f.height(),c.top,c.height())};
            }
            int y=inset(line.top,f.top,f.bottom,c.top,c.bottom);
            return {span(line.left,f.left,f.width(),c.left,c.width()),y,
                    span(line.right,f.left,f.width(),c.left,c.width()),y+1};
        }
    };
    bool avoidFullscreen=true,contrastEdges=false;
    struct Grant {
        DWORD pid=0;
        std::uint64_t generation=0,ticket=0;
        InteriorTracks geometry;
        std::vector<Stroke> marks;
        bool incomplete=false,opaque=false,covered=false;
        Box base;
        Clock::time_point due{},last{},expires{},burst{},nativeUntil{},proved{};
        Clock::time_point translated{},verified{};
        // One post-release retry for an occupied virtual splitter only.
        Window released=0;
        Clock::time_point releaseUntil{};
        bool releaseRetried=false;
        bool exposed=false,rigid=false,unobstructed=false;
        unsigned monitorDpi=0,windowDpi=0;
        bool visible=false,childMoved=false,settled=false,masksChanged=false;
        std::uint64_t layout=0,requestLayout=0;
        unsigned failures=0,interval=65,empty=0;
        // Geometry and transient transition counts only, never pixels.
        InteriorFrame latest;
        Clock::time_point scrollUntil{},tailLimit{},nextHint{},rowsUntil{},verifyWalls{},checkRide{};
    };
    std::map<HWND,Grant> grants;
    std::uint64_t serial=0;
    InteriorSensor sensor;
    HWND reading=nullptr;
    InteriorSensor motionSensor;
    HWND sampling=nullptr;
    Clock::time_point nextMotion{};
    Clock::time_point nextProbe{};
    bool exposureDirty=false;
    bool republish=false,childPending=false;
    Window owner(Window id)const{
        if(id>>(sizeof(Window)*8-1)){
            for(auto& w:current.windows)if(w.hwnd==id)return w.host;
            return 0;
        }
        return id;
    }
    void cancelRead(HWND w){
        if(reading==w){reading=nullptr;sensor.reset();}
        if(sampling==w){sampling=nullptr;motionSensor.reset();}
    }
    // A short-lived egress pin contains only the published shape under a
    // rider. No HWND observation ticket, UIA object or pixel buffer survives.
    struct Egress {
        WindowInfo pin;
        Box ownerRect;
        std::uint64_t generation;
        Clock::time_point until;
    };
    std::vector<Egress> leaving;
    void retire(HWND w,Clock::time_point now){
        const auto host=Window(w);
        auto owner=std::find_if(current.windows.begin(),current.windows.end(),
            [host](const WindowInfo& a){return a.hwnd==host&&a.eligible;});
        if(owner!=current.windows.end())for(auto& a:current.windows){
            if(a.host!=host||a.retiring||!a.eligible||a.interior==Interior::Popup||
               (a.hwnd!=riding[0]&&a.hwnd!=riding[1]))continue;
            auto pin=a;pin.sliding=false;pin.retiring=true;
            leaving.push_back({std::move(pin),owner->rect,owner->generation,now+1900ms});
        }
        revoke(w);
    }
    void revoke(HWND w){
        if(automatic==w)automatic=nullptr;
        if(w==slide.host)slide={};
        if(grants.erase(w)){cancelRead(w);republish=dirty=true;}
    }
    // Fast path for a virtual splitter, including Chromium's childless
    // content window. The pointer is a constraint, not proof of a rail.
    // Keep querying the provider. Reconcile that answer against positions
    // actually traversed while its asynchronous call was in flight.
    struct Slide {
        HWND host=nullptr;
        Window token=0;
        int grab=0,start=0,low=0,high=0;
        Clock::time_point proved{};
        bool vertical=false,waiting=false;
        int last=0;
    } slide;
    std::array<Window,2> riding{};
    bool pressed=false;
    InteriorTracks::Track* tracked(Grant& g,Window token){
        for(auto& t:g.geometry.tracks)if(t.token==token&&t.type==Interior::Divider)return &t;
        return nullptr;
    }
    void finishSlide(Clock::time_point now){
        if(!slide.host)return;
        auto i=grants.find(slide.host);
        if(i!=grants.end()){
            auto& g=i->second;
            auto* t=tracked(g,slide.token);
            if(!pressed&&t&&t->dragging&&!t->direct&&!t->supplemental&&!slide.waiting&&
               now<g.proved+850ms&&now<slide.proved+500ms){
                g.released=slide.token;
                g.releaseUntil=now+380ms;
                g.releaseRetried=false;
                // A single timeout during capture should not turn the
                // post-release query into a native-only (empty) survey.
                if(g.failures==1)g.nativeUntil=now;
            }
            cancelRead(slide.host);
            g.due=now;g.burst=now+200ms;
        }
        slide={};
    }
    void pointer(int x,int y,bool down,bool resize){
        const auto now=Clock::now();
        const bool start=down&&!pressed;
        pressed=down;
        if(!down){finishSlide(now);return;}
        if(start){
            for(unsigned i=0;i<2;++i){
                HWND root=supports[i];
                auto it=grants.find(root);
                if(!root||it==grants.end()||!riding[i])continue;
                auto& g=it->second;
                auto t=tracked(g,riding[i]);
                if(!t||!g.visible||t->direct||(!filter&&GetForegroundWindow()!=root))continue;
                const auto c=g.geometry.client;
                const int px=x-c.left,py=y-c.top;
                const auto a=t->bounds;
                const bool v=a.height()>a.width();
                const int slop=std::max(5,int(GetDpiForWindow(root))*8/96);
                if(!c.contains(x,y)||px<a.left-(v?slop:0)||px>=a.right+(v?slop:0)||
                   py<a.top-(v?0:slop)||py>=a.bottom+(v?0:slop))continue;
                if(std::any_of(t->masks.begin(),t->masks.end(),[&](Box b){return b.contains(px,py);}))continue;
                if(!filter&&GetAncestor(WindowFromPoint({x,y}),GA_ROOT)!=root)continue;
                const int origin=v?a.left:a.top;
                // Custom Electron cursors cannot be identified by HCURSOR.
                // Until the same divider moves with the pointer, never
                // predict from an ordinary mouse selection.
                g.released=0;
                slide={root,t->token,(v?px:py)-origin,origin,origin,origin,now,v,!resize,origin};
                cancelRead(root);g.due=now+55ms;
                break;
            }
        }
        if(!slide.host)return;
        auto it=grants.find(slide.host);
        if(it==grants.end()||!it->second.visible||now-slide.proved>1250ms||
           (riding[0]!=slide.token&&riding[1]!=slide.token)||
           (!filter&&GetForegroundWindow()!=slide.host)){finishSlide(now);return;}
        auto& g=it->second;
        auto t=tracked(g,slide.token);
        if(!t){finishSlide(now);return;}
        const auto c=g.geometry.client;
        const bool v=slide.vertical;
        Box& a=t->bounds;
        int loc=v?x-c.left:y-c.top;
        int limit=(v?c.width()-a.width():c.height()-a.height())-1;
        int target=std::clamp(loc-slide.grab,1,std::max(1,limit));
        slide.last=target;
        slide.low=std::min(slide.low,target);slide.high=std::max(slide.high,target);
        if(slide.waiting)return;
        const int delta=target-(v?a.left:a.top);
        if(!delta)return;
        if(!t->dragging&&std::abs(target-slide.start)<2)return;
        t->dragging=true;
        if(v){a.left+=delta;a.right+=delta;}
        else{a.top+=delta;a.bottom+=delta;}
        republish=childPending=true;
    }
    bool reconcile(HWND root,Grant& g,InteriorFrame& f,Clock::time_point now,bool failed){
        if(root!=slide.host)return false;
        auto t=tracked(g,slide.token);
        if(!t){slide={};return false;}
        g.due=std::min(g.due,now+110ms);
        if(failed||(!f.requestedUIA&&!t->supplemental)||!same(f.client,g.geometry.client))
            return now-slide.proved<950ms;
        const bool v=slide.vertical;
        const Box a=t->bounds;
        const auto c=g.geometry.client;
        const int slack=std::max(4,int(GetDpiForWindow(root))*4/96);
        for(const auto& part:f.parts){
            if(part.kind!=t->kind||part.direct||part.supplemental!=t->supplemental)continue;
            const Box b=part.rect;
            if(std::abs(b.width()-a.width())>slack||std::abs(b.height()-a.height())>slack)continue;
            if(std::abs(v?b.top-c.top-a.top:b.left-c.left-a.left)>slack)continue;
            const int normal=v?b.left-c.left:b.top-c.top;
            if(normal<slide.low-slack||normal>slide.high+slack)continue;
            if(!part.masks.empty()||!t->masks.empty())break;
            if(slide.waiting){
                if(std::abs(normal-slide.start)<3||slide.high-slide.low<3){
                    if(now-slide.proved<480ms)return true;
                    slide={};return false;
                }
                // Both the measured line and the pointer must travel
                // together; a refresh elsewhere is insufficient.
                if(normal<slide.low-1||normal>slide.high+1)continue;
                slide.waiting=false;
            }
            slide.proved=g.proved=now;g.expires=now+2500ms;g.failures=0;
            slide.low=slide.high=v?a.left:a.top;
            // Do not roll the geometry back by a provider round-trip.
            return true;
        }
        if(f.incomplete&&now-slide.proved<500ms)return true;
        slide={};
        return false;
    }
    // Sweep the real windows once, front to back. The remaining region
    // excludes the union of all occluders, including ineligible windows.
    // A covered grant keeps its strokes, but does not poll an application.
    void exposure(const Snapshot& scene,Clock::time_point now){
        exposureDirty=false;
        if(grants.empty())return;
        for(auto& it:grants)it.second.exposed=it.second.covered=false;
        HRGN open=CreateRectRgn(0,0,0,0),block=CreateRectRgn(0,0,0,0);
        HRGN hidden=CreateRectRgn(0,0,0,0);
        bool valid=open&&block;
        auto combine=[&](Box b,int op){
            if(valid)valid=SetRectRgn(block,b.left,b.top,b.right,b.bottom)&&
                           CombineRgn(open,open,block,op)!=ERROR;
        };
        for(const auto& d:scene.displays)combine(d.work,RGN_OR);
        for(const auto& w:scene.windows){
            if(w.interior!=Interior::None)continue;
            auto it=grants.find(reinterpret_cast<HWND>(w.hwnd));
            if(valid&&it!=grants.end()&&w.eligible&&it->second.generation==w.generation&&
               ((!avoidFullscreen&&it->first!=automatic)||std::none_of(scene.displays.begin(),scene.displays.end(),
                   [&](auto& d){return d.fullscreen&&overlap(d.screen,w.rect);}))){
                RECT r{w.rect.left,w.rect.top,w.rect.right,w.rect.bottom};
                auto& g=it->second;
                g.exposed=RectInRegion(open,&r)!=FALSE;
                g.covered=!g.exposed;
                g.unobstructed=g.exposed&&hidden&&SetRectRgn(block,r.left,r.top,r.right,r.bottom)&&
                    CombineRgn(hidden,block,open,RGN_DIFF)==NULLREGION;
                if(!g.unobstructed)g.rigid=false;
            }
            if(w.occludes)combine(w.rect,RGN_DIFF);
        }
        if(open)DeleteObject(open);
        if(block)DeleteObject(block);
        if(hidden)DeleteObject(hidden);
        for(auto& [root,g]:grants){
            if(g.visible==g.exposed)continue;
            g.visible=g.exposed;
            if(!g.visible){
                cancelRead(root);
                g.released=0;
                g.latest={};g.scrollUntil={};
                g.geometry={};g.settled=false;g.empty=0;g.ticket=++serial;
                g.translated=g.verified={};g.rigid=false;
            }else g.due=now;
            republish=true;
        }
    }
    bool visible(HWND w,const Grant& g)const{
        auto it=known.find(w);
        return it!=known.end() && !it->second.dead && it->second.candidate &&
            !it->second.excluded && !blocked.count(it->second.app) &&
            it->second.generation==g.generation && it->second.pid==g.pid &&
            IsWindowVisible(w) && !IsIconic(w);
    }
    void wake(HWND host){
        auto it=grants.find(host);
        if(it==grants.end())return;
        auto& g=it->second;
        const auto now=Clock::now();
        g.burst=now+180ms;
        g.due=std::min(g.due,std::max(now,g.last+std::chrono::milliseconds(g.interval)));
    }
    static bool getClient(HWND w,Box& out){
        RECT r{};
        if(!GetClientRect(w,&r))return false;
        SetLastError(0);
        if(!MapWindowPoints(w,nullptr,reinterpret_cast<POINT*>(&r),2)&&GetLastError())return false;
        out=box(r);
        return out.width()>0&&out.height()>0;
    }
    // Only direct HWNDs can prove geometry while a host is being resized.
    // Read one bounded sibling list, not a fresh UIA tree per drag frame.
    static std::vector<InteriorPart> verifyChildren(HWND root,const Grant& g,Box c){
        std::vector<std::pair<HWND,Box>> children;
        int budget=96;
        for(HWND w=GetWindow(root,GW_CHILD);w;w=GetWindow(w,GW_HWNDNEXT)){
            if(--budget<0||GetParent(w)!=root)return {};
            if(!IsWindowVisible(w))continue;
            RECT r{};
            if(!GetWindowRect(w,&r))return {};
            if(overlap(c,box(r)))children.emplace_back(w,box(r));
        }
        std::vector<InteriorPart> verified;
        for(auto& t:g.geometry.tracks){
            if(!t.token||!t.direct)continue;
            auto w=reinterpret_cast<HWND>(t.direct);
            DWORD pid=0;
            if(!GetWindowThreadProcessId(w,&pid)||pid!=g.pid)continue;
            auto a=std::find_if(children.begin(),children.end(),[&](auto& e){return e.first==w;});
            if(a==children.end())continue;
            InteriorPart part;
            part.direct=t.direct;part.rect=a->second;
            for(auto& [other,b]:children){
                if(other==w)break; // direct siblings are enumerated front to back
                if(overlap(part.rect,b))part.masks.push_back(b);
            }
            // An old virtual mask may still be present. Preserve coverage
            // until a full sample rather than dropping the entire rail.
            if(!t.native)for(auto m:t.masks){
                Box b{m.left+c.left,m.top+c.top,m.right+c.left,m.bottom+c.top};
                if(overlap(part.rect,b)&&std::none_of(part.masks.begin(),part.masks.end(),[&](auto r){return same(r,b);}))
                    part.masks.push_back(b);
            }
            verified.push_back(std::move(part));
        }
        return verified;
    }
    // A cross-process accessibility walk spans multiple positions during a
    // drag. Recheck *existing* direct children in the client's own coordinates
    // while it moves. No new semantic role is inferred from this evidence.
    void confirmTranslation(HWND root,Grant& g,Clock::time_point now){
        if(g.geometry.tracks.empty()||now>=g.translated+110ms||
           now<g.verified+450ms||now<g.proved+1200ms)return;
        Box before{},after{};
        if(!getClient(root,before)||before.width()!=g.geometry.client.width()||
           before.height()!=g.geometry.client.height())return;
        Box frame{};
        if(!frameBounds(root,frame)||frame.width()!=g.base.width()||frame.height()!=g.base.height()||
           before.left-frame.left!=g.geometry.client.left-g.base.left||
           before.top-frame.top!=g.geometry.client.top-g.base.top)return;
        if(railDpi(root)!=g.monitorDpi||GetDpiForWindow(root)!=g.windowDpi)g.rigid=false;
        std::vector<InteriorPart> live;
        if(std::any_of(g.geometry.tracks.begin(),g.geometry.tracks.end(),
            [](const auto& t){return t.direct&&t.token;}))live=verifyChildren(root,g,before);
        if(!getClient(root,after)||!same(before,after))return; // retry on the next tick
        auto relative=[&](Box b){
            return Box{b.left-before.left,b.top-before.top,b.right-before.left,b.bottom-before.top};
        };
        for(auto& t:g.geometry.tracks){
            if(!t.direct||!t.token)continue;
            auto it=std::find_if(live.begin(),live.end(),[&](const auto& p){return p.direct==t.direct;});
            if(it==live.end()||!same(t.bounds,relative(it->rect))||it->masks.size()>32){
                t.token=0;republish=true;g.due=now;
                continue;
            }
            for(auto& m:it->masks)m=relative(m);
            if(!std::equal(t.masks.begin(),t.masks.end(),it->masks.begin(),it->masks.end(),same)){
                t.masks=std::move(it->masks);republish=true;
            }
        }
        g.verified=now;
    }
    void resize(HWND root,Grant& g,Box client,Box frame){
        g.rigid=false;
        const auto verified=verifyChildren(root,g,client);
        // Resizing one child is not a resize of the entire client. A
        // WinForms split pane, for example, may have no direct HWND. Leave
        // independent virtual siblings on their existing UIA lease while
        // the direct toolbar reflows. A host resize still invalidates them.
        std::vector<InteriorTracks::Track> siblings;
        if(same(g.geometry.client,client))for(const auto& t:g.geometry.tracks){
            if(!t.direct&&t.token&&!t.native)siblings.push_back(t);
        }
        republish|=g.geometry.resizeClient(client,int(GetDpiForWindow(root)),verified);
        for(auto& t:siblings){
            if(g.geometry.tracks.size()>=InteriorTracks::capacity)break;
            g.geometry.tracks.push_back(std::move(t));
        }
        g.base=frame;
        g.expires=Clock::now()+2500ms; // current HWND geometry, never a renewal of a UIA role
        wake(root);
    }
    // Between full samples, translate a verified direct child on its
    // own location events. Never re-enumerate the desktop or call COM
    // here. A change of size, parent, clipping or overlap needs a survey.
    void followChild(HWND root,Grant& g,Clock::time_point now){
        g.childMoved=false;
        if(!g.visible||!visible(root,g))return;
        RECT r{};
        Box c{};
        if(!getClient(root,c))return;
        if(c.width()!=g.geometry.client.width()||c.height()!=g.geometry.client.height())return;
        bool shifted=false,complex=false,reflow=false;
        if(g.masksChanged){
            // Do not drop virtual siblings because a child moved. Add
            // coverage immediately, allow the next survey to uncover it.
            const auto live=verifyChildren(root,g,c);
            for(auto& t:g.geometry.tracks)if(t.direct&&t.token){
                auto it=std::find_if(live.begin(),live.end(),[&](auto& v){return v.direct==t.direct;});
                if(it==live.end()){t.token=0;republish=true;continue;}
                for(auto m:it->masks){
                    m={m.left-c.left,m.top-c.top,m.right-c.left,m.bottom-c.top};
                    if(std::none_of(t.masks.begin(),t.masks.end(),[&](Box p){return same(p,m);})){
                        if(t.masks.size()>=32){t.token=0;republish=true;break;}
                        t.masks.push_back(m);republish=true;
                    }
                }
            }
            g.masksChanged=false;
        }
        const int limit=std::clamp(int(GetDpiForWindow(root))*46/96,35,184);
        for(auto& t:g.geometry.tracks){
            if(!t.token||!t.direct)continue;
            HWND w=reinterpret_cast<HWND>(t.direct);
            DWORD pid=0;
            if(!GetWindowThreadProcessId(w,&pid)||pid!=g.pid||GetParent(w)!=root||
               !IsWindowVisible(w)||!GetWindowRect(w,&r)){
                t.token=0;republish=complex=true;continue;
            }
            const auto a=box(r);
            const Box b{a.left-c.left,a.top-c.top,a.right-c.left,a.bottom-c.top};
            const auto old=t.bounds;
            if(same(old,b))continue;
            if(b.left<0||b.right>c.width()||b.top<0||b.bottom>c.height()||
               std::max(std::abs(b.left-old.left),std::abs(b.top-old.top))>limit){
                t.token=0;republish=complex=true;continue;
            }
            if(b.width()!=old.width()||b.height()!=old.height()||!t.masks.empty()||
               t.kind!=InteriorKind::Toolbar){
                reflow=true;continue;
            }
            int budget=16;
            bool clear=true;
            for(HWND v=GetWindow(root,GW_CHILD);v;v=GetWindow(v,GW_HWNDNEXT)){
                if(!--budget){clear=false;break;}
                if(v==w||!IsWindowVisible(v))continue;
                if(!GetWindowRect(v,&r)||overlap(a,box(r))){clear=false;break;}
            }
            if(!clear){reflow=true;continue;}
            t.bounds=b;shifted=republish=true;
        }
        if(reflow){
            Box frame;
            if(frameBounds(root,frame))resize(root,g,c,frame);
        }
        if(shifted||reflow){
            ++g.layout;
            // A long gesture still needs periodic resynchronization with
            // UIA. Avoid an extra accessibility call on every location event.
            if(!complex){
                bool virtualPeer=std::any_of(g.geometry.tracks.begin(),g.geometry.tracks.end(),
                    [](const auto& t){return !t.direct;});
                g.due=virtualPeer?std::min(g.due,now+95ms):std::min(now+115ms,g.last+650ms);
            }
        }
    }
    // Compose from front to back. Siblings clip only their own structural
    // layer. Higher top-level windows clip it through Graph::build as usual.
    void compose(Snapshot& scene){
        republish=false;
        std::vector<WindowInfo> list;
        stats.contrastTracks=0;
        for(auto& w:scene.windows){
            if(w.interior!=Interior::None)continue;
            auto key=reinterpret_cast<HWND>(w.hwnd);
            auto grant=grants.find(key);
            if(grant!=grants.end()&&w.eligible&&grant->second.generation==w.generation){
                auto& g=grant->second;
                if(g.visible&&!g.geometry.tracks.empty()&&
                   (g.base.width()!=w.rect.width()||g.base.height()!=w.rect.height())){
                    Box client{};
                    if(visible(key,g)&&getClient(key,client))resize(key,g,client,w.rect);
                }
                const auto c=g.geometry.client;
                if(g.visible&&g.base.width()==w.rect.width()&&g.base.height()==w.rect.height()){
                    const int x=w.rect.left-g.base.left,y=w.rect.top-g.base.top;
                    if((x||y)&&!g.geometry.tracks.empty()){
                        g.translated=Clock::now();
                        // A full sample immediately after the motion ends
                        // replaces the temporary direct-child confirmation.
                        g.due=std::min(g.due,g.translated+95ms);
                    }
                    g.geometry.client={c.left+x,c.top+y,c.right+x,c.bottom+y};
                    g.base=w.rect;
                    g.geometry.append(list,w.hwnd,g.geometry.client);
                    for(const auto& t:g.geometry.tracks)stats.contrastTracks+=t.token&&t.supplemental;
                }else if(g.visible)wake(key);
                if(g.visible&&!g.marks.empty()){
                    Box area{};
                    const UINT dpi=railDpi(key);
                    if(dpi&&getClient(key,area))for(const auto& mark:g.marks){
                        const auto r=mark.place(area,dpi);
                        if(r.left<area.left||r.right>area.right||r.top<area.top||r.bottom>area.bottom||
                           std::max(r.width(),r.height())<24)continue;
                        const unsigned sides=mark.line.width()==1?West|East:Rail|Lip;
                        list.push_back({mark.token,mark.token,r,{},true,false,Interior::Marked,w.hwnd,sides});
                    }
                }
            }
            if(grant==grants.end()&&w.eligible)for(auto& l:leaving){
                if(l.pin.host!=w.hwnd||l.generation!=w.generation||!same(l.ownerRect,w.rect))continue;
                if(std::any_of(scene.displays.begin(),scene.displays.end(),
                    [&](const Display& d){return d.fullscreen&&overlap(d.screen,l.pin.rect);}))continue;
                list.push_back(l.pin); // normal z clipping still applies
            }
            list.push_back(std::move(w));
        }
        scene.windows=std::move(list);
    }
    void activity(HWND host,bool wheel,bool hint=false){
        auto it=grants.find(host);
        if(it==grants.end()||!it->second.visible||host!=GetForegroundWindow())return;
        auto& g=it->second;
        const auto now=Clock::now();
        if(hint&&now<g.nextHint)return;
        if(hint)g.nextHint=now+850ms;
        if(!filter&&contrastEdges){
            if(now>=g.scrollUntil)nextMotion=now;
            g.scrollUntil=std::max(g.scrollUntil,now+(wheel?540ms:hint?125ms:225ms));
            g.tailLimit=now+1600ms;
            if(wheel)g.rowsUntil=g.tailLimit;
            else if(!hint)g.rowsUntil={};
        }
        // Accessibility-only mode also gets an early refresh after a scroll.
        g.due=std::min(g.due,std::max(now+55ms,g.last+std::chrono::milliseconds(g.interval)));
    }
    bool following()const{
        if(sampling)return true;
        if(filter||!contrastEdges||grants.empty()||slide.host)return false;
        auto it=grants.find(foreground);
        return it!=grants.end()&&it->second.scrollUntil>Clock::now()&&it->second.visible;
    }
    bool maySample(HWND root,const Grant& g)const{
        return !filter&&contrastEdges&&g.visible&&!slide.host&&root==foreground&&
            root==GetForegroundWindow()&&visible(root,g)&&
            std::none_of(current.displays.begin(),current.displays.end(),
                       [&](auto& d){return d.fullscreen&&overlap(d.screen,g.base);});
    }
    void motion(Clock::time_point now){
        if(sampling){
            auto it=grants.find(sampling);
            if(it==grants.end()||!maySample(sampling,it->second)){
                sampling=nullptr;motionSensor.reset();return;
            }
            InteriorFrame sample;
            if(!motionSensor.poll(sample))return;
            HWND root=sampling;
            sampling=nullptr;
            auto& g=it->second;
            Box c{},b{};
            if(sample.generation==g.ticket&&sample.pid==g.pid&&sample.root==Window(root)&&
               !sample.timedOut&&GetTickCount64()-sample.sampledMs<=135&&
               getClient(root,c)&&same(c,sample.client)&&same(c,g.geometry.client)&&
               frameBounds(root,b)&&same(b,g.base)&&sample.sampledMs>=g.latest.sampledMs){
                ++stats.motionSamples;stats.motionUs+=sample.elapsedUs;
                if(!sample.rowsOnly)g.verifyWalls=now+76ms;
                else ++stats.rowSamples;
                const bool changed=g.geometry.acceptMotion(sample,int(GetDpiForWindow(root)),serial);
                // Recheck a missing contact promptly even outside a wheel
                // burst (e.g. a touchpad coasting without raw wheel events).
                if(std::any_of(g.geometry.tracks.begin(),g.geometry.tracks.end(),
                    [](const auto& t){return t.missingSince!=0;}))
                    g.scrollUntil=std::max(g.scrollUntil,now+110ms);
                republish|=changed;
                // A touchpad can coast after the last wheel packet. Keep
                // measuring only while verified supports continue to move.
                bool ridingMotion=false;
                if(changed)for(const auto& t:g.geometry.tracks)if(t.token&&t.supplemental&&(t.dx||t.dy)){
                    if(t.token==riding[0]||t.token==riding[1])ridingMotion=true;
                    if(now<g.tailLimit)g.scrollUntil=std::max(g.scrollUntil,std::min(g.tailLimit,now+145ms));
                }
                if(ridingMotion)g.scrollUntil=std::max(g.scrollUntil,now+155ms);
                g.latest=std::move(sample);
                g.expires=now+2500ms;
            }else ++stats.discardedMotion;
        }
        if(now<nextMotion||slide.host||filter||!contrastEdges)return;
        auto it=grants.find(foreground);
        if(it==grants.end())return;
        auto& g=it->second;
        // Precision touchpads, keyboard scrolling and kinetic tails may not
        // emit a raw wheel packet. Probe only an occupied painted support
        // of the visible foreground, then accelerate on actual movement.
        if(now>=g.scrollUntil){
            if(now<g.checkRide||(!riding[0]&&!riding[1]))return;
            g.checkRide=now+150ms;
            if(std::none_of(g.geometry.tracks.begin(),g.geometry.tracks.end(),[&](const auto& t){
                return t.token&&t.supplemental&&(t.token==riding[0]||t.token==riding[1]);
            }))return;
        }
        if(!maySample(foreground,g)||now<g.translated+85ms||!g.geometry.client.width())return;
        const Window id=Window(foreground);
        const bool riding=supports[0]==foreground||supports[1]==foreground;
        auto prior=now<g.rowsUntil&&now<g.verifyWalls?&g.latest:nullptr;
        if(motionSensor.request(id,g.pid,g.ticket,false,id,true,true,prior,g.geometry.watch(this->riding[0],this->riding[1]))){
            sampling=foreground;
            nextMotion=now+(riding?14ms:35ms);
            g.checkRide=now+150ms;
        }
    }
    bool service(Clock::time_point now){
        childPending=false;
        const auto n=leaving.size();
        leaving.erase(std::remove_if(leaving.begin(),leaving.end(),[&](const Egress& g){
            const auto& a=g.pin;
            if(now>=g.until||(a.hwnd!=riding[0]&&a.hwnd!=riding[1])||grants.count(HWND(a.host)))return true;
            return std::none_of(current.windows.begin(),current.windows.end(),[&](const WindowInfo& w){
                return w.hwnd==a.host&&w.generation==g.generation&&w.eligible&&same(w.rect,g.ownerRect);
            });
        }),leaving.end());
        if(n!=leaving.size())republish=true;
        if(grants.empty()&&!republish)return false;
        if(exposureDirty)exposure(current,now);
        for(auto& [root,g]:grants)if(g.childMoved)followChild(root,g,now);
        motion(now);
        InteriorFrame f;
        if(reading&&sensor.poll(f)){
            reading=nullptr;
            auto key=reinterpret_cast<HWND>(f.root);
            auto it=grants.find(key);
            if(it!=grants.end()&&it->second.ticket==f.generation&&it->second.pid==f.pid){
                auto& g=it->second;
                ++stats.samples;stats.probeUs+=f.elapsedUs;
                Box client{},frame{},check{};
                const bool late=GetTickCount64()-f.sampledMs>375;
                const bool failed=f.timedOut||late;
                // Electron can miss one bounds query while committing a
                // resize. Only a measured, still occupied divider qualifies.
                // UIA may return an empty cache instead of an error at
                // its 100 ms transaction limit. Fast negative surveys
                // still win immediately.
                const bool stalled=failed||(f.parts.empty()&&(f.incomplete||f.elapsedUs>=95000));
                const bool held=key==slide.host;
                const Window token=held?slide.token:g.released;
                const auto* divider=token?tracked(g,token):nullptr;
                const bool retry=stalled&&!late&&f.requestedUIA&&divider&&divider->dragging&&
                    !divider->direct&&!divider->supplemental&&
                    (held?(!slide.waiting&&!g.failures&&now<g.proved+850ms&&now<slide.proved+500ms):
                          (!g.releaseRetried&&now<g.releaseUntil))&&
                    (riding[0]==token||riding[1]==token)&&g.visible&&visible(key,g)&&
                    (filter||GetForegroundWindow()==key)&&getClient(key,check)&&
                    same(check,g.geometry.client)&&same(f.client,check);
                if(failed)++stats.timeouts;
                if(failed&&!retry){
                    g.failures=std::min(4u,g.failures+1);
                    g.nativeUntil=now+std::chrono::seconds(1<<(g.failures-1));
                    g.due=now+350ms;
                    // A provider timeout does not mean a native toolbar has
                    // vanished. Keep only freshly verified direct HWNDs.
                    f.parts=std::move(f.fallback);
                    f.timedOut=false;
                }
                if(retry){
                    // Keep the last bounds without refreshing their lifetime.
                    // Let the first provider call unwind. An immediate
                    // second read can hit the same in-flight transaction.
                    if(held){
                        // Normal 1 s backoff outlasts the 950 ms drag
                        // lease. Permit one earlier survey per actual
                        // confirmation. Repeated stalls still back off.
                        g.failures=1;
                        g.due=now+110ms;
                    }else{
                        g.releaseRetried=true;
                        g.due=std::max(now+16ms,g.releaseUntil-150ms);
                    }
                }else if(reconcile(key,g,f,now,failed)){
                    g.due=now+110ms;
                }else if(g.translated>=g.last&&!g.geometry.tracks.empty()){
                    // This sample straddled a translation, even if the mouse
                    // reversed and both endpoint rectangles happen to match.
                    g.due=now+95ms;
                }else if(!failed&&g.requestLayout!=g.layout&&now<g.proved+1500ms){
                    // A UIA sibling list spans several cross-process calls.
                    // Never overwrite a newer, live HWND position with it.
                    g.due=std::min(g.due,now+115ms);
                }else if(!late&&g.visible&&visible(key,g)&&getClient(key,client)&&
                   same(f.client,client)&&frameBounds(key,frame)&&getClient(key,check)&&same(client,check)){
                    g.base=frame;
                    if(failed||!f.requestedUIA){
                        const auto checked=verifyChildren(key,g,client);
                        if(failed){
                            // A timeout may leave no provider fallback at all.
                            // Rebuild existing native rails exclusively from
                            // direct children just verified in this client.
                            auto& parts=f.parts;
                            parts.erase(std::remove_if(parts.begin(),parts.end(),[&](const auto& p){
                                return !p.supplemental||!contrastEdges||key!=GetForegroundWindow();
                            }),parts.end());
                            for(const auto& old:g.geometry.tracks){
                                if(!old.token||!old.native||!old.direct)continue;
                                for(const auto& v:checked)if(v.direct==old.direct){
                                    parts.push_back({old.slot,old.kind,v.rect,true,v.masks,old.direct});
                                    break;
                                }
                            }
                        }
                        // A recently confirmed role can survive a transient
                        // UIA timeout only while a direct child still proves
                        // its exact shape. Native samples never renew the role.
                        if(now<g.proved+2400ms)for(auto& old:g.geometry.tracks){
                            if(!old.token||old.native||!old.direct)continue;
                            for(auto& v:checked)if(v.direct==old.direct&&
                                old.bounds.width()==v.rect.width()&&old.bounds.height()==v.rect.height()){
                                f.parts.push_back({old.slot,old.kind,v.rect,false,v.masks,old.direct});
                            }
                        }
                    }else {
                        g.failures=0;g.proved=now;
                        g.rigid=g.unobstructed&&!f.incomplete;
                        g.monitorDpi=railDpi(key);g.windowDpi=GetDpiForWindow(key);
                    }
                    // A fresh contrast-only survey during accessibility
                    // backoff has its own geometry lifetime.
                    if(std::any_of(f.parts.begin(),f.parts.end(),[](auto& p){return p.supplemental;})){
                        g.opaque=false;
                        f.opaque=false;
                    }
                    g.interval=std::clamp(f.elapsedUs/200,65u,270u);
                    // A slow UIA reply must not rewind a page that has
                    // scrolled since the transaction began.
                    const bool reuseMotion=g.latest.sampledMs&&maySample(key,g)&&same(g.latest.client,f.client)&&
                       GetTickCount64()-g.latest.sampledMs<350&&
                       (g.latest.sampledMs>=f.sampledMs||g.scrollUntil>now);
                    if(reuseMotion){
                        auto& ps=f.parts;
                        ps.erase(std::remove_if(ps.begin(),ps.end(),[](auto& p){return p.supplemental;}),ps.end());
                        ps.insert(ps.end(),g.latest.parts.begin(),g.latest.parts.end());
                        f.watch=g.latest.watch;f.covers=g.latest.covers;f.sampledMs=g.latest.sampledMs;
                    }
                    g.released=0;
                    g.geometry.accept(f,int(GetDpiForWindow(key)),serial,reuseMotion);
                    g.verified={};
                    if(f.requestedUIA&&!failed){
                        g.incomplete=f.incomplete;g.opaque=f.opaque;
                        g.empty=g.geometry.tracks.empty()?std::min(g.empty+1,4u):0;
                        g.settled=!g.geometry.pending();
                    }
                    g.expires=now+2500ms;
                    if(failed||!f.requestedUIA)if(std::any_of(g.geometry.tracks.begin(),
                        g.geometry.tracks.end(),[](const auto& t){return !t.native&&!t.supplemental;}))
                        g.due=std::min(g.due,g.proved+2400ms);
                    // A slow accessibility read can complete one drag frame
                    // behind the user's hand, even after the last event.
                    if(!g.geometry.tracks.empty())followChild(key,g,now);
                    if(g.geometry.pending())g.due=std::min(g.due,now+95ms);
                    else if(g.empty>=2&&g.burst<=now&&g.geometry.tracks.empty()&&!g.failures)
                        g.due=now+std::chrono::milliseconds((key==automatic?600:1100)*g.empty);
                    else if(g.failures&&g.due>g.nativeUntil)
                        g.due=g.nativeUntil;
                }else if(late){
                    // Never publish late geometry. A currently visible
                    // native child can still prove its own live rectangle.
                    const bool live=g.visible&&visible(key,g)&&getClient(key,client)&&
                        same(client,g.geometry.client);
                    const auto checked=live?verifyChildren(key,g,client):std::vector<InteriorPart>{};
                    auto& tracks=g.geometry.tracks;
                    tracks.erase(std::remove_if(tracks.begin(),tracks.end(),[&](const auto& t){
                        if(t.native&&t.direct&&t.token)for(const auto& v:checked)
                            if(v.direct==t.direct)return false;
                        return !t.supplemental||GetTickCount64()-g.latest.sampledMs>350;
                    }),tracks.end());
                    if(live&&!checked.empty()){g.masksChanged=true;followChild(key,g,now);}
                    g.settled=false;
                }
                else g.due=now+70ms;
                republish=true;
            }
        }
        auto selected=grants.end();
        Clock::time_point oldest{};
        for(auto it=grants.begin();it!=grants.end();){
            HWND root=it->first;
            auto& g=it->second;
            auto id=known.find(root);
            if(id==known.end()||id->second.dead||id->second.generation!=g.generation||
               id->second.excluded||blocked.count(id->second.app)){
                if(automatic==root)automatic=nullptr;
                it=grants.erase(it);cancelRead(root);republish=true;continue;
            }
            auto candidate=it++;
            if(!g.visible||(root==automatic&&root!=requested))continue;
            confirmTranslation(root,g,now);
            if(g.released&&now>=g.releaseUntil){
                auto& ts=g.geometry.tracks;
                const auto n=ts.size();
                ts.erase(std::remove_if(ts.begin(),ts.end(),[&](const auto& t){
                    return t.token==g.released&&t.dragging;
                }),ts.end());
                if(n!=ts.size()){republish=true;g.settled=false;}
                g.released=0;
            }
            if(!g.geometry.tracks.empty()&&(g.expires<=now||now>=g.proved+2400ms)){
                auto& tracked=g.geometry.tracks;
                const auto n=tracked.size();
                tracked.erase(std::remove_if(tracked.begin(),tracked.end(),
                    [&](const auto& t){
                        if(t.token&&t.direct&&now<g.verified+950ms)return false;
                        // A virtual UIA/MSAA seam has no independently
                        // verifiable HWND. Bridge only an unbroken rigid drag,
                        // capped from the last actual semantic survey. A new
                        // survey is due 95 ms after the final translation.
                        if(t.token&&!t.direct&&g.rigid&&now<g.verified+950ms&&
                           now<g.translated+450ms&&now<g.proved+5200ms)return false;
                        return g.expires<=now||(!t.native&&!t.supplemental&&now>=g.proved+2400ms);
                    }),tracked.end());
                if(n!=tracked.size()){republish=true;g.settled=false;}
            }
            if(reading||now<nextProbe||now<g.due||now<g.translated+85ms)continue;
            // Do not let animated web content drive screen sampling at
            // provider notification cadence. A held splitter has its own
            // limited verification cadence, independent of rendering.
            if(!filter&&contrastEdges&&root==foreground&&slide.host!=root&&!g.released&&
               !g.geometry.tracks.empty()&&now<g.last+330ms)continue;
            // Earliest deadline first. A bounded head start keeps occupied
            // edges responsive without starving older, less active windows.
            const bool riding=supports[0]==root||supports[1]==root;
            const auto deadline=g.due-(riding?170ms:root==foreground?70ms:0ms);
            if(selected==grants.end()||deadline<oldest){selected=candidate;oldest=deadline;}
        }
        if(selected!=grants.end()){
            auto key=selected->first;
            auto& g=selected->second;
            const auto token=reinterpret_cast<Window>(key);
            // onlyProcess confines deterministic tests to a private fixture
            // PID. Production automatic requests additionally bind each
            // provider call and the published result to foreground ownership.
            const auto sliding=slide.host==key?tracked(g,slide.token):nullptr;
            const bool contrast=contrastEdges&&!filter&&GetForegroundWindow()==key&&
                (!sliding||sliding->supplemental)&&
                std::none_of(current.displays.begin(),current.displays.end(),
                    [&](auto& d){return d.fullscreen&&overlap(d.screen,g.base);});
            const Window guard=(automatic==key||contrast)&&!filter?token:0;
            const auto riders=contrast?g.geometry.watch(riding[0],riding[1]):FootWatch{};
            if(visible(key,g)&&sensor.request(token,g.pid,g.ticket,now>=g.nativeUntil,guard,contrast,false,nullptr,riders)){
                const bool riding=supports[0]==key||supports[1]==key;
                reading=key;
                nextProbe=now+16ms;
                if(slide.host==key){
                    auto t=tracked(g,slide.token);
                    if(t)slide.low=slide.high=slide.last;
                }
                g.requestLayout=g.layout;
                g.last=now;
                g.due=now+(g.burst>now?std::chrono::milliseconds(g.interval):riding?550ms:automatic==key?900ms:1400ms);
            }else g.due=now+90ms; // failed or closing hosts must yield their turn
        }
        if(!republish)return false;
        auto copy=current;
        compose(copy);
        if(unchanged(current,copy))return false;
        copy.revision=current.revision+1;
        current=std::move(copy);
        return true;
    }

    static void CALLBACK notify(HWINEVENTHOOK hook,DWORD event,HWND w,LONG object,LONG child,DWORD,DWORD){
        if(event==0x8015||event==EVENT_SYSTEM_SCROLLINGSTART||event==EVENT_SYSTEM_SCROLLINGEND||
           event==EVENT_SYSTEM_MENUPOPUPSTART||event==EVENT_SYSTEM_MENUPOPUPEND){
            for(auto* s=first;s;s=s->next){
                if(std::find(s->hooks.begin(),s->hooks.end(),hook)==s->hooks.end())continue;
                const bool menu=event==EVENT_SYSTEM_MENUPOPUPSTART||event==EVENT_SYSTEM_MENUPOPUPEND;
                if(menu)s->dirty=true;
                if(!s->grants.empty()&&(menu||(w&&GetAncestor(w,GA_ROOT)==s->foreground)))
                    s->activity(s->foreground,!menu);
                return;
            }
            return;
        }
        // A virtual pane can change within one HWND. A structural event
        // only advances the next geometry survey. Do not follow the caret,
        // text, selection, name or value-change events.
        // The desktop's OBJID_CLIENT reorder is the global Z-order signal.
        if(w&&object==OBJID_CLIENT&&w!=GetDesktopWindow()&&(event==EVENT_OBJECT_REORDER||
           event==EVENT_OBJECT_SHOW||event==EVENT_OBJECT_HIDE||
           (event==EVENT_OBJECT_LOCATIONCHANGE&&child==CHILDID_SELF))){
            for(auto* s=first;s;s=s->next){
                if(s->grants.empty()||std::find(s->hooks.begin(),s->hooks.end(),hook)==s->hooks.end())continue;
                auto root=GetAncestor(w,GA_ROOT);
                auto i=s->grants.find(root);
                if(i==s->grants.end()||!i->second.visible)return;
                auto& g=i->second;
                const auto now=Clock::now();
                if(!s->filter&&s->contrastEdges&&root==s->foreground&&now>=g.nextHint)
                    s->activity(root,false,true);
                if(now>=g.nativeUntil){
                    g.rigid=false;
                    g.due=std::min(g.due,std::max(now+45ms,g.last+260ms));
                }
                return;
            }
            return;
        }
        if(event>=EVENT_OBJECT_CREATE && (object!=OBJID_WINDOW || child!=0) &&
           !(event==EVENT_OBJECT_REORDER && w==GetDesktopWindow()))return;
        for(auto* s=first;s;s=s->next){
            if(std::find(s->hooks.begin(),s->hooks.end(),hook)==s->hooks.end())continue;
            if(event==EVENT_SYSTEM_FOREGROUND&&s->automatic&&w!=s->automatic){
                // Also invalidate an A -> B -> A flick inside a single tick.
                s->cancelRead(s->automatic);
                s->wake(s->automatic);
            }
            if(event==EVENT_SYSTEM_FOREGROUND&&w!=s->foreground){
                if(s->sampling){s->motionSensor.reset();s->sampling=nullptr;}
                for(auto& entry:s->grants){entry.second.scrollUntil={};entry.second.latest={};}
            }
            if(event==EVENT_OBJECT_DESTROY){
                auto i=s->known.find(w);
                if(i==s->known.end()){
                    for(auto& [host,g]:s->grants)for(auto& t:g.geometry.tracks)
                        if(t.direct&&t.direct==reinterpret_cast<Window>(w)){
                            t.token=0;g.ticket=++s->serial;s->republish=true;s->wake(host);
                        }
                    return;
                }
                i->second.dead=true; // do not carry individual exclusions to a reused handle
                s->revoke(w);
            } else if(w && w!=GetDesktopWindow()){
                auto root=GetAncestor(w,GA_ROOT);
                if(root!=w){
                    if(root&&!s->grants.empty()){
                        auto found=s->grants.find(root);
                        if(found==s->grants.end())return;
                        s->wake(root);
                        if(event==EVENT_OBJECT_SHOW||event==EVENT_OBJECT_HIDE||
                           event==EVENT_OBJECT_REORDER||event==EVENT_OBJECT_LOCATIONCHANGE||
                           event==EVENT_OBJECT_CREATE)found->second.rigid=false;
                        if((event==EVENT_OBJECT_SHOW||event==EVENT_OBJECT_REORDER||event==EVENT_OBJECT_LOCATIONCHANGE)
                           &&GetParent(w)==root&&std::any_of(found->second.geometry.tracks.begin(),
                            found->second.geometry.tracks.end(),[](const auto& t){return t.token&&t.direct;})){
                            found->second.childMoved=found->second.masksChanged=true;
                            if(root==s->supports[0]||root==s->supports[1])s->childPending=true;
                        }
                        if(event==EVENT_OBJECT_LOCATIONCHANGE||event==EVENT_OBJECT_HIDE){
                            for(const auto& t:found->second.geometry.tracks)
                                if(t.token&&t.direct==reinterpret_cast<Window>(w)){
                                    found->second.childMoved=true;
                                    if(root==s->supports[0]||root==s->supports[1])s->childPending=true;
                                    break;
                                }
                        }
                    }
                    return;
                }
                DWORD pid=0;
                GetWindowThreadProcessId(w,&pid);
                if(pid==s->own || (s->filter && pid!=s->filter))return;
                if(event!=EVENT_OBJECT_LOCATIONCHANGE)s->wake(w);
            }
            ++s->stats.events;
            if(w&&(w==s->supports[0]||w==s->supports[1])){
                if(event==EVENT_OBJECT_LOCATIONCHANGE||event==EVENT_SYSTEM_MOVESIZESTART){
                    s->moved|=(w==s->supports[0]?1u:2u);
                    return;
                }
                // End of interactive sizing also verifies Z order and final bounds.
                s->urgent=true;
            }
            s->dirty=true;
            return;
        }
    }
    // A temporary top-level menu/palette belongs to an already admitted
    // foreground host. Only its outside contour is terrain, never its items.
    bool floating(HWND w,const Identity& id,DWORD style,std::wstring_view cls,Box b)const{
        HWND host=filter?requested:foreground;
        if(!host||host==w||!(style&WS_POPUP)||b.width()<68||b.height()<38||
           cls==L"tooltips_class32"||cls==L"SysShadow"||cls==L"#32770")return false;
        auto it=grants.find(host);
        if(it==grants.end()||it->second.pid!=id.pid||
           (!filter&&GetForegroundWindow()!=host))return false;
        const auto root=GetAncestor(w,GA_ROOTOWNER);
        const bool owner=root==host||GetWindow(w,GW_OWNER)==host;
        const bool menu=cls==L"#32768"||cls==L"ComboLBox";
        if(!owner&&!(menu&&GetWindowThreadProcessId(host,nullptr)==id.thread))return false;
        Box area{};
        return frameBounds(host,area)&&overlap(area,b)&&b.width()<area.width()&&b.height()<area.height();
    }
    void window(HWND w,Snapshot& out){
        if(!IsWindowVisible(w) || IsIconic(w))return;
        DWORD pid=0,thread=GetWindowThreadProcessId(w,&pid);
        if(!thread || pid==own || (filter && pid!=filter))return;
        const DWORD ex=GetWindowLongW(w,GWL_EXSTYLE),style=GetWindowLongW(w,GWL_STYLE);
        if((style&WS_CHILD) || transparent(w,ex))return;
        wchar_t cls[256]{};
        if(!GetClassNameW(w,cls,std::size(cls)))return;
        const std::wstring_view name(cls);
        if(name==L"Progman" || name==L"WorkerW" || name==L"Shell_TrayWnd" ||
            name==L"Shell_SecondaryTrayWnd" || name==L"SysShadow" || w==GetShellWindow())return;
        DWORD cloaked=0;
        if(SUCCEEDED(DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloaked,sizeof cloaked)) && cloaked)return;
        Box b{};
        if(!frameBounds(w,b) || std::none_of(out.displays.begin(),out.displays.end(),
           [&](const Display& d){return overlap(b,d.screen);}))return;

        auto& id=known[w];
        auto atom=GetClassLongPtrW(w,GCW_ATOM);
        if(id.dead || id.pid!=pid || id.thread!=thread || id.atom!=atom)
            id={pid,thread,atom,++generation,executable(pid)};
        static const auto shellApps=appList(L"StartMenuExperienceHost.exe;ShellExperienceHost.exe;"
            L"SearchHost.exe;TextInputHost.exe;ShellHost.exe;LockApp.exe;Widgets.exe");
        const bool shell=shellApps.count(id.app)!=0;
        id.candidate=!(ex&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE))
            && (!GetWindow(w,GW_OWNER) || (ex&WS_EX_APPWINDOW))
            && !shell && name!=L"#32768" && name!=L"tooltips_class32" && name!=L"ComboLBox"
            && b.width()>=80 && b.height()>=48;
        const WindowPresentation window{b,w==foreground,shell,w==foreground && IsZoomed(w),style};
        for(auto& d:out.displays)if(fullscreenOn(d,window))d.fullscreen=true;
        // Ineligible opaque windows still block surfaces of windows farther back.
        id.transient=!id.candidate&&!shell&&floating(w,id,style,name,b);
        const bool eligible=(id.candidate||id.transient)&&!id.excluded&&!blocked.count(id.app);
        out.windows.push_back({reinterpret_cast<Window>(w),id.generation,b,id.app,eligible,true});
    }
    // Update known, still-visible supports in place. A structural change
    // invalidates the shortcut. Commit only after both HWNDs passed validation.
    bool follow(unsigned mask,bool& changed){
        struct Patch {WindowInfo* window=nullptr;Box frame;};
        Patch patches[2]{};
        for(unsigned i=0;i<2;++i){
            if(!(mask&(1u<<i)))continue;
            const HWND w=supports[i];
            auto id=known.find(w);
            if(!w||id==known.end()||id->second.dead||(!id->second.candidate&&!id->second.transient)||id->second.excluded||
               !IsWindowVisible(w)||IsIconic(w))return false;
            auto it=std::find_if(current.windows.begin(),current.windows.end(),[&](auto& a){
                return a.hwnd==reinterpret_cast<Window>(w)&&a.generation==id->second.generation&&a.eligible;
            });
            if(it==current.windows.end())return false;
            DWORD pid=0,cloaked=0;
            if(GetWindowThreadProcessId(w,&pid)!=id->second.thread||pid!=id->second.pid||
               GetClassLongPtrW(w,GCW_ATOM)!=id->second.atom||
               (SUCCEEDED(DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloaked,sizeof cloaked))&&cloaked))return false;
            const auto ex=GetWindowLongW(w,GWL_EXSTYLE),style=GetWindowLongW(w,GWL_STYLE);
            if((style&WS_CHILD)||transparent(w,ex))return false;
            Box b{};
            if(!frameBounds(w,b))return false;
            if(id->second.transient){
                wchar_t cls[128]{};
                HWND host=filter?requested:foreground;
                if(!GetClassNameW(w,cls,128)||!floating(w,id->second,style,cls,b)||
                   !visible(host,grants.at(host)))return false;
            }else if((ex&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE))||
               (GetWindow(w,GW_OWNER)&&!(ex&WS_EX_APPWINDOW))||b.width()<80||b.height()<48)return false;
            bool visible=false;
            for(const auto& d:current.displays){
                visible|=overlap(d.screen,b);
                if(w==foreground&&(d.fullscreen||fullscreenOn(d,{b,true,false,IsZoomed(w)!=0,DWORD(style)})))return false;
            }
            if(!visible)return false;
            if(!same(it->rect,b))patches[i]={&*it,b};
        }
        for(auto& p:patches)if(p.window){p.window->rect=p.frame;changed=true;}
        if(changed){
            if(!grants.empty())exposure(current,Clock::now());
            if(!grants.empty()||republish)compose(current);
            ++current.revision;
        }
        ++stats.tracked;
        return true;
    }
    static BOOL CALLBACK visit(HWND w,LPARAM data){
        auto& ctx=*reinterpret_cast<std::pair<State*,Snapshot*>*>(data);
        ctx.first->window(w,*ctx.second);
        return TRUE;
    }
    bool scan(Clock::time_point now,bool readMonitors){
        Snapshot out;
        if(readMonitors){
            displays(out.displays);
            monitors=now;
        }
        if(out.displays.empty())out.displays=current.displays;
        for(auto& d:out.displays)d.fullscreen=false;
        if(out.displays.empty())return false;
        foreground=GetForegroundWindow();
        if(requested&&!ownMenu)considerActive=true;
        for(auto& entry:known)entry.second.candidate=entry.second.transient=false;
        std::pair<State*,Snapshot*> ctx{this,&out};
        if(!EnumWindows(visit,reinterpret_cast<LPARAM>(&ctx)))return false;
        // Owned popups precede their owner in Z order. Validate the owner
        // only now that its current style, generation and visibility are known.
        HWND host=filter?requested:foreground;
        if(auto it=grants.find(host);it!=grants.end()&&!visible(host,it->second))
            for(auto& w:out.windows)if(known.at(HWND(w.hwnd)).transient)w.eligible=false;
        for(auto it=known.begin();it!=known.end();){
            if(it->second.dead || !IsWindow(it->first))it=known.erase(it);
            else ++it;
        }
        if(!grants.empty())exposure(out,now);
        if(!grants.empty()||!leaving.empty()||republish)compose(out);
        if(unchanged(out,current))return false;
        out.revision=current.revision+1;
        current=std::move(out);
        return true;
    }
};

Desktop::Desktop():state_(std::make_unique<State>()){}
Desktop::~Desktop(){stop();}
const DesktopStats& Desktop::stats()const{return state_->stats;}
const Snapshot& Desktop::snapshot()const{return state_->current;}
bool Desktop::start(){
    auto& s=*state_;
    if(!s.running){
        s.next=State::first;
        State::first=&s;
        s.running=s.refresh=true;
        for(std::size_t i=0;i<s.hooks.size();++i){
            s.hooks[i]=SetWinEventHook(ranges[i][0],ranges[i][1],nullptr,State::notify,0,0,
                                        WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
            if(s.hooks[i])++s.stats.hooks;
        }
    }
    return s.stats.hooks==s.hooks.size();
}
void Desktop::stop(){
    auto& s=*state_;
    if(!s.running)return;
    for(State** p=&State::first;*p;p=&(*p)->next)
        if(*p==&s){*p=s.next;break;}
    for(auto hook:s.hooks)if(hook)UnhookWinEvent(hook);
    s.hooks={};
    s.stats.hooks=0;
    s.running=false;
    clearInterior();
    s.current={};s.childPending=false;s.republish=false;
    s.known.clear();
    s.requested=nullptr;s.ownMenu=s.considerActive=false;
    s.supports={};s.moved=0;s.urgent=false;
}
void Desktop::watch(Window first,Window second){
    auto& s=*state_;
    s.riding={first,second};
    const HWND owners[]={reinterpret_cast<HWND>(s.owner(first)),reinterpret_cast<HWND>(s.owner(second))};
    for(unsigned i=0;i<2;++i){
        if(s.supports[i]==owners[i])continue;
        if(s.moved&(1u<<i))s.dirty=true;
        s.moved&=~(1u<<i);
        s.supports[i]=owners[i];
    }
}
void Desktop::dividerPointer(int x,int y,bool down,bool resizing){state_->pointer(x,y,down,resizing);}
bool Desktop::sliding()const{return state_->slide.host!=nullptr;}
bool Desktop::ridingDivider()const{
    auto& s=*state_;
    for(unsigned i=0;i<2;++i){
        auto it=s.grants.find(s.supports[i]);
        if(s.riding[i]&&it!=s.grants.end()&&s.tracked(it->second,s.riding[i]))return true;
    }
    return false;
}
void Desktop::pageActivity(bool wheel){state_->activity(state_->foreground,wheel);}
bool Desktop::followingPage()const{return state_->following();}
bool Desktop::motionPending()const{
    auto& s=*state_;
    return s.moved||s.urgent||s.childPending||
        (s.sampling?s.motionSensor.ready():s.following()&&Clock::now()>=s.nextMotion);
}
bool Desktop::poll(const Options& options,bool force,Window active){
    auto& s=*state_;
    if(!s.running)return false;
    if(!options.enabled)clearInterior();
    if(s.contrastEdges!=options.contrastEdges){
        s.contrastEdges=options.contrastEdges;
        if(s.reading)s.cancelRead(s.reading);
        if(s.sampling)s.cancelRead(s.sampling);
        for(auto& entry:s.grants){
            auto& g=entry.second;
            g.due=Clock::now();
            if(!s.contrastEdges){
                g.latest={};g.scrollUntil={};
                auto& ts=g.geometry.tracks;
                ts.erase(std::remove_if(ts.begin(),ts.end(),[](auto& t){return t.supplemental;}),ts.end());
                s.republish=true;
            }
        }
    }
    if(s.avoidFullscreen!=options.avoidFullscreen){
        s.avoidFullscreen=options.avoidFullscreen;
        s.exposureDirty=true;
    }
    const auto now=Clock::now();
    HWND wanted=options.enabled&&options.autoInterior?reinterpret_cast<HWND>(active):nullptr;
    if(s.requested!=wanted){
        if(s.automatic)s.cancelRead(s.automatic);
        s.requested=wanted;s.focusSince=now;
        DWORD pid=0;
        if(wanted)GetWindowThreadProcessId(wanted,&pid);
        s.ownMenu=pid==s.own;
        s.considerActive=wanted&&!s.ownMenu;
        if(wanted&&wanted==s.automatic)s.wake(wanted);
        // Topology still gets its normal throttled refresh while Alt+Tab
        // is held. The more expensive interior survey waits for stability.
        if(s.considerActive)s.dirty=true;
    }
    if(!wanted&&s.automatic)s.revoke(s.automatic);
    if(!options.autoInterior&&!s.leaving.empty()){s.leaving.clear();s.republish=true;}
    if(s.considerActive&&now-s.focusSince>=180ms){
        s.considerActive=false;
        if(s.automatic&&s.automatic!=wanted)s.retire(s.automatic,now);
        const auto id=s.known.find(wanted);
        if(!s.grants.count(wanted)&&id!=s.known.end()&&!id->second.skipInterior&&
           !id->second.app.empty()&&!id->second.excluded&&!id->second.dead&&
           (s.filter||wanted==GetForegroundWindow())){
            for(const auto& w:s.current.windows){
                if(w.interior!=Interior::None||w.hwnd!=active||!w.eligible)continue;
                // Ignore transient dialogs, tiny pop-ups and full-screen
                // presentations. Their contents are not a working layout.
                wchar_t cls[64]{};
                if(w.rect.width()<160||w.rect.height()<100||!GetClassNameW(wanted,cls,64)||
                   std::wstring_view(cls)==L"#32770"||
                   std::any_of(s.current.displays.begin(),s.current.displays.end(),
                       [&](const Display& d){return d.fullscreen&&overlap(d.screen,w.rect);}))break;
                if(authorize(w,true))s.automatic=wanted;
                break;
            }
        }
    }
    const auto age=now-s.scanned;
    const bool idle=age>=(s.stats.hooks==s.hooks.size()?1500ms:250ms);
    if(!force && !s.refresh && !s.urgent && options.excluded==s.excluded && !idle && (!s.dirty || age<32ms)){
        if(!s.moved){
            if(!s.service(now))return false;
            ++s.stats.changed;
            return true;
        }
        const unsigned mask=s.moved;
        s.moved=0;
        bool changed=false;
        if(s.follow(mask,changed)){
            changed=s.service(now)||changed;
            if(changed)++s.stats.changed;
            return changed;
        }
    }
    s.moved=0;s.urgent=false;
    if(idle && !s.dirty && !force && !s.refresh)++s.stats.fallback;
    s.scanned=now;
    if(options.excluded!=s.excluded){
        s.excluded=options.excluded;
        s.blocked=appList(s.excluded);
    }
    const bool recheck=force || s.refresh || now-s.monitors>=1500ms;
    s.dirty=s.refresh=false;
    bool changed=s.scan(now,recheck);
    changed=s.service(now)||changed;
    const auto us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-now).count();
    ++s.stats.scans;
    if(changed)++s.stats.changed;
    s.stats.totalUs+=us;
    s.stats.maxUs=std::max(s.stats.maxUs,std::uint64_t(us));
    return changed;
}
bool Desktop::candidate(Window hwnd)const {
    auto& map=state_->known;
    auto i=map.find(reinterpret_cast<HWND>(hwnd));
    return i!=map.end() && !i->second.dead && i->second.candidate;
}
bool Desktop::excluded(Window hwnd)const {
    auto& map=state_->known;
    auto i=map.find(reinterpret_cast<HWND>(hwnd));
    return i!=map.end() && !i->second.dead && i->second.excluded;
}
void Desktop::exclude(Window hwnd,bool value,std::uint64_t generation){
    auto& s=*state_;
    auto i=s.known.find(reinterpret_cast<HWND>(hwnd));
    if(i==s.known.end() || i->second.dead || (generation && i->second.generation!=generation))return;
    i->second.excluded=value;
    if(value)s.revoke(reinterpret_cast<HWND>(hwnd));
    s.refresh=true;
}
bool Desktop::hasExclusions()const{
    const auto& map=state_->known;
    return std::any_of(map.begin(),map.end(),[](const auto& entry){
        return (entry.second.excluded||entry.second.skipInterior)&&!entry.second.dead;
    });
}
void Desktop::clearExcluded(){
    for(auto& entry:state_->known)entry.second.excluded=false;
    state_->refresh=true;
}
void Desktop::onlyProcess(unsigned long pid){
    if(state_->filter==pid)return;
    clearInterior();
    state_->filter=pid;
    state_->refresh=true;
}
bool Desktop::interior(const WindowInfo& w)const{
    auto& s=*state_;
    auto it=s.grants.find(reinterpret_cast<HWND>(w.hwnd));
    return it!=s.grants.end()&&it->second.generation==w.generation;
}
bool Desktop::automatic(const WindowInfo& w)const{
    return state_->automatic==reinterpret_cast<HWND>(w.hwnd)&&interior(w);
}
Survey Desktop::survey(const WindowInfo& w)const{
    if(!interior(w))return Survey::Off;
    const auto& g=state_->grants.at(reinterpret_cast<HWND>(w.hwnd));
    if(g.covered)return Survey::Covered;
    if(!g.visible)return g.last==Clock::time_point{}?Survey::Checking:Survey::Waiting;
    if(std::any_of(g.geometry.tracks.begin(),g.geometry.tracks.end(),[](auto& t){return t.token!=0;}))
        return Survey::Ready;
    if(g.failures)return Survey::Slow;
    if(g.incomplete&&!g.geometry.pending())return Survey::Incomplete;
    if(g.opaque&&!g.geometry.pending())return Survey::Opaque;
    return g.settled&&!g.geometry.pending()?Survey::OutsideOnly:Survey::Checking;
}
bool Desktop::authorize(const WindowInfo& w,bool on){
    auto& s=*state_;
    auto root=reinterpret_cast<HWND>(w.hwnd);
    if(!on){
        if(!interior(w))return false;
        auto id=s.known.find(root);
        if(id!=s.known.end()&&id->second.generation==w.generation)id->second.skipInterior=true;
        s.revoke(root);return true;
    }
    if(interior(w))return true;
    auto id=s.known.find(root);
    if(!s.running||id==s.known.end()||
       w.interior!=Interior::None||!w.eligible||w.generation!=id->second.generation||
       (s.filter&&id->second.pid!=s.filter)||id->second.pid==s.own)return false;
    State::Grant g;
    g.pid=id->second.pid;g.generation=w.generation;g.ticket=++s.serial;
    DWORD pid=0;
    if(!s.visible(root,g)||GetWindowThreadProcessId(root,&pid)!=id->second.thread||pid!=g.pid||
       GetClassLongPtrW(root,GCW_ATOM)!=id->second.atom||GetAncestor(root,GA_ROOT)!=root)return false;
    id->second.skipInterior=false;
    s.grants.emplace(root,std::move(g));
    s.exposureDirty=s.dirty=true;
    return true;
}
bool Desktop::addRail(const WindowInfo& w,Box line,unsigned inputDpi){
    auto& s=*state_;
    if(!interior(w)||line.left>=line.right||line.top>=line.bottom||
       (line.width()!=1&&line.height()!=1))return false;
    const auto hwnd=reinterpret_cast<HWND>(w.hwnd);
    auto& g=s.grants.at(hwnd);
    Box area{};
    const UINT dpi=railDpi(hwnd);
    if(!inputDpi)inputDpi=dpi;
    if(!dpi||!s.visible(hwnd,g)||!s.getClient(hwnd,area)||line.left<area.left||
       line.right>area.right||line.top<area.top||line.bottom>area.bottom||
       std::max(line.width(),line.height())<(56*int(std::clamp(inputDpi,72u,384u))+95)/96)return false;
    // A deliberate contact stroke keeps this window open after focus
    // changes, just like selecting it explicitly in the per-window list.
    if(s.automatic==hwnd)s.automatic=nullptr;
    auto& marks=g.marks;
    for(auto& m:marks){
        if((m.line.width()==1)!=(line.width()==1))continue;
        auto old=m.place(area,dpi);
        if(std::max({std::abs(old.left-line.left),std::abs(old.top-line.top),
                     std::abs(old.right-line.right),std::abs(old.bottom-line.bottom)})<=MulDiv(4,dpi,96)){
            m={m.token,line,area,dpi};s.republish=true;return true;
        }
    }
    if(marks.size()>=6)marks.erase(marks.begin());
    const Window token=(Window(1)<<(sizeof(Window)*8-1))|(++s.serial);
    marks.push_back({token,line,area,dpi});
    s.republish=true;
    return true;
}
void Desktop::clearRails(const WindowInfo& w){
    if(!interior(w))return;
    state_->grants.at(reinterpret_cast<HWND>(w.hwnd)).marks.clear();
    state_->republish=true;
}
unsigned Desktop::railCount(const WindowInfo& w)const{
    if(!interior(w))return 0;
    return unsigned(state_->grants.at(reinterpret_cast<HWND>(w.hwnd)).marks.size());
}
void Desktop::clearInterior(){
    if(!state_->leaving.empty()){state_->leaving.clear();state_->republish=true;}
    if(state_->grants.empty())return;
    state_->sensor.reset();state_->reading=nullptr;
    state_->motionSensor.reset();state_->sampling=nullptr;state_->dirty=true;
    state_->automatic=nullptr;
    state_->slide={};state_->pressed=false;
    state_->grants.clear();state_->republish=true;state_->childPending=false;
}
std::size_t Desktop::interiorCount()const{return state_->grants.size();}
} // namespace prune::terrain
