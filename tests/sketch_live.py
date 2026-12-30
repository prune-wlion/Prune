"""Observe an unforced performance in the built Windows application.
Only the verification instance's own shared frame surfaces are read.
"""
import sys, os, time, json, hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"tools"))
os.environ.update(PRUNE_TEST_BUILD="1",PRUNE_OFFSCREEN="1")
from record_bean import win, check, Session
import psutil

def main():
    check(win.set_dpi(-4),"DPI")
    s=Session()
    try:
        s.setup(True,effects=True,limit=64)
        p=s.pet
        p.m(140,os.getpid())
        p.m(121,73889)
        check(p.m(26),"autoplay")
        start=time.perf_counter()
        proc=psutil.Process(p.proc.pid)
        report={"binary":hashlib.sha256((ROOT/"build/Prune.exe").read_bytes()).hexdigest()}
        seq=set()
        first=last=0.
        last_action=0
        action=0
        while (t:=time.perf_counter()-start)<125:
            n=p.m(327)
            if n and n!=last_action:
                print("start",n,round(t,2),flush=True)
                seq.clear()
                action=n
                first=last=t
                proc.cpu_percent()
            if n:
                cut=s.sources["Effect"].grab()
                if cut:
                    seq.add(cut.generation)
                    last=t
            elif last_action and len(seq)>=40 and last-first>4:
                report.update(cast=(action-1)//50,id=(action-1)%50,
                              after_seconds=round(first,2),sampled_prop_frames=len(seq),
                              sample_seconds=round(last-first,3),cpu_one_core=proc.cpu_percent(),
                              rss_mib=round(proc.memory_info().rss/2**20,2))
                print(report,flush=True)
                (ROOT/"verification/interior5/autonomous.json").write_text(json.dumps(report,indent=2),encoding='utf8')
                return
            last_action=n
            time.sleep(.012 if n else .065)
        raise RuntimeError(("no full performance in observation period",action,len(seq),p.m(128)))
    finally:
        s.close()

if __name__=="__main__":main()
