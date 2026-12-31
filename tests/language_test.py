"""Verify translated surfaces in one cloaked Windows child at a time."""
import os
from pathlib import Path
import sys
import time
from PIL import ImageChops

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import record_world as rw
from menu_test import Menu, ESC, BACK
from windows_test import check, wait
from world_gui_test import room_menu_idle, option, page, OPTIONS

OUT = ROOT / 'verification' / 'language'


def lit(image, box):
    # Ignore the icons and in-menu toggle. Measure only row captions.
    rgb = image.crop(tuple(round(v*image.width/228) for v in box)).convert("L")
    return sum(rgb.histogram()[112:])


def active(image, english):
    k = image.width/228
    x = 196 if english else 158
    y = 30
    red, green, blue = image.getpixel((round(x*k),round(y*k)))[:3]
    check(red-green > 60, "Language indicator on wrong side")


def shot(menu, name):
    image = menu.settled().read_pixels()
    image.save(OUT / (name+'.png'))
    return image


def exercise():
    s = rw.prepare()
    try:
        p, z = s.pet, s.zy
        # Establish Chinese via the actual control, whatever the last test left.
        menu = Menu(p)
        if menu.read_pixels().getpixel((round(menu.size()[0]*196/228),
                                       round(menu.size()[0]*30/228)))[0] > 160:
            menu.click_at(157, 21)
            menu.settled()
        start = shot(menu, 'prune-cn')
        active(start, False)
        menu.key(ESC).dismissed()
        initial = p.m(12), z.m(12)
        menu = Menu(z)
        shot(menu, 'zy-cn')
        menu.click_at(195, 21)
        active(shot(menu, 'zy-en'), True)
        menu.key(ESC).dismissed()
        menu = Menu(p)
        end = shot(menu, 'prune-en')
        active(end, True)
        check(ImageChops.difference(start, end).crop((50, 55, 145, 200)).getbbox(),
              "No change in prune menu captions")
        menu.click_at(155, 21)
        samples = []
        for _ in range(60):
            picture = menu.read_pixels()
            samples.append(lit(picture, (43, 50, 144, 244)))
            if not menu.send(0x8000+90):
                break
            time.sleep(.006)
        active(menu.settled().read_pixels(), False)
        check(len(set(samples))>=4 and min(samples)<.25*min(samples[0], samples[-1]),
              f"Missing fade-out or fade-in {samples}")
        menu.click_at(196, 21)
        time.sleep(.07)
        menu.click_at(155, 21)
        active(menu.settled().read_pixels(), False)
        menu.click_at(196, 21)
        active(menu.settled().read_pixels(), True)
        menu.key(ESC).dismissed()
        check((p.m(12),z.m(12))==initial, "Language switch changed pet size")
        print('PASS zy to prune, fade and rapid reversal', samples)
        s.open()
        rw.right(s)
        room_menu_idle(s,1000)
        s.grab().save(OUT / 'house-en.png')
        s.click(141,241)
        room_menu_idle(s,1000)
        check(p.m(175)==OPTIONS, "No room settings")
        s.grab().save(OUT / 'settings-en.png')
        option(s,208,30)
        s.grab().save(OUT / 'settings-cn.png')
        option(s,293,30)
        menu = Menu(z)
        active(menu.read_pixels(), False)
        menu.key(ESC).dismissed()
        rw.right(s)
        room_menu_idle(s,1000)
        r, sx, sy = s._layout()
        scale = min(rw.win.get_dpi(s.hwnd)/96, (r.right-r.left)/346)
        s.click(68+(210-16)*scale/sx,237+(26-23)*scale/sy)
        room_menu_idle(s,1000)
        rw.pointer(s,0x100,0,0,27)
        room_menu_idle(s,0)
        menu = Menu(p)
        active(menu.read_pixels(), True)
        menu.key(ESC).dismissed()
        print('PASS compact and expanded room menu, shared language')
    finally:
        s.close()
    time.sleep(.3)
    s = rw.prepare()
    try:
        for name, actor in [('prune',s.pet),('zy',s.zy)]:
            menu = Menu(actor)
            active(menu.read_pixels(), True)
            for i, (x,y) in enumerate([(115,229),(128,198)]):
                menu.click_at(x,y)
                shot(menu, name+('-settings' if not i else '-size'))
            menu.key(BACK).settled()
            menu.click_at(133,260)
            shot(menu, name+'-terrain')
            menu.click_at(128,355)
            shot(menu, name+'-surfaces')
            menu.key(ESC).dismissed()
            menu = Menu(actor).chars('t')
            shot(menu, name+'-timer')
            menu.key(ESC).dismissed()
            menu = Menu(actor).chars('b')
            shot(menu, name+'-tap')
            menu.key(ESC).dismissed()
        print('PASS persisted through a new process, both submenus usable')
    finally:
        s.close()


if __name__ == '__main__':
    os.environ['PRUNE_OFFSCREEN']='1'
    ini=Path(os.environ['LOCALAPPDATA'])/'Prune'/'verify.ini'
    check(not rw.win.find(rw.win.CLASS, rw.win.TITLE), 'Busy verification session')
    backup=ini.read_bytes() if ini.exists() else None
    OUT.mkdir(parents=True,exist_ok=True)
    try:
        exercise()
    finally:
        if backup is None:
            ini.unlink(missing_ok=True)
        else:
            ini.write_bytes(backup)
