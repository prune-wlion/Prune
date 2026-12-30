"""Measure actual submitted popup alpha, height and Side Nest transitions.

Only the isolated Prune --verify process is addressed. Sampling is on the
client, not a DWM refresh-rate measurement. No screenshots of other apps.
"""
import ctypes as C
from pathlib import Path
import statistics
import sys
import time
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import record_world as rw
import world_capture as wc
import menu_test as ui
from world_gui_test import right, room_menu_idle, pointer, settings_xy, option, page, OPTIONS
from windows_test import wait


def trace(name, sample, target, rising=True, minimum=4):
    start=time.perf_counter()
    values=[]
    while time.perf_counter()-start<3:
        value=sample()
        if value is not None and (not values or value!=values[-1][1]):
            values.append((time.perf_counter(),value))
            if value==target:
                break
        time.sleep(.001)
    series=[b for _,b in values]
    rw.check(len(series)>=minimum and series[-1]==target and
             series==sorted(series,reverse=not rising),f"Discontinuous {name}: {series}")
    intervals=[(b[0]-a[0])*1000 for a,b in zip(values,values[1:])]
    print(f"PASS {name}: {len(series)} distinct values, median observed interval "
          f"{statistics.median(intervals):.1f} ms, max {max(intervals):.1f} ms, {series}",flush=True)
    return series


def read_alpha(source):
    gen,w,h,*_=source.read_header()
    if gen<=0 or gen&1 or w<=0 or h<=0:
        return None
    a=C.c_ubyte.from_address(source.addr+source.header.size+4*(w*(h//2)+w//2)+3).value
    if gen==source.read_header()[0]:
        return a


def pet(actor,name):
    menu=ui.Menu(actor,wait_open=False)
    source=wc.NestSurface(actor,"Menu")
    def height():
        seq,_,h,*_=source.read_header()
        if seq>0 and not seq&1:
            return h
    try:
        opening=trace(name+" opacity (open)",lambda:read_alpha(source),255)
        rw.check(opening[0]<130,"First visible sample too opaque")
        menu.settled()
        w,h=menu.size()
        root=menu.bounds()
        x,y=actor.pos()
        rw.check(root.bottom<=y-actor.m(7)//2 or root.top>=y+actor.m(7)//2 or
                 root.left>=x+actor.m(7)//2 or root.right<=x-actor.m(7)//2,
                 "Popup overlaps its owner on the taskbar")
        menu.click_at(115,229)
        trace(name+" settings height",height,round(ui.OPTIONS_HEIGHT*w/228+.0001))
        menu.settled()
        prefs=menu.bounds()
        rw.check(max(abs(root.left-prefs.left),min(abs(root.top-prefs.top),abs(root.bottom-prefs.bottom)))<=1,
                 "Lost the opening edge")
        menu.key(ui.BACK)
        trace(name+" back",height,h,False)
        menu.settled().key(ui.ESC)
        trace(name+" opacity (close)",lambda:read_alpha(source),0,False)
    finally:
        source.close()
    menu.dismissed()
    menu=ui.Menu(actor,wait_open=False)
    source=wc.NestSurface(actor,"Menu")
    try:
        wait(lambda: 15<(read_alpha(source) or 0)<200,"interrupt during reveal")
        menu.key(ui.ESC)
        fade=trace(name+" interrupted",lambda:read_alpha(source),0,False,2)
        rw.check(fade[0]<255,"interruption flashed a fully open panel")
    finally:
        source.close()
    menu.dismissed()


def event(s,x,y,kind):
    _,a,b=s._layout()
    pointer(s,kind,x*a,y*b,int(kind==0x201))


def room(s):
    s.open()
    p=s.pet
    print("Nest DPI",wc.win.get_dpi(s.hwnd),flush=True)
    right(s)
    trace("room opacity (open)",lambda:p.m(247),1000)
    event(s,140,240,0x200)
    wait(lambda:p.m(252)==1,"settings hover")
    pointer(s,0x2a3,0,0)
    wait(lambda:p.m(252)==0,"hover cleared on mouse leave")
    event(s,140,240,0x201)
    event(s,140,280,0x202)
    rw.check(p.m(175)==0 and p.m(162)==2,"release on a different row activated stow")
    event(s,140,240,0x201)
    event(s,140,240,0x202)
    trace("room sheet",lambda:p.m(248),1000)
    room_menu_idle(s,1000)
    a,b=settings_xy(s,293,30)
    event(s,a,b,0x201)
    event(s,a,b,0x202)
    trace("room opacity (close)",lambda:p.m(247),0,False)
    # All four corners must still allow opening a contained popup.
    for x,y in ((28,28),(404,28),(28,404),(404,404)):
        right(s,x,y)
        room_menu_idle(s,1000)
        pointer(s,0x100,0,0,27)
        room_menu_idle(s,0)
        rw.check(p.m(162)==2,"Escape also collapsed the room")
    p.cmd(wc.win.PAUSE)
    page(s,OPTIONS)
    option(s,293,30)
    rw.check(p.m(6)&8,"menu changed manual pause")
    p.cmd(wc.win.PAUSE)
    p.m(172,23)
    page(s,OPTIONS)
    for _ in range(4):
        option(s,136,86)
    rw.check(p.m(186)==320,"smallest width")
    s.snapshot("settings-night-small")
    option(s,282,133)
    rw.check(p.m(251)==3,"small option hit")
    for _ in range(9):
        option(s,286,86)
    rw.check(p.m(186)==600,"largest width")
    option(s,148,180)
    rw.check(p.m(249)==0,"large option hit")
    s.snapshot("settings-night-large")
    option(s,293,30)
    print("PASS corner positioning, hover, mismatched release, Escape, pause, 320 and 600 DIP controls")


if __name__=="__main__":
    with rw.prepare() as s:
        pet(s.pet,"Prune")
        pet(s.zy,"zy")
        room(s)
