"""Time HWND submissions in isolated Prune instances. Optional live reels
use only the verifier's private BGRA layers and a neutral background.
"""
import argparse
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
os.environ["PRUNE_OFFSCREEN"] = "1"
import record_bean as rb
from windows_test import check, wait

def record(session, filename, duration):
    import imageio_ffmpeg as ff
    p, z = session.pet, session.zy
    left = (p.pos()[0]+z.pos()[0])//2-320
    top = session.floor-270
    frames = []
    start = time.perf_counter()
    while time.perf_counter()-start < duration:
        layers = []
        for key in ("Body", "Zy", "Effect", "Bed", "BlueCap", "Focus", "Stopwatch"):
            layer = session.sources[key].grab()
            if layer:
                layers.append(layer)
        frames.append((time.perf_counter()-start, layers))
        time.sleep(.004)
    # Offline muxing keeps the encoder off the measurement path.
    writer = ff.write_frames(str(filename), (640, 304), fps=60, quality=9,
                             output_params=["-threads", "3", "-movflags", "+faststart"])
    writer.send(None)
    j = 0
    try:
        for i in range(round(duration*60)):
            while j+1 < len(frames) and abs(frames[j+1][0]-i/60) < abs(frames[j][0]-i/60):
                j += 1
            surface = rb.Image.new("RGB", (640,304), "#282331")
            surface.paste("#403748", (0,270,640,304))
            for layer in frames[j][1]:
                surface.paste(layer.image, (layer.x-left,layer.y-top), layer.image)
            writer.send(surface.tobytes())
    finally:
        writer.close()
    print(filename.name, len(frames), "samples", flush=True)

def run(mode, target):
    session = rb.Session()
    try:
        session.setup(True, effects=True, limit=108 if target else 72)
        p, z = session.pet, session.zy
        if target:
            check(p.m(106) and p.m(114), "prop and clock captures")
            for name in ("Bed","BlueCap","Stopwatch"):
                session.sources[name] = rb.Surface(p, name, title="Prune."+name)
        if mode == 4:
            p.cmd(507)
            z.cmd(606)
            wait(lambda:p.m(107)==1 and z.m(107)==2,"two solo sleepers",6)
            record(session, target/"nap.mp4", 8)
            return
        if mode in (1,2):
            p.cmd(rb.duo.FOCUS_25 if mode==1 else rb.duo.BREAK_5)
        if mode == 3:
            z.cmd(135)
        check(p.m(76,1), "enable autonomous play")
        wait(lambda: p.m(9301), "spontaneous platform performance", 23)
        cast, group, item = (p.m(k) for k in (9301,9302,9303))
        print("mode",mode,"cast",cast,"group",group,"entry",item,flush=True)
        check((mode==0 and 0<=group<=2) or (mode>0 and group in (2*mode+1,2*mode+2)), "wrong category")
        if target:
            record(session,target / (("shelf","focus","break","watch")[mode]+".mp4"),5.25)
        else:
            actor = p if cast & 1 else z
            prev = actor.m(0)
            stamps = [time.perf_counter()]
            while p.m(9301) and time.perf_counter()-stamps[0]<6.5:
                n = actor.m(0)
                if n != prev:
                    stamps.append(time.perf_counter())
                    prev=n
                time.sleep(.003)
            check(not p.m(9301), "stuck performance")
            check(len(stamps)>10,"no visible frames")
            gaps=sorted(1000*(a-b) for a,b in zip(stamps[1:],stamps))
            print("submissions",len(stamps)-1,"p95 ms",round(gaps[int(.95*(len(gaps)-1))],2),flush=True)
        if mode:
            check((p.m(31) if mode<3 else z.m(109))==1,"clock changed state")
    finally:
        session.close()

if __name__ == "__main__":
    check(rb.win.set_dpi(-4), "per-monitor DPI awareness")
    parser=argparse.ArgumentParser()
    parser.add_argument("--record",type=Path)
    args=parser.parse_args()
    if args.record:
        args.record.mkdir(parents=True,exist_ok=True)
    for mode in range(5 if args.record else 4):
        run(mode,args.record)