"""Capture zy resisting a drag, Prune turning, and the lightning stage."""
import math
import record_bean as rb
from record_bean import Session, check, win, wait, duo, DOWN, MOVE, UP


def scenes(s):
    p,z=s.pet,s.zy
    h=z.m(7)
    x,y=z.pos()
    contacts=z.m(22)
    grip=x,y-round(.29*h)
    s.take("拎起 zy",.44)
    s.touch=grip
    z.mouse(DOWN,grip)
    def move(t):
        u=t*t*(3-2*t)
        s.touch=(round(grip[0]+.34*h*u), round(grip[1]-h*(.91*u+.07*math.sin(math.pi*u))))
        z.mouse(MOVE,s.touch)
    try:
        s.take("拎起 zy",.61,each=move)
        move(1)
        anchor=z.pos()
        s.take("放我下来！",2.23)
        check(z.m(5)==2 and z.pos()==anchor,"Held position or drag state changed")
        print("PASS held in air at fixed coordinates",anchor,flush=True)
    finally:
        z.mouse(UP,s.touch)
        s.touch=None
    s.take("松手落地",1.20)
    check(z.m(21) and z.m(22)>contacts,"No landing")
    yield s.samples
    s.samples.clear()

    count=p.m(35)
    p.cmd(win.BOUNCE)
    s.take("空中旋转",9,complete=lambda:p.m(21))
    check(p.m(35)>count, "No rear view during jump")
    print("Final contact at frame",len(s.samples),flush=True)
    s.take("站稳，转回正面",1.65)
    check(p.m(21) and not p.m(29), "Spin did not end")
    print("PASS back-facing frames",p.m(35)-count,flush=True)
    yield s.samples
    s.samples.clear()

    p.cmd(duo.RECALL)
    wait(lambda:p.m(28)==0 and p.m(21) and z.m(21),"settled",14)
    if not p.m(26):
        p.cmd(duo.AUTO)
    check(p.m(71,7),"Queue lightning")
    wait(lambda:p.m(28)==12 and p.m(73)==2,"start",10)
    s.take("静电噼啪",7,complete=lambda:p.m(28)!=12)
    check(sum(any(l.source=="Effect" for l in a.layers) for a in s.samples)>35,"Lightning absent")
    yield s.samples


if __name__=="__main__":
    check(win.set_dpi(-4),"DPI")
    rb.OUT=rb.ROOT/"verification"/"daily"
    session=Session()
    try:
        session.setup(False,effects=True,limit=184)
        rb.encode("response",session,groups=scenes(session))
    finally:
        session.close()
