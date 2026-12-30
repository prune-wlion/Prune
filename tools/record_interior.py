"""Reproducible UIA interaction take. The three panels are actual child
HWNDs, served by our own UIA test provider. Only recorder-owned artwork
and the verifier's live layered frames are included in the recording.
No screen reads or input injection. Run from the repository root.
"""
import os, time, math, ctypes as C, json, threading, sys
from functools import lru_cache
os.environ.update(PRUNE_TEST_BUILD="1",PRUNE_OFFSCREEN="1")
import record_playground as r
from record_playground import win, check, W, focus
from PIL import Image, ImageDraw, ImageWin
import imageio_ffmpeg
import psutil
OUT=r.ROOT/"verification"/"interior4"
OUT.mkdir(exist_ok=True,parents=True)
dll=C.CDLL(str(r.ROOT/"build"/"interior_stage.dll"))
dll.provide.argtypes=W.HWND,W.WPARAM,W.LPARAM
dll.provide.restype=C.c_ssize_t
WID,H=920,476
parts={}
challenge=[
    ("探一探","Prune 让绿球试探工具栏，zy 沿分隔线往上爬。"),
    ("跟着边界走","抬高工具栏，再拉宽侧栏。留意它们贴住边缘时的重心变化。"),
    ("借过一下","指针稍作停留，Prune 看一眼，往旁边滚开。"),
    ("脚下空了","收起工具栏，Prune 失去支撑。再收起侧栏，zy 也松开了。")
]
auto="--autonomy" in sys.argv
platform="--platform" in sys.argv
episode=next((s for s in ("together","apart","lost","corner","hang","platform","drag") if "--"+s in sys.argv),"")
upper=92 if episode=="apart" else 257
lip=episode in ("corner","hang")
if lip:upper=145
if platform:upper=274
if auto:
    challenge=[("自己去探路","两只都从底部出发。去哪里、怎么走，由它们自己决定。")]
if lip:
    challenge=([("沿着侧面","从窗口外壁出发。工具栏和外框之间有两像素的接缝。"),
                ("转个身","一侧触手抓住端点，身体绕过拐角，另一侧接住下沿。"),
                ("沿下沿倒挂","贴着工具栏下沿移过去，换一面看桌面。")] if episode=="corner" else
               [("轻轻松开","从工具栏下方轻放，zy 翻过身去，抓住下沿。"),
                ("抓稳了","用原生短触手交替受力，稳住重心。"),
                ("回到下层","工具栏收起，zy 松开抓点，落回下层。")])
elif episode=="drag":
    challenge=[("抓住小李子","在工具栏上按住 Prune，拖到另一端，轻轻放下。"),
               ("从侧面接住 zy","从竖向分隔线上直接拎起 zy，把它放到 Prune 旁边。"),
               ("一起挪动","工具栏上移，两只跟着走。"),
               ("沿边散步","从同一条横沿出发，分别向两边探索。")]
elif platform:
    challenge=[("往上跳","脚下这条横沿留在原处。两只从下方跃上配色栏。"),
               ("坐稳一会儿","落在同一条边上，各自休息。"),
               ("往下一层","Prune 从中间脱离，落在画笔栏上。zy 还留在原处。"),
               ("跟上去","zy 松开触手，也下到画笔栏。这次换它先回地面。")]
elif episode:
    challenge=[("上去看看","Prune 先跳上去，落稳后，让绿球试一试新的边沿。"),
               ("在这里呀","同一扇窗口里的两层工具栏。zy 会自己判断能不能过去。"),
               {"together":("过来啦","下边有退路。zy 决定跟过去，Prune 留出一个身位。"),
                "apart":("这次够不着","上层太高，zy 在下层用短触手回应。"),
                "lost":("路不见了","收起上层工具栏，邀请中断。两只各自重新落地。")}[episode]]
@lru_cache(128)
def art(name,w,h):
    tile=Image.new("RGB",(w,h),{"main":"#f6f3ed","panel":"#ede6e9","divider":"#c6b7bf","toolbar":"#504158","upper":"#605274"}[name])
    d=ImageDraw.Draw(tile)
    if name=="main":
        d.rectangle((0,0,w,53),"#fffdf8")
        focus.text(d,(24,26),"S T U D I O",16,"#6a4864","latin")
        focus.text(d,(w-24,26),"界面几何实验窗    /    UI Automation",15,"#795e74","cn","rm")
        d.line((0,53,w,53),fill="#d8ccd1")
        for x in range(15,w,24):
            for y in range(74,h,24):
                d.ellipse((x,y,x+1,y+1),"#dfd6d1")
    elif name=="panel":
        focus.text(d,(24,35),"图层",17,"#5b4559","bold")
        for j,(word,ink) in enumerate((("晚霞","#df927e"),("山谷","#96b5a1"),("月光","#a190af"))):
            y=54+41*j if h<340 else 68+50*j
            if not j:d.rounded_rectangle((13,y-2,w-13,y+36),10,"#fff8f4")
            d.ellipse((26,y+10,42,y+26),fill=ink)
            focus.text(d,(56,y+17),word,15,"#5b4559")
        focus.text(d,(25,h-100),"色板",15,"#70526b","bold")
        for j,col in enumerate(("#725379","#cb8999","#ebbaa1","#9db9ab","#7b9598")):
            x=24+j*32
            d.rounded_rectangle((x,h-70,x+23,h-47),7,col)
    elif name=="divider":
        d.rounded_rectangle((2,h//2-18,5,h//2+18),2,"#fff7ef")
    elif name=="upper":
        focus.text(d,(22,h//2),"配色",15,"#fff6ea","bold")
        d.line((83,11,83,h-11),"#9684a2")
        for i,c in enumerate(("#e59b96","#eaba98","#f4d88b","#98c1ac","#a0b6c7","#c1aacf")):
            x=108+29*i
            d.rounded_rectangle((x,12,x+16,28),5,c)
        focus.text(d,(w-23,h//2),"0 6",14,"#decfe2","latin","rm")
    else:
        focus.text(d,(22,h//2),"画笔",15,"#fff6ea","bold")
        d.line((83,11,83,h-11),"#8e738a")
        for i,size in enumerate((3,5,7,9)):
            x,y=114+i*39,h//2
            d.ellipse((x-size,y-size,x+size,y+size),"#f5d8d8")
        for i,c in enumerate(("#efac93","#f7d792","#b8d3c9")):
            x,y=w-106+i*33,h//2
            d.ellipse((x-9,y-9,x+9,y+9),fill=c)
    return tile

@r.WNDPROC
def proc(w,msg,wp,lp):
    if msg==0x21:return 4
    if msg==0x3d and w in parts and parts[w]!="main" and C.c_long(lp).value==-25:
        return dll.provide(w,wp,lp)
    if msg==15 and w in parts:
        ps=C.create_string_buffer(128)
        dc=r.begin(w,ps)
        try:
            b=W.RECT();win.rect(w,C.byref(b))
            tile=art(parts[w],b.right-b.left,b.bottom-b.top)
            ImageWin.Dib(tile).draw(dc,(0,0,*tile.size))
        finally:r.end(w,ps)
        return 0
    return r.default(w,msg,wp,lp)
def geometry():
    result={}
    for w,name in parts.items():
        if not win.visible(w):continue
        b=W.RECT()
        check(win.rect(w,C.byref(b)),"own geometry")
        result[name]=(b.left,b.top,b.right-b.left,b.bottom-b.top)
    return result

def sample_until(predicate, limit=5):
    start=time.perf_counter()
    while time.perf_counter()-start<limit:
        r.pump()
        if predicate():return True
        time.sleep(.008)
    return False

def stage(x,y,ready,stop):
    C.windll.ole32.CoInitializeEx(None,2)
    def create(name,kind,left,top,width,height,parent=None):
        hwnd=r.create(0,r.CLASS,None,0x82000000 if not parent else 0x50000000,
                      left,top,width,height,parent,kind,r.module,None)
        check(hwnd,"create "+name)
        parts[hwnd]=name
        return hwnd
    root=create("main",0,x,y,WID,H)
    sy=upper+40 if lip else 54
    side=create("panel",50033,0,sy,224,H-sy,root)
    wall=create("divider",50038,224,sy,8,H-sy,root)
    if episode and episode!="drag":
        create("toolbar",50021,260,389,626,39,root)
        create("upper",50021,2 if lip else 390,upper,916 if lip else 378,40,root)
    else:create("toolbar",50021,340,322,560,44,root)
    check(r.setpos(root,1,x,y,WID,H,0x50),"show fixture")
    ready.set()
    while not stop.is_set():
        r.pump()
        C.windll.user32.MsgWaitForMultipleObjects(0,None,False,10,0x04ff)
    r.destroy(root)
    C.windll.ole32.CoUninitialize()

def shoot(t):
    p,z=t.actors
    x,y=t.mid-WID//2,t.floor-H
    root,side,wall,bar,*extra=parts.keys()
    p.m(140,os.getpid())
    check(p.m(311)==0 and p.m(314)==0,"permission off")
    if auto:
        for a,offset in ((p,585),(z,312)):
            check(a.m(141,win.packed(x+offset,t.floor)),"initial ground")
        seed=int(os.environ.get("PRUNE_STAGE_SEED",1704))
        check(p.m(121,seed),"enable autonomy")
        for i in (0,1):
            for need,value in enumerate((93,76,93,74,41,20)):
                check(p.m(122,(6*i+need)*1000+value),"initial needs")
        t.capture(0,.73)
    check(p.m(310,root),"grant one owned fixture")
    if auto:
        t.capture(0,5,until=lambda f:p.m(311)>=6)
        ok=p.m(311)>=6
    else:ok=sample_until(lambda:p.m(311)>=6)
    print("UIA edges / samples / timeouts / type requests",p.m(311),p.m(314),p.m(315),dll.requested(1),flush=True)
    check(ok and dll.requested(1)>0,"interior geometry")
    if lip:
        check(sample_until(lambda:p.m(311)>=8),"both rails")
        check(p.m(141,win.packed(x+401,y+389)),"Prune")
        if episode=="corner":
            check(z.m(141,win.packed(x+920,y+340)),"exterior wall")
            check(z.m(142,win.packed(x+715,y+185)),"move around host seam")
            t.capture(0,4,until=lambda _:z.m(144)==2)
            t.capture(1,1.5,until=lambda _:z.m(143)==4)
            t.capture(2,3.7)
            check(z.m(143)==4 and abs(z.pos()[0]-x-715)<4,"arrive on inside lip")
        else:
            check(z.m(322,win.packed(x+678,y+185+round(z.m(7)*.56))),"gentle hand-off")
            t.capture(0,.86)
            check(z.m(143)==4,"latched")
            t.capture(1,1.49)
            r.show(extra[0],0)
            t.capture(2,2.45)
            check(z.m(143)==1 and abs(z.pos()[1]+z.m(7)*.505-y-389)<3,"land on lower tool")
        check(not dll.requested(0),"private data request")
        return dict(frames=len(t.frames),repeated=t.repeats,samples=p.m(314),timeouts=p.m(315),
                    private_requests=dll.requested(0)),None
    if episode=="drag":
        p.m(4)
        p.m(1)
        check(p.m(141,win.packed(x+485,y+322)) and z.m(141,win.packed(x+232,y+245)),"two rails")
        pointers={}
        def lift(a,k,end):
            t.capture(k,.55)
            start=a.pos()
            check(not a.m(313) and a.send(0x84,0,win.packed(*start))==1,"opaque hit")
            a.mouse(0x201,start)
            check(a.m(6)&64,"press")
            first=len(t.frames)
            path={}
            def hand(u):
                f=min(1,max(0,(u-.12)/.71))
                ease=f*f*(3-2*f)
                px=round(start[0]+(end[0]-start[0])*ease)
                py=round(start[1]+(end[1]-start[1])*ease-62*math.sin(ease*math.pi))
                a.mouse(0x200,(px,py))
                path[len(t.frames)]=(px,py)
            t.capture(k,1.65,each=hand)
            point=start
            for i in range(first,len(t.frames)):
                point=path.get(i,point)
                pointers[id(t.frames[i])]=point
            check(math.dist(a.pos(),end)<3,"move")
            a.mouse(0x202,end)
            t.capture(k,1.25)
            check(a.m(143)==1 and a.m(312),"rest on toolbar")
        lift(p,0,(x+666,y+240))
        lift(z,1,(x+548,y+245))
        def lift_rail(u):
            f=min(1,max(0,(u-.12)/.62))
            check(r.setpos(bar,None,340,322-round(95*f*f*(3-2*f)),560,44,0x14),"toolbar")
        t.capture(2,1.83,each=lift_rail)
        for a in (p,z):
            check(abs(a.pos()[1]+a.m(7)*.505-y-227)<3,"kept contact")
        check(p.m(142,win.packed(x+812,y+227)) and z.m(142,win.packed(x+412,y+227)),"along toolbar")
        t.capture(3,2.35)
        check(p.pos()[0]>=x+805 and z.pos()[0]<=x+420,"both walked")
        return dict(frames=len(t.frames),repeated=t.repeats,samples=p.m(314),timeouts=p.m(315),
                    private_requests=dll.requested(0),dragged=2),pointers
    if platform:
        check(sample_until(lambda:p.m(311)>=10),"two visible rails")
        initial=geometry()
        def on(a,level):
            return a.m(143)==1 and abs(a.pos()[1]+a.m(7)*.505-y-level)<3
        def down(a,offset,level):
            check(a.m(142,win.packed(x+offset,y+level)),"plan through platform")
        for a,offset in ((p,480),(z,670)):
            check(a.m(141,win.packed(x+offset,y+389)),"on lower rail")
        t.capture(0,.54)
        down(p,480,upper)
        t.capture(0,.14)
        down(z,670,upper)
        t.capture(0,3,until=lambda _:on(p,upper) and on(z,upper))
        t.capture(1,1.63)
        check(on(p,upper) and on(z,upper),"stable upper pair")
        down(p,480,389)
        t.capture(2,3,until=lambda _:on(p,389))
        t.capture(2,1.04)
        check(on(z,upper) and on(p,389),"only Prune drops one level")
        down(z,670,389)
        t.capture(3,3,until=lambda _:on(z,389))
        t.capture(3,.82)
        check(on(z,389) and on(p,389),"caught on first lower shelf")
        down(z,670,H)
        t.capture(3,3,until=lambda _:z.m(143)==0)
        t.capture(3,.55)
        check(on(p,389) and abs(z.pos()[1]+z.m(7)*.505-t.floor)<3,"independent floor")
        check(initial==geometry() and not dll.requested(0),"fixed panels, private requests")
        return dict(frames=len(t.frames),repeated=t.repeats,samples=p.m(314),timeouts=p.m(315),
                    private_requests=dll.requested(0),fixed_panels=True,up=2,drop=3),None
    if episode:
        check(sample_until(lambda:p.m(311)>=10),"both rails")
        for i,need in enumerate((91,76,89,67,78,19)):check(z.m(122,(6+i)*1000+need),"needs")
        check(z.m(141,win.packed(x+455,y+389)),"place zy")
        time.sleep(1.98)
        check(p.m(141,win.packed(x+635,y+389)),"place Prune")
        check(p.m(142,win.packed(x+635,y+upper)),"Prune route")
        t.capture(0,5,until=lambda _:p.m(318)>0)
        if episode=="lost":
            t.capture(1,3,until=lambda _:z.m(143)==7)
            t.capture(1,.09)
            r.show(extra[0],0)
        else:
            t.capture(1,6,until=lambda _:p.m(319) or p.m(320) or p.m(321))
        t.capture(2,2.14)
        results=[p.m(k) for k in range(318,322)]
        print("invited / joined / declined / interrupted",results,flush=True)
        check(results=={"together":[1,1,0,0],"apart":[1,0,1,0],"lost":[1,0,0,1]}[episode],"unexpected response")
        check(not dll.requested(0),"private data request")
        return dict(frames=len(t.frames),repeated=t.repeats,samples=p.m(314),timeouts=p.m(315),
                    private_requests=dll.requested(0),passage=results),None
    if auto:
        # No targets, poses or actions supplied after this point.
        observations=[]
        def watch(_):
            observations.append((p.m(312),z.m(312),p.m(307),z.m(307)))
        t.capture(0,14,each=watch)
        report=dict(seed=seed,frames=len(t.frames),repeated=t.repeats,samples=p.m(314),
                    timeouts=p.m(315),private_requests=dll.requested(0),
                    observations=sorted(set(observations)))
        print(report,flush=True)
        check(any(a or b for a,b,*_ in observations),"no spontaneous internal contact")
        return report,None
    check(p.m(141,win.packed(x+545,y+322)) and z.m(141,win.packed(x+232,y+372)),"place on bar and divider")
    check(sample_until(lambda: p.m(312)==1 and z.m(312)==3),"ready for contact")
    check(p.m(312)==1 and z.m(312)==3,"both real UIA contacts")
    check(z.m(142,win.packed(x+232,y+208)),"climb")
    start=time.perf_counter()
    process=psutil.Process(p.proc.pid)
    process.cpu_percent()
    t.capture(0,2.75)
    check(z.m(143)==3 and abs(z.pos()[1]-y-208)<5,"complete climb")
    def slide(u):
        def ease(a):
            a=min(1,max(0,a));return a*a*(3-2*a)
        rise=round(99*ease((u-.04)*2.32))
        spread=round(84*ease((u-.49)*2.32))
        if (rise,spread)==slide.prev:return
        if rise!=slide.prev[0]:check(r.setpos(bar,None,340,322-rise,560,44,0x14),"lift")
        if spread!=slide.prev[1]:
            check(r.setpos(side,None,0,54,224+spread,H-54,0x14),"resize sidebar")
            check(r.setpos(wall,None,224+spread,54,8,H-54,0x14),"slide divider")
        slide.prev=(rise,spread)
    slide.prev=(0,0)
    t.capture(1,3.96,each=slide)
    print("Motion probes, timeouts, retreats:",p.m(314),p.m(315),z.m(301),flush=True)
    if p.m(143)!=1 or z.m(143)!=3:
        print([(i,f.revision,f.shelves,f.actors) for i,f in enumerate(t.frames) if i%10==0],flush=True)
    check(abs(p.pos()[1]+p.m(7)*.505-y-223)<3 and abs(z.pos()[0]-z.m(7)*.505-x-316)<3,"ride both axes")
    old=p.pos()
    point=(old[0]-16,old[1])
    p.m(103,win.packed(*point)) # local pointer sample only, no system input
    t.capture(2,2.25)
    check(p.pos()[0]-old[0]>p.m(7)*.8,"step away")
    p.m(103,win.packed(x,y))
    r.show(bar,0)
    looks=[]
    t.capture(3,1.66,each=lambda _:looks.append(z.m(317)))
    check(p.m(143)==0 and not p.m(312),"release toolbar")
    r.show(wall,0);r.show(side,0)
    t.capture(3,2.12)
    check(z.m(143)==0 and not z.m(312),"release divider")
    check(not dll.requested(0),"private data request")
    report=dict(frames=len(t.frames),repeated=t.repeats,elapsed=round(time.perf_counter()-start,3),
                cpu_percent_one_core=process.cpu_percent(),rss_mb=round(process.memory_info().rss/2**20,2),
                samples=p.m(314),provider_us=p.m(316),timeouts=p.m(315),private_requests=dll.requested(0),
                control_types=dll.requested(1),witness_samples=sum(v>0 for v in looks))
    motion=[f for f in t.frames if f.chapter==1]
    report["max_contact_delta_px"]=[
        max(abs(f.actors[0][1]+round(p.m(7)*.505)-f.panels["toolbar"][1]) for f in motion),
        max(abs(f.actors[1][0]-round(z.m(7)*.505)-f.panels["divider"][0]-8) for f in motion)]
    check(report["witness_samples"]>0 and z.m(301)>0,"refuge and concern")
    p.m(310,0)
    check(sample_until(lambda:not p.m(311)),"revoke")
    print(report,flush=True)
    return report,point

@lru_cache(4)
def back(ch):
    canvas=Image.new("RGB",r.VIDEO,"#33293b")
    d=ImageDraw.Draw(canvas)
    title,desc=challenge[ch]
    focus.text(d,(180,45 if auto else 57),title,31,"#fff4eb","bold")
    focus.text(d,(1100,46 if auto else 58),"PRUNE    /    0"+str(ch+1),18,"#d5bace","latin","rm")
    if not auto:d.rounded_rectangle((179,105,1100,582),1,"#d1bbc7")
    d.line((160,600 if auto else 584,1120,600 if auto else 584),"#8a7589",2)
    focus.text(d,(640,642),desc,21,"#fff3ed","cn","mm")
    if not auto:
        start=640-19*(len(challenge)-1)-14
        for i in range(len(challenge)):
            d.rounded_rectangle((start+38*i,685,start+28+38*i,688),2,"#f6b19f" if ch==i else "#786480")
    return canvas

def render(t,f,point):
    canvas=back(f.chapter).copy()
    scale=.809 if auto else 1.
    def at(a,b):return round((a-t.mid)*scale)+640,round((b-t.floor)*scale)+(598 if auto else 582)
    def fit(im):
        if not auto:return im
        return im.resize((round(im.width*scale),round(im.height*scale)),Image.Resampling.LANCZOS)
    for name,(a,b,w,h) in f.panels.items():canvas.paste(fit(art(name,w,h)),at(a,b))
    for layer in f.scene.layers:
        im=fit(layer.image)
        canvas.paste(im,at(layer.x,layer.y),im)
    if isinstance(point,dict):point=point.get(id(f))
    elif f.chapter!=2:point=None
    if point:
        d=ImageDraw.Draw(canvas);x,y=at(*point)
        d.polygon([(x,y),(x+1,y+23),(x+6,y+18),(x+10,y+26),(x+15,y+24),(x+11,y+16),(x+18,y+15)],
                  fill="#422d46",outline="#fffdfa",width=2)
    return canvas

def main():
    r.coordinates=geometry
    check(win.set_dpi(-4),"DPI")
    for width in range(224,309):art("panel",width,H-54)
    cls=r.WNDCLASS(proc=proc,instance=r.module,name=r.CLASS)
    check(r.register(C.byref(cls)),"register")
    session=r.Session()
    ready,stop=threading.Event(),threading.Event()
    worker=None
    try:
        session.setup(False,limit=86)
        t=r.Take(session)
        worker=threading.Thread(target=stage,args=(t.mid-WID//2,t.floor-H,ready,stop),daemon=True)
        worker.start()
        check(ready.wait(2),"fixture creation")
        result,point=shoot(t)
    finally:
        stop.set()
        if worker:worker.join(2)
        session.close()
    path=OUT/((episode or ("autonomy" if auto else "interaction"))+".mp4")
    stream=imageio_ffmpeg.write_frames(str(path),r.VIDEO,fps=r.FPS,codec="libx264",
        pix_fmt_in="rgb24",pix_fmt_out="yuv420p",quality=None,macro_block_size=1,
        output_params=["-an","-crf","15","-threads","4","-preset","veryfast","-movflags","+faststart"])
    stream.send(None)
    try:
        for n,f in enumerate(t.frames):
            im=render(t,f,point)
            if platform and n%6==0:im.save(OUT/f"platform-step-{n:03}.png")
            if n in (15,23,40,60,71,80,96,110,135,191,237,283,295,357):im.save(OUT/f"{episode or ('auto' if auto else 'frame')}{n}.png")
            stream.send(im.tobytes())
    finally:stream.close()
    count,seconds=imageio_ffmpeg.count_frames_and_secs(str(path))
    check(count==len(t.frames),"frame count")
    result.update(video_seconds=seconds)
    (OUT/((episode or ("autonomy" if auto else "run"))+".json")).write_text(json.dumps(dict(summary=result,samples=[f.data() for f in t.frames]),ensure_ascii=False),encoding="utf8")
if __name__=="__main__":main()
