"""Run python -B tests/size_menu_test.py from Prune, with no other --verify instance.

Direct messages reach only this test's cloaked windows. Exercise the old config
format in verification storage, leaving settings.ini untouched.
"""
import os
from pathlib import Path
import sys

sys.dont_write_bytecode = True
import menu_test as ui
import windows_test as win
from beat_menu_test import session, page, capture, MOVE, PRESS, RELEASE, WHEEL
from duo_test import Companion, hidden, SHOW
from menu_test import Menu, BACK, DOWN, ESC, RETURN, UP
from windows_test import check, get_dpi, packed, passed, wait


def expect(p, z, plum, bean):
    for pet, dip in ((p, plum), (z, bean)):
        h = (dip*get_dpi(pet.hwnd)+48)//96
        wait(lambda: pet.m(12) == dip and pet.m(7) == h,
             f"{'zy' if pet is z else 'Prune'} at {dip} DIP / {h} px")


def size_menu(pet, settings=False):
    menu = Menu(pet)
    page(menu, 294)
    if settings:
        menu.click_at(115, 229)
        page(menu, ui.OPTIONS_HEIGHT)
        menu.click_at(135, ui.OPTIONS_SIZE_Y)
    else:
        menu.click_at(175, 21)
    page(menu, 395)
    box = menu.bounds()
    check(any(r.left <= box.left and r.top <= box.top and box.right <= r.right
              and box.bottom <= r.bottom for r in win.monitors()), "Size page clipped")
    return menu


def drag(menu, start, end):
    scale = menu.size()[0]/228

    def point(dip):
        return packed(round((20+dip-32)*scale), round(325*scale))

    menu.send(MOVE, 0, point(start))
    menu.send(PRESS, 1, point(start))
    menu.send(MOVE, 1, point(end))
    menu.send(RELEASE, 0, point(end))


def exercise(p, z):
    for pet, name in ((p, "menu.png"), (z, "menu-zy.png")):
        menu = Menu(pet)
        before = capture(menu, name)
        menu.chars("zZdD")
        page(menu, 294)
        check(before.tobytes() == menu.read_pixels().tobytes(), "Old action shortcut changed home")
        menu.key(ESC).dismissed()
    passed("Both compact home menus ignore the removed expression and duo shortcuts")

    menu = size_menu(p)
    capture(menu, "size-prune.png")
    menu.click_at(39, 150)  # 64
    menu.dismissed()
    expect(p, z, 64, 33)
    menu = size_menu(z, settings=True)
    capture(menu, "size-zy.png")
    menu.click_at(189, 210)  # 220
    menu.dismissed()
    expect(p, z, 64, 220)
    menu = size_menu(p)
    menu.click_at(39, 90)  # 32
    menu.dismissed()
    expect(p, z, 32, 220)
    passed("Preset grid, independent minimum and maximum from header and settings")

    menu = size_menu(z)
    drag(menu, 32, 90)
    menu.send(WHEEL, 120 << 16, 0)
    menu.click_at(33, 288)
    menu.click_at(196, 288)
    menu.click_at(166, 364)
    menu.dismissed()
    expect(p, z, 32, 91)
    menu = size_menu(p)
    menu.chars("６７").key(UP).key(UP).key(DOWN).key(RETURN).dismissed()
    expect(p, z, 68, 91)
    check(p.m(53) == 25, "Size editor leaked into timer duration")
    passed("Size drag, wheel, minus, plus, full-width digits, step keys and apply")

    menu = size_menu(z)
    for invalid in ("31", "221", "zzz", "9999"):
        menu.click_at(108, 288)
        menu.chars(invalid).key(RETURN)
        page(menu, 395)
    menu.chars("132").key(ESC).dismissed()
    expect(p, z, 68, 91)
    menu = size_menu(z, settings=True)
    menu.key(BACK)
    page(menu, ui.OPTIONS_HEIGHT)
    capture(menu, "settings.png")
    # Gravity is now first on both settings pages. Neither command can
    # toggle the retired controls or affect either pet's dimensions.
    original = p.m(19)
    menu.key(0x24).key(RETURN)
    menu.dismissed()
    wait(lambda: p.m(19) != original, "First keyboard option changed gravity")
    check(p.m(20) and p.m(25) and p.m(27), "Removed settings changed via keyboard")
    menu = Menu(p)
    menu.click_at(112, 229)
    page(menu, ui.OPTIONS_HEIGHT)
    menu.click_at(192, 64)
    menu.dismissed()
    wait(lambda: p.m(19) == original, "Gravity restored via the other menu")
    check(p.m(20) and p.m(25) and p.m(27), "Removed settings changed via click")
    expect(p, z, 68, 91)
    # The isolated renderer retains a hide/show probe for this regression.
    p.cmd(SHOW)
    wait(lambda: hidden(p), "Test-only visibility command")
    p.cmd(SHOW)
    expect(p, Companion(p), 68, 91)
    passed("Bad entries and Esc preserved both sizes, zy hide/show retained its size")


def main():
    os.environ["PRUNE_OFFSCREEN"] = "1"
    ui.OUT = win.ROOT / "verification" / "hidden"
    check(win.set_dpi(-4), "Test process PerMonitorV2")
    with session() as p:
        p.cmd(win.RESET)
        z = Companion(p)
        expect(p, z, 40, 33)
        exercise(p, z)
    with session() as p:
        z = Companion(p)
        expect(p, z, 68, 91)
        menu = size_menu(z)
        menu.click_at(54, 364)
        menu.dismissed()
        expect(p, z, 68, 33)
        passed("Both exact values survived restart, resetting zy preserved Prune")

    # This is the isolated file created by the --verify process above.
    ini = Path(os.environ["LOCALAPPDATA"]) / "Prune" / "verify.ini"
    check(not win.find(win.CLASS, win.TITLE), "Busy verification session")
    data = ini.read_text(encoding="ascii").splitlines()
    check("zysize=33" in data and "size=68" in data, "Wrong verification file")
    legacy = [s for s in data if not s.startswith(("size=", "zysize=", "version="))]
    ini.write_text("\n".join(legacy+["size=64", "version=3", ""]), encoding="ascii")
    with session(reset_on_exit=True) as p:
        z = Companion(p)
        expect(p, z, 64, 52)
        size_menu(p).chars("101").key(RETURN).dismissed()
        expect(p, z, 101, 52)
        passed("Version 3 migrated 64 to 64 / 52; subsequent size changes are independent")


if __name__ == "__main__":
    main()
