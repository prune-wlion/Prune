"""Measure physical pet HWND tracking on one non-activating fixture.

Run python -B tests/terrain_pacing_test.py [before|after] [--hz 120] from Prune.
Use the baseline binary in build/ for 'before'. Non-default rates get separate reports.
The only moving windows belong to this process and its isolated --verify child.
GetWindowRect observes position changes, including shifts with no new artwork.
"""
import argparse
import ctypes as C
import hashlib
import json
import math
import os
from pathlib import Path
import sys
from time import perf_counter, sleep

import psutil

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
os.environ.update(PRUNE_OFFSCREEN="1", PRUNE_TEST_BUILD="1")
import record_playground as env
from windows_test import check, packed, wait


HZ, RAMP = 120, 75
POLL = .001


def origin(hwnd):
    rect = env.W.RECT()
    check(env.win.rect(hwnd, C.byref(rect)), "window bounds")
    return rect.left, rect.top


def p95(values):
    return sorted(values)[math.ceil(.95 * len(values)) - 1]


def measure(actor, fixture, mode):
    # Read counters only outside the sampling loop. Synchronous messages could
    # otherwise wake the renderer and mask a slow timer.
    process = psutil.Process(actor.proc.pid)
    left, top = origin(fixture)
    x, y = origin(actor.hwnd)
    offset = x - left, y - top
    scans, frames, tracked = actor.m(149), actor.m(0), actor.m(153)
    duration = 2 if mode == "rest" else 4 * RAMP / HZ
    process.cpu_percent()
    start = perf_counter()
    previous = x, y
    target = left, top
    changed, errors, polls = [], [], []
    sent = slot = 0
    while True:
        elapsed = perf_counter() - start
        if elapsed >= duration:
            break
        # Four constant-speed ramps, returning to the same starting point.
        # Skip late slots instead of bursting to catch up.
        due = int(elapsed * HZ) + 1
        if mode != "rest" and due > slot:
            slot = due
            delta = 2 * (RAMP - abs(slot % (2 * RAMP) - RAMP))
            grow = delta if mode == "resize" else 0
            check(env.setpos(fixture, None, left - delta, top - delta,
                             env.WIDTH + grow, env.HEIGHT + grow, 0x14),
                  "move fixture without activation or reordering")
            env.pump()
            target = origin(fixture)
            sent += 1
        current = origin(actor.hwnd)
        now = perf_counter() - start
        polls.append(now)
        if current != previous:
            changed.append(now)
            previous = current
        errors.append(max(abs(current[i] - offset[i] - target[i]) for i in (0, 1)))
        sleep(POLL)

    seconds = perf_counter() - start
    cpu = process.cpu_percent()
    frames = actor.m(0) - frames
    scans = actor.m(149) - scans
    # Include both boundary intervals so stalls at either end count too.
    gaps = [1000 * (b - a) for a, b in zip([0] + changed, changed + [seconds])]
    check(actor.m(143) == 1 and actor.m(144) == 5, "idle shelf contact")
    wait(lambda: origin(actor.hwnd) == (target[0] + offset[0], target[1] + offset[1]),
         "pet catches up to fixture")
    result = dict(seconds=round(seconds, 3), fixtureMoves=sent, fixtureHz=round(sent / seconds, 2),
                  positionUpdates=len(changed), positionHz=round(len(changed) / seconds, 2),
                  gapP95Ms=round(p95(gaps), 2) if sent else None,
                  gapMaxMs=round(max(gaps), 2) if sent else None,
                  errorP95Px=p95(errors), errorMaxPx=max(errors),
                  submissions=frames, submissionHz=round(frames / seconds, 2),
                  scans=scans, trackedRefreshes=actor.m(153)-tracked, cpuOneCorePct=cpu, pollHz=round(len(polls) / seconds),
                  pollGapMaxMs=round(1000 * max(b - a for a, b in zip(polls, polls[1:])), 2))
    print(mode, result, flush=True)
    return result


def benchmark(session):
    session.setup(False, limit=96)
    p, z = session.pet, session.zy
    area = env.win.monitors()[0]
    left = (area.left + area.right - env.WIDTH) // 2 + RAMP
    top = area.bottom - env.HEIGHT - 30
    fixture = env.panel("mountain", left, top)
    report = dict(targetHz=HZ, logicalCpus=psutil.cpu_count(), softwareRenderer=bool(p.m(17)),
                  errorMetric="max absolute x/y displacement error in physical pixels per poll",
                  executableSha256=hashlib.sha256((ROOT / "build/Prune.exe").read_bytes()).hexdigest())
    for name, actor, other in (("Prune", p, z), ("zy", z, p)):
        check(p.m(140, os.getpid()) == 1, "single shelf from this PID")
        check(actor.m(141, packed(left + env.WIDTH // 2, top)), "place " + name)
        wait(lambda: actor.m(143) == 1 and actor.m(144) == 5 and other.m(143) == 0,
             "one stationary pet on shelf")
        print(name, flush=True)
        report[name] = {}
        for mode in ("drag", "resize", "rest"):
            check(env.setpos(fixture, None, left, top, env.WIDTH, env.HEIGHT, 0x14),
                  "restore fixture")
            env.pump()
            sleep(.4)
            report[name][mode] = measure(actor, fixture, mode)
    return report


def main():
    global HZ
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--hz", type=int, default=120, choices=(60, 120, 240))
    parser.add_argument("label", choices=("before", "after"), nargs="?", default="after")
    args = parser.parse_args()
    HZ = args.hz
    check(env.win.set_dpi(-4), "per monitor V2")
    cls = env.WNDCLASS(proc=env.procedure, instance=env.module, name=env.CLASS)
    check(env.register(C.byref(cls)), "window class")
    session = env.Session()
    try:
        report = benchmark(session)
    finally:
        try:
            for hwnd in list(env.panels):
                env.close(hwnd)
        finally:
            session.close()
    out = ROOT / "verification" / ("living" if os.environ.get("PRUNE_LIVING_CHECK") else "pacing")
    out.mkdir(parents=True, exist_ok=True)
    suffix = "" if HZ == 120 else f"-{HZ}"
    (out / f"{args.label}{suffix}.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if args.label == "after":
        for pet in ("Prune", "zy"):
            check(report[pet]["rest"]["positionUpdates"] == 0, pet + " rests without jitter")
            for mode in ("drag", "resize"):
                case = report[pet][mode]
                check(case["trackedRefreshes"] > 0, pet + " targeted motion path active")
                if HZ == 120 and not report["softwareRenderer"]:
                    check(case["positionHz"] > .75 * case["fixtureHz"], pet + " follows fixture")
                    check(case["scans"] < case["fixtureMoves"] / 4, "bounded full desktop scans")


if __name__ == "__main__":
    main()
