"""Exercise the real vine, hit test and drawer using a private verification pointer."""
import ctypes as C
import os, time, math
from world_gui_test import WorldSession, approach, away, check, check_grip, settle, wait, win
from world_orbit_test import move, rect

def verify(s, side):
    settle(s,0)
    p=s.pet
    old=s.grab()
    check_grip(old,side=side)
    r=s._bounds()
    unit=(r.bottom-r.top)/p.m(186)
    edge=r.right if side==1 else r.left
    name="vine" if side>0 else "vine-left"
    def mouse(x,y):
        p.m(220,win.packed(round(edge-side*x*unit),round(r.top+unit*y)))
    def hit(x,y):
        result=C.c_size_t()
        check(win.send(s.hwnd,0x84,0,win.packed(x,y),0x22,2000,C.byref(result)),"hit-test")
        return C.c_ssize_t(result.value).value
    def positions():
        return edge-side*p.m(222),r.top+p.m(223)
    mouse(65,172)
    time.sleep(.48)
    new=s.grab()
    check(new.size==old.size and p.m(221)==0 and hit(edge-side*4,r.top+80)==-1,"hidden vine blocked desktop")
    check(old.tobytes()!=new.tobytes(),"stationary vine")
    s.snapshot(name+"-closed")
    start=time.monotonic()
    mouse(38,74)
    wait(lambda:180<p.m(221)<780,'pivoting out',.5)
    s.snapshot(name+"-pivot")
    wait(lambda:p.m(221)==1000,'fully turned out',1)
    duration=time.monotonic()-start
    x1,y1=positions()
    check(abs(y1-(r.bottom+r.top)*.5)<=1 and abs(abs(x1-edge)-20*unit)<=1,"pivot not centred")
    check(hit(x1,y1)==1 and hit(x1,y1+int(35*unit))==-1,"ring hit mask")
    def angle():
        return p.m(226)/1000,p.m(227)/1000
    wait(lambda:angle()[1]<-18 and angle()[0]>0,"look up",1)
    s.snapshot(name+"-up")
    def rim():
        a=s.grab()
        lo,hi=(0,a.width-int(13*unit)) if side>0 else (int(13*unit),a.width)
        return a.crop((lo,int(196*unit),hi,int(236*unit))).tobytes()
    top=rim()
    extent=0
    for k in range(75):
        mouse(38-30*k/74,74+250*k/74)
        time.sleep(.014)
        check(positions()==(x1,y1),"handle drift")
        extent=max(extent,math.hypot(*angle()))
    wait(lambda:angle()[1]>18 and angle()[0]<0,"look down",1)
    check(extent<=26.1 and top!=rim(),"tilt projection")
    s.snapshot(name+"-down")
    for u,d in [(4,-1),(43,1)]:
        mouse(u,216)
        wait(lambda:d*angle()[0]>13,"horizontal tilt",1)
        check(positions()==(x1,y1) and hit(x1,y1)==1,"horizontal drift")
    mouse(20,216)
    wait(lambda:math.hypot(*angle())<.25,"neutral",1)
    x2,y2=positions()
    s.snapshot(name+"-show")
    bounds=s._bounds()
    check(s.grab().getpixel((x2-bounds.left,y2-bounds.top))[3]==1, "open center has no grab surface")
    k=(r.bottom-r.top)/432
    s.click((x2-bounds.left)/k,(y2-bounds.top)/k)
    check(not p.m(162) and not p.m(224),"tap opened the drawer")
    mouse(80,324)
    wait(lambda:p.m(221)==0 and s.grab().size==old.size,"fold after leaving",1)
    serial=p.m(228)
    for y in (28,398):
        x,u=approach(s,y)
        s.drag(x,u,x-side*12,u,.14)
        away(s)
        settle(s,0)
        check(not p.m(162) and p.m(228)==serial,"short pull opened the room or shed leaves")
    # Visible foliage can reposition the vine, never open it.
    approach(s)
    frame=s.grab()
    r,k,_=s._layout()
    yy=round(frame.height*.304)
    strip=round(12*unit)
    xx=max(range(frame.width-strip,frame.width) if side>0 else range(strip),
           key=lambda u:frame.getpixel((u,yy))[3])
    check(hit(r.left+xx,r.top+yy)==1,"visible sprig cannot slide")
    drops=p.m(244)
    dy=45 if r.top<win.monitors()[0].top+90 else -45
    s.drag(xx/k,yy/k,xx/k-side*80,yy/k+dy,.32)
    wait(lambda:p.m(244)>drops,"vertical shedding",2)
    check(not p.m(162) and p.m(228)==serial and p.m(244)-drops==1,"stem opened the drawer")
    check(abs(s._bounds().top-r.top-dy*k)<2,"vertical leaf drag")
    print("PASS leaf-only drag",side,"horizontal locked, released",p.m(244)-drops,flush=True)
    away(s)
    wait(lambda:not p.m(229),"single sprig did not retire",6)
    x,u=approach(s)
    s.drag(x,u,x-side*175,u,.45)
    check(p.m(228)==serial+1 and p.m(229)>20,"missing falling parts")
    overlay=s.sources["Bloom"]
    shot=overlay.capture()
    check(shot and shot.width>0 and any(shot.data[3::4]),"missing actual fall overlay")
    wait(lambda:p.m(233)>2,"leaves land",5)
    shot=overlay.capture()
    check(shot and shot.top+shot.height==win.monitors()[0].bottom,"missed floor")
    wait(lambda:not p.m(229),"scene did not retire",6)
    check(p.m(233)==p.m(234) and not win.visible(overlay.hwnd),"lost a leaf or stuck overlay")
    seed=p.m(230)
    check(seed!=getattr(s,"oldseed",None),"repeated random pattern")
    s.oldseed=seed
    away(s,False)
    settle(s,2)
    check(p.m(162)==2 and p.m(199)==side and not p.m(221),"inward ring pull")
    print(f"PASS dock {side:+d}, {unit:.2f}px/DIP, idle transparent except vine, reveal {duration:.3f}s, fixed 75 samples, 0px drift, max {extent:.2f}deg, {p.m(233)} landed, sequence={seed}, click-through outside, grabbable hole, hidden/tap/short pulls rejected, pull opens",flush=True)

if __name__=="__main__":
    os.environ["PRUNE_WORLD_TEST_SLOT"]=str(time.time_ns()%4000000000)
    with WorldSession() as s:
        if s.pet.m(26):s.pet.cmd(112)
        verify(s,1)
        work=win.monitors()[0]
        move(s,work.left+2,work.top+81)
        verify(s,-1)
