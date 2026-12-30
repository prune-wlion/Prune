"""Capture the packaged executable reacting to live Win32 fixtures.
Only process-local HWND geometry, the blitted fixture DIBs and the two pets'
own --verify layers are composed. No third-party window pixels or text.
"""
import os,sys,json,ctypes as C
import record_playground as r
from record_playground import check,win,wait,panel,close,panels,WIDTH,HEIGHT
import imageio_ffmpeg
from PIL import Image
import time

r.CHAPTERS=(
 ("退一步", "窗口变窄，Prune 从边缘往里滚，zy 留在自己的平台上"),
 ("差一点", "脚下的窗口关闭，绿球扣住另一扇窗的边沿，Prune 借力翻回去"),
 ("抓住了", "同样失去支撑，zy 抓住邻窗的侧面，顺势往下滑了一小段"),
 ("交接", "两段侧墙的缺口很短，zy 从下方窗沿换到上方，再绕上拐角"),
 ("倒挂", "沿窗口的侧面转到下沿，zy 用触手吸住底边"),
)
def geometry():
    data={}
    for hwnd,name in reversed(list(panels.items())):
        b=r.W.RECT()
        check(win.rect(hwnd,C.byref(b)),"rect")
        data[name]=(b.left,b.top,b.right-b.left,b.bottom-b.top)
    return data
def clear():
    for w in list(panels):close(w)
    r.pump()
def render(t,f,scale):
    canvas=r.card(f.chapter).copy()
    def project(x,y):
        return round((x-t.mid)*scale+640),round((y-t.floor)*scale+594)
    for name,(x,y,w,h) in f.panels.items():
        # Match WM_PAINT with the real HWND's clip rectangle on resize.
        canvas.paste(r.artwork(name).crop((0,0,w,h)).resize((round(w*scale),round(h*scale)),Image.Resampling.LANCZOS),project(x,y))
    for layer in f.scene.layers:
        a=layer.image.resize(tuple(max(1,round(i*scale)) for i in layer.image.size),Image.Resampling.LANCZOS)
        canvas.paste(a,project(layer.x,layer.y),a)
    return canvas
def shoot(t):
    p,z=t.actors
    m=t.mid
    stats={}
    def deck(ax,ay,bx,by,px,py,zx,zy):
        clear()
        a=panel("mountain",ax,ay)
        b=panel("ocean",bx,by)
        p.m(140,os.getpid())
        check(p.m(141,win.packed(px,py)) and z.m(141,win.packed(zx,zy)),"pin")
        r.pump();time.sleep(.26)
        return a,b
    top=t.floor-250
    a,b=deck(m-360,top,m+107,top-15,m-38,top,m+296,top-15)
    before=p.m(301)
    t.capture(0,.53)
    def resize(u):
        w=WIDTH-round(132*u*u*(3-2*u))
        check(r.setpos(a,None,0,0,w,HEIGHT,0x16),"resize")
    t.capture(0,2.1,each=resize);resize(1)
    t.capture(0,.65)
    stats["retreats"]=p.m(301)-before
    check(stats["retreats"] and p.m(143)==1 and p.pos()[0]<m-120,"visible margin")
    for who,actor in enumerate((p,z)):
        dx=round((.44 if who else .40)*actor.m(7))
        rise=round((.58 if who else .06)*actor.m(7))
        q=(m+239,top-rise)
        pairs=(*q,m,top) if who else (m,top,*q)
        a,b=deck(m-268,top,m+dx,top-rise,*pairs)
        prior=actor.m(300)
        t.capture(who+1,.81)
        close(a)
        frames=t.capture(who+1,1.55)
        stats["caught"+str(who)]=actor.m(300)-prior
        check(stats["caught"+str(who)]==1 and actor.m(143)==(2 if who else 1),"live rescue")
        check(any(f.actors[who][2]=='air' for f in frames),"not a teleport")
    y=t.floor-2*HEIGHT-24
    a,b=deck(m-90,y,m-84,y+HEIGHT+12,m+180,y,m-84,y+HEIGHT+114)
    t.capture(3,.54)
    # The terrace itself can also be reached by jumping from the lower
    # roof. Ask for a spot on the upper *wall*, then the upper roof.
    upper=y+HEIGHT-58
    check(z.m(142,win.packed(m-90,upper)),"approach upper wall")
    t.capture(3,8,until=lambda f:f.actors[1][2:]==["left","idle"] and abs(f.actors[1][1]-upper)<5)
    check(z.m(142,win.packed(m-90+92,y)),"plan turn to roof")
    f=t.capture(3,9,until=lambda frame:frame.actors[1][2:]==["shelf","idle"] and abs(frame.actors[1][0]-m-2)<4)
    check({"climb","corner"}<={k.actors[1][3] for k in f},"corner")
    stats["transfers"]=z.m(308)
    check(stats["transfers"]>0,"multiple wall contacts")
    t.capture(3,.45)
    a,b=deck(m-280,t.floor-370,m+130,t.floor-292,m-171,t.floor-370,m+92,t.floor-320)
    t.capture(4,.32)
    check(z.m(142,win.packed(m-48,t.floor-370+HEIGHT)),"underside")
    t.capture(4,9,until=lambda f:f.actors[1][2:]==["under","idle"])
    t.capture(4,1.06)
    return stats
def main():
    r.coordinates=geometry
    check(win.set_dpi(-4),"dpi")
    cls=r.WNDCLASS(proc=r.procedure,instance=r.module,name=r.CLASS)
    check(r.register(C.byref(cls)),"class")
    s=r.Session()
    try:
        s.setup(False,limit=96)
        t=r.Take(s)
        result=shoot(t)
    finally:
        clear();s.close()
    r.OUT.mkdir(exist_ok=True,parents=True)
    path=r.OUT/"reflex.mp4"
    sink=imageio_ffmpeg.write_frames(str(path),r.VIDEO,fps=r.FPS,codec="libx264",pix_fmt_in="rgb24",pix_fmt_out="yuv420p",quality=None,macro_block_size=1,output_params=["-an","-crf","16","-threads","4","-preset","veryfast","-movflags","+faststart"])
    sink.send(None)
    try:
        for f in t.frames:
            sink.send(render(t,f,.759 if f.chapter==3 else .946 if f.chapter==4 else 1.18).tobytes())
    finally:
        sink.close()
    count,sec=imageio_ffmpeg.count_frames_and_secs(str(path))
    check(count==len(t.frames),"video frames")
    result.update(seconds=sec,count=count,fps=r.FPS,repeated=t.repeats)
    print(result)
    (r.OUT/"reflex.json").write_text(json.dumps(dict(summary=result,samples=[f.data() for f in t.frames])),encoding="utf8")
if __name__=="__main__":main()
