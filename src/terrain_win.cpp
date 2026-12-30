#include "terrain_win.h"
#include "terrain_apps.h"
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
    {EVENT_SYSTEM_MOVESIZESTART,EVENT_SYSTEM_MOVESIZEEND},
    {EVENT_SYSTEM_MINIMIZESTART,EVENT_SYSTEM_MINIMIZEEND},
    {EVENT_SYSTEM_DESKTOPSWITCH,EVENT_SYSTEM_DESKTOPSWITCH},
    {EVENT_OBJECT_CREATE,EVENT_OBJECT_REORDER},
    {EVENT_OBJECT_LOCATIONCHANGE,EVENT_OBJECT_LOCATIONCHANGE},
    {EVENT_OBJECT_CLOAKED,EVENT_OBJECT_UNCLOAKED}
};
Box box(RECT r){return {int(r.left),int(r.top),int(r.right),int(r.bottom)};}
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
        bool excluded=false,candidate=false,dead=false;
    };
    std::unordered_map<HWND,Identity> known;
    std::uint64_t generation=0;
    Snapshot current;
    DesktopStats stats;
    std::wstring excluded;
    AppList blocked;
    HWND foreground=nullptr;
    DWORD own=GetCurrentProcessId(),filter=0;
    bool running=false,dirty=true,refresh=true;
    std::array<HWND,2> supports{};
    unsigned moved=0;
    bool urgent=false;
    Clock::time_point scanned{},monitors{};
    std::array<HWINEVENTHOOK,std::size(ranges)> hooks{};
    inline static thread_local State* first=nullptr;
    State* next=nullptr;

    static void CALLBACK notify(HWINEVENTHOOK hook,DWORD event,HWND w,LONG object,LONG child,DWORD,DWORD){
        if(event>=EVENT_OBJECT_CREATE && (object!=OBJID_WINDOW || child!=0) &&
           !(event==EVENT_OBJECT_REORDER && w==GetDesktopWindow()))return;
        for(auto* s=first;s;s=s->next){
            if(std::find(s->hooks.begin(),s->hooks.end(),hook)==s->hooks.end())continue;
            if(event==EVENT_OBJECT_DESTROY){
                auto i=s->known.find(w);
                if(i==s->known.end())return;
                i->second.dead=true; // do not carry individual exclusions to a reused handle
            } else if(w && w!=GetDesktopWindow()){
                if(GetAncestor(w,GA_ROOT)!=w)return;
                DWORD pid=0;
                GetWindowThreadProcessId(w,&pid);
                if(pid==s->own || (s->filter && pid!=s->filter))return;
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
        const bool eligible=id.candidate && !id.excluded && !blocked.count(id.app);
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
            if(!w||id==known.end()||id->second.dead||!id->second.candidate||id->second.excluded||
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
            if((style&WS_CHILD)||(ex&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE))||
               (GetWindow(w,GW_OWNER)&&!(ex&WS_EX_APPWINDOW))||transparent(w,ex))return false;
            Box b{};
            if(!frameBounds(w,b)||b.width()<80||b.height()<48)return false;
            bool visible=false;
            for(const auto& d:current.displays){
                visible|=overlap(d.screen,b);
                if(w==foreground&&(d.fullscreen||fullscreenOn(d,{b,true,false,IsZoomed(w)!=0,DWORD(style)})))return false;
            }
            if(!visible)return false;
            if(!same(it->rect,b))patches[i]={&*it,b};
        }
        for(auto& p:patches)if(p.window){p.window->rect=p.frame;changed=true;}
        if(changed)++current.revision;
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
        for(auto& entry:known)entry.second.candidate=false;
        std::pair<State*,Snapshot*> ctx{this,&out};
        if(!EnumWindows(visit,reinterpret_cast<LPARAM>(&ctx)))return false;
        for(auto it=known.begin();it!=known.end();){
            if(it->second.dead || !IsWindow(it->first))it=known.erase(it);
            else ++it;
        }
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
    s.known.clear();
    s.supports={};s.moved=0;s.urgent=false;
}
void Desktop::watch(Window first,Window second){
    auto& s=*state_;
    const HWND owners[]={reinterpret_cast<HWND>(first),reinterpret_cast<HWND>(second)};
    for(unsigned i=0;i<2;++i){
        if(s.supports[i]==owners[i])continue;
        if(s.moved&(1u<<i))s.dirty=true;
        s.moved&=~(1u<<i);
        s.supports[i]=owners[i];
    }
}
bool Desktop::motionPending()const{return state_->moved||state_->urgent;}
bool Desktop::poll(const Options& options,bool force){
    auto& s=*state_;
    if(!s.running)return false;
    const auto now=Clock::now();
    const auto age=now-s.scanned;
    const bool idle=age>=(s.stats.hooks==s.hooks.size()?1500ms:250ms);
    if(!force && !s.refresh && !s.urgent && options.excluded==s.excluded && !idle && (!s.dirty || age<32ms)){
        if(!s.moved)return false;
        const unsigned mask=s.moved;
        s.moved=0;
        bool changed=false;
        if(s.follow(mask,changed)){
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
    const bool changed=s.scan(now,recheck);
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
    s.refresh=true;
}
bool Desktop::hasExclusions()const{
    const auto& map=state_->known;
    return std::any_of(map.begin(),map.end(),[](const auto& entry){
        return entry.second.excluded&&!entry.second.dead;
    });
}
void Desktop::clearExcluded(){
    for(auto& entry:state_->known)entry.second.excluded=false;
    state_->refresh=true;
}
void Desktop::onlyProcess(unsigned long pid){
    if(state_->filter==pid)return;
    state_->filter=pid;
    state_->refresh=true;
}
} // namespace prune::terrain
