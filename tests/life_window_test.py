"""Native Little Lives test. Only target the owned --verify-life process.

Run python -B tests/life_window_test.py [--seconds 60]. The sampling window
excludes setup and scripted interruptions. Each row is an actual point sample.
"""
import argparse
from contextlib import closing
from datetime import datetime
import json
import os
import sys
import time

import psutil
sys.dont_write_bytecode = True
import windows_test as win
from windows_test import wait, check
import duo_test as duo
from focus_perf import gui_objects, open_process, release, stats
sys.path.insert(0, str(win.ROOT / "tools"))
import life_panel as observer

OUTPUT = win.ROOT/"verification"/"matter"
LOG = []


def log(text):
    LOG.append(text)
    print(text, flush=True)


class Native(win.Pet):
    def __init__(self):
        check(not win.find(win.CLASS, win.TITLE), "Another verification instance is already running")
        self.proc = win.Popen([str(observer.EXE), "--verify-life"], cwd=win.ROOT,
                              creationflags=win.CREATE_NO_WINDOW)
        self.hwnd = None


def check_frame(data):
    check(len(data["actors"]) == 2 and len(data["bond"]) == 4, "Unexpected actor or relation count")
    for actor in data["actors"]:
        check(len(actor["memory"]) <= 16, "Memory exceeded limit")
        check(len(actor["needs"]) == 6 and len(actor["traits"]) == 5, "Missing needs or traits")
        check(all(0 <= x <= 1 for x in actor["needs"] + actor["traits"] + data["bond"]),
              "State value outside the normalized range")
    return data


def read_until(live, predicate, label, seconds=4):
    def poll():
        frame = live.read()
        if frame and predicate(check_frame(frame)):
            return frame
    return wait(poll, label, seconds)


def sample(p, z, live, seconds):
    proc = psutil.Process(p.proc.pid)
    handle = open_process(0x0400, False, proc.pid)  # PROCESS_QUERY_INFORMATION
    check(handle, "No native GUI resource counters")
    cpu_count = psutil.cpu_count(logical=True)
    check(cpu_count, "Missing logical processor count")
    snapshots, rows = [], []
    actions = [set(), set()]
    initial = time.perf_counter()
    try:
        for i in range(seconds+1):
            while (dt := initial+i-time.perf_counter()) > 0:
                f = live.read()
                if f:
                    check_frame(f)
                    if snapshots:
                        check(f["time"] >= snapshots[-1][0], "Production clock reversed")
                    snapshots.append((f["time"], f["lock"]))
                    for k, a in enumerate(f["actors"]):
                        if a["action"] != "留白":
                            actions[k].add(a["action"])
                time.sleep(min(.225, dt))
            clock = proc.cpu_times()
            mem = proc.memory_info()
            row = dict(wall=time.perf_counter()-initial, cpu=clock.user+clock.system,
                       workingSetMiB=mem.rss/1048576, privateMiB=mem.private/1048576,
                       handles=proc.num_handles(), gdi=gui_objects(handle, 0), user=gui_objects(handle, 1),
                       plum=p.m(0), zy=z.m(0), completed=p.m(128), timeouts=p.m(129))
            check(row["gdi"] and row["user"], "Empty native GUI counters")
            rows.append(row)
    finally:
        release(handle)
    first, last = rows[0], rows[-1]
    elapsed = last["wall"]-first["wall"]
    cpu = (last["cpu"]-first["cpu"])/elapsed*100
    for before, row in zip(rows, rows[1:]):
        row["cpuHostPercent"] = ((row["cpu"]-before["cpu"])*100/cpu_count /
                                 (row["wall"]-before["wall"]))
    limits = {key: stats([r[key] for r in rows]) for key in
              ("workingSetMiB", "privateMiB", "handles", "gdi", "user")}
    counts = [last[key]-first[key] for key in ("plum", "zy")]
    check(len(snapshots) >= seconds and all(x > 0 for x in counts), "Stalled window or observer")
    check(all(actions) and last["completed"] > first["completed"], "No autonomous progress")
    check(snapshots[-1][0]-snapshots[0][0] > seconds*.8, "Life clock stalled")
    result = dict(wallSeconds=round(elapsed, 3), seed=live_seed(p, live), logicalProcessors=cpu_count,
                  cpuDefinition="100 * delta(process user + kernel seconds) / elapsed wall seconds. "
                                "Divide by logicalProcessors for host percent.",
                  cpuOneCorePercent=round(cpu, 3), cpuHostPercent=round(cpu/cpu_count, 4),
                  submittedFrames=dict(Prune=counts[0], zy=counts[1]),
                  submittedPerSecond=[round(x/elapsed, 2) for x in counts],
                  completed=last["completed"]-first["completed"], timeouts=last["timeouts"]-first["timeouts"],
                  observedActions=[sorted(a) for a in actions], statesRead=len(snapshots),
                  observedLifeSeconds=round(snapshots[-1][0]-snapshots[0][0], 3),
                  resources=limits, samples=[{k:round(v, 6) for k,v in r.items()} for r in rows])
    log(f"PASS {elapsed:.2f}s native rendering, {len(snapshots)} states, {counts} submitted frames")
    log(f"CPU {cpu:.3f}% of one logical core, {cpu/cpu_count:.4f}% of {cpu_count} logical processors")
    log("Resource point samples "+json.dumps(limits))
    return result


def live_seed(p, live):
    check(p.owned(p.hwnd), "Lost verify-life owner")
    return wait(live.read, "active observer")["seed"]


def interaction(p, live):
    p.cmd(win.RESET)
    p.m(1)  # Keep actual pointer movement out of this experiment.
    z = duo.Companion(p)
    wait(lambda: p.m(21) and z.m(21), "land after reset", 6)
    # Request independent object use by zy. The real scheduler accepts or refuses.
    check(p.m(123, 108), "Could not begin zy object use")
    wait(lambda: p.m(126,1) and p.m(127), "object in use")
    token = p.m(127)
    z.cmd(135)
    wait(lambda: p.m(109)==1 and p.m(110)>0 and p.m(111)==1000, "running stopwatch")
    check(p.m(127)==token and p.m(126,1), "Stopwatch interrupted ongoing object use")
    log("PASS stopwatch ran for a second without releasing the object or cancelling zy")
    x, y = z.pos()
    area = win.monitors()[0]
    h = z.m(7)
    target = (x+(-2*h if x>(area.left+area.right)/2 else 2*h), y-h)
    z.mouse(0x201, (x, y))
    try:
        z.mouse(0x200, target)
        check(z.m(6)&64 and z.pos() != (x,y), "Drag did not move zy")
        held = read_until(live, lambda s:s["interrupt"]=="被触碰", "direct drag interruption")
        check(p.m(125)==0 and p.m(127)==0 and not p.m(126,1), "Stale resource lock during drag")
        time.sleep(.18)
    finally:
        z.mouse(0x202, target)
    released = read_until(live, lambda s:any(m[1]=="被拎起" for m in s["actors"][1]["memory"]),
                          "drag event memory")
    log("PASS direct window drag cancelled action, released prop and created zy memory")
    wait(lambda: p.m(126) or p.m(126,1), "autonomous recovery with stopwatch", 12)
    check(p.m(109)==1, "Stopwatch stopped during recovery")
    p.cmd(duo.FOCUS_25)
    quiet = read_until(live, lambda s:s["focus"] and s["interrupt"]=="专注优先", "focus preemption")
    before = p.m(110)
    for _ in range(12):
        time.sleep(.11)
        check(not (p.m(126) or p.m(126,1) or p.m(125) or p.m(127)), "Activity leaked into focus")
    check(p.m(110)>before and p.m(31)==1, "Independent clock stopped")
    p.cmd(duo.CANCEL_TIMER)
    wait(lambda: p.m(126) or p.m(126,1), "autonomous recovery after focus", 12)
    restored = read_until(live, lambda s:not s["focus"], "focus end")
    z.cmd(134)
    wait(lambda: not p.m(109) and not p.m(111), "end stopwatch")
    log("PASS focus preemption and quiet period, independent elapsed time, autonomous recovery")
    return dict(objectId=token-1, interrupted=held["interrupt"], dragTime=released["time"],
                focusTime=quiet["time"], recoveryTime=restored["time"])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--seconds", type=int, default=60)
    args = parser.parse_args()
    check(args.seconds >= 30, "Need at least 30 seconds for autonomous activity")
    os.environ["PRUNE_OFFSCREEN"]="1"
    check(win.set_dpi(-4), "Per-monitor DPI")
    OUTPUT.mkdir(exist_ok=True, parents=True)
    p = Native()
    result = dict(started=datetime.now().astimezone().isoformat(timespec="seconds"),
                  mode="--verify-life, DWM cloaked, no injected global input",
                  sampleWindow="Autonomous play only, 1 Hz process counters. Scripted tasks after sampling.")
    try:
        p.ready()
        z = duo.reset(p)
        p.m(1)
        result.update(dpi=win.get_dpi(p.hwnd), softwareRenderer=bool(p.m(17)),
                      sizeDIP=[p.m(12),z.m(12)], sizesPx=[p.m(7),z.m(7)])
        with closing(observer.Live()) as live:
            check(live.pid == p.proc.pid, "Observer not attached to owned verification instance")
            log("PASS --verify-life and isolated observer subscription")
            result["measurement"] = sample(p,z,live,args.seconds)
            result["interaction"] = interaction(p,live)
    finally:
        p.close()
        link = observer.open_map(4, False, rf"Local\Prune.Life.Frame.{p.proc.pid}")
        if link:
            observer.release(link)
        clean = p.proc.returncode==0 and not link and not win.find(win.CLASS,win.TITLE) and not win.find(win.CLASS,duo.ZY)
        result.update(exitCode=p.proc.returncode, cleanShutdown=clean, passed=clean and "interaction" in result)
        if clean:
            log("PASS normal exit, both verification windows and shared memory removed")
        (OUTPUT/"runtime.json").write_text(json.dumps(result, indent=2, ensure_ascii=False)+"\n", encoding="utf-8")
        (OUTPUT/"runtime.log").write_text("\n".join(LOG)+"\n", encoding="utf-8")
        check(clean,"Shutdown left a verification window or observer mapping")


if __name__ == "__main__":
    main()

