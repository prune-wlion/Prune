#pragma once
#include "motion.h"
#include "orbit.h"

namespace prune::signals {
enum Id {
    // 0..19 local routines
    Survey, Listen, InspectGround, SkyWatch, Sniff,
    MorningStretch, Unwind, RestEyes, Daydream, Yawn,
    ShakeOff, Groom, Balance, CountBeats, Stalk,
    Nestle, KeepWatch, SeekFriend, EnjoyQuiet, WakeStretch,
    // 20..44 interpersonal signals
    Invite, Accept, Refuse, Hesitate, Wait,
    AskHelp, Offer, Apologize, Comfort, Thank,
    Goodbye, Greet, Acknowledge, Cheer, Tease,
    Forgive, Shush, Beckon, RequestTurn, YieldTurn,
    Encourage, Warn, CheckIn, Reconcile, KeepCompany,
    // 45..59 emotions
    Hurt, Proud, LetDown, Startled, Bashful,
    Relieved, Wary, Delighted, Sulk, Guilty,
    Curious, Puzzled, Determined, Content, Lonely,
    // 60..74 transitions
    Approach, Retreat, Brace, PeekAhead, Settle,
    Sidestep, TakeAim, Ready, Flinch, Follow,
    Recover, GiveSpace, TurnBack, Tiptoe, CatchBreath,
    // 75..89 orbital interaction
    OrbShow, OrbAsk, OrbLend, OrbCatch, OrbChase,
    OrbHide, OrbLose, OrbSeek, OrbFind, OrbReturn,
    OrbGuide, OrbSoothe, OrbVolley, OrbGuard, OrbRecall,
    // 90..99 objects
    PropUnpack, PropInspect, PropSpin, PropTap, PropRead,
    PropOffer, PropReceive, PropShare, PropMend, PropStow, Count
};
struct Info { const char* name; const char* goal; float duration; };
const Info& info(int id);
void apply(int id,bool zy,float u,int toward,float strength,Pose& pose,OrbPoint& ball);
}
