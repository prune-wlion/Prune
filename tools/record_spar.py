"""Hidden gesture test and foreground-only capture. No global input."""
import time
from record_bean import Session, win, check, wait, DOWN, UP, duo, encode
import record_bean as rb

OUT=rb.ROOT/"verification"/"daily"

def inputs(s):
    p,z=s.pet,s.zy
    # A running or paused focus session must swallow the secret sequence.
    for cmd in (120,123):
        p.cmd(cmd)
        for a in (z,p,z,p):
            a.click()
        check(p.m(28)!=11 and p.m(31) in (1,2),"Focus interrupted")
    p.cmd(124)
    p.m(1)
    time.sleep(.68)
    p.click()
    z.click()
    time.sleep(1.38)
    p.click()
    z.click()
    check(p.m(28)!=11,"Late click carried over")
    p.cmd(601)
    time.sleep(.75)
    print("PASS no trigger during active focus, pause or after delay")

def scene(s):
    p,z=s.pet,s.zy
    s.take("好朋友之间的小秘密",.76)
    for i,actor in enumerate((p,z,p,z)):
        x,y=actor.pos()
        point=(x,y+round(.12*actor.m(7)))
        s.touch=point
        actor.mouse(DOWN,point)
        s.take("轮流点它们四下",.10)
        actor.mouse(UP,point)
        s.take("轮流点它们四下",.11)
        s.touch=None
        if i<3:
            check(p.m(28)!=11,"Early trigger")
            s.take("轮流点它们四下",.24)
    check(p.m(28)==11,"No hidden scene")
    before=z.m(22)
    # Include the approach. The 6.15 s performance starts only at stage 2.
    start=len(s.samples)
    s.take("偷偷切磋",12,complete=lambda:p.m(28)!=11 or (p.m(73)==2 and p.m(74)>=4810))
    check(p.m(28)==11,"Spar ended before its final exchange")
    s.take("和好啦",5,complete=lambda:p.m(28)!=11)
    check(len(s.samples)-start>=6*rb.FPS,"Spar ended too early")
    dust={l.generation for frame in s.samples[start:] for l in frame.layers if l.source=="Effect"}
    check(len(dust)>=15,"Missing live dust frames from Prune.Effect")
    print(f"PASS {len(dust)} distinct visible dust frames")
    s.take("和好啦",1.13)
    check(z.m(21) and z.m(22)==before,"zy took off")
    print("PASS four alternating body clicks started and finished scene 11, no zy launch")
    for a in (z,p,z,p):a.click()
    check(p.m(28)==11,"Reverse order did not work")
    z.click()
    check(p.m(28)==0,"Single click did not interrupt")
    print("PASS reverse order, interruption and return to idle")

if __name__=="__main__":
    check(win.set_dpi(-4),"DPI")
    rb.OUT=OUT
    s=Session()
    try:
        s.setup(False,effects=True,limit=220)
        inputs(s)
        scene(s)
    finally:s.close()
    encode("spar",s)
