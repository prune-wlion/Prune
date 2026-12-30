"""Real-time verification of the live menu, ball exchange, jump and nap cycle."""
import time

import record_bean as rb
from record_bean import Session, check, wait, win, duo
from menu_test import Menu


class Take(Session):
    menu = None

    def sample(self, caption=""):
        shot = super().sample(caption)
        if self.menu:
            bounds = self.menu.bounds()
            image = self.menu.read_pixels().convert("RGBA")
            shot.layers.append(rb.Layer("Menu", 1, bounds.left, bounds.top, image))
        return shot

    def chapters(self):
        p, z = self.pet, self.zy
        if not p.m(26):
            p.cmd(duo.AUTO)
        count = p.m(36)
        p.cmd(duo.PASS_BALL)
        self.take("接绿点", 11, complete=lambda: p.m(28) != 6)
        check(p.m(36)-count == 4 and not p.m(39), "Four handoffs and return to orbit")
        self.take("接绿点", .55)
        yield self.samples
        self.samples.clear()

        # Trigger a small, in-place gesture immediately before the real menu.
        p.cmd(504)
        self.menu = Menu(z)
        try:
            first = (p.m(0), z.m(0))
            self.take("右键菜单打开时", 3.1)
            check(p.m(18) and p.m(0)>first[0]+20 and z.m(0)>first[1]+20, "menu stalled")
            print("PASS live menu, submitted frames", p.m(0)-first[0], z.m(0)-first[1], flush=True)
        finally:
            self.menu.key(27).dismissed()
            self.menu = None
        yield self.samples
        self.samples.clear()

        self.take("弹一弹", .36)
        x, y = p.pos()
        p.cmd(win.BOUNCE)
        heights, distances = [], []
        def track(_):
            xx, yy = p.pos()
            heights.append(y-yy)
            distances.append(abs(xx-x))
        self.take("弹一弹", 9, each=track, complete=lambda: p.m(21) and not (p.m(6)&128))
        check(max(heights)>0 and max(distances)>0, "Missing jump")
        print("PASS jump peak",max(heights),"px, maximum travel",max(distances),"px",flush=True)
        self.take("弹一弹", .5)
        yield self.samples
        self.samples.clear()

        p.cmd(duo.RECALL)
        wait(lambda: p.m(28)==0 and p.m(21) and z.m(21), "settle before sleeping", 12)
        games = p.m(32)
        p.cmd(duo.SLEEP)
        check(p.m(5)==7 and z.m(5)==7, "Nap did not start")
        # No requestSoon, clock changes or simulated clicks after bedtime.
        check(p.m(76,1), "Enable production scheduler on the isolated instance")
        t0 = time.perf_counter()
        self.take("一起睡觉", 3.25)
        yield self.samples
        self.samples.clear()
        time.sleep(max(0, t0+22-time.perf_counter()))
        times = {}
        def waking(_):
            for key, pet in (("Prune",p),("zy",z)):
                if pet.m(5)==8 and key not in times:
                    times[key]=time.perf_counter()-t0
                    print("WAKE",key,round(times[key],2),"s",flush=True)
        self.take("入睡 22 秒后，等待自然醒来", 29, each=waking, complete=lambda: p.m(32)>games)
        elapsed=time.perf_counter()-t0
        check(len(times)==2 and 24<min(times.values())<max(times.values())<41, "Missed a natural wake")
        check(2.9<elapsed-max(times.values())<6.6 and p.m(28) not in (0,3), "Game did not resume")
        print("PASS spontaneous scene",p.m(28),"at",round(elapsed,2),"s",flush=True)
        self.take("醒来后自己玩", 32, complete=lambda: p.m(28)==0)
        self.take("醒来后自己玩", .45)
        yield self.samples


def main():
    check(win.set_dpi(-4), "DPI")
    rb.OUT = rb.ROOT / "verification" / "daily"
    session=Take()
    try:
        session.setup(False, effects=True, limit=140)
        rb.encode("cycle",session,groups=session.chapters())
    finally:
        session.close()


if __name__ == "__main__":
    main()
