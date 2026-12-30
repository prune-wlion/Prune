"""Opt-in overhead and click-through on the local UIA stage. No user windows."""
from pathlib import Path
import sys, threading, time, os, json
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import record_interior as stage
from record_interior import r, check, win, sample_until, psutil

def main():
    check(win.set_dpi(-4),"DPI")
    cls=r.WNDCLASS(proc=stage.proc,instance=r.module,name=r.CLASS)
    check(r.register(r.C.byref(cls)),"fixture")
    session=r.Session()
    ready,stop=threading.Event(),threading.Event()
    worker=None
    report={}
    try:
        session.setup(False,limit=64)
        t=r.Take(session)
        x,y=t.mid-stage.WID//2,t.floor-stage.H
        worker=threading.Thread(target=stage.stage,args=(x,y,ready,stop),daemon=True)
        worker.start();check(ready.wait(2),"stage")
        root=list(stage.parts)[0]
        p,z=t.actors
        p.m(140,os.getpid())
        p.m(4) # remove verifier-wide click-through to inspect the real layer styles
        p.m(1) # isolate pointer and AI for identical idle conditions
        def through(a):return bool(win.style(a.hwnd,-20)&0x20)
        check(not through(p) and not through(z),"normal hit-test")
        proc=psutil.Process(p.proc.pid)
        def sample(name):
            before=[p.m(k) for k in (314,315,316,149)]
            rss0=proc.memory_info().rss
            start=time.monotonic()
            proc.cpu_percent()
            time.sleep(8)
            elapsed=time.monotonic()-start
            cpu=proc.cpu_percent()
            rss=proc.memory_info().rss
            probes,timeouts,us,scans=[p.m(k)-v for k,v in zip((314,315,316,149),before)]
            stats=dict(seconds=round(elapsed,3),cpu_one_core=cpu,working_set_mib=round(rss/2**20,2),
                       delta_mib=round((rss-rss0)/2**20,2),probes=probes,timeouts=timeouts,
                       worker_us=us,desktop_scans=scans)
            print(name,stats,flush=True)
            report[name]=stats
            return probes
        check(not sample("off") and not stage.dll.requested(1),"no ambient inspection")
        check(p.m(310,root) and sample_until(lambda:p.m(311)>=6),"detected")
        check(0<sample("authorized")<12,"idle backoff")
        check(p.m(141,win.packed(x+545,y+322)) and z.m(141,win.packed(x+232,y+226)),"contacts")
        check(sample_until(lambda:p.m(312) and z.m(312) and not through(p) and not through(z)),"both draggable")
        sample("attached")
        p.m(310,0)
        check(sample_until(lambda:not p.m(311) and not through(p) and not through(z)),"normal input restored")
        probes=p.m(314)
        time.sleep(1.8)
        check(p.m(314)==probes and not stage.dll.requested(0),"revoke stops probes")
        print("PASS both contacts interactive before and after falling")
        report["height_px"]=[p.m(7),z.m(7)]
        (stage.OUT/"idle.json").write_text(json.dumps(report,indent=2),encoding="utf8")
        if "--cycles" in sys.argv:
            # Reuse one process across repeated consent cycles. The recorder
            # never calls the provider directly or moves other applications.
            rows=[]
            start=time.monotonic()
            for n in range(48):
                check(p.m(310,root) and sample_until(lambda:p.m(311)>=6,12),"discover again")
                check(p.m(141,win.packed(x+545,y+322)) and z.m(141,win.packed(x+232,y+226)),"return to rails")
                check(sample_until(lambda:p.m(312) and z.m(312) and not through(p) and not through(z)),"interactive")
                time.sleep(.42)
                check(p.m(310,0) and sample_until(lambda:not p.m(311) and not through(p) and not through(z)),"withdraw")
                time.sleep(.48)
                rows.append(dict(cycle=n+1,elapsed=round(time.monotonic()-start,3),
                    rss_mib=round(proc.memory_info().rss/2**20,2),handles=proc.num_handles(),
                    probes=p.m(314),timeouts=p.m(315),threads=proc.num_threads()))
            check(not stage.dll.requested(0),"no private requests")
            print("PASS repeated grants",rows[0],rows[-1],flush=True)
            (stage.OUT/"cycles.json").write_text(json.dumps(rows,indent=2),encoding="utf8")
    finally:
        stop.set()
        if worker:worker.join(2)
        session.close()

if __name__=="__main__":main()
