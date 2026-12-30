// Manual compatibility probe. Only addresses the blank .NET fixture launched
// below. The provider and its reported roles vary across framework versions.
#include "interior_sensor.h"
#include "terrain_win.h"
#include "terrain_graph.h"
#include <windows.h>
#include <cassert>
#include <iostream>
using namespace prune::terrain;
int main(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    wchar_t path[MAX_PATH]{};
    assert(GetModuleFileNameW(nullptr,path,MAX_PATH));
    std::wstring directory(path);
    auto exe=directory.substr(0,directory.find_last_of(L'\\')+1)+L"interior_forms_worker.exe";
    STARTUPINFOW si{};si.cb=sizeof(si);
    PROCESS_INFORMATION p{};
    assert(CreateProcessW(exe.c_str(),nullptr,nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&p));
    Desktop desktop;
    desktop.onlyProcess(p.dwProcessId);
    desktop.start();
    Options opt;
    WindowInfo home;
    auto tick=[&](){
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        desktop.poll(opt);
    };
    auto start=GetTickCount64();
    while(!home.hwnd&&GetTickCount64()-start<4000){
        Sleep(40);tick();desktop.poll(opt,true);
        for(auto& w:desktop.snapshot().windows)
            if(w.eligible&&w.rect.width()==760&&w.rect.height()==510)home=w;
    }
    HWND h=reinterpret_cast<HWND>(home.hwnd);
    DWORD pid=0;
    assert(h&&GetWindowThreadProcessId(h,&pid)&&pid==p.dwProcessId);
    assert(desktop.authorize(home,true));
    auto describe=[&](Box r){
        std::cout<<r.left-home.rect.left<<","<<r.top-home.rect.top<<" "
                 <<r.width()<<"x"<<r.height();
    };
    InteriorSensor check;
    Window stable[3]{};
    for(int phase=0;phase<3;++phase){
        if(phase){
            DWORD_PTR result=0;
            assert(SendMessageTimeoutW(h,phase==1?0x8024:0x8025,0,0,SMTO_ABORTIFHUNG,1500,&result));
        }
        auto n=desktop.stats().samples;
        start=GetTickCount64();
        do{
            tick();Sleep(5);
            int found=0;
            for(auto& w:desktop.snapshot().windows)if(w.host==home.hwnd)++found;
            if(desktop.stats().samples>=n+2&&found==(phase!=2?3:0))break;
        }while(GetTickCount64()-start<5000);
        std::cout<<"phase "<<phase<<" samples="<<desktop.stats().samples
                 <<" timeout="<<desktop.stats().timeouts<<std::endl;
        InteriorFrame frame;
        assert(check.request(home.hwnd,pid,home.generation));
        start=GetTickCount64();
        while(!check.poll(frame)&&GetTickCount64()-start<1500)Sleep(2);
        assert(frame.root==home.hwnd);
        const char* kinds[]={"toolbar","pane","separator","thumb","status","seam","joint","card","popup"};
        for(auto& part:frame.parts){
            std::cout<<(part.native?"HWND ":"UIA ")<<kinds[int(part.kind)]<<" ";
            describe(part.rect);std::cout<<" direct="<<bool(part.direct)<<std::endl;
        }
        Graph g;g.build(desktop.snapshot());
        const char* usable[]={"outer","toolbar","panel","divider"};
        unsigned seen=0;
        for(auto& w:desktop.snapshot().windows)if(w.host==home.hwnd){
            assert(unsigned(w.interior)<sizeof(usable)/sizeof(*usable));
            std::cout<<"track "<<usable[int(w.interior)]<<" #"<<(w.hwnd&0xffffu)<<" ";
            describe(w.rect);
            int surfaces=0;
            for(auto& s:g.surfaces)if(s.hwnd==w.hwnd)++surfaces;
            std::cout<<" surfaces="<<surfaces<<std::endl;
            assert(phase!=2&&surfaces>0);
            const int index=w.interior==Interior::Toolbar?0:w.rect.width()<400?1:2;
            if(index==0)assert(w.rect.top-home.rect.top==(phase?52:40));
            if(index==1)assert(w.rect.width()==(phase?209:184));
            if(index==2)assert(w.rect.top-home.rect.top==(phase?398:410));
            if(phase==0)stable[index]=w.hwnd;
            else assert(w.hwnd==stable[index]);
            seen|=1u<<index;
        }
        assert(seen==(phase==2?0u:7u));
    }
    desktop.clearInterior();tick();
    assert(!desktop.interiorCount());
    desktop.stop();
    PostMessageW(h,WM_CLOSE,0,0);
    assert(WaitForSingleObject(p.hProcess,3000)==WAIT_OBJECT_0);
    CloseHandle(p.hThread);CloseHandle(p.hProcess);
}
