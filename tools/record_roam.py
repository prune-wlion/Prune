"""Window capture and checks for throws, wall contact, climbing, and visits."""
import time
import record_bean as rb
from record_bean import win, check, wait, position, DOWN, MOVE, UP
from menu_test import Menu
import menu_test

OUT=rb.ROOT/"verification"/"daily"
original=rb.compose
boundary=None

def compose(sample,mid,scale,floor):
    frame=original(sample,mid,scale,floor)
    # A ruler at the measured rcWork boundary, outside the captured layers.
    if boundary is not None:
        edge=round(640+(boundary-mid)*scale)
        rb.ImageDraw.Draw(frame).line((edge,53,edge,533),fill="#c4bdca",width=2)
    return frame

def fixed_camera(samples,unit,floor):
    boxes=[rb.bounds(shot) for shot in samples]
    left=min(r[0] for r in boxes)
    right=max(r[2] for r in boxes)
    top=min(r[1] for r in boxes)
    scale=min(290/unit,1080/(right-left),458/max(1,floor-top))
    for _ in samples:
        yield ((left+right)/2,scale)

def place(s,x,zx):
    p,z=s.pet,s.zy
    p.m(76,0)
    p.m(1)
    position(p,x,s.floor-1)
    position(z,zx,s.floor-1)
    wait(lambda:p.m(21) and z.m(21),"feet on floor")
    p.m(1)
    time.sleep(.36)
    s.samples.clear()

def throw(s,dx,dy):
    z=s.zy
    x,y=z.pos()
    s.touch=(x,y)
    z.mouse(DOWN,s.touch)
    try:
        def move(t):
            s.touch=(round(x+dx*t*t),round(y+dy*t*t))
            z.mouse(MOVE,s.touch)
        s.take("甩出 zy",.24,each=move)
        move(1)
    finally:
        z.mouse(UP,s.touch)
        s.touch=None
    check(z.m(82),"Throw did not start")

def scenes(s):
    global boundary
    p,z=s.pet,s.zy
    h,k=s.unit,z.m(7)
    screen=win.monitors()[0]
    center=(screen.left+screen.right)//2
    base=s.floor
    place(s,center-4*h,center-2*h)
    start=z.m(22)
    ground=z.m(9)
    throw(s,1.05*k,-1.33*k)
    heights=[]
    def rebound(t):
        if z.m(22)==start+1:
            heights.append(ground-z.m(9))
    s.take("轻轻回弹一次",4,each=rebound,complete=lambda:z.m(21))
    s.take("轻轻回弹一次",.72)
    check(z.m(22)==start+2 and heights and 0<max(heights)<.31*k,"Wrong rebound")
    print("PASS one bounce, peak",max(heights),"px,",round(max(heights)/k,2),"heights")
    yield s.samples
    for side in (1,-1):
        edge=screen.right if side==1 else screen.left
        boundary=edge
        place(s,edge-side*9*k,edge-side*6*k)
        throw(s,side*2.15*k,-1.91*k)
        s.take("甩向屏幕边缘",2,complete=lambda:z.m(81)==1+side)
        catches=[]
        def observe(t):
            layer=s.sources["Zy"].grab()
            foot=layer.x+(layer.image.width if side>0 else 0)
            if abs(z.m(84))>=1560:
                catches.append((z.m(9),side*(edge-foot)))
        s.take("抓住边缘，再慢慢滑下",5,each=observe,complete=lambda:z.m(21))
        s.take("稳稳落地",.55)
        check(len(catches)>5 and catches[-1][0]>catches[0][0],f"No slide {catches}")
        margins=[m for _,m in catches]
        print("Wall",side,"samples",len(catches),"gap range",min(margins),max(margins),flush=True)
        check(min(margins)>=-1 and max(margins)<=3,"Visible gap or clipping at wall")
        check(z.m(81)==1 and not z.m(82),"Did not detach")
        yield s.samples

    boundary=screen.right
    place(s,screen.right-7*h,screen.right-3*h)
    p.m(76,1)
    wait(lambda:z.m(38)>0 or z.m(81)==2,"autonomous walk",10)
    s.take("zy 自己走到屏幕边缘",6,complete=lambda:z.m(81)==2)
    def uphill(t):
        check(z.m(82)==0,"Climb misread as a throw")
    s.take("沿边向上爬",7,each=uphill,complete=lambda:z.m(21))
    p.m(76,0)
    s.take("回到地面",.48)
    peak=min(next(l.y for l in f.layers if l.source=="Zy") for f in s.samples)
    print("PASS independent climb, visible height above floor",base-peak,flush=True)
    check(base-peak>3*k,"Climb too short")
    yield s.samples

    boundary=None
    place(s,center-3*h,center+3*h)
    menu_test.OUT=OUT
    menu=Menu(p)
    menu.screenshot("menu.png")
    menu.key(27).dismissed()
    menu=Menu(z)
    menu.screenshot("menu-zy.png")
    menu.key(27).dismissed()
    check(p.m(104,83),"Queue silent visit")
    wait(lambda:p.m(28)==2 and p.m(83)==1,"Hidden visit",3)
    x=z.m(8)
    rolling=[]
    def travel(t):
        if p.m(96):
            check(p.m(21),"Prune left the floor")
            rolling.append((p.m(8),p.m(9),p.m(78)))
    s.take("Prune 贴地滚过来",9,each=travel,complete=lambda:p.m(73)==2)
    check(len(rolling)>15 and len({item[1] for item in rolling})==1,"vertical drift")
    check(max(i[2] for i in rolling)-min(i[2] for i in rolling)>4700,"No rolling")
    print("PASS roll, constant centre Y",rolling[0][1],"over",len(rolling),"samples",flush=True)
    check(abs(x-z.m(8))<h*.35 and abs(p.m(8)-z.m(8))<1.2*h,"Wrong visitor")
    s.take("打个招呼",1.87)
    print("PASS Prune rolls over, separation",abs(p.m(8)-z.m(8)),flush=True)
    yield s.samples

    # Shorten only the idle wait and select a known game. The two visitors
    # are chosen by the ordinary autonomous play scheduler.
    for i in (0,1):
        place(s,center-3*h,center+3*h)
        x,zx=p.m(8),z.m(8)
        check(p.m(71,i),"queue autonomous story")
        wait(lambda:p.m(28)==12 and p.m(83)==i+1,"alternate visitors",3)
        s.take("这次 Prune 去找 zy" if i==0 else "下次换 zy 来找 Prune",12,complete=lambda:p.m(73)==2)
        dx,dz=abs(p.m(8)-x),abs(z.m(8)-zx)
        print("PASS visit",i+1,"travel in pixels",dx,dz,flush=True)
        check((dx>3*h and dz==0) if not i else (dz>3*h and dx==0),"Wrong pet moved")
        s.take("碰面啦",.48)
        yield s.samples

    place(s,center-3*h,center+3*h)
    p.cmd(rb.duo.RECALL)
    s.take("zy 正在走路",.96)
    check(z.m(38)>150,"No gait")
    p.cmd(606)
    anchor=z.pos()
    def sleeping(t):
        check(z.m(5)==7 and z.m(38)==0 and z.pos()==anchor,"Sleeping zy moved")
    s.take("睡着后停在原地",2.65,each=sleeping)
    p.cmd(rb.duo.WAKE)
    s.take("醒来伸个懒腰",1.44)
    print("PASS sleep held",anchor,"with zero gait and no drift")
    yield s.samples

if __name__=="__main__":
    check(win.set_dpi(-4),"DPI")
    rb.OUT=OUT
    rb.cameras=fixed_camera
    rb.compose=compose
    s=rb.Session()
    try:
        s.setup(False,limit=144)
        check(s.pet.m(106),"Bed channels")
        s.sources["BlueCap"]=rb.Surface(s.pet,"BlueCap",title="Prune.BlueCap")
        rb.encode("roam",s,groups=scenes(s))
    finally:
        s.close()
