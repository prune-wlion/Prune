#include "terrain_win.h"
#include "terrain_view.h"
#include <cassert>
#include <iostream>
using namespace prune::terrain;
int main(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Desktop win;
    win.start();assert(win.poll({},true));
    Graph g;g.build(win.snapshot());
    assert(!g.surfaces.empty());
    View overlay;
    HWND before=GetForegroundWindow();
    const DWORD initial=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    overlay.enabled=true;
    std::array<Marker,2> marks{};
    marks[0].reason="平台检测";
    for(int i=0;i<10;i++)overlay.show(nullptr,win.snapshot(),g,marks,i,true);
    HWND w=FindWindowW(L"Static",L"Prune.Terrain");assert(w);
    auto ex=GetWindowLongW(w,GWL_EXSTYLE);
    assert((ex&WS_EX_TRANSPARENT)&&(ex&WS_EX_NOACTIVATE)&&(ex&WS_EX_LAYERED));
    assert(before==GetForegroundWindow());
    overlay.enabled=false;overlay.show(nullptr,win.snapshot(),g,marks,20,true);
    assert(!IsWindow(w));
    auto delta=int(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS))-int(initial);
    assert(delta<4);
    std::cout<<"overlay on/off, click-through and activation checks passed. GDI delta "<<delta<<"; monitors "<<win.snapshot().displays.size()<<"; hooks "<<win.stats().hooks<<"\n";
    for(auto& d:win.snapshot().displays) std::cout<<d.screen.width()<<"x"<<d.screen.height()<<" dpi "<<d.dpi<<" work bottom "<<d.work.bottom<<"\n";
}
