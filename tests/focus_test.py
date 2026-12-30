"""Test Prune's focus strip using messages to our own --verify PID only.

Run from Prune with python -B tests/focus_test.py. There is no cursor movement,
desktop capture, foreground activation or global input injection.
"""
import sys
import time

sys.dont_write_bytecode = True
from windows_test import (C, D, H, GRAVITY, PASS, PAUSE, TOP, Pet, api, check,
                          monitors, owner, packed, passed, set_dpi, style, wait)
from duo_test import (BREAK_5, CANCEL_TIMER, FOCUS_25, FOCUS_45, countdown, reset,
                      transition)


WIDTH, HEIGHT = 268, 40
PAUSE_BUTTON, EXIT_BUTTON = (222, 20), (249, 20)
OUT, BODY = (-1, -1), (125, 20)
WM_DOWN, WM_UP, WM_MOVE = 0x201, 0x202, 0x200
HTCLIENT, HTTRANSPARENT = 1, -1
foreground = api("GetForegroundWindow", H)


def no_activation(p):
    check(not p.owned(foreground()), "The focus strip or a pet became foreground")


def hover(p, xy):
    p.m(47, packed(*xy))


def closed(p):
    return (p.m(31) == 0 and p.m(30) == 0 and p.m(40) == 0
            and not p.m(43) and not countdown(p))


def expanded(p):
    return p.m(40) == 1000 and not p.m(43) and countdown(p)


class Strip(Pet):
    """Reuse Pet's PID-checked send/bounds helpers, without a second launch."""
    def __init__(self, p):
        self.primary = p
        self.proc = p.proc
        self.hwnd = wait(lambda: countdown(p), "visible focus strip")

    def physical(self, point):
        b = self.bounds()
        x, y = point
        return round(x*(b.right-b.left)/WIDTH), round(y*(b.bottom-b.top)/HEIGHT)

    def hit(self, point):
        x, y = self.physical(point)
        b = self.bounds()
        return self.send(0x84, 0, packed(b.left+x, b.top+y))  # WM_NCHITTEST

    def button(self, message, point):
        self.send(message, int(message != WM_UP), packed(*self.physical(point)))
        no_activation(self.primary)

    def inactive(self):
        return bool(style(self.hwnd, -20) & 0x20)

    def enter(self, point):
        hover(self.primary, BODY)
        time.sleep(.06)
        hover(self.primary, point)
        wait(lambda: not self.inactive() and self.hit(point) == HTCLIENT,
             f"button {point} becomes clickable", 1.5)
        check(self.hit(BODY) == HTTRANSPARENT, "Body consumed clicks while controls visible")
        check(self.hit((4, 3)) == HTTRANSPARENT, "Outer margin consumed clicks")
        check(self.send(0x21, self.primary.hwnd, packed(HTCLIENT, WM_DOWN)) == 3,
              "Button did not return MA_NOACTIVATE")

    def leave(self):
        hover(self.primary, OUT)
        wait(self.inactive, "restored WS_EX_TRANSPARENT", 1.5)

    def press(self, point):
        self.enter(point)
        self.button(WM_DOWN, point)
        self.button(WM_UP, point)


def inside(b, area):
    check(area.left <= b.left < b.right <= area.right and
          area.top <= b.top < b.bottom <= area.bottom,
          f"Strip escaped work area: {(b.left, b.top, b.right, b.bottom)}")


def geometry(p, bar, dpi, top=True):
    w, h = round(WIDTH*dpi/96), round(HEIGHT*dpi/96)
    wait(lambda: abs(p.m(42)-w) <= 1 and expanded(p), f"strip at {dpi} DPI")
    check(p.owned(bar.hwnd) and countdown(p) == bar.hwnd, "Lost focus window")
    b = bar.bounds()
    width, height = b.right-b.left, b.bottom-b.top
    check(abs(width-w) <= 1 and abs(height-h) <= 1,
          f"Expected {w}x{h} at {dpi} DPI, got {width}x{height}")
    ex = style(bar.hwnd, -20)
    check(ex & 0x08080080 == 0x08080080, "Missing layered tool window / no-activate styles")
    check(bool(ex & 8) == top, "Topmost setting not applied")
    no_activation(p)
    return b


def move(p, point):
    p.mouse(WM_DOWN, p.pos())
    p.mouse(WM_MOVE, point)
    p.mouse(WM_UP, point)


def edges(p):
    # Hold the pet at the work-area boundary. Pausing the pets must leave
    # the timer controls, transitions and periodic drawing operational.
    area = monitors()[0]
    p.cmd(GRAVITY)
    p.cmd(PAUSE)
    check(not p.m(19) and p.m(6) & 8, "Expected gravity off and pet motion paused")
    move(p, (area.left+1, area.top+1))
    hover(p, OUT)
    p.m(45, 192)
    p.cmd(FOCUS_25)
    bar = Strip(p)
    widths, levels = set(), set()

    def opened():
        b = bar.bounds()
        inside(b, area)
        widths.add(b.right-b.left)
        if b.bottom-b.top > 10:
            check(b.top >= p.m(9), "Opening strip switched sides at the upper edge")
        level = p.m(40)
        if 0 < level < 1000:
            levels.add(level)
        return expanded(p)

    wait(opened, "opening near upper left", 1.6)
    check(len(levels) >= 2, "No intermediate alpha levels detected")
    geometry(p, bar, 192)
    bar.leave()
    passed(f"Upper left: {len(levels)} alpha levels, {len(widths)} widths, inside work area")
    for expected in (False, True):
        p.cmd(TOP)
        wait(lambda: bool(style(bar.hwnd, -20) & 8) == expected, "topmost toggle")
        geometry(p, bar, 192, expected)
    move(p, (area.right-1, area.bottom-1))
    wait(lambda: bar.bounds().left > (area.left+area.right)//2-270, "follow pet to right")
    b = geometry(p, bar, 192)
    inside(b, area)
    check(b.bottom <= p.m(9), "Strip not above pet at lower edge")
    passed("Bottom right clamp, following, both topmost settings and no activation")

    p.cmd(CANCEL_TIMER)
    wait(lambda: p.m(43) and 120 < p.m(40) < 840, "partial close")
    p.cmd(BREAK_5)
    wait(lambda: expanded(p), "reversal to five-minute break")
    check(297 <= p.m(30) <= 300, "Wrong timer after reversal")
    transition(p, CANCEL_TIMER)
    check(closed(p), "Timer remained after reversed animation")
    p.cmd(FOCUS_45)
    wait(lambda: p.m(43) and 50 < p.m(40) < 860, "partial opening")
    p.cmd(CANCEL_TIMER)
    wait(lambda: closed(p), "cancel while opening", 1.2)
    passed("Reopen during fade-out, then cancel during fade-in with pets paused")


def styles(p):
    # These overrides affect only the verification instance, not display settings.
    p.cmd(FOCUS_45)
    wait(lambda: expanded(p), "style comparison timer")
    bar = Strip(p)
    bar.leave()
    for variant in range(10):
        p.m(44, variant)
        for dpi in (96, 120, 144, 192):
            before = p.m(48)
            p.m(45, dpi)
            wait(lambda: p.m(48) > before, f"style {variant} frame at {dpi} DPI", 1.8)
            b = geometry(p, bar, dpi)
            inside(b, monitors()[0])
            check(bar.inactive(), "Strip intercepted clicks before hover")
            bar.enter(PAUSE_BUTTON)
            bar.enter(EXIT_BUTTON)
            bar.leave()
        passed(f"Style {variant}: 268x40 DIP, both button targets at 96/120/144/192 simulated DPI")
    for seconds in (2599, 600, 59, 7):
        p.m(46, seconds)
        wait(lambda: p.m(30) == seconds, f"remaining seconds {seconds}", .8)
        before = p.m(48)
        wait(lambda: p.m(48) > before, "timer frame after changed seconds")
    wait(lambda: expanded(p), "finish dismissing hover controls before closing")
    transition(p, CANCEL_TIMER)
    passed("Timer redraws at 43:19, 10:00, 00:59 and 00:07")


def misclicks(p, bar):
    bar.leave()
    hover(p, BODY)
    time.sleep(.14)
    check(bar.inactive() or bar.hit(BODY) == HTTRANSPARENT, "Timer body captured pointer")
    bar.enter(PAUSE_BUTTON)
    bar.button(WM_UP, PAUSE_BUTTON)
    for start, end in ((PAUSE_BUTTON, BODY), (EXIT_BUTTON, OUT),
                       (PAUSE_BUTTON, EXIT_BUTTON), (EXIT_BUTTON, PAUSE_BUTTON)):
        bar.enter(start)
        bar.button(WM_DOWN, start)
        hover(p, end)
        bar.button(WM_MOVE, end)
        bar.button(WM_UP, end)
        time.sleep(.09)
        check(p.m(31) == 1 and p.m(40) == 1000, f"Misfire from {start} to {end}")
        wait(lambda: expanded(p), "hover finished after pointer moved off a control")
    bar.enter(PAUSE_BUTTON)
    bar.button(WM_DOWN, PAUSE_BUTTON)
    bar.send(0x1f)  # WM_CANCELMODE, e.g. the OS interrupted the press.
    bar.button(WM_UP, PAUSE_BUTTON)
    time.sleep(.09)
    check(p.m(31) == 1, "Cancelled button press toggled timer")
    passed("Release without press, drag off either control, cross-button release and cancellation")
    wait(lambda: p.m(6) & 1, "tray available to restore click-through")
    p.cmd(PASS)
    check(p.m(6) & 2, "Global pass-through did not engage")
    wait(bar.inactive, "pass-through over pause button")
    for point in (PAUSE_BUTTON, EXIT_BUTTON):
        hover(p, point)
        time.sleep(.14)
        check(bar.inactive(), "Global pass-through leaked an interactive button")
        bar.button(WM_DOWN, point)
        bar.button(WM_UP, point)
    time.sleep(.12)
    check(p.m(31) == 1 and expanded(p), "Disabled buttons changed timer")
    p.cmd(PASS)
    bar.leave()
    passed("Global click-through disabled both controls and restored cleanly")


def buttons(p):
    # Exercise the foreground window's actual input path. No direct timer
    # commands or simulated remaining-time changes after choosing a duration.
    for command, minutes, dpi in ((FOCUS_25, 25, 96), (FOCUS_45, 45, 120),
                                  (BREAK_5, 5, 144), (FOCUS_25, 25, 192)):
        p.m(45, dpi)
        hover(p, OUT)
        transition(p, command)
        bar = Strip(p)
        geometry(p, bar, dpi)
        check(p.m(31) == 1 and minutes*60-2 <= p.m(30) <= minutes*60,
              f"Bad initial {minutes}-minute countdown")
        if dpi == 96:
            misclicks(p, bar)
        bar.press(PAUSE_BUTTON)
        wait(lambda: p.m(31) == 2, "physical pause button click")
        left = p.m(30)
        time.sleep(1.23)
        check(p.m(31) == 2 and p.m(30) == left, "Paused countdown advanced")
        bar.press(PAUSE_BUTTON)
        wait(lambda: p.m(31) == 1 and p.m(30) < left, "real countdown after resume", 2.2)
        resumed = p.m(30)
        bar.press(EXIT_BUTTON)
        wait(lambda: closed(p), "end button dismissed the timer", 1.2)
        no_activation(p)
        passed(f"{minutes} min at {dpi} DPI: button paused at {left}s for 1.23s, "
               f"resumed to {resumed}s, ended without activation")


def main():
    check(set_dpi(-4), "DPI awareness")
    p = Pet()
    try:
        p.ready()
        reset(p)
        edges(p)
        styles(p)
        buttons(p)
        p.m(45, 0)
        p.cmd(FOCUS_25)
        old = wait(lambda: expanded(p), "active timer before exit")
        pid = p.proc.pid
        p.close(reset=False)
        old_pid = D()
        check(not owner(old, C.byref(old_pid)) or old_pid.value != pid, "Timer HWND survived exit")
        p = Pet()
        p.ready()
        time.sleep(.3)
        check(closed(p), "Stale countdown after process restart")
        passed("Exiting an active timer destroyed its HWND, restart had no timer")
    finally:
        p.close()


if __name__ == "__main__":
    main()
