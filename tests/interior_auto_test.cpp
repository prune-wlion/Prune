#include "interior_fixture.h"
#include "terrain_win.h"
#include "terrain_graph.h"

// Drive actual Win32 child layout and UIA responses without taking focus
// from the user. Only the foreground identity is supplied by the fixture.
// interior_sensor_test separately exercises the live foreground guard.
namespace {
void run(DWORD pid){
    Desktop d;
    d.onlyProcess(pid);
    d.start();
    Options opt;
    assert(opt.enabled&&opt.autoInterior);
    const Window main=Window(fixture->root),other=Window(fixture->extra[0]);
    Window focus=0;
    auto step=[&](bool force=false){
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        d.poll(opt,force,focus);
    };
    auto host=[&](Window w){
        for(auto& v:d.snapshot().windows)if(v.hwnd==w)return v;
        return WindowInfo{};
    };
    auto count=[&](Window w){
        int n=0;
        for(auto& v:d.snapshot().windows)if(v.host==w&&v.interior!=Interior::None)++n;
        return n;
    };
    auto wait=[&](const char *what,auto ready){
        ULONGLONG start=GetTickCount64();
        do{
            step();
            if(ready()){
                std::cout<<what<<" "<<GetTickCount64()-start<<" ms"<<std::endl;
                return;
            }
            Sleep(4);
        }while(GetTickCount64()-start<6000);
        std::cerr<<what<<" timed out, samples="<<d.stats().samples<<" errors="<<d.stats().timeouts<<std::endl;
        assert(false);
    };
    auto pump=[&](unsigned ms){
        auto t=GetTickCount64();
        do{step();Sleep(4);}while(GetTickCount64()-t<ms);
    };
    auto layout=[&](bool expanded){
        DWORD_PTR result=0;
        assert(SendMessageTimeoutW(fixture->root,WM_APP+4,expanded,0,SMTO_ABORTIFHUNG,1600,&result));
    };
    auto top=[&](Window w){
        Graph graph;
        graph.build(d.snapshot());
        for(auto& s:graph.surfaces)
            if(s.host==w&&s.interior==Interior::Toolbar&&s.kind==Kind::Shelf)return s.hwnd;
        return Window{};
    };
    step(true);
    const auto a=host(main),b=host(other);
    assert(a.eligible&&b.eligible&&a.hwnd&&b.hwnd);
    for(int i=0;i<6;++i){focus=i%2?other:main;pump(35);}
    assert(!d.stats().samples&&!d.interiorCount());
    focus=main;
    wait("first stable application",[&]{return count(main)>=5&&top(main);});
    assert(d.automatic(a)&&!d.interior(b)&&!count(other)&&d.stats().samples>=2);
    const auto first=top(main);
    layout(false);
    wait("retired hidden controls",[&]{return count(main)==1;});
    layout(true);
    wait("rediscovered layout",[&]{return count(main)>=5;});
    focus=other;
    wait("next foreground window",[&]{return top(other)!=0;});
    assert(!count(main)&&!d.interior(a)&&d.automatic(b));
    focus=main;
    wait("restored original application",[&]{return top(main)!=0;});
    assert(top(main)!=first&&!top(other)&&d.automatic(a));
    d.watch(top(main),0);
    focus=other;
    wait("occupied rail retired",[&]{return d.automatic(b)&&count(main)==1;});
    assert(!d.interior(a)&&host(top(main)).retiring);
    wait("departure deadline",[&]{return !count(main);});
    d.watch(0,0);
    focus=main;
    wait("return after departure",[&]{return top(main)!=0;});
    // A user veto wins over every focus notification and timer.
    assert(d.authorize(a,false));
    step(true);pump(280);
    assert(!d.interiorCount()&&!count(main));
    focus=other;
    wait("other still active",[&]{return top(other)!=0;});
    focus=main;
    pump(360);step(true);pump(220);
    assert(!d.interiorCount()&&!count(main));
    // Explicitly reopening A makes it an independent manual host.
    assert(d.authorize(a,true)&&!d.automatic(a));
    focus=other;
    wait("manual and automatic together",[&]{return top(main)&&top(other);});
    opt.autoInterior=false;
    step();
    assert(!top(other)&&top(main)&&!d.automatic(b));
    opt.autoInterior=true;
    d.exclude(other,true,b.generation);
    step(true);pump(350);
    assert(d.interiorCount()==1&&!d.interior(b));
    d.exclude(other,false,b.generation);
    wait("window exclusion removed",[&]{return top(other)!=0;});
    opt.excluded=b.app;
    step(true);pump(390);
    assert(!d.interiorCount()&&!count(main)&&!count(other));
    opt.excluded.clear();
    wait("app exclusion removed",[&]{return top(other)!=0;});
    opt.enabled=false;
    step(true);pump(280);
    assert(!d.interiorCount()&&!count(other)&&!fixture->names&&!fixture->values&&!fixture->patterns);
    const auto n=d.stats().samples;
    pump(400);
    assert(n==d.stats().samples);
    d.stop();
    std::cout<<"PASS automatic foreground, no focus steal, debounce, rediscovery, veto, manual override, exclusions, no text requests"<<std::endl;
}
}
int main(int argc,char**argv){return fixtureMain(argc,argv,true,run);}
