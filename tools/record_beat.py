"""Record native --verify foregrounds at original speed, with no desktop pixels.
Events exercise the same classifier and motion scheduler as raw input without
generating any outside keystrokes, moving the system pointer or logging input.
"""
from pathlib import Path
import time, sys, argparse, statistics, math, json
import imageio_ffmpeg as ff
import record_bean as rb
from record_bean import Session,Surface,win,check,wait,position
from PIL import Image,ImageDraw
import numpy as np

OUT=rb.ROOT/"verification"/"beat"
names=["同步","交替","自由"]
FPS=60
W,H=1280,640
def layout(dark,floor):
    a=np.array((49,43,63) if dark else (248,246,242),dtype=float)
    b=np.array((35,32,47) if dark else (232,229,239),dtype=float)
    canvas=np.tile(np.linspace(a,b,H)[:,None,:],(1,W,1))
    canvas[floor:]=[28,25,39] if dark else [246,245,251]
    canvas[floor]=[62,57,74] if dark else [218,212,224]
    return Image.fromarray(canvas.astype('uint8'))

def paint(layers,scale,mid,base,dark,label,dot,offset=431):
    bg=layout(dark,offset)
    for layer in layers:
        x=round(W*.5+(layer.x-mid)*scale)
        y=round(offset+(layer.y-base)*scale)
        image=layer.image
        if abs(scale-1)>.001:
            image=image.resize((max(1,round(image.width*scale)),max(1,round(image.height*scale))),Image.Resampling.LANCZOS)
        bg.paste(image,(x,y),image)
    pen=ImageDraw.Draw(bg)
    ink="#EEEAF3" if dark else "#514860"
    rb.focus.text(pen,(W//2,537),label,28,ink,"cn","mm")
    if dot:
        for i,x in enumerate((W//2-14,W//2+14)):
            r=5+round(4*dot[i])
            color=("#C9ABE9","#F8958C")[i] if dot[i]>.06 else ("#555165" if dark else "#D6D0DF")
            pen.ellipse((x-r,581-r,x+r,581+r),fill=color)
    return bg

def timeline(mode):
    one=[(.29,1),(.96,2),(1.49,1),(1.89,2),(2.25,1),(2.58,1)]
    one+=[(3.06+i*.175,2 if i==4 else 1) for i in range(10)]
    one+=[(5.1+i*.082,1) for i in range(14)]
    return one+[(6.65,2)]

def sample(s):
    # Read the shared layers between two native submissions where possible.
    p=s.pet
    for _ in range(5):
        f=p.m(0)
        layers=[]
        for key in ("Ripple","Body","Zy","Focus"):
            if key not in s.sources:continue
            part=s.sources[key].grab()
            if part:layers.append(part)
        if p.m(0)==f:break
    return layers

def take(s,mode,duration,quick=False):
    p,z=s.pet,s.zy
    p.m(1)
    p.m(87,mode%3+3)
    wait(lambda:not p.m(95),"previous wave settled")
    scale=1.52 if mode<3 else 1
    mid=(p.m(8)+z.m(8))*.5
    dark=mode%2==1
    if mode==3:
        p.cmd(rb.duo.FOCUS_25)
        time.sleep(.7)
        timeline0=[(.18,1),(.48,2),(.85,1),(1.24,1)]
        p.m(46,2)
    else:timeline0=timeline(mode)
    if mode<3:
        time.sleep(.33)
    pulses=[]
    trial=[]
    frames=[]
    stamp=[-5,-5]
    t0=time.perf_counter()
    for n in range(round(FPS*duration)):
        t=n/FPS
        waitfor=t0+t-time.perf_counter()
        if waitfor>0:time.sleep(waitfor)
        while timeline0 and t>=timeline0[0][0]:
            _,a=timeline0.pop(0)
            stamp[a-1]=t
            pulses.append(p.m(86,a))
        layers=sample(s)
        shots={q.source:q for q in layers}
        check("Body" in shots and "Zy" in shots,"missing actor")
        trial.append((p.m(0),p.m(91)-10000,z.m(92)-1000,z.m(93)-1000,p.m(88),p.m(94)-1000,p.m(97),p.m(95)))
        frames.append((layers,[max(0,1-(t-mark)*8) for mark in stamp]))
    elapsed=time.perf_counter()-t0
    if mode==3:
        check(p.m(31)==3,"lost focus completion")
        p.cmd(rb.duo.CANCEL_TIMER)
    if mode==0:check(set(pulses)=={3},"not in sync")
    if mode==1:check(all(m==1+i%2 for i,m in enumerate(pulses)),f"wrong order {pulses}")
    if mode==2:check(set(pulses)=={1,2,3},f"missing free voices {pulses}")
    unique=len(set(x[0] for x in trial))
    hits=sum(any(v.source=="Ripple" for v in f[0]) for f in frames)
    check(hits>10,"missing taskbar layer")
    r=s.sources["Ripple"]
    check(win.style(r.hwnd,-20)&0x080800a0==0x080800a0,"Ripple intercepts clicks")
    bounds=[(min(col),max(col)) for col in list(zip(*trial))[1:6]]
    print("mode",mode,"inputs",len(pulses),"sampled",unique,"distinct pet frames,",hits,"frames with wave,",round(elapsed,2),"s",bounds,flush=True)
    if duration>8 and mode!=3:
        check(not p.m(95) and p.m(88)<120,"failed to decay")
    if quick:
        for idx in (18,19,20,21,22,23,24,25,28,31,35,39,47,52,62,65,70):
            if idx>=len(frames):continue
            canvas=paint(frames[idx][0],1.65,mid,s.floor,dark,"",None)
            canvas.crop((292,166,988,497)).save(OUT/f"frame-{idx}.png")
        print("first impulse samples",trial[18:28],flush=True)
        return
    caption=names[mode]+"模式" if mode<3 else "专注时轻拍    ·    完成后合奏"
    for layers,dot in frames:
        yield paint(layers,scale,mid,s.floor,dark,caption,dot,431 if mode<3 else 445)

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--quick",action="store_true")
    parser.add_argument("--mode",type=int,default=-1)
    args=parser.parse_args()
    check(win.set_dpi(-4),"DPI")
    OUT.mkdir(exist_ok=True,parents=True)
    s=Session()
    try:
        s.setup(True,limit=144)
        p,z=s.pet,s.zy
        check(p.m(85)==1,"ripple recorder")
        s.sources["Ripple"]=Surface(p,"Ripple",title="Prune.Ripple")
        x=p.m(8)
        position(z,x+round(1.79*s.unit),s.floor-1)
        wait(lambda:p.m(21) and z.m(21),"feet")
        time.sleep(.65)
        if args.quick:
            list(take(s,max(0,args.mode),1.45,True))
            return
        channels=["sync","alternate","free","finale"]
        for mode in range(4) if args.mode==-1 else [args.mode]:
            path=OUT/(channels[mode]+".mp4")
            writer=ff.write_frames(str(path),(W,H),fps=FPS,codec="libx264",quality=None,
                pix_fmt_in="rgb24",pix_fmt_out="yuv420p",macro_block_size=1,
                output_params=["-an","-crf","15","-threads","4","-movflags","+faststart"])
            writer.send(None)
            try:
                for image in take(s,mode,8.6 if mode<3 else 5.3):writer.send(image.tobytes())
            finally:writer.close()
            print(path.name,ff.count_frames_and_secs(str(path)),flush=True)
    finally:s.close()

if __name__=="__main__":main()
