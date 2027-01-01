#include "motion.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iterator>

namespace prune {
namespace {
constexpr float tau = 6.28318530718f;

float unit(float v) { return std::clamp(v, -1.f, 1.f); }
float mix(float a, float b, float k) { return a + (b - a) * k; }
float ease(float t, float a, float b) {
    float u = std::clamp((t - a) / (b - a), 0.f, 1.f);
    return u * u * (3 - 2 * u);
}
// A soft attack, a hold, then a soft release, with independent timing.
float phrase(float t, float a, float b, float c, float d) {
    return ease(t, a, b) * (1 - ease(t, c, d));
}
float beat(float t, float a, float b, float c) { return phrase(t, a, b, b, c); }
float flight(float t, float launch, float land) {
    const float u = std::clamp((t - launch) / (land - launch), 0.f, 1.f);
    return 4 * u * (1 - u);
}

float duration(Action a) {
    switch (a) {
    case Action::Click:   return 1.35f;
    case Action::Release: return .83f;
    case Action::Jump:    return 1.12f;
    case Action::Roll:    return 2.48f;
    case Action::Rest:    return 13.f;
    case Action::Wake:    return 1.56f;
    case Action::Happy:   return 1.62f;
    case Action::Shy:     return 2.95f;
    case Action::Deadpan: return 3.18f;
    default:              return 0;
    }
}

// Preserve the last visible pose on interruptions, including mid-leap or
// mid-blink. The contact point contributes only while there is an indentation.
Pose blend(Pose a, Pose b, float k) {
    if (k >= 1) return b;
    if (k <= 0) return a;
    Pose p;
    p.yaw = mix(a.yaw, b.yaw, k);
    p.pitch = mix(a.pitch, b.pitch, k);
    p.roll = mix(a.roll, b.roll, k);
    p.stretch = mix(a.stretch, b.stretch, k);
    p.lift = mix(a.lift, b.lift, k);
    p.sway = mix(a.sway, b.sway, k);
    p.eyeOpen = mix(a.eyeOpen, b.eyeOpen, k);
    p.eyeWide = mix(a.eyeWide, b.eyeWide, k);
    p.gazeX = mix(a.gazeX, b.gazeX, k);
    p.gazeY = mix(a.gazeY, b.gazeY, k);
    p.curl = mix(a.curl, b.curl, k);
    p.bend = mix(a.bend, b.bend, k);
    p.dent = mix(a.dent, b.dent, k);
    const float contact = p.dent > 0 ? k * b.dent / p.dent : k;
    p.dentX = mix(a.dentX, b.dentX, contact);
    p.dentY = mix(a.dentY, b.dentY, contact);
    return p;
}
} // namespace

Motion::Motion() : Motion(static_cast<unsigned>(
    std::chrono::steady_clock::now().time_since_epoch().count())) {}

Motion::Motion(unsigned seed) : rng_(seed ? seed : 1u) {
    blinkIn_ = random(2, 5);
    tiltIn_ = random(5, 10);
    playIn_ = random(14, 30);
    glanceIn_ = random(1.9f, 3.5f);
    lean_ = random(-1, 1) < 0 ? -1.f : 1.f;
    doubleBlink_ = random(0, 1) < .3f;
    age_ = 1;
}

float Motion::random(float lo, float hi) {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return mix(lo, hi, float(rng_ >> 8) / 16777216.f);
}

void Motion::begin(Action a, float x, float y) {
    if (a==Action::Sleep&&airborne_) {
        pendingSleep_=true;
        return;
    }
    previous_ = current_;
    action_ = a;
    age_ = 0;
    inputX_ = x;
    inputY_ = y;
    direction_ = random(-1, 1) < 0 ? -1.f : 1.f;
    if (a == Action::Click) {
        inputX_ = unit(x);
        inputY_ = unit(y);
        if (std::abs(x) > .1f) direction_ = x > 0 ? 1.f : -1.f;
    }
    if (a == Action::Drag) dragX_ = dragY_ = 0;
    if (a == Action::Sleep) { napRoll_=random(0.f,1.f); napLength_=0; }
    if (a == Action::Idle) {
        blinkIn_ = random(2.2f, 5.9f);
        tiltIn_ = random(5, 11);
        playIn_ = random(14, 30);
        glanceIn_ = random(2, 5);
        doubleBlink_ = random(0, 1) < .24f;
    }
}

void Motion::deferSleep(bool airborne) {
    airborne_=airborne;
    if (airborne_&&action_==Action::Sleep) {
        // Also handle a direct sleep request before the next actor update.
        pendingSleep_=true;
        begin(Action::Idle);
    } else if(!airborne_&&pendingSleep_) {
        pendingSleep_=false;
        begin(Action::Sleep);
    }
}

void Motion::trigger(Action a, float x, float y) {
    quiet_ = 0;
    woken_=a==Action::Click&&wantsSleep();
    if(woken_)a=Action::Wake;
    if(a==Action::Wake){
        wakeSide_=x<0?-1:1;
        night_=peerNear_=false;
    }
    if (a != Action::Sleep) pendingSleep_=false;
    if (a == action_ && (a == Action::Sleep || a == Action::Drag)) return;
    begin(a, x, y);
}

void Motion::lookOnWake(int side,bool night,bool near){
    if(action_!=Action::Wake)return;
    night_=night;peerNear_=near;
    if(!woken_||std::abs(inputX_)<.08f)wakeSide_=side;
}

void Motion::orb(float x, float y, bool visible) {
    orbX_ = unit(x);
    orbY_ = unit(y);
    orbVisible_ = visible;
}

void Motion::tick(float dt, float x, float y, bool nearby, float vx, float vy) {
    if (!(dt > 0) || !std::isfinite(dt)) return;
    x = nearby ? unit(x) : 0;
    y = nearby ? unit(y) : 0;
    const bool moved = nearby && (!nearby_ || std::abs(x - lastX_) + std::abs(y - lastY_) > .018f);
    if (moved) {
        lastX_ = x;
        lastY_ = y;
    }
    nearby_ = nearby;
    // An unattended pointer parked next to the pet should not keep it awake.
    quiet_ = moved || action_ == Action::Drag ? 0 : std::min(quiet_ + dt, sleepAfter);
    const bool idle = action_ == Action::Idle;
    const bool watch = idle && nearby && quiet_ < 8;
    // Wait for the next visible part of the orbit. If the pointer intervenes,
    // finish that look instead of resuming it half-way through a later pass.
    float interest = 0;
    if (idle) {
        if (glanceIn_ > 0) glanceIn_ = std::max(0.f, glanceIn_ - dt);
        if (glanceIn_ <= 0) {
            if (orbVisible_ && !nearby) {
                glanceIn_ -= dt;
                interest = phrase(-glanceIn_, 0, .29f, 1.03f, 1.56f);
            }
            if (glanceIn_ <= -1.56f || (glanceIn_ < 0 && (!orbVisible_ || nearby)))
                glanceIn_ = random(4.6f, 8.6f);
        }
    }
    const float toX = watch ? x : orbX_ * interest;
    const float toY = watch ? y : orbY_ * interest;
    const float follow = 1 - std::exp(-dt * 9);
    lookX_ = mix(lookX_, toX, follow);
    lookY_ = mix(lookY_, toY, follow);
    following_ = std::abs(toX - lookX_) + std::abs(toY - lookY_) > .035f;
    if (action_ == Action::Drag) {
        const float lag = 1 - std::exp(-dt * 13);
        dragX_ = mix(dragX_, std::tanh(.28f * vx), lag);
        dragY_ = mix(dragY_, std::tanh(.28f * vy), lag);
    }

    const bool slow = action_ == Action::Sleep || action_ == Action::Rest;
    breath_ = std::fmod(breath_ + dt * (slow ? 1.03f : 1.62f), tau);
    age_ += dt;
    const float end = duration(action_);
    if (end > 0 && age_ >= end) begin(Action::Idle);
    if (action_ == Action::Idle) {
        blinkIn_ -= dt;
        tiltIn_ -= dt;
        playIn_ -= dt;
        if (blinkIn_ < (doubleBlink_ ? -.49f : -.21f)) {
            blinkIn_ = random(2.95f, 6.4f);
            doubleBlink_ = random(0, 1) < .24f;
        }
        if (tiltIn_ < -2.65f) {
            tiltIn_ = random(4.9f, 9.1f);
            lean_ = random(-1, 1) < 0 ? -1.f : 1.f;
            peek_ = !peek_;
        }
        if (quiet_ >= sleepAfter) {
            begin(Action::Sleep);
        } else if (!pendingSleep_ && !restrained_ && playIn_ <= 0 && quiet_ > 9 && blinkIn_ > .4f && tiltIn_ > .5f
                   && quiet_ + duration(Action::Rest) + 1 < sleepAfter) {
            // Leave enough time for even the longest interlude before bedtime.
            constexpr Action choices[] = {
                Action::Rest, Action::Roll, Action::Happy, Action::Shy,
                Action::Jump, Action::Deadpan
            };
            begin(choices[static_cast<unsigned>(random(0, float(std::size(choices))))]);
        }
    }
    float fade = .23f;
    if (action_ == Action::Click || action_ == Action::Release) fade = .10f;
    if (action_ == Action::Drag) fade = .15f;
    if (action_ == Action::Sleep || action_ == Action::Rest) fade = .52f;
    current_ = blend(previous_, sample(), ease(age_, 0, fade));
}

bool Motion::lively() const {
    if (action_ == Action::Idle)
        return following_ || age_ < .25f || blinkIn_ < .12f || tiltIn_ < .1f;
    if (action_ == Action::Sleep) return age_ < 2.1f;
    if (action_ == Action::Rest) return age_ < 1.5f || age_ > 11.5f;
    return true;
}

Pose Motion::sample() const {
    Pose p;
    const float t = age_, d = direction_;
    const float breath = std::sin(breath_);
    p.stretch = .009f * breath;
    p.pitch = .006f * std::sin(breath_ - .4f);
    p.roll = .007f * std::sin(breath_ + .28f);

    switch (action_) {
    case Action::Idle: {
        // Eyes lead a small tilt or a peek, then find the front again before
        // the crown follows. Looking at the cursor overrides the side glance.
        const float u = -tiltIn_;
        const float tilt = phrase(u, .14f, .78f, 1.34f, 2.15f);
        const float back = beat(u, 1.49f, 2.04f, 2.65f);
        const float free = 1 - ease(std::abs(lookX_) + std::abs(lookY_), .01f, .19f);
        const float scan = free * (phrase(u, 0, .39f, 1.05f, 1.57f)
                                 - .38f * beat(u, 1.21f, 1.67f, 2.31f));
        const float peep = peek_ ? tilt : 0;
        p.roll += lean_ * ((peek_ ? .042f : .086f) * tilt - .029f * back) - .038f * lookX_;
        p.yaw = .218f * lookX_ + lean_ * free * ((peek_ ? .136f : -.034f) * tilt - .04f * back);
        p.pitch += .15f * lookY_ + .031f * tilt + .032f * peep * free - .024f * back;
        p.stretch += .026f * peep - .012f * back;
        p.bend = lean_ * .045f * peep;
        p.gazeX = .90f * lookX_ + lean_ * (peek_ ? .58f : -.34f) * scan;
        p.gazeY = .88f * lookY_ + .18f * scan;
        float blink = phrase(-blinkIn_, 0, .073f, .094f, .21f);
        if (doubleBlink_) blink += .98f * phrase(-blinkIn_, .258f, .334f, .36f, .49f);
        p.eyeOpen = mix(1 + .083f * peep, .16f, blink);
        p.eyeWide += .095f * blink + .031f * peep;
        p.curl = .54f * blink;
        break;
    }
    case Action::Click: {
        const float press = beat(t, 0, .115f, .29f);
        const float spring = beat(t, .14f, .32f, .57f);
        const float peer = phrase(t, .24f, .53f, .83f, 1.35f);
        p.dent = press;
        p.dentX = inputX_;
        p.dentY = inputY_;
        p.stretch += -.118f * press + .064f * spring - .017f * beat(t, .4f, .56f, .77f);
        const float settle = beat(t, .84f, 1.05f, 1.35f);
        p.bend = -.048f * inputX_ * press + .024f * d * spring;
        p.roll += d * (.054f * press - .105f * peer + .031f * settle);
        p.pitch += -.055f * press + (.055f + .082f * inputY_) * peer;
        p.yaw = .17f * inputX_ * peer - .033f * d * settle;
        p.eyeOpen += -.77f * press + .14f * peer;
        p.eyeWide += .1f * (press + peer);
        p.gazeX = .94f * inputX_ * peer;
        p.gazeY = .94f * inputY_ * peer;
        p.curl = -.87f * press;
        break;
    }
    case Action::Drag: {
        // The crown lags the hand. The body lengthens against gravity.
        const float bob = std::sin(9 * t) * std::exp(-2.35f * t);
        const float blink = beat(t, .29f, .381f, .52f);
        const float glance = beat(t, .79f, 1.39f, 2.42f);
        p.stretch += .055f + .039f * std::abs(dragY_) + .026f * bob;
        p.roll += .078f * dragX_ + d * (.046f * bob - .028f * glance);
        p.bend = -.062f * dragX_;
        p.yaw = -.09f * dragX_;
        p.pitch -= .076f * dragY_;
        p.gazeX = -.74f * dragX_;
        p.gazeY = -.68f * dragY_ - .19f + .42f * glance;
        p.eyeOpen = 1.09f + .054f * beat(t, 0, .18f, .34f) - .87f * blink;
        p.eyeWide = 1.05f + .06f * blink;
        p.curl = .61f * blink;
        break;
    }
    case Action::Release: {
        const float sx = std::tanh(.26f * inputX_), sy = std::tanh(.26f * inputY_);
        const float impact = .076f + .043f * std::abs(sy) + .015f * std::abs(sx);
        const float flop = beat(t, 0, .133f, .284f);
        const float recoil = std::sin(15 * t) * std::exp(-5 * t) * (1 - ease(t, .58f, .83f));
        p.stretch += impact * (-flop + .48f * beat(t, .163f, .311f, .51f)
                              - .16f * beat(t, .40f, .53f, .76f));
        p.roll -= .21f * sx * recoil;
        p.bend = .10f * sx * recoil;
        p.pitch += .071f * sy * recoil;
        p.eyeOpen -= .51f * flop;
        p.curl = .34f * flop;
        break;
    }
    case Action::Jump: {
        const float prep = beat(t, 0, .19f, .286f);
        const float air = flight(t, .255f, .727f);
        const float land = beat(t, .674f, .78f, .91f);
        p.lift = .1215f * air;
        p.stretch += -.125f * prep + .090f * beat(t, .22f, .315f, .48f)
                     + .039f * beat(t, .52f, .655f, .715f)
                     - .143f * land + .032f * beat(t, .826f, .925f, 1.12f);
        // Bounce carries the orientation across the full airborne interval.
        p.pitch -= .049f * (prep + land);
        p.gazeY = .74f * beat(t, 0, .29f, .59f) - .47f * beat(t, .52f, .69f, .9f);
        const float smile = phrase(t, .299f, .41f, .55f, .651f);
        p.eyeOpen = mix(1 + .09f * air - .38f * prep - .70f * land, .202f, smile);
        p.eyeWide += .113f * smile;
        p.curl = -smile;
        break;
    }
    case Action::Roll: {
        const float travel = -.17f * beat(t, 0, .27f, .51f)
            + phrase(t, .25f, 1.03f, 1.18f, 2.01f) - .14f * beat(t, 1.80f, 2.07f, 2.48f);
        const float shift = beat(t, .3f, .66f, 1.07f) - beat(t, 1.19f, 1.67f, 2.08f);
        // Angular travel follows the floor contact. The face leads the return.
        p.sway = d * .162f * travel;
        p.roll -= d * (.34f * travel + .041f * shift);
        p.yaw = d * .234f * shift;
        p.gazeX = d * (.77f * beat(t, .01f, .42f, .92f) - .79f * beat(t, .89f, 1.35f, 1.89f));
        p.stretch -= .047f * beat(t, .7f, 1.1f, 1.44f) + .026f * beat(t, 1.73f, 2.05f, 2.39f);
        p.eyeOpen -= .49f * beat(t, .925f, 1.06f, 1.22f);
        break;
    }
    case Action::Sleep: {
        // A first sleepy nod, a small recovery, then an even, upright breath.
        const float nod = beat(t, .16f, .72f, 1.36f);
        const float sink = ease(t, .49f, 1.97f);
        const float close = .59f * beat(t, .03f, .65f, 1.13f)
                          + ease(t, .88f, 1.68f);
        p.stretch = -.12f * sink - .032f * nod + .011f * breath;
        p.roll = d * (.033f * nod + .012f * sink) + .003f * breath;
        p.pitch = -.082f * nod - .012f * sink + .005f * std::sin(breath_ - .43f);
        p.gazeY = -.23f * nod + .16f * sink;
        p.eyeOpen = mix(1, .19f, close);
        p.eyeWide += .14f * close;
        p.curl = close;
        break;
    }
    case Action::Rest: {
        const float sink = phrase(t, 0, 1.36f, 11.61f, 13);
        const float close = phrase(t, .21f, 1.53f, 11.65f, 12.58f);
        const float blink = beat(t, 5.68f, 5.92f, 6.5f);
        p.stretch -= .179f * sink;
        p.roll += d * .072f * sink;
        p.pitch -= .061f * sink;
        p.bend = -d * .016f * sink;
        p.gazeY = -.25f * sink;
        p.eyeOpen -= (.53f + .055f * breath) * close + .258f * blink;
        p.eyeWide += .104f * close;
        p.curl = .17f * close + .73f * blink;
        break;
    }
    case Action::Wake: {
        const float yawn = phrase(t, .12f, .55f, .78f, 1.28f);
        const float rub = beat(t, .68f, .79f, .98f);
        const float closed = 1 - ease(t, .12f, .54f);
        p.stretch += -.12f * (1 - ease(t, .115f, .50f)) + .079f * yawn
                     - .036f * beat(t, .89f, 1.16f, 1.52f);
        p.pitch += .112f * yawn - .012f * closed;
        p.roll += previous_.roll * (1 - ease(t, 0, .74f)) - d * .058f * yawn;
        p.eyeOpen = 1 - .81f * closed - .81f * rub
                    + .118f * beat(t, .86f, 1.08f, 1.54f);
        p.gazeY = .16f * closed + .41f * yawn;
        p.curl = closed + .82f * rub;
        p.eyeWide += .14f * p.curl;
        break;
    }
    case Action::Happy: {
        // Two hops of unequal weight with a small change of balance between them.
        const float one = flight(t, .19f, .55f), two = flight(t, .691f, .967f);
        const float gather = .81f * beat(t, 0, .134f, .22f) + beat(t, .487f, .609f, .708f)
                           + .76f * beat(t, .903f, 1.02f, 1.18f);
        p.lift = .124f * one + .075f * two;
        p.stretch += .054f * (one + two) - .085f * gather;
        p.roll += d * (.135f * one - .124f * two + .064f * beat(t, 1, 1.28f, 1.62f));
        p.pitch += .084f * (one + two);
        const float smile = phrase(t, .155f, .317f, .968f, 1.24f);
        p.eyeOpen = mix(1 - .59f * gather, .19f, smile);
        p.eyeWide += .156f * phrase(t, 0, .23f, .97f, 1.54f);
        p.curl = -smile;
        p.gazeY = .6f * (one + two);
        break;
    }
    case Action::Shy: {
        const float hide = phrase(t, 0, .72f, 1.55f, 2.95f);
        const float peek = beat(t, 1.18f, 1.87f, 2.49f);
        p.yaw = d * (.39f * hide - .12f * peek);
        p.roll += d * .126f * hide;
        p.bend = -d * .038f * hide;
        p.pitch += -.155f * hide + .071f * peek;
        p.stretch -= .106f * hide;
        p.eyeOpen += -.49f * hide + .26f * peek;
        p.gazeX = d * (.34f * hide - .98f * peek);
        p.gazeY = -.76f * hide + .87f * peek;
        break;
    }
    case Action::Deadpan: {
        const float flat = phrase(t, .17f, .46f, 2.36f, 3.18f);
        const float glance = phrase(t, .81f, 1.14f, 1.76f, 2.07f);
        p.stretch -= .06f * flat;
        p.roll = mix(p.roll, .047f, flat);
        p.pitch -= .038f * flat;
        p.gazeX = d * .95f * glance;
        p.eyeOpen -= .744f * flat;
        p.eyeWide += .165f * flat;
        break;
    }
    }
    // Resolve the final small weight transfer separately from the travel
    // curves. None of these cues rotate a fruit in flight or lift its root.
    switch(action_){
    case Action::Click:
        p.eyeWide+=.085f*beat(t,.03f,.118f,.29f);
        p.gazeY+=.18f*inputY_*beat(t,.32f,.48f,.73f);break;
    case Action::Drag:
        p.gazeX-=.19f*dragX_;p.gazeY-=.16f*dragY_;break;
    case Action::Release:
        p.eyeWide+=.13f*beat(t,.06f,.19f,.46f);break;
    case Action::Jump:
        p.gazeY+=.26f*beat(t,.035f,.14f,.34f)-.21f*beat(t,.46f,.62f,.82f);break;
    case Action::Roll:
        p.eyeWide+=.09f*beat(t,.76f,.97f,1.28f);break;
    case Action::Sleep:{
        float f=std::fmod(t,11.78f);
        p.pitch-=.026f*beat(f,6.2f,6.64f,7.25f);
        p.eyeWide+=.025f*beat(f,6.46f,6.8f,7.5f);break;
    }
    case Action::Wake:{
        // The bedding fades during the first .94 s. Sustain the look
        // long enough to see the head catch up once the cap has lifted.
        const float rise=woken_?.17f:night_?.60f:.42f;
        const float glance=phrase(t,rise,woken_?.73f:.94f,1.16f,1.555f);
        float reach=woken_?.96f:peerNear_?.82f:.31f;
        p.gazeX+=wakeSide_*reach*glance;
        p.yaw+=wakeSide_*(woken_?.36f:peerNear_?.27f:.085f)*beat(t,.55f,1.09f,1.555f);
        p.gazeY+=(woken_?.56f*unit(inputY_):peerNear_?-.17f:.14f)*glance;
        p.eyeOpen=std::clamp(p.eyeOpen*(1+(woken_?.14f:0.f)*glance-(night_?.32f:0.f)*glance),.10f,1.15f);
        p.stretch+=(woken_?-.034f:.023f)*glance;
        break;}
    case Action::Rest:
        p.pitch-=.047f*beat(t,5.32f,6.12f,7.14f);break;
    case Action::Happy:
        p.eyeWide+=.08f*beat(t,.32f,.51f,.89f);break;
    case Action::Shy:
        p.gazeY+=.18f*beat(t,1.32f,1.5f,1.83f);break;
    case Action::Deadpan:
        p.pitch+=.044f*beat(t,1.32f,1.77f,2.36f);break;
    case Action::Idle:break;
    }
    p.eyeWide=std::min(1.17f,p.eyeWide);
    p.gazeX=std::clamp(p.gazeX,-1.f,1.f);p.gazeY=std::clamp(p.gazeY,-1.f,1.f);
    return p;
}

} // namespace prune
