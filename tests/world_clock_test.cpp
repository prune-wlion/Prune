#include "world_clock.h"
#include <cassert>
#include <cstdio>
using namespace prune::world;
int main(){
    static_assert(gripWidth==12);
    State s;Clock c;std::tm local{};local.tm_year=126;local.tm_mon=11;local.tm_mday=31;local.tm_hour=20;local.tm_min=54;
    c.set(s,local);assert(s.phase==Dusk&&s.minute==54);local.tm_year=127;local.tm_mon=0;local.tm_mday=1;local.tm_hour=1;
    c.set(s,local);c.set(s,local);assert(s.phase==Midnight&&s.events.size()==1);
    for(int dpi:{96,120,144,168,192,240,288})for(int width:{320,432,600}){
        s.prefs.width=width;
        for(int dir:{-1,0,1}){
            Bounds b;b.fit(dir*1280,-320,1280+dir*1280,400,dpi,s);
            assert(b.x+b.w==1280+dir*1280&&b.y>=-320&&b.y+b.h<=400);
            assert(b.toScreen(door).y<=400);
        }
        Drawer d;
        auto settle=[&](int target){
            float expected=target==2?float(width):gripWidth;
            assert(d.level==target&&d.goal(s.prefs)==expected);
            for(int i=0;i<100;++i){
                s.time+=.01;
                d.tick(.01f,s);
                assert(d.level==target&&d.width>=gripWidth&&d.width<=width);
            }
            assert(!d.moving(s)&&d.width==expected);
        };
        auto drag=[&](float distance,int target){
            d.begin(0);
            d.drag(distance,s.prefs);
            d.release(s.time,s.prefs);
            settle(target);
        };
        settle(0);
        drag(-19,0);
        drag(-20,2);
        drag(19,2);
        drag(20,0);
        drag(-88,2);
        drag(1300,0);
        drag(-1300,2);
        // Tapping the ring never opens a stowed drawer.
        d.begin(0);d.release(s.time,s.prefs);settle(0);
        d.begin(0);d.release(s.time,s.prefs);settle(0);
        drag(-88,2);
        s.time+=120;
        settle(2);
        d.begin(0);d.release(s.time,s.prefs);
        settle(0);
    }
    puts("PASS clock, calendar rollover, 7 DPI x 3 widths x signed work areas, binary drawer threshold, tap guard and persistent open state");
}

