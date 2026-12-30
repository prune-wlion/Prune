#include "focus.h"
#include <cassert>
#include <cstdio>

int main() {
    using namespace prune;
    Stopwatch watch;
    Focus focus;
    assert(!watch.active()&&watch.state()==0&&watch.label(40)==L"00:00");
    watch.pause(50);
    watch.seek(500,55);
    assert(!watch.active()&&watch.elapsed(80)==0);

    watch.start(100);
    focus.start(25,100);
    assert(watch.active()&&watch.state()==1);
    assert(watch.label(100.875)==L"00:00");
    assert(watch.label(159.999)==L"00:59"&&watch.fraction(159.999)>.999f);
    assert(watch.label(160)==L"01:00"&&watch.fraction(160)==0);
    watch.pause(190.75);
    assert(watch.active()&&watch.state()==2);
    assert(watch.label(700)==L"01:30"&&focus.label(700)==L"15:00");
    watch.pause(701);
    assert(watch.elapsed(701.25)==91);
    focus.pause(705);
    assert(watch.elapsed(730)==119&&focus.left(730)==895);
    focus.pause(740);
    assert(focus.tick(1635)&&watch.elapsed(1635)==1024);

    watch.seek(3599,1700);
    assert(watch.label(1700)==L"59:59"&&watch.label(1701)==L"01:00:00");
    assert(watch.label(1763)==L"01:01:02");
    watch.pause(1800);
    watch.seek(360123,2000);
    assert(watch.label(5000)==L"100:02:03");
    watch.start(5001);
    assert(watch.state()==1&&watch.elapsed(5001)==0);
    for(int i=0;i<40;++i) {
        watch.pause(5001.25+i);
        watch.pause(5002+i);
    }
    assert(watch.elapsed(5041)==10);
    watch.cancel();
    assert(!watch.active()&&watch.elapsed(6000)==0&&watch.fraction(6000)==0);
    std::puts("Stopwatch: independent timing, pauses, minute sweep, hours and reset passed");
}
