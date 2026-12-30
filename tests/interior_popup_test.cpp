#include "interior_fixture.h"
#include "terrain_win.h"
#include "playground.h"

namespace {
void run(DWORD pid){
    Desktop d;
    d.onlyProcess(pid);
    d.start();
    const Window main=Window(fixture->root);
    Options options;
    auto wait=[&](auto ready){
        const auto start=GetTickCount64();
        do{
            MSG msg;
            while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);
            d.poll(options,false,main);
            if(ready())return;
            Sleep(3);
        }while(GetTickCount64()-start<4200);
        std::cerr<<"Timeout at sample "<<d.stats().samples<<std::endl;
        for(auto& w:d.snapshot().windows)std::cerr<<w.hwnd<<" "<<w.eligible<<" "<<int(w.interior)<<" "<<w.rect.left<<","<<w.rect.top<<"\n";
        assert(false);
    };
    auto change=[](int mode,int shift=0){
        DWORD_PTR result=0;
        assert(SendMessageTimeoutW(fixture->root,WM_APP+13,mode,shift,SMTO_ABORTIFHUNG,1000,&result));
        return Window(result);
    };
    auto menu=[&](){
        for(auto& w:d.snapshot().windows)if(w.host==main&&w.interior==Interior::Popup)return true;
        return false;
    };
    wait([&]{return d.interiorCount()==1&&d.stats().samples>=2;});
    assert(!menu());
    auto handle=change(1);
    assert(handle&&Window(GetWindow(HWND(handle),GW_OWNER))==main);
    auto palette=[&](){
        for(auto& w:d.snapshot().windows)if(w.hwnd==handle&&w.eligible)return w;
        return WindowInfo{};
    };
    wait([&]{return palette().hwnd==handle;});
    assert(!d.candidate(handle)&&!d.interior(palette()));
    auto gen=palette().generation;
    d.watch(handle,0);
    for(int i=1;i<=12;++i){
        change(1,4*i);
        wait([&]{return palette().rect.top==195+4*i;});
        Graph g;g.build(d.snapshot());
        const auto idx=nearest(g,{421.+4*i,195.+4*i});
        assert(idx>=0&&g.surfaces[idx].hwnd==handle&&g.surfaces[idx].generation==gen);
    }
    change(0);
    wait([&]{return !palette().hwnd;});
    std::cout<<"12 palette moves OK"<<std::endl;
    change(2);
    wait(menu);
    change(0);
    wait([&]{return !menu();});
    change(1);
    wait([&]{return palette().hwnd==handle;});
    options.autoInterior=false;
    wait([&]{return !palette().hwnd;});
    change(0);
    assert(!fixture->names&&!fixture->patterns&&!fixture->values);
    std::cout<<"PASS owned floating HWND, dismiss, UIA menu open/close, revoke, geometry only\n";
}
}
int main(int argc,char**argv){return fixtureMain(argc,argv,true,run);}
