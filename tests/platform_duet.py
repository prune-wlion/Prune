"""Use an owned window to wait for a freely selected platform duet."""
import ctypes as C
import os
from pathlib import Path
import sys
import time

from terrain_pacing_test import env, check, wait, packed
from platform_live import rb, record


def attempt(output):
    s = env.Session()
    try:
        s.setup(True, effects=True, limit=94)
        p,z = s.pet,s.zy
        check(p.m(106) and p.m(114), "native capture channels")
        for name in ("Bed","BlueCap","Stopwatch"):
            s.sources[name] = rb.Surface(p,name,title="Prune."+name)
        rect = env.win.monitors()[0]
        mid = (rect.left+rect.right)//2
        top = rect.bottom-209
        env.panel("mountain", mid-192, top)
        check(p.m(140,os.getpid())==1, "private ledge")
        # No forced scene or forced partner. With two visible, quiet seats
        # either a solo or a duet is a legal decision.
        for actor,x in ((p,mid-98),(z,mid+98)):
            check(actor.m(141,packed(x,top)), "set foot on ledge")
        s.floor = top
        time.sleep(.67)
        p.m(76,1)
        wait(lambda:p.m(9301), "a performance", 12)
        print("shelf",p.m(143),z.m(143),"cast",p.m(9301),"item",p.m(9303),flush=True)
        if p.m(9301)!=3:
            return False
        check(p.m(9302)==2,"pair score")
        if output:
            output.mkdir(parents=True,exist_ok=True)
            record(s,output/"duet.mp4",5.5)
        else:
            wait(lambda:p.m(9301)==0, "score completed", 7)
        return True
    finally:
        for w in list(env.panels):
            env.close(w)
        s.close()


if __name__=="__main__":
    check(env.win.set_dpi(-4),"DPI")
    cls=env.WNDCLASS(proc=env.procedure,instance=env.module,name=env.CLASS)
    check(env.register(C.byref(cls)),"window class")
    folder=Path(sys.argv[1]) if len(sys.argv)>1 else None
    check(any(attempt(folder) for _ in range(12)),"autonomous ledge duet")
