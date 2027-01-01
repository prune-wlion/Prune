#include "game_presence.h"
#include <cassert>
#include <cstdio>
using namespace prune;
int main(){
    for(int rate : {4,24,60,90,144,240}){
        GamePresence g;
        auto at=[&](double t,int flag,bool manual=false,bool enabled=true){
            return g.poll(t,enabled,manual,true,flag);
        };
        assert(!at(0,0));
        assert(at(1,1));
        for(int n=0;n<14*rate;++n)assert(at(2.+double(n)/rate,2));
        assert(at(16.3,1));
        assert(at(17,2));
        assert(at(18,-1));
        assert(!at(19,-1));
        assert(at(20,1));
        assert(at(21,0));
        assert(!at(23,0));
        assert(at(24,1));
        assert(!at(24.01,1,false,false));
        assert(at(24.02,0,true,false));
        assert(!at(24.03,0,false,false));
        assert(at(25,1));
        assert(at(26,2));
        assert(!at(42,2));
        for(int n=0;n<7200*rate;++n)assert(at(44.+double(n)/rate,0,true));
        assert(!at(7250,0));
    }
    terrain::Display screen{};
    for(const int offset:{-3840,0,1920})for(int scale:{96,120,144,192}){
        screen.dpi=scale;
        screen.screen={offset,-120,offset+1920,960};
        terrain::WindowPresentation v{screen.screen,true,false,false,WS_POPUP};
        assert(terrain::fullscreenOn(screen,v));
        v.frame.left++;assert(terrain::fullscreenOn(screen,v));
        v.frame.bottom-=40;assert(!terrain::fullscreenOn(screen,v));
        v.frame=screen.screen;v.maximized=true;v.style=WS_CAPTION;
        assert(!terrain::fullscreenOn(screen,v));
        v.maximized=false;v.shell=true;
        assert(!terrain::fullscreenOn(screen,v));
    }
    assert(!GamePresence::covers(nullptr)&&!GamePresence::covers(GetDesktopWindow()));
    puts("PASS full screen, Alt-Tab, close, tray override, 2h holds, mixed origins, maximized, shell");
}
