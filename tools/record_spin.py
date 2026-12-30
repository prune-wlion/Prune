"""Isolated Windows capture. Log the actual submitted Euler angles, not a replay."""
import csv
import math
import time
import record_bean as rb
from record_bean import Session, Sample, check, win

OUT=rb.ROOT/"verification"/"daily"


def record_flight(s, small):
    p = s.pet
    trace, original = [], []
    start = time.perf_counter()
    begin = p.m(22)
    p.cmd(504 if small else win.BOUNCE)
    contact = None
    while time.perf_counter()-start < 10:
        t = time.perf_counter()-start
        if len(trace)>t*60:
            time.sleep(len(trace)/60-t)
        # Discard samples where a new native presentation split the query.
        for _ in range(8):
            frame = p.m(0)
            air = p.m(80)>0 if small else not p.m(21)
            n=p.m(22)-begin
            angles = tuple((p.m(k)-100000)/1000 for k in (77,78,79))
            layer=s.sources["Body"].grab()
            if p.m(0)==frame:
                break
        else:
            raise RuntimeError("Inconsistent submission")
        check(layer, "Missing Prune surface")
        ms=round(1000*(time.perf_counter()-start))
        trace.append((ms,frame,air,n,*angles))
        original.append(layer)
        if contact is None and not air and any(row[2] for row in trace):
            contact=len(trace)-1
        if contact and len(trace)-contact>83:
            break
    check(contact and contact>8,"No landing")
    with (OUT/("hop.csv" if small else "spin.csv")).open("w",newline="") as f:
        w=csv.writer(f)
        w.writerow(("ms","frame","air","impacts","yaw_rad","roll_rad","pitch_rad"))
        w.writerows(trace)
    angles=[v for v in trace if v[2]]
    turns=[math.remainder(b[4]-a[4],2*math.pi) for a,b in zip(angles,angles[1:]) if a[1]!=b[1]]
    check(len(turns)>8 and (min(turns)>0 or max(turns)<0),f"Mid-air reversal {min(turns)}..{max(turns)}")
    if not small:
        check(max(v[3] for v in angles)>=2,"Missing rebounds")
    final=[a for a in trace if 550<a[0]-trace[contact][0]<680]
    check(final and all(max(map(abs,a[4:]))<.015 for a in final),f"Did not face front {final}")
    feet=[layer.y+layer.image.height for layer in original[contact:contact+35]]
    print("Floor at",s.floor,"rendered bottom",min(feet),"to",max(feet),flush=True)
    check(max(abs(y-s.floor) for y in feet)<=1,"Foot slipped while righting")
    print("PASS", "hop" if small else "jump", len(turns), "signed airborne steps",round(min(turns),3),round(max(turns),3),
          "rad, total",round(math.degrees(sum(turns)),1),"deg, landing at",trace[contact][0],
          "ms with",trace[contact][3],"contacts and angles",trace[contact][4:],"settled",final[0][4:],flush=True)
    def publish(first, last, stride, label):
        return [Sample([original[i]],label,None) for i in range(first,last,stride)]
    yield publish(0,len(trace),2,"原地跳一下" if small else "弹跳与落地   ·   原速")
    if not small:
        yield publish(max(0,contact-84),min(len(trace),contact+65),1,"最后几次反弹与回正   ·   半速回看")


def chapters(s):
    yield from record_flight(s,False)
    yield from record_flight(s,True)


if __name__=="__main__":
    check(win.set_dpi(-4),"DPI")
    rb.OUT=OUT
    session=Session()
    try:
        session.setup(False,limit=96)
        rb.encode("spin",session,groups=chapters(session), required=("Body",))
    finally:
        session.close()
