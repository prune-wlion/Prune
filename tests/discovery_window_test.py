"""Run the live gesture recognizer in an isolated, PID-checked --verify process.

No desktop screenshots, real pointer movements, global keyboard input, or
messages to other windows. Unlike the gallery, this never selects an animation
or seeks a pose. Every performance must follow its own pointer path or taps.
"""
import math
import os
import sys
import time

from windows_test import ROOT, check, packed, passed, wait

sys.path.insert(0, str(ROOT / "tools"))
from record_bean import DOWN, MOVE, UP, Session, duo, position, win

DOUBLE = 0x203  # Windows delivers this in place of the second DOWN.


class Discovery:
    def __init__(self, session):
        self.p, self.z = session.pet, session.zy
        p, z = self.p, self.z
        self.floor = session.floor
        area = win.monitors()[0]
        self.center = (area.left + area.right) // 2
        # Use two independent sizes and a gap wide enough to distinguish a
        # horizontal fly-by from a three-visit exchange between the faces.
        p.cmd(264)
        z.cmd(2048)
        check((p.m(12), z.m(12)) == (64, 48), "separate sizes not applied")
        self.h, self.k = p.m(7), z.m(7)
        self.unit = min(self.h, self.k)
        self.offset = round(.615 * (self.h + self.k))
        position(p, self.center - self.offset, self.floor - 1)
        self.arrange()

    def arrange(self):
        p, z = self.p, self.z
        position(z, self.center + self.offset, self.floor - 1)
        wait(lambda: p.m(21) and z.m(21) and not ((p.m(6) | z.m(6)) & 128),
             "both independently sized pets at rest", 4)
        self.origin = p.pos(), z.pos()
        self.reset()

    def reset(self):
        check(self.p.m(1) and self.p.m(102) == -1, "unwanted animation at rest")

    def point(self, xy):
        x, y = map(round, xy)
        check(self.p.m(103, packed(x, y)), "virtual pointer rejected")

    def path(self, points):
        # Wait for actual presentation of the starting location. Subsequent
        # positions are spaced to give even a 30 Hz software renderer time.
        self.point(points[0])
        frame = self.p.m(0)
        wait(lambda: self.p.m(0) > frame, "start of gesture")
        for xy in points[1:]:
            self.point(xy)
            time.sleep(.036)
            if self.p.m(102) >= 0:
                break

    def points(self, code):
        (px, py), (zx, zy) = self.origin
        h, k, u = self.h, self.k, self.unit
        x, y, size = (zx, zy, k) if code in (70, 71, 72, 73, 74, 82, 83) else (px, py, h)

        def at(a, b):
            return x + a * size, y - b * size

        if code < 75:
            return (
                [at(0, 1.27), at(0, .82), at(0, .53)],
                [at(1.32, .09), at(.91, .09), at(.64, .09)],
                [at(.36, -.10), at(.21, -.26), at(0, -.36)],
                [at(a, .08) for a in (-1.02, -.66, -.31, 0, .31, .66, 1.02)],
                [at(a, .12) for a in (-.30, 0, .30, 0, -.30, 0, .30)],
            )[code % 5]
        mid = (px + zx + .44*h - .64*k) / 2
        bottom = max(py + .5*h, zy + .5*k)
        high = min(py - .5*h, zy - .5*k) - .72*u
        low = bottom - .46*u
        if code == 75:
            return [(mid + .49*u, low), (mid, low)]
        if code == 76:
            return [(mid, high - .71*u), (mid, high)]
        if code == 77:
            return [(mid, high + (low-high)*i/5) for i in range(6)]
        if code == 78:
            # Visit Prune, zy and Prune in a single unbroken trajectory.
            return [(px + (zx-px)*i/8, py + (zy-py)*i/8)
                    for i in (*range(9), *range(7, -1, -1))]
        if code == 79:
            return [(px - .6*u + (zx-px+1.2*u)*i/13, high) for i in range(14)]
        sign = 1 if code % 2 else -1
        return [at(.49*math.cos(a), .67 + sign*.49*math.sin(a))
                for a in (math.tau*i/28 for i in range(29))]

    def response(self, code):
        p, z = self.p, self.z
        wait(lambda: p.m(102) >= 0, f"gesture {code} recognition", 1.25)
        actual = p.m(102)
        family = {code}
        if 65 <= code < 80:
            variant = 120 + ((code - 65) // 5) * 10 + (code - 65) % 5
            family.update((variant,variant+5))
        check(actual in family, f"expected gesture {code}, got {actual}")
        # Check the final poses submitted to the renderer, not only the
        # selected ID. Probe 91 is stretch, 92/93 side folds, 94 orb pulse.
        cues = {
            65: lambda: p.m(94) > 1070,
            66: lambda: abs(p.m(77)-100000) > 900,
            67: lambda: abs(p.m(78)-100000) > 410,
            68: lambda: p.m(91) < 9200,
            69: lambda: p.m(94) > 1120,
            70: lambda: min(z.m(92), z.m(93)) > 1400,
            71: lambda: max(z.m(92), z.m(93)) > 1650,
            72: lambda: max(z.m(92), z.m(93)) > 1720,
            73: lambda: z.m(91) < 9250,
            74: lambda: abs(z.m(92)-z.m(93)) > 1350,
            75: lambda: p.m(91) > 10450 and z.m(91) < 9690,
            76: lambda: p.m(91) > 10500 and z.m(92) > 1480,
            77: lambda: max(p.m(91), z.m(91)) < 9190,
            78: lambda: (p.m(77)-100000)*(z.m(77)-100000) > 175000,
            79: lambda: min(p.m(79), z.m(79)) > 100115,
            80: lambda: p.m(79) > 100310,
            81: lambda: abs(p.m(78)-100000) > 800,
            82: lambda: abs(z.m(92)-z.m(93)) > 1120,
            83: lambda: z.m(92) > 1670,
            84: lambda: p.m(94) > 1080,
            85: lambda: max(z.m(92), z.m(93)) > 1650,
        }
        if actual == code:
            wait(lambda: p.m(102) == code and cues[code](), f"submitted pose for {code}", 2)
        else:
            # The second and third replies have their own silhouettes.
            actor = z if 70 <= code < 75 else p
            fields = (77,78,79,91,92,93,94)
            initial = [actor.m(field) for field in fields]
            wait(lambda: p.m(102) == actual and
                 max(abs(actor.m(k)-old) for k,old in zip(fields,initial)) > 75,
                 f"moving submitted pose for reply {actual}", 2)
        check(p.pos() == self.origin[0], "Prune moved during gesture")
        if p.m(25):
            check(z.pos() == self.origin[1], "zy moved during gesture")

    def tap(self, actor, head=False, double=False):
        # A one-pixel tremor remains below the drag threshold at every DPI.
        x, y = actor.pos()
        pt = x, y + round((-.17 if head else .09) * actor.m(7))
        actor.mouse(DOUBLE if double else DOWN, pt)
        try:
            check(actor.m(6) & 64, "short press lost")
            actor.mouse(MOVE, (pt[0]+1, pt[1]))
            time.sleep(.045)
        finally:
            actor.mouse(UP, pt)
        check(actor.pos() == (x, y) and actor.m(21) and not (actor.m(6) & 192)
              and not actor.m(82), "short left press became a drag, toss or crawl")

    def clicks(self):
        p, z = self.p, self.z
        for actor, code in ((p, 84), (z, 85)):
            self.reset()
            for i in range(3):
                self.tap(actor, head=True, double=i == 1)
                if i < 2:
                    check(p.m(102) == -1 and actor.m(5) == 1, "single/double click bypassed the code")
                    time.sleep(.10)
            self.response(code)
        passed("Short left presses and WM_LBUTTONDBLCLK stayed planted. Both triple-head codes animated")
        for code, pattern in enumerate(("PZZP", "ZPPZ", "PPZZ", "ZZPP"), 86):
            self.reset()
            for i, who in enumerate(pattern):
                self.tap(p if who == "P" else z, double=i > 0 and who == pattern[i-1])
                if i < 3:
                    check(p.m(102) == -1 and not p.m(28), f"early response to {pattern}")
                    time.sleep(.095)
            check(p.m(102) == code, f"missed click sequence {pattern}")
            # A single cue cannot pass as a duet. Observe all four compressions
            # by polling the submitted body heights in chronological order.
            # Skip compression from the final physical click. Echo begins at 330 ms.
            time.sleep(.23)
            observed, previous = "", ""
            until = time.monotonic() + 2.42
            while time.monotonic() < until and len(observed) < 4:
                check(p.m(102) == code, f"interrupted {pattern}")
                who = "P" if p.m(91) < 9170 else "Z" if z.m(91) < 9170 else ""
                if who and who != previous:
                    observed += who
                previous = who
                time.sleep(.011)
            check(observed == pattern, f"{pattern} produced {observed!r}")
            check((p.pos(), z.pos()) == self.origin, "tap code repositioned the pets")
        passed("Four paired tap codes echoed the actual order on both rendered bodies")

    def run(self):
        p, z = self.p, self.z
        # Start with a stationary pointer, which must not count as a pat.
        self.point(self.points(65)[-1])
        time.sleep(.85)
        check(p.m(102) == -1, "parked cursor started an interaction")
        for code in range(65, 84):
            self.reset()
            self.path(self.points(code))
            self.response(code)
            if code in (69, 74, 79, 83):
                passed(f"Recognized pointer paths and submitted matching poses through ID {code}")
        self.clicks()
        self.reset()
        p.cmd(duo.SHOW)
        wait(lambda: duo.hidden(p), "hide companion")
        self.reset()
        self.path(self.points(77))
        time.sleep(.25)
        check(p.m(102) == -1, "hidden zy joined a paired gesture")
        self.reset()
        self.path(self.points(65))
        self.response(65)
        # Keep the pointer parked until the response and its cooldown expire.
        wait(lambda: p.m(102) == -1, "single-pet performance ended", 3)
        time.sleep(1.68)
        check(p.m(102) == -1, "parked pointer retriggered the animation")
        passed("Prune responds alone. Absent partner and parked cursor do not trigger extra gestures")
        p.cmd(duo.SHOW)
        self.z = z = duo.Companion(p)
        self.arrange()
        z.cmd(606)
        wait(lambda: z.m(5) == 7, "sleeping zy")
        self.path(self.points(70))
        time.sleep(.77)
        check(p.m(102) == -1 and z.m(5) == 7, "hover woke sleeping zy")
        self.path(self.points(77))
        check(p.m(102) == -1 and z.m(5) == 7, "sleeping zy accepted a paired trick")
        p.m(3)
        wait(lambda: p.m(5) == z.m(5) == 7, "both pets sleeping")
        self.path(self.points(65))
        time.sleep(.77)
        check(p.m(102) == -1 and p.m(5) == z.m(5) == 7 and not z.m(38)
              and self.origin == (p.pos(), z.pos()), "gesture moved or woke a sleeping character")
        passed("Pointer gestures left one or both sleeping pets undisturbed and grounded")


if __name__ == "__main__":
    os.environ["PRUNE_OFFSCREEN"] = "1"
    check(win.set_dpi(-4), "DPI awareness")
    session = Session()
    try:
        session.setup(pair=True, limit=120)
        Discovery(session).run()
    finally:
        session.close()
