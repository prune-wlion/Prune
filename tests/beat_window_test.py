"""Native layered windows. No system keystrokes or outside pointer input."""
import sys,time,ctypes as c,statistics as stats
from windows_test import ROOT,check,wait,passed,style,packed
sys.path.insert(0,str(ROOT/"tools"))
from record_bean import Session,win,Surface,position,duo
from menu_test import Menu
from ctypes import wintypes as w
import psutil

def test(s):
    p,z=s.pet,s.zy
    check(p.m(85),"no wave mapping")
    s.sources["Ripple"]=r=Surface(p,"Ripple",title="Prune.Ripple")
    # Windows must actually accept both registrations. Validation instances
    # discard real input, then drive the classifier with identity-free packets.
    check(p.m(89,1)==3,"raw devices")
    check(p.m(89,0)==0,"unregister")
    passed("Windows accepted and released keyboard + mouse background registration")
    p.m(87,3)
    for packet in (0,4,5,6):
        check(not p.m(86,packet),"release or mouse move emitted a beat")
    check(not p.m(95),"phantom wave")
    process=psutil.Process(p.proc.pid)
    def cpu():
        q=process.cpu_times()
        return q.user+q.system
    period=.084
    latencies=[]
    t0=time.perf_counter()
    before=cpu()
    start=p.m(0)
    for i in range(60):
        time.sleep(max(0,t0+i*period-time.perf_counter()))
        check(p.m(86,1 if i%3 else 2)==3,"missed sync")
        time.sleep(.028)
        latencies.append(p.m(97)/1000)
        if i==8:
            check(r.grab(),"No wave")
            check(style(r.hwnd,-20)&0x080800a0==0x080800a0,"input styles")
            check(z.send(0x84,0,packed(z.m(8),s.floor+1)) in (-1,4294967295),"taskbar pet hit")
    sec=time.perf_counter()-t0
    use=(cpu()-before)/sec*100
    hz=(p.m(0)-start)/sec
    check(p.m(88)>1800 and hz>=24,"lost spin or frame rate")
    passed(f"60 signals at ~12/s. First submitted pair median {stats.median(latencies):.2f} ms, p95 {sorted(latencies)[56]:.2f} ms. {hz:.1f} fps, process CPU {use:.1f}% of one logical core, working set {process.memory_info().rss/1048576:.1f} MiB")
    wait(lambda:not p.m(95) and not r.front() and p.m(88)<60,"wave and orbit quiet",3.6)
    passed("Layer is transparent, non-activating, taskbar portion of pet is hit-transparent. Motion decayed")
    for m in range(3):
        p.m(87,m+3)
        replies=[p.m(86,1) for _ in range(20)]
        if m==0:check(set(replies)=={3},"sync")
        if m==1:check(replies==[1,2]*10,"alternation")
        if m==2:check(set(replies)=={1,2,3},"free mode")
    p.cmd(win.PAUSE)
    check(not p.m(86,1) and not p.m(95) and not r.front(),"pause not silent")
    p.cmd(win.PAUSE)
    p.cmd(duo.SHOW)
    check(p.m(86,2)==1,"solo response")
    p.cmd(duo.SHOW)
    passed("Modes, bursts, pause and single pet passed")
    h=p.m(7)
    center=(win.monitors()[0].right+win.monitors()[0].left)//2
    def separate():
        p.m(1)
        position(p,center-4*h,s.floor-1)
        position(z,center+4*h,s.floor-1)
        time.sleep(.4)
    def fixed(reason):
        wait(lambda:z.m(5)==7,reason+" enter sleep",5)
        origin=z.pos()
        for _ in range(55):
            time.sleep(.017)
            check(z.pos()==origin and z.m(38)==0 and z.m(5)==7 and z.m(21),reason+" sleep drift")
        passed(reason+" sleep locked at "+str(origin))
        p.cmd(duo.WAKE)
        wait(lambda:z.m(5)!=7,"wake")
    separate()
    p.cmd(duo.RECALL)
    wait(lambda:z.m(38)>550,"walking")
    p.cmd(606)
    check(p.m(86,1)==1,"sleeping zy reacted to a key")
    fixed("sleep expression during recall")
    separate()
    p.cmd(duo.CHASE)
    wait(lambda:z.m(38)>200,"chasing",8)
    p.cmd(duo.SLEEP)
    check(not p.m(86,1),"sleeping pair reacted to a key")
    fixed("paired nap in chase")
    p.cmd(win.RESET)
    p.cmd(264)
    z.cmd(2052)
    p.m(1)
    position(p,center,s.floor-1)
    position(z,win.monitors()[0].right-2*h,s.floor-1)
    # A nearby wall is optional as of 1.81. Replay a seed that elects to
    # climb here, then verify real wall contact, deferred sleep and descent.
    check(p.m(121,25),"set autonomous climbing seed")
    wait(lambda:z.m(81)==2 and abs(z.m(84))>1000,"autonomous vertical climb",12)
    p.cmd(606)
    p.m(76,0)
    while z.m(81)!=1:
        check(z.m(5)!=7 or z.m(21),"asleep on wall")
        time.sleep(.015)
    fixed("nap deferred until wall descent completed")
    separate()
    origin=p.pos()
    z.cmd(119)
    wait(lambda:p.m(96),"roll started",5)
    changes=[]
    while p.m(96):
        check(p.m(21) and p.m(9)==origin[1],"jumped during travel")
        changes.append((p.m(8),p.m(78)))
        time.sleep(.016)
    check(len(changes)>12 and max(y for _,y in changes)-min(y for _,y in changes)>5100,"no rotation")
    wait(lambda:p.m(28)==0,"greeting",9)
    passed(f"Ground approach over {p.m(8)-origin[0]} px, {len(changes)} samples, no lift or vertical travel")

if __name__=="__main__":
    check(win.set_dpi(-4),"DPI")
    s=Session()
    try:
        s.setup(False,limit=96)
        test(s)
    finally:s.close()
