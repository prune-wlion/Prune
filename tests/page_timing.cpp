// Optional on-device latency probe. Run manually only with automatic
// discovery and sparse visual measurement already enabled. Outputs timing
// and counts only. Never posts input, reads a name or saves visual data.
#include "terrain_win.h"
#include "config.h"
#include <windows.h>
#include <cstdio>
#include <algorithm>
#include <chrono>
#include <vector>
using namespace prune::terrain;
using Clock=std::chrono::steady_clock;
int main(){
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    prune::Config c;c.load(false);
    if(!c.gravity||c.paused||!c.terrain.autoInterior||!c.terrain.enabled||!c.terrain.contrastEdges)return 2;
    Desktop d;d.start();
    HWND host=GetForegroundWindow();
    auto tick=[&](){
        MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE))DispatchMessageW(&m);
        if(GetForegroundWindow()!=host)return false;
        d.poll(c.terrain,false,Window(host));Sleep(2);return true;
    };
    const auto warm=Clock::now();
    while(Clock::now()-warm<std::chrono::milliseconds(1300))if(!tick())return 3;
    if(!d.interiorCount())return 4;
    d.watch(Window(host),0);
    const auto begin=Clock::now();
    auto last=begin,signal=begin;
    auto start=d.stats();
    auto count=start.motionSamples;
    std::vector<double> dt;
    while(Clock::now()-begin<std::chrono::seconds(2)){
        if(Clock::now()>=signal){
            d.pageActivity(true); // schedule a burst, never send a wheel message
            signal+=std::chrono::milliseconds(180);
        }
        if(!tick())return 5;
        if(d.stats().motionSamples!=count){
            const auto now=Clock::now();
            dt.push_back(std::chrono::duration<double,std::milli>(now-last).count());
            last=now;count=d.stats().motionSamples;
        }
    }
    const auto stop=d.stats();
    std::printf("Row measurements %llu\n",stop.rowSamples-start.rowSamples);
    if(dt.empty())return 6;
    std::sort(dt.begin(),dt.end());
    std::printf("2s burst samples %zu, intervals p50 %.2f ms p95 %.2f ms, worker mean %.2f ms, late %llu\n",
        dt.size(),dt[dt.size()/2],dt[dt.size()*95/100],(stop.motionUs-start.motionUs)/1000./dt.size(),
        stop.discardedMotion-start.discardedMotion);
    c.terrain.contrastEdges=false;
    d.pageActivity(true);
    for(int i=0;i<64;++i)if(!tick())return 7;
    if(d.stats().motionSamples!=count||d.stats().contrastTracks||d.followingPage())return 8;
    std::puts("PASS foreground timing and contrast cancellation");
}
