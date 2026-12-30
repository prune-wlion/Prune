"""Sample actual autonomous choices in two owned, cloaked Win32 verification windows."""
import os
import sys
import time
from pathlib import Path
import psutil
import windows_test as win
import duo_test as duo

def run(binary, duration=75):
    os.environ["PRUNE_OFFSCREEN"]="1"
    assert win.set_dpi(-4)
    class App(win.Pet):
        def __init__(self):
            assert not win.find(win.CLASS,win.TITLE)
            self.hwnd=None
            self.proc=win.Popen([str(binary),"--verify"],cwd=win.ROOT,creationflags=win.CREATE_NO_WINDOW)
    pet=App()
    try:
        pet.ready()
        zy=duo.reset(pet)
        pet.m(1)
        assert pet.m(121,132765)
        proc=psutil.Process(pet.proc.pid)
        before=proc.cpu_times()
        actors=[pet,zy]
        faces=[set(),set()]
        walks=[set(),set()]
        initial=[p.m(0) for p in actors]
        start=time.perf_counter()
        peak=0
        while time.perf_counter()-start<duration:
            for i,p in enumerate(actors):
                for kind,channel,records in [('expression',328,faces),('walk',329,walks)]:
                    value=p.m(channel)
                    if value and value not in records[i]:
                        print('%.2f'%(time.perf_counter()-start),['Prune','zy'][i],kind,value,flush=True)
                        records[i].add(value)
            peak=max(peak,proc.memory_info().rss)
            time.sleep(.07)
        seconds=time.perf_counter()-start
        cpu=proc.cpu_times()
        print('seconds %.2f, CPU %.3f%% of %d threads, sampled peak RSS %.1f MiB' % (
            seconds,100*(cpu.user+cpu.system-before.user-before.system)/seconds/psutil.cpu_count(),
            psutil.cpu_count(),peak/1048576))
        for i,p in enumerate(actors):
            print(['Prune','zy'][i],p.m(7),'px, submitted frames',p.m(0)-initial[i],
                  'expressions',len(faces[i]),'gaits',len(walks[i]))
        assert all(faces) and all(walks)
    finally:
        pet.close()

if __name__=='__main__':
    run(Path(sys.argv[1]).resolve() if len(sys.argv)>1 else win.ROOT/'build'/'Prune.exe',
        int(sys.argv[2]) if len(sys.argv)>2 else 75)
