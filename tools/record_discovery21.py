"""Unscripted trial. After each initial placement, only change own fixture geometry.
No Route command is sent at any point. Preserve the actual outcome in the log.
"""
import os,ctypes as C,json,time,math
import imageio_ffmpeg
import record_playground as r
from record_playground import win,check,panel,close
r.CHAPTERS=(("忽然有了路","只移动测试窗口，接下来由宠物自主选路"),
            ("一上一下","同一扇窗，留意下方的同伴。两只各自决定何时离开"))
def trial(t):
    p,z=t.actors
    top=t.floor-316
    m=t.mid
    a=panel("mountain",m-748,top)
    start=m+447;end=m-249
    b=panel("ocean",start,top-19)
    check(p.m(140,os.getpid())==2,"visible supports")
    check(p.m(141,win.packed(m-502,top)) and z.m(141,win.packed(start+274,top-19)),"place")
    time.sleep(.22)
    p.m(148,1)
    timeline=[]
    def sample(u):
        timeline.append([len(t.frames),p.m(304),z.m(304),p.m(307),z.m(307),p.m(306),p.m(151),z.m(151)])
    t.capture(0,.75,each=sample)
    def road(u):
        x=round(start+(end-start)*u*u*(3-2*u))
        check(r.setpos(b,None,x,top-19,0,0,0x15),"shift target")
        sample(u)
    t.capture(0,1.05,each=road)
    road(1)
    t.capture(0,5.5,each=sample)
    first=len(t.frames)
    noticed=any(row[1] for row in timeline)
    landed=any(f.actors[0][0]>end and f.actors[0][2]=="shelf" for f in t.frames)
    chose=any(row[3]==12 for row in timeline)
    print("discovery / crossed / chose new path",noticed,landed,chose,flush=True)
    p.m(148,0)
    close(a);close(b)
    panel("mountain",m-188,top-82)
    check(p.m(140,os.getpid())==1,"watch scene")
    check(p.m(141,win.packed(m+68,top-82)) and z.m(141,win.packed(m+42,top-82+r.HEIGHT)),"two opposite contacts")
    time.sleep(.23)
    p.m(148,1)
    t.capture(1,4.5,each=sample)
    witnessed=any(row[5] for row in timeline if row[0]>=first)
    print("watching",witnessed,flush=True)
    separation=min(math.dist(f.actors[0][:2],f.actors[1][:2]) for f in t.frames)
    print("closest centres",round(separation,1),flush=True)
    check(separation>=.48*(p.m(7)+z.m(7)), "overlapping crossing")
    return dict(closestCentres=round(separation,2),discovered=noticed,landed=landed,choseNewPath=chose,watching=witnessed,
        columns=["frame","roadsP","roadsZ","aimP","aimZ","watching","tripsP","tripsZ"],track=timeline)

def main():
    check(win.set_dpi(-4),"dpi")
    cls=r.WNDCLASS(proc=r.procedure,instance=r.module,name=r.CLASS)
    check(r.register(C.byref(cls)),"class")
    s=r.Session()
    try:
        s.setup(False,limit=72)
        t=r.Take(s)
        result=trial(t)
    finally:
        for w in list(r.panels):close(w)
        s.close()
    r.OUT.mkdir(exist_ok=True,parents=True)
    path=r.OUT/"autonomy.mp4"
    sink=imageio_ffmpeg.write_frames(str(path),r.VIDEO,fps=r.FPS,codec="libx264",pix_fmt_in="rgb24",pix_fmt_out="yuv420p",quality=None,macro_block_size=1,output_params=["-an","-crf","16","-threads","4","-preset","veryfast","-movflags","+faststart"])
    sink.send(None)
    try:
        for f in t.frames:
            sink.send(r.render(t,f,.73 if f.chapter==0 else .965).tobytes())
    finally:
        sink.close()
    count,sec=imageio_ffmpeg.count_frames_and_secs(str(path))
    check(count==len(t.frames),"frames")
    result.update(seconds=sec,count=count,fps=r.FPS,repeated=t.repeats,frames=[f.data() for f in t.frames])
    (r.OUT/"autonomy.json").write_text(json.dumps(result),encoding="utf8")
if __name__=="__main__":main()