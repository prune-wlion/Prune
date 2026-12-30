"""Move two supporting HWNDs under a countdown and stopwatch. No desktop captures."""
import ctypes as C
import os
from time import sleep
from terrain_pacing_test import check, env, packed, origin, wait
from duo_test import countdown, find_next, FOCUS_25, CANCEL_TIMER


def find_stopwatch(p):
    w = None
    while True:
        w = find_next(None, w, "Static", "Prune.Stopwatch")
        if not w or (p.owned(w) and env.win.visible(w)):
            return w


def check_clocks(session):
    session.setup(False, limit=86)
    p, z = session.pet, session.zy
    screen = env.win.monitors()[0]
    mid, y = (screen.left + screen.right) // 2, screen.bottom - 235
    a = env.panel("mountain", mid - 470, y)
    b = env.panel("ocean", mid + 60, y)
    check(p.m(140, os.getpid()) == 2, "Two independent ledges")
    p.cmd(FOCUS_25)
    z.cmd(135)
    check(p.m(141, packed(mid - 250, y)) and z.m(141, packed(mid + 240, y)), "Place pair")
    f = wait(lambda: countdown(p), "Countdown visible")
    t = wait(lambda: find_stopwatch(z), "Stopwatch visible")
    sleep(.8)
    check(p.m(31) == 1 and z.m(109) == 1, "Both clocks running")
    views = [p.hwnd, f, z.hwnd, t]
    start = list(map(origin, views))
    for n in range(1, 81):
        dy = min(n, 80 - n)
        for w, x, sign in ((a, mid - 470, 1), (b, mid + 60, -1)):
            check(env.setpos(w, None, x + sign * dy, y - sign * dy, 0, 0, 0x15), "Slide")
        env.pump()
        sleep(.012)
        if n % 10 == 0:
            target = [(x + k * dy, top - k * dy) for (x, top), k in zip(start, [1, 1, -1, -1])]
            wait(lambda: list(map(origin, views)) == target, "Both clocks track own pet", .35)
    check(p.m(31) == 1 and z.m(109) == 1, "Both clocks uninterrupted")
    print("PASS opposite movement on two windows, focus and stopwatch at eight checkpoints")
    env.close(a)
    wait(lambda: p.m(143) == 7, "Lost first support")
    wait(lambda: p.m(143) == 0, "First landing")
    check(z.m(143) == 1 and origin(t) == start[3], "Second support intact")
    env.close(b)
    wait(lambda: z.m(143) == 0, "Second landing")
    check(p.m(31) == 1 and z.m(109) == 1, "Both clocks survived drops")
    p.cmd(CANCEL_TIMER)
    z.cmd(134)
    print("PASS independent release and landing on window close, both clocks intact")


if __name__ == "__main__":
    check(env.win.set_dpi(-4), "Per-monitor DPI awareness")
    cls = env.WNDCLASS(proc=env.procedure, instance=env.module, name=env.CLASS)
    check(env.register(C.byref(cls)), "Window class")
    s = env.Session()
    try:
        check_clocks(s)
    finally:
        for hwnd in list(env.panels):
            env.close(hwnd)
        s.close()
