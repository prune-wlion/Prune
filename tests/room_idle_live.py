"""Check independently paced layers in an isolated, offscreen room."""
import os
import time
import statistics
from world_pacing_test import WorldSession, check, settle, front, wait, win, generation
from record_bean import position, DOWN, MOVE, UP


def probe():
    os.environ['PRUNE_WORLD_TEST_SLOT'] = str(time.time_ns() % 4000000000 + 1)
    with WorldSession() as s:
        p, z = s.pet, s.zy
        if p.m(26):
            p.cmd(112)
        p.m(171, 4)
        p.m(172, 12)
        s.open()
        settle(s, 2)
        front(s)
        view = win.monitors()[0]
        x = view.left + (view.right-view.left)//3
        h, k = p.m(7), z.m(7)
        position(p, x, s.floor-1)
        position(z, x + 3*h, s.floor-1)
        wait(lambda: p.m(21) and z.m(21), 'on floor')
        p.m(1)
        time.sleep(2)

        def state():
            return time.perf_counter(), p.m(0), z.m(0), generation(s)//2

        def rate(before):
            after = state()
            return [round((after[i]-before[i])/(after[0]-before[0]), 1) for i in (1, 2, 3)]

        start = state()
        time.sleep(7)
        idle = rate(start)
        print('Hz prune/zy/room, resting', idle, flush=True)
        check(min(idle)>12, 'resting layer stalled')
        if idle[2]>50:
            check(min(idle[:2])<.93*idle[2], 'room drove both desktop layers at full speed')
        latencies = []
        for i in range(4):
            p.m(1)
            time.sleep(.48)
            xx, y = p.pos()
            here = (xx+round(.604*h+.666*k), y-round(.13*h))
            z.mouse(DOWN, z.pos())
            try:
                z.mouse(MOVE, here)
                wait(lambda: 0 < p.m(407) < 500, 'gesture arming')
                start = state()
                marks = []
                while time.perf_counter()-start[0] < 1.03:
                    a = state()
                    if not marks or a[2]!=marks[-1][2]:
                        marks.append(a)
                    time.sleep(.004)
                active = rate(start)
                gaps = sorted((b[0]-a[0])*1000 for a,b in zip(marks, marks[1:]))
                check(len(gaps)>10, 'too few motion frames')
                p95 = gaps[int(.95*(len(gaps)-1))]
                latencies.append(p95)
                print('Hz during tap', active, 'p95 observation gap ms', round(p95,1), flush=True)
                check(min(active[:2]) >= active[2]*.85, 'throttled an active gesture')
                check(p.m(407)>900, 'gesture cut short')
                z.mouse(MOVE, (x+3*h, y))
                wait(lambda: p.m(407)==0, 'withdrawal')
            finally:
                z.mouse(UP, z.pos())
            position(z, x+3*h, s.floor-1)
            wait(lambda: z.m(21), 'settled again')
        print('PASS median p95 observation gap ms', round(statistics.median(latencies),1))


if __name__ == '__main__':
    probe()
