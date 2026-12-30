"""Exercise actual mouse gestures on one isolated square Side Nest.

    python -B tests/world_orbit_test.py

Use client messages for our own --verify HWND. No desktop capture, global
mouse injection, foreground changes or interaction with other processes.
"""

import math
import os
import sys
import time
from itertools import product

sys.dont_write_bytecode = True
from PIL import ImageChops, ImageStat
from world_gui_test import GRIP, approach, tug, away, WorldSession, check, check_grip, front, pointer, settle, wait, win

LEFT, FLOAT, RIGHT = -1, 0, 1
MOVE, DOWN, UP, DOUBLE = 0x200, 0x201, 0x202, 0x203
CORNERS = ((30, 30), (402, 30), (30, 402), (402, 402))
FRAME = (216, 12)


def rect(s):
    r = s._bounds()
    return r.left, r.top, r.right, r.bottom


def angle(s):
    return s.pet.m(203)/1000


def pitch(s):
    return s.pet.m(201)/1000


def orientation(s):
    return angle(s), pitch(s)


def lens(yaw, pitch=0):
    """Independent projection of native 3D hit landmarks in room units."""
    c, d = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    t = min(1., max(abs(yaw), pitch)/35)
    u = t*t*(3-2*t)
    pitch = math.radians(pitch)
    cy, sy = math.cos(pitch), math.sin(pitch)

    def raw(x, y, z):
        depth = c*z-d*x
        m = 1/(1-u*(cy*depth-sy*y)/1750)
        return m*(c*x+d*z), m*(cy*y+sy*depth)

    # Fit all eight vertices with the same padding as src/nest_camera.h.
    span = max(abs(q) for v in product((-216, 216), repeat=3) for q in raw(*v))
    scale = 216/max(216, span)

    def project(x, y, z):
        a, b = raw(x-216, y-216, z)
        return 216+scale*a, 216+scale*b
    return project


def stationary(s):
    p = s.pet
    wait(lambda: not p.m(202) and not p.m(195), "end of rotation and drawer motion", 5)
    yaw, up = orientation(s)
    check(abs(yaw) <= 180.05 and -.05 <= up <= 90.05,
          f"Settled angles out of range: {yaw:g}°, {up:g}°")
    return yaw


def visible(s, points):
    """A layered HWND passes clicks on transparent pixels to the desktop."""
    alpha = s.grab().getchannel("A")
    for x, y in points:
        px, py = round(x*alpha.height/432), round(y*alpha.height/432)
        if 0 <= px < alpha.width and 0 <= py < alpha.height and alpha.getpixel((px, py)) >= 128:
            return x, y
    raise AssertionError("No visible mouse target on the expected section of the frame")


def corner_at(s, index):
    """Use the actual back-beam or front-plinth joint at the current view."""
    yaw, up = orientation(s)
    if not yaw and not up:
        return visible(s, [CORNERS[index]])
    project = lens(yaw, up)

    def targets():
        # Depth order changes with both angles. Prefer the requested joint,
        # then try the others if its silhouette is hidden.
        for j in (index, index ^ 1, index ^ 2, index ^ 3):
            x = 412 if j & 1 else 20
            y, z = (414, 175) if j & 2 else (20, -205)
            for dx, dy, dz in ((0,0,0), (0,-6,0), (0,6,0), (6,0,0), (-6,0,0),
                               (0,0,6), (0,0,-6), (0,0,12)):
                yield project(x+dx, y+dy, z+dz)
        yield from CORNERS

    return visible(s, targets())


def reset(s):
    # Model WM_LBUTTONDBLCLK in the normal down/up/double/up sequence.
    _, sx, sy = s._layout()
    x, y = corner_at(s, 2 if angle(s)>=0 else 3)
    for msg, held in ((DOWN, 1), (UP, 0), (DOUBLE, 1), (UP, 0)):
        pointer(s, msg, x*sx, y*sy, held)
    front(s)


def rotate(s, corner, dx, seconds=.24, dy=0):
    """Release at speed, sample both true angles on each side of mouse-up."""
    fixed = rect(s)
    start = orientation(s)
    _, sx, sy = s._layout()
    x, y = visible(s, [corner])
    initial = s.grab().convert("RGBa").resize((108, 108))
    pointer(s, DOWN, x*sx, y*sy, 1)
    began = time.perf_counter()
    active = False
    try:
        while True:
            u = min(1., (time.perf_counter()-began)/seconds)
            pointer(s, MOVE, (x+dx*u)*sx, (y+dy*u)*sy, 1)
            active = active or bool(s.pet.m(202))
            if u >= 1:
                break
            time.sleep(.012)
        held = orientation(s)
    finally:
        pointer(s, UP, (x+dx)*sx, (y+dy)*sy)
    trace = [orientation(s)]
    while s.pet.m(202) and time.perf_counter()-began < 4:
        time.sleep(.012)
        trace.append(orientation(s))
    stationary(s)
    final = orientation(s)
    trace.append(final)
    check(rect(s) == fixed and s.pet.m(162)==2 and s.pet.m(199)==FLOAT,
          "Rotating a corner moved or folded the room")
    check(active and math.dist(final, start) > .5, f"Corner {corner} did not rotate")
    # Away from the soft stops, the two axes are independent even on a diagonal.
    expected = start[0]+dx*.30, start[1]+dy*.32
    if dx:
        check(abs(math.remainder(held[0]-expected[0],360)) <= 1, f"Held yaw {held[0]} vs {expected[0]}")
    if 0 <= expected[1] < 80:
        check(abs(held[1]-expected[1]) <= 1, f"Held pitch {held[1]} vs {expected[1]}")
    if not dx:
        check(abs(final[0]-start[0]) < .1, "Vertical gesture leaked into yaw")
    if not dy:
        check(abs(final[1]-start[1]) < .1, "Horizontal gesture leaked into pitch")
    check(all(abs(a)<=180.05 and -1.51<=b<=91.51 for a,b in trace+[held]),
          "Camera escaped the soft stops")
    current = s.grab().convert("RGBa").resize(initial.size)
    difference = ImageStat.Stat(ImageChops.difference(initial, current)).mean
    check(max(difference[:3]) > 2, f"Camera moved but the actual room image did not change: {difference}")
    drift = max(math.dist(v, held) for v in trace)
    print(f"corner=({x:.1f},{y:.1f}) yaw/pitch start={start} held={held} "
          f"settled={final} post-release change={drift:.2f}", flush=True)
    return final[0], drift


def move(s, left, top, seconds=.58):
    """Move a full house by its top frame to the requested native screen origin."""
    r, sx, sy = s._layout()
    yaw, up = orientation(s)
    if yaw or up:
        project = lens(yaw, up)
        # At a flat side view the back beam is end-on, within a corner hit
        # target. Grip the center of the corresponding side beam instead.
        if abs(yaw)>65 and up<35:
            x, y = visible(s, (project(424 if yaw>0 else 8, v, z)
                               for v in (12, 18, 8) for z in (0, 8, -8)))
        else:
            x, y = visible(s, (project(u, v, z) for z in (-205, -196, -213)
                               for v in (12, 18, 22, 8) for u in (216, 208, 224)))
    else:
        x, y = visible(s, [FRAME])
    s.drag(x, y, x+(left-r.left)/sx, y+(top-r.top)/sy, seconds)


def travel(s, work, fx, fy):
    r = s._bounds()
    w, h = r.right-r.left, r.bottom-r.top
    dx, dy = work.right-work.left-w, work.bottom-work.top-h
    check(dx > 100 and dy >= 0, "This work area has insufficient horizontal travel")
    left, top = work.left+round(dx*fx), work.top+round(dy*fy)
    before = orientation(s)
    move(s, left, top)
    settle(s, 2)
    a, b, c, d = rect(s)
    check(s.pet.m(199) == FLOAT and (c-a, d-b) == (w, h), "Undocked room is not full size")
    # A freshly restored position can have half a percentage point of rounding.
    check(abs(left-a) <= 2+dx*.005 and abs(top-b) <= 2+dy*.005,
          f"Expected floating near {(left, top)}, got {(a, b)}")
    check(math.dist(orientation(s),before) <= .55, "Moving by the upper frame rotated the camera")
    print(f"PASS floating origin {(a,b)}, {w}×{h}px, yaw/pitch {orientation(s)}", flush=True)


def dock(s, work, side):
    """Both docks must face forward before the door wall slides toward the edge."""
    yaw, up = orientation(s)
    check(abs(yaw)>20 and up>5, "Docking test requires an oblique and raised view")
    a, b, c, d = rect(s)
    width = c-a
    left = work.left+8 if side == LEFT else work.right-width-8
    move(s, left, b)
    p = s.pet
    trace = []
    t0 = time.perf_counter()
    while time.perf_counter()-t0 < 5:
        l, t, r, bottom = rect(s)
        trace.append((time.perf_counter()-t0, r-l, angle(s), pitch(s), p.m(202)))
        if p.m(199)==side and p.m(162)==0 and not p.m(195) and not p.m(202):
            break
        time.sleep(.009)
    settle(s, 0)
    check(p.m(199) == side, f"Unexpected dock: {p.m(199)}")
    left, top, right, bottom = rect(s)
    check(left==work.left if side==LEFT else right==work.right, "Dock did not align to work area")
    check(abs(right-left-GRIP*width/432) <= 1 and bottom-top == d-b, "Incorrect docked grip dimensions")
    spinning = [f for f in trace if f[1] == width and f[4]]
    sliding = [f for f in trace if right-left+2 < f[1] < width-2]
    check(spinning and sliding, "Missing angle reset or sliding transition")
    wrong_pose = next((f for f in sliding if f[2:4] != (0, 0)), None)
    check(wrong_pose is None, f"Expected zero yaw and pitch before sliding, got {wrong_pose}")
    check(orientation(s) == (0, 0), "Stowing the room must keep its doorway facing the desktop")
    check_grip(s.grab(), side=side)
    print(f"PASS dock={side} first crop after {sliding[0][0]*1000:.0f} ms, "
          f"{len(spinning)} observed turning samples, final grip={(left,top,right,bottom)}", flush=True)
    tug(s,-side*205)
    settle(s, 2)
    l, t, r, b = rect(s)
    check(p.m(199)==side and r-l==width and (t,b)==(top,bottom) and
          (l==work.left if side==LEFT else r==work.right), "Reopening moved the anchor")
    front(s)


def tear_off(s, work, side):
    """A single held press must go from a clipped entry to a moving free room."""
    s.collapse()
    settle(s, 0)
    check(s.pet.m(199)==side, "Wrong starting dock for tear-off")
    check_grip(s.grab(), side=side)
    left, top, right, bottom = rect(s)
    grip = right-left
    full = bottom-top
    k = full/432
    space = work.right-work.left-full
    extra = min(round(178*k), round(space*.72))
    check(extra >= 54*k, "Not enough free space for a full tear-off")
    u,v=approach(s)
    bounds=s._bounds()
    x0,y=round(bounds.left+u*k),round(bounds.top+v*k)
    edge = work.left if side==LEFT else work.right
    # Keep coordinates in native screen pixels. Recompute the client origin
    # for every event, including mouse-up after the HWND itself has moved.
    def send(msg, distance):
        l, t, _, _ = rect(s)
        pointer(s, msg, x0-side*distance-l, y-t, 0 if msg==UP else 1)

    def held_position(distance):
        width = min(full, grip+distance)
        offset = max(0, grip+distance-full)
        expected_left = edge+offset if side==LEFT else edge-offset-width

        def matches():
            l, t, r, b = rect(s)
            return (abs(l-expected_left)<=3 and abs(r-l-width)<=1
                    and abs(t-top)<=1 and abs(b-bottom)<=1)

        wait(matches, f"held pull dx={-side*distance}px to x={expected_left}, w={width}", .9)
        return rect(s)

    path = []
    distance = 0
    send(DOWN, distance)
    try:
        for target in ((full-grip)//2, full-grip+round(extra*.6), full-grip+extra):
            start = distance
            steps = max(6, round((target-start)/k/6))
            for i in range(1, steps+1):
                distance = start+round((target-start)*i/steps)
                send(MOVE, distance)
                time.sleep(.011)
            path.append(held_position(distance))
    finally:
        send(UP, distance)
        away(s,False)
    settle(s, 2)
    front(s)
    check(s.pet.m(199)==FLOAT, "Tear-off snapped back to its original dock")
    check((path[1][0]-path[2][0])*side>10*k, "The room stopped following at full width")
    check(max(abs(a-b) for a,b in zip(rect(s), path[-1])) <= 2+.005*space,
          f"Floating room jumped on release, held {path[-1]} vs released {rect(s)}")
    print(f"PASS tear-off side={side} one pull {-side*distance}px held={path} "
          f"released={rect(s)}", flush=True)


def prepare(s):
    if s.pet.m(26):
        s.pet.cmd(112)
    s.pet.m(171, 0)
    s.pet.m(172, 12)


def verify():
    os.environ["PRUNE_WORLD_TEST_SLOT"] = str(time.time_ns() % 4000000000 + 1)
    s = WorldSession().setup()
    try:
        prepare(s)
        work = win.monitors()[0]
        s.open()
        settle(s, 2)
        front(s)
        check(s.pet.m(199)==RIGHT, "Initial right dock")
        travel(s, work, .4, .33)
        travel(s, work, .6, .62)
        # A blank wall no longer detaches or rotates the room.
        fixed = rect(s)
        s.drag(218, 120, 258, 134)
        check(rect(s) == fixed and stationary(s)==0, "Interior drag moved the room")
        front(s)
        traces = []
        for corner in CORNERS:
            reset(s)
            direct = 1 if corner[0] < 216 else -1
            traces.append(rotate(s, corner, 44*direct, .16))
        check(max(drift for _, drift in traces) > .3, "No measurable release inertia on any corner")
        reset(s)
        slow_end, slow_drift = rotate(s, CORNERS[0], 44, .95)
        check(slow_drift<max(d for _,d in traces), "Slow and fast coasting indistinguishable")
        print(f"PASS slow coast {slow_drift:.2f} deg vs fast {traces[0][1]:.2f} deg",flush=True)
        reset(s)
        # Pull the upper joint down. Return from the raised view by pulling
        # a currently visible lower corner up, never a transparent pixel.
        _, vertical_drift = rotate(s, CORNERS[0], 0, .25, dy=92)
        check(pitch(s)>29 and vertical_drift>.3, "No positive pitch or vertical inertia")
        rotate(s, corner_at(s, 3), 0, .46, dy=-248)
        front(s)
        rotate(s, CORNERS[1], 0, .48, dy=333)
        check(abs(pitch(s)-90)<.4, "Could not reach the overhead view")
        s.snapshot("orbit-top")
        reset(s)
        extremes = set()
        for corner, side in ((CORNERS[0], LEFT), (CORNERS[3], RIGHT)):
            reset(s)
            yaw, _ = rotate(s, corner, -side*344, .44)
            check(abs(yaw)>98, f"Stuck at the old side limit {yaw}")
            extremes.add(1 if yaw>0 else -1)
            turn=0
            for sweep in range(4):
                before=angle(s)
                yaw,_=rotate(s,corner_at(s,2),-side*300,.53,dy=55 if sweep==0 else 0)
                delta=math.remainder(yaw-before,360)
                check(-side*delta>81, f"Unexpected stop {before} to {yaw}")
                turn+=abs(delta)
                if sweep==0:s.snapshot("orbit-rear-"+str(side))
            check(turn>360, "Cannot turn continuously")
            print(f"PASS direction {-side}, continuous orbit {turn:.1f} degrees",flush=True)
            reset(s)
            # Dock from the opposite-facing side to observe the entire turn.
            rotate(s, CORNERS[0 if side==LEFT else 1], -side*106, .68, dy=63)
            dock(s, work, side)
            tear_off(s, work, side)
            travel(s, work, .52, .4 if side==LEFT else .54)
        check(extremes == {-1, 1}, f"Yaw limits {extremes}")
        reset(s)
        rotate(s, CORNERS[1], -83, dy=47)
        saved = rect(s)
        check(abs(angle(s))>1 and pitch(s)>1, "Both axes must be nonzero before restart")
        s.snapshot("orbit-floating")
        s.pet.m(181)
    finally:
        s.close(reset=False)
    with WorldSession() as s:
        prepare(s)
        settle(s, 2)
        front(s)
        check(s.pet.m(199)==FLOAT,
              "Expected restored floating position with the camera reset")
        l, t, r, b = rect(s)
        w, h = r-l, b-t
        dx, dy = work.right-work.left-w, work.bottom-work.top-h
        check(w==saved[2]-saved[0] and h==saved[3]-saved[1] and
              abs(l-saved[0])<=dx*.005+2 and abs(t-saved[1])<=dy*.005+2,
              f"Restored bounds {(l,t,r,b)} vs {saved}")
        print(f"PASS floating restart at {(l,t)}, front-facing camera", flush=True)


if __name__ == "__main__":
    verify()
