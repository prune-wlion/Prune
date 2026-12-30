#include "../src/motion.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>

using namespace prune;

#define CHECK(test) do { if (!(test)) { \
    std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #test); \
    std::exit(1); \
} } while (false)

namespace {
void checkPose(Pose p) {
    CHECK(std::abs(p.yaw) <= .4f && std::abs(p.pitch) <= .21f && std::abs(p.roll) <= .45f);
    CHECK(p.stretch >= -.24f && p.stretch <= .14f);
    CHECK(p.lift >= 0 && p.lift <= .265f && std::abs(p.sway) <= .165f);
    CHECK(std::abs(p.bend) <= .075f);
    CHECK(p.dent >= 0 && p.dent <= 1);
    CHECK(std::abs(p.dentX) <= 1 && std::abs(p.dentY) <= 1);
    CHECK(std::abs(p.gazeX) <= 1 && std::abs(p.gazeY) <= 1);
    CHECK(p.eyeOpen >= .10f && p.eyeOpen <= 1.15f);
    CHECK(p.eyeWide >= .98f && p.eyeWide <= 1.17f);
    CHECK(std::abs(p.curl) <= 1);
}

void advance(Motion &m, int frames, float dt = .01f) {
    for (int i = 0; i < frames; ++i) {
        m.tick(dt, 0, 0, false, 0, 0);
        checkPose(m.pose());
    }
}

void deferredSleep() {
    for(bool manual:{false,true}) {
        Motion m(215);
        m.quiet(true);
        m.deferSleep(true);
        if(manual)m.trigger(Action::Sleep);
        else advance(m,2400,.125f);
        advance(m,320,.125f);
        CHECK(m.wantsSleep()&&m.action()==Action::Idle&&!m.rested());
        m.deferSleep(false);
        CHECK(m.action()==Action::Sleep&&!m.rested());
        advance(m,199,.125f);
        CHECK(!m.rested());
        advance(m,100,.125f);
        CHECK(m.rested());
        m.trigger(Action::Wake);
        CHECK(!m.wantsSleep()&&m.action()==Action::Wake);
    }
    for(Action a:{Action::Wake,Action::Click,Action::Idle,Action::Drag}) {
        Motion m(67);m.deferSleep(true);m.trigger(Action::Sleep);
        m.trigger(a);
        m.deferSleep(false);
        CHECK(!m.wantsSleep()&&m.action()==(a==Action::Click?Action::Wake:a));
    }
}

void idleAndSleep() {
    Motion m(87);
    CHECK(m.action() == Action::Idle && !m.lively());
    bool blink = false, tilt = false, breathe = false;
    for (int i = 0; i < 1350; ++i) {
        advance(m, 1);
        const auto p = m.pose();
        blink |= p.eyeOpen < .2f;
        tilt |= std::abs(p.roll) > .07f;
        breathe |= p.stretch > .008f;
    }
    CHECK(blink && tilt && breathe);
    m.trigger(Action::Idle);
    for (int i = 0; i < 18; ++i) m.tick(.04f, .8f, -.5f, true, 0, 0);
    CHECK(m.pose().yaw > .15f && m.pose().pitch < -.05f && m.pose().gazeX > .5f);
    for (int i = 0; i < 20; ++i) m.tick(.04f, .8f, -.5f, false, 0, 0);
    CHECK(std::abs(m.pose().yaw) < .001f && std::abs(m.pose().gazeY) < .001f);
    bool autoPlay = false;
    // Leave the pointer at one position. Nearby alone must not reset inactivity.
    for (int i = 0; i < 3050; ++i) {
        m.tick(.1f, .6f, .2f, true, 0, 0);
        checkPose(m.pose());
        if (i < 2900) {
            CHECK(m.action() != Action::Sleep);
            autoPlay |= m.action() != Action::Idle;
        }
    }
    CHECK(autoPlay && m.action() == Action::Sleep && !m.lively());
    CHECK(m.pose().stretch > -.14f && m.pose().stretch < -.10f);
    CHECK(std::abs(m.pose().roll) < .02f && std::abs(m.pose().pitch) < .02f);
    CHECK(m.pose().eyeOpen >= .17f && m.pose().eyeOpen <= .205f && m.pose().curl == 1);
    CHECK(m.pose().gazeY > 0);
    m.tick(.5f, -.6f, -.2f, true, 0, 0);
    CHECK(m.action() == Action::Sleep);
    m.trigger(Action::Click);
    CHECK(m.action() == Action::Wake && m.lively());
    advance(m, 10);
    CHECK(m.pose().curl > .99f && m.pose().eyeOpen < .21f);
    advance(m, 175);
    CHECK(m.action() == Action::Idle && m.pose().eyeOpen > .99f);
    // Real nearby movement should postpone sleep and allow new looks.
    for (int i = 0; i < 4000; ++i) {
        m.tick(.1f, .5f * std::sin(float(i) * .01f), .2f, true, 0, 0);
        CHECK(m.action() == Action::Idle);
    }
    // Random interludes may not delay sleep. Test several timing patterns,
    // including the reduced frame rate selected by the app at rest.
    for (unsigned seed = 1; seed <= 128; ++seed) {
        Motion idle(seed);
        double seconds = 0;
        bool played = false;
        while (seconds < 301 && idle.action() != Action::Sleep) {
            const float dt = idle.lively() ? 1.f / 60 : 1.f / 16;
            seconds += dt;
            const float angle = float(seconds) * .72f;
            idle.orb(std::cos(angle), std::sin(angle), std::sin(angle) > -.1f);
            advance(idle, 1, dt);
            if (!played && idle.action() != Action::Idle) {
                CHECK(seconds > 13.9 && seconds < 34);
                played = true;
            }
        }
        CHECK(played && idle.action() == Action::Sleep && std::abs(seconds - Motion::sleepAfter) < .2);
        advance(idle, 12, .25f);
        CHECK(!idle.lively());
    }
}

void looks() {
    Motion m(12), hidden(12);
    // The first look occurs before the first spontaneous tilt.
    m.orb(.91f, .55f, true);
    hidden.orb(.91f, .55f, false);
    bool noticed = false;
    for (int i = 0; i < 445; ++i) {
        advance(m, 1);
        advance(hidden, 1);
        CHECK(hidden.pose().gazeX == 0 && hidden.pose().gazeY == 0);
        if (m.pose().gazeX > .65f && m.pose().gazeY > .35f) {
            noticed = true;
            break;
        }
    }
    CHECK(noticed);
    Motion priority = m;
    for (int i = 0; i < 45; ++i) priority.tick(.01f, -.85f, -.35f, true, 0, 0);
    CHECK(priority.pose().gazeX < -.70f && priority.pose().gazeY < -.27f);
    m.orb(.91f, .55f, false);
    advance(m, 65);
    CHECK(std::abs(m.pose().gazeX) < .01f && std::abs(m.pose().gazeY) < .01f);
    bool doubleBlink = false, peek = false, lookBack = false;
    for (unsigned seed = 1; seed <= 32; ++seed) {
        Motion observer(seed);
        int lastClosed = -500;
        bool closed = false;
        float extreme = 0;
        for (int i = 0; i < 2800 && observer.action() == Action::Idle; ++i) {
            advance(observer, 1);
            if (observer.action() != Action::Idle) break;
            const Pose p = observer.pose();
            if (!closed && p.eyeOpen < .24f) {
                doubleBlink |= i - lastClosed < 42;
                lastClosed = i;
            }
            closed = p.eyeOpen < .24f;
            peek |= std::abs(p.bend) > .038f && p.stretch > .015f;
            if (std::abs(p.gazeX) > .29f) extreme = p.gazeX;
            lookBack |= p.gazeX * extreme < -.03f;
        }
    }
    CHECK(doubleBlink && peek && lookBack);
}

void interactions() {
    Motion m(15);
    m.trigger(Action::Click, .27f, -.3f);
    advance(m, 11);
    CHECK(m.pose().dent > .98f && m.pose().stretch < -.10f);
    CHECK(std::abs(m.pose().dentX - .27f) < .001f && std::abs(m.pose().dentY + .3f) < .001f);
    advance(m, 21);
    CHECK(m.pose().dent == 0 && m.pose().stretch > .05f);
    advance(m, 30);
    CHECK(m.pose().gazeX > .2f && m.pose().gazeY < -.2f);
    m.trigger(Action::Drag);
    for (int i = 0; i < 40; ++i) m.tick(.02f, 0, 0, false, 5, 3);
    CHECK(m.pose().bend < -.04f && m.pose().stretch > .065f);
    m.trigger(Action::Release, 5, 3);
    advance(m, 13);
    CHECK(m.pose().bend > .02f && m.pose().stretch < -.08f);
    advance(m, 95);
    CHECK(m.action() == Action::Idle && m.pose().bend == 0);
    m.trigger(Action::Jump);
    advance(m, 19);
    CHECK(m.pose().stretch < -.09f && m.pose().lift == 0);
    advance(m, 30);
    CHECK(std::abs(m.pose().lift-.1215f)<.001f && m.pose().curl < -.99f && m.pose().eyeOpen < .22f);
    advance(m, 29);
    CHECK(m.pose().lift == 0 && m.pose().stretch < -.13f);
    m.trigger(Action::Roll);
    advance(m, 110);
    CHECK(std::abs(m.pose().sway) > .16f && m.pose().sway * m.pose().roll < -.05f);
    m.trigger(Action::Happy);
    advance(m, 37);
    CHECK(m.pose().lift > .12f && m.pose().curl < -.99f && m.pose().eyeOpen < .22f);
    advance(m, 24);
    CHECK(m.pose().lift == 0);
    advance(m, 22);
    CHECK(m.pose().lift > .07f && m.pose().lift < .08f);
    m.trigger(Action::Shy);
    advance(m, 110);
    CHECK(std::abs(m.pose().yaw) > .35f && m.pose().gazeY < -.7f);
    m.trigger(Action::Deadpan);
    advance(m, 124);
    CHECK(m.pose().eyeOpen < .27f && std::abs(m.pose().gazeX) > .9f);
    m.trigger(Action::Rest);
    advance(m, 310);
    CHECK(!m.lively() && m.pose().stretch < -.16f && m.pose().eyeOpen > .39f);
    advance(m, 1050);
    CHECK(m.action() == Action::Idle);
}

void interruptions() {
    Motion m(14);
    std::mt19937 rnd(21);
    std::uniform_real_distribution<float> value(-1, 1);
    constexpr unsigned count = unsigned(Action::Deadpan) + 1;
    for (int i = 0; i < 120000; ++i) {
        float x = value(rnd), y = value(rnd);
        const Pose before = m.pose();
        if (rnd() % 12 == 0) {
            m.trigger(Action(rnd() % count), x, y);
            auto start = m.pose();
            CHECK(before.stretch == start.stretch && before.lift == start.lift &&
                  before.dent == start.dent && before.roll == start.roll &&
                  before.eyeOpen == start.eyeOpen && before.curl == start.curl);
        }
        m.orb(-x, y, (i / 89) % 2 == 0);
        m.tick(1.f / 60, x, y, rnd() % 2 != 0, 8 * x, 8 * y);
        Pose p = m.pose();
        checkPose(p);
        CHECK(std::abs(p.lift - before.lift) < .065f);
        CHECK(std::abs(p.roll - before.roll) < .126f);
        CHECK(std::abs(p.stretch - before.stretch) < .1f);
        CHECK(std::abs(p.eyeOpen - before.eyeOpen) < .34f);
        CHECK(std::abs(p.curl - before.curl) < .52f);
    }
}
} // namespace

int main() {
    deferredSleep();
    idleAndSleep();
    looks();
    interactions();
    interruptions();
    std::puts("PASS: double blinks, peeks, cursor priority, orb occlusion, 128 sleep runs, wake, all actions, 120000 mixed frames at 60 Hz.");
}
