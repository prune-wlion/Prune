#pragma once
#include "life.h"
namespace prune::life {
struct Lab {
    Character p,z;
    Friendship f;
    Life brain;
    bool both=true,green=true,focus=false;
    int hour=12;
    explicit Lab(unsigned seed=42);
    void tick(float dt);
    void advance(double seconds);
    void inject(const Text& kind,int i);
    Context world(){return {p,z,f,both,green,true,focus,false,(hour+int(brain.now/3600))%24};}
};
int laboratory();
}

