#pragma once
#include "lid_rig.h"
#include "orbit.h"
#include <array>
#include <cstdint>

namespace prune::life {struct Life;}
namespace prune::faces {
enum Mood { Investigate, Alarm, Pride, Delight, Bashful, Ease, Drowsy, Protest, Hurt, Tender, Families };
enum Motion { Still, Tiptoe, Listen, PullBack, Ask, Pendulum, DoubleTake, Flutter, Nestle,
              DrawIn, Stretch, Bow, Nudge, Nod, Drop, LookDown, Peek, Shiver, Laugh, Deny,
              Huff, Squish, Twirl, Pout, Rock, Call };
// Three eye pairs form the first thought, the held expression and the response.
// Angles in degrees, squash in percent. Arm values in tenths of a stroke.
// Prune: target orbit phase / radial accent. zy: left / right lobe.
// Eye symbols are local names for curved surfaces, never drawn glyphs.
struct Score {
    const char* name;
    const char* eyes;
    Motion move;
    int yaw,tilt,bank,stretch,arm,accent;
    float seconds;
};
inline constexpr int count=50;
extern const Score plum[count],bean[count];
const Score& score(bool little,int id);
struct Take {
    int id=-1,side=1;
    float age=0,fade=1,orbit=0;
    bool active()const {return id>=0;}
    FaceRig apply(bool little,Pose&,OrbPoint&)const;
};
struct Actor {
    Take take;
    unsigned rng=0;
    std::uint64_t used=0;
    float wait=.9f,reply=0,signal=0,retry=0;
    int signalSide=1;
    static bool facing(const Pose& self,const Pose& peer,int side);
    void invite(Pose& pose,OrbPoint& orb)const;
    int family=-1;
    double memory=-1;
    unsigned draws=0;
    void tick(float dt,bool little,const life::Life&,bool allowed,int side,bool together,
              bool sleepy,float phase,int hour,const Actor* other=nullptr,bool seen=true);
};
}
