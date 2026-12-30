"""Check actual green-orb pixels, the larger hit area and the passing window."""
import sys
import time
from pathlib import Path
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from record_bean import Session, check, win, wait, duo, DOWN, UP


def measure(shot, height):
    r, g, b, a = np.asarray(shot.image,dtype=np.int16).transpose(2, 0, 1)
    y, x = ((g > r+4) & (g > b+30) & (a > 127)).nonzero()
    check(len(x), "Missing orb pixels")
    width = int(x.max()-x.min())+1
    diameter = .166*1.25*height
    check(abs(width-diameter) <= 1.2, f"Diameter {width} / expected {diameter}")
    return width, (int(shot.x+x.max()), int(shot.y+round(y.mean())))


def run(limit):
    s=Session()
    try:
        s.setup(False,limit=limit)
        p=s.pet
        p.cmd(win.PAUSE)
        time.sleep(.1)
        shot=s.sources["Body"].grab()
        width,edge=measure(shot,s.unit)
        # Use an interior pixel between the new and former radii.
        point=(edge[0]-1,edge[1])
        check(p.send(0x84,0,win.packed(*point))==1, "New edge has no hit target")
        p.cmd(win.PAUSE)
        p.mouse(DOWN, point)
        p.mouse(UP, point)
        check(p.m(5)==9,"Click on larger orb failed to trigger Happy")
        p.cmd(duo.PASS_BALL)
        wait(lambda:p.m(39), "passing orb", 8)
        ball=wait(lambda:s.sources["Ball"].grab(), "first ball frame", 2)
        flight,_=measure(ball,s.unit)
        print(f"PASS H={s.unit}px orbit {width}px, extended edge accepted, in flight {flight}px",flush=True)
    finally:
        s.close()


if __name__=="__main__":
    check(win.set_dpi(-4),"DPI")
    for size in (96,192):
        run(size)
