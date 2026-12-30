#pragma once
#include "life.h"
#include "sketch.h"
#include <bitset>

namespace prune::sketch {
constexpr int count=50;
const char* title(int cast,int id);
void perform(int cast,Stage& stage);

// Sketches borrow only an eligible rest after a completed solo or a
// successful joint action. A deck never drives the autonomous decision RNG.
struct Director {
    Stage stage;
    OrbPoint hand{};
    int cast=-1,side=1,sceneId=-1;
    int owner()const{return cast==1?1:0;}
    bool active()const{return cast>=0;}
    bool plays(int i)const{return active()&&(cast==2||cast==i);}
    bool apply(int i,Pose& pose,OrbPoint& ball)const{
        if(!plays(i))return false;
        pose=i?stage.z:stage.p;
        if(!i)ball=hand;
        return true;
    }
    struct Deck{
        std::bitset<count> used;
        int last=-1;
        double due=0;
    } deck[3];
    unsigned random=0;
    int pick(int group);
    void tick(life::Life& brain,life::Context w);
private:
    unsigned draw(){
        random^=random<<13;random^=random>>17;random^=random<<5;return random;
    }
    int observed=-1;
    float elapsed=-1;
    double until=0;
};
}
