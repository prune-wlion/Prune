"""Run real timer, pointer and signal handlers in the private --verify process."""
import os
import time
import numpy as np

import windows_test as win
from windows_test import wait
from discovery_window_test import Discovery, Session, DOWN, MOVE, UP


def exercise(s):
    s.setup(pair=True, limit=96)
    p, z = s.pet, s.zy
    time.sleep(.8)
    assert p.m(326)==3
    p.m(87, 4)
    assert p.m(86, 1) in (1, 2)
    wait(lambda:p.m(95), 'wave',.44)
    wait(lambda: p.m(401)>40, 'crest relay', 1.4)
    time.sleep(.48)
    assert not p.m(401)
    print('PASS taskbar ripple response', flush=True)
    p.cmd(120)
    p.cmd(135)
    wait(lambda:p.m(31)==1 and p.m(109)==1, 'both timers started')
    p.m(113,3599)
    wait(lambda:p.m(397)<48, 'hour reaches zy', 2.2)
    assert p.m(406,1)
    p.cmd(win.RESET)
    time.sleep(.25)
    assert p.m(31)==1 and p.m(109)==1 and p.m(406)
    p.m(1)
    wait(lambda:p.m(405), 'reachable clocks', 4)
    for _ in range(2):
        for _ in range(6):
            assert p.m(86,1)
            time.sleep(.086)
        wait(lambda:p.m(394)>330, 'glance at timer within typing lull', 1.2)
        assert p.m(86,1)
        wait(lambda:p.m(394)<60, 'back to typing', .21)
    p.cmd(134)
    p.m(33)
    wait(lambda:p.m(396)<75 and p.m(28)==5, 'focus finish', 4)
    p.cmd(124)
    p.m(1)
    p.cmd(122)
    p.m(33)
    wait(lambda:p.m(395)<75 and p.m(28)!=5, 'break finish', 4)
    p.cmd(124)
    p.m(1)
    print('PASS hour, two running timers and exclusion across reset, two typing pauses, separate endings',flush=True)
    d = Discovery(s)
    time.sleep(.62)

    def orb():
        shot = s.sources['Body'].capture()
        if not shot:
            return
        img = np.asarray(shot.image()).astype('int16')
        y,x = np.nonzero((img[:,:,1]>img[:,:,0]+14)&(img[:,:,1]>img[:,:,2]+33)&(img[:,:,3]>175))
        if len(x)>23:
            return round(x.mean()+shot.left),round(y.mean()+shot.top)

    pt = wait(orb,'orb from own renderer')
    p.mouse(DOWN,pt)
    try:
        wait(lambda:p.m(400)>500,'pull at real orb',.55)
    finally:
        p.mouse(UP,pt)
    wait(lambda:p.m(402)==1,'witness saw orb')
    time.sleep(1.84)
    x,y = z.pos()
    pt = x,y+round(z.m(7)*.29)
    z.mouse(DOWN,pt)
    z.mouse(UP,pt)
    wait(lambda:z.m(402)==2,'witness saw skirt')
    time.sleep(1.84)
    z.mouse(DOWN,(x,y))
    z.mouse(UP,(x,y))
    wait(lambda:z.m(402)==0,'witness saw body')
    print('PASS pulled rendered ball, observer distinguished ball, skirt and body',flush=True)
    time.sleep(1.2)
    d.reset()
    d.tap(p,True)
    time.sleep(.07)
    d.tap(p,True,True)
    assert p.m(404)
    wait(lambda:p.m(398)>270, 'wind-up', .36)
    x,y = p.pos()
    p.mouse(DOWN,(x,y))
    try:
        p.mouse(MOVE,(x+14,y-30))
        time.sleep(.08)
        assert not p.m(404)
    finally:
        p.mouse(UP,(x+14,y-30))
    time.sleep(.72)
    assert not p.m(404) and p.m(102)<0
    print('PASS double-click charge, third press becomes drag',flush=True)
    d.reset()
    x,y = z.pos()
    z.mouse(DOWN,(x,y))
    try:
        z.mouse(MOVE,(x+20,y-110))
        wait(lambda:z.m(399)>300,'zy kicks',1)
        wait(lambda:z.m(399)<60,'zy settles',2)
        assert z.pos()==(x+20,y-110),z.pos()
        z.mouse(MOVE,(x-40,y-110))
        wait(lambda:z.m(399)>400,'zy kicks on reversal',1)
    finally:
        z.mouse(UP,(x-40,y-110))
    print('PASS zy settles without drift and kicks on reversal',flush=True)


if __name__ == '__main__':
    os.environ.update(PRUNE_OFFSCREEN="1", PRUNE_TEST_BUILD="1")
    assert win.set_dpi(-4)
    s = Session()
    try:
        exercise(s)
    finally:
        s.close()
