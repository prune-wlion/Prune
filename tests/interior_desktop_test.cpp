#include "interior_fixture.h"
#include "terrain_win.h"
#include "terrain_graph.h"
#include <cstdlib>

namespace {
struct Session {
    Desktop desktop;
    Options options;
    const Window home=Window(fixture->root);
    void step(bool force=false){
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        desktop.poll(options,force);
    }
    WindowInfo identity(Window id){
        for(const auto& w:desktop.snapshot().windows)if(w.hwnd==id)return w;
        return {};
    }
    unsigned count(Window host=0,Interior kind=Interior::None){
        unsigned n=0;
        for(const auto& w:desktop.snapshot().windows)
            if(w.interior!=Interior::None&&(!host||w.host==host)&&
               (kind==Interior::None||w.interior==kind))++n;
        return n;
    }
    WindowInfo first(Interior kind){
        for(const auto& w:desktop.snapshot().windows)
            if(w.interior==kind&&w.host==home)return w;
        return {};
    }
    template<class Predicate> void until(const char* label,Predicate ready,ULONGLONG ms=2900){
        const auto since=GetTickCount64();
        do{
            step();
            if(ready())return;
            Sleep(4);
        }while(GetTickCount64()-since<ms);
        std::cerr<<"timeout "<<label<<" samples="<<desktop.stats().samples
                 <<" timeouts="<<desktop.stats().timeouts<<" grants="<<desktop.interiorCount()<<std::endl;
        for(const auto& w:desktop.snapshot().windows)
            std::cerr<<int(w.interior)<<" host "<<w.host<<" id "<<w.hwnd<<" rect "
                     <<w.rect.left<<","<<w.rect.top<<" size "<<w.rect.width()<<"x"<<w.rect.height()<<std::endl;
        assert(false);
    }
    void command(UINT action,WPARAM x=0,LPARAM y=0){
        DWORD_PTR result=0;
        assert(SendMessageTimeoutW(fixture->root,WM_APP+action,x,y,SMTO_ABORTIFHUNG,1800,&result));
    }
    void manualRails(const WindowInfo& root){
        auto& d=desktop;
        // Absolute client [123,743) x [124,534). The horizontal stroke starts
        // flush with the left border and ends at 3/4 width. The vertical one
        // stays 67 px from the right border throughout a host resize.
        constexpr Box across{123,285,588,286}, upright{675,203,676,497};
        auto stale=root;
        ++stale.generation;
        assert(!d.addRail(stale,across)&&!d.railCount(stale));
        assert(!d.addRail(root,{123,285,131,286})); // too short
        assert(!d.addRail(root,{122,285,588,286})); // outside client
        assert(!d.addRail(root,{675,203,676,535}));
        assert(!d.addRail(root,{123,285,588,288})); // neither axis is one pixel
        assert(!d.addRail(root,{675,497,676,203})&&!d.railCount(root));
        // A stroke may start on another monitor than the one holding most
        // of the host. Apply the picker's physical 56 DIP threshold once.
        for(unsigned dpi:{96u,144u,169u,192u,384u}){
            const int minimum=(56*int(dpi)+95)/96;
            assert(!d.addRail(root,{123,285,122+minimum,286},dpi));
            assert(d.addRail(root,{123,285,123+minimum,286},dpi));
            assert(d.railCount(root)==1);
            d.clearRails(root);
        }
        assert(d.addRail(root,across));
        until("manual horizontal",[&]{return count(home,Interior::Marked)==1;});
        const auto wide=first(Interior::Marked);
        assert(wide.hwnd&&!wide.occludes&&wide.edges==(Rail|Lip));
        d.clearRails(stale);
        assert(!d.railCount(stale)&&d.railCount(root)==1);
        assert(d.addRail(root,across)&&d.addRail(root,{123,287,588,288}));
        until("adjust existing rail",[&]{return identity(wide.hwnd).rect.top==287;});
        assert(d.railCount(root)==1&&d.addRail(root,upright));
        until("manual vertical",[&]{return count(home,Interior::Marked)==2;});
        Window wall=0;
        for(const auto& w:d.snapshot().windows)if(w.host==home&&w.interior==Interior::Marked&&
           w.edges==(West|East)&&!w.occludes)wall=w.hwnd;
        assert(wall&&wall!=wide.hwnd);

        Graph graph;
        auto check=[&](int visibleStart){
            graph.build(d.snapshot());
            unsigned seen=0;
            for(const auto& s:graph.surfaces)if(s.interior==Interior::Marked){
                assert(s.host==home);
                if(s.hwnd==wide.hwnd){
                    assert(s.a.x==visibleStart&&s.b.x==588);
                    assert(s.a.y==(s.kind==Kind::Shelf?287:288)&&s.a.y==s.b.y);
                    seen|=s.kind==Kind::Shelf?Rail:s.kind==Kind::Under?Lip:0u;
                }else{
                    assert(s.hwnd==wall&&s.a.y==203&&s.b.y==497);
                    assert(s.a.x==(s.kind==Kind::Left?675:676)&&s.a.x==s.b.x);
                    seen|=s.kind==Kind::Left?West:s.kind==Kind::Right?East:0u;
                }
            }
            assert(seen==(Rail|Lip|West|East));
        };
        check(123);
        command(9,1);step(true);check(350); // top-level occlusion clips both faces
        command(9,0);step(true);check(123);
        d.watch(wide.hwnd,wall);
        command(6,23,19);
        until("manual host motion",[&]{
            const auto a=identity(wide.hwnd).rect,b=identity(wall).rect;
            return a.left==146&&a.right==611&&a.top==306&&a.height()==1&&
                   b.left==698&&b.width()==1&&b.top==222&&b.bottom==516;
        });
        command(10,80);step(true);
        const auto resized=identity(wide.hwnd).rect;
        assert(resized.left==146&&resized.right==671&&resized.top==306);
        assert(identity(wall).rect.left==778);
        command(10,0);command(6,0,0);step(true);check(123);

        for(int y:{326,352,378,404})assert(d.addRail(root,{128,y,533,y+1}));
        step();
        assert(d.railCount(root)==6&&count(home,Interior::Marked)==6);
        assert(d.addRail(root,upright)&&d.railCount(root)==6);
        assert(d.addRail(root,{128,430,533,431})); // evict only the oldest
        step();
        assert(!identity(wide.hwnd).hwnd&&identity(wall).hwnd==wall);
        assert(d.railCount(root)==6&&count(home,Interior::Marked)==6);
        d.clearRails(root);step();
        assert(!d.railCount(root)&&!count(home,Interior::Marked)&&!identity(wall).hwnd);
        until("automatic tracks after manual clear",[&]{return count(home)==5;},6500);
        std::cout<<"PASS manual rails: validation, generation, edit, occlusion, move, resize, cap, clear"<<std::endl;
    }
    void run(DWORD pid){
        auto& d=desktop;
        d.onlyProcess(pid);
        d.start();
        step(true);
        auto root=identity(home);
        WindowInfo others[3];
        for(int i=0;i<3;++i){
            others[i]=identity(Window(fixture->extra[i]));
            assert(others[i].hwnd&&others[i].eligible);
        }
        assert(root.hwnd==home&&root.eligible&&d.candidate(home));
        assert(d.survey(root)==Survey::Off);
        assert(!d.addRail(root,{123,285,588,286}));
        assert(!d.interiorCount()&&!count()&&!d.stats().samples&&!fixture->types);
        auto bad=root;
        ++bad.generation;
        assert(!d.authorize(bad,true)&&!d.authorize(root,false));
        bad=root;bad.hwnd=Window(fixture->toolbar);
        assert(!d.authorize(bad,true));
        bad=root;bad.eligible=false;
        assert(!d.authorize(bad,true));
        assert(d.authorize(root,true)&&d.authorize(root,true)&&d.interiorCount()==1);
        assert(d.interior(root)&&!d.interior(others[0]));
        assert(d.survey(root)==Survey::Checking);
        until("two consistent samples",[&]{return count(home,Interior::Divider)==1;},13500);
        assert(d.stats().samples>=2&&count(home,Interior::Toolbar)==3);
        assert(count(home,Interior::Panel)==1&&count()==5);
        assert(d.survey(root)==Survey::Ready);
        auto divider=first(Interior::Divider);
        assert(!d.authorize(divider,true)&&!divider.occludes&&divider.host==home);
        assert(divider.rect.left==333&&divider.rect.top==240);
        Graph graph;graph.build(d.snapshot());
        int walls=0,panels=0,masked=0;
        for(auto& s:graph.surfaces){
            if(s.interior==Interior::None)continue;
            assert(s.host==home);
            if(s.interior==Interior::Divider){
                assert(s.hwnd==divider.hwnd&&vertical(s.kind));
                ++walls;
            }
            if(s.interior==Interior::Panel)++panels;
            if(s.interior==Interior::Toolbar&&s.kind==Kind::Shelf&&s.a.y==149){
                assert(s.a.x==233&&s.b.x==703); // 100 px sibling in front of toolbar
                ++masked;
            }
        }
        assert(walls==2&&panels>=1&&masked==1);
        command(9,1);
        step(true);
        graph.build(d.snapshot());
        walls=0;
        for(auto& s:graph.surfaces)if(s.hwnd==divider.hwnd){
            // Two overlapping top-level windows leave only the lower
            // section and a gap too narrow to grip.
            assert(s.a.y>=451&&s.b.y==520);
            ++walls;
        }
        assert(walls==2);
        command(9,0);
        step(true);
        graph.build(d.snapshot());
        walls=0;
        for(auto& s:graph.surfaces)if(s.hwnd==divider.hwnd){
            assert(s.a.y==240&&s.b.y==520);
            ++walls;
        }
        assert(walls==2);
        std::cout<<"PASS exact grant, stable UIA panel/divider, native and UIA toolbar, masks"<<std::endl;
        manualRails(root);

        // Use normal hooks and polling. Move the real splitter, then its host.
        divider=first(Interior::Divider);
        d.watch(divider.hwnd,0);
        Window band=0,toolbar=0;
        for(auto& w:d.snapshot().windows)if(w.host==home&&w.interior==Interior::Toolbar){
            if(w.rect.top==189)band=w.hwnd;
            if(w.rect.top==149)toolbar=w.hwnd;
        }
        assert(band&&toolbar);
        // Move an untracked direct sibling in front of the stationary rail.
        command(11,143);
        until("sibling cover",[&]{
            auto w=identity(toolbar);
            return std::any_of(w.masks.begin(),w.masks.end(),[](Box r){return r.left==276;});
        });
        command(11,0);
        until("sibling cleared",[&]{auto w=identity(toolbar);return w.masks.size()==1&&w.masks[0].left==133;});
        const auto previousTimeouts=d.stats().timeouts;
        InterlockedExchange(&fixture->slow,1);
        until("slow provider",[&]{return d.stats().timeouts>previousTimeouts;});
        assert(identity(band).hwnd&&identity(divider.hwnd).hwnd);
        const auto previousTypes=fixture->types;
        until("fresh UIA after backoff",[&]{return fixture->types>previousTypes&&count(home)==5;},5500);
        // An accessibility response may arrive after the host has resized
        // again. The verified band still has uninterrupted native support.
        const bool stress=std::getenv("PRUNE_RESIZE_STRESS")!=nullptr;
        const int cycles=stress?20:1;
        for(int cycle=0;cycle<cycles;++cycle)for(int k=0;k<=92;++k){
            const int delta=k<=46?k*2:184-k*2;
            command(10,delta);
            step(true);
            const int actual=identity(band).rect.width();
            if(actual!=570+delta)std::cerr<<"resize sample "<<cycle*93+k<<" expected "
                <<570+delta<<" got "<<actual<<", surfaces "<<count(home)<<std::endl;
            assert(actual==570+delta);
            if(!stress||k%4==0)Sleep(stress?2:5);
            step();
        }
        until("settle size",[&]{return count(home)==5;},6500);
        divider=first(Interior::Divider);
        d.watch(divider.hwnd,0);
        std::cout<<"PASS sibling sweep, UIA timeout isolation, "<<cycles*93<<" host/child resize samples"<<std::endl;
        command(5,18);
        until("divider drag",[&]{return identity(divider.hwnd).rect.left==351;});
        command(6,12,15);
        until("host follow",[&]{auto w=identity(divider.hwnd);
            return w.rect.left==363&&w.rect.top==255;});
        command(4,0);
        // The event fast path withdraws hidden HWNDs immediately. Clearing
        // the remaining rail's occluder requires the next sibling survey.
        until("child hide",[&]{return count(home)==1&&count(home,Interior::Toolbar)==1&&
            first(Interior::Toolbar).masks.empty();});
        assert(!identity(divider.hwnd).hwnd);
        auto rail=first(Interior::Toolbar);
        assert(rail.masks.empty());
        command(4,1);
        until("child show",[&]{return count(home)==5;});
        assert(first(Interior::Divider).hwnd!=divider.hwnd);
        constexpr Box mark{151,314,627,315};
        assert(d.addRail(root,mark));step();
        const auto token=first(Interior::Marked).hwnd;
        assert(token);
        command(7,0);
        until("host hidden",[&]{return !count(home)&&!identity(home).hwnd;});
        assert(d.railCount(root)==1&&!d.addRail(root,mark));
        command(7,1);
        until("host restored",[&]{return count(home)==6&&identity(token).hwnd==token;});
        std::cout<<"PASS hooks, host motion, hidden/reinstated controls and host"<<std::endl;

        assert(d.authorize(others[0],true)&&d.authorize(others[1],true));
        assert(d.authorize(others[2],true)&&d.interiorCount()==4);
        const auto wall=first(Interior::Divider).hwnd;
        Window top=0;
        for(const auto& w:d.snapshot().windows)
            if(w.host==home&&w.interior==Interior::Toolbar&&w.rect.top==404)top=w.hwnd;
        assert(top&&wall);
        d.watch(top,wall);
        // Keep the same two live contacts through a gesture longer than
        // both the 2.4 second UIA lease and the normal native refresh.
        const auto since=GetTickCount64();
        const auto before=d.stats();
        unsigned ticks=0;
        do{
            int dx=2*(48-std::abs(int(ticks%96)-48));
            command(6,12+dx,15);
            until("carried contacts",[&]{return identity(home).rect.left==135+dx;},400);
            assert(identity(wall).rect.left==363+dx&&identity(top).rect.left==365+dx);
            assert(identity(token).rect.left==151+dx);
            ++ticks;
            Sleep(7);
        }while(GetTickCount64()-since<3150);
        assert(ticks>100);
        assert(count(others[0].hwnd)&&count(others[1].hwnd)&&count(others[2].hwnd));
        command(6,12,15);
        until("settled after carry",[&]{return identity(wall).rect.left==363&&identity(top).rect.left==365;});
        const auto carried=d.stats();
        std::cout<<"PASS 4 live grants during sustained motion: steps="<<ticks
                 <<" tracked="<<carried.tracked-before.tracked<<" scans="<<carried.scans-before.scans
                 <<" samples="<<carried.samples-before.samples<<std::endl;
        assert(d.authorize(root,false)&&d.interiorCount()==3);
        assert(!d.railCount(root)&&!d.addRail(root,mark));
        until("handoff",[&]{return !count(home)&&count(others[0].hwnd)&&
            count(others[1].hwnd)&&count(others[2].hwnd);});
        constexpr Box last{20,412,335,413};
        assert(d.addRail(others[2],last));step();
        assert(!d.railCount(others[0])&&count(others[2].hwnd,Interior::Marked)==1);
        command(8);
        until("destroyed grant",[&]{return d.interiorCount()==2&&!count(others[2].hwnd);});
        assert(!d.authorize(others[2],true)&&!d.railCount(others[2])&&!d.addRail(others[2],last));
        d.exclude(others[0].hwnd,true,others[0].generation);
        step(true);
        assert(!d.authorize(others[0],true)&&!count(others[0].hwnd)&&d.interiorCount()==1);
        d.clearExcluded();
        options.excluded=root.app;
        step(true);
        assert(!d.interiorCount()&&!count()&&!d.authorize(root,true));
        options.excluded.clear();step(true);
        assert(!d.interiorCount()&&!count());
        std::cout<<"PASS handoff, sibling window isolation, destroy, exclusion"<<std::endl;

        // Discard a pending provider result on revocation and check that
        // re-granting the exact same host cannot revive an old contact.
        InterlockedExchange(&fixture->slow,1);
        assert(d.authorize(root,true));
        until("provider running",[&]{return !fixture->slow;});
        assert(d.addRail(root,mark));step();
        assert(count(home,Interior::Marked)==1); // usable before UIA returns
        d.clearInterior();step();
        assert(d.survey(root)==Survey::Off&&!d.railCount(root));
        assert(!d.interiorCount()&&!count());
        Sleep(260);step();
        assert(!count()&&d.authorize(root,true));
        until("reissue",[&]{return count(home)==5;});
        assert(first(Interior::Toolbar).hwnd!=rail.hwnd&&!d.railCount(root));
        assert(d.addRail(root,mark));step();
        assert(first(Interior::Marked).hwnd&&first(Interior::Marked).hwnd!=token);
        options.enabled=false;step();
        assert(!d.interiorCount()&&!count()&&!d.railCount(root));
        options.enabled=true;step();
        assert(d.authorize(root,true));
        d.onlyProcess(GetCurrentProcessId());
        assert(!d.authorize(root,true)&&!d.interiorCount());
        step(true);
        assert(d.snapshot().windows.empty());
        d.stop();
        assert(!d.authorize(root,true)&&!fixture->names&&!fixture->values&&!fixture->patterns);
        const auto stats=d.stats();
        std::cout<<"PASS stale request, reissue, master switch, process filter, stop; samples="
                 <<stats.samples<<" timeouts="<<stats.timeouts<<" provider_us="<<stats.probeUs
                 <<" scans="<<stats.scans<<" events="<<stats.events<<std::endl;
    }
};

// A second, independent fixture process. No activation, automation of user
// windows or synthetic mouse/keyboard input. The first toolbar is nested
// under a UIA Pane, hence has no eligible direct HWND on the root.
constexpr int hostCount=12;
HWND covers[2]{},nested{};
LRESULT CALLBACK gridProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_GETOBJECT&&LONG(lp)==UiaRootObjectId&&GetDlgCtrlID(w)>0)
        return fixtureProc(w,msg,wp,lp);
    if(msg==WM_APP+31){for(HWND h:covers)ShowWindow(h,SW_HIDE);return 0;}
    if(msg==WM_APP+32){
        SetWindowPos(w,nullptr,80-int(wp),20,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOZORDER);
        return 0;
    }
    if(msg==WM_APP+33){ShowWindow(nested,SW_HIDE);return 0;}
    if(msg==WM_APP+34)return InterlockedCompareExchange(&fixture->types,0,0);
    if(msg==WM_TIMER||msg==WM_CLOSE){PostQuitMessage(0);return 0;}
    return DefWindowProcW(w,msg,wp,lp);
}
void gridServer(){
    assert(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    HMODULE uia=LoadLibraryExW(L"UIAutomationCore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    assert(uia);
    host=(decltype(host))(void*)GetProcAddress(uia,"UiaHostProviderFromHwnd");
    send=(decltype(send))(void*)GetProcAddress(uia,"UiaReturnRawElementProvider");
    assert(host&&send);
    INITCOMMONCONTROLSEX init{sizeof(init),ICC_BAR_CLASSES};
    assert(InitCommonControlsEx(&init));
    WNDCLASSW wc{};wc.hInstance=GetModuleHandle(nullptr);wc.lpfnWndProc=gridProc;
    wc.lpszClassName=L"Prune.MultiFixture";assert(RegisterClassW(&wc));
    auto popup=[&](int i,int x,int width){
        auto w=CreateWindowExW(0,wc.lpszClassName,L"",WS_POPUP,80+328*(i%3)+x,20+118*(i/3),
                               width,110,nullptr,nullptr,wc.hInstance,nullptr);
        assert(w&&SetWindowPos(w,HWND_BOTTOM,0,0,0,0,SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE));
        return w;
    };
    for(int i=0;i<2;++i)covers[i]=popup(hostCount-1,160*i,160);
    for(int i=0;i<hostCount;++i){
        HWND parent=popup(i,0,320);
        if(!i){
            fixture->root=parent;
            parent=CreateWindowExW(0,wc.lpszClassName,L"",WS_CHILD|WS_VISIBLE,0,0,320,110,
                parent,HMENU(INT_PTR(UIA_PaneControlTypeId)),wc.hInstance,nullptr);
            assert(parent);
        }
        auto bar=CreateWindowExW(0,i?TOOLBARCLASSNAMEW:wc.lpszClassName,L"",
               WS_CHILD|WS_VISIBLE|CCS_NORESIZE|CCS_NOPARENTALIGN,10,45,300,34,parent,
               HMENU(INT_PTR(UIA_ToolBarControlTypeId)),wc.hInstance,nullptr);
        assert(bar&&SetWindowPos(bar,HWND_TOP,10,45,300,34,SWP_NOACTIVATE));
        if(!i)nested=bar;
    }
    assert(SetTimer(fixture->root,1,24000,nullptr));
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    assert(!fixture->names&&!fixture->values&&!fixture->patterns);
    CoUninitialize();
}
void gridTest(){
    wchar_t path[MAX_PATH];
    assert(GetModuleFileNameW(nullptr,path,MAX_PATH));
    std::wstring cmd=L"\""+std::wstring(path)+L"\" --grid";
    STARTUPINFOW si{};si.cb=sizeof(si);
    PROCESS_INFORMATION proc{};
    assert(CreateProcessW(path,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&proc));
    Session session;
    auto& d=session.desktop;
    d.onlyProcess(proc.dwProcessId);d.start();
    const auto started=GetTickCount64();
    do{
        session.step(true);
        if(d.snapshot().windows.size()==hostCount+2)break;
        Sleep(15);
    }while(GetTickCount64()-started<4000);
    WindowInfo moving{},covered{};
    for(auto& w:d.snapshot().windows)if(w.rect.width()==320){
        assert(d.authorize(w,true));
        if(w.rect.left==80&&w.rect.top==20)moving=w;
        if(w.rect.left==736&&w.rect.top==374)covered=w;
    }
    assert(d.interiorCount()==hostCount&&moving.hwnd&&covered.hwnd);
    fixture->root=HWND(moving.hwnd);
    session.until("visible grid",[&]{return session.count(0,Interior::Toolbar)==hostCount-1;},8000);
    assert(d.survey(covered)==Survey::Covered&&!session.count(covered.hwnd));
    session.command(31);
    session.until("reveal last grant",[&]{return session.count(0,Interior::Toolbar)==hostCount;},5000);
    Window edge=0;
    for(const auto& w:d.snapshot().windows)if(w.host==moving.hwnd)edge=w.hwnd;
    assert(edge);d.watch(edge,0);
    const auto start=GetTickCount64();
    unsigned moves=0;
    do{
        int dx=30-std::abs(int(moves%60)-30);
        session.command(32,dx);
        session.until("grid motion",[&]{return session.identity(moving.hwnd).rect.left==80-dx;},450);
        assert(session.identity(edge).rect.left==90-dx);
        ++moves;Sleep(7);
    }while(GetTickCount64()-start<3080);
    assert(session.count(0,Interior::Toolbar)==hostCount);
    auto inspections=[&]{
        DWORD_PTR result=0;
        assert(SendMessageTimeoutW(fixture->root,WM_APP+34,0,0,SMTO_ABORTIFHUNG,1600,&result));
        return result;
    };
    auto observed=inspections();
    assert(observed);
    const auto still=GetTickCount64();
    session.until("UIA rechecked on release",[&]{
        assert(session.identity(edge).hwnd==edge);
        return inspections()>observed&&GetTickCount64()-still>=650;
    },1250);
    session.command(33);
    session.until("virtual toolbar withdrawn",[&]{return !session.identity(edge).hwnd;},1250);
    assert(d.interiorCount()==hostCount);
    std::cout<<"PASS 12 grants, combined masks, reveal, nested UIA carry and fresh withdrawal: "
             <<moves<<" motion steps, "<<d.stats().samples<<" samples, "<<d.stats().scans<<" scans"<<std::endl;
    d.stop();
    assert(PostMessageW(fixture->root,WM_CLOSE,0,0));
    DWORD result=1;
    assert(WaitForSingleObject(proc.hProcess,4000)==WAIT_OBJECT_0&&GetExitCodeProcess(proc.hProcess,&result)&&!result);
    CloseHandle(proc.hThread);CloseHandle(proc.hProcess);
}
}
int main(int argc,char** argv){
    Fixture grid{};
    if(argc==2&&std::string(argv[1])=="--grid"){
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        fixture=&grid;gridServer();return 0;
    }
    const auto result=fixtureMain(argc,argv,true,[](DWORD pid){Session{}.run(pid);});
    if(!result&&argc==1){fixture=&grid;gridTest();}
    return result;
}
