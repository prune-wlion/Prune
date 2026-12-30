"""Record only the foregrounds submitted by a newly launched Prune --verify.

    python -B tools/record_bean.py --still
    python -B tools/record_bean.py --actions --pair

The script uses local read-only mappings, PID-checked HWND messages and the
windows' real physical coordinates. No screen/desktop pixels, system pointer,
global input, audio or external sources are used. The plain backdrop and
small touch indicator belong to the recording. All character and timer pixels
come from live submitted frames. Use PRUNE_TEST_BUILD=1 to test build/Prune.exe.
"""
import argparse
import ctypes as C
from dataclasses import dataclass
from functools import lru_cache
import math
from pathlib import Path
import sys
import time

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import record_focus as focus
from record_focus import win, check, wait
import duo_test as duo
from PIL import Image, ImageDraw
import numpy as np


OUT = ROOT / "verification" / "bean"
VIDEO = (1280, 720)
FPS = 30
DOWN, MOVE, UP = 0x201, 0x200, 0x202


class Surface(focus.Recorder):
    """Reuse the timer recorder's seqlock reader, including dimension checks."""
    def __init__(self, pet, channel, hwnd=None, title=None):
        super().__init__(pet)
        self.channel, self.hwnd, self.title = channel, hwnd, title
        self.gen, self.cut = None, None
        name = rf"Local\Prune.{channel}.Frame.{pet.proc.pid}"
        self.handle = wait(lambda: focus.open_map(4, False, name), "read-only " + name)
        self.capacity = 12 + 2048 * 512 * 4
        self.addr = focus.view_map(self.handle, 4, 0, 0, self.capacity)
        if not self.addr:
            self.close()
            raise OSError("Cannot map " + name)

    def front(self):
        if not self.hwnd and self.title:
            @win.wndproc
            def visit(hwnd, _):
                if self.pet.owned(hwnd):
                    name = C.create_unicode_buffer(64)
                    win.class_name(hwnd, name, len(name))
                    if name.value.lower() == "static":
                        focus.get_title(hwnd, name, len(name))
                        if name.value == self.title:
                            self.hwnd = hwnd
                            return False
                return True
            win.enum_thread(win.owner(self.pet.hwnd, None), visit, 0)
        if self.pet.owned(self.hwnd) and win.visible(self.hwnd):
            return self.hwnd

    def grab(self):
        shot = self.capture()
        if not shot:
            return None
        if self.gen != shot.generation:
            image = shot.image()
            box = image.getbbox()
            self.gen = shot.generation
            self.cut = (box[0], box[1], image.crop(box)) if box else None
        if self.cut:
            x, y, foreground = self.cut
            return Layer(self.channel, self.gen, shot.left+x, shot.top+y, foreground)


@dataclass
class Layer:
    source: str
    generation: int
    x: int
    y: int
    image: Image.Image


@dataclass
class Sample:
    layers: list
    caption: str
    pointer: tuple | None


def position(actor, x, y):
    """Move a test window through its drag handler, releasing at zero speed."""
    start = actor.pos()
    actor.mouse(DOWN, start)
    try:
        actor.mouse(MOVE, (x, y))
        time.sleep(.15)
    finally:
        actor.mouse(UP, (x, y))


class Session:
    def __init__(self):
        self.pet = win.Pet()
        self.sources = {}
        self.samples = []
        self.touch = None

    def setup(self, pair, native=False, *, effects=False, limit=282):
        p = self.pet
        p.ready()
        p.cmd(win.RESET)
        p.m(1)  # Disable real pointer tracking and spontaneous games.
        self.zy = zy = duo.Companion(p)
        area = win.monitors()[0]
        sw = area.right-area.left
        # Preserve good edge detail without exceeding the 512px capture height.
        dpi = win.get_dpi(p.hwnd)
        dip = max(48, min(220, int(min(limit, sw/5.7, (area.bottom-area.top)/2.6)*96/dpi)))
        if not native:
            p.cmd(200+dip)
            zy.cmd(2000+max(32,(dip*82+50)//100))
        self.unit = h = p.m(7)
        self.floor = area.bottom
        x = round(area.left+sw/2-1.36*h)
        position(p, x, area.bottom-1)
        position(zy, x+round(1.23*h), area.bottom-1)
        wait(lambda: p.m(21) and zy.m(21), "both pets on the floor", 4)
        p.m(1)
        check(p.m(50) == 1, "Body/Zy/Ball capture unavailable. Rebuild the test executable.")
        for name, handle, title in (("Body", p.hwnd, None), ("Zy", zy.hwnd, None),
                                    ("Ball", None, "Prune.Pass")):
            self.sources[name] = Surface(p, name, handle, title)
        if pair:
            check(p.m(49) == 1, "Missing focus capture")
            self.sources["Focus"] = Surface(p, "Focus", title="Prune.Focus")
            p.m(47, win.packed(-1, -1))
        if effects:
            check(p.m(75) == 1, "Missing effect capture")
            self.sources["Effect"] = Surface(p, "Effect", title="Prune.Effect")
        initial = p.m(0), zy.m(0)
        wait(lambda: p.m(0) > initial[0]+1 and zy.m(0) > initial[1]+1, "published pet frames")
        print(f"PID {p.proc.pid}   Prune {h}px   zy {zy.m(7)}px", flush=True)

    def close(self):
        for source in self.sources.values():
            source.close()
        self.pet.close()

    def sample(self, caption=""):
        scene = self.pet.m(28)
        layers = [self.sources[k].grab() for k in ("Body", "Zy")]
        check(all(layers), "One of the two pet surfaces is missing")
        # The sleeping bean and its solo cap form one unit behind Prune.
        cap = self.sources["BlueCap"].grab() if "BlueCap" in self.sources else None
        if cap:
            layers = [layers[1], cap, layers[0]]
        elif scene == 7:
            layers.reverse()
        # The effects window is above both pets. Surface.capture checks that
        # its PID-matched HWND is visible before reading any shared pixels.
        for key in ("Ball", "Focus", "Effect", "Bed"):
            if key in self.sources:
                extra = self.sources[key].grab()
                if extra:
                    layers.append(extra)
        return Sample(layers, caption, self.touch)

    def take(self, caption, duration, *, each=None, complete=None):
        """Poll at 30 Hz. Preserve real time if one native presentation stalls."""
        start = time.perf_counter()
        first = len(self.samples)
        while True:
            elapsed = time.perf_counter()-start
            n = len(self.samples)-first
            if n and complete and complete():
                break
            if elapsed >= duration and n:
                check(not complete, f"Scene timed out: {caption}")
                break
            if n and elapsed < n/FPS:
                time.sleep(n/FPS-elapsed)
                continue
            while n and (n+1)/FPS <= elapsed:
                self.samples.append(self.samples[-1])
                n += 1
            if each:
                each(min(1., elapsed/duration))
            self.samples.append(self.sample(caption))
        print(f"{caption}   {len(self.samples)-first} frames", flush=True)

    def still(self, name="live"):
        self.zy.cmd(601)
        time.sleep(.85)
        shot = self.sample()
        boxes = bounds(shot)
        # Native resolution for the still. Only window padding is cropped.
        cx = (boxes[0]+boxes[2])/2
        w = round(max(3.55*self.unit, boxes[2]-boxes[0]+self.unit*.75))
        h = round(w*.56)
        image = backdrop((w,h)).copy()
        top = round((boxes[1]+boxes[3]-h)/2)
        for item in shot.layers:
            paste(image, item.image, round(item.x-cx+w/2), item.y-top)
            surface = self.sources[item.source].last
            surface.image().save(OUT/f"{name}-{item.source.lower()}.png")
        image.save(OUT/f"{name}.png")
        print(f"{name}.png   {w} x {h}   native pixels   expression {self.pet.m(51)}")

    def actions(self):
        p, zy = self.pet, self.zy
        self.take("轻轻呼吸", 1.85)
        for mood, label, duration in ((1,"开心",1.6), (2,"好奇",1.23), (3,"听你说话",1.27)):
            zy.cmd(601+mood)
            self.take(label, duration)
        zy.cmd(601)
        self.take("摸摸头", .25)
        x, y = zy.pos()
        h = zy.m(7)
        grip = x+round(.12*h), y-round(.20*h)
        self.touch = grip
        zy.mouse(DOWN, grip)
        self.take("摸摸头", .12)
        zy.mouse(UP, grip)
        self.touch = None
        self.take("摸摸头", 1.21)

        contacts = zy.m(22)
        self.touch = grip
        zy.mouse(DOWN, grip)

        def drag(t):
            u = t*t*(3-2*t)
            self.touch = (round(grip[0]+1.38*self.unit*u),
                          round(grip[1]-h*(.81*u+.13*math.sin(math.pi*u))))
            zy.mouse(MOVE, self.touch)

        try:
            self.take("拖动时扭身挣扎", .9, each=drag)
            drag(1)
            check(not zy.m(21) and zy.m(9) < y-h*.45, "zy did not lift")
            self.take("停在半空也会蹬脚", 1.25)
        finally:
            zy.mouse(UP, self.touch)
            self.touch = None
        self.take("松手，稳稳落地", 1.14)
        check(zy.m(21) and zy.m(22)>contacts, "No real landing after release")
        start = zy.m(8)
        p.cmd(duo.RECALL)
        self.take("爬回 Prune 身边", 5, complete=lambda:p.m(28)!=4)
        check(abs(zy.m(8)-start)>self.unit*.5, "No visible crawling")
        self.take("爬回 Prune 身边", .50)
        p.cmd(127)  # Together, settle down before drifting off.
        self.take("一起趴一会儿", 2.38)
        check(p.m(5)==6 and zy.m(5)==6, "Missing shared rest")
        p.cmd(duo.SLEEP)
        self.take("一起打个盹", 2.86)
        check(p.m(5)==7 and zy.m(5)==7, "Duo did not fall asleep")
        p.cmd(duo.WAKE)
        self.take("睡醒啦", 1.94)
        check(p.m(5)!=7 and zy.m(5)!=7, "Duo did not wake")

    def pair(self):
        p = self.pet
        passes, hidden = p.m(36), p.m(37)
        for command, scene, caption in (
                (duo.PASS_BALL, 6, "把绿球传给你"),
                (duo.GREET, 2, "靠在一起"),
                (duo.HIDE_SEEK, 7, "藏在 Prune 身后")):
            p.cmd(command)
            check(p.m(28)==scene, f"Scene did not start: {caption}")
            self.take(caption, 14, complete=lambda:p.m(28)!=scene)
            self.take(caption, .62)
        check(p.m(36)-passes>=2 and p.m(37)>hidden, "Missing return pass or hiding gesture")
        p.cmd(duo.FOCUS_25)
        self.take("安静陪你专注", 1.85)
        p.m(46, 3)  # Verification-only deadline change, explicitly captioned.
        self.take("快进到最后 3 秒", 5, complete=lambda:p.m(31)==3)
        check(p.m(28)==5, "No celebration on completion")
        self.take("完成啦，一起庆祝", 2.64)
        for key in ("Ball","Focus"):
            check(sum(any(l.source==key for l in s.layers) for s in self.samples)>=FPS,
                  f"Missing submitted {key} frames")


@lru_cache(maxsize=3)
def backdrop(size):
    """Quiet off-white desk colour with a slight change in daylight."""
    w, h = size
    c = np.linspace((251,249,247), (234,231,242), h, dtype=np.float32)
    return Image.fromarray(np.repeat(c[:,None,:], w, axis=1).astype(np.uint8))


def bounds(sample):
    return (min(l.x for l in sample.layers), min(l.y for l in sample.layers),
            max(l.x+l.image.width for l in sample.layers),
            max(l.y+l.image.height for l in sample.layers))


def paste(canvas, image, x, y):
    check(0<=x and 0<=y and x+image.width<=canvas.width and y+image.height<=canvas.height,
          "Subject would be clipped in the recording")
    canvas.paste(image, (x,y), image)


def cameras(samples, unit, floor):
    """A common crop per take. Pan and widen gently before long passes.

    All layers use the same transform in a frame. Plan the crop from surrounding
    frames so the green ball, raised arm or timer never leaves the frame.
    """
    boxes = np.array([bounds(shot) for shot in samples])
    radius = int(FPS*.65)
    frames = np.lib.stride_tricks.sliding_window_view(
        np.pad(boxes, ((radius,radius),(0,0)), mode="edge"), 2*radius+1, axis=0)
    left, top = frames[:,0].min(axis=1), frames[:,1].min(axis=1)
    right = frames[:,2].max(axis=1)
    zoom = np.minimum.reduce([np.full(len(samples), 326/unit), 1080/(right-left),
                              447/np.maximum(1,floor-top)])
    center = (left+right)*.5
    kernel = np.hanning(radius*2+1)
    kernel /= kernel.sum()
    def smooth(a):
        return np.convolve(np.pad(a, radius, mode="edge"), kernel, "valid")
    for box, mid, scale in zip(boxes,smooth(center),smooth(zoom)):
        # Keep a safe margin even if a window changes size during a zoom.
        scale = min(scale, 585/max(mid-box[0],box[2]-mid), 468/max(1,floor-box[1]))
        yield mid, scale


def compose(sample, mid, scale, floor):
    canvas = backdrop(VIDEO).copy()
    def screen(x,y):
        return round(640+(x-mid)*scale), round(533+(y-floor)*scale)
    for item in sample.layers:
        w,h = item.image.size
        image = item.image.resize((max(1,round(w*scale)),max(1,round(h*scale))),
                                  Image.Resampling.LANCZOS)
        paste(canvas, image, *screen(item.x,item.y))
    draw = ImageDraw.Draw(canvas, "RGBA")
    if sample.pointer:
        x,y = screen(*sample.pointer)
        draw.ellipse((x-13,y-13,x+13,y+13),fill=(65,35,72,63),outline="white",width=2)
        draw.ellipse((x-4,y-4,x+4,y+4),fill="white")
    focus.text(draw, (640,625),sample.caption,27,"#504356","cn","mm")
    return canvas


def encode(name, session, *, groups=None, required=("Body", "Zy")):
    """Stream long performances a scene at a time into one silent MP4."""
    import imageio_ffmpeg
    total = 0
    OUT.mkdir(parents=True, exist_ok=True)
    path = OUT/f"{name}.mp4"
    writer = imageio_ffmpeg.write_frames(str(path),VIDEO,fps=FPS,codec="libx264",quality=None,
        pix_fmt_in="rgb24",pix_fmt_out="yuv420p",macro_block_size=1,
        output_params=["-an","-crf","15","-threads","4","-movflags","+faststart"])
    writer.send(None)
    try:
        for records in (groups if groups is not None else (session.samples,)):
            for channel in required:
                unique = len({l.generation for s in records for l in s.layers if l.source==channel})
                check(unique>FPS, f"Too few distinct {channel} frames")
                print(f"{channel}   {unique} distinct submitted frames",flush=True)
            for shot,(mid,scale) in zip(records,cameras(records,session.unit,session.floor)):
                writer.send(compose(shot,mid,scale,session.floor).tobytes())
                total += 1
    finally:
        writer.close()
    frames, length = imageio_ffmpeg.count_frames_and_secs(str(path))
    check(frames==total and abs(length-frames/FPS)<.1, "MP4 validation failed")
    print(f"{path}   {frames} frames   {length:.2f}s   {FPS} fps   silent", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = ("still","actions","pair")
    for key in modes:
        parser.add_argument("--"+key, action="store_true")
    args = parser.parse_args()
    if not any(vars(args).values()):
        parser.error("choose --still, --actions or --pair")
    check(win.set_dpi(-4), "Recorder requires per-monitor DPI awareness")
    OUT.mkdir(parents=True, exist_ok=True)
    for key in modes:
        if not getattr(args,key):
            continue
        rec = Session()
        try:
            rec.setup(key=="pair")
            getattr(rec,key)()
        finally:
            rec.close()
        if key!="still":
            encode(key,rec)


if __name__ == "__main__":
    main()
