"""Record two real recall walks at identical window sizes and starting distances."""
import sys
from pathlib import Path
import time
import numpy as np
from PIL import Image, ImageDraw
import imageio_ffmpeg
import record_bean as rb
from record_bean import win, wait, check, focus, duo, position, Session

ROOT = rb.ROOT
OUT = ROOT/'verification'/'daily'
OLD = ROOT/'build'/'walk-before.npz'
FPS=60

def take():
    s=Session()
    try:
        s.setup(False)
        p,z=s.pet,s.zy
        width=win.monitors()[0].right-win.monitors()[0].left
        left=win.monitors()[0].left
        h=z.m(7)
        position(p,left+round(.15*width),s.floor-1)
        position(z,p.m(8)+round(1.21*s.unit)+round(4.4*h),s.floor-1)
        wait(lambda:z.m(21) and p.m(21), "touchdown")
        p.m(1)
        time.sleep(.95)
        start=z.m(8)
        p.cmd(duo.RECALL)
        ticks=[]
        frames=[]
        t0=time.perf_counter()
        while True:
            elapsed=time.perf_counter()-t0
            if elapsed>=3.8:break
            if elapsed<len(frames)/FPS:
                time.sleep(len(frames)/FPS-elapsed)
                continue
            layer=s.sources['Zy'].grab()
            check(z.m(21),"Unexpected lift")
            dst=Image.new("RGBA",(1050,240))
            scale=162/h
            size=tuple(round(k*scale) for k in layer.image.size)
            dx=round(875+(layer.x-start)*scale)
            dy=round(210+(layer.y-s.floor)*scale)
            check(dx>0 and dy>=0 and dx+size[0]<=dst.width and dy+size[1]<=dst.height,"clipping")
            dst.alpha_composite(layer.image.resize(size,Image.Resampling.LANCZOS),(dx,dy))
            while len(frames)<int(elapsed*FPS):
                frames.append(frames[-1] if frames else np.asarray(dst))
            frames.append(np.asarray(dst))
            ticks.append((round(elapsed,4), z.m(8), layer.y+layer.image.height-s.floor))
        print("zy walk",h,"px. Travel",start-z.m(8),"px. Raw samples",len(ticks),"hem y relative to floor",
            min(row[2] for row in ticks),max(row[2] for row in ticks),flush=True)
        check(abs(z.m(8)-start)>3.8*h and p.m(28)!=4,"Incomplete crawl")
        return np.stack(frames)
    finally:s.close()

def save_video(a,b):
    size=(1152,648)
    destination=OUT/'walk.mp4'
    writer=imageio_ffmpeg.write_frames(str(destination),size,fps=30,codec="libx264",quality=None,macro_block_size=1,
        output_params=["-an","-crf","15","-threads","4","-movflags","+faststart"])
    writer.send(None)
    try:
        for k in range(min(len(a),len(b))):
            img=rb.backdrop(size).copy()
            d=ImageDraw.Draw(img)
            for seq,y,title in ((a,54,"更新前"),(b,336,"更新后")):
                d.line((60,y+210,1092,y+210),fill="#D4CAD6",width=1)
                focus.text(d,(60,y-5),title,23,"#584760","cn","lm")
                layer=Image.fromarray(seq[k])
                img.paste(layer,(51,y),layer)
            focus.text(d,(576,604),"zy   ·   同一段路程，半速回放",22,"#725D78","cn","mm")
            writer.send(img.tobytes())
    finally:writer.close()
    print("walk.mp4",imageio_ffmpeg.count_frames_and_secs(str(destination)))

if __name__=="__main__":
    check(win.set_dpi(-4),"DPI")
    if '--before' in sys.argv:
        np.savez_compressed(OLD,seq=take())
    else:
        save_video(np.load(OLD)['seq'],take())
