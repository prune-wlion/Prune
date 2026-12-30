"""Capture the Prune --verify timer's own submitted BGRA frames.

From Prune: python tools/record_focus.py --candidates
            python tools/record_focus.py --refine 4
            python tools/record_focus.py --final [--style 5]

No desktop DC, screen capture, input hooks, global input or cursor movement.
The original transparent window surface is saved separately from all the
composites. Backgrounds, pointer annotations and captions are made locally.
"""
import argparse
import ctypes as C
from dataclasses import dataclass
from functools import lru_cache
import math
import os
from pathlib import Path
import struct
import sys
import time

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
import windows_test as win
from windows_test import W, Pet, check, packed, wait
from PIL import Image, ImageDraw, ImageFont
import numpy as np


OUT = ROOT / "verification" / "focus"
SIZE = (268, 40)
DPIS = (96, 120, 144, 192)
FOCUS, BREAK, END = 120, 122, 124
BUTTON, STOP = (222, 20), (249, 20)
FPS = 30
VIDEO = 1280, 720
BACKGROUNDS = ("light", "dark", "busy")
LABELS = ("浅色壁纸", "深色壁纸", "代码工作区")

kernel = C.WinDLL("kernel32", use_last_error=True)


def native(name, restype, *argtypes):
    fn = getattr(kernel, name)
    fn.argtypes, fn.restype = argtypes, restype
    return fn


class Region(C.Structure):
    _fields_ = [("address", C.c_void_p), ("allocation", C.c_void_p),
                ("protection", W.DWORD), ("partition", W.WORD),
                ("size", C.c_size_t), ("state", W.DWORD),
                ("protect", W.DWORD), ("type", W.DWORD)]


open_map = native("OpenFileMappingW", W.HANDLE, W.DWORD, W.BOOL, W.LPCWSTR)
view_map = native("MapViewOfFile", C.c_void_p, W.HANDLE, W.DWORD, W.DWORD, W.DWORD, C.c_size_t)
region_info = native("VirtualQuery", C.c_size_t, C.c_void_p, C.POINTER(Region), C.c_size_t)
unmap = native("UnmapViewOfFile", W.BOOL, C.c_void_p)
close_handle = native("CloseHandle", W.BOOL, W.HANDLE)
get_title = win.api("GetWindowTextW", C.c_int, W.HWND, W.LPWSTR, C.c_int)


@dataclass(frozen=True)
class Frame:
    generation: int
    left: int
    top: int
    width: int
    height: int
    data: bytes

    def image(self):
        # Preserve all per-pixel coverage, including the reveal opacity.
        return Image.frombytes("RGBa", (self.width, self.height), self.data,
                               "raw", "BGRa", 0, 1).convert("RGBA")


class Recorder:
    """Only read an existing mapping created by the PID we launched."""
    def __init__(self, pet):
        self.pet = pet
        self.addr = self.handle = self.hwnd = self.last = None

    def connect(self):
        p = self.pet
        p.ready()
        p.cmd(win.RESET)
        p.m(1)  # Isolate this instance from actual pointer activity.
        if p.m(19):
            p.cmd(win.GRAVITY)
        p.cmd(win.CENTER)
        check(p.m(49) == 1, "Missing --verify capture hook. Rebuild Prune before recording.")
        name = rf"Local\Prune.Focus.Frame.{p.proc.pid}"
        self.handle = wait(lambda: open_map(4, False, name), "read-only " + name)
        self.addr = view_map(self.handle, 4, 0, 0, 0)
        region = Region()
        check(self.addr and region_info(self.addr, C.byref(region), C.sizeof(region)),
              "Unable to map submitted frames")
        check(region.address == self.addr and region.size >= 12, "Invalid frame mapping")
        self.capacity = region.size

    def close(self):
        if self.addr:
            unmap(self.addr)
            self.addr = None
        if self.handle:
            close_handle(self.handle)
            self.handle = None

    def front(self):
        if self.hwnd and self.pet.owned(self.hwnd):
            return self.hwnd if win.visible(self.hwnd) else None

        @win.wndproc
        def visit(hwnd, _):
            if self.pet.owned(hwnd):
                cls, title = C.create_unicode_buffer(96), C.create_unicode_buffer(96)
                win.class_name(hwnd, cls, len(cls))
                if cls.value.lower() == "static":
                    get_title(hwnd, title, len(title))
                    if title.value == "Prune.Focus":
                        self.hwnd = hwnd
                        return False
            return True

        self.hwnd = None
        check(self.pet.owned(self.pet.hwnd), "Verification instance exited")
        win.enum_thread(win.owner(self.pet.hwnd, None), visit, 0)
        return self.hwnd if self.hwnd and win.visible(self.hwnd) else None

    def capture(self):
        hwnd = self.front()
        if not hwnd:
            return None
        for _ in range(10):
            gen, w, h = struct.unpack("<iii", C.string_at(self.addr, 12))
            if gen > 0 and not gen & 1 and w > 0 and h > 0:
                check(w <= 2048 and h <= 512 and 12 + w*h*4 <= self.capacity,
                      f"Invalid shared frame size {w}x{h}")
                r = W.RECT()
                check(self.pet.owned(hwnd) and win.rect(hwnd, C.byref(r)), "Lost focus window")
                if r.right-r.left == w and r.bottom-r.top == h:
                    if self.last and self.last.generation == gen:
                        data = self.last.data
                    else:
                        data = C.string_at(self.addr+12, w*h*4)
                    if C.c_int32.from_address(self.addr).value == gen:
                        self.last = Frame(gen, r.left, r.top, w, h, data)
                        return self.last
            if not win.visible(hwnd):
                return None
            time.sleep(.001)
        raise RuntimeError("No stable, even-generation frame matching the native window")

    def hover(self, pt=None):
        self.pet.m(47, packed(*(pt or (-1, -1))))

    def mouse(self, pt, down):
        hwnd = self.front()
        check(self.pet.owned(hwnd), "Focus window missing before click")
        r = W.RECT()
        check(win.rect(hwnd, C.byref(r)), "Focus client bounds unavailable")
        x, y = round(pt[0]*(r.right-r.left)/SIZE[0]), round(pt[1]*(r.bottom-r.top)/SIZE[1])
        result = C.c_size_t()
        check(self.pet.owned(hwnd) and
              win.send(hwnd, 0x201 if down else 0x202, int(down), packed(x, y),
                       0x22, 1800, C.byref(result)), "Timer button did not respond")

    def open(self, mode=FOCUS):
        self.pet.cmd(mode)
        wait(lambda: self.front() and self.pet.m(40) == 1000 and not self.pet.m(43),
             "settled focus window", 4)

    def still(self, dpi=192, style=None, seconds=None, hover=None):
        p = self.pet
        if style is not None:
            p.m(44, style)
        p.m(45, dpi)
        if seconds is not None:
            p.m(46, seconds)
        if hover is not None:
            self.hover((175,20))
            time.sleep(.08)
        self.hover(hover)
        size = tuple((n*dpi+48)//96 for n in SIZE)
        time.sleep(.24)

        def ready():
            shot = self.capture()
            if shot and (shot.width, shot.height) == size and not p.m(43):
                return shot

        shot = wait(ready, f"{dpi} DPI frame of size {size}", 3)
        if seconds is not None:
            check(p.m(30) == seconds, "Timer did not settle on requested second")
        check(shot.image().getextrema()[3][1] > 100, "Blank focus frame")
        print(f"Frame {shot.generation}   {shot.width} × {shot.height}   "
              f"{p.m(30)} s   state {p.m(31)}", flush=True)
        return shot.image()


@lru_cache(maxsize=None)
def font(size, face="cn"):
    fonts = Path(os.environ["WINDIR"]) / "Fonts"
    name = {"cn": "msyh.ttc", "bold": "msyhbd.ttc", "latin": "seguisb.ttf",
            "mono": "consola.ttf"}[face]
    return ImageFont.truetype(str(fonts / name), size)


def text(draw, xy, label, size, color, face="cn", anchor="lm"):
    draw.text(xy, label, fill=color, font=font(size, face), anchor=anchor)


def landscape(dim, night):
    """Procedural paper-cut peaks and a softly lit sky, in reproducible colours."""
    w, h = dim
    rng = np.random.default_rng(740)
    x = np.linspace(0, 1, w, dtype=np.float32)[None, :]
    y = np.linspace(0, 1, h, dtype=np.float32)[:, None]
    sky, horizon, glow = (([20, 20, 50], [62, 75, 123], [15, 64, 56]) if night else
                          ([185, 197, 241], [252, 221, 216], [28, 13, -2]))
    image = np.empty((h, w, 3), np.float32)
    image[:] = sky + (np.array(horizon)-sky)*np.minimum(1, 1.45*y[..., None])
    image += glow*np.exp(-7*((x-.80)**2+(y-.47)**2))[..., None]
    if night:
        curve = .24+.1*np.cos(x*5.4)+.055*np.sin(x*10)
        image += [6, 40, 36]*np.exp(-((y-curve)/.17)**2)[..., None]
    image += rng.normal(0, .62, (h, w, 1))
    result = Image.fromarray(np.clip(image, 0, 255).astype(np.uint8))
    art = ImageDraw.Draw(result, "RGBA")
    if night:
        for _ in range(round(w*h/1600)):
            px, py = rng.integers(w), rng.integers(max(1, int(.6*h)))
            r = rng.choice([.65, .65, 1.1, 1.35])
            art.ellipse((px-r, py-r, px+r, py+r), fill=(250, 253, 255, int(rng.integers(45, 218))))
    sun_x, sun_y, radius = .810*w, .30*h, .086*h
    for i in range(15, 0, -1):
        r = radius*(1+i/10)
        art.ellipse((sun_x-r, sun_y-r, sun_x+r, sun_y+r), (250, 249, 230, 4))
    art.ellipse((sun_x-radius, sun_y-radius, sun_x+radius, sun_y+radius),
                (222, 240, 244, 220) if night else (255, 248, 220, 235))
    shades = ([(58, 67, 113), (45, 51, 92), (31, 36, 70), (20, 24, 49)] if night else
              [(222, 198, 222), (194, 179, 218), (157, 152, 199), (112, 114, 161)])
    for i, tone in enumerate(shades):
        edge = .56+.112*i+.104*np.sin(7*x+2.3*i)+.035*np.sin(17*x+.7*i)
        for n, strength in ((11,.045), (32,.015), (108,.006)):
            edge += strength*np.interp(x, np.linspace(0,1,n), rng.normal(size=n))
        edge = np.clip(edge[0], .24, 1)
        vertices = [(0, h)] + [(j, round(v*h)) for j, v in enumerate(edge)] + [(w,h)]
        art.polygon(vertices, fill=tone)
        if i == 3:
            for px in range(1, w, 3):
                tall = h*(.025+.059*rng.random())*(.4+.7*abs(px/w-.55))
                base = edge[px]*h+2
                art.polygon([(px,base-tall),(px-tall*.19,base),(px+tall*.19,base)], fill=tone)
    return result


def workspace(dim):
    """All text and syntax colours are fictional local artwork."""
    w, h = dim
    im = Image.new("RGB", dim, "#202233")
    draw = ImageDraw.Draw(im)
    unit = max(12, round(w/49))
    gutter = round(w*.21)
    draw.rectangle((0, 0, gutter, h), fill="#191a29")
    draw.rectangle((0, 0, w, unit*1.8), fill="#292c40")
    for i, title in enumerate(("EXPLORER", "sky.ts", "weather.ts", "theme.css")):
        text(draw, (i*gutter+unit, unit*.87), title, unit-1, "#b0b9df", "mono")
    draw.rectangle((gutter, 0, 2*gutter, 2), fill="#a999fc")
    files = ("⌄  scenes", "   sky.ts", "   weather.ts", "   light.ts", "   theme.css", "⌄  icons",
             "   dawn.svg", "   dusk.svg", "   moon.svg", "⌄  shaders", "   water.frag", "   sun.vert")
    for i, label in enumerate(files):
        cy = unit*(2.7+i*1.52)
        if i == 1:
            draw.rectangle((0,cy-unit*.75,gutter,cy+unit*.75),fill="#363858")
        text(draw, (unit*.65,cy), label, unit-1, "#abb1d0", "mono")
    lines = (
        "export function daybreak ( sky : Sky ) {",
        "  const tone = sky . sunrise ( dawn )",
        "  const light = gradient ( rose , mist )",
        "  if ( sky . hasClouds ) {",
        "    sky . blend ( light , 0.35 )",
        "  }",
        "  return sky . render ( tone )", "}", "",
        "export function stars ( count : number ) {",
        "  const layers = canvas . layers", "  for ( const i of range ( count ) ) {",
        "    layers . add ( star ( i ) )", "  }", "  return layers", "}")
    ink = ("#b49af6", "#a3caef", "#e0e4f8", "#98d9ca", "#e3b8a4")
    for i, line in enumerate(lines):
        cy = unit*(2.69+i*1.53)
        text(draw, (gutter+2.1*unit,cy), str(i+1), unit, "#777e99","mono","rm")
        for j in range(4):
            xx = int(gutter+unit*(3.1+2.4*j))
            if line.startswith("  "*(j+1)):
                draw.line((xx, cy-.8*unit, xx, cy+.8*unit),fill="#35374b")
        xx = gutter+3.1*unit
        for j, token in enumerate(line.split(" ")):
            text(draw, (xx,cy), token, unit, ink[(j+i)%len(ink)],"mono")
            xx += font(unit,"mono").getlength(token+" ")
    return im


@lru_cache(maxsize=16)
def background(kind, dim):
    if kind == "busy":
        return workspace(dim)
    return landscape(dim, kind=="dark")


def composite(panel, kind, dim=(730, 220)):
    dest = background(kind, dim).copy()
    x, y = (dim[0]-panel.width)//2, (dim[1]-panel.height)//2
    # The extra transparent area at the trailing edge holds hover controls.
    # Centre the visible ink in the comparison tiles, retaining exact raw data.
    bounds = panel.getbbox()
    if bounds:
        x = (dim[0]-bounds[0]-bounds[2])//2
    check(y >= 0, "Panel taller than composite")
    dest.paste(panel,(x,y),panel)
    return dest


def store(group, key, panel):
    folder = OUT / group
    raw = OUT / "raw" / group
    for path in (folder, raw):
        path.mkdir(parents=True, exist_ok=True)
    panel.save(raw / f"{key}.png")
    for kind in BACKGROUNDS:
        composite(panel, kind).save(folder / f"{key}-{kind}.png")


def board(group, title, rows):
    dpi = group == "dpi"
    columns = 2 if dpi else 3
    cw, ch, gutter = 614, 170, 14
    x0, y0 = (202 if dpi or group=="candidates" else 156), 160
    size = x0 + columns*(cw+gutter)+26, y0+len(rows)*(ch+gutter)+62
    result = Image.new("RGB", size, "#f6f4f8")
    d = ImageDraw.Draw(result)
    d.rounded_rectangle((42,39,53,76), radius=5, fill="#824487")
    text(d,(74,56),title,32,"#322039","bold")
    text(d,(size[0]-44,55),"Prune    /    Focus",23,"#795b81","latin","rm")
    d.line((40,99,size[0]-40,99),fill="#ddd5e1")
    for i, label in enumerate(LABELS[:columns]):
        text(d,(x0+i*(cw+gutter)+cw//2,129),label,19,"#65536c","cn","mm")
    mask = Image.new("L",(cw,ch),0)
    ImageDraw.Draw(mask).rounded_rectangle((0,0,cw-1,ch-1),radius=15,fill=255)
    for i,(label,caption,panel) in enumerate(rows):
        y = y0+i*(ch+gutter)
        text(d,(42,y+ch/2-14),label,23,"#482a51","bold")
        text(d,(42,y+ch/2+20),caption,16,"#76647e","latin")
        for j, kind in enumerate(BACKGROUNDS[:columns]):
            tile = composite(panel,kind,(cw,ch))
            result.paste(tile,(x0+j*(cw+gutter),y),mask)
    size_label = "实际输出像素" if dpi else "192 DPI   ·   200% 缩放   ·   536 × 80 px"
    text(d,(42,size[1]-35),"独立测试窗口原帧   /   背景为本地绘制",17,"#76647e")
    text(d,(size[0]-42,size[1]-35),size_label,17,"#76647e","cn","rm")
    result.save(OUT/f"{group}.png")


def variations(rec, styles, group):
    rec.pet.m(45, 192)
    rec.open()
    for n in styles:
        panel = rec.still(style=n, seconds=754)
        store(group, f"style-{n}", panel)
    rec.pet.cmd(END)
    options = {"candidates":range(4),"refine":range(4,7),"minimal":range(7,10)}[group]
    rows = []
    for n in options:
        file = OUT / "raw" / group / f"style-{n}.png"
        if file.exists():
            with Image.open(file) as source:
                names = ("A  暮色仪表","B  分刻","C  叶序","D  潮汐","第一轮","第二轮","第三轮")
                if group=="minimal":
                    rows.append((names[n-3],("01","02","03")[n-7],source.convert("RGBA")))
                else:
                    rows.append((names[n],f"STYLE 0{n}" if n<4 else "D  /  TIDE",source.convert("RGBA")))
    board(group,{"candidates":"专注条  ·  四种方向","refine":"专注条  ·  潮汐精修","minimal":"专注条  ·  简约版迭代"}[group],rows)


def final_stills(rec):
    p = rec.pet
    rec.open()
    sizes = []
    for dpi in DPIS:
        panel = rec.still(dpi, seconds=754)
        store("final",f"dpi-{dpi}",panel)
        sizes.append((f"{dpi*100//96}%",f"{dpi} DPI   {panel.width} × {panel.height}",panel))
    board("dpi","专注条  ·  显示缩放",sizes)
    rows = []

    def add(key, label, panel):
        store("final",key,panel)
        rows.append((label,key.upper(),panel))

    panel = sizes[-1][-1]
    add("focus","专注中",panel)
    for kind in BACKGROUNDS:
        composite(panel,kind).save(OUT/"final"/f"{kind}.png")
    add("hover","悬停",rec.still(hover=BUTTON))
    rec.mouse(BUTTON,True)
    rec.mouse(BUTTON,False)
    wait(lambda: p.m(31)==2, "real pause button")
    add("paused","已暂停",rec.still())
    store("final","resume-hover",rec.still(hover=BUTTON))
    rec.mouse(BUTTON,True)
    rec.mouse(BUTTON,False)
    wait(lambda: p.m(31)==1,"real resume button")
    store("final","end-hover",rec.still(hover=STOP))
    rec.mouse(STOP,True)
    rec.mouse(STOP,False)
    wait(lambda: p.m(31)==0 and not rec.front(), "real stop button and close transition")
    rec.hover()
    rec.open(BREAK)
    add("rest","休息中",rec.still(seconds=132))
    p.m(46,1)
    wait(lambda: p.m(31)==3, "rest reaches zero", 4)
    add("complete","已完成",rec.still())
    board("final","专注条  ·  运行状态",rows)
    p.cmd(END)
    wait(lambda: not rec.front(), "hide after collecting states", 16)


@dataclass
class Sample:
    shot: Frame | None
    pointer: tuple | None
    title: str
    chapter: int
    pressed: bool = False
    note: str = ""


def move_pointer(t, waypoints):
    if t < waypoints[0][0] or t > waypoints[-1][0]:
        return None
    for (a,x,y),(b,n,m) in zip(waypoints, waypoints[1:]):
        if t <= b:
            f = (t-a)/(b-a)
            f = f*f*(3-2*f)
            return x+(n-x)*f,y+(m-y)*f


def record(rec):
    """Sample the original transient windows before doing expensive encoding."""
    p = rec.pet
    p.m(45,192)
    rec.hover()
    samples = []
    # All mouse actions are scoped to the PID-owned .Focus HWND. Move only
    # the timer's simulated hover, never the physical system pointer.
    path = [(1.10,157,72),(1.56,172,20),(1.98,*BUTTON),(2.64,*BUTTON),(3.16,193,57),
            (3.65,174,57),(4.01,174,20),(4.39,*BUTTON),(4.95,*BUTTON),(5.36,175,55),
            (5.43,175,55),(5.78,175,20),(6.22,*STOP),(6.96,*STOP),(7.42,272,61)]
    events = [
        (.30,lambda:p.cmd(FOCUS)),(1.02,lambda:p.m(46,754)),
        (2.28,lambda:rec.mouse(BUTTON,True)), (2.41,lambda:rec.mouse(BUTTON,False)),
        (4.65,lambda:rec.mouse(BUTTON,True)), (4.78,lambda:rec.mouse(BUTTON,False)),
        (6.67,lambda:rec.mouse(STOP,True)), (6.80,lambda:rec.mouse(STOP,False)),
        (7.99,lambda:p.cmd(BREAK)), (10.41,lambda:p.m(46,2))]
    captions = [
        (0,1,"开始 25 分钟专注"),(1.02,1,"跳时至剩余 12 分 34 秒"),(1.87,1,"悬停查看暂停按钮"),
        (2.41,1,"暂停倒计时"),(4.33,1,"继续专注"),(5.88,1,"提前结束本轮"),
        (7.63,2,"开始 5 分钟休息"),(10.22,2,"跳时至最后 2 秒")]
    start = time.perf_counter()
    anchor = complete = closed = paused = None
    hover = None
    while len(samples) < 36*FPS:
        t = len(samples)/FPS
        delay = start+t-time.perf_counter()
        if delay > 0:
            time.sleep(delay)
        point = move_pointer(t, path)
        logical = tuple(round(n) for n in point) if point else None
        if logical and not (0<=logical[0]<268 and 0<=logical[1]<40):
            logical = None
        if logical != hover:
            rec.hover(logical)
            hover = logical
        while events and events[0][0] <= t:
            events.pop(0)[1]()
        state = p.m(31)
        if .90<t<2.25:
            check(state==1, "Focus timer not running")
        if 2.65<t<4.63:
            check(state==2, "Pause button failed")
            if paused is None:
                paused = p.m(30)
            check(p.m(30)==paused, "Clock advanced while paused")
        if 5.02<t<6.66:
            check(state==1, "Resume button failed")
        if 6.38<t<6.62:
            check(p.m(30)<paused, "Countdown did not resume")
        if 7.40<t<7.90:
            check(state==0 and not rec.front(), "End button failed")
        if 8.67<t<10.30:
            check(state==1 and 295<=p.m(30)<=300, "Rest timer did not start at 5 minutes")
        if t>10.40 and complete is None and state==3:
            complete = len(samples)
        shot = rec.capture()
        if 1<t<1.1 and shot:
            anchor=shot
        if complete is not None and closed is None and state==0 and not shot:
            closed = len(samples)
        _,chapter,label = next(item for item in reversed(captions) if item[0]<=t)
        if complete is not None:
            label = "休息完成" if closed is None else "计时窗自动收起"
        down = any(a<=t<b for a,b in ((2.28,2.41),(4.65,4.78),(6.67,6.80)))
        samples.append(Sample(shot,point,label,chapter,down))
        if closed is not None and len(samples)-closed > .58*FPS:
            break
    check(anchor and (anchor.width,anchor.height)==(536,80), "No stable 200% video anchor")
    check(complete is not None and closed is not None, "Automatic completion/close missing")
    observed = len({s.shot.generation for s in samples if s.shot})
    check(observed>12, "No real frame progression")
    elapsed = time.perf_counter()-start
    print(f"Recorded {observed} distinct generations over {elapsed:.2f} seconds",flush=True)
    return anchor,samples


@lru_cache(maxsize=2)
def arrow(pressed):
    s = 4
    pointer = Image.new("RGBA",(42*s,54*s))
    d = ImageDraw.Draw(pointer)
    pts = [(5,4),(5,40),(14,31),(21,47),(28,44),(21,28),(34,28)]
    d.polygon([(x*s+3,y*s+8) for x,y in pts],fill=(40,20,65,80))
    pts = [(x*s,y*s) for x,y in pts]
    d.polygon(pts,fill="#e2c5ff" if pressed else "white")
    d.line(pts+[pts[0]],fill="#35213d",width=2*s,joint="curve")
    return pointer.resize((42,54),Image.Resampling.LANCZOS)


@lru_cache(maxsize=18)
def plate(chapter,label,note):
    dark = chapter==2
    image = background("dark" if dark else "light",VIDEO).copy()
    d = ImageDraw.Draw(image,"RGBA")
    ink = "#eeebff" if dark else "#443054"
    badge = "02     /     休息" if dark else "01     /     专注"
    text(d,(70,69),"Prune   ·   Focus",25,ink,"latin")
    text(d,(VIDEO[0]-70,69),badge,21,ink,"bold","rm")
    x,y = VIDEO[0]//2,VIDEO[1]-105
    box = round(d.textlength(label,font=font(27,"bold"))/2)+35
    d.rounded_rectangle((x-box,y-33,x+box,y+33),radius=33,fill=(33,24,55,197))
    text(d,(x,y-2),label,27,"#ffffff","bold","mm")
    if note:
        text(d,(x,y+61),note,18,"#fcf7ff","cn","mm")
    return image


def video_frame(anchor, sample):
    image = plate(sample.chapter,sample.title,sample.note).copy()
    factor = 1.5
    origin = ((VIDEO[0]-anchor.width*factor)/2,(VIDEO[1]-anchor.height*factor)/2-18)
    snap = sample.shot
    if snap:
        loc = (round(origin[0]+(snap.left-anchor.left)*factor),
               round(origin[1]+(snap.top-anchor.top)*factor))
        size = round(snap.width*factor),round(snap.height*factor)
        fg = snap.image().resize(size,Image.Resampling.LANCZOS)
        image.paste(fg,loc,fg)
    if sample.pointer:
        x,y = (round(origin[i]+sample.pointer[i]*factor*anchor.width/SIZE[0]) for i in (0,1))
        if sample.pressed:
            ImageDraw.Draw(image,"RGBA").ellipse((x-25,y-25,x+25,y+25),
                outline=(132,63,153,185),width=3,fill=(224,170,255,46))
        cursor=arrow(sample.pressed)
        image.paste(cursor,(x-5,y-4),cursor)
    return image


def video(anchor,samples):
    import imageio_ffmpeg
    path = OUT / "focus.mp4"
    writer = imageio_ffmpeg.write_frames(str(path),VIDEO,fps=FPS,codec="libx264",quality=None,
        pix_fmt_in="rgb24",pix_fmt_out="yuv420p",macro_block_size=1,
        output_params=["-an","-crf","15","-threads","4","-movflags","+faststart"])
    writer.send(None)
    try:
        for sample in samples:
            writer.send(video_frame(anchor,sample).tobytes())
    finally:
        writer.close()
    frames, seconds = imageio_ffmpeg.count_frames_and_secs(str(path))
    check(frames==len(samples) and abs(seconds-frames/FPS)<.1,"MP4 frame count or duration mismatch")
    print(f"{path}   {frames} frames   {seconds:.2f}s   {FPS} fps   no audio")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument("--candidates",action="store_true")
    modes.add_argument("--refine",type=int,nargs="+",choices=range(4,10),metavar="N")
    modes.add_argument("--final",action="store_true")
    parser.add_argument("--style",type=int,choices=range(10),help="override --final style")
    args = parser.parse_args()
    if args.style is not None and not args.final:
        parser.error("--style requires --final")
    check(win.set_dpi(-4),"Could not enable per-monitor DPI for recorder")
    p = Pet()
    rec = Recorder(p)
    try:
        rec.connect()
        if args.candidates:
            variations(rec,range(4),"candidates")
        elif args.refine:
            variations(rec,args.refine,"minimal" if args.refine[0]>=7 else "refine")
        else:
            if args.style is not None:
                p.m(44,args.style)
            final_stills(rec)
            recording = record(rec)
    finally:
        rec.close()
        p.close()
    if args.final:
        video(*recording)
    print("Saved",OUT)


if __name__ == "__main__":
    main()
