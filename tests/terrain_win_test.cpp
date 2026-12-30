#include "terrain_win.h"
#include <windows.h>
#include <dwmapi.h>
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>
using namespace prune::terrain;

namespace {
constexpr wchar_t helperClass[]=L"Prune.Terrain.Test";
constexpr UINT command=WM_APP+27;
enum Action { Move=1,Hide,Show,Cloak,Uncloak,Minimize,Restore,Reorder,Burst,Remove,Recreate };
void check(bool result,const char* label){
    if(!result)throw std::runtime_error(label);
}
Window key(HWND w){return reinterpret_cast<Window>(w);}

void fullscreenTests(){
    // Exercise the native classifier without taking focus, covering a monitor
    // or changing any system display or taskbar settings.
    Display primary{{0,0,2560,1600},{0,0,2560,1528},{0,1528,2560,1600},144};
    Display west{{-1920,-120,0,960},{-1920,-120,0,912},{-1920,912,0,960},120};
    WindowPresentation game{west.screen,true,false,false,WS_POPUP};
    check(fullscreenOn(west,game) && !fullscreenOn(primary,game),"negative-coordinate secondary game");
    game.frame={-1919,-119,-1,959};
    check(fullscreenOn(west,game),"one physical pixel rounding");
    game.frame.left+=1;
    check(!fullscreenOn(west,game),"partial monitor coverage");
    game.frame=west.work;
    check(!fullscreenOn(west,game),"borderless work area excludes taskbar");
    game.frame=west.screen;
    game.foreground=false;
    check(!fullscreenOn(west,game),"background game");
    game.foreground=true;
    game.shell=true;
    check(!fullscreenOn(west,game),"foreground shell surface");
    WindowPresentation editor{primary.work,true,false,true,WS_OVERLAPPEDWINDOW};
    check(!fullscreenOn(primary,editor),"ordinary maximized window");
    primary.autoHide=true;
    primary.work=primary.screen;
    editor.frame=primary.work;
    check(!fullscreenOn(primary,editor),"maximized with hidden taskbar");
    editor.frame={-8,-8,2568,1608};
    check(!fullscreenOn(primary,editor),"invisible maximized resize margins");
    WindowPresentation video{primary.screen,true,false,true,WS_POPUP};
    check(fullscreenOn(primary,video) && !fullscreenOn(west,video),"borderless maximized video");
    video.frame={-1920,-120,2560,1600};
    check(fullscreenOn(primary,video) && fullscreenOn(west,video),"span two monitors");
    std::puts("PASS synthetic fullscreen classifier, negative monitor, game/video, foreground/shell, maximized, auto-hide, span");
}

// Keep all fixture windows behind real work, with no activation or input synthesis.
HWND popup(const wchar_t* cls,DWORD ex,int x,int y){
    HWND w=CreateWindowExW(ex,cls,L"",WS_POPUP,x,y,244,129,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(ex&WS_EX_LAYERED)SetLayeredWindowAttributes(w,0,0,LWA_ALPHA);
    SetWindowPos(w,HWND_BOTTOM,x,y,244,129,SWP_SHOWWINDOW|SWP_NOACTIVATE);
    return w;
}
HWND second=nullptr;
RECT area{};
LRESULT CALLBACK fixtureProc(HWND w,UINT msg,WPARAM action,LPARAM arg){
    if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
    if(msg!=command)return DefWindowProcW(w,msg,action,arg);
    constexpr UINT flags=SWP_NOACTIVATE|SWP_NOZORDER;
    switch(action){
    case Move:return SetWindowPos(second,nullptr,-35,area.top+118,306,160,flags);
    case Hide:ShowWindow(second,SW_HIDE);return 1;
    case Show:ShowWindow(second,SW_SHOWNOACTIVATE);return 1;
    case Cloak:case Uncloak:{
        BOOL cloak=action==Cloak;
        return SUCCEEDED(DwmSetWindowAttribute(second,DWMWA_CLOAK,&cloak,sizeof cloak));
    }
    case Minimize:ShowWindow(second,SW_SHOWMINNOACTIVE);return 1;
    case Restore:ShowWindow(second,SW_SHOWNOACTIVATE);return 1;
    case Reorder:return SetWindowPos(second,HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    case Burst:
        for(int n=0;n<40;++n)SetWindowPos(second,nullptr,area.left+70+n,area.top+118,306,160,flags);
        return 1;
    case Remove:DestroyWindow(second);second=nullptr;return 1;
    case Recreate:second=popup(L"STATIC",0,area.left+96,area.top+114);return LRESULT(second);
    }
    return 0;
}
int fixture(DWORD parentPid){
    HANDLE parent=OpenProcess(SYNCHRONIZE,FALSE,parentPid);
    if(!parent)return 1;
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);
    cls.lpszClassName=helperClass;
    cls.lpfnWndProc=fixtureProc;
    if(!RegisterClassW(&cls) || !SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0))return 2;
    second=popup(L"STATIC",0,area.left+96,area.top+114);
    HWND tool=popup(L"STATIC",WS_EX_TOOLWINDOW,area.left+50,area.top+65);
    HWND alpha=popup(L"STATIC",WS_EX_LAYERED,area.left+55,area.top+55);
    HWND pass=popup(L"STATIC",WS_EX_TRANSPARENT,area.left+55,area.top+55);
    HWND controller=popup(helperClass,0,area.left+32,area.top+80);
    if(!second || !tool || !alpha || !pass || !controller)return 3;
    // Exit even if the testing process was interrupted.
    while(MsgWaitForMultipleObjects(1,&parent,FALSE,30000,QS_ALLINPUT)==WAIT_OBJECT_0+1){
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT){CloseHandle(parent);return 0;}
            DispatchMessageW(&msg);
        }
    }
    CloseHandle(parent);
    return 4;
}
struct Helper {
    PROCESS_INFORMATION process{};
    HWND controller=nullptr;
    void create(){
        wchar_t path[1024];
        check(GetModuleFileNameW(nullptr,path,std::size(path))>0,"test module");
        std::wstring args=L"\""+std::wstring(path)+L"\" --fixture "+std::to_wstring(GetCurrentProcessId());
        STARTUPINFOW si{};
        si.cb=sizeof si;
        check(CreateProcessW(path,args.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&process),
              "create helper");
        for(int i=0;i<250 && !controller;++i){
            HWND w=nullptr;
            while((w=FindWindowExW(nullptr,w,helperClass,nullptr))){
                DWORD pid=0;
                GetWindowThreadProcessId(w,&pid);
                if(pid==process.dwProcessId && IsWindowVisible(w)){controller=w;break;}
            }
            if(!controller)Sleep(10);
        }
        check(controller!=nullptr,"helper window");
    }
    DWORD_PTR doAction(Action a){
        DWORD_PTR result=0;
        check(SendMessageTimeoutW(controller,command,a,0,SMTO_ABORTIFHUNG,2000,&result) && result,
              "fixture operation");
        return result;
    }
    ~Helper(){
        if(!process.hProcess)return;
        if(controller)PostMessageW(controller,WM_CLOSE,0,0);
        WaitForSingleObject(process.hProcess,2000);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
};
void pump(){
    MSG msg;
    while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);
}
const WindowInfo* find(const Desktop& d,Window w){
    for(const auto& v:d.snapshot().windows)if(v.hwnd==w)return &v;
    return nullptr;
}
template<class Check>
void change(Desktop& d,Helper& h,Action a,Check ok,const char* label){
    auto before=d.stats();
    h.doAction(a);
    auto limit=GetTickCount64()+1100;
    while(GetTickCount64()<limit){
        pump();
        d.poll({});
        if(d.stats().events>before.events && ok()){
            check(d.stats().fallback==before.fallback,"hook response before fallback");
            return;
        }
        Sleep(5);
    }
    throw std::runtime_error(label);
}
void test(){
    Helper helper;
    helper.create();
    Desktop d;
    Options options;
    check(d.start() && d.start(),"install hooks");
    d.onlyProcess(GetCurrentProcessId());
    HWND local=popup(L"STATIC",0,70,90);
    check(local && d.poll(options) && d.snapshot().windows.empty(),"ignore own windows");
    DestroyWindow(local);
    d.onlyProcess(helper.process.dwProcessId);
    check(d.poll(options),"first fixture snapshot");
    check(!d.snapshot().displays.empty(),"display lookup");
    for(const auto& m:d.snapshot().displays){
        check(m.screen.width()>0 && m.work.height()>0 && m.dpi>0,"display geometry and DPI");
        check(m.work.left>=m.screen.left && m.work.right<=m.screen.right &&
              m.work.top>=m.screen.top && m.work.bottom<=m.screen.bottom,"physical work bounds");
        std::printf("screen [%d,%d,%d,%d] work [%d,%d,%d,%d] dpi %d taskbar [%d,%d,%d,%d] autoHide %d\n",
            m.screen.left,m.screen.top,m.screen.right,m.screen.bottom,
            m.work.left,m.work.top,m.work.right,m.work.bottom,m.dpi,
            m.taskbar.left,m.taskbar.top,m.taskbar.right,m.taskbar.bottom,m.autoHide);
    }
    Window target=0;
    int tools=0;
    for(const auto& v:d.snapshot().windows){
        check(v.occludes,"opaque occlusion");
        if(!v.eligible){++tools;check(!d.candidate(v.hwnd),"tool candidate");}
        else if(v.hwnd!=key(helper.controller))target=v.hwnd;
    }
    check(d.snapshot().windows.size()==3 && tools==1 && target,"tool, layered and transparent filters");
    const WindowInfo initial=*find(d,target);
    check(d.candidate(target) && !initial.app.empty(),"executable identity");
    RECT r{};
    check(SUCCEEDED(DwmGetWindowAttribute(reinterpret_cast<HWND>(target),DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof r))
        && initial.rect.left==r.left && initial.rect.top==r.top && initial.rect.right==r.right
        && initial.rect.bottom==r.bottom,"native DWM bounds");
    auto revision=d.snapshot().revision;
    check(!d.poll(options,true) && d.snapshot().revision==revision,"stable forced scan");
    const auto scans=d.stats().scans;
    for(int i=0;i<10000;++i)check(!d.poll(options),"repeated idle polls");
    check(d.stats().scans==scans,"no per-frame desktop scans");
    std::printf("PASS own/transparent/tool filtering, DWM frame, 10000 idle polls without rescan\n");

    std::wstring upper=initial.app;
    CharUpperBuffW(upper.data(),DWORD(upper.size()));
    options.excluded=L"ignored.exe; \t"+upper+L" ;other.exe";
    check(d.poll(options) && !find(d,target)->eligible && find(d,target)->occludes && d.candidate(target),
          "case insensitive process exclusion");
    options.excluded.clear();
    check(d.poll(options) && find(d,target)->eligible,"clear process exclusion");
    d.exclude(target,true,initial.generation+1);
    check(!d.excluded(target),"stale generation guard");
    d.exclude(target,true,initial.generation);
    check(d.poll(options) && d.excluded(target) && !find(d,target)->eligible && find(d,target)->occludes &&
          find(d,key(helper.controller))->eligible,"single-window exclusion");
    change(d,helper,Move,[&]{auto v=find(d,target);return v && v->rect.left==-35 && v->rect.width()==306;},
           "move and resize to negative x");
    check(find(d,target)->generation==initial.generation,"moving identity");
    change(d,helper,Hide,[&]{return !find(d,target);},"hide");
    change(d,helper,Show,[&]{return find(d,target)!=nullptr;},"show");
    check(d.excluded(target) && !find(d,target)->eligible,"persist exclusion over hide/show");
    change(d,helper,Cloak,[&]{return !find(d,target);},"cloak");
    change(d,helper,Uncloak,[&]{return find(d,target)!=nullptr;},"uncloak");
    check(find(d,target)->generation==initial.generation,"cloak keeps identity");
    d.clearExcluded();
    check(d.poll(options) && find(d,target)->eligible,"clear individual exclusions");
    change(d,helper,Minimize,[&]{return !find(d,target);},"minimize");
    change(d,helper,Restore,[&]{return find(d,target)!=nullptr;},"restore");
    change(d,helper,Reorder,[&]{return d.snapshot().windows.back().hwnd==target;},"z order");
    std::printf("PASS process and window exclusions, move/resize to x=-35, hide/show, cloak, minimize/restore, Z order\n");

    d.watch(target,target);
    const auto before=d.stats();
    change(d,helper,Burst,[&]{auto v=find(d,target);return v && v->rect.left==d.snapshot().displays[0].work.left+109;},
           "burst move");
    const auto burst=d.stats().scans-before.scans;
    check(burst<10,"coalesced move events");
    check(d.stats().tracked>before.tracked,"tracked refresh while both pets ride the same window");
    d.watch(0,target);
    change(d,helper,Move,[&]{auto v=find(d,target);return v && v->rect.left==-35;},
           "second pet moves independently");
    check(!d.motionPending(),"clear tracked updates");
    d.watch(0,0);
    std::puts("PASS fast motion tracking, shared and single supports");
    d.exclude(target);
    check(d.poll(options),"exclude before destruction");
    change(d,helper,Remove,[&]{return !find(d,target);},"destroy");
    check(!d.excluded(target),"expire destroyed exclusion");
    Window fresh=helper.doAction(Recreate);
    check(d.poll(options,true) && find(d,fresh) && find(d,fresh)->eligible &&
          find(d,fresh)->generation!=initial.generation,"fresh identity");
    Sleep(1550);
    auto n=d.stats().fallback;
    check(!d.poll(options) && d.stats().fallback==n+1,"low-frequency fallback");
    auto total=d.stats();
    std::printf("PASS 40 moves in %llu scans, destroy/recreate, idle fallback\n",
                static_cast<unsigned long long>(burst));
    std::printf("hooks %u events %llu scans %llu revisions %llu fallback %llu mean %.1f us max %llu us\n",
        total.hooks,total.events,total.scans,total.changed,total.fallback,double(total.totalUs)/total.scans,total.maxUs);
    d.stop();
    d.stop();
    check(!d.stats().hooks && !d.poll(options,true),"stop");
    check(d.start() && d.poll(options),"restart");
}
} // namespace
int main(int argc,char** argv){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(argc==3 && std::string(argv[1])=="--fixture")return fixture(std::stoul(argv[2]));
    try{fullscreenTests();test();std::puts("PASS native desktop discovery and hook cleanup");return 0;}
    catch(const std::exception& e){std::fprintf(stderr,"FAIL %s\n",e.what());return 1;}
}
