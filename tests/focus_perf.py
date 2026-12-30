"""Sample the verified timer for 10 seconds. Prints JSON to standard output.

Run from Prune with python -B tests/focus_perf.py [--style 0..6] [--dpi 144].
Process CPU and memory include the paused pets. Frame counts are for the
timer's layered window only. No system settings or physical inputs are changed.
"""
import argparse
import json
import os
import sys
import time

sys.dont_write_bytecode = True
from windows_test import (B, C, D, H, PAUSE, Pet, api, check, get_dpi, packed,
                          set_dpi, wait)
from duo_test import FOCUS_25, CANCEL_TIMER, countdown, reset


class Counters(C.Structure):
    _fields_ = [("cb", D), ("page_faults", D)] + [
        (field, C.c_size_t) for field in (
            "peak_working", "working", "peak_paged", "paged", "peak_nonpaged",
            "nonpaged", "pagefile", "peak_pagefile", "private")]


kernel = C.WinDLL("kernel32", use_last_error=True)


def function(name, result, *args):
    f = getattr(kernel, name)
    f.argtypes, f.restype = args, result
    return f


open_process = function("OpenProcess", H, D, B, D)
release = function("CloseHandle", B, H)
handle_count = function("GetProcessHandleCount", B, H, C.POINTER(D))
memory_info = function("K32GetProcessMemoryInfo", B, H, C.POINTER(Counters), D)
clock_count = function("GetProcessTimes", B, H, *([C.POINTER(C.c_uint64)] * 4))
gui_objects = api("GetGuiResources", D, H, D)


def cpu_seconds(h):
    created, ended, system, user = (C.c_uint64() for _ in range(4))
    check(clock_count(h, C.byref(created), C.byref(ended), C.byref(system), C.byref(user)),
          "Could not read process CPU clock")
    return (system.value+user.value) / 10_000_000


def resources(h):
    mem, handles = Counters(), D()
    mem.cb = C.sizeof(mem)
    check(memory_info(h, C.byref(mem), mem.cb), "Could not read process memory")
    check(handle_count(h, C.byref(handles)), "Could not count process handles")
    gdi, user = gui_objects(h, 0), gui_objects(h, 1)
    check(gdi and user, "GUI object counts unavailable")
    return dict(workingSetMiB=mem.working/1048576, privateMiB=mem.private/1048576,
                gdiObjects=gdi, userObjects=user, handles=handles.value)


def stats(series):
    return dict(start=round(series[0], 3), end=round(series[-1], 3),
                min=round(min(series), 3), max=round(max(series), 3),
                mean=round(sum(series)/len(series), 3), delta=round(series[-1]-series[0], 3))


def measure(p, h, opts):
    reset(p)
    p.cmd(PAUSE)
    check(p.m(6) & 8, "Pet animation not paused")
    p.m(47, packed(-1, -1))
    if opts.style is not None:
        p.m(44, opts.style)
    if opts.dpi:
        p.m(45, opts.dpi)
    p.cmd(FOCUS_25)
    bar = wait(lambda: p.m(40) == 1000 and not p.m(43) and countdown(p),
               "timer to finish opening")
    time.sleep(1.5)
    check(p.owned(bar) and p.m(31) == 1, "Timed session not running")
    dpi = opts.dpi or get_dpi(bar)
    width = p.m(42)
    check(abs(width-round(268*dpi/96)) <= 1, "Wrong timer size")
    seconds = p.m(30)
    pet_frames = p.m(0)
    samples = [resources(h)]
    first = p.m(48)
    initial_cpu = cpu_seconds(h)
    start = time.perf_counter()
    intervals = []
    last = first
    for n in range(1, 11):
        time.sleep(max(0., start+n-time.perf_counter()))
        frames = p.m(48)
        elapsed = time.perf_counter()-start
        cpu = cpu_seconds(h)-initial_cpu
        samples.append(resources(h))
        intervals.append(frames-last)
        last = frames
        check(p.m(31) == 1 and countdown(p) == bar, "Timer interrupted during sampling")
    ticks = seconds-p.m(30)
    check(abs(ticks-elapsed) < 1.25 and frames > first, "Timer or its foreground stalled")
    pet_delta = p.m(0)-pet_frames
    check(pet_delta == 0, f"Unexpected pet draws while paused: {pet_delta}")
    p.cmd(CANCEL_TIMER)
    wait(lambda: not countdown(p) and p.m(40) == 0 and not p.m(43), "timer to close")
    time.sleep(.25)
    after = resources(h)
    return dict(
        pid=p.proc.pid, window="Prune.Focus", styleOverride=opts.style,
        dpi=dpi, simulatedDpi=bool(opts.dpi), widthPx=width,
        elapsedSeconds=round(elapsed, 5), countdownSeconds=ticks,
        petFrames=pet_delta, timerFrames=frames-first,
        timerFramesPerInterval=intervals, timerFps=round((frames-first)/elapsed, 3),
        processCpuSeconds=round(cpu, 6), logicalProcessors=os.cpu_count(),
        processCpuOneCorePercent=round(100*cpu/elapsed, 5),
        processCpuMachinePercent=round(100*cpu/elapsed/(os.cpu_count() or 1), 5),
        resourceSamples=len(samples),
        resources={k: stats([v[k] for v in samples]) for k in samples[0]},
        afterTimerHidden={k: round(v, 3) for k, v in after.items()},
        scope="Prune --verify process with pets paused. Timer-only frame counter. DWM excluded.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--style", choices=range(10), type=int)
    parser.add_argument("--dpi", choices=(96, 120, 144, 192), type=int)
    opts = parser.parse_args()
    check(set_dpi(-4), "DPI awareness")
    p = Pet()
    h = None
    try:
        p.ready()
        h = open_process(0x410, False, p.proc.pid)  # QUERY_INFORMATION | VM_READ
        check(h, "Could not query verification process")
        data = measure(p, h, opts)
    finally:
        if h:
            release(h)
        p.close()
    print(json.dumps(data, indent=2))


if __name__ == "__main__":
    main()
