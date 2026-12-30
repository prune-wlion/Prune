"""Repeated gestures via the isolated test window. No gesture IDs are injected."""
import time
from discovery_window_test import Discovery,Session,check,os,passed,wait,win


def check_cycle(d,code):
    d.reset()
    for expected in (code,120+10*((code-65)//5)+(code-65)%5,125+10*((code-65)//5)+(code-65)%5,code):
        d.path(d.points(code))
        wait(lambda:d.p.m(102)>=0,"recognition",2)
        actual=d.p.m(102)
        check(actual==expected,f"expected reply {expected}, got {actual}")
        d.point((d.center,d.floor-6*d.h))
        wait(lambda:d.p.m(102)==-1,"end of gesture",4.2)
        time.sleep(1.04)
        check(d.p.m(102)==-1,"restarted without new input")
    passed(f"Gesture {code} has three replies before the first returns")


if __name__=="__main__":
    os.environ["PRUNE_OFFSCREEN"]="1"
    check(win.set_dpi(-4),"DPI awareness")
    s=Session()
    try:
        s.setup(pair=True,limit=120)
        subject=Discovery(s)
        for code in (65,70,75):
            check_cycle(subject,code)
    finally:
        s.close()
