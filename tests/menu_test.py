"""Exercise Prune's right-click menu and minute editor in a fresh --verify PID.

Run from Prune with python -B tests/menu_test.py. All keyboard and mouse
messages go directly to that PID. Pixels are read from the same instance's
submitted-frame mappings. No desktop or cursor access.
"""
import ctypes as C
from ctypes import wintypes as W
import sys
import time
from PIL import Image

sys.dont_write_bytecode = True
import windows_test as win
from windows_test import Pet, check, packed, passed, wait
from duo_test import Companion, CANCEL_TIMER
sys.path.insert(0, str(win.ROOT / "tools"))
from record_bean import Surface

OUT = win.ROOT / "verification" / "bean"
CHAR, KEY, RIGHT_UP = 0x102, 0x100, 0x205
RETURN, ESC, BACK, UP, DOWN = 13, 27, 8, 38, 40
OPTIONS_HEIGHT = 356
OPTIONS_SIZE_Y = 198.5
OPTIONS_LOGIN_Y = 229.5
OPTIONS_TERRAIN_Y = 260.5
client_rect = win.api("GetClientRect", W.BOOL, W.HWND, C.POINTER(W.RECT))
gdi32 = C.WinDLL("gdi32", use_last_error=True)


def gdi(name, result, *args):
    fn = getattr(gdi32, name)
    fn.argtypes, fn.restype = args, result
    return fn


class BitmapInfoHeader(C.Structure):
    _fields_ = [
        ("size", W.DWORD), ("width", W.LONG), ("height", W.LONG),
        ("planes", W.WORD), ("bpp", W.WORD), ("compression", W.DWORD),
        ("bytes", W.DWORD), ("dx", W.LONG), ("dy", W.LONG),
        ("used", W.DWORD), ("important", W.DWORD)]


create_dc = gdi("CreateCompatibleDC", W.HDC, W.HDC)
create_dib = gdi("CreateDIBSection", W.HANDLE, W.HDC, C.POINTER(BitmapInfoHeader),
                 W.UINT, C.POINTER(C.c_void_p), W.HANDLE, W.DWORD)
select = gdi("SelectObject", W.HANDLE, W.HDC, W.HANDLE)
delete_object = gdi("DeleteObject", W.BOOL, W.HANDLE)
delete_dc = gdi("DeleteDC", W.BOOL, W.HDC)
flush = gdi("GdiFlush", W.BOOL)


class Menu(Pet):
    """Address only the menu belonging to our already running test instance."""
    def __init__(self, actor, *, wait_open=True):
        self.proc = actor.proc
        self.actor = actor
        check(not actor.m(18), "Previous menu still open")
        x, y = actor.pos()
        r = actor.bounds()
        # Opening the menu enters the app's modal loop. Never wait on this WM.
        actor.post(actor.hwnd, RIGHT_UP, 0, packed(x-r.left, y-r.top))
        self.hwnd = wait(actor.menu_window, "visible Prune.Menu", 4)
        if wait_open:
            self.settled()
        check(actor.m(18), "Missing modal menu state")

    def settled(self):
        wait(lambda: not self.send(0x8000 + 90), "popup at its final bounds and opacity")
        return self

    def size(self):
        r = W.RECT()
        check(self.owned(self.hwnd) and client_rect(self.hwnd, C.byref(r)),
              "Lost owned menu client")
        return r.right, r.bottom

    def chars(self, value):
        for c in str(value):
            self.send(CHAR, ord(c), 1)
        return self

    def key(self, code):
        self.send(KEY, code, 1)
        return self

    def click_at(self, x, y):
        scale = self.size()[0]/228
        xy = packed(round(x*scale), round(y*scale))
        self.send(0x200, 0, xy)
        self.send(0x201, 1, xy)
        self.send(0x202, 0, xy)

    def dismissed(self):
        wait(lambda: not self.actor.m(18) and not self.actor.menu_window(),
             "test popup dismissal")
        time.sleep(.08)

    def read_pixels(self):
        w, h = self.size()
        check(96 < w <= 2048 and 100 < h <= 4096, f"Unexpected menu dimensions {w}x{h}")
        from world_capture import NestSurface
        surface = NestSurface(self.actor, "Menu")
        try:
            check(surface.hwnd == self.hwnd, "Mismatched menu HWND")
            frame = surface.capture()
            check(frame and (frame.width, frame.height) == (w,h), "Missing submitted menu frame")
            return frame.image().convert("RGB")
        finally:
            surface.close()

    def screenshot(self, name):
        self.settled()
        # Retry until both the title and menu rows contain real drawn detail.
        zy = isinstance(self.actor, Companion)
        panel = (255, 232, 236) if zy else (42, 35, 48)
        for _ in range(6):
            time.sleep(.035)
            image = self.read_pixels()
            w, h = image.size
            stats = []
            for bounds in ((40, 4, 196, 39), (16, 48, 210, 146)):
                box = tuple(round(n*w/228) for n in bounds)
                histogram = image.crop(box).convert("L").histogram()
                stats.append((sum(histogram[:95]),sum(histogram[155:]),sum(n>0 for n in histogram)))
            # Demand a genuine foreground and background in both samples,
            # swapping their luminance roles for the light pink menu.
            enough = all((light>200 and dark>30) if zy else (dark>200 and light>30)
                         for dark,light,_ in stats)
            if enough and stats[1][2]>20 and image.getpixel((round(4*w/228), h//2)) == panel:
                break
        else:
            raise AssertionError(f"Incorrect palette or missing title or rows in {name}: {stats}")
        OUT.mkdir(parents=True, exist_ok=True)
        image.save(OUT / name)
        passed(f"Prune.Menu {name} {w}x{h}, non-empty title and content")
        return image


def upright_logo(image):
    # Measure both cream eyes on the actual painted logo, in logical pixels.
    scale = image.width / 228
    centers = []
    for left, right in ((16, 23), (23, 30)):
        eyes = [y for y in range(round(15*scale), round(26*scale))
                for x in range(round(left*scale), round(right*scale))
                if image.getpixel((x, y))[1] > 175]
        check(eyes, "Missing Prune logo eye")
        centers.append(sum(eyes) / len(eyes) / scale)
    check(abs(centers[0]-centers[1]) < .6, f"Prune logo still tilted: {centers}")
    passed("Both eyes level on the Prune menu icon")


def live_animation(p, zy):
    # Use a gesture that changes both bodies. Disable the green ball so a
    # moving satellite alone cannot pass a frozen character through the test.
    if p.m(20):
        p.cmd(win.BALL)
    start = (p.m(0), zy.m(0))
    check(p.m(50) == 1, "Missing verification frame mappings")
    wait(lambda: p.m(0)>start[0]+1 and zy.m(0)>start[1]+1, "both submitted frames")
    surfaces = []
    try:
        for name, actor in (("Body", p), ("Zy", zy)):
            surfaces.append(Surface(p, name, actor.hwnd))

        def sample():
            result = []
            for source in surfaces:
                frame = source.capture()
                check(frame and any(frame.data[3::4]), f"Empty {source.channel} frame")
                result.append(frame.data)
            return result

        for actor in (p, zy):
            p.cmd(130)  # Mirror, starting from a neutral pose.
            wait(lambda: p.m(28)==9 and p.m(73)==1, "mirror gesture")
            menu = Menu(actor)
            if actor is zy:
                size = menu.size()
                menu.chars("d")
                check(menu.size()==size,"Removed shortcut changed menu pages")
            frames = [sample()]
            # Leave the message queue alone. Backend probes or synthetic
            # mouse moves must not be required for the next frame to appear.
            for _ in range(11):
                time.sleep(.085)
                frames.append(sample())
            check(p.m(18) and p.menu_window()==menu.hwnd, "Animation dismissed the popup")
            for source, series in zip(surfaces, zip(*frames)):
                changed = sum(abs(a-b)>20 for a,b in zip(series[0][3::4],series[-1][3::4]))
                check(len(set(series))>=4 and changed>=6,
                      f"{source.channel} failed to animate behind the menu ({changed} pixels)")
            menu.key(ESC).dismissed()
            passed(f"Both bodies changed while the {'zy' if actor is zy else 'Prune'} menu stayed open")

        p.cmd(win.PAUSE)
        check(p.m(6)&8, "Manual pause not set")
        menu = Menu(p)
        pixels = sample()
        time.sleep(.35)
        check(sample()==pixels and p.m(18) and p.m(6)&8, "Opening a menu resumed a manual pause")
        menu.key(ESC).dismissed()
        p.cmd(win.PAUSE)
        passed("Manual pause preserved both pet surfaces throughout the popup")
    finally:
        for source in surfaces:
            source.close()
    p.cmd(win.RESET)
    p.m(1)


def expiry_in_editor(p):
    p.cmd(122)  # Finish a rest with the custom editor open.
    menu = Menu(p).chars("tc37")
    height = menu.settled().size()[1]
    p.m(46, 1)
    wait(lambda: p.m(31)==3 and menu.size()[1]<height, "expired timer and refreshed rows")
    menu.key(RETURN).dismissed()
    check(p.m(31)==1 and p.m(53)==37 and not p.m(52), "Timer expiry lost edited minutes")
    p.cmd(CANCEL_TIMER)
    passed("Rest ended with the editor open, obsolete controls removed and input preserved")


def custom(p, minutes, *, key=None, expected=None):
    menu = Menu(p).chars("tc").chars(minutes)
    if key is not None:
        menu.key(key)
    menu.key(RETURN).dismissed()
    target = minutes if expected is None else expected
    wait(lambda: p.m(31)==1, "custom focus countdown")
    left = p.m(30)
    check(target*60-2 <= left <= target*60, f"Wrong custom timer: {left}s for {target}min")
    check(not p.m(52), "Custom focus misclassified as a rest")
    check(p.m(53)==target, "Last accepted custom minutes inconsistent")
    passed(f"Entered {minutes} min, key={key}, active focus {target} min, {left}s left")
    p.cmd(CANCEL_TIMER)
    wait(lambda:not p.m(31), "custom timer cancellation")


def rejected(p, value):
    previous = p.m(53)
    menu = Menu(p).chars("tc")
    if value:
        menu.chars(value)
    else:
        menu.key(BACK)  # Delete the selected default.
    menu.key(RETURN)
    time.sleep(.07)
    check(p.m(18) and p.menu_window()==menu.hwnd, f"Invalid value closed the menu: {value!r}")
    check(not p.m(31) and p.m(53)==previous, f"Invalid value changed timer: {value!r}")
    menu.key(ESC).dismissed()
    passed(f"Invalid entry {value!r} left timer unchanged and editor open")


def pages(p, zy):
    menu = Menu(p)
    upright_logo(menu.screenshot("menu.png"))
    menu.chars("t")
    menu.screenshot("timer-menu.png")
    menu.click_at(94, 126)  # Third row is the built-in five-minute rest.
    menu.dismissed()
    check(p.m(31)==1 and p.m(52)==1 and 298<=p.m(30)<=300,
          "Built-in five-minute rest was not a rest")
    p.cmd(CANCEL_TIMER)
    passed("The preset starts a five-minute break")
    menu = Menu(zy)
    before = menu.size()
    menu.chars("z")
    check(menu.size()==before, "Retired expression shortcut opened a page")
    menu.key(ESC).dismissed()
    passed("zy menu leaves all pet actions hidden")


def main():
    check(win.set_dpi(-4), "Test process PerMonitorV2")
    p = Pet()
    try:
        p.ready()
        p.cmd(win.RESET)
        p.m(1)
        zy = Companion(p)
        live_animation(p, zy)
        pages(p, zy)
        expiry_in_editor(p)
        for minutes in (1, 5, 37, 120, 720):
            custom(p, minutes)
        custom(p, 1, key=DOWN, expected=1)
        custom(p, 720, key=UP, expected=720)
        custom(p, 36, key=UP, expected=37)
        custom(p, 38, key=DOWN, expected=37)
        for value in ("0", "721", "", "abc"):
            rejected(p, value)

        previous = p.m(53)
        menu = Menu(p).chars("tc64")
        menu.key(ESC).dismissed()
        check(not p.m(31) and p.m(53)==previous, "Escape committed an unconfirmed entry")
        menu = Menu(p).chars("tc64")
        menu.click_at(53, 250)
        menu.dismissed()
        check(not p.m(31) and p.m(53)==previous, "Cancel committed an unconfirmed entry")
        passed("Escape and Cancel both preserved the last accepted duration")

        menu = Menu(p)
        menu.click_at(104, 64)  # Focus and rest
        menu.click_at(112, 203)
        menu.chars("36")
        menu.click_at(194, 205)
        menu.screenshot("custom-37.png")
        menu.click_at(153, 250)
        menu.dismissed()
        wait(lambda:p.m(31)==1 and p.m(53)==37, "start via plus button and start click")
        check(2217<=p.m(30)<=2220 and not p.m(52), "Wrong focus via Start click")
        p.close(reset=False)
        p = Pet()
        p.ready()
        check(p.m(53)==37 and not p.m(31), "Restart should keep the value, not the timer")
        passed("Mouse navigation, field, plus and Start. Restart retained 37 min, with no active session.")
    finally:
        try:
            if p.owned(p.hwnd):
                hwnd = p.menu_window()
                if hwnd:
                    p.post(hwnd, KEY, ESC, 1)
                    wait(lambda:not p.m(18), "menu cleanup")
        finally:
            p.close()


if __name__ == "__main__":
    main()
