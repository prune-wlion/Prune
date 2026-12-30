// Geometry-only compatibility check. The broker creates a fresh desktop and
// lifetime job, then starts this probe + one isolated, blank test process there.
// No title lookup, no global desktop search, no synthetic input.
#include "interior_sensor.h"
#include "interior_terrain.h"
#include "terrain_graph.h"
#include "playground.h"
#include <windows.h>
#include <dwmapi.h>
#include <uiautomation.h>
#include <wrl/client.h>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <iomanip>
using namespace prune::terrain;
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
namespace {
std::ofstream report;
std::ofstream frames;
std::wstring quote(const std::wstring& s){return L"\""+s+L"\"";}
std::wstring desktopName(HDESK d){
    wchar_t buf[192]{};DWORD n=0;
    if(!GetUserObjectInformationW(d,UOI_NAME,buf,sizeof(buf),&n))return {};
    return buf;
}
struct Target {
    DWORD pid;
    HWND window=nullptr;
    int area=0;
};
BOOL CALLBACK candidates(HWND h,LPARAM data){
    auto& t=*reinterpret_cast<Target*>(data);
    DWORD pid=0;
    RECT b{};
    if(!GetWindowThreadProcessId(h,&pid)||pid!=t.pid||GetAncestor(h,GA_ROOT)!=h||
       !IsWindowVisible(h)||IsIconic(h)||!GetClientRect(h,&b))return TRUE;
    int area=int(b.right*b.bottom);
    if(b.right>400&&b.bottom>340&&area>t.area){
        t.window=h;t.area=area;
    }
    return TRUE;
}
// Optional diagnostics restricted to known structural containers on the
// test desktop. Do not follow documents, lists, edits or any foreign process.
struct Roles {
    ComPtr<IUIAutomation2> api;
    ComPtr<IUIAutomationTreeWalker> walker;
    ComPtr<IUIAutomationCacheRequest> cache;
    DWORD pid=0;
    ULONGLONG deadline=0;
    int remaining=100;
    POINT origin{};
    HWND rootHandle=nullptr;
    // Diagnose a rejected peer only when its HWND belongs to THIS temporary
    // job, is physically a child of the blank fixture and its PID agrees.
    // No UIA descent, names, message sends or access to other applications.
    void maskStyle(UIA_HWND raw,DWORD owner){
        auto hwnd=reinterpret_cast<HWND>(raw);
        DWORD pid=0;
        if(!hwnd||!owner||!GetWindowThreadProcessId(hwnd,&pid)||pid!=owner||
           GetAncestor(hwnd,GA_ROOT)!=rootHandle){
            report<<"    not a verified child\n";return;
        }
        BOOL own=FALSE;
        auto desktop=desktopName(GetThreadDesktop(GetCurrentThreadId()));
        HANDLE job=OpenJobObjectW(JOB_OBJECT_QUERY,FALSE,desktop.c_str());
        HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
        if(job&&process)IsProcessInJob(process,job,&own);
        if(job)CloseHandle(job);
        if(process)CloseHandle(process);
        if(!own){report<<"    not verified as part of lab job\n";return;}
        RECT r{};
        if(!GetWindowRect(hwnd,&r))return;
        DWORD style=GetWindowLongW(hwnd,GWL_STYLE),ex=GetWindowLongW(hwnd,GWL_EXSTYLE);
        wchar_t cls[100]{};
        GetClassNameW(hwnd,cls,100);
        report<<"    own job direct="<<(GetParent(hwnd)==rootHandle)
              <<" visible="<<bool(IsWindowVisible(hwnd))<<" disabled="<<bool(style&WS_DISABLED)
              <<" transparent="<<bool(ex&WS_EX_TRANSPARENT)<<" layered="<<bool(ex&WS_EX_LAYERED)
              <<" d3d="<<(!lstrcmpiW(cls,L"Intermediate D3D Window"))
              <<" physical "<<r.left-origin.x<<","<<r.top-origin.y<<" "
              <<r.right-r.left<<"x"<<r.bottom-r.top<<"\n";
    }
    void children(IUIAutomationElement* parent,int depth,std::string branch={}){
        if(depth>14||remaining<=0||GetTickCount64()>=deadline){
            report<<"  limit at "<<branch<<"\n";return;
        }
        ComPtr<IUIAutomationElement> element;
        auto hr=walker->GetFirstChildElementBuildCache(parent,cache.Get(),&element);
        if(FAILED(hr)){
            report<<"  unknown children "<<branch<<"\n";return;
        }
        if(!element){report<<"  empty "<<branch<<" hr="<<hr<<"\n";return;}
        unsigned slot=0;
        while(element&&remaining-->0&&GetTickCount64()<deadline){
            auto path=branch+"."+std::to_string(++slot);
            CONTROLTYPEID kind=0;
            int owner=0;
            BOOL hidden=TRUE;
            RECT r{};
            if(SUCCEEDED(element->get_CachedProcessId(&owner))&&DWORD(owner)==pid&&
               SUCCEEDED(element->get_CachedControlType(&kind))&&
               SUCCEEDED(element->get_CachedIsOffscreen(&hidden))&&
               SUCCEEDED(element->get_CachedBoundingRectangle(&r))){
                UIA_HWND raw{};
                const bool known=SUCCEEDED(element->get_CachedNativeWindowHandle(&raw));
                const auto hw=reinterpret_cast<HWND>(raw);
                DWORD childPid=0;
                const char* native=!known?"unavailable":!hw?"virtual":hw==rootHandle?"root":
                     (GetWindowThreadProcessId(hw,&childPid)&&childPid==pid&&
                      GetAncestor(hw,GA_ROOT)==rootHandle)?"child":"unverified";
                report<<path<<" "<<kind<<" "<<r.left-origin.x<<","<<r.top-origin.y<<" "
                      <<r.right-r.left<<"x"<<r.bottom-r.top<<" "<<native<<" offscreen="<<hidden<<"\n";
                if(!hidden&&(kind==UIA_PaneControlTypeId||kind==UIA_GroupControlTypeId||
                   kind==UIA_WindowControlTypeId))
                    children(element.Get(),depth+1,path);
            }else{
                // Do not enter other processes. These fields were already
                // cached on the parent's walker and only act as masks.
                UIA_HWND raw{};
                element->get_CachedNativeWindowHandle(&raw);
                element->get_CachedControlType(&kind);
                element->get_CachedIsOffscreen(&hidden);
                element->get_CachedBoundingRectangle(&r);
                report<<path<<" rejected "<<(owner?"other-process":"no-owner")
                      <<" native="<<bool(raw)<<" type="<<kind<<" offscreen="<<hidden
                      <<" "<<r.right-r.left<<"x"<<r.bottom-r.top<<"\n";
                if(depth==1)maskStyle(raw,DWORD(owner));
            }
            if(GetTickCount64()>=deadline||remaining<=0)return;
            ComPtr<IUIAutomationElement> next;
            if(FAILED(walker->GetNextSiblingElementBuildCache(element.Get(),cache.Get(),&next)))return;
            element=std::move(next);
        }
    }
    void inspect(Target target){
        pid=target.pid;
        rootHandle=target.window;
        if(FAILED(CoCreateInstance(__uuidof(CUIAutomation8),nullptr,CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&api)))||FAILED(api->put_ConnectionTimeout(90))||
            FAILED(api->put_TransactionTimeout(100))||FAILED(api->get_RawViewWalker(&walker))||
            FAILED(api->CreateCacheRequest(&cache))||FAILED(cache->put_TreeScope(TreeScope_Element)))return;
        for(int id:{UIA_ProcessIdPropertyId,UIA_ControlTypePropertyId,UIA_NativeWindowHandlePropertyId,
                    UIA_IsOffscreenPropertyId,UIA_BoundingRectanglePropertyId})
            if(FAILED(cache->AddProperty(id)))return;
        ComPtr<IUIAutomationElement> root;
        int owner=0;
        if(FAILED(api->ElementFromHandleBuildCache(target.window,cache.Get(),&root))||!root||
            FAILED(root->get_CachedProcessId(&owner))||DWORD(owner)!=pid)return;
        deadline=GetTickCount64()+1200;
        ClientToScreen(target.window,&origin);
        report<<"bounded diagnostic (slot, control type, client-relative x y, width x height)\n";
        children(root.Get(),1);
    }
};
// Validate geometry clipping with a real, empty, nonactivating covering HWND
// on the lab desktop. Insert its measured rectangle in the graph in front of
// the candidate only after checking actual z-order. No screen capture.
// Test the production motor on one immutable real snapshot. The window stays on
// the private desktop. This is fixed-step integration, never a render or input.
void exercise(const Snapshot& s,const Graph& graph,int from,int to,Point goal,Box client,int dip){
    const auto& surface=graph.surfaces[from];
    const auto& display=s.displays[surface.display];
    const auto& work=display.work;
    const bool floor=surface.kind==Kind::Floor;
    const char* origin=floor?"floor":"right";
    Point start{(surface.a.x+surface.b.x)*.5,(surface.a.y+surface.b.y)*.5};
    prune::Placement pos;
    pos.screens({{work.left,work.top,work.right,work.bottom,display.dpi}});
    pos.crawler(true);
    pos.gravity(true);
    pos.restore(int(start.x),int(start.y),dip,true);
    Ride ride(true);
    Options options;
    bool ready=floor?pos.grounded()&&ride.support(pos,graph)==from:ride.place(pos,s,graph,from,start);
    if(floor)start.x=pos.x();
    constexpr double dt=1./60;
    for(int leg=0;leg<2&&ready;++leg){
        int destination=leg==0?to:from;
        Point aim=leg==0?goal:start;
        ready=ride.route(pos,s,graph,destination,aim,options);
        int ticks=0,bad=0,lipTicks=0,dropTicks=0;
        double maxStep=0,maxTurn=0,maxPoseTurn=0,maxLipStep=0,maxLipTurn=0,maxDropTurn=0,endError=0;
        double lastPose=ride.turn;
        while(ready&&ride.routing()&&ticks<7200){
            auto p=Point{ride.x,ride.y};
            auto angleBefore=ride.turn;
            bool pivot=ride.path[ride.cursor].lipTurn;
            int move=ride.move();
            ride.tick(dt,pos,s,graph,options);
            pos.tick(float(dt));
            prune::Pose pose{};
            ride.shape(pose,0,0);
            const double step=std::hypot(p.x-ride.x,p.y-ride.y);
            const double turn=std::abs(std::remainder(ride.turn-angleBefore,6.283185307179586));
            const double change=std::abs(std::remainder(pose.wallTurn-lastPose,6.283185307179586));
            lastPose=pose.wallTurn;
            const bool anomaly=!std::isfinite(step+turn+pose.stretch+pose.wallTurn+ride.vx+ride.vy)||
                step>.25*ride.h||turn>.35||change>.35||ride.freefall||ride.failures||
                (std::abs(pos.x()-ride.x)>1||std::abs(pos.y()-ride.y)>1);
            bad+=anomaly;
            lipTicks+=pivot;
            maxStep=std::max(maxStep,step);maxTurn=std::max(maxTurn,turn);
            maxPoseTurn=std::max(maxPoseTurn,change);
            if(pivot){
                maxLipStep=std::max(maxLipStep,step);
                maxLipTurn=std::max(maxLipTurn,change);
            }
            if(move==int(Move::Drop)){
                ++dropTicks;
                maxDropTurn=std::max(maxDropTurn,change);
            }
            ++ticks;
            frames<<client.width()<<','<<dip<<','<<origin<<','<<leg<<','<<ticks<<','<<move<<','
                  <<pivot<<','<<ride.x-client.left<<','<<ride.y-client.top<<','<<step<<','
                  <<ride.turn<<','<<turn<<','<<ride.arrived<<','<<anomaly<<','
                  <<pose.wallTurn<<','<<change<<'\n';
        }
        endError=std::hypot(ride.foot.point.x-aim.x,ride.foot.point.y-aim.y);
        ready=ready&&ticks>0&&lipTicks>0&&ride.arrived&&!ride.routing()&&
              ride.surface==destination&&endError<.01;
        report<<"motor "<<origin<<" "<<dip<<"DIP "<<(leg?"back":"out")<<" arrived="<<ready
              <<" ok="<<(ready&&!bad)
              <<" ticks="<<ticks<<" lipTicks="<<lipTicks<<" maxStep="<<maxStep
              <<" maxTurn="<<maxTurn<<" maxPoseTurn="<<maxPoseTurn
              <<" maxLipStep="<<maxLipStep<<" maxLipTurn="<<maxLipTurn
              <<" dropTicks="<<dropTicks<<" maxDropTurn="<<maxDropTurn
              <<" endpointError="<<endError<<" bad="<<bad<<'\n';
    }
    if(!ready)report<<"motor incomplete "<<origin<<" "<<dip<<"DIP\n";
}
void planCheck(Target,Snapshot,Box,bool execute=false);
bool cover(const Target& target,Snapshot s,const Surface& edge,Box client={},int seam=0){
    if(!horizontal(edge.kind)&&edge.kind!=Kind::Under)return false;
    if(edge.b.x-edge.a.x<500)return false;
    int x=seam?int(edge.b.x)-(seam==1?16:0):int((edge.a.x+edge.b.x)*.5)-102;
    int y=int(edge.a.y)-25;
    const int width=seam==1?32:seam==2?1:204;
    HWND mask=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"",WS_POPUP,
         x,y,width,50,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!mask)return false;
    RECT r{};
    bool above=false;
    if(SetWindowPos(mask,HWND_TOP,x,y,width,50,SWP_NOACTIVATE|SWP_SHOWWINDOW)&&GetWindowRect(mask,&r)){
        HWND w=target.window;
        for(int i=0;w&&i<16;++i){
            w=GetWindow(w,GW_HWNDPREV);
            if(w==mask){above=true;break;}
        }
    }
    if(above){
        s.windows.insert(s.windows.begin(),WindowInfo{Window(mask),1,
            {int(r.left),int(r.top),int(r.right),int(r.bottom)}, {},false,true});
        Graph clipped;
        clipped.build(s);
        int pieces=0;
        bool clear=true;
        for(auto& p:clipped.surfaces)if(p.hwnd==edge.hwnd&&p.kind==edge.kind){
            ++pieces;
            if(p.a.x<r.right&&p.b.x>r.left)clear=false;
        }
        report<<"cover verified higher HWND, "<<(r.right-r.left)
              <<"px, pieces="<<pieces<<", clear="<<clear<<"\n";
        if(seam)planCheck(target,s,client);
    }
    DestroyWindow(mask);
    return above;
}
void planCheck(Target target,Snapshot s,Box client,bool execute){
    RECT rect{},extended{};
    if(!GetWindowRect(target.window,&rect))return;
    if(SUCCEEDED(DwmGetWindowAttribute(target.window,DWMWA_EXTENDED_FRAME_BOUNDS,
                                      &extended,sizeof(extended)))&&
       extended.right>extended.left&&extended.bottom>extended.top)rect=extended;
    const Window owner=Window(target.window);
    s.windows.push_back({owner,1,{int(rect.left),int(rect.top),int(rect.right),int(rect.bottom)}, {}});
    Graph graph;
    graph.build(s);
    report<<"planner host vs client "<<rect.left-client.left<<","<<rect.top-client.top<<" "
          <<rect.right-rect.left<<"x"<<rect.bottom-rect.top<<"\n";
    int rightLinks=0;
    for(auto& e:graph.links)if(e.lipTurn&&
        (graph.surfaces[e.from].kind==Kind::Right||graph.surfaces[e.to].kind==Kind::Right))
        ++rightLinks;
    report<<"right seam directed links="<<rightLinks<<"\n";
    for(int to=0;to<int(graph.surfaces.size());++to){
        const auto& lip=graph.surfaces[to];
        if(lip.host!=owner||lip.kind!=Kind::Under)continue;
        Point goal{lip.a.x+lip.length()*.70,lip.a.y};
        for(int size:{32,48,64}){
            const double h=size*s.displays.front().dpi/96.;
            Ability zy{true,h,1.87*h,1.42*h,20*h,10.8*h};
            const char* kinds[]={"floor","shelf","left","right","underside","screenLeft","screenRight"};
            report<<"planner zy "<<size<<"DIP";
            for(int from=0;from<int(graph.surfaces.size());++from){
                auto& source=graph.surfaces[from];
                if(from!=to&&source.hwnd!=owner&&source.kind!=Kind::Floor)continue;
                Point mid{(source.a.x+source.b.x)*.5,(source.a.y+source.b.y)*.5};
                auto route=graph.plan(from,mid,to,goal,zy);
                auto back=graph.plan(to,goal,from,mid,zy);
                report<<" "<<(from==to?"alreadyHanging":kinds[int(source.kind)])<<"=";
                if(!route.steps.empty())report<<route.steps.size();
                else report<<route.reason;
                report<<"/";
                if(!back.steps.empty())report<<back.steps.size();
                else report<<back.reason;
            }
            report<<"\n";
            if(execute)for(int from=0;from<int(graph.surfaces.size());++from){
                const auto& a=graph.surfaces[from];
                if(a.kind==Kind::Floor||(a.kind==Kind::Right&&a.hwnd==owner))
                    exercise(s,graph,from,to,goal,client,size);
            }
        }
    }
}
void measure(Target target,bool edgeApp){
    InteriorSensor sensor;
    InteriorTracks tracker;
    std::uint64_t serial=0;
    const auto root=Window(target.window);
    const char* names[]={"toolbar","pane","separator","thumb","status"};
    bool recorded=false,covered=false;
    for(int round=0;round<(edgeApp?14:9);round++){
        if(round==9){
            DWORD owner=0;
            RECT r{};
            if(GetWindowThreadProcessId(target.window,&owner)&&owner==target.pid&&
               GetWindowRect(target.window,&r)){
                auto width=r.right-r.left;
                SetWindowPos(target.window,nullptr,0,0,width-38,r.bottom-r.top-20,
                    SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOZORDER);
                report<<"resize own private fixture only\n";
            }
        }
        if(round)Sleep(240);
        const bool uia=round>0;
        if(!sensor.request(root,target.pid,1,uia)){report<<"busy\n";continue;}
        InteriorFrame frame;
        auto start=GetTickCount64();
        while(!sensor.poll(frame)&&GetTickCount64()-start<1000)Sleep(2);
        if(frame.root!=root){report<<"provider stall\n";break;}
        tracker.accept(frame,GetDpiForWindow(target.window),serial);
        Snapshot s;
        tracker.append(s.windows,root,frame.client);
        MONITORINFO m{};m.cbSize=sizeof(m);
        if(!GetMonitorInfoW(MonitorFromWindow(target.window,MONITOR_DEFAULTTONEAREST),&m))return;
        auto box=[](RECT r){return Box{int(r.left),int(r.top),int(r.right),int(r.bottom)};};
        s.displays.push_back({box(m.rcMonitor),box(m.rcWork),{},int(GetDpiForWindow(target.window))});
        Graph graph;graph.build(s);
        size_t surfaces=0;
        for(auto& edge:graph.surfaces)if(edge.host==root)++surfaces;
        report<<"sample "<<round<<" "<<(uia?"UIA+native":"native")
              <<" client="<<frame.client.width()<<"x"<<frame.client.height()<<" dpi="<<s.displays[0].dpi
              <<" us="<<frame.elapsedUs<<" timeout="<<frame.timedOut<<" parts="<<frame.parts.size()
              <<" candidates="<<tracker.tracks.size()<<" supported="<<s.windows.size()
              <<" graphEdges="<<surfaces<<"\n";
        for(auto& edge:graph.surfaces)if(edge.host==root)
            report<<"  contact #"<<(edge.hwnd&0xffffu)<<" kind="<<int(edge.kind)<<" from "
                  <<edge.a.x-frame.client.left<<","<<edge.a.y-frame.client.top<<" to "
                  <<edge.b.x-frame.client.left<<","<<edge.b.y-frame.client.top<<"\n";
        if(edgeApp&&!covered&&round>=4)for(auto& edge:graph.surfaces)if(edge.host==root&&cover(target,s,edge)){
            covered=true;
            break;
        }
        if(surfaces&&(round==8||round==13)){
            report<<"open, forward/reverse step counts or reasons\n";
            planCheck(target,s,frame.client,true);
            for(const auto& edge:graph.surfaces)if(edge.host==root&&edge.kind==Kind::Under){
                for(int mode:{1,2}){
                    report<<"cover right seam mode="<<mode<<"\n";
                    cover(target,s,edge,frame.client,mode);
                }
                report<<"after removing masks\n";
                planCheck(target,s,frame.client);
                break;
            }
        }
        if(round==0||round==8||(!recorded&&!frame.parts.empty()))for(auto& p:frame.parts){
            recorded|=uia;
            report<<"  "<<names[int(p.kind)]<<" "<<p.rect.left-frame.client.left<<","
                  <<p.rect.top-frame.client.top<<" "<<p.rect.width()<<"x"<<p.rect.height()
                  <<" masks="<<p.masks.size()<<"\n";
            for(auto& b:p.masks)
                report<<"    mask "<<b.left-frame.client.left<<","<<b.top-frame.client.top<<" "
                      <<b.width()<<"x"<<b.height()<<"\n";
        }
        report.flush();
    }
    if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){
        Roles{}.inspect(target);
        CoUninitialize();
    }
}
int worker(std::wstring desktop,fs::path exe,fs::path dir,bool edge){
    auto d=GetThreadDesktop(GetCurrentThreadId());
    if(desktopName(d)!=desktop||desktop.rfind(L"PruneGeometry_",0)!=0)return 5;
    report.open(dir/L"result.txt");
    if(edge){
        frames.open(dir/L"frames.csv");
        frames<<"clientWidth,dip,origin,leg,tick,move,lipTurn,x,y,deltaPx,turnRad,deltaRad,arrived,anomaly,poseRollRad,poseDeltaRad\n"
              <<std::fixed<<std::setprecision(5);
    }
    report<<"private desktop, fixture PID only, fresh profile, "<<(edge?"Edge":"VS Code")<<"\n";
    SetEnvironmentVariableW(L"VSCODE_IPC_HOOK_CLI",nullptr);
    SetEnvironmentVariableW(L"VSCODE_IPC_HOOK",nullptr);
    SetEnvironmentVariableW(L"VSCODE_PORTABLE",nullptr);
    SetEnvironmentVariableW(L"ELECTRON_RUN_AS_NODE",nullptr);
    auto profile=dir/L"profile";
    if(!fs::create_directory(profile))return 6;
    auto cmd=quote(exe.wstring())+L" --user-data-dir="+quote(profile.wstring())+
        L" --disable-sync --disable-extensions --no-first-run --no-default-browser-check"
        L" --disable-background-networking --disable-background-mode --disable-component-update"
        L" --disable-breakpad --disable-crash-reporter --proxy-server=http://127.0.0.1:9"
        L" \"--host-resolver-rules=MAP * ~NOTFOUND\" --disable-default-apps";
    if(edge)cmd+=L" --inprivate about:blank";
    else {
        fs::create_directory(profile/L"User");
        fs::create_directory(dir/L"extensions");
        std::ofstream(profile/L"User"/L"settings.json")<<
            R"({"telemetry.telemetryLevel":"off","update.mode":"none","extensions.autoCheckUpdates":false,"extensions.autoUpdate":false,"workbench.startupEditor":"none","workbench.enableExperiments":false,"chat.disableAIFeatures":true,"window.restoreWindows":"none","http.proxy":"http://127.0.0.1:9"})";
        cmd+=L" --sync off --new-window --disable-telemetry --extensions-dir="+quote((dir/L"extensions").wstring());
    }
    STARTUPINFOW si{};si.cb=sizeof(si);si.lpDesktop=desktop.data();
    si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_SHOWNOACTIVATE;
    PROCESS_INFORMATION proc{};
    if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,dir.c_str(),&si,&proc)){
        report<<"app launch failed "<<GetLastError()<<"\n";return 7;
    }
    Target target{proc.dwProcessId};
    for(int i=0;i<90&&!target.window;i++){
        if(WaitForSingleObject(proc.hProcess,120)!=WAIT_TIMEOUT)break;
        EnumDesktopWindows(d,candidates,LPARAM(&target));
    }
    if(target.window){
        Sleep(2400);
        target.window=nullptr;target.area=0;
        EnumDesktopWindows(d,candidates,LPARAM(&target));
    }
    if(target.window)measure(target,edge);
    else report<<"No visible top-level fixture root in the original process. No other process queried.\n";
    report.flush();
    DWORD owner=0;
    if(target.window&&GetWindowThreadProcessId(target.window,&owner)&&owner==target.pid)
        PostMessageW(target.window,WM_CLOSE,0,0);
    WaitForSingleObject(proc.hProcess,1800);
    CloseHandle(proc.hThread);CloseHandle(proc.hProcess);
    return target.window?0:8;
}
}
int wmain(int argc,wchar_t** argv){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(argc==6&&std::wstring(argv[1])==L"--private")
        return worker(argv[2],argv[3],argv[4],std::wstring(argv[5])==L"edge");
    if(argc!=4)return 1;
    auto dir=fs::absolute(argv[2]);
    if(!fs::create_directory(dir))return 2;
    std::wstring desktop=L"PruneGeometry_"+std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(GetTickCount64());
    auto desk=CreateDesktopW(desktop.c_str(),nullptr,nullptr,0,
        DESKTOP_READOBJECTS|DESKTOP_WRITEOBJECTS|DESKTOP_ENUMERATE|DESKTOP_CREATEWINDOW,nullptr);
    if(!desk)return 3;
    HANDLE job=CreateJobObjectW(nullptr,desktop.c_str());
    if(job&&GetLastError()==ERROR_ALREADY_EXISTS)return 4;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits)))return 4;
    auto probe=fs::absolute(argv[0]);
    auto cmd=quote(probe.wstring())+L" --private "+desktop+L" "+quote(argv[1])+L" "+quote(dir.wstring())+L" "+argv[3];
    STARTUPINFOW si{};si.cb=sizeof(si);si.lpDesktop=desktop.data();si.dwFlags=STARTF_USESHOWWINDOW;
    si.wShowWindow=SW_HIDE;
    PROCESS_INFORMATION proc{};
    if(!CreateProcessW(probe.c_str(),cmd.data(),nullptr,nullptr,FALSE,
         CREATE_SUSPENDED|CREATE_NO_WINDOW,nullptr,dir.c_str(),&si,&proc))return 9;
    DWORD code=10;
    if(AssignProcessToJobObject(job,proc.hProcess)){
        ResumeThread(proc.hThread);
        if(WaitForSingleObject(proc.hProcess,27000)==WAIT_OBJECT_0)GetExitCodeProcess(proc.hProcess,&code);
    }else TerminateProcess(proc.hProcess,10); // our suspended, never-started test worker only
    CloseHandle(proc.hThread);CloseHandle(proc.hProcess);CloseHandle(job);CloseDesktop(desk);
    return int(code);
}
