"""Exercise an isolated Prune process. Only the foreground signal is injected.
No global keystrokes, game, desktop capture or changes to any real window.
"""
import os
import time
import psutil
from pathlib import Path
from world_gui_test import WorldSession, front, check, wait, settle, inside, win
from menu_test import Menu, ESC
from windows_test import TRAY, packed


def tray(p):
    m = object.__new__(Menu)
    m.proc, m.actor = p.proc, p
    for code in (0x7b, 0x205):
        p.post(p.hwnd, TRAY, 0, packed(code, 1))
        time.sleep(.08)
        if p.menu_window():
            break
    m.hwnd = wait(p.menu_window, 'tray popup accessible while hidden', 3)
    return m.settled()


def state(p,z):
    return [p.m(409),p.m(410),p.m(411),p.m(412),p.m(414),p.m(163),z.m(163)]


def shelter(p,z):
    wait(lambda:p.m(409) and p.m(414) and p.m(411)==0, 'game mode',3)
    check(p.m(163)==z.m(163)==3 and p.m(198)==3, 'sheltered residents')
    check(not p.m(196) and not p.m(413) and not p.m(179), 'room/input still active')


def release(p,z,mask):
    wait(lambda:not p.m(409) and not p.m(414), 'release after game closed',4)
    check(p.m(163)==3 and z.m(163)==3, 'exit should start from the room')
    start = time.monotonic()
    seen = [set(),set()]
    while time.monotonic()-start < 29:
        for i,a in enumerate((p,z)):
            seen[i].add(a.m(163))
        if all(a.m(163)==(0 if mask&(1<<i) else 3) for i,a in enumerate((p,z))):
            break
        time.sleep(.018)
    for i,a in enumerate((p,z)):
        if mask&(1<<i):
            check(4 in seen[i] and 5 in seen[i] and a.m(163)==0,
                  f'missing walk/door steps {seen}, {state(p,z)}')
        else:
            check(seen[i]=={3}, f'resident was forced to leave {seen}')
    print('PASS exit sites',seen,'seconds',round(time.monotonic()-start,1),flush=True)


def scenario(s):
    p,z=s.pet,s.zy
    out=Path('build/game-evidence')
    out.mkdir(exist_ok=True,parents=True)
    if p.m(26):p.cmd(112)
    p.m(1)
    s.collapse()
    settle(s,0)
    p.cmd(120)
    p.m(46,2)
    z.cmd(135)
    wait(lambda:(p.m(411)&24)==24,'both clocks')
    w=z.m(110)
    p.m(408,1)
    shelter(p,z)
    check(p.m(412)==3,'both desktop visitors remembered')
    prev=p.m(0),z.m(0),p.m(225)
    p.m(408,2)
    proc=psutil.Process(p.proc.pid)
    t0=time.monotonic()
    cpu=proc.cpu_times()
    time.sleep(3.3)
    elapsed=time.monotonic()-t0
    host=100*(sum(proc.cpu_times()[:2])-sum(cpu[:2]))/elapsed/psutil.cpu_count()
    check(p.m(31)==3 and z.m(110)-w>=3,'clocks lost time')
    p.m(218,3)
    shelter(p,z)
    check(prev==(p.m(0),z.m(0),p.m(225)),'unexpected hidden rendering')
    print('PASS task switch, finish hidden, no actor/room renders, sampled CPU %0.3f%%'%host,flush=True)
    p.cmd(124)
    z.cmd(134)
    p.m(408,1)
    time.sleep(.45)
    p.m(408,-1)
    release(p,z,3)

    # Real settings clicks and tray notifications through the cloaked child.
    wait(lambda:p.m(21) and z.m(21),'floor',5)
    m=Menu(z)
    m.click_at(115,229)
    m.settled().read_pixels().save(out/'settings.png')
    m.click_at(118,303)
    m.dismissed()
    shelter(p,z)
    check(p.m(410)==1,'missing manual lock')
    p.m(408,0)
    popup=tray(p)
    popup.read_pixels().save(out/'tray.png')
    popup.click_at(122,65)
    popup.dismissed()
    release(p,z,3)

    # Starting during the actual entrance, even while paused.
    p.m(204,1)
    wait(lambda:p.m(163) in (1,2),'real journey',4)
    p.cmd(win.PAUSE)
    p.m(408,1)
    shelter(p,z)
    check(p.m(412)==2 and p.m(6)&8,'pause or original home intent lost')
    p.m(408,0)
    wait(lambda:not p.m(409),'fullscreen ended while paused',4)
    check(p.m(163)==3 and z.m(163)==3 and p.m(6)&8,'paused residents left')
    p.cmd(win.PAUSE)
    release(p,z,2)
    # A separate room, changing game state while the player can see inside.
    s.open()
    settle(s,2)
    front(s)
    p.m(415,0)
    p.m(408,1)
    time.sleep(.55)
    check(not p.m(409) and p.m(411)&4,'opt-out ignored')
    p.cmd(137)
    shelter(p,z)
    p.m(415,1)
    p.cmd(137)
    shelter(p,z)
    check(not p.m(410) and p.m(409),'auto vs manual priority')
    p.m(408,-1)
    release(p,z,2)
    check(p.m(162)==2 and p.m(411)&4,'drawer state lost')
    print('PASS settings / tray, interruption, pause, consent, prior occupancy, drawer',flush=True)
    # A rapid user change must not leak handles or orphan the second occupant.
    p.m(415,0)
    handles = proc.num_handles()
    for _ in range(12):
        p.cmd(137)
        shelter(p,z)
        check(p.m(412)==2, 'lost pending return')
        p.cmd(137)
        wait(lambda:not p.m(409) and p.m(411)&4,'nest visible after override',3)
    growth = proc.num_handles()-handles
    check(growth<8, 'handles increased after consecutive overrides')
    print('PASS repeated overrides 12, handle delta',growth,flush=True)


if __name__=='__main__':
    os.environ['PRUNE_WORLD_TEST_SLOT']=str(time.time_ns()%4000000000+1)
    with WorldSession() as session:
        scenario(session)
