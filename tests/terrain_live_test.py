"""Exercise the shipping GUI loop against two controlled HWNDs. No screen capture."""
import ctypes as C
import json
import os
from pathlib import Path
from statistics import mean
import sys
import time
import psutil
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import record_playground as env
from windows_test import check, wait, packed
from menu_test import Menu, BACK, ESC

def pause(dt):
    end=time.monotonic()+dt
    while time.monotonic()<end:
        env.pump()
        time.sleep(.015)

def run(session):
    session.setup(False,limit=86)
    p,z=session.pet,session.zy
    main=env.win.monitors()[0]
    x=(main.left+main.right)//2
    top=main.bottom-182
    env.panel("mountain",x-420,top)
    env.panel("ocean",x+52,top-20)
    check(p.m(140,os.getpid())==2,"fixture count")
    p.m(4);p.m(1)
    check(z.m(141,packed(x-420,top+70)), "side grip")
    b=z.bounds()
    point=packed(z.m(8)-b.left,z.m(9)-b.top)
    z.send(0x201,1,point)
    pause(.22)
    z.send(0x202,0,point)
    pause(.22)
    check(z.m(143)==2,"click did not drop zy")
    print("PASS intentional click maintains original wall contact",flush=True)
    menu=Menu(p).chars("G")
    def click(y):
        menu.click_at(198,y)
        pause(.17)
    click(64)
    click(260)
    click(97)
    menu.key(BACK)
    click(64)
    wait(lambda:p.m(146)==1,"individual exclusion while disabled")
    click(260);click(97)
    wait(lambda:p.m(146)==2,"undo exclusion")
    menu.key(BACK)
    click(229);click(90)
    wait(lambda:p.m(146)==0,"exe exclusion")
    click(90)
    wait(lambda:p.m(146)==2,"undo exe exclusion")
    menu.key(BACK)
    click(301)
    overlay=wait(lambda:env.win.find("Static","Prune.Terrain"),"live overlay")
    check(p.owned(overlay),"overlay PID")
    click(301)
    wait(lambda:not env.win.find("Static","Prune.Terrain"),"close overlay")
    click(332)
    menu.dismissed()
    check(p.m(143)==z.m(143)==0 and p.m(8)-z.m(8)>.5*p.m(7)+.75*z.m(7),
          "both pets back on primary floor, with clearance")
    print("PASS real menu app + per-window exclusions, overlay toggle and reset",flush=True)
    proc=psutil.Process(p.proc.pid)
    from living_gpu import Engine
    engine=Engine(proc.pid)
    def sample():
        info=proc.memory_info()
        cpu=proc.cpu_times()
        return [round(time.monotonic()-start,3),cpu.user+cpu.system,round(info.private/1048576,3),
                proc.num_handles(),p.m(149),p.m(0),z.m(0),p.m(151),z.m(151),p.m(152)+z.m(152),engine.sample()]
    p.m(148,1)
    pause(.5)
    start=time.monotonic()
    rows=[sample()]
    for n in range(60):
        pause(1.)
        rows.append(sample())
    engine.close()
    gpu=[row[10] for row in rows[1:] if row[10] is not None]
    duration=rows[-1][0]
    cpu=100*(rows[-1][1]-rows[0][1])/duration/psutil.cpu_count()
    samples=[r[2] for r in rows]
    results=dict(seconds=duration,hostCpuPct=round(cpu,4),threads=psutil.cpu_count(),
        memoryMinMiB=min(samples),memoryMaxMiB=max(samples),
        memoryDriftMiB=round(mean(samples[-10:])-mean(samples[10:20]),3),
        handleDelta=rows[-1][3]-rows[0][3],scans=rows[-1][4]-rows[0][4],
        Prune=rows[-1][7],zy=rows[-1][8],meetings=rows[-1][9],softwareRenderer=bool(p.m(17)))
    results.update(gpuSamples=len(gpu),gpu3DMean=round(mean(gpu),3) if gpu else None,
                   gpu3DMax=max(gpu,default=None))
    print(results)
    out={"summary":results,
        "columns":["s","CPU time","private MiB","handles","scans","frames P","frames Z","routes P","routes Z","meetings","busiest GPU 3D engine percent"],
        "samples":rows}
    env.OUT.mkdir(parents=True,exist_ok=True)
    (env.OUT/"performance.json").write_text(json.dumps(out,indent=1))
    check(results["Prune"]+results["zy"]>=1,"autonomous activity")
    check(results["scans"]<duration*3,"coalesced background checks")
    check(max(r[3] for r in rows[-10:])-min(r[3] for r in rows[-10:])<32,"handle stability")

if __name__=="__main__":
    check(env.win.set_dpi(-4),"per monitor V2")
    cls=env.WNDCLASS(proc=env.procedure, instance=env.module,name=env.CLASS)
    check(env.register(C.byref(cls)),"window class")
    s=env.Session()
    try:
        run(s)
    finally:
        for hwnd in list(env.panels):env.close(hwnd)
        s.close()

