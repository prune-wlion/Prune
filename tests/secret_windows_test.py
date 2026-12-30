"""Exercise the transient window at 64 DIP, with zy on the left.
Test instance only. Uses the same published surfaces as the foreground recorder.
"""
import sys
import time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from record_bean import win, check, wait, Session, position, duo
from numpy import asarray


def pink_pixels(layer):
    r, g, b, a = asarray(layer.image, dtype="int16").transpose(2, 0, 1)
    return (a > 48) & (r > g+18) & (r > b+12)


def ink_pixels(layer, orb, ms):
    """Read the Effect foreground alone, before compositing it over either pet."""
    if layer is None:
        return (), (), False
    check(not pink_pixels(layer).any(), f"extra pink geometry on Effect at {ms} ms")
    r, g, b, a = asarray(layer.image, dtype="int16").transpose(2, 0, 1)
    green = ((g > r+12) & (a > 190)).any()
    check(orb or not green, f"green ball leaked into disabled variant at {ms} ms")
    y, x = ((r < 71) & (g < 71) & (b < 71) & (a > 190)).nonzero()
    return x+layer.x, y+layer.y, green


def lobe_distance(zy, center, floor, h, mx, my):
    """Distance in screen pixels from dark ink to the lower, Prune-facing lobe."""
    check(zy and zy.source == "Zy", "missing native zy foreground")
    pink = pink_pixels(zy)
    # In this mirrored arrangement zy stands on the left. Ignore its cheek,
    # far side and eyes even if another part of zy leans towards the mark.
    pink[:, :max(0, round(center+.30*h-zy.x))] = False
    pink[:max(0, round(floor-.40*h-zy.y)), :] = False
    check(pink.any(), "no pink coverage on zy's near lower lobe")
    x, y = mx-zy.x, my-zy.y
    inside = (x >= 0) & (y >= 0) & (x < pink.shape[1]) & (y < pink.shape[0])
    if pink[y[inside], x[inside]].any():
        return 0.
    # Outside the silhouette the closest pixel is on its boundary. Only
    # compare that contour to the ink to keep high-DPI captures inexpensive.
    pink[1:-1, 1:-1] &= ~(pink[:-2, 1:-1] & pink[2:, 1:-1] &
                          pink[1:-1, :-2] & pink[1:-1, 2:])
    py, px = pink.nonzero()
    return float(((x[:, None]-px)**2 + (y[:, None]-py)**2).min())**.5


def exercise(s):
    p, z, fx = s.pet, s.zy, s.sources["Effect"]
    p.cmd(264)
    z.cmd(2052)
    wait(lambda: p.m(12) == 64 and p.m(21) and z.m(21), "64 DIP pair")
    h = p.m(7)
    position(z, p.m(8)-round(1.26*h), s.floor-1)
    wait(lambda: p.m(21) and z.m(21) and z.m(8) < p.m(8), "mirrored placement")
    p.m(1)
    check(not p.m(71,-1) and not p.m(71,15), "invalid secret id accepted")
    p.cmd(duo.AUTO)
    check(not p.m(26) and p.m(71,12), "disabled autonomous test")
    time.sleep(1.4)
    check(p.m(28)==0 and not fx.front(), "scene leaked through disabled setting")
    p.cmd(duo.AUTO)
    p.cmd(duo.FOCUS_25)
    for paused in (False, True):
        if paused:
            p.cmd(duo.TOGGLE_TIMER)
        check(p.m(71,12), "queue during focus")
        time.sleep(1.36)
        check(p.m(28)==0 and not fx.front(), "scene leaked through focus")
    p.cmd(duo.CANCEL_TIMER)
    win.passed("No spontaneous story with auto disabled, running timer or paused timer")

    def until(id_, ms):
        check(p.m(71,id_), "queue on verification clock")
        wait(lambda: p.m(28)==12 and p.m(73)==2 and p.m(74)>=ms, "stage 2", 7)
        layer = wait(fx.grab, "live transparent foreground")
        check(win.style(fx.hwnd,-20)&0x080800a0==0x080800a0,
              "expected layered, no-activate, tool, pointer-transparent window")
        check(layer.y >= s.floor-1.81*h and layer.y+layer.image.height <= s.floor+1,
              "effect outside floor")
        return layer

    def clean():
        wait(lambda: p.m(28)==0 and not fx.front(), "effect dismissal")
        check(not fx.grab(), "stale pixels after dismissal")

    leaf = until(5,2600)
    check(abs(leaf.x+leaf.image.width/2-z.m(8))<.10*h, "leaf placed over wrong pet")
    z.click()
    clean()
    win.passed(f"64 DIP / {h}px reversed pair, leaf aligned over zy, click dismissal and overlay styles")
    until(12,1870)
    p.cmd(win.PAUSE)
    clean()
    p.cmd(win.PAUSE)
    until(8,740)
    p.cmd(duo.FOCUS_25)
    clean()
    p.cmd(duo.CANCEL_TIMER)
    until(14,850)
    p.cmd(duo.AUTO)
    clean()
    win.passed("Pause, start focus and disable autonomous mode remove visible effects")
    for a in (z,p,z,p):
        a.click()
    wait(lambda:p.m(28)==11 and p.m(73)==2 and p.m(74)>2760, "mid-fight", 6)
    dust = wait(fx.grab, "dust")
    rgba = asarray(dust.image)
    white = ((rgba[:,:,:3].min(axis=2)>218)&(rgba[:,:,3]>190)).sum()
    check(white>.12*h*h, "no solid white dust")
    z.click()
    clean()
    win.passed(f"Reversed sparring, {white} opaque near-white pixels, click stops mid-fight")
    for n in (132,140,141,142,830):
        p.cmd(n)
    check(p.m(28)==0 and not p.m(31), "unused command started an interaction")
    win.passed("Retired command IDs inert")
    p.cmd(duo.AUTO)
    # Both endings below use zy's native lobe. A request for ball assistance
    # when the ball is disabled must fall back to the same animation.
    for request, orb in ((111, False), (11, True)):
        if bool(p.m(20)) != orb:
            p.cmd(win.BALL)
        check(p.m(20) == orb and p.m(26), "ink staging")
        check(p.m(71, request), "queue ink scene")
        wait(lambda: p.m(72) == 11 and p.m(73) == 2, "ink scene", 7)
        jet = green = cleaned = False
        wet = partial = 0
        distances = {}
        deadline = time.monotonic()+15
        while time.monotonic() < deadline:
            ms = p.m(74)
            check(p.m(72) == 11, "ink scene ended too early")
            mx, my, ball = ink_pixels(fx.grab(), orb, ms)
            green |= ball
            n = len(mx)
            if ms < 2250 and n:
                jet = True
            if 3350 <= ms <= 5000 and n > wet:
                check(abs(mx.mean()-p.m(8)) < h*.52, "mark on wrong body")
                wet = n
            if 5910 <= ms <= 7870:
                center = z.m(8)
                gap = p.m(8)-center
                check(gap == int(.89*h+.5), f"unexpected wiping gap {gap}/{h} at {ms} ms")
                if n:
                    zy = s.sources["Zy"].grab()
                    distance = lobe_distance(zy, center, s.floor, h, mx, my)
                    distances[zy.generation] = distance
                    if n < wet*.75:
                        partial = max(n, partial)
            if ms >= 8000:
                check(not n, f"{n} ink pixels persist at {ms} ms")
                cleaned = True
            if ms >= 8420:
                break
            time.sleep(.016)
        else:
            raise AssertionError("ink animation stalled")
        check(jet and green == orb, "missing ink spray or incorrect ball setting")
        check(wet > .014*h*h and partial and cleaned, "missing wet, partial or clean frame")
        near = sum(d <= .065*h for d in distances.values())
        closest = min(distances.values(), default=float("inf"))
        check(near >= 3, f"native lobe missed ink, closest {closest:.2f}px at H={h}")
        clean()
        check(abs(p.m(8)-z.m(8)-1.26*h)<2, "zy did not walk back after helping")
        win.passed(f"Mirrored ink {request}, orb={orb}, no pink on Effect, native lobe "
                   f"within .065H on {near} frames, closest {closest:.2f}px, "
                   f"wet {wet} px, partial {partial} px, clean 0 px")


if __name__=="__main__":
    check(win.set_dpi(-4), "DPI")
    s=Session()
    try:
        s.setup(False,effects=True,limit=96)
        exercise(s)
    finally:
        s.close()
