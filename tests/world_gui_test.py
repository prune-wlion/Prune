"""Native Side Nest interactions, using only our --verify child's messages and RGBA frames."""
from pathlib import Path
import ctypes as C
import math
import os
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from world_capture import WorldSession, check, wait, View, win

GRIP = 12  # nominal DIP, independently measured in the submitted physical crop
HOUSE, OPTIONS = 0, 2
DESKTOP, INSIDE = 0, 3


def pointer(s, message, x, y, buttons=0):
    """Send a client-pixel pointer event only to this verification child's room."""
    check(s.pet.owned(s.hwnd), "Lost room before pointer event")
    check(win.send(s.hwnd, message, buttons, win.packed(round(x), round(y)),
                   0x22, 2000, C.byref(C.c_size_t())), f"Room event {message:#x} timed out")


def right(s, x=68, y=237):
    _, sx, sy = s._layout()
    pointer(s, 0x204, x*sx, y*sy, 2)
    pointer(s, 0x205, x*sx, y*sy)


def room_menu_idle(s, alpha):
    wait(lambda: not s.pet.m(246) and s.pet.m(247)==alpha, "room menu transition", 4)


def settings_xy(s, x, y):
    # Controls stay at desktop DPI as the 3-D model grows. At minimum
    # size only, fit the 326 DIP panel plus a 10 DIP breathing space.
    r, sx, sy = s._layout()
    k = min(win.get_dpi(s.hwnd)/96, (r.right-r.left)/346)
    return 216+(x-163)*k/sx, 216+(y-130)*k/sy


def option(s, x, y):
    s.click(*settings_xy(s,x,y))
    room_menu_idle(s,1000 if s.pet.m(175)==OPTIONS else 0)


def page(s, k):
    check(k == OPTIONS, "Unknown room page")
    right(s)
    room_menu_idle(s,1000)
    s.click(141, 241)
    room_menu_idle(s,1000)
    check(s.pet.m(175) == k and s.pet.m(248)==1000, f"Page {k} not opened")


def point(s, x, y):
    r, sx, sy = s._layout()
    return round(r.left+sx*x), round(r.top+sy*y)


def inside(s, a, x, y):
    pt = point(s, x, y)
    a.mouse(0x201, a.pos())
    a.mouse(0x200, pt)
    a.mouse(0x202, pt)
    wait(lambda: a.m(163) == INSIDE, "drop into room", 4)


def front(s):
    """Verify the normal front view before using logical furniture coordinates."""
    wait(lambda: s.pet.m(162)==2 and not s.pet.m(202) and
         s.pet.m(203)==0 and s.pet.m(201)==0, "front-facing test pose", 5)


def settle(s, level):
    check(level in (0, 2), f"Unexpected drawer destination {level}")
    wait(lambda: s.pet.m(162) == level and not s.pet.m(195) and not s.pet.m(202)
         and s.nest.read_header()[5] == level,
         f"drawer resting in state {level}", 4)
    shot = s.nest.capture()
    r = s._bounds()
    check((r.left, r.top, r.right, r.bottom) ==
          (shot.left, shot.top, shot.left+shot.width, shot.top+shot.height),
          "Published crop disagrees with physical HWND bounds")
    return r.top, shot.height, r.right


def placement(s, level):
    """A fresh launch knows the saved integer percent, not the old sub-percent hint."""
    top, height, right_edge = settle(s, level)
    work = win.monitors()[0]
    span = work.bottom-work.top-height
    expected = work.top + span*s.pet.m(190)//100
    check(right_edge == work.right and span >= 0 and abs(top-expected) <= 1,
          f"Stored height {s.pet.m(190)}% expected y={expected}, got {top}")
    return top, height, right_edge


def check_grip(crop, width=432, side=1):
    """Only a waving stem and leaves occupy the narrow, transparent crop."""
    check(abs(crop.width-GRIP*crop.height/width)<=1, f"Expected a 12 DIP vine, got {crop.size}")
    alpha = crop.getchannel("A")
    painted = sum(v>=96 for v in alpha.getdata())
    check(.11 < painted/(crop.width*crop.height) < .72, "Closed strip should be mostly air")
    check(sum(any(alpha.getpixel((x,y))>=64 for x in range(crop.width))
              for y in range(crop.height)) > .90*crop.height, "Missing vine")
    green = sum(g>r and g>b and a>112 for r,g,b,a in crop.getdata())
    check(green>.65*painted, "Vine is not predominantly green")


def approach(s, y=216, inward=20):
    """Only inject coordinates into our --verify process, never move the real cursor."""
    r, scale, _ = s._layout()
    sign = s.pet.m(199)
    at = r.left if sign<0 else r.right
    unit = (r.bottom-r.top)/s.pet.m(186)
    pos = round(at - sign*inward*unit), round(r.top + y*scale)
    s.pet.m(220, win.packed(*pos))
    wait(lambda:s.pet.m(221)==1000 and abs(s.pet.m(223)-216*scale)<2, 'turned ring', 2)
    r=s._bounds()
    x=s.pet.m(222)
    return ((r.right-r.left-x if sign>0 else x)/scale,s.pet.m(223)/scale)


def away(s, wait_hidden=True):
    s.pet.m(220, win.packed(-30000,-30000))
    if wait_hidden:
        wait(lambda:s.pet.m(221)==0 and s.nest.read_header()[1]<=GRIP*s.grab().height/s.pet.m(186)+1, "folded ring", 2)


def tug(s,dx,dy=0):
    x,y=approach(s)
    s.drag(x,y,x+dx,y+dy)
    away(s, not s.pet.m(162))


def check_frame(full):
    """Check the square shell and continuous interior on the native alpha channel."""
    alpha = full.getchannel("A")
    w, h = full.size
    for x,y in ((0,0),(w-1,0),(0,h-1),(w-1,h-1)):
        check(alpha.getpixel((x,y))==0, "Outside of rounded rail not transparent")
    for x,y in ((8,8),(424,8),(8,424),(424,424)):
        check(alpha.getpixel((round(w*x/432),round(h*y/432)))>120, "Missing corner joint")
    for x, y in ((12,216), (420,216), (216,12), (216,420)):
        check(alpha.getpixel((round(w*x/432), round(h*y/432))) > 120,
              f"Missing room edge near {(x,y)}")
    pane = alpha.crop((round(w*180/432), round(h*97/432), round(w*252/432), round(h*143/432)))
    check(pane.getextrema()[0] > 0, "Hole in upper room")
    for y in (10,420):
        row=alpha.crop((round(w*.04), round(h*y/432),round(w*.96), round(h*y/432)+1))
        check(row.getextrema()[0]>0, "Gap along structural beam")


def seated(p, z):
    return (p.m(163) == z.m(163) == INSIDE and p.m(164) == 14 and z.m(164) == 11 and
            abs(p.m(183)-397) <= 1 and abs(z.m(183)-153) <= 1 and not p.m(194) and not z.m(194))


def grip(s):
    p = s.pet
    p.m(171, 0)
    p.m(172, 12)
    s.collapse()
    initial = placement(s, 0)
    check_grip(s.grab())
    before = p.m(190)
    # Pull from the physical middle of the grip. A vertical pull must not open it.
    s.drag(4,216,-132,216)
    check(p.m(162)==0 and not p.m(224),"invisible handle was draggable")
    x,y=approach(s)
    s.click(x,y)
    check(p.m(162)==0,"tap should not open the room")
    s.drag(x,y-50,x-135,y-50)
    check(p.m(162)==0,"missed handle should not open the room")
    tug(s,0,-90)
    up = settle(s, 0)
    mid = p.m(190)
    check(mid < before and up[0] < initial[0], "Vertical move upwards")
    tug(s,0,64)
    fixed = settle(s, 0)
    end = p.m(190)
    check(end > mid and fixed[0] > up[0] and fixed[1:] == initial[1:], "Vertical move downwards")
    closed = s.grab()
    check_grip(closed)
    s.snapshot("handle")
    tug(s,-208)
    check(settle(s, 2) == fixed and p.m(190) == end, "A horizontal pull changed the height")
    front(s)
    full = s.grab()
    s.snapshot("init")
    check(abs(full.height-full.width) <= 1 and p.m(186)==432, "Scaled square room at default size")
    check(abs(closed.width-GRIP*full.width/432) <= 1, "Vine must use 12 DIP at default size")
    check_frame(full)
    print(f"PASS vertical drags {before}% -> {mid}% -> {end}%, "
          f"closed grip {closed.width}px, open width {full.width}px, "
          f"height {full.height}px fixed, clean corners and continuous interior", flush=True)


def handoff(s):
    p, z = s.pet, s.zy
    front(s)
    sofa, bed = p.m(189, 3), p.m(189, 0)
    s.click(bed, 142)
    time.sleep(.28)
    check(p.m(163) == z.m(163) == DESKTOP, "Furniture summoned a desktop pet")
    inside(s, p, sofa, 400)
    inside(s, z, bed, 142)
    wait(lambda: seated(p, z), "seated on sofa and bed", 7)
    check(p.m(174) > 0 and z.m(174) > 0 and p.m(198) == 3, "Resident occupancy")
    s.snapshot("both")
    for a in (p, z):
        _, sx, sy = s._layout()
        # The menu runs a nested message loop. Posting lets us dismiss that loop.
        hit = win.packed(round(sx*a.m(182)), round(sy*(a.m(183)-22)))
        p.post(s.hwnd, 0x204, 2, hit)
        p.post(s.hwnd, 0x205, 0, hit)
        menu = wait(p.menu_window, "resident menu under child PID", 4)
        wait(lambda: p.m(18), "resident menu loop")
        time.sleep(.14)
        p.post(menu, 0x100, 27)
        wait(lambda: not p.m(18), "resident menu dismissed", 4)
        check(p.m(175) == HOUSE, "Resident menu should not navigate away from the room")
    print("PASS direct drops, seats and resident context menus", flush=True)
    for a, other, expected, outside in ((p, z, INSIDE, -108), (z, p, DESKTOP, -178)):
        s.drag(a.m(182), a.m(183)-24, outside, 216, .58)
        wait(lambda: a.m(163) == DESKTOP and win.visible(a.hwnd), "desktop pet revealed")
        check(not p.m(197) and other.m(163) == expected, "Unexpected second occupant or orphaned drag")
        if a is p:
            s.snapshot("exit")
    check(p.m(198) == 0, "Room retained desktop actors")
    print("PASS independent drag-out and capture release", flush=True)


def controls(s):
    p = s.pet
    front(s)
    original = p.m(189,9)
    s.drag(original+8,403,original+40,403,.44)
    check(p.m(189,9)==original, "Furniture editing entry should be removed")
    page(s, OPTIONS)
    s.snapshot("settings")
    width, height, auto = p.m(186), p.m(190), p.m(192)
    option(s,286,86)
    check(p.m(186) == width+32, "Increase room width")
    work = win.monitors()[0]
    scale = min((work.right-work.left-8)/432, (work.bottom-work.top-8)/432,
                p.m(186)*win.get_dpi(s.hwnd)/96/432)
    wait(lambda: abs(s.nest.read_header()[2]-432*scale) <= 1, "resize submitted")
    for i in (2,3,0,1):
        option(s,141+46*i,133)
        check(p.m(251)==i and p.m(192)==bool(i),"Direct door frequency selection")
    check(p.m(192)==auto and p.m(190)==height,"Unchanged grip placement")
    for i in (2,0,1):
        option(s,149+62*i,180)
        check(p.m(249)==i,"Direct quality selection")
    original=p.m(250)
    for state in (1-original,original):
        option(s,284,227)
        check(p.m(250)==state,"Fullscreen switch")
    option(s,293,30)
    check(p.m(175)==HOUSE,"Close settings")
    fixed = placement(s, 2)
    # The second and final menu entry retracts the full room.
    right(s)
    room_menu_idle(s,1000)
    s.click(141,281)
    check(settle(s, 0) == fixed, "Context menu retract")
    check_grip(s.grab(), p.m(186))
    right(s, 4, 216)
    check(settle(s,0)==fixed and p.m(175)==HOUSE, "Closed vine must not open settings")
    tug(s,-120)
    check(settle(s,2)==fixed,"Ring opens resized room")
    s.drag(4, 216, 140, 216)
    check(settle(s, 0) == fixed, "Right pull must retract at unchanged height")
    s.click(4, 216)
    check(settle(s, 0) == fixed, "Clicking a leaf must not open the room")
    tug(s,-120)
    check(settle(s, 2) == fixed, "Drag must reopen at unchanged height")
    front(s)
    print("PASS two room menu entries, fixed furniture, width, frequency, "
          "autonomous opening and ring-only pull", flush=True)


def stats(s):
    p = s.pet
    return [p.m(k) for k in (174, 184, 185, 186, 190, 191, 192)] + [p.m(189, 9), s.zy.m(174)]


def verify():
    os.environ["PRUNE_WORLD_TEST_SLOT"] = str(time.time_ns() % 4000000000 + 1)
    s = WorldSession().setup()
    try:
        if s.pet.m(26):
            s.pet.cmd(112)
        grip(s)
        handoff(s)
        controls(s)
        inside(s, s.pet, 277, 360)
        check(s.pet.m(183) == 412, "Direct drop on the main floor")
        s.pet.m(181)
        expected = stats(s)
        position = placement(s, 2)
    finally:
        s.close(reset=False)
    with WorldSession() as s:
        observed = stats(s)
        check(observed == expected and s.pet.m(163) == INSIDE and s.zy.m(163) == DESKTOP,
              f"Restart {expected} vs {observed}")
        check(placement(s, 0) == position, "Restored closed height and position")
        s.open()
        check(placement(s, 2) == position, "Restored open height and position")
        front(s)
        print("PASS restart retained height, layout, settings, visits and resident", observed)


if __name__ == "__main__":
    verify()
