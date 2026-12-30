#include "interior_fixture.h"
// Optional standalone build: compile this file with -DPRUNE_TEST_SENSOR_FOCUS
// and shell_geometry.cpp only. Replace the foreground query at compile time
// so even focus-switch tests never activate a desktop window. HWND ownership,
// geometry, provider requests, foreground guards and threading are all real.
#ifdef PRUNE_TEST_SENSOR_FOCUS
#include <atomic>
namespace {
std::atomic<HWND> activeFixture{};
std::atomic<long> loseAfterType{};
std::atomic<DWORD> obscureForThread{};
HWND testForegroundWindow(){
    if(GetCurrentThreadId()==obscureForThread.load())return nullptr;
    long limit=loseAfterType.load();
    if(limit&&InterlockedCompareExchange(&fixture->types,0,0)>=limit&&
       loseAfterType.compare_exchange_strong(limit,0))return nullptr;
    return activeFixture.load();
}
}
#define GetForegroundWindow testForegroundWindow
#include "../src/interior_sensor.cpp"
#undef GetForegroundWindow
#endif
namespace {
bool wait(InteriorSensor& sensor,InteriorFrame& f,unsigned timeout=1500){
    auto start=GetTickCount64();
    do {
        if(sensor.poll(f))return true;
        MSG message{};
        while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE))DispatchMessageW(&message);
        MsgWaitForMultipleObjectsEx(0,nullptr,4,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }while(GetTickCount64()-start<timeout);
    return false;
}
Window get(const InteriorFrame& f,InteriorKind kind){
    for(auto& p:f.parts)if(!p.native&&p.kind==kind)return p.id;
    return 0;
}
#ifdef PRUNE_TEST_SENSOR_FOCUS
void switchCases(InteriorSensor& sensor,DWORD pid){
    const Window w=Window(fixture->root);
    InteriorFrame f;
    activeFixture=fixture->root;
    assert(sensor.request(w,pid,51,false,w)&&wait(sensor,f));
    assert(f.client.width()==620&&f.parts.size()==2);
    // The initial scan already has two real native rails. Lose the guard
    // once after the first UIA control type, then report it regained.
    loseAfterType=InterlockedCompareExchange(&fixture->types,0,0)+1;
    assert(sensor.request(w,pid,52,true,w)&&wait(sensor,f));
    assert(!loseAfterType.load()&&!f.timedOut&&f.generation==52);
    assert(!f.client.width()&&f.parts.empty()&&f.fallback.empty());
    // Worker sees uninterrupted ownership, but the polling thread loses
    // focus before delivery. A provider timeout must not leak native rails.
    InterlockedExchange(&fixture->slow,1);
    assert(sensor.request(w,pid,53,true,w));
    obscureForThread=GetCurrentThreadId();
    assert(wait(sensor,f)&&!fixture->slow&&f.generation==53);
    assert(!f.client.width()&&f.parts.empty()&&f.fallback.empty()&&!f.timedOut);
    obscureForThread=0;
    activeFixture=nullptr;
    Sleep(270);
    assert(!fixture->values&&!fixture->names&&!fixture->patterns);
    std::cout<<"PASS guarded foreground success, in-flight loss/regain, stale timeout fallback discarded"<<std::endl;
}
#endif

// Private controls model the two distinct renderer shells. The nested
// toolbar below a content boundary must be invisible to both readers.
void shellCases(){
    assert(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    Fixture local{};
    fixture=&local;
    HMODULE uia=LoadLibraryExW(L"UIAutomationCore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    assert(uia);
    host=(decltype(host))(void*)GetProcAddress(uia,"UiaHostProviderFromHwnd");
    send=(decltype(send))(void*)GetProcAddress(uia,"UiaReturnRawElementProvider");
    assert(host&&send);
    INITCOMMONCONTROLSEX init{sizeof(init),ICC_BAR_CLASSES|ICC_LISTVIEW_CLASSES};
    assert(InitCommonControlsEx(&init));
    WNDCLASSW wc{};
    wc.hInstance=GetModuleHandle(nullptr);
    wc.lpfnWndProc=fixtureProc;
    wc.lpszClassName=L"OwnedShellFixture";
    assert(RegisterClassW(&wc));
    auto root=local.root=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"",
        WS_POPUP,123,124,620,410,nullptr,nullptr,wc.hInstance,nullptr);
    assert(root);
    auto child=[&](HWND parent,int role,int width,int height,LPCWSTR type=nullptr){
        auto w=CreateWindowExW(0,type?type:wc.lpszClassName,L"",
            WS_CHILD|WS_VISIBLE|CCS_NORESIZE|CCS_NOPARENTALIGN,
            0,0,width,height,parent,HMENU(INT_PTR(role)),wc.hInstance,nullptr);
        assert(w);
        return w;
    };
    InteriorSensor sensor;
    InteriorFrame f;
    auto read=[&]{
        for(int i=0;i<3;++i){
            assert(sensor.request(Window(root),GetCurrentProcessId(),20));
            assert(wait(sensor,f));
            if(!f.timedOut)return;
        }
        assert(false);
    };
    auto pane=root;
    for(int i=0;i<9;++i)pane=child(pane,UIA_PaneControlTypeId,620,410);
    assert(SetWindowPos(root,HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW));
    read();
    assert(f.opaque&&!f.incomplete&&f.parts.empty());
    auto group=child(pane,UIA_GroupControlTypeId,580,360);
    auto inside=child(group,UIA_GroupControlTypeId,560,300);
    inside=child(inside,UIA_GroupControlTypeId,540,280);
    inside=child(inside,UIA_GroupControlTypeId,520,260);
    child(inside,UIA_ToolBarControlTypeId,482,35);
    read();
    const Window deep=get(f,InteriorKind::Toolbar);
    assert(deep&&!f.incomplete&&!f.opaque&&f.parts.size()==1);
    read();
    assert(get(f,InteriorKind::Toolbar)==deep);
    assert(DestroyWindow(group));
    for(int role:{UIA_DocumentControlTypeId,UIA_ListControlTypeId,UIA_EditControlTypeId,
                  UIA_DataGridControlTypeId,UIA_TreeControlTypeId,UIA_CustomControlTypeId,UIA_TabControlTypeId}){
        auto stop=child(pane,role,620,410);
        child(stop,UIA_ToolBarControlTypeId,520,35);
        read();
        assert(f.opaque&&!f.incomplete&&f.parts.empty());
        assert(DestroyWindow(stop));
    }
    auto upper=child(pane,UIA_PaneControlTypeId,620,210);
    auto lower=child(pane,UIA_PaneControlTypeId,620,200);
    assert(SetWindowPos(lower,nullptr,0,210,620,200,SWP_NOACTIVATE|SWP_NOZORDER));
    read();
    assert(get(f,InteriorKind::Seam)&&!f.opaque&&!f.incomplete);
    const auto seamId=get(f,InteriorKind::Seam);
    std::vector<HWND> chrome;
    for(int i=0;i<19;++i)chrome.push_back(child(pane,UIA_ButtonControlTypeId,6,3));
    read();
    assert(get(f,InteriorKind::Seam)==seamId&&!f.incomplete);
    auto popup=child(pane,UIA_ButtonControlTypeId,220,50);
    assert(SetWindowPos(popup,HWND_TOP,30,190,220,50,SWP_NOACTIVATE));
    read();
    auto seam=std::find_if(f.parts.begin(),f.parts.end(),[](auto& p){return p.kind==InteriorKind::Seam;});
    assert(seam!=f.parts.end()&&seam->masks.size()==1&&seam->masks[0].width()==220);
    assert(DestroyWindow(popup));
    for(auto h:chrome)assert(DestroyWindow(h));
    assert(SetWindowPos(lower,nullptr,0,224,620,186,SWP_NOACTIVATE|SWP_NOZORDER));
    read();
    assert(!get(f,InteriorKind::Seam)); // no invented seam across a gap
    assert(DestroyWindow(upper));
    upper=child(pane,UIA_GroupControlTypeId,620,224);
    read();
    assert(get(f,InteriorKind::Seam));
    assert(DestroyWindow(lower));
    lower=child(pane,UIA_GroupControlTypeId,620,186);
    assert(SetWindowPos(lower,nullptr,0,224,620,186,SWP_NOACTIVATE|SWP_NOZORDER));
    read();
    assert(!get(f,InteriorKind::Seam)); // two arbitrary groups are not panels
    assert(DestroyWindow(upper)&&DestroyWindow(lower));
    auto bar=child(pane,UIA_MenuBarControlTypeId,620,35);
    read();
    assert(get(f,InteriorKind::Toolbar));
    assert(DestroyWindow(bar));
    bar=child(pane,UIA_HeaderControlTypeId,620,32);
    child(bar,UIA_ToolBarControlTypeId,370,24);
    read();
    assert(f.parts.size()==1&&get(f,InteriorKind::Toolbar)&&f.parts[0].rect.width()==620);
    assert(DestroyWindow(bar));
    auto edit=child(root,1,620,410,L"EDIT");
    child(edit,1,560,30,TOOLBARCLASSNAMEW);
    assert(sensor.request(Window(root),GetCurrentProcessId(),30,false));
    assert(wait(sensor,f)&&!f.timedOut&&!f.opaque&&!f.incomplete&&f.parts.empty());
    assert(DestroyWindow(edit));
    auto rule=CreateWindowExW(0,L"STATIC",L"",WS_VISIBLE|WS_CHILD|SS_ETCHEDHORZ,
        10,90,490,2,root,nullptr,wc.hInstance,nullptr);
    assert(rule&&SetWindowPos(rule,HWND_TOP,10,90,490,2,SWP_NOACTIVATE));
    assert(sensor.request(Window(root),GetCurrentProcessId(),31,false));
    assert(wait(sensor,f)&&f.parts.size()==1&&f.parts[0].kind==InteriorKind::Separator&&
           f.parts[0].native&&f.parts[0].direct==Window(rule));
    auto header=child(root,1,620,32,WC_HEADERW);
    assert(sensor.request(Window(root),GetCurrentProcessId(),32,false));
    assert(wait(sensor,f)&&std::any_of(f.parts.begin(),f.parts.end(),[&](const auto& p){
        return p.native&&p.kind==InteriorKind::Toolbar&&p.direct==Window(header);
    }));
    wc.lpszClassName=L"WindowsForms10.ToolbarWindow32.app.0.fixture";
    assert(RegisterClassW(&wc));
    auto hosted=child(root,1,520,38,wc.lpszClassName);
    assert(sensor.request(Window(root),GetCurrentProcessId(),33,false));
    assert(wait(sensor,f)&&std::any_of(f.parts.begin(),f.parts.end(),[&](const auto& p){
        return p.native&&p.kind==InteriorKind::Toolbar&&p.direct==Window(hosted);
    }));
    // Edit controls are terminal even if an application exposes one
    // directly as a top-level window with a toolbar descendant.
    HWND topEdit=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"EDIT",L"",WS_POPUP,
                                 123,124,620,410,nullptr,nullptr,wc.hInstance,nullptr);
    assert(topEdit);
    child(topEdit,1,540,30,TOOLBARCLASSNAMEW);
    assert(SetWindowPos(topEdit,HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW));
    assert(sensor.request(Window(topEdit),GetCurrentProcessId(),34,true));
    assert(wait(sensor,f)&&f.opaque&&f.parts.empty()&&!f.timedOut);
    assert(DestroyWindow(topEdit));
    assert(local.types>0&&!local.names&&!local.values&&!local.patterns);
    assert(DestroyWindow(root));
    fixture=nullptr;
    CoUninitialize();
    std::cout<<"PASS nine wrappers, five levels, content boundaries, 21-sibling seams, covers, headers, menus and Win32 rules"<<std::endl;
}
std::chrono::steady_clock::time_point examine(DWORD pid){
    const auto w=Window(fixture->root);
    InteriorSensor sensor;
    InteriorFrame f;
    assert(!sensor.request(0,pid,1)&&!sensor.request(w,0,1));
    assert(!sensor.request(Window(fixture->divider),pid,1)&&!sensor.request(w,GetCurrentProcessId(),1));
    // A valid PID cannot substitute one foreground guard for another. The
    // owned no-activate root is also ineligible for automatic sampling.
    assert(!sensor.request(w,pid,2,true,Window(fixture->divider)));
    assert(!sensor.request(w,pid,3,true,w)&&!sensor.request(w,pid,3,false,w));
    assert(!fixture->types&&!sensor.poll(f));
    assert(sensor.request(w,pid,4,false));
    assert(!sensor.request(w,pid,7));
    assert(wait(sensor,f)&&!f.timedOut&&f.root==w&&f.generation==4&&f.pid==pid);
    assert(f.parts.size()==2&&!fixture->types&&!f.opaque&&!f.incomplete);
    assert(f.client.left==123&&f.client.top==124&&f.client.width()==620);
    auto toolbar=std::find_if(f.parts.begin(),f.parts.end(),[](auto& x){
        return x.id==Window(fixture->toolbar);
    });
    assert(toolbar!=f.parts.end()&&toolbar->native&&toolbar->masks.size()==1);
    assert(toolbar->rect.top==149&&toolbar->masks.front().width()==100);
    std::cout<<"HWND only "<<f.elapsedUs<<" us, two native rails, one mask"<<std::endl;
    auto read=[&](){
        for(int i=0;i<4;i++){
            assert(sensor.request(w,pid,9,true)&&wait(sensor,f));
            std::cout<<"sample "<<f.elapsedUs<<" us, "<<f.parts.size()<<" parts; fixture calls "
                     <<fixture->types<<"/"<<fixture->names<<"/"<<fixture->values<<"/"<<fixture->patterns
                     <<" (type/name/value/pattern)"<<std::endl;
            if(get(f,InteriorKind::Separator))return;
        }
        assert(false);
    };
    read();
    auto divider=get(f,InteriorKind::Separator);
    assert(get(f,InteriorKind::Toolbar)&&get(f,InteriorKind::Pane)&&get(f,InteriorKind::Thumb));
    assert(f.parts.size()==6&&!f.opaque&&!f.incomplete&&fixture->types>0&&!fixture->values&&!fixture->names&&!fixture->patterns);
#ifdef PRUNE_TEST_SENSOR_FOCUS
    switchCases(sensor,pid);
#endif
    SendMessageW(fixture->root,WM_APP+1,0,0);
    read();
    assert(f.parts.size()==5&&get(f,InteriorKind::Separator)==divider);
    for(auto& p:f.parts){
        assert(p.id!=Window(fixture->band));
        if(p.id==divider)assert(p.rect.left==323);
        if(p.id==Window(fixture->toolbar))assert(p.masks.empty());
    }
    assert(sensor.request(w,pid,10,true));
    sensor.reset();
    assert(!wait(sensor,f,110));
    read();
    // A slow provider cannot publish stale geometry or accumulate work.
    InterlockedExchange(&fixture->slow,1);
    assert(sensor.request(w,pid,11));
    assert(wait(sensor,f));
    std::cout<<"delayed UIA "<<f.elapsedUs<<" us, "<<f.parts.size()<<" parts, timeout="<<f.timedOut<<std::endl;
    assert(f.timedOut&&f.parts.empty());
    assert(f.requestedUIA&&f.fallback.size()==1&&f.fallback.front().native&&
           f.fallback.front().direct==Window(fixture->toolbar));
    Sleep(270);
    read();
    InterlockedExchange(&fixture->slow,1);
    assert(sensor.request(w,pid,12));
    auto since=GetTickCount64();
    while(fixture->slow&&GetTickCount64()-since<500)Sleep(1);
    assert(!fixture->slow);
    sensor.reset();
    assert(!sensor.poll(f));
    return std::chrono::steady_clock::now();
}
}
int main(int argc,char** argv){
    int status=fixtureMain(argc,argv,false,[](DWORD pid){
        auto shutdown=examine(pid);
        auto us=std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-shutdown).count();
        std::cout<<"sensor shutdown "<<us<<" us during a 230 ms provider stall"<<std::endl;
        assert(us<150000);
        InteriorSensor native;
        InteriorFrame frame;
        SendMessageW(fixture->root,WM_APP+12,0,0);
        assert(native.request(Window(fixture->root),pid,16,false));
        assert(wait(native,frame)&&!frame.requestedUIA);
        assert(std::any_of(frame.parts.begin(),frame.parts.end(),[](const auto& p){
            return p.kind==InteriorKind::Status&&p.direct&&p.native;
        }));
        int batch=0;
        for(int command:{2,3,3}){
            SendMessageW(fixture->root,WM_APP+command,0,0);
            assert(native.request(Window(fixture->root),pid,17,false));
            assert(wait(native,frame)&&!frame.timedOut);
            if(batch==0)assert(frame.parts.size()==1&&frame.parts.front().kind==InteriorKind::Status);
            else if(batch==1)assert(frame.parts.size()==2); // more than 64 children
            else assert(frame.parts.empty()); // >96 children: incomplete group discarded
            assert(frame.incomplete==(batch==2)&&!frame.opaque);
            ++batch;
        }
    });
    if(argc==2)return status;
    shellCases();
    std::cout<<"PASS owned second process, HWND, UIA, masks, hidden, resize, PID, reset, shutdown"<<std::endl;
}
