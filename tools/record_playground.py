"""Record live Prune terrain routes against two real, non-activating test windows.

Run python -B tools/record_playground.py from Prune. Set PRUNE_TEST_BUILD=1
for build/Prune.exe. Only the verifier's isolated PID-owned frame mappings
and the artwork painted into our own HWNDs are used. No desktop capture.
"""
import ctypes as C
from ctypes import wintypes as W
from dataclasses import dataclass
from functools import lru_cache
import json
import os
import sys
import time

sys.dont_write_bytecode = True
os.environ["PRUNE_OFFSCREEN"] = "1"
import imageio_ffmpeg
from PIL import Image, ImageDraw, ImageFilter, ImageOps, ImageWin
from record_bean import Session, ROOT, check, focus, wait, win
from record_life import frame_sample

OUT = ROOT / "verification" / "living"
FPS, VIDEO = 30, (1280, 720)
WIDTH, HEIGHT, GAP = 372, 206, 102
PAPER, INK, MUTED, PLUM = "#f8f5f1", "#39273c", "#776c78", "#853f6a"
CHAPTERS = (
    ("攀上窗沿", "zy 沿左侧向上爬，绕过窗角走到顶边"),
    ("临时改道", "右窗突然升高，Prune 重新计算起跳点和落点，再跨过窗缝"),
    ("跟随移动", "窗口向右上方平移，Prune 跟着落脚点一起走"),
    ("前后遮挡", "前方的便笺挡住一段窗沿，这一段暂时不能落脚"),
    ("窗口关闭", "右侧窗口关闭，Prune 失去支撑，落回桌面"),
    ("窗口最小化", "左侧窗口收起，zy 也跟着落回桌面"),
)
MOVE = ("walk", "climb", "corner", "jump", "drop", "idle")
SUPPORT = ("floor", "shelf", "left", "right", "under", "screenLeft", "screenRight", "air")


@lru_cache(None)
def artwork(name):
    """The window client and the final film use the very same panel bitmaps."""
    if name == "note":
        card = Image.new("RGB", (116, 108), "#feeab7")
        d = ImageDraw.Draw(card)
        d.rectangle((0, 0, 115, 107), outline="#e0b879")
        d.ellipse((51, 10, 65, 24), fill="#df815c")
        for y, end in ((41, 92), (59, 83), (77, 67)):
            d.line((21, y, end, y), fill="#bf9060", width=3)
        d.polygon([(96, 108), (116, 88), (96, 88)], fill="#ebc68a")
        return card
    dawn = name == "mountain"
    frame = Image.new("RGB", (WIDTH, HEIGHT), "#fffdfb")
    d = ImageDraw.Draw(frame)
    d.rectangle((0, 0, WIDTH-1, HEIGHT-1), outline="#c5b6c5")
    focus.text(d, (15, 18), "清晨的山谷" if dawn else "海上落日", 14, INK, "bold")
    for i, color in enumerate(("#c2b5c7", "#c2b5c7", "#db8f81")):
        x = WIDTH-58+17*i
        d.ellipse((x, 15, x+6, 21), fill=color)
    size = (WIDTH-2, HEIGHT-36)
    # Supersample oblique ridgelines and bird silhouettes before the GDI blit.
    sky = Image.linear_gradient("L").resize(tuple(3*v for v in size))
    colors = ("#b5d1dd", "#f7eed6") if dawn else ("#e5abc2", "#ffe3bd")
    scene = ImageOps.colorize(sky, *colors)
    d = ImageDraw.Draw(scene)
    def vertices(*coords):
        return tuple(3*v for v in coords)
    def ridge(points, color):
        d.polygon([vertices(*p) for p in points], fill=color)
    x, y, r = (112, 64, 30) if dawn else (237, 78, 42)
    d.ellipse(vertices(x-r, y-r, x+r, y+r), fill="#fff6d4")
    if dawn:
        for peaks, color in (
            ([(0, 55), (75, 108), (178, 46), (246, 92), (300, 66), (370, 99)], "#a6bfc1"),
            ([(0, 86), (115, 126), (223, 90), (310, 44), (370, 80)], "#80a6a4"),
            ([(0, 83), (82, 108), (223, 154), (311, 122), (370, 108)], "#52867f"),
            ([(0, 138), (142, 159), (275, 139), (370, 98)], "#3c6865"),
        ):
            ridge(peaks+[(370, 170), (0, 170)], color)
        ridge([(150, 64), (178, 46), (211, 68), (182, 60), (174, 65), (168, 60)], "#fff7e7")
        for x, y, h in ((21, 153, 53), (41, 156, 34), (332, 148, 47), (352, 155, 70)):
            ridge([(x-h//4, y), (x, y-h), (x+h//4, y)], "#315d5c")
    else:
        d.rectangle(vertices(0, 105, 370, 170), fill="#ae9eb9")
        for i in range(13):
            x, y = 237+(i*19)%31-16, 106+i*5
            d.line(vertices(x-36+i, y, x+36-i, y), fill="#ffe1b6", width=5)
        ridge([(0, 54), (45, 63), (88, 97), (157, 112), (0, 112)], "#947f9e")
        ridge([(0, 86), (93, 129), (31, 130), (0, 150)], "#735e83")
        ridge([(370, 114), (251, 163), (175, 170), (370, 170)], "#765d80")
    for x, y in ((233, 37), (253, 27), (260, 44)) if dawn else ((80, 39), (106, 26), (124, 42)):
        d.line(vertices(x-6, y, x, y+3, x+6, y-1), fill="#65576e", width=5)
    frame.paste(scene.resize(size, Image.Resampling.LANCZOS), (1, 35))
    return frame


# Use HWND_BOTTOM and SWP_NOACTIVATE. No mouse synthesis, activation or focus calls.
WNDPROC = C.WINFUNCTYPE(C.c_ssize_t, W.HWND, W.UINT, W.WPARAM, W.LPARAM)


class WNDCLASS(C.Structure):
    _fields_ = [("style", W.UINT), ("proc", WNDPROC), ("classBytes", C.c_int),
                ("wndBytes", C.c_int), ("instance", W.HINSTANCE), ("icon", W.HICON),
                ("cursor", W.HANDLE), ("brush", W.HBRUSH), ("menu", W.LPCWSTR), ("name", W.LPCWSTR)]


register = win.api("RegisterClassW", W.ATOM, C.POINTER(WNDCLASS))
create = win.api("CreateWindowExW", W.HWND, W.DWORD, W.LPCWSTR, W.LPCWSTR, W.DWORD,
                 *([C.c_int]*4), W.HWND, W.HMENU, W.HINSTANCE, C.c_void_p)
default = win.api("DefWindowProcW", C.c_ssize_t, W.HWND, W.UINT, W.WPARAM, W.LPARAM)
setpos = win.api("SetWindowPos", W.BOOL, W.HWND, W.HWND, *([C.c_int]*4), W.UINT)
show = win.api("ShowWindow", W.BOOL, W.HWND, C.c_int)
iconic = win.api("IsIconic", W.BOOL, W.HWND)
destroy = win.api("DestroyWindow", W.BOOL, W.HWND)
begin = win.api("BeginPaint", W.HDC, W.HWND, C.c_void_p)
end = win.api("EndPaint", W.BOOL, W.HWND, C.c_void_p)
peek = win.api("PeekMessageW", W.BOOL, C.POINTER(W.MSG), W.HWND, W.UINT, W.UINT, W.UINT)
dispatch = win.api("DispatchMessageW", C.c_ssize_t, C.POINTER(W.MSG))
module = focus.native("GetModuleHandleW", W.HMODULE, W.LPCWSTR)(None)
CLASS = "Prune.Playground.Panels"
panels = {}


@WNDPROC
def procedure(hwnd, msg, wp, lp):
    if msg == 0x21:  # WM_MOUSEACTIVATE
        return 4
    if msg == 0x0f and hwnd in panels:
        paint = C.create_string_buffer(128)
        dc = begin(hwnd, paint)
        try:
            bmp = ImageWin.Dib(artwork(panels[hwnd]))
            bmp.draw(dc, (0, 0, *bmp.size))
        finally:
            end(hwnd, paint)
        return 0
    return default(hwnd, msg, wp, lp)


def pump():
    msg = W.MSG()
    while peek(C.byref(msg), None, 0, 0, 1):
        dispatch(C.byref(msg))


def panel(name, x, y):
    size = artwork(name).size
    w = create(0x08000080 if name == "note" else 0, CLASS, "Prune", 0x80000000,
               x, y, *size, None, None, module, None)
    check(w, "create panel")
    panels[w] = name
    check(setpos(w, 1, x, y, *size, 0x50), "show behind other windows")
    pump()
    return w


def close(w):
    check(w in panels and destroy(w), "close fixture")
    del panels[w]


def coordinates():
    # The note is placed in front of the two opaque, mutually disjoint panels.
    result = {}
    for hwnd, name in panels.items():
        if not win.visible(hwnd) or iconic(hwnd):
            continue
        r = W.RECT()
        check(win.rect(hwnd, C.byref(r)), "fixture position")
        check((r.right-r.left, r.bottom-r.top) == artwork(name).size, "physical dimensions")
        result[name] = (r.left, r.top)
    return result


@dataclass
class Frame:
    chapter: int
    scene: object
    panels: dict
    revision: int
    shelves: int
    actors: list

    def data(self):
        return [self.chapter, self.panels, self.revision, self.shelves, *self.actors]


def state(actor):
    return [*actor.pos(), SUPPORT[actor.m(143)], MOVE[actor.m(144)]]


class Take:
    def __init__(self, s):
        self.session = s
        self.frames = []
        self.repeats = 0
        self.floor = s.floor
        area = win.monitors()[0]
        self.mid = (area.left+area.right)//2
        self.actors = (s.pet, s.zy)
        self.auto = []

    def capture(self, chapter, seconds, *, until=None, each=None):
        start = time.perf_counter()
        first = len(self.frames)
        while True:
            pump()
            elapsed = time.perf_counter()-start
            n = len(self.frames)-first
            if n and until and until(self.frames[-1]):
                break
            if n and elapsed >= seconds:
                check(not until, f"chapter {chapter} stalled at {self.frames[-1].data()}")
                break
            if n and elapsed < n/FPS:
                time.sleep(max(0, n/FPS-elapsed))
                continue
            if each:
                each(min(1., elapsed/seconds))
            p, z = self.actors
            shot = Frame(chapter, frame_sample(self.session), coordinates(), p.m(145), p.m(146),
                         [state(p), state(z)])
            if n and int(elapsed*FPS) > n:
                skipped = int(elapsed*FPS)-n
                self.repeats += skipped
                self.frames.extend([self.frames[-1]]*skipped)
            self.frames.append(shot)
        new = self.frames[first:]
        print(f"#{chapter+1}   {len(new)} frames   {new[-1].data()}", flush=True)
        return new

    def record(self):
        p, z = self.actors
        left, right = self.mid-WIDTH-GAP//2, self.mid+GAP//2
        top = self.floor-265
        a = panel("mountain", left, top)
        b = panel("ocean", right, top)
        check(p.m(140, os.getpid()) == 2, "two real shelves from recorder HWNDs")
        check(p.m(141, win.packed(left+123, top)), "place Prune")
        check(z.m(141, win.packed(left, top+153)), "place zy")
        wait(lambda: p.m(143)==1 and z.m(143)==2, "verified support")
        time.sleep(.15)
        self.capture(0, .38)
        x = left+WIDTH-69
        check(p.m(142, win.packed(x, top)), "Prune walk")
        check(z.m(142, win.packed(left+107, top)), "zy climb")
        climb = self.capture(0, 12, until=lambda f: all(a[2:]==["shelf", "idle"] for a in f.actors))
        check({"climb", "corner", "walk"} <= {f.actors[1][3] for f in climb}, "zy traversal")
        check(abs(p.m(8)-x)<5 and abs(z.m(8)-left-107)<5, "completed walk")
        self.capture(0, .42)

        target = right+104
        check(p.m(142, win.packed(target, top)), "plan jump")
        plans=p.m(302)
        def raise_window(f):
            u=f*f*(3-2*f)
            check(setpos(b,None,right+round(32*u),top-round(48*u),0,0,0x15),"new trajectory")
        self.capture(1,.40,each=raise_window)
        raise_window(1.)
        right+=32
        target+=32
        jump = self.capture(1, 8, until=lambda f: f.actors[0][2:]==["shelf", "idle"]
                            and abs(f.actors[0][0]-target)<5)
        check(any(f.actors[0][3]=="jump" for f in jump), "jump witnessed")
        check(p.m(302)>plans and abs(p.m(9)+.505*p.m(7)-top+48)<3, "new route finished on shifted target")
        self.new_plans=p.m(302)-plans
        self.capture(1, .56)

        dx, dy = 48, -42
        before = p.pos()
        def shift(t):
            u = t*t*(3-2*t)
            check(setpos(b, None, right+round(u*dx), top-48+round(u*dy), 0, 0, 0x15), "move HWND")
        moving = self.capture(2, 1.65, each=shift)
        shift(1)
        self.capture(2, .46)
        check(all(f.actors[0][2]=="shelf" for f in moving), "stay on moving shelf")
        check(abs(p.pos()[0]-before[0]-dx)<5 and abs(p.pos()[1]-before[1]-dy)<5,
              "relative contact on moving window")

        note = panel("note", right+dx+200, top-48+dy-47)
        for w in (a,b):
            check(setpos(w, 1, 0, 0, 0, 0, 0x13), "place note in front of test windows")
        self.capture(3, 1.6)
        check(p.m(146)==3, "one shelf split into two")
        check(not p.m(142, win.packed(right+dx+258, top-48+dy)), "occluded goal rejected")
        close(note)
        self.capture(3, .4)
        check(p.m(146)==2, "restore occluded segment")

        for chapter, actor in ((4,0), (5,1)):
            if actor:
                show(a, 7)  # SW_SHOWMINNOACTIVE
            else:
                close(b)
            falling = self.capture(chapter, 4, until=lambda f: f.actors[actor][2]=="floor")
            check(any(f.actors[actor][2]=="air" for f in falling), "unsupported fall")
            check(p.m(146)==1-actor, "discard unavailable shelf")
            self.capture(chapter, .86)
        close(a)

        # Verify free exploration separately. No goal commands after enabling autonomy.
        panel("mountain", left, self.floor-170)
        panel("ocean", right, self.floor-164)
        check(p.m(140, os.getpid())==2, "autonomy fixtures")
        check(p.m(148, 1), "autonomy switch")
        start = time.perf_counter()
        while time.perf_counter()-start<14:
            pump()
            self.auto.append([round(time.perf_counter()-start,3), state(p), state(z)])
            if sum(any(a[3]!="idle" for a in row[1:]) for row in self.auto)>=15:
                break
            time.sleep(.08)
        print("Autonomy", self.auto[-1], flush=True)


@lru_cache(None)
def card(chapter):
    im = Image.new("RGB", VIDEO, PAPER)
    d = ImageDraw.Draw(im)
    title, desc = CHAPTERS[chapter]
    focus.text(d, (61, 61), f"{chapter+1:02d}", 28, PLUM, "latin")
    focus.text(d, (119, 60), title, 30, INK, "bold")
    focus.text(d, (1219, 60), "PRUNE    /    2.1", 20, MUTED, "latin", "rm")
    d.line((61, 104, 1219, 104), "#e6dcde", 1)
    d.line((61, 595, 1219, 595), "#dacfd2", 2)
    focus.text(d, (640, 644), desc, 24, INK, "cn", "mm")
    for i in range(len(CHAPTERS)):
        x = 469+59*i
        d.rounded_rectangle((x, 693, x+47, 697), 2, PLUM if i<=chapter else "#e5dcde")
    return im


@lru_cache(None)
def tile(name, scale):
    panel = artwork(name)
    size = tuple(round(a*scale) for a in panel.size)
    image = panel.resize(size, Image.Resampling.LANCZOS)
    shadow = Image.new("L", (size[0]+64, size[1]+64), 0)
    ImageDraw.Draw(shadow).rectangle((32, 38, 31+size[0], 37+size[1]), 43)
    return image, shadow.filter(ImageFilter.GaussianBlur(12))


def render(t, frame, scale):
    canvas = card(frame.chapter).copy()
    def project(x, y):
        return round((x-t.mid)*scale+640), round((y-t.floor)*scale+594)
    for name, xy in frame.panels.items():
        x, y = project(*xy)
        bitmap, shadow = tile(name, scale)
        canvas.paste((56, 33, 64), (x-32,y-32,x-32+shadow.width,y-32+shadow.height), shadow)
        canvas.paste(bitmap, (x,y))
    for layer in frame.scene.layers:
        x, y = project(layer.x, layer.y)
        size = tuple(max(1,round(a*scale)) for a in layer.image.size)
        pixels = layer.image.resize(size, Image.Resampling.LANCZOS)
        canvas.paste(pixels, (x,y), pixels)
    return canvas


def encode(t):
    high = min(layer.y for f in t.frames for layer in f.scene.layers)
    scale = min(1.095, 467/max(1,t.floor-high))
    submissions = {name:len({l.generation for f in t.frames for l in f.scene.layers if l.source==name})
                   for name in ("Body","Zy","Ball")}
    check(min(submissions["Body"],submissions["Zy"])>30, "live render submissions")
    OUT.mkdir(parents=True, exist_ok=True)
    choices = (
        lambda f: int(f.actors[1][3]=="corner")*100-int(abs(f.actors[1][0]-t.mid+450)),
        lambda f: -f.actors[0][1],
        lambda f: f.actors[0][0],
        lambda f: int(f.shelves==3),
        lambda f: -abs(f.actors[0][1]-(t.floor-175)),
        lambda f: int(f.actors[1][2]=="floor"),
    )
    keys = [max((i for i,f in enumerate(t.frames) if f.chapter==k),
                key=lambda i: score(t.frames[i])) for k,score in enumerate(choices)]
    sheet = Image.new("RGB", (1956,1656), "#e7dfe0")
    target = OUT/"windows.mp4"
    writer = imageio_ffmpeg.write_frames(str(target), VIDEO, fps=FPS, codec="libx264",
             pix_fmt_in="rgb24", pix_fmt_out="yuv420p", quality=None, macro_block_size=1,
             output_params=["-an", "-crf", "16", "-threads", "4", "-preset", "veryfast",
                            "-movflags", "+faststart"])
    writer.send(None)
    try:
        for i, f in enumerate(t.frames):
            canvas = render(t, f, scale)
            writer.send(canvas.tobytes())
            if i in keys:
                k = keys.index(i)
                sheet.paste(canvas.resize((960,540), Image.Resampling.LANCZOS),
                            (12+(k%2)*972, 9+(k//2)*549))
    finally:
        writer.close()
    count, duration = imageio_ffmpeg.count_frames_and_secs(str(target))
    check(count==len(t.frames) and abs(duration-count/FPS)<.1, "video duration")
    sheet.save(OUT/"windows.png")
    auto_moves = sorted({a[3] for row in t.auto for a in row[1:] if a[3]!="idle"})
    report = dict(replans=t.new_plans,fps=FPS, frames=count, seconds=duration, repeated=t.repeats, keys=keys,
                  physicalFloor=t.floor, gap=GAP, scale=scale, submissions=submissions,
                  sources="PID-scoped Prune --verify Body, Zy and Ball mappings and our own HWND artwork",
                  columns=["chapter", "panelOrigins", "revision", "shelves", "Prune", "zy"],
                  actor=["x", "y", "support", "move"],
                  chapters=CHAPTERS, samples=[f.data() for f in t.frames],
                  autoColumns=["seconds", "Prune", "zy"], autoMoves=auto_moves, autonomous=t.auto)
    (OUT/"live.json").write_text(json.dumps(report, ensure_ascii=False, indent=None), encoding="utf-8")
    print(f"Verified {count} frames at {FPS} fps, {duration:.2f}s", flush=True)


def main():
    check(win.set_dpi(-4), "per-monitor V2 DPI awareness")
    cls = WNDCLASS(proc=procedure, instance=module, name=CLASS)
    check(register(C.byref(cls)), "register panel class")
    s = Session()
    try:
        s.setup(False, limit=96)
        t = Take(s)
        t.record()
    finally:
        for w in list(panels):
            close(w)
        s.close()
    encode(t)


if __name__ == "__main__":
    main()
