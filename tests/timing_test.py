"""Test the two real clocks and isolated login switch. No desktop capture or global input."""
import os
from pathlib import Path
import sys
import time
from contextlib import ExitStack

sys.dont_write_bytecode = True
import menu_test as ui
import windows_test as win
from beat_menu_test import session, page, capture
from duo_test import Companion, SHOW, reset, hidden, CANCEL_TIMER, TOGGLE_TIMER
from focus_test import inside, move, PAUSE_BUTTON, EXIT_BUTTON, BODY, OUT
from menu_test import Menu, ESC
from windows_test import check, passed, wait, packed
from record_bean import Surface
from PIL import Image

OUTDIR = win.ROOT / 'verification' / 'timing'


def options(actor):
    m = Menu(actor)
    m.click_at(112, 229)
    page(m, ui.OPTIONS_HEIGHT)
    return m


def startup(p, z):
    link = Path(os.environ['LOCALAPPDATA'])/'Prune'/'verify-startup'/'Prune.lnk'
    check(not link.exists(), 'Verify link already exists')
    m = options(p)
    m.click_at(196, ui.OPTIONS_LOGIN_Y)
    page(m, ui.OPTIONS_HEIGHT)
    check(link.is_file(), 'Missing isolated link')
    capture(m, 'startup.png')
    m.key(ESC).dismissed()
    p.cmd(win.RESET)
    m = options(z)
    check(link.is_file(), 'Reset changed login choice')
    m.click_at(196, ui.OPTIONS_LOGIN_Y)
    check(not link.exists(), 'zy settings did not recognize the shared login switch')
    m.key(ESC).dismissed()
    passed('Isolated startup switch shared by both menus, independent of reset')


def layer_image(sources, name, background):
    # Preserve pixel dimensions and relative coordinates, trimming transparent margins.
    layers = [wait(s.grab, s.channel) for s in sources]
    left = min(l.x for l in layers)-35
    right = max(l.x+l.image.width for l in layers)+35
    top = min(l.y for l in layers)-35
    bottom = max(l.y+l.image.height for l in layers)+35
    image = Image.new('RGBA', (right-left, bottom-top), background)
    for l in layers:
        image.alpha_composite(l.image, (l.x-left, l.y-top))
    image.convert('RGB').save(OUTDIR/name)


def clock_bounds(p, source):
    box = win.R()
    h = source.front()
    check(h and p.owned(h) and win.rect(h, win.C.byref(box)), 'Missing clock window')
    inside(box, win.monitors()[0])
    return box


def separated(p, left, right):
    a, b = clock_bounds(p, left), clock_bounds(p, right)
    check(a.right <= b.left or b.right <= a.left or a.bottom <= b.top or b.bottom <= a.top,
          'Clock windows or hover buttons overlap')
    return a, b


def hover(p, sw, button):
    p.m(112, packed(*BODY))
    time.sleep(.18)
    p.m(112, packed(*button))
    wait(lambda: not win.style(sw.front(), -20) & 32, 'Stopwatch controls')
    b = clock_bounds(p, sw)
    local = win.Pet.__new__(win.Pet)
    local.hwnd, local.proc = sw.front(), p.proc
    for (x, y), hit in [(button, 1), (BODY, -1)]:
        pt = packed(b.left+round(x*(b.right-b.left)/268), b.top+round(y*(b.bottom-b.top)/40))
        check(local.send(0x84, 0, pt) == hit, 'Stopwatch body or control hit area')


def click(p, sw, button):
    hover(p, sw, button)
    sw.mouse(button, True)
    sw.mouse(button, False)
    p.m(112, packed(*OUT))


def exercise(p, z, sources):
    plum, bean, focus, watch = sources
    m = Menu(z)
    capture(m, 'zy.png')
    m.chars('c')
    page(m, 294)
    m.click_at(102, 64)
    page(m, 146)
    m.chars('c489')
    capture(m, 'ready.png')
    m.click_at(110, 115)
    m.dismissed()
    wait(lambda: p.m(109)==1 and 0 < p.m(111) < 1000, 'Stopwatch reveal')
    wait(lambda: p.m(111)==1000 and watch.front(), 'Expanded stopwatch')
    check(not p.m(31) and p.m(53)==25 and not focus.front(), 'zy started or edited focus')
    wait(lambda: p.m(110)>=1, 'Elapsed second')
    passed('Started from zy menu. Original duration untouched, no focus window')
    m = Menu(p)
    capture(m, 'prune.png')
    m.chars('c25').key(ui.RETURN).dismissed()
    wait(lambda: p.m(31)==1 and p.m(40)==1000 and focus.front(), 'Concurrent timer')
    p.m(46, 16*60+26)
    p.m(113, 6*60+35)
    time.sleep(.38)
    a, b = separated(p, focus, watch)
    check(a.bottom <= p.m(9) and b.bottom <= z.m(9), 'Not above the grounded pets')
    for actor, source in [(p, focus), (z, watch)]:
        ink = source.grab()
        check(ink.x <= actor.m(8) <= ink.x+ink.image.width, 'Bar offset from pet at the edge')
    layer_image(sources, 'together.png', '#f6f2ef')
    passed('Two distinct timer HWNDs with non-overlapping hover controls above adjacent pets')
    m = Menu(z).chars('t')
    before = p.m(110)
    capture(m, 'running.png')
    wait(lambda: p.m(110)>before, 'Timing while menu stays open')
    m.click_at(155, 115)
    m.dismissed()
    check(p.m(109)==2 and p.m(31)==1, 'Menu paused the wrong timer')
    remaining, paused = p.m(30), p.m(110)
    wait(lambda: p.m(30) < remaining, 'Countdown while stopwatch paused')
    check(p.m(110)==paused, 'Elapsed while paused')
    m = Menu(z)
    capture(m, 'zy-paused.png')
    m.chars('t')
    capture(m, 'paused.png')
    m.click_at(166, 115)
    m.dismissed()
    wait(lambda: p.m(109)==1, 'Continue via menu')
    p.cmd(TOGGLE_TIMER)
    remaining = p.m(30)
    wait(lambda: p.m(110)>paused, 'Stopwatch while focus paused')
    check(p.m(31)==2 and p.m(30)==remaining, 'Prune countdown changed')
    p.cmd(TOGGLE_TIMER)
    passed('Menu and independent pause/resume, both directions')

    p.cmd(win.GRAVITY)
    p.cmd(win.PAUSE)
    area = win.monitors()[0]
    mid = (area.left+area.right)//2
    offset = round(154*win.get_dpi(p.hwnd)/96)
    move(p, (mid-offset, area.bottom-p.m(7)//2))
    move(z, (mid+offset, area.bottom-z.m(7)//2))
    time.sleep(.18)
    a, b = separated(p, focus, watch)
    check(abs(b.left+(b.right-b.left)*105/268-z.m(8))<=2, 'Stopwatch not centered over zy')
    layer_image(sources, 'timers.png', '#f6f2ef')
    p.m(113, 3600+12*60+45)
    hover(p, watch, PAUSE_BUTTON)
    time.sleep(.21)
    layer_image(sources, 'hours.png', '#22202b')
    p.cmd(win.PASS)
    wait(lambda: p.m(6)&2 and win.style(watch.front(), -20)&32, 'Stopwatch click-through')
    p.cmd(win.PASS)
    click(p, watch, PAUSE_BUTTON)
    wait(lambda: p.m(109)==2 and p.m(31)==1, 'Hover pause')
    time.sleep(.4)
    frames = p.m(116)
    time.sleep(.46)
    check(frames==p.m(116), 'Stationary paused bar redrew')
    click(p, watch, PAUSE_BUTTON)
    wait(lambda: p.m(109)==1 and p.m(110)>4365, 'Hover resume')
    passed('Anchoring, hours, click-through and control hit tests with pet animation paused')

    for dpi in (96, 120, 144, 192):
        p.m(45, dpi)
        p.m(115, dpi)
        for x, y in [(area.left+1, area.top+1), (area.right-1, area.bottom-1)]:
            move(p, (x, y))
            move(z, (x, y))
            time.sleep(.18)
            for b in separated(p, focus, watch):
                check(abs(b.right-b.left-268*dpi/96)<=1 and abs(b.bottom-b.top-40*dpi/96)<=1,
                      'Clock DPI mismatch')
        hover(p, watch, EXIT_BUTTON)
        p.m(112, packed(*OUT))
    p.m(45, 0)
    p.m(115, 0)
    passed('Work area, both corners, hover targets, 96/120/144/192 simulated DPI')

    p.cmd(SHOW)
    wait(lambda: hidden(p) and not watch.front(), 'Stopwatch follows hidden zy')
    elapsed = p.m(110)
    wait(lambda: p.m(110)>elapsed, 'Clock continues with zy hidden')
    # The hidden pet releases its layered bar. Look up the replacement HWND.
    watch.hwnd = None
    p.cmd(SHOW)
    wait(lambda: p.m(111)==1000 and watch.front(), 'Stopwatch restored')
    p.m(33)
    wait(lambda: p.m(31)==3, 'Original countdown completes')
    check(p.m(109)==1, 'Focus completion stopped stopwatch')
    p.cmd(CANCEL_TIMER)
    wait(lambda: not focus.front(), 'Focus bar closed')
    check(p.m(109)==1 and watch.front(), 'Stopwatch disappeared')
    move(z, (mid, area.bottom-z.m(7)//2))
    p.m(113, 41)
    time.sleep(.28)
    layer_image([bean, watch], 'zy-timer.png', '#f6f2ef')
    p.cmd(122)
    wait(lambda: p.m(31)==1 and p.m(40)==1000, 'Break started')
    click(p, watch, EXIT_BUTTON)
    wait(lambda: p.m(109)==0 and not watch.front(), 'Stopwatch closed')
    check(not p.m(110) and p.m(31)==1 and p.m(52), 'Closing stopwatch affected break')
    m = Menu(z).chars('t')
    m.click_at(100, 115)
    m.dismissed()
    check(p.m(109)==1 and p.m(110)<2, 'Stale time from previous run')
    m = Menu(z).chars('t')
    m.click_at(54, 115)
    m.dismissed()
    check(not p.m(109) and p.m(31)==1, 'Menu end did not preserve rest')
    passed('Hide/show, focus completion, rest, exit, fresh start, menu end')


def main():
    os.environ['PRUNE_OFFSCREEN'] = '1'
    check(win.set_dpi(-4), 'Test DPI awareness')
    ui.OUT = OUTDIR
    OUTDIR.mkdir(exist_ok=True, parents=True)
    with session(reset_on_exit=True) as p, ExitStack() as stack:
        z = reset(p)
        startup(p, z)
        p.m(1)
        p.cmd(248)
        z.cmd(2039)
        wait(lambda: p.m(21) and z.m(21), 'Grounded')
        check(p.m(49) and p.m(50) and p.m(114), 'Frame capture unavailable')
        sources = [Surface(p, 'Body', p.hwnd), Surface(p, 'Zy', z.hwnd),
                   Surface(p, 'Focus', title='Prune.Focus'),
                   Surface(p, 'Stopwatch', title='Prune.Stopwatch')]
        for source in sources:
            stack.callback(source.close)
        exercise(p, z, sources)


if __name__ == '__main__':
    main()
