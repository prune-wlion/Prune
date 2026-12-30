"""Record the native, cloaked Prune --verify desktop actors at normal speed.

    python -B tools/record_life.py
    python -B tools/record_life.py --scene share
    python -B tools/record_life.py --scene prank --preview 5

Only PID-checked test windows are addressed. The initial seed, needs, first
request and one fumbled catch are specified. Subsequent replies come from the
running Life instance. No replacement poses, screen capture or global input.
"""
from dataclasses import dataclass
import argparse
import os
import sys
import time
sys.dont_write_bytecode = True
os.environ["PRUNE_OFFSCREEN"] = "1"
import imageio_ffmpeg
from PIL import Image, ImageDraw
from record_bean import Session, bounds, paste, focus, win, check, wait, ROOT
from life_panel import Live

OUT = ROOT / "verification" / "life"
FPS, VIDEO = 30, (1280, 720)
INK, PLUM, MUTED = "#392b40", "#763962", "#776c7a"
COLORS = ("#dc9295", "#9d577d", "#729339", "#8f6bab")
NAMES = ("Prune", "zy")
READY = (89, 84, 79, 88, 84, 9)
TIRED = (9, 52, 33, 16, 18, 94)
STEPS = ("自由","会合","邀请","犹豫","回应","婉拒","互动","合作","反应","道歉","和好",
         "告别","取出","观察","分享","使用","收好","借出","接住","掉落","寻找","找到","归还","入轨","藏起")


@dataclass(frozen=True)
class Story:
    name: str
    title: str
    seed: int
    lead: int
    goal: int
    needs: tuple
    moments: tuple
    lines: dict


STORIES = (
    Story("quiet", "今天，先歇一会儿", 17, 1, 5, (TIRED, READY),
          ((2, .32), (5, .33), (5, .68), (11, .56)),
          {2:"zy 想一起玩", 5:"Prune 有点累，轻轻摇了摇头",
           11:"zy 给它留出一点空间"}),
    Story("share", "借你玩一会儿", 52, 0, 9, (READY, READY),
          ((12, .74), (14, .50), (15, .52), (22, .48)),
          {2:"Prune 想把新发现分享给 zy",4:"zy 点头答应了",1:"给中间的玩具腾点位置",
           12:"从身边取出小玩具",13:"先凑近看看",14:"小心递给 zy",15:"两只一起研究起来",
           22:"玩够了，还给 Prune",16:"收好玩具，互相道谢"}),
    Story("orb", "绿球去哪儿了", 30, 1, 7, (READY, READY),
          ((17, .47), (19, .38), (20, .58), (22, .49)),
          {2:"zy 想借一下绿球",4:"Prune 答应了",1:"两只站好，准备接球",
           17:"绿球离开 Prune 的轨道",18:"轮到 zy 接球了",19:"哎呀，没接稳",
           20:"两只低下头四处找",21:"原来在这里",22:"把绿球送还给 Prune",
           23:"绿球又转起来了"}),
    Story("prank", "再靠近一点", 44, 1, 12, (READY, READY),
          ((6, .33), (8, .52), (9, .47), (10, .68)),
          {2:"zy 想和 Prune 玩",4:"Prune 点点头",1:"zy 悄悄凑近",6:"突然逗它一下",
           8:"玩笑开过了，Prune 有点委屈",9:"zy 低下头道歉",10:"Prune 愿意原谅它",
           11:"两只又靠在了一起"}),
)


events=[]


def log(*args):
    events.append(" ".join(map(str,args)))
    print(*args, flush=True)


@dataclass
class Take:
    tale: Story
    floor: int
    unit: int
    frames: list
    marks: dict
    steps: list
    item: str = ""

    def chapter(self, step, k):
        if self.tale.name=="quiet" and step==5:
            lo,hi=self.marks[step]
            if k>=(lo+hi)/2:
                return "zy 有点失落"
        return self.tale.lines.get(step, {3:"让它再想一想", 0:""}.get(step, STEPS[step]))


def frame_sample(session):
    # A layer can close between IsWindowVisible and the final seqlock read.
    # Retry the whole sample once, never substitute an unrelated desktop frame.
    try:
        return session.sample()
    except RuntimeError:
        time.sleep(.004)
        return session.sample()


def record(tale, preview):
    s = Session()
    live = None
    try:
        s.setup(False, effects=True, limit=130)
        p, z = s.pet, s.zy
        wait(lambda:p.m(21) and z.m(21) and p.m(5)==0 and z.m(5)==0, "resting stance")
        live = Live()
        check(p.m(121, tale.seed), "Could not start Life")
        log(f"{tale.name}   seed {tale.seed}   lead {NAMES[tale.lead]}   request {tale.goal}")
        for actor, values in enumerate(tale.needs):
            for need, value in enumerate(values):
                p.m(122, (actor*6+need)*1000+value)
            log(" ", NAMES[actor], "initial needs (%)", *values)
        if tale.name=="orb":
            p.m(124, 1)
            log("  verification event: one fumbled catch")
        check(p.m(123, tale.lead*100+tale.goal), "Invitation could not be issued")
        t = Take(tale, s.floor, s.unit, [], {}, [])
        start, finished, current = time.perf_counter(), None, None
        duplicate = 0
        state = None
        while True:
            at = time.perf_counter()-start
            if at>=preview>0 or (finished is not None and at>=finished+.45):
                break
            check(at<55, "Native story exceeded 55 s")
            frame = int(at*FPS)
            if frame<len(t.frames):
                time.sleep(max(0,len(t.frames)/FPS-at))
                continue
            step = p.m(125)
            if step==0 and finished is None:
                finished = at
            # Pull the private observation page for evidence, independently
            # of the exact stage number used for timing the subtitles.
            if frame%4==0 or step!=current:
                status = live.read()
                if status and status["seed"]==tale.seed:
                    state = status
                    if status["item"] not in ("无", "绿球", "轨道绿球"):
                        t.item = status["item"]
            sample = frame_sample(s)
            if frame>len(t.frames) and t.frames:
                duplicate += frame-len(t.frames)
                t.frames.extend([t.frames[-1]]*(frame-len(t.frames)))
            if step!=current:
                current=step
                t.steps.append(step)
                t.marks[step]=[len(t.frames),len(t.frames)]
                log(f"  {at:5.2f}s   {STEPS[step]}   action IDs {p.m(126,0)-1}, {p.m(126,1)-1}   item {p.m(127)-1}")
            t.marks[step][1]=len(t.frames)
            t.frames.append((sample,step))
        log("  steps", *t.steps, "  frames",len(t.frames),"  repeated to preserve time",duplicate)
        if state:
            log("  last message", state["message"], "  bond",state["bond"])
            for a in state["actors"]:
                log(" ",a["name"],"memory",", ".join(e[1] for e in a["memory"]))
        if not preview:
            check(t.steps[-1]==0 and all(step in t.steps for step,u in tale.moments),
                  "Different outcome from the selected branch: "+str(t.steps))
            for source in ["Body", "Zy"]+(["Effect"] if tale.name in ("share","orb") else []):
                generations = {l.generation for s0,_ in t.frames for l in s0.layers if l.source==source}
                check(len(generations)>30, f"Missing live {source} window frames")
                log(" ",source, len(generations),"distinct native presentations")
        return t
    finally:
        if live: live.close()
        s.close()


def frame_box(t):
    # Single locked-off camera per chapter. All surfaces preserve their
    # original relative coordinates. Width accounts for the full story.
    boxes=[bounds(s) for s,_ in t.frames]
    x0 = min(b[0] for b in boxes)
    x1 = max(b[2] for b in boxes)
    height=t.floor-min(b[1] for b in boxes)
    return (x0+x1)/2,min(239/t.unit,1050/(x1-x0),383/max(1,height))


def render(image, sample, camera, floor, anchor=(640,522), size=1):
    mid, scale = camera
    scale*=size
    for layer in sample.layers:
        w,h=layer.image.size
        tile=layer.image.resize((max(1,round(w*scale)),max(1,round(h*scale))),Image.Resampling.LANCZOS)
        paste(image,tile,round(anchor[0]+(layer.x-mid)*scale),round(anchor[1]+(layer.y-floor)*scale))


def cover(index,t):
    image=Image.new("RGB",VIDEO,"#f7f4f1")
    d=ImageDraw.Draw(image)
    focus.text(d,(65,62),f"0{index+1}",28,COLORS[index],"latin")
    focus.text(d,(121,62),t.tale.title,26,INK,"bold")
    focus.text(d,(1216,60),"PRUNE   /   LITTLE LIVES",17,MUTED,"latin","rm")
    d.line((64,109,1216,109),fill="#e2dadb",width=1)
    d.line((200,524,1080,524),fill="#e4dadd",width=2)
    return image


def generate(t,index,writer):
    camera=frame_box(t)
    master=cover(index,t)
    for k,(sample,step) in enumerate(t.frames):
        image=master.copy()
        render(image,sample,camera,t.floor)
        d=ImageDraw.Draw(image)
        caption=t.chapter(step,k)
        if t.item:
            caption=caption.replace("小玩具",t.item).replace("玩具",t.item)
        focus.text(d,(640,602),caption,29,INK,"cn","mm")
        d.rounded_rectangle((535,665,745,669),radius=2,fill="#e4dadd")
        d.rounded_rectangle((535,665,537+208*k/max(1,len(t.frames)-1),669),radius=2,fill=COLORS[index])
        writer.send(image.tobytes())


def storyboard(t,index):
    sheet=Image.new("RGB",(1552,316),"#faf8f7")
    d=ImageDraw.Draw(sheet)
    focus.text(d,(36,36),f"0{index+1}",22,COLORS[index],"latin")
    focus.text(d,(79,36),t.tale.title,22,INK,"bold")
    camera=frame_box(t)
    for k,(phase,fraction) in enumerate(t.tale.moments):
        lo,hi=t.marks[phase]
        frame=round(lo+fraction*(hi-lo))
        sample,step=t.frames[frame]
        tile=Image.new("RGB",(362,178),"#f3eeee")
        render(tile,sample,camera,t.floor,(181,155),.32)
        x=31+k*376
        sheet.paste(tile,(x,70))
        focus.text(d,(x+181,277),t.chapter(step,frame).replace("小玩具",t.item or "小玩具"),
                   18,MUTED,"cn","mm")
    return sheet


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scene",choices=[s.name for s in STORIES])
    parser.add_argument("--preview",type=float,default=0,help="first N seconds only per scene")
    args=parser.parse_args()
    if not (0<=args.preview<=55):
        parser.error("--preview expects a duration from 0 to 55 seconds")
    check(win.set_dpi(-4),"Per-monitor V2 DPI awareness")
    jobs=[(i,s) for i,s in enumerate(STORIES) if not args.scene or args.scene==s.name]
    name="stories" if not args.scene else args.scene
    if args.preview:
        name+="-preview"
    folder=OUT if not args.scene and not args.preview else ROOT/"build"
    folder.mkdir(exist_ok=True,parents=True)
    staging=ROOT/"build"
    staging.mkdir(exist_ok=True,parents=True)
    path=staging/(name+"-take.mp4")
    writer=imageio_ffmpeg.write_frames(str(path),VIDEO,fps=FPS,codec="libx264",quality=None,
            pix_fmt_in="rgb24",pix_fmt_out="yuv420p",macro_block_size=1,
            output_params=["-an","-crf","16","-threads","4","-movflags","+faststart"])
    writer.send(None)
    sheets=[]
    total=0
    log("Prune 1.8   --verify   native transparent windows   1x   captioned neutral background")
    log("Each scene starts with specified needs, seed and an invitation. Replies are not injected.")
    try:
        for index,tale in jobs:
            take=record(tale,args.preview)
            log("  video offset",round(total/FPS,2),"s")
            generate(take,index,writer)
            total+=len(take.frames)
            if not args.preview:
                sheets.append(storyboard(take,index))
            del take
    finally:
        writer.close()
    frames,length=imageio_ffmpeg.count_frames_and_secs(str(path))
    check(frames==total and abs(length-frames/FPS)<.1,"MP4 frame count")
    if sheets:
        out=Image.new("RGB",(1552,316*len(sheets)))
        for i,tile in enumerate(sheets):
            out.paste(tile,(0,316*i))
        out.save(folder/(name+".png"))
    path.replace(folder/(name+".mp4"))
    log(f"{name}.mp4   {frames} frames   {length:.2f} s   {FPS} fps   1280x720   silent")
    (folder/(name+".log")).write_text("\n".join(events)+"\n",encoding="utf-8")


if __name__=="__main__":
    main()
