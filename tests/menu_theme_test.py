"""Exercise the two independent live palettes in an isolated --verify PID.

From the project root run python -B tests/menu_theme_test.py. Captures come
only from that process's real menu client, with the toolbar in its default
state. Neither cursor injection nor a desktop screenshot is needed.
"""
import os
import sys

from PIL import Image

sys.dont_write_bytecode = True
import menu_test as ui
import windows_test as win
from beat_menu_test import session, capture, page, SETTINGS, EFFECTS, TUNING
from duo_test import Companion, SPIN
from menu_test import BACK, ESC, UP, Menu
from windows_test import check, passed

ROOT = win.ROOT / "verification" / "matter" / "menus"
HOME, END, RIGHT = 0x24, 0x23, 0x27


def ink(image, rect, rgb):
    scale = image.width / 228
    box = tuple(round(k * scale) for k in rect)
    colors = image.crop(box).getcolors(maxcolors=image.width*image.height)
    return dict((color, n) for n, color in colors).get(rgb, 0)


def save_pair(left, right, name):
    check(left.width == right.width, f"Unexpected DPI difference on {name}")
    gap = round(left.width / 11)
    output = Image.new("RGB", (left.width*2+gap, max(left.height, right.height)), "#e8e6e8")
    output.paste(left, (0, 0), left)
    output.paste(right, (left.width+gap, 0), right)
    output.save(ROOT / (name + ".png"))


def visible_region(menu, image):
    # The colour assertions above inspect the popup independently of clipping.
    # Obtain the actual Win32 region and keep only the pixels Windows shows.
    c, w = ui.C, ui.W
    create = ui.gdi("CreateRectRgn", w.HANDLE, c.c_int, c.c_int, c.c_int, c.c_int)
    region = create(0, 0, 0, 0)
    get_region = win.api("GetWindowRgn", c.c_int, w.HWND, w.HANDLE)
    contains = ui.gdi("PtInRegion", w.BOOL, w.HANDLE, c.c_int, c.c_int)
    try:
        check(region and get_region(menu.hwnd, region)>1, "Missing rounded popup region")
        result = image.convert("RGBA")
        # Prune uses SetWindowRgn with a 23 DIP corner diameter.
        for y in range(round(13 * image.width / 228)):
            for x in range(round(13 * image.width / 228)):
                for i in (x, image.width-1-x):
                    for j in (y, image.height-1-y):
                        if not contains(region, i, j):
                            result.putpixel((i, j), (0, 0, 0, 0))
        return result
    finally:
        if region:
            ui.delete_object(region)


def inspect(actor, name):
    zy = isinstance(actor, Companion)
    hover = (255, 215, 223) if zy else (66, 54, 73)
    accent = (173, 65, 95) if zy else (242, 164, 151)
    selection = (248, 187, 203) if zy else (120, 81, 91)
    ink_color = (80, 38, 54) if zy else (250, 246, 244)
    pictures = {}
    menu = Menu(actor)

    def shot(title, height, with_hover=False):
        page(menu, height)
        filename = f"{name}-{title}.png"
        image = menu.screenshot(filename) if with_hover else capture(menu, filename)
        check(ink(image, (41, 8, 126, 35), ink_color) > 5, f"{name} wrong title colour in {title}")
        pictures[title] = visible_region(menu, image)
        pictures[title].save(ROOT / filename)
        return image

    main = shot("home", 294)
    check(ink(main, (185, 126, 212, 146), accent) > 25, "Missing coloured switch")
    menu.click_at(112, 229)
    settings = shot("settings", ui.OPTIONS_HEIGHT)
    check(ink(settings, (185, 53, 212, 75), accent) > 25, "First option is not gravity")
    menu.key(HOME)
    selected = shot("keyboard", ui.OPTIONS_HEIGHT, True)
    check(ink(selected, (10, 56, 220, 72), hover)>500, "First row keyboard highlight")
    menu.click_at(112, ui.OPTIONS_TERRAIN_Y)
    exploration = shot("terrain", 386)
    check(ink(exploration, (185, 53, 212, 75), accent)>25, "Missing exploration switch")
    menu.click_at(112, 167)
    shot("climbing", 180)
    menu.key(BACK)
    menu.click_at(112, 198)
    motion = shot("movement", 363)
    check(ink(motion, (16, 77, 211, 87), accent)>35, "Missing movement slider")
    menu.key(BACK).key(BACK)
    page(menu, ui.OPTIONS_HEIGHT)
    # Close, Back, Reset, Terrain, Login, Size. Traverse from the end so absence of
    # a notification area (which disables click-through) does not matter.
    menu.key(END).key(UP).key(UP).key(UP).key(UP).key(UP).key(RIGHT)
    shot("size", 395)
    menu.key(BACK)
    page(menu, ui.OPTIONS_HEIGHT)
    menu.click_at(135, ui.OPTIONS_SIZE_Y)
    menu.click_at(113, 287)
    editor = shot("editor", 395, True)
    check(ink(editor, (75, 270, 156, 305), selection) > 40, "Numeric selection invisible")
    menu.key(ESC).dismissed()
    menu = Menu(actor).chars("b")
    beat = shot("beat", SETTINGS)
    check(ink(beat, (78, 155, 212, 182), accent)>50, "No selected interaction mode")
    menu.click_at(110, 280)
    shot("effects", EFFECTS)
    menu.key(BACK)
    menu.click_at(110, 311)
    tune = shot("tuning", TUNING)
    check(ink(tune, (16, 77, 211, 87), accent)>35, "Missing interaction slider")
    menu.key(BACK).key(BACK).chars("t")
    shot("timer", 146 if zy else 282)
    menu.key(ESC).dismissed()
    passed(f"{name} all pages share their own palette, keyboard focus, size entry and slider")
    return pictures


def main():
    os.environ["PRUNE_OFFSCREEN"] = "1"
    ui.OUT = ROOT
    ROOT.mkdir(parents=True, exist_ok=True)
    check(win.set_dpi(-4), "DPI awareness")
    with session(reset_on_exit=True) as p:
        p.cmd(win.RESET)
        z = Companion(p)
        plum, bean = inspect(p, "prune"), inspect(z, "zy")
        for page_id in plum:
            save_pair(plum[page_id], bean[page_id], page_id)
        check(p.m(20) and p.m(25) and p.m(27), "Inspecting menus altered a fixed feature")
        passed("Independent colour systems, eight settings rows, orb, rotation and zy remain enabled")
        # Retain the private switch as a diagnostic only in the test binary.
        p.cmd(SPIN)
        check(not p.m(27), "Verification could not suspend spin")
        p.cmd(SPIN)
        check(p.m(27), "Verification could not restore spin")
        passed("Test-only rotation command")


if __name__ == "__main__":
    main()
