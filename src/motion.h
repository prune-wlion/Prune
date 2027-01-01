#pragma once

namespace prune {

// Angles are radians. +X is right, +Y is up, +Z faces the viewer.
// lift, sway and bend are fractions of the full resting height.
// dentX and dentY are relative to the centre in half-height units.
struct Pose {
    float yaw = 0, pitch = 0, roll = 0;
    float stretch = 0, lift = 0, sway = 0;
    float eyeOpen = 1, eyeWide = 1, gazeX = 0, gazeY = 0;
    float dent = 0, dentX = 0, dentY = 0, bend = 0;
    float curl = 0; // +1 for sleeping U-shaped eyelids, -1 for smiling arches.
    float tuck = 0; // zy gathers its arms and crouches behind Prune.
    float mouth=0,irritation=0;
    float rub=0,dab=0; // signed side of the lifted fold, then forward pressure
    float lag = 0; // Delayed deformation of the bean's soft skirt only.
    float wallTurn=0; // Rotate the whole planted skirt toward the wall, radians.
    float tapLeft=0,tapRight=0; // Native side lobes: raised +1, planted -1.
    float contactLeft=0,contactRight=0; // Local taskbar displacement in body heights, down positive.
    float orbPulse=0;
    float orbAngle=0,orbRadius=0; // additive phase (rad) and fractional radial offset
};

enum class Action {
    Idle, Click, Drag, Release, Jump, Roll, Rest, Sleep, Wake, Happy, Shy, Deadpan
};

class Motion {
public:
    Motion();
    explicit Motion(unsigned seed);

    // Click takes a contact point. Release takes velocity in heights/second.
    void trigger(Action a, float x = 0, float y = 0);
    void perform(Action a) { begin(a,0,0); } // A spontaneous gesture doesn't reset bedtime.
    void quiet(bool on) { restrained_=on; }
    void engaged() { quiet_=0; }
    // Delay the start of a nap until the current airborne action is over.
    void deferSleep(bool airborne);
    bool wantsSleep() const { return pendingSleep_||action_==Action::Sleep; }
    // Normalised offset from the face. An occluded orb cannot attract a look.
    void orb(float x, float y, bool visible);
    // dt in seconds, pointer in [-1, 1], drag velocity in heights/second.
    void tick(float dt, float x, float y, bool nearby, float vx, float vy);
    Pose pose() const { return current_; }
    Action action() const { return action_; }
    bool lively() const;
    // Sample once on actual sleep onset (including deferred landings). Life
    // supplies the context on its next tick. Standalone animation previews
    // have no Mind, so they keep the original neutral range.
    bool needsNapPlan() const { return action_==Action::Sleep && napLength_==0; }
    float napRoll() const { return napRoll_; }
    void planNap(float seconds) { if(needsNapPlan())napLength_=seconds; }
    float napSeconds() const { return napLength_>0?napLength_:25.f+12.f*napRoll_; }
    float restLeft() const { return action_==Action::Rest?(age_<13.f?13.f-age_:0.f):0.f; }
    bool touchedAwake() const { return action_==Action::Wake&&woken_; }
    void lookOnWake(int side,bool night,bool near);
    int wakeSide() const { return wakeSide_; }
    float wakeAge() const { return action_==Action::Wake?age_:-1.f; }
    bool rested() const { return action_==Action::Sleep && age_>=napSeconds(); }

    static constexpr float sleepAfter = 300.0f;

private:
    Pose previous_, current_;
    Action action_ = Action::Idle;
    unsigned rng_;
    float age_ = 0, quiet_ = 0, breath_ = 0, napLength_ = 0, napRoll_ = 0;
    bool woken_=false,night_=false,peerNear_=false;
    int wakeSide_=1;
    bool airborne_=false,pendingSleep_=false;
    float blinkIn_ = 0, tiltIn_ = 0, playIn_ = 0;
    float direction_ = 1, lean_ = 1;
    float inputX_ = 0, inputY_ = 0, dragX_ = 0, dragY_ = 0;
    float lastX_ = 0, lastY_ = 0, lookX_ = 0, lookY_ = 0;
    float orbX_ = 0, orbY_ = 0, glanceIn_ = 0;
    bool nearby_ = false, following_ = false;
    bool orbVisible_ = false, doubleBlink_ = false, peek_ = false, restrained_=false;

    float random(float lo, float hi);
    void begin(Action a, float x = 0, float y = 0);
    Pose sample() const;
};

} // namespace prune
