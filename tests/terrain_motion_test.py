"""Time each pet walking on a stationary shelf, then a vertically sliding shelf.

python -B tests/terrain_motion_test.py after uses build/Prune.exe.
The before run uses a temporary copy of dist/Prune.exe.
"""
import argparse
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory
from time import perf_counter, sleep

from terrain_pacing_test import ROOT, HZ, POLL, check, env, origin, p95, packed, wait


def walk(actor, fixture, sliding):
    left, top = origin(fixture)
    start_x, end_x = left + 64, left + 448
    check(actor.m(141, packed(start_x, top)), "place pet on shelf")
    sleep(.25)
    check(actor.m(143) == 1 and actor.m(144) == 5, "stationary shelf contact")
    x0, y0 = origin(actor.hwnd)
    frames = actor.m(0)
    check(actor.m(142, packed(end_x, top)), "plan shelf walk")
    start = perf_counter()
    x, last = x0, 0
    # Vertical motion leaves horizontal HWND displacement entirely attributable
    # to the walk. Move for one second after the initial acceleration ramp.
    samples = []
    previous = 0
    while x - x0 < end_x - start_x:
        dt = perf_counter() - start
        check(dt < 6, "walk stalled")
        tick = min(HZ, int((dt - .25) * HZ))
        if sliding and tick > last:
            last = tick
            delta = 2 * min(tick, HZ - tick)
            check(env.setpos(fixture, None, left, top - delta, 0, 0, 0x15), "slide fixture")
            env.pump()
        x, y = origin(actor.hwnd)
        if x - x0 != previous:
            previous = x - x0
            samples.append((perf_counter() - start, previous))
        sleep(POLL)
    seconds = samples[-1][0]
    frames = actor.m(0) - frames
    wait(lambda: actor.m(143) == 1 and actor.m(144) == 5 and actor.m(8) == end_x
         and origin(actor.hwnd) == (x0 + end_x - start_x, y0), "complete shelf walk")
    times = [0] + [t for t, px in samples]
    gaps = [1000 * (b - a) for a, b in zip(times, times[1:])]
    def at(t):
        return max((px for stamp, px in samples if stamp <= t), default=0)
    result = dict(seconds=round(seconds, 3), positionHz=round(len(samples) / seconds, 2),
                  submissionHz=round(frames / seconds, 2), gapP95Ms=round(p95(gaps), 2),
                  gapMaxMs=round(max(gaps), 2), progressPx=at(1.25) - at(.25),
                  samples=[[round(t * 1000, 1), px] for t, px in samples])
    print("sliding" if sliding else "static", {k:v for k,v in result.items() if k != "samples"}, flush=True)
    return result


def benchmark(session):
    session.setup(False, limit=96)
    area = env.win.monitors()[0]
    left, top = (area.left + area.right - 512) // 2, area.bottom - 240
    fixture = env.panel("mountain", left, top)
    check(env.setpos(fixture, None, left, top, 512, env.HEIGHT, 0x14), "widen shelf")
    env.pump()
    report = dict(samples=["elapsedMs", "horizontalTravelPx"], distancePx=384,
                  progressWindowSeconds=[.25, 1.25])
    for name, actor in (("Prune", session.pet), ("zy", session.zy)):
        check(session.pet.m(140, os.getpid()) == 1, "one shelf in test PID")
        print(name, flush=True)
        report[name] = dict(static=walk(actor, fixture, False), sliding=walk(actor, fixture, True))
    return report


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("label", choices=("before", "after"), nargs="?", default="after")
    label = parser.parse_args().label
    check(env.win.set_dpi(-4), "per monitor V2")
    cls = env.WNDCLASS(proc=env.procedure, instance=env.module, name=env.CLASS)
    check(env.register(C.byref(cls)), "window class")
    with TemporaryDirectory() as tmp:
        if label == "before":
            env.win.ROOT = Path(tmp)
            (env.win.ROOT / "build").mkdir()
            shutil.copyfile(ROOT / "dist/Prune.exe", env.win.ROOT / "build/Prune.exe")
        binary = env.win.ROOT / "build/Prune.exe"
        session = env.Session()
        try:
            report = benchmark(session)
            report["executableSha256"] = hashlib.sha256(binary.read_bytes()).hexdigest()
        finally:
            try:
                for hwnd in list(env.panels):
                    env.close(hwnd)
            finally:
                session.close()
                env.win.ROOT = ROOT
    out = ROOT / "verification" / ("living" if os.environ.get("PRUNE_LIVING_CHECK") else "pacing")
    out.mkdir(parents=True, exist_ok=True)
    (out / f"motion-{label}.json").write_text(json.dumps(report) + "\n", encoding="utf-8")
    if label == "after":
        for name in ("Prune", "zy"):
            trials = report[name]
            check(trials["sliding"]["progressPx"] >= .8 * trials["static"]["progressPx"] > 0,
                  name + " keeps walking as the shelf moves")


if __name__ == "__main__":
    main()
