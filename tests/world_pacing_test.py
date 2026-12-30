"""Resource regression in an isolated child. No desktop pixels or global input."""
import os
import sys
import time
import psutil

sys.dont_write_bytecode = True
from world_gui_test import GRIP, WorldSession, check, check_grip, front, inside, settle, wait, win


def generation(s):
    def stable():
        first = s.nest.read_header()[0]
        if first > 0 and not first & 1 and s.nest.read_header()[0] == first:
            return first
    return wait(stable, "stable publication generation")


def sample(s, proc, label, duration):
    requested = s.pet.m(196)
    start = time.perf_counter()
    cpu = sum(proc.cpu_times()[:2])
    old = generation(s)
    mem, handles = [], []
    while time.perf_counter()-start < duration:
        time.sleep(.25)
        mem.append(proc.memory_info().private/1048576)
        handles.append(proc.num_handles())
    count = (generation(s)-old)//2
    dt = time.perf_counter()-start
    pct = 100*(sum(proc.cpu_times()[:2])-cpu)/dt/(psutil.cpu_count() or 1)
    print(f"{label:14s} {dt:.2f}s hostCPU {pct:.3f}% private {min(mem):.1f}-{max(mem):.1f} MiB "
          f"handles {min(handles)}-{max(handles)} submissions/s {count/dt:.1f} target {requested}", flush=True)
    return count/dt


def probe():
    os.environ["PRUNE_WORLD_TEST_SLOT"] = str(time.time_ns() % 4000000000 + 1)
    with WorldSession() as s:
        p, z = s.pet, s.zy
        proc = psutil.Process(p.proc.pid)
        print("DPI", win.get_dpi(s.hwnd), "logical processors", psutil.cpu_count())
        if p.m(26):
            p.cmd(112)
        p.m(171, 0)
        p.m(172, 12)
        s.collapse()
        fixed = settle(s, 0)
        grip = s.grab()
        check_grip(grip)
        sample(s, proc, "desktop", 4)
        s.open()
        check(settle(s, 2) == fixed, "Opening altered the crop height or Y")
        front(s)
        opened = s.grab()
        check(abs(opened.width-opened.height) <= 1 and abs(grip.width-GRIP*opened.width/432) <= 1,
              f"Expected square room and 12 DIP vine at default size, got {opened.size} and {grip.size}")
        sample(s, proc, "room empty", 4)
        nap_start = time.perf_counter()
        z.cmd(606)  # Only zy sleeps here. The joint nap can choose a shared sofa.
        wait(lambda: z.m(107) == 2, "cap begins", 4)
        inside(s, p, p.m(189, 3), 400)
        wait(lambda: not p.m(194) and not p.m(195), "indoor motor idle")
        check(z.m(5) == 7 and z.m(107) == 2, "keep outdoor bedding")
        sample(s, proc, "one indoor", 5)
        s.collapse()
        check(settle(s, 0) == fixed, "Collapse moved the entrance")
        check_grip(s.grab())
        room_count=p.m(225)
        check(7<=sample(s,proc,"one closed",6)<=22,"Unexpected rate for independent vine")
        check(p.m(225)==room_count,"Hidden house was submitted")
        print("PASS one closed, vine motion, 0 hidden room renders")
        # Mind::napSeconds plans up to 70 s. Count from the start of the nap.
        wait(lambda: z.m(5) != 7, "independent wake", max(1, 75-(time.perf_counter()-nap_start)))
        print("PASS outdoor sleep and autonomous wake while Prune is in the room", flush=True)
        time.sleep(1.6)
        for _ in range(3):
            x, y = z.pos()
            z.mouse(0x201, (x, y-6))
            z.mouse(0x202, (x, y-6))
            time.sleep(.13)
        check(80 <= z.m(102) <= 85, "solo gesture starts")
        print("outdoor triple click gesture", z.m(102), flush=True)
        wait(lambda: z.m(102) < 0, "gesture released", 6)
        s.open()
        front(s)
        inside(s, z, p.m(189, 0), 142)
        check(z.m(194) == 0 and p.m(198) == 3, "Both indoor desktop motors should be idle")
        p.m(171, 4)
        check(sample(s, proc, "snow two", 7) > 1, "Visible weather has stalled")
        p.cmd(win.PAUSE)
        time.sleep(.45)
        check(not p.m(195) and not p.m(196), "No active animation budget when paused")
        frozen = s.grab().tobytes()
        sample(s, proc, "paused", 3)
        check(s.grab().tobytes() == frozen, "Paused resident or weather pixels changed")
        p.cmd(win.PAUSE)
        wait(lambda: p.m(196) > 0 and s.grab().tobytes() != frozen, "weather resumed", 4)
        s.collapse()
        check(settle(s, 0) == fixed, "Closed entrance geometry after resume")
        check_grip(s.grab())
        room_count=p.m(225)
        check(7<=sample(s,proc,"closed two",10)<=22,"Unexpected rate for independent vine")
        check(p.m(225)==room_count,"Hidden house was submitted")
        print("PASS closed two, vine motion, 0 hidden room renders")
        check(p.m(163) == z.m(163) == 3, "Resident continuity")
        print("PASS independent clock, stationary handoff, paused pixels, resume, closed-view throttling")


if __name__ == "__main__":
    probe()
