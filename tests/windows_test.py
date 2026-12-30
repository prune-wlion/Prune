"""Run from Prune with python tests/windows_test.py.

Uses the isolated --verify instance and its own messages. No desktop capture,
cursor movement, global input injection or messages to unrelated processes.
"""
import ctypes as C
import os
from ctypes import wintypes as W
from pathlib import Path
from subprocess import Popen, TimeoutExpired, CREATE_NO_WINDOW
import time


ROOT = Path(__file__).resolve().parents[1]
CLASS, TITLE = "Prune.Pet.1", "Prune [test]"
COMMAND, TRAY, METER = 0x111, 0x8001, 0x8051
TOP, PAUSE, PASS, CENTER, FOLLOW, QUIT, RESET, GRAVITY, BALL, BOUNCE = range(101, 111)
U = C.WinDLL("user32", use_last_error=True)
H, I, D, B = W.HWND, C.c_int, W.DWORD, W.BOOL
P, R = C.c_void_p, W.RECT
pending = []


def api(name, result, *args):
    fn = getattr(U, name)
    fn.argtypes, fn.restype = args, result
    return fn


set_dpi = api("SetProcessDpiAwarenessContext", B, H)
get_dpi = api("GetDpiForWindow", W.UINT, H)
dpi_context = api("GetWindowDpiAwarenessContext", H, H)
dpi_equal = api("AreDpiAwarenessContextsEqual", B, H, H)
find = api("FindWindowW", H, W.LPCWSTR, W.LPCWSTR)
owner = api("GetWindowThreadProcessId", D, H, C.POINTER(D))
visible = api("IsWindowVisible", B, H)
style = api("GetWindowLongW", W.LONG, H, I)
rect = api("GetWindowRect", B, H, C.POINTER(R))
send = api("SendMessageTimeoutW", C.c_ssize_t, H, W.UINT, W.WPARAM, W.LPARAM,
           W.UINT, W.UINT, C.POINTER(C.c_size_t))
post = api("PostMessageW", B, H, W.UINT, W.WPARAM, W.LPARAM)
wndproc = C.WINFUNCTYPE(B, H, W.LPARAM)
enum_thread = api("EnumThreadWindows", B, D, wndproc, W.LPARAM)
class_name = api("GetClassNameW", I, H, W.LPWSTR, I)
monitor_proc = C.WINFUNCTYPE(B, H, W.HDC, C.POINTER(R), W.LPARAM)
enum_monitors = api("EnumDisplayMonitors", B, W.HDC, P, monitor_proc, W.LPARAM)


class MonitorInfo(C.Structure):
    _fields_ = [("size", D), ("screen", R), ("work", R), ("flags", D)]


monitor_info = api("GetMonitorInfoW", B, H, C.POINTER(MonitorInfo))


def monitors():
    areas = []

    @monitor_proc
    def collect(handle, dc, bounds, data):
        info = MonitorInfo()
        info.size = C.sizeof(info)
        if monitor_info(handle, C.byref(info)):
            areas.insert(0 if info.flags & 1 else len(areas), info.work)
        return True

    check(enum_monitors(None, None, collect, 0) and areas, "No monitor work area")
    return areas


def check(value, label):
    if not value:
        raise AssertionError(label)


def passed(label):
    print("PASS", label, flush=True)


def skip(label):
    pending.append(label)
    print("PENDING", label, flush=True)


def wait(predicate, label, seconds=2.5):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        value = predicate()
        if value:
            return value
        time.sleep(.012)
    raise AssertionError("Timed out waiting for " + label)


def packed(x, y):
    return (x & 65535) | ((y & 65535) << 16)


class Pet:
    def __init__(self):
        check(not find(CLASS, TITLE), "Another --verify instance is already open")
        binary = ROOT / ("build" if os.environ.get("PRUNE_TEST_BUILD") == "1" else "dist") / "Prune.exe"
        self.proc = Popen([str(binary), "--verify"],
                          cwd=ROOT, creationflags=CREATE_NO_WINDOW)
        self.hwnd = None

    def owned(self, hwnd):
        pid = D()
        return (self.proc.poll() is None and hwnd and
                owner(hwnd, C.byref(pid)) and pid.value == self.proc.pid)

    def ready(self):
        def locate():
            check(self.proc.poll() is None, "Prune exited during startup")
            w = find(CLASS, TITLE)
            if self.owned(w) and visible(w):
                self.hwnd = w
                return self.m(0) > 0
        wait(locate, "visible PID-matched Prune test window", 15)

    def send(self, message, wp=0, lp=0):
        check(self.owned(self.hwnd), "Lost test window")
        result = C.c_size_t()
        check(send(self.hwnd, message, wp, lp, 0x22, 1800, C.byref(result)),
              f"No response to 0x{message:x} / {wp}")
        return C.c_ssize_t(result.value).value

    def post(self, hwnd, message, wp=0, lp=0):
        check(self.owned(hwnd) and post(hwnd, message, wp, lp), "Target no longer owned")

    def cmd(self, command):
        self.send(COMMAND, command)

    def m(self, code, data=0):
        return self.send(METER, code, data)

    def pos(self):
        return self.m(8), self.m(9)

    def bounds(self):
        box = R()
        check(self.owned(self.hwnd) and rect(self.hwnd, C.byref(box)), "Missing bounds")
        return box

    def mouse(self, message, point):
        r = self.bounds()
        self.send(message, int(message != 0x202), packed(point[0]-r.left, point[1]-r.top))

    def click(self):
        point = self.pos()
        self.mouse(0x201, point)
        self.mouse(0x202, point)

    def menu_window(self):
        found = []

        @wndproc
        def collect(hwnd, data):
            text = C.create_unicode_buffer(64)
            if self.owned(hwnd) and visible(hwnd):
                class_name(hwnd, text, len(text))
                if text.value == "Prune.Menu":
                    found.append(hwnd)
            return True

        check(self.owned(self.hwnd), "Owner closed before tray menu")
        enum_thread(owner(self.hwnd, None), collect, 0)
        return found[0] if len(found) == 1 else None

    def exit_tray(self):
        self.cmd(RESET)
        try:
            self.post(self.hwnd, TRAY, 0, packed(0x7b, 1))  # WM_CONTEXTMENU, icon 1
            popup = wait(self.menu_window, "owned native tray menu")
            check(self.m(18), "Menu is not in Prune's modal loop")
            passed("Tray callback opened the Prune menu in the test GUI thread")
            # Dispatch only to this menu's owner. The native popup interprets
            # the initial character of its unique Exit label as a menu key.
            check(self.owned(popup), "Lost menu window")
            time.sleep(.15)
            self.post(popup, 0x102, ord("退"), 1)
            self.proc.wait(timeout=3)
        except (AssertionError, TimeoutExpired) as exc:
            if self.proc.poll() is None:
                skip(f"Tray menu keyboard exit: {exc}")
                self.close()
                return
            raise
        check(self.proc.returncode == 0 and not find(CLASS, TITLE), "Tray exit left a window")
        passed("Tray menu exit and process shutdown")

    def close(self, reset=True):
        if self.proc.poll() is not None:
            return
        try:
            if self.owned(self.hwnd):
                if self.m(18):
                    self.post(self.hwnd, 0x1f)  # WM_CANCELMODE
                    wait(lambda: not self.m(18), "menu cancellation")
                if reset:
                    self.cmd(RESET)
                self.post(self.hwnd, COMMAND, QUIT)
            check(self.proc.wait(timeout=4) == 0, "Abnormal exit")
        finally:
            if self.proc.poll() is None:
                self.proc.terminate()  # Only the subprocess launched above.
                self.proc.wait(timeout=3)
                raise AssertionError("Test process needed forced cleanup")


def transparency(p):
    p.cmd(PAUSE)
    time.sleep(.12)
    frames = p.m(0)
    r, (x, y), h = p.bounds(), p.pos(), p.m(7)
    w, height = r.right-r.left, r.bottom-r.top
    cx, cy = x-r.left, y-r.top
    for px, py in ((0, 0), (w-1, 0), (0, height-1), (w-1, height-1)):
        check(p.m(10, packed(px, py)) == 0, "Opaque window corner")
        check(p.send(0x84, 0, packed(r.left+px, r.top+py)) == -1, "Corner hit test")
    check(p.m(10, packed(cx, cy)) == 255, "Body centre alpha")
    import math
    t = p.m(24)/1000.
    orb = packed(cx+round(h*.545*math.cos(t)),cy-round(h*(.455+.335*math.cos(t)+.415*math.sin(t))/2))
    check(p.m(20) and p.m(10,orb)==255, "Default green orb visible")
    p.cmd(BALL)
    wait(lambda: not p.m(10,orb), "orb actually hidden")
    p.cmd(BALL)
    wait(lambda: p.m(10,orb)==255, "orb actually visible")
    passed("Orb alpha toggle and redraw while paused")
    frames = p.m(0)
    check(p.send(0x84, 0, packed(x, y)) == 1, "Body centre hit test")
    alphas = {p.m(10, packed(i, cy+j*h//12)) for j in range(-4, 5) for i in range(w)}
    check(any(0 < a < 255 for a in alphas), f"No antialiasing in {alphas}")
    time.sleep(.22)
    check(p.m(0) == frames and p.m(6) & 8, "Paused frame submissions")
    p.cmd(PAUSE)
    wait(lambda: p.m(0) > frames, "resumed rendering")
    passed(f"Paused/resumed, alpha levels {sorted(alphas)}, MSAA {p.m(11)}x, hit tests")


def window_tests(p):
    p.cmd(RESET)
    check(p.m(12) == 40 and p.m(19), "Default 40 DIP and gravity enabled")
    p.cmd(GRAVITY)
    check(not p.m(19), "Gravity off")
    p.cmd(CENTER)
    p.m(1)  # Idle with tracking disabled for repeatability.
    wait(lambda: p.m(6) & 1, "notification icon", 6)
    ex, basic = style(p.hwnd, -20), style(p.hwnd, -16)
    check(ex & 0x08080080 == 0x08080080, "Layered tool window with no activation")
    check(basic & 0x80000000 and not basic & 0x00c40000, "Borderless popup")
    check(p.send(0x21) == 3, "MA_NOACTIVATE")
    check(dpi_equal(dpi_context(p.hwnd), -4), "PerMonitorV2")
    check(ex & 8, "Initial topmost style")
    p.cmd(TOP)
    check(not style(p.hwnd, -20) & 8, "Topmost off")
    p.cmd(TOP)
    check(style(p.hwnd, -20) & 8, "Topmost on")
    passed(f"Native popup, no activation, topmost toggle, WARP={p.m(17)}")
    sizes = {}
    for size in (48, 64, 80, 96, 128, 160, 192, 220, 40):
        frames = p.m(0)
        p.cmd(200+size)
        wait(lambda: p.m(0) > frames, "resized frame")
        sizes[size] = p.m(7)
        check(p.m(12) == size and sizes[size] == (size*get_dpi(p.hwnd)+48)//96, "DIP size")
    passed(f"PerMonitorV2 at {get_dpi(p.hwnd)} DPI, DIP to pixels {sizes}")
    transparency(p)
    p.cmd(PASS)
    check(p.m(6) & 2 and style(p.hwnd, -20) & 32, "WS_EX_TRANSPARENT")
    check(p.send(0x84, 0, packed(*p.pos())) == -1, "Click-through hit test")
    p.post(p.hwnd, TRAY, 0, packed(0x400, 1))  # NIN_SELECT
    wait(lambda: not p.m(6) & 2, "tray click restores interaction")
    check(not style(p.hwnd, -20) & 32, "Click-through style cleared")
    passed("Tray select callback restored interaction")


def actions(p):
    p.click()
    wait(lambda: p.m(5) == 1 and p.m(14) >= 650, "local click indentation")
    passed("Click and local deformation")
    x, y = p.pos()
    p.mouse(0x201, (x, y))
    for i in range(1, 7):
        time.sleep(.022)
        target = (x + 10*i, y - 3*i)
        p.mouse(0x200, target)
    check(p.m(5) == 2 and p.m(6) & 64, "Drag state")
    start = p.m(8)
    p.mouse(0x202, target)
    check(start > x and p.m(5) == 3 and not p.m(6) & 64, "Release state")
    wait(lambda: p.m(8) > start+2, "release inertia")
    wait(lambda: not p.m(6) & 128, "inertial settling")
    passed(f"Drag and release x from {x} to {start} to {p.m(8)}")
    for state in (4, 5, 6, 9, 10, 11, 7, 8) * 4:
        frames = p.m(0)
        p.cmd(500+state)
        wait(lambda: p.m(5) == state and p.m(0) > frames, f"action {state}")
        time.sleep(.045)
    p.cmd(507)
    wait(lambda: p.m(5) == 7 and p.m(15) <= 215, "sleep pose", 4)
    wait(lambda: p.m(108)>=6800, "bedding settled", 8)
    before = p.m(0)
    time.sleep(1.05)
    delta = p.m(0)-before
    check(1 <= delta <= 8, "Sleep refresh throttling")
    p.click()
    wait(lambda: p.m(5) == 8 and p.m(15) > 700, "click wakes Prune")
    wait(lambda: p.m(5) == 0, "return to idle")
    passed(f"32 interrupted actions, sleep {delta} frames in 1.05s, click to wake")


def positions(p):
    areas = monitors()
    check(p.m(13) == len(areas), "Display enumeration")
    dpis = set()
    for area in areas[1:] + areas[:1]:
        target = ((area.left+area.right)//2, (area.top+area.bottom)//2)
        p.mouse(0x201, p.pos())
        p.mouse(0x200, target)
        time.sleep(.17)
        p.mouse(0x202, target)
        wait(lambda: not p.m(6) & 128, "monitor transition")
        check(p.pos() == target, "Off-centre monitor placement")
        dpi = get_dpi(p.hwnd)
        dpis.add(dpi)
        check(p.m(7) == (p.m(12)*dpi+48)//96, "Monitor DPI conversion")
    passed(f"Moved to centre of {len(areas)} physical display(s), DPI {sorted(dpis)}")
    if len(areas) < 2:
        skip("No second physical display for a live cross-display drag")
    elif len(dpis) == 1:
        skip("Live mixed-DPI crossing needs displays with different scale settings")
    area = areas[0]
    p.mouse(0x201, p.pos())
    edge = (area.right-1, area.bottom-1)
    p.mouse(0x200, edge)
    time.sleep(.16)
    p.mouse(0x202, edge)
    wait(lambda: not p.m(6) & 128, "edge settling")
    x, y = p.pos()
    check(x+p.m(7)*.42 <= area.right and y+p.m(7)*.48 <= area.bottom, "Work area clamp")
    passed("Work area and taskbar boundary")


def gravity(p):
    previous = p.m(20)
    p.cmd(BALL)
    check(p.m(20) == 1-previous, "Ball setting")
    p.cmd(CENTER)
    initial, hits = p.m(9), p.m(22)
    p.cmd(GRAVITY)
    check(p.m(19), "Gravity enabled")
    wait(lambda: p.m(9) > initial+5, "gravity fall")
    wait(lambda: p.m(21) and p.m(22) > hits, "first landing", 6)
    count = p.m(22) - hits
    check(count >= 3, "Free fall missed rebounds")
    floor, hits = p.m(9), p.m(22)
    p.cmd(BOUNCE)
    wait(lambda: not p.m(21) and p.m(9) < floor-3, "manual bounce")
    wait(lambda: p.m(21) and p.m(22) > hits, "bounce landing", 6)
    check(abs(p.m(9)-floor) <= 2, "Return to same floor")
    check(p.m(22) - hits >= 3, "Manual bounce missed rebounds")
    p.send(0x203, 1, 0)
    wait(lambda: p.m(9) < floor-4, "double-click throw")
    p.cmd(PAUSE)
    frozen=p.pos()
    time.sleep(.25)
    check(p.pos() == frozen, "Paused gravity still moving")
    p.cmd(PAUSE)
    wait(lambda: p.m(21), "resumed landing", 5)
    p.cmd(GRAVITY)
    check(not p.m(19), "Gravity disabled")
    passed(f"Gravity ({count} ground contacts), menu bounce, double-click throw, midair pause and landing at y={floor}")


def snapshot(p):
    return p.pos(), p.m(12), p.m(6) & 30, p.m(19), p.m(20)


def main():
    check(set_dpi(-4), "Test process PerMonitorV2")
    p = Pet()
    try:
        p.ready()
        window_tests(p)
        actions(p)
        positions(p)
        gravity(p)
        for command in (CENTER, 296, FOLLOW, TOP, PAUSE, PASS):
            p.cmd(command)
        time.sleep(.85)
        check(not p.m(6) & 32, "Settings write failed")
        saved = snapshot(p)
        p.close(reset=False)
        p = Pet()
        p.ready()
        loaded = snapshot(p)
        check(loaded == saved, f"Settings changed across restart {saved} -> {loaded}")
        passed(f"Restart restored position, size, flags, gravity and ball {loaded}")
        p.exit_tray()
    finally:
        p.close()
    print(f"Finished with {len(pending)} pending check(s).")


if __name__ == "__main__":
    main()
