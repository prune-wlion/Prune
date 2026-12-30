"""Move a private shelf under a real timer gesture, then withdraw it."""
import ctypes as C
import os,time
from terrain_pacing_test import env,check,origin,packed,wait
from duo_test import FOCUS_25,CANCEL_TIMER
def test(session):
    session.setup(True,effects=True,limit=68)
    p,z=session.pet,session.zy
    screen=env.win.monitors()[0]
    x=(screen.left+screen.right)//2-188
    y=screen.bottom-223
    panel=env.panel("mountain",x,y)
    check(p.m(140,os.getpid())==1,"test shelf")
    p.cmd(FOCUS_25)
    for i,a in enumerate((p,z)):
        check(a.m(141,packed(x+138+89*i,y)),"seat")
    p.m(76,1)
    wait(lambda:p.m(9301)!=0,"start timer gesture on a shelf",10)
    actor=p if p.m(9301)==1 else z
    print("cast",p.m(9301),"group",p.m(9302),"entry",p.m(9303),flush=True)
    h0=origin(actor.hwnd)
    for j in range(65):
        check(env.setpos(panel,None,x+j,y-j*2,0,0,0x15),"move support")
        time.sleep(.009)
    time.sleep(.05)
    h1=origin(actor.hwnd)
    print("delta",h1[0]-h0[0],h1[1]-h0[1],"support",actor.m(143),"mask",p.m(9301),flush=True)
    check(abs(h1[1]-h0[1]+128)<=3 and actor.m(143)==1 and p.m(9301),"follow without abort")
    env.close(panel)
    wait(lambda:p.m(9301)==0,"release directed prop",2)
    wait(lambda:actor.m(143)==0,"land",5)
    check(p.m(31)==1,"keep timer")
    p.cmd(CANCEL_TIMER)
    print("PASS timer retained, panel removed, landed without stale prop")
if __name__=="__main__":
    check(env.win.set_dpi(-4),"DPI")
    cls=env.WNDCLASS(proc=env.procedure,instance=env.module,name=env.CLASS)
    check(env.register(C.byref(cls)),"window class")
    s=env.Session()
    try:test(s)
    finally:
        for hwnd in list(env.panels):env.close(hwnd)
        s.close()