"""Time the --verify child's own Side Nest publications on a real Windows desktop.

    python -B tests/world_drawer_fps.py
    python -B tests/world_drawer_fps.py --timestamps

All coordinates are physical pixels on the primary work area. Only this child
receives messages. Its cloak stays on, and only its shared texture is sampled.
Reported times are observations of completed submissions, not DWM/vsync times.
"""
import argparse
import os
import sys
import threading
import time
from typing import NamedTuple

import numpy as np
import psutil

sys.dont_write_bytecode = True
from world_gui_test import GRIP, approach, away, WorldSession, check, check_grip, front, inside, seated, settle, wait, win

now = time.perf_counter
SIDE = 432


class Stamp(NamedTuple):
    t: float
    gen: int
    width: int
    height: int
    x: int
    y: int
    view: int


def sample(nest):
    # The writer increments generation before and after the metadata and
    # pixels. Double-check the entire six-LONG header without copying the plane.
    header = nest.read_header()
    if header[0] > 0 and not header[0] & 1 and header == nest.read_header():
        return Stamp(now(), *header)


class Trace:
    """Observe independently of SendMessageTimeout, which may wait for painting."""
    def __init__(self, s):
        self.nest = s.nest
        self.proc = psutil.Process(s.pet.proc.pid)
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self.poll, daemon=True)

    def poll(self):
        while not self.stop.is_set():
            frame = sample(self.nest)
            if frame and frame.gen != self.frames[-1].gen:
                self.frames.append(frame)
            time.sleep(.0008)

    def __enter__(self):
        self.frames = [wait(lambda: sample(self.nest), "stable initial Nest header")]
        self.cpu = sum(self.proc.cpu_times()[:2])
        self.start = now()
        self.thread.start()
        return self

    def __exit__(self, *exc):
        self.stop.set()
        self.thread.join()
        f = wait(lambda: sample(self.nest), "stable final Nest header")
        if f.gen != self.frames[-1].gen:
            self.frames.append(f)
        self.end = now()
        self.busy = sum(self.proc.cpu_times()[:2]) - self.cpu

    def describe(self, label, geometry, raw, release=None):
        initial, *changes = self.frames
        duration = self.end - self.start
        published = (self.frames[-1].gen - initial.gen) // 2
        one = self.busy * 100 / duration
        print(f"{label}  {duration:.3f}s  publications={published} "
              f"({published/duration:.2f}/s)  observed={len(changes)} "
              f"missed_by_probe={published-len(changes)}  "
              f"CPU={one:.2f}% of one core / {one/(psutil.cpu_count() or 1):.3f}% of host  "
              f"private={self.proc.memory_info().private/2**20:.1f} MiB", flush=True)
        check(published >= len(changes), "Non-monotonic frame generations")
        if raw:
            print("  elapsed_ms:generation:width", *(
                f"{(f.t-self.start)*1000:.2f}:{f.gen}:{f.width}" for f in changes))
        for f in self.frames:
            check((f.y, f.height, f.x + f.width) == geometry,
                  f"Vertical drift, height change or unpinned right edge at {f}, expected {geometry}")
        if release is None:
            pacing("observed", changes, duration)
        else:
            held = [f for f in changes if f.t < release]
            spring = [f for f in changes if f.t >= release]
            changed = [b for a, b in zip(self.frames, changes) if a.width != b.width]
            pacing("held", held, release-self.start)
            pacing("width changes", changed, duration)
            pacing("release + camera settling", spring, self.end-release)
            check(len(changed) >= 3 and held, "Missing motion during pull and release")
            check(any(f.width != held[-1].width for f in spring), "Release did not animate")
            print(f"  first width change={(changed[0].t-self.start)*1000:.1f}ms  "
                  f"release at {(release-self.start)*1000:.1f}ms  "
                  f"width {initial.width} -> {held[-1].width} -> {self.frames[-1].width}px")


def pacing(label, samples, seconds):
    # An unobserved intermediate timestamp cannot be reconstructed. Include
    # that whole gap and report missed generations separately above.
    gaps = np.diff([f.t for f in samples]) * 1000
    rate = len(samples) / seconds
    if not len(gaps):
        print(f"  {label} {seconds:.3f}s  {rate:.1f}/s  insufficient intervals")
        return
    p50, p95, p99 = np.percentile(gaps, [50, 95, 99])
    print(f"  {label} {seconds:.3f}s  {rate:.1f}/s  "
          f"interval ms p50={p50:.2f} p95={p95:.2f} p99={p99:.2f} max={max(gaps):.2f}  "
          f">33.3ms={sum(gaps > 1000/30)} >50ms={sum(gaps > 50)}")


def geometry(s):
    r = s._bounds()
    return r.top, r.bottom-r.top, r.right


def pull(s, label, target, seconds, fixed, grip_px, raw):
    """Grab the actual grip, move most of the span, then allow spring settling."""
    origin = s._bounds()
    start_width = origin.right-origin.left
    # Stick to the same point in screen space while the client origin moves.
    x = origin.left + grip_px//2
    y = (origin.top + origin.bottom)//2
    delta = round((start_width-target)*.83)
    opening = target > start_width
    level = 2 if opening else 0
    if opening:
        a,b=approach(s)
        origin,k,_=s._layout()
        x,y=round(origin.left+a*k),round(origin.top+b*k)
    moves = 0
    with Trace(s) as trace:
        s._send(0x201, x-origin.left, y-origin.top)
        try:
            begin = now()
            while True:
                elapsed = now()-begin
                end_x = x+round(delta*min(1., elapsed/seconds))
                rect = s._bounds()
                s._send(0x200, end_x-rect.left, y-rect.top)
                moves += 1
                if elapsed >= seconds:
                    break
                # Absolute deadlines skip missed pointer slots without bursts.
                due = begin + (int((now()-begin)*120)+1)/120
                time.sleep(max(0, due-now()))
        finally:
            rect = s._bounds()
            release = now()
            s._send(0x202, x+delta-rect.left, y-rect.top)
            away(s,False)
        while now()-release < 5:
            f = trace.frames[-1]
            if f.width == target and f.view == level and not s.pet.m(202) and not s.pet.m(195):
                break
            time.sleep(.002)
    print(f"{label}  down=({x},{y})  moves={moves}  end=({x+delta},{y})")
    trace.describe(label, fixed, raw, release)
    check(s.pet.m(162) == level and trace.frames[-1].width == target, "Unexpected release destination")
    check(geometry(s) == fixed, "Native window moved vertically during pull")
    settle(s, level)
    if opening:
        front(s)
    else:
        check_grip(s.grab())


def probe(raw=False):
    os.environ["PRUNE_WORLD_TEST_SLOT"] = str(time.time_ns() % 4000000000 + 1)
    with WorldSession() as s:
        p, z = s.pet, s.zy
        if p.m(26):
            p.cmd(112)  # Disable unrelated autonomous journeys only in this child.
        p.m(172, 12)
        p.m(171, 0)
        s.open()  # Warm shaders and determine actual width after work-area clipping.
        settle(s, 2)
        front(s)
        fixed = geometry(s)
        opened = s.grab()
        check(abs(opened.height-opened.width) <= 1, "Fully opened room must be square")
        print(f"DPI={win.get_dpi(s.hwnd)} processors={psutil.cpu_count()} "
              f"top={fixed[0]} height={fixed[1]} right={fixed[2]}")
        s.collapse()
        settle(s, 0)
        check(geometry(s) == fixed, "Closed drawer must use full room height and fixed Y")
        closed = s.grab()
        check_grip(closed)
        check(abs(closed.width-GRIP*opened.width/SIDE)<=1, "Unexpected physical grip width")
        print(f"closed grip {closed.size} to square {opened.size}", flush=True)
        pull(s, "open empty", opened.width, 1.2, fixed, closed.width, raw)
        # Use normal drag handlers on two pieces of furniture. Wait for the
        # actual seat elevations, not just for the Inside flag on transfer.
        inside(s, p, p.m(189, 3), 400)  # Sofa
        inside(s, z, p.m(189, 0), 142)  # Bed
        wait(lambda: seated(p, z), "both characters sitting on the sofa and bed", 7)
        print("seated", [(a.m(182), a.m(183), a.m(164)) for a in (p, z)],
              "requested fps", p.m(196))
        with Trace(s) as trace:
            time.sleep(3.5)
        trace.describe("both seated", fixed, raw)
        check(len(trace.frames)>2 and seated(p, z), "Residents were not seated throughout sampling")
        pull(s, "close occupied", closed.width, 1.3, fixed, closed.width, raw)
        pull(s, "open occupied", opened.width, 1.1, fixed, closed.width, raw)
        check(p.m(163)==z.m(163)==3, "Resident lost during drawer motion")
        print("PASS square room docked right, 12 DIP vine, three horizontal drags and seated pacing")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--timestamps", action="store_true", help="also print every observation")
    probe(parser.parse_args().timestamps)
