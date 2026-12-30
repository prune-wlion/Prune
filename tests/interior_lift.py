"""Drive a real UIA provider with a fixed HWND and one movable virtual divider.

Only the fixture and an isolated Prune --verify receive private messages.
No desktop pixels, system input, other applications, or native child controls.
Run python -B tests/interior_lift.py [--before | --binary path/to/Prune.exe].
Use --video for a separate 60 Hz recording, outside the measurement run.
"""
import argparse
import ctypes as C
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

import psutil

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
os.environ.update(PRUNE_OFFSCREEN="1", PRUNE_TEST_BUILD="1")
from record_bean import win, check, wait, Session

BUILD = ROOT / "build/lift5"
REPORTS = ROOT / "verification/interior5"
SIZE, INITIAL = (920, 500), 320
SHIFT, READS, PRIVATE, RECORD = (0x8000+i for i in (201, 202, 203, 204))


def compile_fixture():
    BUILD.mkdir(parents=True, exist_ok=True)
    path = BUILD / "provider.exe"
    src = ROOT / "tests/interior_lift.cpp"
    if not path.exists() or src.stat().st_mtime_ns > path.stat().st_mtime_ns:
        subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-DNOMINMAX", "-O2",
                        "-DUNICODE", "-D_UNICODE", "-D_WIN32_WINNT=0x0A00", "-static",
                        str(src.relative_to(ROOT)), "-o", str(path.relative_to(ROOT)),
                        "-luser32", "-lgdi32", "-lole32", "-loleaut32", "-luuid"],
                       cwd=ROOT, check=True)
    return path


class Host:
    def __init__(self, exe, x, y):
        self.x, self.y = x, y
        self.proc = subprocess.Popen([str(exe), str(x), str(y)], stdout=subprocess.PIPE,
                                     creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            self.hwnd = int(self.proc.stdout.readline())
            child = win.api("GetWindow", win.H, win.H, win.W.UINT)
            check(self.owned() and not child(self.hwnd, 5), "expected childless fixture")
        except BaseException:
            self.proc.kill()
            self.proc.wait()
            raise

    def owned(self):
        pid = win.D()
        return (self.proc.poll() is None and win.owner(self.hwnd, C.byref(pid))
                and pid.value == self.proc.pid)

    def call(self, code, wp=0, lp=0):
        value = C.c_size_t()
        check(self.owned() and win.send(self.hwnd, code, wp, lp, 0x22, 1800, C.byref(value)),
              "lost private UIA provider")
        return value.value

    def stable(self):
        box = win.R()
        return (self.owned() and win.rect(self.hwnd, C.byref(box)) and
                (box.left, box.top, box.right-box.left, box.bottom-box.top) ==
                (self.x, self.y, *SIZE))

    def close(self):
        if self.owned():
            win.post(self.hwnd, 0x10, 0, 0)
        try:
            self.proc.wait(timeout=2)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()


def percentile(data, fraction=.95):
    return round(sorted(data)[math.ceil(len(data)*fraction)-1], 2) if data else None


def gaps(times, duration):
    periods = [1000*(b-a) for a, b in zip(times, times[1:])]
    return dict(hz=round(len(times)/duration, 1), p95_ms=percentile(periods),
                max_ms=percentile(periods, 1), over33ms=sum(ms > 33.4 for ms in periods))


def movie(session, host, pointer):
    import imageio_ffmpeg
    from PIL import Image
    from record_bean import focus
    check(host.call(RECORD), "enable fixture back buffer")
    handle = focus.open_map(4, False, rf"Local\Prune.Verify.Lift.{host.proc.pid}")
    check(handle, "fixture surface")
    addr = focus.view_map(handle, 4, 0, 0, 0)
    check(addr, "map fixture surface")
    path = REPORTS / "lift.mp4"
    rate = 60
    stream = imageio_ffmpeg.write_frames(
        str(path), SIZE, fps=rate, codec="libx264", pix_fmt_in="rgb24", pix_fmt_out="yuv420p",
        quality=None, macro_block_size=1, output_params=["-an", "-crf", "15", "-threads", "4",
                                                       "-preset", "veryfast", "-movflags", "+faststart"])
    n = repeat = 0
    previous = previous_stage = None
    # Only fixture input is timed. Paw positions, poses and loss of support
    # all come from the live app, sampled at the displayed HWND coordinates.
    keys = [(0, INITIAL), (.65, INITIAL), (1.85, 152), (2.15, 152),
            (3.10, 342), (3.34, 342), (4.02, 200), (4.65, 310),
            (5.49, 173), (8, 173)]
    try:
        stream.send(None)
        start = time.perf_counter()
        while n < 8*rate:
            elapsed = time.perf_counter()-start
            if elapsed < n/rate:
                time.sleep(max(0, n/rate-elapsed))
                continue
            if n and elapsed >= (n+1)/rate:
                stream.send(previous)
                repeat += 1
                n += 1
                continue
            for (t0, y0), (t1, y1) in zip(keys, keys[1:]):
                if t0 <= elapsed < t1:
                    line = round(y0+(y1-y0)*.5*(1-math.cos(math.pi*(elapsed-t0)/(t1-t0))))
                    break
            active = .46 <= elapsed < 5.7
            if elapsed >= 6.4:
                line = -1
            if (active, line) != previous_stage:
                check(host.call(SHIFT, 3 if active else 1, line), "publish fixture frame")
                if active:
                    pointer(line)
                elif previous_stage and previous_stage[0]:
                    session.pet.m(323, 0)
                previous_stage = (active, line)
            time.sleep(.004)
            layers = session.sample().layers
            pixels = C.string_at(addr, SIZE[0]*SIZE[1]*4)
            frame = Image.frombytes("RGB", SIZE, pixels, "raw", "BGRX")
            for layer in layers:
                frame.paste(layer.image, (layer.x-host.x, layer.y-host.y), layer.image)
            previous = frame.tobytes()
            stream.send(previous)
            if n in (15, 89, 186, 354, 453):
                frame.save(REPORTS / f"lift-{n}.png")
            n += 1
    finally:
        stream.close()
        focus.unmap(addr)
        focus.close_handle(handle)
    count, duration = imageio_ffmpeg.count_frames_and_secs(str(path))
    check(count == n and host.stable(), "live video completed")
    return dict(frames=n, repeated=repeat, fps=rate, seconds=duration, size=SIZE)


def exercise(session, host, before, video):
    p, z = actors = session.pet, session.zy
    p.m(140, host.proc.pid)
    p.m(4)
    p.m(1)
    data = dict(warp=bool(p.m(17)), pid=p.proc.pid, provider_pid=host.proc.pid,
                order=["Prune", "zy"], fixture="one UIA Separator, no child HWND")
    proc = psutil.Process(p.proc.pid)
    clocks = [C.c_uint32.from_address(session.sources[k].addr) for k in ("Body", "Zy")]

    def contact():
        return [actor.m(312) for actor in actors]

    def pointer(line, code=323):
        p.m(code, win.packed(host.x+460, host.y+line+1))

    def place():
        prior = host.call(READS)
        p.m(310, 0)
        check(host.call(SHIFT, 1, INITIAL), "set up UIA divider")
        check(p.m(310, host.hwnd), "authorize childless fixture")
        wait(lambda: host.call(READS) > prior and p.m(311), "virtual divider", 6)
        for actor, x in zip(actors, (257, 670)):
            check(actor.m(141, win.packed(host.x+x, host.y+INITIAL)), "place on divider")
        time.sleep(.42)
        check(contact() == [3, 3], "both actors on UIA divider")
        check(host.stable(), "stationary host geometry")
        return [actor.bounds().top for actor in actors]

    def run(events, code=323):
        anchor = place()
        previous = anchor.copy()
        frames, positions, errors = [[], []], [[], []], [[], []]
        counts = [c.value for c in clocks]
        pointer(INITIAL, code)
        time.sleep(.082)
        reads = host.call(READS)
        samples = p.m(314)
        checks = []
        active = 0
        sent = 0
        slot, line = -1, INITIAL
        proc.cpu_percent()
        start = time.perf_counter()
        while (elapsed := time.perf_counter()-start) < 2.4:
            if int(elapsed*120) > slot:
                slot = int(elapsed*120)
                line = INITIAL - 2*(94-abs(slot % 188-94))
                check(host.call(SHIFT, events, line), "move virtual separator")
                pointer(line, code)
                sent += 1
            if elapsed >= .1*len(checks):
                checks.append(contact())
                if not before:
                    active += bool(p.m(324))
            for j, actor in enumerate(actors):
                count = clocks[j].value
                if count and count != counts[j] and not (count & 1):
                    counts[j] = count
                    frames[j].append(elapsed)
                box = win.R()
                check(win.rect(actor.hwnd, C.byref(box)), "get pet position")
                if previous[j] != box.top:
                    previous[j] = box.top
                    positions[j].append(elapsed)
                errors[j].append(abs(box.top-anchor[j]-(line-INITIAL)))
            time.sleep(.001)
        p.m(323, 0)
        row = dict(sent=sent, seconds=round(elapsed, 3), cpu_one_core=proc.cpu_percent(),
                   frames=[gaps(ts, elapsed) for ts in frames],
                   positions=[gaps(ts, elapsed) for ts in positions],
                   error_px=[dict(median=percentile(e, .5), p95=percentile(e), max=max(e))
                             for e in errors], reads=host.call(READS)-reads,
                   samples=p.m(314)-samples, support_checks=len(checks),
                   detached=[sum(r[j] != 3 for r in checks) for j in range(2)],
                   tracking_checks=active if not before else None)
        time.sleep(.25)
        row["released"] = contact()
        row["tracking_after_release"] = bool(p.m(324)) if not before else None
        row["settled_error_px"] = [abs(a.bounds().top-anchor[j]-(line-INITIAL))
                                   for j, a in enumerate(actors)]
        time.sleep(.6)
        row["settled"] = contact()
        check(host.stable(), "outer bounds unchanged")
        return row

    if video:
        place()
        data["recording"] = movie(session, host, pointer)
        data["private_requests"] = host.call(PRIVATE)
        print(data["recording"], flush=True)
        return data
    for key, events in (("client_event", 1), ("silent", 0)):
        data[key] = run(events)
        print(key, data[key], flush=True)
    if not before:
        data['custom_resize'] = run(1, 325)
        print('custom_resize', data['custom_resize'], flush=True)
        # One slow provider call during capture must not suppress all
        # subsequent geometry probes until the contact has expired.
        anchor = place()
        pointer(INITIAL)
        for step in range(40):
            check(host.call(SHIFT, 1, INITIAL-2*step), "prepare busy provider")
            pointer(INITIAL-2*step)
            time.sleep(.008)
        check(p.m(324) and contact() == [3, 3], "measured drag established")
        timeouts = p.m(315)
        check(host.call(SHIFT, 4, INITIAL-78), "arm mid-drag timeout")
        time.sleep(.36)
        bad = 0
        for step in range(128):
            line = INITIAL-78-2*(32-abs(step % 64-32))
            check(host.call(SHIFT, 1, line), "continue after slow reply")
            pointer(line)
            bad += int(not p.m(324) or contact() != [3, 3])
            time.sleep(.009)
        p.m(323, 0)
        time.sleep(.26)
        data["late_drag"] = dict(timeouts=p.m(315)-timeouts, lost=bad, settled=contact(),
                                  error=[abs(a.bounds().top-anchor[j]+INITIAL-line)
                                         for j, a in enumerate(actors)])
        print("late drag", data["late_drag"], flush=True)
        # The foreground provider can be busy finalizing layout when a
        # verified resize ends. Make exactly the next bounds reply late.
        anchor = place()
        pointer(INITIAL)
        for step in range(48):
            check(host.call(SHIFT, 1, INITIAL-2*step), "prepare delayed release")
            pointer(INITIAL-2*step)
            time.sleep(.008)
        check(p.m(324) and contact() == [3, 3], "verified resize before timeout")
        time.sleep(.05)
        timeouts, prior = p.m(315), host.call(READS)
        check(host.call(SHIFT, 4, INITIAL-94), "arm late bounds reply")
        p.m(323, 0)
        check(not p.m(324), "button-up clears pointer prediction before late reply")
        history = []
        start = time.perf_counter()
        while time.perf_counter()-start < .85:
            history.append(contact())
            time.sleep(.01)
        data["late_release"] = dict(timeouts=p.m(315)-timeouts, reads=host.call(READS)-prior,
                                    detached=sum(pair != [3, 3] for pair in history),
                                    error=[abs(a.bounds().top-anchor[j]+94) for j,a in enumerate(actors)])
        print("late release", data["late_release"], flush=True)
        # A negative survey must end contact promptly. A blocked provider
        # must never leave the same support suspended indefinitely either.
        for flags, where, label in ((1, -1, "gone_on_release"), (8, INITIAL-94, "stalled_on_release")):
            place()
            pointer(INITIAL)
            for step in range(48):
                check(host.call(SHIFT, 1, INITIAL-2*step), "prepare release")
                pointer(INITIAL-2*step)
                time.sleep(.008)
            check(p.m(324) and contact() == [3, 3], "both still riding")
            time.sleep(.05)
            check(host.call(SHIFT, flags, where), "change release conditions")
            p.m(323, 0)
            start = time.perf_counter()
            while 3 in contact() and time.perf_counter()-start < 1:
                time.sleep(.008)
            ms = round(1000*(time.perf_counter()-start))
            data[label] = ms
            print(label, ms, "ms", flush=True)
            check(ms < (500 if flags == 8 else 300), "no stale support on release")
            time.sleep(.3)
    # A selection drag near a divider must never carry pets off their actual
    # platform. 325 supplies a regular cursor to the verification instance.
    anchor = place()
    drift = [0, 0]
    for step in range(60):
        p.m(325, win.packed(host.x+460, host.y+INITIAL+1-2*step))
        for j, actor in enumerate(actors):
            drift[j] = max(drift[j], abs(actor.bounds().top-anchor[j]))
        time.sleep(.008)
    p.m(325, 0)
    time.sleep(.15)
    data["ordinary_cursor"] = dict(max_drift=drift, support=contact())
    # A disappearing virtual child must invalidate any in-flight prediction.
    # Do not close its host, change host geometry or inject any physical input.
    place()
    pointer(INITIAL)
    time.sleep(.08)
    for step in range(34):
        check(host.call(SHIFT, 1, INITIAL-2*step), "move before removal")
        pointer(INITIAL-2*step)
        time.sleep(.008)
    check(host.call(SHIFT, 1, -1), "remove virtual divider")
    retired = [None, None]
    start = time.perf_counter()
    while (elapsed := time.perf_counter()-start) < 1.5:
        pointer(INITIAL-68-min(88, int(180*elapsed)))
        for j, code in enumerate(contact()):
            if code != 3 and retired[j] is None:
                retired[j] = round(1000*elapsed)
        if all(t is not None for t in retired) and not p.m(311):
            break
        time.sleep(.008)
    p.m(323, 0)
    time.sleep(.35)
    data["removed"] = dict(detached_ms=retired, support=contact(), surfaces=p.m(311))
    print("guards", data["ordinary_cursor"], data["removed"], flush=True)
    if not before:
        # All four combinations use identical identity-free classification
        # packets. Never register input devices or send input to the OS.
        place()
        check(p.m(87, 3), "sync beat mode")
        info = win.MonitorInfo()
        info.size = C.sizeof(info)
        screen = win.api("MonitorFromWindow", win.H, win.H, win.D)(host.hwnd, 2)
        check(win.monitor_info(screen, C.byref(info)), "taskbar work area")
        bottom = info.screen.bottom > info.work.bottom
        data["bottom_taskbar"] = bottom
        masks = data["taskbar"] = {}
        for target in range(4):
            for j, actor in enumerate(actors):
                y = info.work.bottom if target & (1 << j) else host.y+INITIAL
                check(actor.m(141, win.packed(host.x+(257, 670)[j], y)), "taskbar test placement")
            time.sleep(.12)
            mask = target if bottom else 0
            check(contact() == [0 if target & (1 << j) else 3 for j in range(2)],
                  "expected divider contacts")
            row = dict(performers=p.m(326), pulse=p.m(86, 1))
            masks[str(target)] = row
            check(row == dict(performers=mask, pulse=mask), f"taskbar mask {target}: {row}")
        print("taskbar", masks, flush=True)
    data["timeouts"] = p.m(315)
    data["private_requests"] = host.call(PRIVATE)
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--before", action="store_true")
    group.add_argument("--binary", type=Path)
    parser.add_argument("--video", action="store_true")
    args = parser.parse_args()
    if args.video and args.before:
        parser.error("--video requires the current build")
    check(win.set_dpi(-4), "DPI")
    exe = compile_fixture()
    label = "before" if args.before else "after"
    win.ROOT = BUILD / label
    binary = win.ROOT / "build/Prune.exe"
    binary.parent.mkdir(exist_ok=True, parents=True)
    source = args.binary or ROOT / "build/Prune.exe"
    if not args.before or not binary.exists():
        if binary.resolve() != source.resolve():
            shutil.copy2(source, binary)
    digest = hashlib.sha256(binary.read_bytes()).hexdigest()
    if args.before:
        expected = json.loads((ROOT / "verification/interior4/after.json").read_text())["binary"]
        check(digest == expected, "old executable must match verified release 4")
    s = Session()
    host = None
    try:
        s.setup(False, limit=64)
        area = win.monitors()[0]
        host = Host(exe, (area.left+area.right-SIZE[0])//2, area.bottom-SIZE[1])
        REPORTS.mkdir(exist_ok=True, parents=True)
        data = exercise(s, host, args.before, args.video)
        data["binary"] = digest
        if args.video:
            label = "video"
        (REPORTS / f"lift-{label}.json").write_text(json.dumps(data, indent=2), encoding="utf8")
        check(not data["private_requests"], "no name or value requests")
        if not args.before and not args.video:
            for mode in ("client_event", "silent"):
                row = data[mode]
                check(row["detached"] == [0, 0] and row["released"] == row["settled"] == [3, 3],
                      f"{mode} retained support")
                check(max(row["settled_error_px"]) <= 2, f"{mode} final position")
                check(not row["tracking_after_release"], f"{mode} pointer released")
                check(row["tracking_checks"] >= row["support_checks"]-1, f"{mode} tracking")
                check(max(err["p95"] for err in row["error_px"]) <= 10, f"{mode} tracking error")
            moving = data["late_drag"]
            check(moving["timeouts"] >= 1 and not moving["lost"] and moving["settled"] == [3, 3]
                  and max(moving["error"]) <= 2, "resume after a mid-drag timeout")
            late = data["late_release"]
            check(late["timeouts"] >= 1 and late["reads"] >= 2 and not late["detached"] and
                  max(late["error"]) <= 2, "revalidate late divider on release")
            custom = data["custom_resize"]
            check(custom["detached"] == [0, 0] and custom["settled"] == [3, 3] and
                  min(record["hz"] for record in custom["positions"]) > 55 and
                  max(custom["settled_error_px"]) <= 2, "measured drag with custom cursor")
            check(max(data["ordinary_cursor"]["max_drift"]) <= 2 and
                  data["ordinary_cursor"]["support"] == [3, 3], "ignore ordinary selection drag")
            check(None not in data["removed"]["detached_ms"] and not data["removed"]["surfaces"]
                  and data["removed"]["support"] == [0, 0], "removed child invalidated")
        print("PASS", flush=True)
    finally:
        if host:
            host.close()
        s.close()


if __name__ == "__main__":
    main()
