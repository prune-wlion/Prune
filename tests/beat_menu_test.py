"""Run python -B tests/beat_menu_test.py from Prune.

Use only the cloaked --verify windows and their private settings. No global
input, pointer movement or screen capture. PRUNE_TEST_BUILD=1 selects build/.
"""
from contextlib import contextmanager
import os
import sys

sys.dont_write_bytecode = True
import menu_test as ui
from menu_test import Menu, Pet, Companion, ESC, BACK, CANCEL_TIMER
from windows_test import ROOT, RESET, BALL, check, packed, passed, wait, set_dpi


FIELDS = ("enabled", "keyboard", "mouse", "body", "orbit", "tap", "dent", "waves",
          "glow", "duet", "mode", "intensity", "focus", "motion", "speed", "force",
          "depth", "ripple", "sensitivity")
DEFAULTS = (1,)*10 + (2, 1, 0) + (100,)*6
CUSTOM = (0,)*10 + (1, 2, 1) + (135, 80, 155, 110, 65, 120)
SETTINGS, EFFECTS, TUNING = 405, 304, 369
MOVE, PRESS, RELEASE, WHEEL = 0x200, 0x201, 0x202, 0x20A


@contextmanager
def session(*, reset_on_exit=False):
    p = Pet()
    try:
        p.ready()
        yield p
    except BaseException:
        p.close()  # Also dismiss a popup left open by a failed assertion.
        raise
    else:
        p.close(reset=reset_on_exit)


def expect(p, index, value):
    actual = p.m(90, index)
    check(actual == value, f"{FIELDS[index]} should be {value}, got {actual}")


def verify(p, settings):
    for i, value in enumerate(settings):
        expect(p, i, value)


def page(menu, height):
    check(menu.actor.m(18) and menu.actor.menu_window() == menu.hwnd,
          "Changing an option closed or replaced the test popup")
    w, h = menu.settled().size()
    check(abs(h-height*w/228) < 2, f"Expected {height} DIP page, got {w}x{h}")


def capture(menu, filename):
    # Move the popup's own hover target into the margin before PrintWindow.
    menu.send(MOVE, 0, packed(2, 2))
    return menu.screenshot(filename)


def toggle(p, menu, index, value):
    y = 64.5 + 31*(index if index < 3 else index-3)
    menu.click_at(198, y)
    page(menu, SETTINGS if index < 3 else EFFECTS)
    expect(p, index, value)


def choose(p, menu, index, value):
    menu.click_at(100+45*value, 169+34*(index-10))
    page(menu, SETTINGS)
    expect(p, index, value)


def tune(p, menu):
    menu.click_at(112, 311)
    page(menu, TUNING)
    scale = menu.size()[0]/228

    def point(value):
        return packed(round((20+188*(value-25)/175)*scale), round(82*scale))

    # Values must update during the drag, before button-up.
    menu.send(MOVE, 0, point(25))
    menu.send(PRESS, 1, point(25))
    expect(p, 13, 25)
    for value in (55, 100, 175, 200, 110):
        menu.send(MOVE, 1, point(value))
        expect(p, 13, value)
    menu.send(RELEASE, 0, point(110))
    menu.send(WHEEL, 120 << 16, 0)
    expect(p, 13, 115)
    menu.key(0x25)  # Left
    expect(p, 13, 110)
    menu.key(0x24)  # Home
    expect(p, 13, 25)
    menu.key(0x23)  # End
    expect(p, 13, 200)
    menu.key(0x27)  # Right at the upper limit
    expect(p, 13, 200)
    for i, value in enumerate(CUSTOM[13:]):
        menu.click_at(20+188*(value-25)/175, 82+47*i)
        expect(p, 13+i, value)
        page(menu, TUNING)
    capture(menu, "tuning.png")
    menu.click_at(23, 21)
    page(menu, SETTINGS)
    passed("Six sliders, live drag values, wheel, keyboard, limits and back button")


def configure(p, zy):
    menu = Menu(p)
    capture(menu, "menu.png")
    menu.click_at(106, 95)
    page(menu, SETTINGS)
    menu.click_at(108, 352)
    verify(p, DEFAULTS)
    menu.chars("b")  # Clear the transient reset hint.
    capture(menu, "settings.png")
    for i in (0, 1, 2):
        toggle(p, menu, i, 0)
        toggle(p, menu, i, 1)
    for i in (10, 11, 12):
        for choice in (0, 1, 2):
            choose(p, menu, i, choice)
    choose(p, menu, 10, 1)
    choose(p, menu, 12, 0)
    menu.click_at(110, 280)
    page(menu, EFFECTS)
    capture(menu, "effects.png")
    for i in range(3, 10):
        toggle(p, menu, i, 0)
    verify(p, (1,)*3 + (0,)*7 + (1, 2, 0) + (100,)*6)
    menu.key(BACK)
    page(menu, SETTINGS)
    tune(p, menu)
    menu.key(ESC).dismissed()

    menu = Menu(zy)
    capture(menu, "zy-menu.png")
    menu.click_at(110, 95)
    page(menu, SETTINGS)
    toggle(p, menu, 1, 0)
    toggle(p, menu, 1, 1)
    menu.key(ESC).dismissed()
    menu = Menu(p).chars("B")
    page(menu, SETTINGS)
    menu.key(ESC).dismissed()
    passed("Both right-click menus, B shortcut, ten switches and three segmented selectors")


def during_focus(p, zy):
    # Start a real focus session from the original first row.
    menu = Menu(p)
    menu.click_at(112, 64)
    menu.click_at(112, 64)
    menu.dismissed()
    wait(lambda: p.m(31) == 1 and not p.m(52), "25-minute focus session")
    before = p.m(30)
    menu = Menu(zy).chars("b")
    page(menu, SETTINGS)
    choose(p, menu, 12, 2)
    choose(p, menu, 12, 1)
    capture(menu, "focus-settings.png")
    menu.key(ESC).dismissed()
    menu = Menu(p)
    capture(menu, "focus-menu.png")
    menu.click_at(112, 95)
    page(menu, SETTINGS)
    for i in (1, 2, 0):
        toggle(p, menu, i, 0)
    verify(p, CUSTOM)
    check(p.m(31) == 1 and 0 < p.m(30) <= before, "Beat settings interrupted focus")
    menu.key(ESC).dismissed()
    p.cmd(CANCEL_TIMER)
    wait(lambda: not p.m(31), "timer cancellation")
    passed("Changed focus strength during a live countdown and kept normal intensity independent")


def main():
    os.environ["PRUNE_OFFSCREEN"] = "1"
    ui.OUT = ROOT / "verification" / "beat"
    check(set_dpi(-4), "Test process PerMonitorV2")
    with session() as p:
        p.cmd(RESET)
        p.m(1)
        zy = Companion(p)
        configure(p, zy)
        during_focus(p, zy)

    with session() as p:
        verify(p, CUSTOM)
        passed("All 19 non-default values survived restart")
        p.cmd(BALL)
        check(not p.m(20), "Expected ordinary green orb setting off")
        menu = Menu(Companion(p)).chars("B")
        page(menu, SETTINGS)
        menu.click_at(108, 352)
        verify(p, DEFAULTS)
        page(menu, SETTINGS)
        check(not p.m(20), "Interaction reset changed the unrelated green orb setting")
        menu.key(ESC).dismissed()
        p.cmd(BALL)

    with session(reset_on_exit=True) as p:
        verify(p, DEFAULTS)
        check(p.m(20), "Ordinary green orb setting was not restored")
        passed("Interaction-only reset persisted across a second restart")


if __name__ == "__main__":
    main()
