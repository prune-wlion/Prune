"""Measure spacing on the submitted foregrounds of both live test windows."""
import sys
import time
from pathlib import Path
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import record_bean as rb

def clearance(left, right):
    top = max(left.y, right.y)
    bottom = min(left.y+left.image.height, right.y+right.image.height)
    def mask(item):
        pixels = np.asarray(item.image)[top-item.y:bottom-item.y]
        # Do not count the orbiting green satellite as a part of the body.
        return (pixels[:,:,3]>=128) & (pixels[:,:,1] <= pixels[:,:,0])
    a, b = mask(left), mask(right)
    both = a.any(axis=1) & b.any(axis=1)
    if not both.any():
        raise AssertionError("No common visible rows")
    last = left.x + a.shape[1] - a[both,::-1].argmax(axis=1)
    first = right.x + b[both,:].argmax(axis=1)
    return int((first-last).min())

def check(native, reverse):
    s=rb.Session()
    try:
        s.setup(False,native)
        p,z=s.pet,s.zy
        if not reverse:
            s.still("desktop" if native else "live")
        else:
            rb.position(z, p.m(8)-round(1.23*s.unit), s.floor-1)
            time.sleep(.82)
        p.cmd(rb.duo.GREET)
        start=time.perf_counter()
        margins=[]
        while time.perf_counter()-start<4.8 and p.m(28)==2:
            a,b=s.sample().layers
            if reverse:
                a,b=b,a
            margins.append(clearance(a,b))
            time.sleep(.024)
        print("zy on", "left" if reverse else "right", "frames",len(margins),
              "min gap", min(margins), "median of closest tenth",
              np.median(sorted(margins)[:len(margins)//10]),"px", flush=True)
        rb.check(len(margins)>40,"Missing live frames")
        rb.check(-1<=min(margins)<=max(2,.013*s.unit),"Excessive overlap or gap during greeting")
    finally:
        s.close()

if __name__=="__main__":
    rb.check(rb.win.set_dpi(-4),"Per-monitor DPI")
    for native in (True,False):
        for reverse in (False,True):
            check(native,reverse)
