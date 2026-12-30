"""Observe the actual layered-window surface, including reversal and the last few pixels."""
import os
import time
import numpy as np
from world_gui_test import WorldSession, check, settle, approach, away, pointer

def inspect(s):
    p=s.pet
    settle(s,0)
    away(s)
    width=s._bounds().right
    def frame():
        a=s.nest.capture()
        check(a is not None and a.width>0,"window hidden mid-stroke")
        pixels=np.frombuffer(a.data,dtype=np.uint8).reshape(a.height,a.width,4)
        # Sample every eighth row, including the full width of a one-pixel stem.
        alpha=pixels[::8,:,3]
        ink=float(alpha.sum())/(255*len(alpha))
        check(ink>.45,"empty or fully transparent publication")
        check(a.left+a.width==width,"right edge detached")
        return a.generation,a.width,ink
    def auto(goal,reverse=False):
        rows=[frame()]
        start=time.perf_counter()
        p.m(161,goal)
        changed=False
        while time.perf_counter()-start<2.2:
            row=frame()
            if row[0]!=rows[-1][0]:
                rows.append(row)
            if reverse and not changed and row[1]<.4*s.nest.read_header()[2]:
                p.m(161,2)
                changed=True
            if len(rows)>7 and not p.m(195) and (changed or not reverse):break
            time.sleep(.0015)
        settle(s,2 if reverse else goal)
        rows.append(frame())
        w=[r[1] for r in rows]
        h=s.nest.read_header()[2]
        check(max(w[i+1]-w[i] for i in range(len(w)-1))<h*.42,"opening jump")
        check(max(w[i]-w[i+1] for i in range(len(w)-1))<h*.42,"closing jump")
        if reverse:
            check(changed and min(w)<.43*h and w[-1]==h,"reversal")
        else:
            direction=1 if goal else -1
            check(all(direction*(b-a)>=0 for a,b in zip(w,w[1:])),"wrong-way frame")
            if not goal:
                tail=[r for r in rows if r[1] <= h*.15]
                check(len(tail)>=6,"undersampled tail")
                check(len(set(r[1] for r in tail))>=5,"final handover skipped")
                check(abs(tail[-1][2]-tail[-2][2])<.012*h,"sudden alpha cutoff")
        print("PASS", "reverse" if reverse else ("open" if goal else "close"),
              "observations",len(w),"peak width step",max(abs(b-a) for a,b in zip(w,w[1:])),
              "last widths",w[-8:],"min equivalent opaque px",round(min(r[2] for r in rows),2),flush=True)
    auto(2)
    auto(0,True)
    auto(0)
    # Pull past detachment, then go backwards without ever releasing capture.
    x,y=approach(s)
    r,k,_=s._layout()
    anchor=r.left+x*k
    def send(m,dx):
        pointer(s,m,anchor+dx*k-s._bounds().left,y*k,int(m!=0x202))
    serial=p.m(228)
    send(0x201,0)
    for d in (4,12,18,26,47,91,163,80,27,12,4,1,0):
        send(0x200,-d)
        time.sleep(.042)
        frame()
    send(0x202,0)
    away(s,False)
    settle(s,0)
    check(p.m(228)==serial+1,"duplicate detachment")
    print("PASS manual reversal, one shedding event")
    time.sleep(.6)
    auto(2)
    auto(0)

if __name__=="__main__":
    os.environ["PRUNE_WORLD_TEST_SLOT"]=str(time.time_ns()%4000000000)
    with WorldSession() as session:
        if session.pet.m(26):session.pet.cmd(112)
        inspect(session)
