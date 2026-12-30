"""Only contacts in Prune --verify and local, non-activating fixture HWNDs.
Observe generation counters without waking Prune. No desktop capture, pointer movement or OS input injection.
"""
import ctypes as C
from pathlib import Path
import sys, threading, time, os, json, math, hashlib
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import record_interior as stage
from record_interior import r, check, win, sample_until, psutil

def hit(a, point):
    return a.send(0x84,0,win.packed(*point))

def gap_stats(events, seconds):
    gaps=[(b-a)*1000 for a,b in zip(events,events[1:])]
    check(gaps,"measurable motion")
    gaps.sort()
    return dict(hz=round(len(events)/seconds,1),p95_ms=round(gaps[math.ceil(.95*len(gaps))-1],2),
                max_ms=round(gaps[-1],2),over33ms=sum(dt>33.4 for dt in gaps))

def test(s,t,x,y,root,before):
    p,z=t.actors
    result={"binary":hashlib.sha256((r.ROOT/"build/Prune.exe").read_bytes()).hexdigest()}
    p.m(140,os.getpid())
    p.m(4)
    p.m(1)
    check(p.m(310,root) and sample_until(lambda:p.m(311)>=6),"UIA")
    def place():
        check(p.m(141,win.packed(x+412,y+322)) and z.m(141,win.packed(x+232,y+366)),"two contacts")
        time.sleep(.42)
        check(p.m(312)==1 and z.m(312)==3,"toolbar and divider")
    place()
    result["warp"]=bool(p.m(17))
    proc=psutil.Process(p.proc.pid)
    for a,key in ((p,"Prune"),(z,"zy")):
        bounds=a.bounds()
        here=a.pos()
        result[key]=dict(transparent=bool(win.style(a.hwnd,-20)&32),center=hit(a,here),
                         padding=hit(a,(bounds.left+1,bounds.top+1)))
        print(key,result[key],flush=True)
        if not before:
            check(result[key]==dict(transparent=False,center=1,padding=-1),"selective hit")
    def run(mode):
        place()
        clocks=[C.c_uint32.from_address(s.sources[k].addr) for k in ("Body","Zy")]
        counts=[c.value for c in clocks]
        events=[[],[]]
        prev=[a.bounds().left for a in (p,z)]
        updates=[[],[]]
        sent=0
        if mode=="walk":
            check(p.m(142,win.packed(x+805,y+322)) and z.m(142,win.packed(x+232,y+119)),"traverse")
        proc.cpu_percent()
        start=time.perf_counter()
        slot=-1
        while (elapsed:=time.perf_counter()-start)<(2.4 if mode=="carry" else 1.16):
            if mode=="carry" and int(elapsed*120)>slot:
                slot=int(elapsed*120)
                dx=2*(72-abs(slot%144-72))
                check(r.setpos(root,None,x-dx,y,stage.WID,stage.H,0x14),"track")
                sent+=1
            for j,a in enumerate((p,z)):
                current=clocks[j].value
                if current and current!=counts[j] and not (current&1):
                    counts[j]=current
                    events[j].append(elapsed)
                box=win.R()
                check(win.rect(a.hwnd,C.byref(box)),"get pet position")
                coord=box.top if j and mode=="walk" else box.left
                if prev[j]!=coord:
                    prev[j]=coord
                    updates[j].append(elapsed)
            time.sleep(.001)
        row=dict(sent=sent,seconds=round(elapsed,3),cpu_one_core=proc.cpu_percent(),
                 frames=[gap_stats(q,elapsed) for q in events],
                 positions=[gap_stats(q,elapsed) for q in updates])
        print(mode,row,flush=True)
        result[mode]=row
        if mode=="carry":
            check(r.setpos(root,None,x,y,stage.WID,stage.H,0x14),"restore fixture")
            time.sleep(.2)
            row["support"]=[a.m(143) for a in (p,z)]
            print("after carry",row["support"],"exposed edges",p.m(311),"timeouts",p.m(315),flush=True)
            if not before:
                check(row["support"]==[1,3],"still attached")
            check(sample_until(lambda:p.m(311)>=6),"geometry ready")
    run("carry")
    run("walk")
    if not before:
        for a,key in ((p,"Prune"),(z,"zy")):
            place()
            # Dispatch directly to the verification-only window after genuine hit-testing.
            start=a.pos()
            check(hit(a,start)==1,"body opaque")
            a.mouse(0x201,start)
            check(a.m(6)&64,"pressed")
            time.sleep(.13)
            target=(start[0]+121,start[1]-94)
            for i in range(1,11):
                a.mouse(0x200,(start[0]+round(121*i/10),start[1]-round(94*i/10)))
                time.sleep(.009)
            time.sleep(.15)
            check(math.dist(a.pos(),target)<3,"hand follows")
            a.mouse(0x202,target)
            check(not (a.m(6)&64),"released")
            check(sample_until(lambda:a.m(21) or a.m(312),3),"landed")
            result[key]["drag"]="passed"
            # The same hit target remains available above a horizontal shelf.
            check(a.m(141,win.packed(x+695,y+322)),"shelf")
            time.sleep(.15)
            check(hit(a,a.pos())==1,"shelf selectable")
        if p.m(6)&1:
            p.cmd(win.PASS)
            check(all(a.m(313) and hit(a,a.pos())==-1 for a in (p,z)),"explicit pass still works")
            p.cmd(win.PASS)
            check(all(not a.m(313) and hit(a,a.pos())==1 for a in (p,z)),"toggle restores grip")
            result["explicit_pass"]="passed"
    result["private_requests"]=stage.dll.requested(0)
    check(not result["private_requests"],"geometry only")
    return result

def main():
    check(win.set_dpi(-4),"DPI")
    cls=r.WNDCLASS(proc=stage.proc,instance=r.module,name=r.CLASS)
    check(r.register(r.C.byref(cls)),"register")
    s=r.Session()
    ready,stop=threading.Event(),threading.Event()
    worker=None
    try:
        s.setup(False,limit=64)
        t=r.Take(s)
        x,y=t.mid-stage.WID//2,t.floor-stage.H
        worker=threading.Thread(target=stage.stage,args=(x,y,ready,stop),daemon=True)
        worker.start()
        check(ready.wait(2),"fixture")
        before="--before" in sys.argv
        result=test(s,t,x,y,list(stage.parts)[0],before)
        out=r.ROOT/"verification"/"interior4"
        out.mkdir(exist_ok=True,parents=True)
        (out/("before.json" if before else "after.json")).write_text(json.dumps(result,indent=2),encoding="utf8")
        print("PASS",flush=True)
    finally:
        stop.set()
        if worker:worker.join(2)
        s.close()
if __name__=="__main__":main()
