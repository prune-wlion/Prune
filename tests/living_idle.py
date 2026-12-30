"""Idle floor test. No moving fixtures, no user input or window enumeration outside this test PID."""
import os,sys,time,json,hashlib
from pathlib import Path
from statistics import mean
import psutil
from living_gpu import Engine
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/"tools"))
import record_playground as r
def main():
    r.check(r.win.set_dpi(-4),"dpi")
    if len(sys.argv)>1:
        # Allow a smoke test of an unpacked Windows package.
        import windows_test
        bundle=Path(sys.argv[1]).resolve()
        r.check((bundle/"Prune.exe").is_file(),"release executable")
        class Binary:
            def __fspath__(self):return str(bundle)
            def __truediv__(self,key):
                if key=="build":return bundle
                return root/key
        os.environ["PRUNE_TEST_BUILD"]="1"
        windows_test.ROOT=Binary()
    s=r.Session()
    try:
        s.setup(False,limit=72)
        p,z=s.pet,s.zy
        r.check(p.m(140,os.getpid())==0,"idle fixture")
        process=psutil.Process(p.proc.pid)
        stamp=hashlib.sha256(Path(process.exe()).read_bytes()).hexdigest()
        gpu=Engine(process.pid)
        time.sleep(2)
        def sample():
            cpu=process.cpu_times()
            return [round(time.monotonic()-start,3),cpu.user+cpu.system,round(process.memory_info().private/1048576,3),
                    process.num_handles(),p.m(149),p.m(0),z.m(0),gpu.sample()]
        start=time.monotonic()
        rows=[sample()]
        for _ in range(90):
            time.sleep(1)
            rows.append(sample())
        gpu.close()
        sec=rows[-1][0]
        mem=[r[2] for r in rows]
        usage=[r[-1] for r in rows[1:] if r[-1] is not None]
        results=dict(seconds=sec,sha256=stamp,hostCpuPct=round(100*(rows[-1][1]-rows[0][1])/sec/psutil.cpu_count(),4),
            gpu3DMean=round(mean(usage),4) if usage else None,gpuSamples=len(usage),privateMiB=[min(mem),max(mem)],
            handlesDelta=rows[-1][3]-rows[0][3],scans=rows[-1][4]-rows[0][4],petHeights=[p.m(7),z.m(7)])
        out=root/"verification/living";out.mkdir(parents=True,exist_ok=True)
        (out/"idle.json").write_text(json.dumps(dict(summary=results,samples=rows),indent=1))
        print(results)
    finally:s.close()
if __name__=="__main__":main()