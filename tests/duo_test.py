"""Run from Prune with python tests/duo_test.py. All events target our --verify PID."""
import math
import sys
import time

sys.dont_write_bytecode = True
from windows_test import (BOUNCE, CLASS, RESET, TITLE, C, H, R, W, Pet, api, check,
                          find, get_dpi, monitors, packed, passed, rect, set_dpi,
                          style, visible, wait)


ZY = "zy [test]"
SHOW, AUTO, SPIN, CHASE, GREET, SLEEP, WAKE, RECALL = range(111, 119)
FOCUS_25, FOCUS_45, BREAK_5, TOGGLE_TIMER, CANCEL_TIMER = range(120, 125)
PASS_BALL, HIDE_SEEK = 125, 126
find_next = api("FindWindowExW", H, H, H, W.LPCWSTR, W.LPCWSTR)


class Companion(Pet):
    """Use the other window's message helpers without launching another process."""
    def __init__(self, primary):
        self.proc = primary.proc
        self.hwnd = None

        def locate():
            w = find(CLASS, ZY)
            if w != primary.hwnd and self.owned(w) and visible(w):
                self.hwnd = w
                return self.m(0) > 0

        wait(locate, "visible PID-matched zy window", 6)


def flags(p):
    return tuple(p.m(i) for i in (25, 26, 27))


def hidden(p):
    w = find(CLASS, ZY)
    return not p.m(25) and (not w or (p.owned(w) and not visible(w)))


def reset(p):
    p.cmd(RESET)
    wait(lambda: flags(p) == (1, 1, 1) and p.m(19), "default duo settings")
    m = Companion(p)
    wait(lambda: p.m(21) and m.m(21), "both pets on the ground", 8)
    return m


def windows(p):
    m = reset(p)
    check(style(m.hwnd, -20) & 0x08080080 == 0x08080080, "zy overlay styles")
    r = m.bounds()
    x, y = m.pos()
    check(m.m(10, packed(0, 0)) == 0, "zy transparent corner")
    check(m.m(10, packed(x-r.left, y-r.top)) > 20, "zy centre has no body")
    check(m.send(0x84, 0, packed(x, y)) == 1, "zy body hit test")
    check(m.send(0x84, 0, packed(r.left, r.top)) == -1, "zy corner hit test")
    check(m.send(0x21) == 3, "zy must not activate on click")
    passed(f"Prune and zy have independent layered windows in PID {p.proc.pid}")
    old_frames = p.m(0)
    p.cmd(SHOW)
    wait(lambda: hidden(p), "companion hidden")
    wait(lambda: p.m(0) > old_frames and visible(p.hwnd), "Prune remains visible")
    p.cmd(SHOW)
    wait(lambda: p.m(25), "companion visibility enabled")
    m = Companion(p)
    wait(lambda: m.m(21), "zy landing", 6)
    m.click()
    wait(lambda: m.m(5) == 1 and m.m(14) > 300, "zy click deformation")
    check(not p.m(14), "zy click was sent to Prune")
    passed("Hide/show zy and click its body independently")


def move_apart(p, m):
    """Drop zy far from Prune, checking the fall and the first half second at rest."""
    area = monitors()[0]
    x, y = m.pos()
    contacts, rear = m.m(22), m.m(35)
    side = .20 if p.m(8) > (area.left+area.right)//2 else .80
    target = (round(area.left + side*(area.right-area.left)), y-2*m.m(7))
    m.mouse(0x201, (x, y))
    try:
        for step in range(1, 5):
            point = tuple(round(a+(b-a)*step/4) for a, b in zip((x, y), target))
            m.mouse(0x200, point)
            time.sleep(.024)
        check(m.m(5) == 2, "zy did not enter drag")
        check(math.dist((x, y), m.pos()) > m.m(7)*.45, "zy position did not move")
        check(m.m(9) < y-m.m(7)*.5, "zy was not lifted above the floor")
        time.sleep(.16)  # Release without creating a throw.
    finally:
        m.mouse(0x202, target)

    def landed():
        check(not m.m(29) and m.m(35) == rear, "zy spun during release")
        hits = m.m(22)-contacts
        check(hits <= 1, f"zy bounced after release ({hits} ground contacts)")
        if not hits:
            return False
        check(m.m(21) and m.m(9) == y, "zy rebounded after first contact")
        return True

    wait(landed, "zy single landing", 6)
    settled = time.monotonic()
    while time.monotonic()-settled < .55:
        check(landed(), "zy left the floor after landing")
        time.sleep(.012)
    check(p.m(21), "Prune left the ground during zy drag")
    passed(f"zy dropped to y={y}, exactly one landing, no spin or back-facing frames")
    return math.dist(p.pos(), m.pos())


def interaction(p, command, expected, label):
    p.cmd(command)
    wait(lambda: p.m(28) == expected, label, 4)


def floor_scene(p, m, command, expected, label, seconds=24):
    """Sample from dispatch until the scene ends, including the approach.

    Counting landings also catches a short hop occurring between two samples.
    """
    floor, contacts, rear = m.m(9), m.m(22), m.m(35)
    start_x = m.m(8)
    stats = dict(step=0, distance=0, visible=False, samples=0)
    check(m.m(21), f"zy not grounded before {label}")
    p.cmd(command)
    started = False

    def finished():
        nonlocal started
        scene = p.m(28)
        started |= scene == expected
        actual = m.m(9)
        check(m.m(21) and actual == floor, f"zy lifted during {label}: y={actual}, floor={floor}")
        check(m.m(22) == contacts, f"Unexpected landing during {label}")
        check(not m.m(29) and m.m(35) == rear, f"zy rotated during {label}")
        stats["samples"] += 1
        stats["distance"] = max(stats["distance"], abs(m.m(8)-start_x))
        stats["step"] = max(stats["step"], m.m(38))
        if command == PASS_BALL:
            stats["visible"] |= bool(p.m(39))
        return started and scene != expected

    wait(finished, f"complete {label} including approach", seconds)
    passed(f"{label}: zy grounded at y={floor} over {stats['samples']} samples, "
           f"horizontal travel up to {stats['distance']}px, peak gait {stats['step']}/1000")
    return stats


def friends(p):
    m = reset(p)
    gap = move_apart(p, m)
    recall = floor_scene(p, m, RECALL, 4, "recall")
    check(math.dist(p.pos(), m.pos()) < gap*.8 and recall["step"] > 0,
          "zy did not crawl back to Prune")
    passed(f"Drag and recall reduced the original {gap:.0f}px gap")
    before = (p.pos(), m.pos())
    chase = floor_scene(p, m, CHASE, 1, "chase", 42)
    check(chase["distance"] > 5 and chase["step"] > 0, "No visible zy crawling during chase")
    passed(f"Chase moved pets from {before} to {(p.pos(), m.pos())}")
    m = reset(p)
    gap = move_apart(p, m)
    greeting = floor_scene(p, m, GREET, 2, "greeting")
    check(math.dist(p.pos(), m.pos()) < gap*.65 and greeting["step"] > 0,
          "zy did not approach Prune to greet")
    passed(f"Greeting reduced gap from {gap:.0f}px to {math.dist(p.pos(), m.pos()):.0f}px")
    interaction(p, SLEEP, 3, "joint sleep")
    wait(lambda: all(a.m(5) == 7 and a.m(15) < 250 for a in (p, m)),
         "both sleeping with closed eyes", 10)
    p.cmd(WAKE)
    wait(lambda: p.m(28) != 3 and all(a.m(5) != 7 and a.m(15) > 600 for a in (p, m)),
         "both awake with eyes open", 5)
    passed("Joint sleep and wake, including both characters' eye poses")


def games(p):
    m = reset(p)
    handoffs = p.m(36)
    report = floor_scene(p, m, PASS_BALL, 6, "passing the green orb")
    count = p.m(36)-handoffs
    check(report["visible"], "Extra orb never appeared in the passing scene")
    check(count >= 2, f"Expected a return pass, got {count} handoff(s)")
    wait(lambda: not p.m(39), "extra orb cleared after passing")
    passed(f"Visible green orb exchanged {count} times and cleared afterwards")
    m = reset(p)
    hidden_frames = p.m(37)
    report = floor_scene(p, m, HIDE_SEEK, 7, "hide and seek")
    count = p.m(37)-hidden_frames
    check(count > 0, "zy never hid behind Prune")
    check(report["distance"] > 5 and report["step"] > 0, "zy did not crawl while hiding")
    passed(f"zy hid behind Prune for {count} rendered frames")


def spins(p):
    reset(p)
    floor, previous = p.m(9), p.m(35)
    p.cmd(BOUNCE)
    wait(lambda: p.m(29) and p.m(9) < floor-3, "airborne rotation", 3)
    wait(lambda: p.m(35) > previous, "back of the 3D body facing the viewer", 4)
    wait(lambda: p.m(21) and not p.m(29), "spin landing", 6)
    count = p.m(35)-previous
    p.cmd(SPIN)
    check(not p.m(27), "Rotation toggle")
    previous = p.m(35)
    p.cmd(BOUNCE)
    wait(lambda: not p.m(21) and p.m(9) < floor-3, "unrotated throw")

    def landed():
        check(not p.m(29), "Rotation is active with spin disabled")
        return p.m(21)

    wait(landed, "unrotated landing", 6)
    check(p.m(35) == previous, "Back-facing frame while rotation disabled")
    p.cmd(SPIN)
    check(p.m(27), "Re-enable rotation")
    passed(f"Airborne spin showed {count} back-facing frames, disabled spin showed none")


def autonomous(p):
    reset(p)
    previous = p.m(32)
    p.cmd(AUTO)
    check(not p.m(26), "Disable automatic play")
    p.m(34)
    time.sleep(1.55)
    check(p.m(32) == previous, "Automatic play while disabled")
    p.cmd(AUTO)
    check(p.m(26), "Enable automatic play")
    p.m(34)
    wait(lambda: p.m(32) > previous, "scheduled autonomous play", 8)
    passed(f"Automatic play disabled then enabled, trigger count {previous} -> {p.m(32)}")


def countdown(p):
    # A regular Prune instance might be displaying its own timer concurrently.
    hwnd = find("Static", "Prune.Focus")
    while hwnd:
        if p.owned(hwnd) and visible(hwnd):
            return hwnd
        hwnd = find_next(None, hwnd, "Static", "Prune.Focus")
    return None


def transition(p, command):
    opening = command != CANCEL_TIMER
    start, end = (0, 1000) if opening else (1000, 0)
    direction = "opening" if opening else "closing"
    check(p.m(40) == start and not p.m(43), f"Unexpected state before {direction}")
    samples = []
    began = time.monotonic()
    p.cmd(command)
    while time.monotonic() - began < 1.0:
        progress, moving = p.m(40), p.m(43)
        check(0 <= progress <= 1000, f"Panel progress out of range: {progress}")
        if moving and 0 < progress < 1000:
            samples.append(progress)
        if progress == end and not moving:
            if opening:
                # Check the stable strip after the reveal animation.
                time.sleep(max(0, .60 - (time.monotonic()-began)))
                break
            if not countdown(p):
                break
        time.sleep(.012)
    else:
        raise AssertionError(f"Focus panel did not finish {direction} within 1 s")
    check(len(set(samples)) >= 2, f"No gradual {direction} observed: {samples}")
    check((samples[-1]-samples[0])*(end-start) > 0, f"Reversed {direction} animation")
    check(p.m(40) == end and not p.m(43), f"Panel did not settle after {direction}")
    elapsed = time.monotonic()-began
    passed(f"Panel {direction}: {start} -> {samples[0]} ... {samples[-1]} -> {end}, "
           f"{len(set(samples))} intermediate levels, checked at {elapsed:.3f}s")


def open_panel(p, command, minutes):
    p.m(47, packed(-1, -1))  # Keep the test pointer away from the controls.
    transition(p, command)
    check(p.m(31) == 1 and minutes*60-2 <= p.m(30) <= minutes*60,
          f"{minutes} minute timer start")
    bar = countdown(p)
    check(bar and p.owned(bar), "Expanded focus panel is missing")
    check(style(bar, -20) & 0x080800a0 == 0x080800a0, "Timer is not click-through")
    bounds = R()
    check(rect(bar, C.byref(bounds)), "Focus panel bounds unavailable")
    dpi = get_dpi(bar)
    check(dpi > 0, "Focus panel DPI unavailable")
    width, height = bounds.right-bounds.left, bounds.bottom-bounds.top
    w, h = width*96/dpi, height*96/dpi
    rendered = p.m(42)
    check(abs(w-268) <= 1 and abs(h-40) <= 1,
          f"Expected expanded strip near 268x40 DIP, got {w:.1f}x{h:.1f}")
    check(abs(rendered-width) <= 2, f"Rendered width {rendered} != window width {width}")
    passed(f"{minutes} min panel: {width}x{height}px, {w:.1f}x{h:.1f} DIP at {dpi} DPI, "
           f"rendered width {rendered}px")


def focus(p):
    reset(p)
    check(p.m(31) == 0 and not countdown(p), "Timer must start idle")
    for command, minutes in ((FOCUS_25, 25), (FOCUS_45, 45), (BREAK_5, 5)):
        open_panel(p, command, minutes)
        if command == FOCUS_25:
            p.cmd(TOGGLE_TIMER)
            check(p.m(31) == 2, "Pause focus")
            remaining = p.m(30)
            time.sleep(1.22)
            check(p.m(30) == remaining, "Focus timer advanced while paused")
            check(countdown(p) and p.m(40) == 1000 and not p.m(43), "Panel closed while paused")
            p.cmd(TOGGLE_TIMER)
            wait(lambda: p.m(31) == 1 and p.m(30) < remaining, "focus resumed", 3)
        transition(p, CANCEL_TIMER)
        check(p.m(31) == 0 and p.m(30) == 0 and not countdown(p), "Timer still present")
    passed("25/45/5 minute durations, pause, resume and cancel")
    open_panel(p, FOCUS_25, 25)
    p.m(33)  # Test hook shortens this session only.
    wait(lambda: p.m(31) == 3 and p.m(30) == 0, "accelerated focus completion", 4)
    wait(lambda: p.m(28) == 5, "friends celebrating completed focus", 3)
    passed("Accelerated focus reached zero and triggered joint celebration")


def main():
    check(set_dpi(-4), "Test process PerMonitorV2")
    p = Pet()
    try:
        p.ready()
        windows(p)
        friends(p)
        games(p)
        spins(p)
        autonomous(p)
        focus(p)
        reset(p)
        for command in (SPIN, AUTO, SHOW):
            p.cmd(command)
        wait(lambda: flags(p) == (0, 0, 0) and hidden(p), "all three preferences off")
        time.sleep(.85)
        check(not p.m(6) & 32, "Could not save test settings")
        p.close(reset=False)
        p = Pet()
        p.ready()
        check(flags(p) == (0, 0, 0) and hidden(p), "Preferences lost across restart")
        passed("zy visibility, automatic play and rotation restored after restart")
        reset(p)
        p.close()
        check(not find(CLASS, TITLE) and not find(CLASS, ZY), "Test window remained after exit")
        passed("Restored test defaults and exited both windows")
    finally:
        p.close()


if __name__ == "__main__":
    main()
