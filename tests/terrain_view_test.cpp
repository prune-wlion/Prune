#include "terrain_win.h"
#include "terrain_view.h"
#include "rail_preview.h"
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
    RailPreview preview;
    Snapshot model;model.displays.push_back({{-1920,0,0,1080},{-1920,0,0,1040},{},144});
    Graph graph;
    graph.surfaces.push_back({5,1,0,Kind::Shelf,{-450,670},{-180,670},false,{},Interior::Divider,7});
    graph.surfaces.push_back({5,1,0,Kind::Left,{-450,670},{-450,850},true,{},Interior::Divider,7});
    SetEnvironmentVariableW(L"PRUNE_OFFSCREEN",L"1");
    for(int frame=0;frame<30;++frame)assert(preview.draw(nullptr,7,model,graph,1+frame*.02,true));
    auto line=FindWindowW(L"Static",L"Prune.Edges");
    assert(line&&IsWindowVisible(line));
    auto style=GetWindowLongW(line,GWL_EXSTYLE);
    assert((style&WS_EX_TRANSPARENT)&&(style&WS_EX_NOACTIVATE)&&(style&WS_EX_LAYERED));
    RECT r{};GetWindowRect(line,&r);assert(r.left<0&&r.top>=660);
    for(int frame=0;frame<20;++frame)preview.draw(nullptr,0,model,graph,2+frame*.02,true);
    assert(!IsWindowVisible(line)&&before==GetForegroundWindow());
    preview.close();assert(!IsWindow(line));
    auto delta=int(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS))-int(initial);
    assert(delta<4);
    std::cout<<"overlay on/off, click-through and activation checks passed. GDI delta "<<delta<<"; monitors "<<win.snapshot().displays.size()<<"; hooks "<<win.stats().hooks<<"\n";
    for(auto& d:win.snapshot().displays) std::cout<<d.screen.width()<<"x"<<d.screen.height()<<" dpi "<<d.dpi<<" work bottom "<<d.work.bottom<<"\n";
}
