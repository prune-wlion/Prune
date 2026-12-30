"""Live input + full HWND capture of our isolated Prune child. No desktop capture."""
from pathlib import Path
import sys,os,time,ctypes as C,math
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tests'))
from world_gui_test import *
from world_orbit_test import lens,angle,rect,stationary,move,pitch,corner_at
from world_capture import focus,FPS

def arrow_pixels():
    """Use the OS cursor and replay our test's local pointer on the capture."""
    g=C.windll.gdi32; u=C.windll.user32
    h=C.c_void_p
    for fn in (g.CreateCompatibleDC,g.CreateDIBSection,g.SelectObject,u.LoadCursorW):
        fn.restype=h
    dc=h(g.CreateCompatibleDC(None))
    data=h()
    bmi=(C.c_int*11)(40,36,-36,0x200001)
    bmp=h(g.CreateDIBSection(dc,C.byref(bmi),0,C.byref(data),None,0))
    prev=h(g.SelectObject(dc,bmp))
    icon=h(u.LoadCursorW(None,32512))
    try:
        check(u.DrawIconEx(dc,0,0,icon,36,36,0,None,3),"cursor")
        g.GdiFlush()
        return C.string_at(data,36*36*4)
    finally:
        g.SelectObject(dc,prev)
        g.DeleteObject(bmp);g.DeleteDC(dc)

class Lab(WorldSession):
    cursor=None
    data=None
    probe=None
    def _packet(self):
        shots=super()._packet()
        if self.probe:self.probe(shots)
        if not self.cursor:return shots
        if self.data is None:self.data=arrow_pixels()
        return (*shots,("Cursor",focus.Frame(1,*self.cursor,36,36,self.data)))
    def mouse(self,x,y,msg):
        r,k,_=self._layout()
        self.cursor=(round(x),round(y))
        pointer(self,msg,x-r.left,y-r.top,int(msg in (0x201,0x203)))
    def go(self,key,t,dur,x,y,dx,dy,speed=False):
        # The trajectory is defined in physical coordinates, even while the
        # actual layered window moves on receipt of each WM_MOUSEMOVE.
        if not hasattr(self,"steps"):self.steps={}
        if key not in self.steps:
            r,k,_=self._layout()
            self.steps[key]=(r.left+x*k,r.top+y*k,k)
        x0,y0,k=self.steps[key]
        a=min(1,max(0,t/dur))
        v=a*a*(3-2*a) if not speed else a*a
        self.mouse(x0+v*dx*k,y0+v*dy*k,0x201 if t<.00001 else 0x200)
        if a>=.99999:self.mouse(*self.cursor,0x202)
    def clicktwice(self,x,y):
        pt=point(self,x,y)
        for kind in [0x201,0x202,0x203,0x202]:
            self.mouse(*pt,kind)

class Drag:
    def __init__(self,s,pet,x,y,dt=1.1):
        self.p=pet; self.start=pet.pos(); self.end=point(s,x,y);self.dt=dt;self.done=False
        self.p.mouse(0x201,self.start)
    def __call__(self,t):
        if self.done:return
        v=min(1,t/self.dt);v=v*v*(3-2*v)
        pt=tuple(round(x+(y-x)*v) for x,y in zip(self.start,self.end))
        self.p.mouse(0x200,pt)
        if v>=1:
            self.done=True
            self.p.mouse(0x202,pt)

def prepare(wide=False):
    os.environ["PRUNE_WORLD_TEST_SLOT"]=str(int(time.time_ns()//1000)%4000000000)
    s=Lab(size=(1440,960) if wide else (1280,1280))
    v=s.viewport
    r=win.monitors()[0]
    s.setup()
    if s.pet.m(26):s.pet.cmd(112)
    s.pet.m(172,11)
    s.pet.m(171,0)
    if wide:
        bottom=r.bottom
        s.viewport=View(r.right-1440,bottom-960,r.right,bottom)
    else:
        s.viewport=View(max(v.left,v.right-1600),max(v.top,v.bottom-1600),v.right,v.bottom)
    return s

def seated_pair(s):
    s.open()
    inside(s,s.pet,185,398)
    inside(s,s.zy,243,398)
    wait(lambda:s.pet.m(164)==s.zy.m(164)==14, "both on the common cushion",6)
    time.sleep(.3)

def orbit(s):
    """One continuous take; held angles, inertia, reset and dock are measured."""
    seated_pair(s)
    work=win.monitors()[0]
    move(s,work.right-1060,work.bottom-805,.5)
    stationary(s)
    p=s.pet
    check(p.m(199)==0,'floating')
    def say(name):
        print(name,round(angle(s),2),rect(s),p.m(199),flush=True)
    info={}
    def step(t):
        f=round(t*FPS)
        # Front, pull the top left corner toward the right, then let go.
        if f==0:s.snapshot('front');say("front")
        if f==20:s.mouse(*point(s,30,30),0x200)
        if 36<=f<=84:s.go(1,(f-36)/FPS,48/FPS,30,30,99,69,True)
        if f==84:info['released']=angle(s);say('released')
        if f==89:s.cursor=None
        if f==132:s.snapshot('wall');info['settled']=angle(s);say('settled')
        if f==199:
            x,y=lens(angle(s),pitch(s))(20,417,164)
            s.mouse(*point(s,x,y),0x200)
        if f==210:s.clicktwice(*lens(angle(s),pitch(s))(20,417,164))
        if f==220:s.cursor=None
        if f==240:
            say("front again")
            check(abs(angle(s))<.1,"double-click")
        if f==252:s.mouse(*point(s,402,30),0x200)
        if 263<=f<=307:s.go(2,(f-263)/FPS,44/FPS,402,30,-130,82)
        if f==314:s.cursor=None
        if f==340:s.snapshot('door');say("door wall")
        if f==372:
            x,y=lens(angle(s),pitch(s))(216,12,-205)
            info['beam']=(x,y)
            r,k,_=s._layout()
            info['delta']=(work.right-r.right-6)/k
            s.mouse(*point(s,x,y),0x200)
        if 384<=f<=434:s.go(3,(f-384)/FPS,50/FPS,*info['beam'],info['delta'],48)
        if f==434:say("edge release")
        if f==451:s.cursor=None
        if f==486:say("docked");s.snapshot('closed');check(p.m(162)==0,"fold")
        if f==490:
            r=s._bounds()
            s.cursor=(r.right-26,(r.top+r.bottom)//2)
            p.m(220,win.packed(*s.cursor))
        if f==504:info["pull"]=approach(s)
        if 504<=f<=543:s.go(4,(f-504)/FPS,39/FPS,*info["pull"],-615,0)
        if f==544:away(s,False)
        if f==551:s.cursor=None
        if f==582:
            say("reopened")
            check(p.m(162)==2 and abs(angle(s))<.1,'open')
        if f==599:info['corner']=corner_at(s,1)
        if 600<=f<=660:s.go(5,(f-600)/FPS,60/FPS,*info['corner'],0,302)
        if f==664:s.cursor=None
        if f==684:
            check(pitch(s)>89.99 and abs(angle(s))<.1,'top')
            s.snapshot('ceiling')
        if 708<=f<=774:s.go(6,(f-708)/FPS,66/FPS,28,28,342,0)
        if f==785:
            check(angle(s)>89,'top rotated')
            info['corner']=corner_at(s,3)
        if 794<=f<=839:s.go(7,(f-794)/FPS,45/FPS,*info['corner'],0,-295)
        if f==859:
            check(abs(pitch(s))<.1,'level')
            s.clicktwice(*corner_at(s,0))
        if f==860:s.cursor=None
    s.take(30.5,step)
    s.save('orbit')
    check(info['settled']>info['released']+.2,'coasting')
    print("PASS one continuous take from square through both 3D walls and back",flush=True)

def pull(s,duration,*args):
    s.take(duration,lambda t:s.drag(*args) if t==0 else None)

def demo(s):
    p,z=s.pet,s.zy
    s.collapse()
    s.take(.5)
    a,b=approach(s)
    pull(s,1.15,a,b,a,b-73,.62)
    a,b=approach(s)
    pull(s,2.24,a,b,a-210,b,.9)
    away(s,False)
    check(s.view==2,"room")
    s.take(3.0,Drag(s,p,185,396,1.35))
    s.take(3.1,Drag(s,z,243,398,1.28))
    check(p.m(163)==z.m(163)==3,"drag in")
    s.snapshot("day")
    s.take(.8)
    pull(s,1.94,13,216,269,214,.9)
    a,b=approach(s)
    pull(s,2.21,a,b,a-313,b-2,1.25)
    away(s,False)
    pull(s,2.3,z.m(182),z.m(183)-20,-153,290,1.06)
    check(z.m(163)==0,"zy to desktop")
    pull(s,2.5,p.m(182),p.m(183)-25,-268,273,1.12)
    check(p.m(163)==0,"prune to desktop")
    pull(s,2.1,9,210,320,215,.94)
    check(p.m(162)==0,"retract")
    s.save("side-nest")

def nest(s):
    seated_pair(s)
    s.snapshot('together')
    s.collapse()
    settle(s,0)
    p=s.pet
    work=win.monitors()[0]
    r=s._bounds()
    s.viewport=View(work.right-410,r.bottom-362,work.right,r.bottom+48)
    s.size=(800,800)
    samples=(.405,.445,.67,.447,.56,.518,.55,.505,.34,.405,.28,.57,.67,.48,.672)
    for k,at in enumerate(samples):
        check(p.m(207,k+1),"requires residents")
        saved=[]
        def step(t):
            if not saved and p.m(209)>700+5800*at:
                saved.append(s.snapshot("visitor%02d"%k))
                if k==11:s.snapshot("doorway")
        s.take(7.4,step)
        for extra in range(20):
            if not p.m(208):break
            s.take(.2,step)
        check(saved and not p.m(208) and not p.m(162),"end of door visit")
        print('PASS gesture',k,flush=True)
    s.save("nest")

def journey(s):
    p,z=s.pet,s.zy
    s.open()
    s.take(1.2,lambda t:s.drag(402,30,272,108,.97) if not t else None)
    print("angle",angle(s))
    check(angle(s)<-28,"door not visible")
    seen=set()
    for i in [1,2]:
        p.m(204,i)
        for j in range(24):
            def action(t):
                a=(p,z)[i-1]
                if a.m(205) and i not in seen:
                    seen.add(i)
                    s.snapshot('crossing'+str(i))
                    print('sill',i,angle(s),a.m(182),a.m(183),p.m(206),flush=True)
            s.take(.65,action)
            if (p,z)[i-1].m(163)==3:break
        if i==1:
            pt=lens(angle(s),pitch(s))(185,398,0)
            s.click(*pt)
            s.take(1.6)
    s.take(2)
    s.save('journey')
    check(len(seen)==2,'threshold')

def bloom(s):
    """Local pointer in the real dock window, at a fixed magnification."""
    s.collapse()
    settle(s,0)
    r=s._bounds()
    center=(r.top+r.bottom)//2
    s.viewport=View(r.right-162,center-180,r.right,center+180)
    s.size=(486,1080)
    k=(r.bottom-r.top)/432
    keys=[(0,82,189),(.65,76,181),(1.15,28,166),(2,24,161),(3.36,13,262),(4.09,20,266),
          (4.88,44,216),(5.64,5,216),(6.24,20,216),(6.94,20,216),(7.8,83,274),(8.6,112,296)]
    def frame(t):
        for (a,x,y),(b,u,v) in zip(keys,keys[1:]):
            if a<=t<=b:
                z=.5-.5*math.cos(math.pi*(t-a)/(b-a))
                s.cursor=round(r.right-k*(x+z*(u-x))),round(r.top+k*(y+z*(v-y)))
                s.pet.m(220,win.packed(*s.cursor))
                break
    s.video('bloom',8.6,frame)

def seasons(s):
    """Two independent full strokes. Keep the floor in shot throughout."""
    seated_pair(s)
    s.collapse()
    settle(s,0)
    r=s._bounds()
    work=win.monitors()[0]
    top=r.top-20
    height=work.bottom-top+9
    s.viewport=View(r.right-856,top,r.right,work.bottom+9)
    s.size=(1028,round(height*.6)*2)
    seeds=[]
    for run in range(2):
        s.take(.63)
        r=s._bounds()
        s.cursor=r.right-30,round((r.bottom+r.top)*.5)
        s.pet.m(220,win.packed(*s.cursor))
        s.take(.34)
        x,y=approach(s)
        s.cursor=point(s,x,y)
        s.take(.45)
        span=(44 if not run else 17)/FPS
        def drag(t):
            s.go(73+run,min(t,span),span,x,y,-(336 if not run else 221),0)
        s.take(span+1/FPS,drag)
        s.cursor=None
        away(s,False)
        s.take(3.96)
        # Contacts can add secondary arcs. Keep recording their actual
        # lifetime and the fade rather than cutting at the free-fall time.
        for _ in range(25):
            if not s.pet.m(229):break
            s.take(.16)
        seeds.append(s.pet.m(230))
        landed,emitted,live=s.pet.m(233),s.pet.m(234),s.pet.m(229)
        print("stroke",run,"landed",landed,"released",emitted,"remaining",live,flush=True)
        check(landed==emitted and not live,"landing")
        if not run:
            s.pet.m(161,0)
            s.take(1.24)
    check(seeds[0]!=seeds[1],"identical showers")
    print("landed twice",seeds,flush=True)
    s.save("seasons")

def brush(s):
    """Real clamped vertical strokes; both pets stay on the work-area floor."""
    from record_bean import position
    w=win.monitors()[0]
    settle(s,0)
    p,z=s.pet,s.zy
    start=p.m(228)
    p.m(76,0)
    for a,offset in [(p,86),(z,219)]:
        position(a,w.right-offset,w.bottom-1)
    wait(lambda:p.m(21) and z.m(21),"floor",3)
    s.viewport=View(w.right-475,w.bottom-1250,w.right,w.bottom+6)
    s.size=(570,1508)
    s.take(.3)
    def stroke(j,dy):
        r=s._bounds()
        s.cursor=r.right-30,(r.top+r.bottom)//2
        p.m(220,win.packed(*s.cursor))
        s.take(.34)
        x,y=approach(s)
        if j in (1,3):
            # Drag a solid leaf. Even a large horizontal component must
            # never turn this action into a pull on the ring.
            frame=s.grab()
            _,k,_=s._layout()
            y=round(frame.height*.304)
            x=max(range(frame.width-round(12*k),frame.width),
                  key=lambda x:frame.getpixel((x,y))[3])
            check(frame.getpixel((x,y))[3]>130,"no physical sprig")
            x,y=x/k,y/k
            s.cursor=point(s,x,y)
            p.m(220,win.packed(*s.cursor))
            s.take(.3)
        a=p.m(244)
        duration=round((.32 if j==0 else .92)*FPS)/FPS
        def tick(t):
            s.go(110+j,t,duration,x,y,(-26 if j==3 else 0),dy)
            p.m(220,win.packed(*s.cursor))
            check(not p.m(162) and p.m(228)==start,"vertical drag opened the room")
        s.take(duration+1/FPS,tick)
        s.take(.22)
        s.cursor=None
        away(s,False)
        s.take(.43)
        n=p.m(244)-a
        print("leaf" if j in (1,3) else "ring",j,dy,"dropped",n,flush=True)
        check(n==0 if not j else 0<n<=4,"unexpected vertical shed count")
    stroke(0,-9)
    stroke(1,-145)
    s.take(2.6)
    stroke(2,204)
    s.take(2.75)
    stroke(3,-118)
    s.take(3.6)
    check(p.m(229)==0,"fall did not settle")
    print("PASS up/down released",p.m(244),"notice,hit",[(a.m(241),a.m(242)) for a in [p,z]],flush=True)
    s.save("brush")

def exterior(s):
    """Local HWND pointer, original alpha layers, normal time throughout."""
    seated_pair(s)
    s.collapse()
    settle(s,0)
    p=s.pet
    r=s._bounds()
    work=win.monitors()[0]
    top=max(work.top,r.top-250)
    s.viewport=View(work.right-1216,top,work.right,work.bottom+4)
    s.size=(1216,(work.bottom+5-top)//2*2)
    log=[]
    def check_visible(t):
        a=s.nest.capture()
        check(a and a.width and max(a.data[3:120*a.width*4:4])>80,"empty drawer frame")
        log.append((p.m(245),a.width))
    def drag(key,x,y,dx,dy,frames):
        def tick(t):
            s.go(key,t,frames/FPS,x,y,dx,dy)
            if key==11:
                log.append((p.m(245),s._bounds().left))
        s.take((frames+1)/FPS,tick)
        s.cursor=None
    def pin():
        r=s._bounds()
        s.cursor=(r.right-30,(r.top+r.bottom)//2)
        p.m(220,win.packed(*s.cursor))
        s.take(.35,check_visible)
        return approach(s)
    s.take(.48,check_visible)
    x,y=pin()
    start=p.m(244)
    drag(10,x,y,0,-132,29)
    away(s,False)
    s.take(.78,check_visible)
    count=p.m(244)-start
    check(1<=count<=4,f"vertical shower count {count}")
    print("vertical release",count,flush=True)
    x,y=pin()
    drag(11,x,y,-207,0,28)
    away(s,False)
    s.take(1.22,check_visible)
    settle(s,2)
    bail=s.sources["Bail"]
    shot=bail.capture()
    r=s._bounds()
    check(shot and abs(shot.left+shot.width//2-r.left)<=1,"external anchoring")
    bx=round(shot.width*.298)
    by=round(shot.height*.656)
    s.cursor=shot.left+bx,shot.top+by
    s.shot("outside")
    for msg in (0x201,0x202):
        check(win.send(bail.hwnd,msg,int(msg==0x201),win.packed(bx,by),0x22,2000,C.byref(C.c_size_t())),"ring")
    check(p.m(240)>0,"ring did not react")
    s.take(.75)
    for x,y in [(101,72),(90,152),(380,255),(240,389)]:
        s.cursor=point(s,x,y)
        s.click(x,y)
        s.take(.56)
    check(p.m(243)>=3,"model contact")
    motion=[]
    def shift(t):
        s.go(12,t,24/FPS,213,424,-241,97)
        motion.append(max(abs(p.m(238)),abs(p.m(239))))
    s.take(25/FPS,shift)
    s.cursor=None
    s.take(.85)
    check(max(motion)>100 and p.m(199)==0,"bottom frame drag")
    check(p.m(236)>930,"garland missing")
    initial=p.m(237)
    drag(13,14,14,104,51,29)
    s.take(1.15)
    check(p.m(237)==initial+1 and p.m(229)>0,"frame release")
    s.shot("flutter")
    s.take(2.65)
    s.clicktwice(15,15)
    s.take(1.37)
    check(abs(angle(s))<1,"reset")
    p.m(161,0)
    s.take(1.69,check_visible)
    settle(s,0)
    x,y=pin()
    drag(15,x,y,-141,0,18)
    away(s,False)
    s.take(.95,check_visible)
    settle(s,2)
    drag(16,5,212,329,0,18)
    s.take(1.39,check_visible)
    settle(s,0)
    print("PASS ring, clicks",p.m(243),"peak response",max(motion),
          "frame releases",p.m(237),"sight/contact",[(a.m(241),a.m(242)) for a in [p,s.zy]],
          "nonempty samples",len(log),flush=True)
    s.save("exterior")

def signatures(s,more=False):
    """Program the same door contacts used by autonomous visits."""
    seated_pair(s)
    s.collapse()
    settle(s,0)
    r=s._bounds()
    s.viewport=View(r.right-263,r.top-14,r.right,r.bottom+12)
    s.size=(472,1212)
    s.take(.85)
    # Both moving doors must pass behind the same centre pin and live vine.
    s.pet.m(220,win.packed(r.right-41,(r.top+r.bottom)//2-90))
    s.take(.52)
    x,y=s.pet.m(222),s.pet.m(223)
    check(s.pet.m(221)==1000 and y==(r.bottom-r.top)//2,"centred pull")
    for i in ([17,32,39] if more else [0,5]):
        check(s.pet.m(207,i+1),"peek")
        def peek(t):
            check((s.pet.m(222),s.pet.m(223))==(x,y) and s.pet.m(221)==1000,"pin moved with door")
            if round(t*FPS)==round(.95*FPS):
                check(s.pet.m(231)==int(i in (5,32,39)),"emblem")
                if not more:s.shot('plum-door' if i==0 else 'zy-door')
                s.snapshot("door-with-ring-"+str(i))
                a=s.grab()
                # Exclude blank space next to the hinge. The actual vine
                # must still be visible on top of the painted door.
                from_edge=round(a.height*12/s.pet.m(186))
                area=a.crop((a.width-from_edge,round(a.height*.806),a.width,round(a.height*.923)))
                check(sum(g>r and g>b and alpha>110 for r,g,b,alpha in area.getdata())>50,
                      "hinge obscured the foreground stem")
        s.take(7.62,peek)
    away(s,False)
    s.take(.48)
    s.save("peeks" if more else "doors")

def garden(s):
    """Come close, slide along the vine, disengage and pull out the house."""
    p=s.pet
    seated_pair(s)
    s.collapse()
    settle(s,0)
    r=s._bounds()
    center=(r.top+r.bottom)//2
    s.viewport=View(r.right-820,center-366,r.right,center+366)
    s.size=(1024,914)
    info={}
    def frame(t):
        i=round(t*FPS)
        if i==1:s.snapshot('closed')
        if i<206:
            keys=[(0,141,175),(24,121,165),(48,20,151),(64,20,151),
                  (100,34,289),(126,19,219),(148,105,218),(166,117,205),(187,20,216),(205,20,216)]
            for (f1,x1,y1),(f2,x2,y2) in zip(keys,keys[1:]):
                if f1<=i<=f2:
                    v=.5-.5*math.cos(math.pi*(i-f1)/(f2-f1))
                    k=(r.bottom-r.top)/432
                    s.cursor=(round(r.right-k*(x1+v*(x2-x1))),round(r.top+k*(y1+v*(y2-y1))))
                    p.m(220,win.packed(*s.cursor))
                    break
            if i==65:
                check(p.m(221)==1000,"flip")
                s.snapshot("pull-ring")
            if i==163:check(p.m(221)==0,"fold")
        if i==206:
            l,t0,right,b=rect(s)
            info['ring']=((s.cursor[0]-l)*432/(b-t0),(s.cursor[1]-t0)*432/(b-t0))
        if 206<=i<=276:s.go(61,(i-206)/FPS,70/FPS,*info['ring'],-325,0)
        if i==277:
            away(s,False)
            s.cursor=None
        if i==313:
            check(p.m(162)==2 and s.grab().width==r.bottom-r.top,"room")
            info['c']=corner_at(s,1)
        if 313<=i<=378:s.go(62,(i-313)/FPS,65/FPS,*info['c'],-288,79)
        if i==379:s.cursor=None
        if i==399:info['c']=corner_at(s,1)
        if 399<=i<=465:s.go(63,(i-399)/FPS,66/FPS,*info['c'],-265,0)
        if i==466:s.cursor=None
        if i==504:
            check(abs(angle(s))>145 and pitch(s)>12,"front wall")
            print('garden wall',angle(s),pitch(s),flush=True)
            s.snapshot("garden-wall")
        if i==554:s.clicktwice(*corner_at(s,0))
        if i==555:s.cursor=None
    s.take(20.6,frame)
    check(abs(angle(s))+abs(pitch(s))<.1,"double-click reset")
    s.save("vine")

def shelf(s):
    """Real transfer poses sampled via the normal home scheduler."""
    s.open()
    inside(s,s.pet,205,352)
    # Keep the other pet out of the line of sight to the bottom shelf.
    inside(s,s.zy,129,358)
    s.drag(28,28,93,102,.8)
    stationary(s)
    rect=s._bounds()
    s.viewport=View(rect.left-10,rect.top-10,rect.right+10,rect.bottom+10)
    s.size=(828,828)
    print('view',angle(s),pitch(s),flush=True)
    for actor,index,label in [(s.pet,4,'prune'),(s.zy,3,'zy')]:
        check(actor.m(219,index),'requesting object')
        wait(lambda: actor.m(164)==5 and actor.m(176)==index+1,'start reaching',30)
        print('picking up',label,actor.m(182),actor.m(183),flush=True)
        seen=set()
        def sample(t):
            a=actor.m(164)
            f=actor.m(216)
            k=f//200
            if a in (5,6) and (a,k) not in seen and 70<=f%200<160:
                s.snapshot("rack-%s-%d-%d"%(label,a,k))
                seen.add((a,k))
        s.take(4.4 if actor is s.pet else 7.2,sample)
        wait(lambda: actor.m(164)==6,'return to shelf',37)
        s.take(3.1 if actor is s.pet else 5.9,sample)
        check(actor.m(176)==0 and len(seen)>=8, 'object should be back')
        print('PASS',label,len(seen),'reaching and putting back',flush=True)
    s.save("shelf")

def spin(s):
    """One uncut horizontal orbit through both former stops."""
    seated_pair(s)
    r=s._bounds()
    s.viewport=View(r.left-6,r.top-6,r.right+6,r.bottom+6)
    s.size=(820,820)
    info={'last':0,'sweep':0}
    def step(t):
        f=round(t*FPS)
        a=angle(s)
        info['sweep']+=math.remainder(a-info['last'],360)
        info['last']=a
        for j in range(4):
            start=6+j*99
            if f==start:info['joint']=corner_at(s,2)
            if start<=f<=start+78:
                s.go(100+j,(f-start)/FPS,78/FPS,*info['joint'],310,76 if j==0 else 0)
            if f==start+82:s.cursor=None
        if f==411:
            print('continuous sweep',info['sweep'],flush=True)
            check(info['sweep']>360,'incomplete revolution')
            s.clicktwice(*corner_at(s,0))
        if f==412:s.cursor=None
    s.take(15.4,step)
    stationary(s)
    check(abs(angle(s))+abs(pitch(s))<.1,'could not return to front')
    s.save("spin")

def indoor(s,more=False):
    """Frame the actual app's rug and play back a small sample of the 90 scores."""
    s.open()
    p,z=s.pet,s.zy
    inside(s,p,158,359)
    inside(s,z,274,359)
    s.drag(28,28,77,116,.78)
    stationary(s)
    r=s._bounds()
    s.viewport=View(r.left-30,r.top-30,r.right+30,r.bottom+30)
    s.size=(864,864)
    print("lens",angle(s),pitch(s),flush=True)
    for k in ([61,66,73,77,80,82,85,89] if more else [2,7,16,20,25,32,40,42,47,52,57,58]):
        a=z if 20<=k<40 or 70<=k<80 else p
        print('select',k,[(q.m(164),q.m(214)) for q in (p,z)],flush=True)
        wait(lambda:p.m(215,k+1),"eligible for play %d"%k,10)
        wait(lambda:a.m(214)==k+1, "ready for play %d"%k,12)
        saved=[]
        def sample(t):
            u=a.m(216)
            if (40<=k<60 or k>=80) and 40<u<960 and a.m(214):
                check(abs(z.m(216)-u)<80,"duet clock drift")
            if not saved and u>=int({2:475,7:655,16:514,20:320,25:580,32:450,40:360,42:380,47:640,52:642,57:265,58:465}.get(k,485)):
                saved.append(s.snapshot('indoor%02d'%k))
        s.take(6.08,sample)
        check(saved, 'missing native frame')
        print('PASS play',k,flush=True)
    s.save('carpet' if more else 'indoor')

def doorway_overlap(door, body, left):
    # Count opaque intersections, excluding the foreground vine. Both
    # sources are our own --verify surfaces in physical desktop pixels.
    trim=round(door.height*12/432)+1
    lo=max(door.left+(trim if left else 0),body.left)
    hi=min(door.left+door.width-(0 if left else trim),body.left+body.width)
    if lo>=hi:return 0
    total=0
    for y in range(max(door.top,body.top),min(door.top+door.height,body.top+body.height)):
        i=((y-door.top)*door.width+lo-door.left)*4+3
        j=((y-body.top)*body.width+lo-body.left)*4+3
        n=(hi-lo)*4
        total+=sum(a>192 and b>192 for a,b in zip(door.data[i:i+n:4],body.data[j:j+n:4]))
    return total


def threshold(s,left=False):
    """A closed door, both home routes and both exits without moving the house."""
    from record_bean import position
    import world_capture
    p,z=s.pet,s.zy
    s.collapse()
    work=win.monitors()[0]
    if left:
        s.open()
        move(s,work.left+4,work.bottom-934)
        settle(s,0)
        check(p.m(199)==-1,"left-hand door")
    r=s._bounds()
    # The right-hand run uses the current 48/39 DIP setup. The left
    # deliberately reverses their size order, within the same take.
    pd,zd=(60,76) if left else (48,39)
    p.cmd(200+pd)
    z.cmd(2000+zd)
    check(p.m(12)==pd and z.m(12)==zd,"actor sizes")
    k=p.m(7)
    edge=work.left if left else work.right
    d=1 if left else -1
    span=round(9*k/2)*2
    height=round((work.bottom-r.bottom+max(k,z.m(7))*2.4+74)/2)*2
    s.viewport=View(edge if left else edge-span,work.bottom-height+8,edge+span if left else edge,work.bottom+8)
    s.size=(span,height)
    anchor=(r.left if left else r.right),r.top,r.bottom
    position(p,edge+d*round(5.62*k),work.bottom-1)
    position(z,edge+d*round(7.78*k),work.bottom-1)
    wait(lambda:p.m(21) and z.m(21),'prepared on floor')
    prefix="left-" if left else ""
    original=world_capture.FPS
    world_capture.FPS=60
    s.take(.4)
    for coming in (True,False):
        for who,actor in enumerate((p,z)):
            stages=set()
            seen=set()
            measured=[]
            h=actor.m(7)
            key="Zy" if who else "Body"
            overlap=0
            def probe(shots):
                nonlocal overlap
                layers=dict(shots)  # _packet returns native back-to-front order.
                if "Nest" not in layers or layers["Nest"].width<=r.right-r.left:return
                for name in ([key] if who else [key,"Ball"]):
                    if name not in layers:continue
                    count=doorway_overlap(layers["Nest"],layers[name],left)
                    if not count:continue
                    check(list(layers).index(name)>list(layers).index("Nest"),
                          f"{name} behind the swinging leaf at {count} opaque pixels")
                    if name==key:overlap=max(overlap,count)
            s.probe=probe
            check(p.m(204 if coming else 218,1<<who),"transition")
            start=time.monotonic()
            def verify(t):
                q=s._bounds()
                check(p.m(162)==0 and anchor==((q.left if left else q.right),q.top,q.bottom), "drawer moved at door")
                stage=actor.m(213)
                stages.add(stage)
                if stage>=6:
                    check(actor.m(7)==h,"size change while crossing")
                if not measured and p.m(206)>=993:
                    shot=s.grab().getchannel("A")
                    # Ignore only the known 12 DIP stem. Its leftmost or
                    # rightmost pixel is still the actual hinge boundary.
                    crop=round(12*shot.height/p.m(186))
                    bounds=shot.crop((crop if left else 0,0,shot.width if left else shot.width-crop,shot.height)).getbbox()
                    check(p.m(231)==who, "door owner")
                    s.snapshot(prefix+("arrive" if coming else "leave")+"-panel-"+str(who))
                    check(bounds,"missing leaf")
                    a,b,c,e=bounds
                    c+=crop
                    check(1.15*h<=e-b<=1.50*h and 1.15*h-1<=c-a<=1.50*h+1,
                          f"leaf size {(c-a,e-b)} for {h}")
                    measured.append((c-a,e-b))
                    print("leaf",prefix or "right",("Prune","zy")[who],"in" if coming else "out",
                          f"body {h}px, panel {c-a}x{e-b}px, ratio {(e-b)/h:.3f} at {time.monotonic()-start:.3f}s",flush=True)
                if p.m(206)>365 and stage not in seen and (
                       (stage in (6,11,14) and actor.m(217)>770) or
                       (stage==8 and actor.m(217)>510) or
                       (stage==13 and actor.m(217)>245) or
                       (stage==15 and actor.m(217)>390)):
                    shot=s.grab()
                    size=shot.height/432
                    upper=shot.crop((0,0,shot.width,int(410*size-1.51*h))).getchannel("A").getbbox()
                    check(upper and (upper[2] if left else shot.width-upper[0])<=round(12*size)+1,
                          "stem hidden or wider than the closed vine")
                    seen.add(stage)
                    s.shot(prefix+("arrive" if coming else "leave")+str(who)+"-"+str(stage))
            while time.monotonic()-start<23:
                s.take(.3,verify)
                if actor.m(163)==(3 if coming else 0):break
            check(actor.m(163)==(3 if coming else 0), "resident transfer")
            if coming:
                check(({6,7,8,13} if not who else {9,10,11,13})<=stages and 12 not in stages,
                      "lost approach stages or stopped on sill")
            else:
                check(({14,15,17} if not who else {14,13,16,17})<=stages,"lost exit stages")
            s.probe=None
            check(measured,"no opening for this pet")
            check(overlap>.035*h*h,f"no visible crossing over leaf for {key}, peak overlap {overlap}")
            s.take(.37)
            check(s.grab().width==r.right-r.left and p.m(206)==0,"return to grip")
            print("PASS edge",who,coming,sorted(stages),sorted(seen),"front pixels",overlap,flush=True)
    s.save(prefix+"threshold")
    world_capture.FPS=original

def tour(s):
    p,z=s.pet,s.zy
    s.open()
    inside(s,p,63,148)
    inside(s,z,126,148)
    p.m(172,23);p.m(171,5)
    s.take(3.1)
    s.snapshot('night')
    print("sleep",[(a.m(182),a.m(183),a.m(164)) for a in (p,z)],flush=True)
    s.take(1.8)
    s.click(z.m(182),z.m(183)-21)
    s.click(214,398)
    s.take(6.6)
    p.m(172,6);p.m(171,1)
    s.take(1.7)
    s.snapshot('rain')
    s.click(p.m(182),p.m(183)-25)
    s.click(344,378)
    for j in range(18):
        s.take(1)
        if p.m(176):
            print("retrieve",p.m(182),p.m(183),p.m(176),flush=True)
            s.snapshot("toy")
            s.take(6.2)
            break
    s.save("life")
    check(z.m(183)>351 and j<17,"room navigation")

def decor(s):
    from record_menus import room
    room(s)

if __name__=="__main__":
    for which in sys.argv[1:] or ["orbit","demo","nest","tour","decor","journey"]:
        with prepare(which=="orbit") as s:
            dict(brush=brush,exterior=exterior,bloom=bloom,seasons=seasons,doors=signatures,peeks=lambda s:signatures(s,True),vine=garden,shelf=shelf,spin=spin,orbit=orbit,demo=demo,tour=tour,decor=decor,nest=nest,journey=journey,indoor=indoor,carpet=lambda s:indoor(s,True),threshold=threshold,mirror=lambda s:threshold(s,True))[which](s)

