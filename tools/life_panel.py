"""Prune 1.8 observer. Run python -B tools/life_panel.py [--seed 42] [--live].

Simulation uses a headless child. The optional read-only view attaches only
to this project's existing --verify window.
"""
import argparse
from collections import deque
import ctypes as C
from ctypes import wintypes as W
import json
import os
from pathlib import Path
from queue import Empty, Queue
import re
import struct
import subprocess
import threading
import tkinter as tk
from tkinter import filedialog, font, ttk

HOME = Path(__file__).resolve().parents[1]
EXE = HOME / ("build" if os.environ.get("PRUNE_TEST_BUILD") == "1" else "dist") / "Prune.exe"
VERSION = "Prune.LittleLives.1"
NAMES = ("Prune", "zy")
NEEDS = ("精力", "情绪", "好奇", "玩耍", "社交", "安静")
TRAITS = ("活跃", "耐心", "好奇", "亲近", "调皮")
BOND = ("亲密", "信任", "默契", "摩擦")
EVENTS = dict(key="键鼠活动", click="轻点", drag="拖动", pointer="发现指针", focus="开始专注", finish="专注完成",
              unFocus="取消专注", sleep="入睡", wake="醒来", hide="隐藏 zy", show="显示 zy",
              lose="下次接球失手", startle="受惊", orbOff="关闭绿球", orbOn="开启绿球",
              interrupt="外部中断", close="移至近处", far="拉开距离", night="夜间", day="白天",
              invite="邀请玩耍", borrow="借用绿球", use="探索物品", share="分享道具", help="请求帮助",
              tease="恶作剧", sorry="道歉", comfort="安慰", greet="会合问好",
              rhythm="邀请合奏", rest="邀请合睡")


def validate(command):
    """Replay accepts only this command grammar, with no embedded newlines."""
    if isinstance(command, str) and len(command) < 96 and re.fullmatch(r"[a-zA-Z0-9. ]+", command):
        def number(v):
            return re.fullmatch(r"[0-9]+(?:\.[0-9]+)?", v)
        match command.split(" "):
            case ["reset", s] if s.isdigit() and 1 <= int(s) <= 0xffffffff:
                return
            case ["tick", v] if number(v) and 0 < float(v) <= 60:
                return
            case ["set", "0" | "1", i, v] if i in list("012345") and number(v) and 0 <= float(v) <= 1:
                return
            case ["event", name, "0" | "1"] if name in EVENTS:
                return
    raise ValueError("无效的实验命令或参数")


def decode(line):
    data = json.loads(line)
    if not isinstance(data, dict) or data.get("error"):
        raise ValueError(str(data.get("error")) if isinstance(data, dict) else "无法读取状态")
    if len(data.get("actors", [])) != 2 or len(data.get("bond", [])) != 4:
        raise ValueError("当前程序不支持此面板，请使用 Prune 1.8")
    return data


class Lab:
    def __init__(self, program=None):
        self.proc = subprocess.Popen(program or [str(EXE), "--life-lab"], cwd=HOME,
                                     stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     creationflags=subprocess.CREATE_NO_WINDOW)
        self.out = Queue()
        self.reader = threading.Thread(target=self._read, daemon=True)
        self.reader.start()

    def _read(self):
        for line in self.proc.stdout:
            self.out.put(line)
        self.out.put(None)

    def request(self, command):
        validate(command)
        self.proc.stdin.write((command+"\n").encode("ascii"))
        self.proc.stdin.flush()
        try:
            line = self.out.get(timeout=3)
        except Empty:
            self.close()
            raise RuntimeError("实验进程未响应，请重置") from None
        if line is None:
            raise RuntimeError("实验进程已退出，请重置")
        return decode(line)

    def close(self):
        try:
            self.proc.stdin.close()
        except OSError:
            pass
        try:
            self.proc.wait(timeout=1)
        except subprocess.TimeoutExpired:
            self.proc.terminate()  # Only the owned, headless subprocess.
            self.proc.wait(timeout=2)
        self.reader.join(timeout=1)
        self.proc.stdout.close()


def native(library, name, result, *args):
    fn = getattr(library, name)
    fn.restype, fn.argtypes = result, args
    return fn


user, kernel = C.WinDLL("user32"), C.WinDLL("kernel32")
find = native(user, "FindWindowW", W.HWND, W.LPCWSTR, W.LPCWSTR)
owner = native(user, "GetWindowThreadProcessId", W.DWORD, W.HWND, C.POINTER(W.DWORD))
send = native(user, "SendMessageTimeoutW", C.c_ssize_t, W.HWND, W.UINT, W.WPARAM, W.LPARAM,
              W.UINT, W.UINT, C.POINTER(C.c_size_t))
open_proc = native(kernel, "OpenProcess", W.HANDLE, W.DWORD, W.BOOL, W.DWORD)
path_query = native(kernel, "QueryFullProcessImageNameW", W.BOOL, W.HANDLE, W.DWORD,
                    W.LPWSTR, C.POINTER(W.DWORD))
open_map = native(kernel, "OpenFileMappingW", W.HANDLE, W.DWORD, W.BOOL, W.LPCWSTR)
view = native(kernel, "MapViewOfFile", C.c_void_p, W.HANDLE, W.DWORD, W.DWORD, W.DWORD, C.c_size_t)
unmap = native(kernel, "UnmapViewOfFile", W.BOOL, C.c_void_p)
release = native(kernel, "CloseHandle", W.BOOL, W.HANDLE)


def snapshot(addr, previous):
    """Double read of the producer's sequence lock, FILE_MAP_READ only."""
    gen, size = struct.unpack("<II", C.string_at(addr, 8))
    if not gen or gen & 1 or gen == previous or not size:
        return previous, None
    if size > 65536-8:
        raise ValueError("实机状态超出共享页范围")
    line = C.string_at(addr+8, size)
    if gen != C.c_uint32.from_address(addr).value:
        return previous, None
    return gen, decode(line)


class Live:
    def __init__(self):
        self.hwnd = find("Prune.Pet.1", "Prune [test]")
        self.pid = self._owner()
        self.gen, self.addr, self.attached = 0, None, False
        if not self.pid:
            raise RuntimeError("请先运行 Prune.exe --verify-life")
        proc = open_proc(0x1000, False, self.pid)
        try:
            name, n = C.create_unicode_buffer(32768), W.DWORD(32768)
            if not proc or not path_query(proc, 0, name, C.byref(n)) or Path(name.value).resolve() not in (
                    HOME/"build"/"Prune.exe", HOME/"dist"/"Prune.exe"):
                raise RuntimeError("验证进程来自其他目录")
        finally:
            if proc:
                release(proc)
        try:
            self.attached = self._subscribe(1)
            if not self.attached:
                raise RuntimeError("验证窗口没有开放生命监视接口")
            handle = open_map(4, False, rf"Local\Prune.Life.Frame.{self.pid}")
            if handle:
                self.addr = view(handle, 4, 0, 0, 65536)
                release(handle)
            if not self.addr:
                raise RuntimeError("无法读取实机状态页")
        except Exception:
            self.close()
            raise

    def _owner(self):
        pid = W.DWORD()
        if self.hwnd:
            owner(self.hwnd, C.byref(pid))
        return pid.value

    def _subscribe(self, flag):
        value = C.c_size_t()
        return (self.pid == self._owner() and
                send(self.hwnd, 0x8051, 120, flag, 0x22, 750, C.byref(value)) and value.value)

    def read(self):
        if self.pid != self._owner():
            raise RuntimeError("验证窗口已关闭")
        self.gen, frame = snapshot(self.addr, self.gen)
        return frame

    def close(self):
        if self.addr:
            unmap(self.addr)
            self.addr = None
        if self.attached:
            self._subscribe(0)
            self.attached = False


class History:
    def __init__(self):
        self.rows = deque(maxlen=2048)
        self.last = []

    def update(self, lines):
        # The producer sends a rolling suffix. Keep genuine repeated entries.
        n = min(len(lines), len(self.last))
        while n and self.last[-n:] != lines[:n]:
            n -= 1
        self.rows.extend(lines[n:])
        self.last = list(lines)


class Session:
    def __init__(self, lab):
        self.lab = lab
        self.commands = []
        self.state = None
        self.history = History()
        self.stop_replay()

    def stop_replay(self):
        self.replay = self.expected = self.verified = None

    def perform(self, command):
        state = self.lab.request(command)
        if command.startswith("reset "):
            self.history = History()
            self.commands.clear()
            self.baseline = list(state["bond"])
        self.history.update(state["trace"])
        self.commands.append(command)
        self.state = state
        return state

    def save(self, path):
        data = dict(format=VERSION, commands=self.commands, final=self.state, trace=list(self.history.rows))
        Path(path).write_text(json.dumps(data, ensure_ascii=False, indent=1), encoding="utf-8")

    def load(self, path):
        if Path(path).stat().st_size > 48*1024*1024:
            raise ValueError("回放文件超过 48 MB")
        doc = json.loads(Path(path).read_text(encoding="utf-8-sig"))
        if not isinstance(doc, dict) or doc.get("format") != VERSION:
            raise ValueError("需要 Prune 1.8 回放文件")
        commands = doc.get("commands")
        if not isinstance(commands, list) or not commands or not isinstance(doc.get("final"), dict):
            raise ValueError("回放缺少命令或终点")
        for index, command in enumerate(commands):
            validate(command)
            if (index == 0) != command.startswith("reset "):
                raise ValueError("回放必须从唯一的种子重置开始")
        self.perform(commands[0])
        self.replay = commands
        self.expected = doc["final"]
        self.verified = None
        self.advance(0)

    def advance(self, count):
        if self.replay is None:
            return
        end = min(len(self.commands)+count, len(self.replay))
        for i in range(len(self.commands), end):
            self.perform(self.replay[i])
        if end == len(self.replay):
            self.verified = self.state == self.expected
            self.replay = self.expected = None


# A fixed logical layout, scaled once to fit the monitor's available work area.
BG, WHITE, FG, SUB, RULE = "#f5f3f5", "#ffffff", "#312638", "#6e6478", "#ece8ef"
PLUM, ROSE = "#80588d", "#c35c70"
FAMILY = "Microsoft YaHei UI"
WIDTH, HEIGHT = 1152, 810
TABS = ("决策追踪", "Prune 的记忆", "zy 的记忆", "评分与详情")
RATE = (1, 4, 12, 60, 240)


def elapsed(v):
    tick = int(v*10)
    return f"{tick//36000:02}:{tick//600%60:02}:{tick//10%60:02}.{tick%10}"


class Dashboard(tk.Canvas):
    """Static labels and shapes survive every refresh to avoid visible flashes."""
    def __init__(self, parent, scale):
        self.scale = scale
        super().__init__(parent, bg=BG, width=self.px(WIDTH), height=self.px(HEIGHT),
                         bd=0, highlightthickness=0)
        self.pack()
        self.nodes, self.old = {}, {}
        self.create_rectangle(0, 0, self.px(WIDTH+1), self.px(68), fill=FG, outline="")
        self.create_rectangle(0, self.px(68), self.px(WIDTH+1), self.px(127), fill=WHITE, outline="")
        for x, y, r, color in ((31, 35, 12, "#bb95c8"), (47, 35, 9, "#ffbab3"), (44, 21, 3, "#d9e493")):
            self.create_oval(*self.box(x-r, y-r, x+r, y+r), fill=color, outline="")
        self.txt(70, 34, "小小生命", 21, WHITE, True)
        self.txt(178, 36, "Prune 1.8    /    行为观察", 13, "#e0d5e6")
        self.field("time", 436, 33, 20, WHITE, True)
        self.field("world", 590, 35, 13, "#eedfed")
        self.field("seed_tag", 21, 97, 13, SUB)
        self.txt(221, 97, "速度")
        self.field("mode", 548, 97, 13, SUB, limit=291)
        for who, left in enumerate((20, 398)):
            self.actor(who, left)
        self.card(776, 144, 356, 225)
        self.txt(793, 167, "关系与资源", 15, FG, True)
        self.txt(1113, 167, "数值与本轮变化", 12, SUB, anchor="e")
        for i, label in enumerate(BOND):
            self.meter(f"b{i}", 794+166*(i%2), 198+(i//2)*27, label, ROSE if i==3 else PLUM, True)
        self.line(793, 247, 1114)
        for i, (key, caption) in enumerate(zip(("message", "object", "lock", "interrupt"),
                                               ("消息", "道具", "占用", "中断"))):
            self.txt(793, 267+i*26, caption)
            self.field(key, 846, 267+i*26, 13, FG, limit=267)
        self.card(776, 382, 356, 174)
        self.txt(793, 406, "设置情境", 15, FG, True)
        self.txt(793, 449, "需求")
        self.txt(966, 449, "%", 12)
        self.txt(793, 490, "事件")
        self.field("notice", 793, 531, 12, SUB, limit=320)
        self.card(20, 572, 1112, 218)
        self.field("tabs", 1111, 598, 12, SUB, anchor="e")
        self.line(39, 619, 1113)

    def px(self, n):
        return round(n*self.scale)

    def box(self, *v):
        return [self.px(i) for i in v]

    def card(self, x, y, w, h):
        r = 15
        self.create_polygon(*self.box(x+r, y, x+w-r, y, x+w, y, x+w, y+r, x+w, y+h-r,
                            x+w, y+h, x+w-r, y+h, x+r, y+h, x, y+h, x, y+h-r, x, y+r, x, y),
                            fill=WHITE, outline="", smooth=True)

    def line(self, left, y, right):
        self.create_line(*self.box(left, y, right, y), fill=RULE, width=self.px(1))

    def font(self, size, bold=False):
        return (FAMILY, -self.px(size), "bold" if bold else "normal")

    def txt(self, x, y, text, size=13, ink=SUB, bold=False, anchor="w"):
        return self.create_text(*self.box(x, y), text=text, fill=ink, font=self.font(size, bold), anchor=anchor)

    def field(self, key, x, y, size=13, ink=FG, bold=False, anchor="w", limit=None):
        self.nodes[key] = self.txt(x, y, "", size, ink, bold, anchor), limit

    def set_text(self, key, value):
        value = str(value or "—").replace("\n", " ")
        if self.old.get(key) == value:
            return
        self.old[key] = value
        node, limit = self.nodes[key]
        self.itemconfigure(node, text=value)
        if not limit:
            return
        def fits():
            rect = self.bbox(node)
            return not rect or rect[2]-rect[0] <= self.px(limit)
        if not fits():
            lo, hi = 0, len(value)
            while hi-lo>1:
                mid = (lo+hi)//2
                self.itemconfigure(node, text=value[:mid]+"…")
                if fits():
                    lo = mid
                else:
                    hi = mid
            self.itemconfigure(node, text=value[:lo]+"…")

    def meter(self, key, x, y, label, accent, compare=False):
        self.txt(x, y, label, 12)
        self.field(key, x+(114 if compare else 145), y, 12, FG, True, anchor="e")
        if compare:
            self.field(key+"delta", x+149, y, 12, SUB, anchor="e")
        length = 42 if compare else 67
        line = self.box(x+39, y, x+39+length, y)
        self.create_line(*line, width=self.px(5), fill=RULE, capstyle="round")
        bar = self.create_line(*line, width=self.px(5), fill=accent, capstyle="round")
        self.nodes[key+"bar"] = (bar, x+39, y, length)

    def fill_meter(self, key, v):
        percent = round(max(0, min(1, v))*100)
        if str(percent) == self.old.get(key):
            return
        self.set_text(key, str(percent))
        bar, x, y, length = self.nodes[key+"bar"]
        self.coords(bar, *self.box(x, y, x+length*percent/100, y))
        self.itemconfigure(bar, state="normal" if percent else "hidden")

    def actor(self, who, left):
        x, edge, key = left+18, left+347, str(who)
        ink = ROSE if who else PLUM
        self.card(left, 144, 365, 412)
        self.txt(x, 169, NAMES[who], 17, ink, True)
        self.field(key+"intent", edge, 169, 12, SUB, anchor="e", limit=239)
        self.field(key+"action", x, 205, 19, FG, True, limit=242)
        self.field(key+"stage", edge, 206, 13, ink, True, anchor="e", limit=80)
        self.field(key+"goal", x, 233, 13, FG, limit=328)
        self.field(key+"reason", x, 255, 12, SUB, limit=328)
        self.line(x, 276, edge)
        for i, label in enumerate(NEEDS):
            self.meter(f"{key}n{i}", x+182*(i%2), 298+25*(i//2), label, ink)
        self.field(key+"traits", x, 378, 12, SUB, limit=330)
        self.line(x, 400, edge)
        self.txt(x, 422, "最近候选行为", 13, FG, True)
        self.txt(edge, 422, "效用", 12, SUB, anchor="e")
        for row in range(4):
            self.field(f"{key}a{row}", x, 448+25*row, 13, FG, limit=260)
            self.field(f"{key}s{row}", edge, 448+25*row, 13, ink, True, anchor="e")

    def render(self, state, baseline):
        self.set_text("time", elapsed(state["time"]))
        self.set_text("world", f"{int(state['hour']):02} 时   ·   " + ("专注中" if state["focus"] else "日常"))
        for i, v in enumerate(state["bond"]):
            self.fill_meter(f"b{i}", v)
            delta = round(v*100)-round(baseline[i]*100)
            self.set_text(f"b{i}delta", f"{delta:+d}" if delta else "±0")
        for k in ("message", "lock", "interrupt"):
            self.set_text(k, state[k])
        self.set_text("object", "   ·   ".join(str(state[k]) for k in ("item", "owner") if state[k]))
        for index, actor in enumerate(state["actors"]):
            key = str(index)
            for name in ("intent", "action", "goal", "reason", "stage"):
                self.set_text(key+name, actor[name])
            for i, v in enumerate(actor["needs"]):
                self.fill_meter(f"{key}n{i}", v)
            traits = (f"{s} {v*100:.0f}" for s, v in zip(TRAITS, actor["traits"]))
            self.set_text(key+"traits", "性格    "+"   ".join(traits))
            ranked = sorted(actor["scores"], key=lambda pair: -pair[1])
            for i in range(4):
                name, score = ranked[i] if i < len(ranked) else (" " if i else "等待自主决策", None)
                self.set_text(f"{key}a{i}", name)
                self.set_text(f"{key}s{i}", " " if score is None else f"{score:.3f}")


def details(state):
    for person in state["actors"]:
        yield f"{person['name']}    {person['action']}   ·   {person['stage']}    {person['intent']}"
        yield f"目标   {person['goal']}     原因   {person['reason']}"
        yield "性格   "+"    ".join(f"{k} {v:.3f}" for k, v in zip(TRAITS, person["traits"]))
        yield "需求   "+"    ".join(f"{k} {v:.3f}" for k, v in zip(NEEDS, person["needs"]))
        for name, value in sorted(person["scores"], key=lambda pair: -pair[1]):
            yield f"    {value:.5f}    {name}"
    yield "关系   "+"    ".join(f"{k} {v:.3f}" for k, v in zip(BOND, state["bond"]))
    for label, k in zip(("消息", "道具", "持有者", "占用", "中断"),
                        ("message", "item", "owner", "lock", "interrupt")):
        yield f"{label}    {state[k] or '—'}"


def output(state, history, tab):
    if tab == 0:
        return "\n".join(reversed(history.rows)) or "等待第一次决策"
    if tab == 3:
        return "\n".join(details(state))
    rows = state["actors"][tab-1]["memory"]
    labels = ["时间\t事件\t参与者\t情绪影响\t结果\t强度"]
    for when, what, who, delta, result, strength in reversed(rows):
        labels.append(f"{elapsed(when)}\t{what}\t{who}\t{delta:+.3f}\t{result}\t{strength:.3f}")
    return "\n".join(labels)


class Panel:
    def __init__(self, root, seed=42, live=False, lab_factory=Lab):
        self.root, self.lab_factory = root, lab_factory
        self.live, self.sim, self.frame, self.tab = None, None, None, 0
        self.running = False
        self.log_cache = ""
        self.control_state = None
        root.title("Prune 1.8  ·  小小生命")
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.resizable(False, False)
        work = W.RECT()
        user.SystemParametersInfoW(48, 0, C.byref(work), 0)
        dpi = user.GetDpiForWindow(W.HWND(root.winfo_id())) or root.winfo_fpixels("1i")
        scale = min(dpi/96, (work.right-work.left-30)/WIDTH,
                    (work.bottom-work.top-82)/HEIGHT) if work.right else 1
        d = self.d = Dashboard(root, max(.72, scale))
        style = ttk.Style()
        style.theme_use("clam")
        style.configure("TCombobox", fieldbackground=BG, background=BG, foreground=FG,
                        bordercolor=BG, lightcolor=BG, darkcolor=BG, arrowcolor=SUB,
                        arrowsize=d.px(12), padding=d.px(3))
        style.map("TCombobox", fieldbackground=[("readonly", BG)], foreground=[("disabled", SUB)])
        root.option_add("*TCombobox*Listbox.font", d.font(13))
        self.mode = self.button(963, 17, 167, "连接验证窗口", self.toggle_live, "#634e69", WHITE)
        self.seed = self.entry(61, 82, 85, str(seed))
        self.reset_button = self.button(153, 82, 49, "重置", self.reset)
        self.rate = self.combo(260, 82, 78, [f"{x} ×" for x in RATE])
        self.run_button = self.button(350, 82, 82, "运行", self.pause, PLUM, WHITE)
        self.step_button = self.button(441, 82, 91, "单步", self.step)
        self.take = self.button(849, 82, 84, "接管", self.takeover)
        self.save_button = self.button(943, 82, 89, "保存轨迹", self.save)
        self.load_button = self.button(1041, 82, 72, "回放", self.load)
        self.actor = self.combo(970, 391, 144, NAMES)
        self.need = self.combo(837, 434, 73, NEEDS)
        self.pct = self.entry(916, 434, 46, "75")
        self.change = self.button(995, 434, 119, "设置需求", self.apply)
        self.event = self.combo(837, 475, 145, list(EVENTS.values()))
        self.event.current(list(EVENTS).index("invite"))
        self.inject = self.button(995, 475, 119, "注入事件", self.emit)
        self.demo = [self.reset_button, self.rate, self.run_button, self.step_button,
                     self.save_button, self.load_button, self.seed]
        self.edit = [self.actor, self.need, self.pct, self.change, self.event, self.inject]
        self.tabs = [self.button(37+i*136, 582, 128, label, lambda n=i: self.select(n))
                     for i, label in enumerate(TABS)]
        self.log = tk.Text(d, wrap="word", padx=0, pady=0, bd=0, highlightthickness=0,
                           font=d.font(13), bg=WHITE, fg=FG, cursor="arrow",
                           tabs=d.box(135, 342, 540, 688, 900),
                           spacing1=d.px(2), spacing3=d.px(3))
        scroll = ttk.Scrollbar(d, command=self.log.yview)
        self.log.configure(yscrollcommand=scroll.set)
        line = font.Font(root, d.font(13)).metrics("linespace")+d.px(2)+d.px(3)
        height = (d.px(148)//line)*line/scale
        self.place(self.log, 40, 629+(148-height)/2, 1051, height)
        self.place(scroll, 1099, 629, 15, 148)
        self.select(0)
        if live:
            self.safe(self.toggle_live)
        else:
            self.safe(lambda: self.reset(True))
        root.after(250, self.pulse)

    def place(self, widget, x, y, w, h=30):
        widget.place(x=self.d.px(x), y=self.d.px(y), width=self.d.px(w), height=self.d.px(h))
        return widget

    def entry(self, x, y, w, default):
        box = tk.Entry(self.d, relief="flat", bd=0, justify="center", bg=BG, fg=FG, font=self.d.font(13))
        box.insert(0, default)
        return self.place(box, x, y, w)

    def combo(self, x, y, w, options):
        box = ttk.Combobox(self.d, values=options, state="readonly", font=self.d.font(13), height=12)
        box.current(0)
        box.bind("<<ComboboxSelected>>", lambda _: box.selection_clear())
        return self.place(box, x, y, w)

    def button(self, x, y, w, name, command, bg=BG, fg=FG):
        b = tk.Button(self.d, text=name, font=self.d.font(13, True), bg=bg, fg=fg,
                      activebackground="#eadfea", activeforeground=PLUM, disabledforeground="#b3a8b8",
                      relief="flat", highlightthickness=0, bd=0, cursor="hand2", takefocus=True,
                      command=lambda: self.safe(command))
        return self.place(b, x, y, w)

    def safe(self, call):
        try:
            call()
        except (OSError, RuntimeError, ValueError, KeyError, TypeError, IndexError) as err:
            self.running = False
            if self.live:
                self.live.close()
                self.live = None
                self.frame = self.sim.state if self.sim else None
            self.d.set_text("notice", str(err))
            self.refresh()

    def reset(self, start=False):
        command = f"reset {self.seed.get().strip()}"
        validate(command)
        if self.sim:
            self.sim.lab.close()
            self.sim = None
        self.sim = Session(self.lab_factory())
        self.frame = self.sim.perform(command)
        self.running = start
        self.d.set_text("notice", "可暂停后逐项设置两只的初始需求")
        self.refresh()

    def pause(self):
        self.running = not self.running
        self.refresh()

    def step(self):
        self.running = False
        self.tick(True)

    def tick(self, step=False):
        if not self.sim:
            self.reset()
        if self.sim.replay is not None:
            self.sim.advance(1 if step else min(60, RATE[self.rate.current()]))
            if self.sim.verified is not None:
                self.running = False
                self.d.set_text("notice", "回放终态一致" if self.sim.verified else "回放结果有差异，请检查程序版本")
        else:
            self.sim.perform(f"tick {0.25 if step else RATE[self.rate.current()]*0.25:g}")
        self.frame = self.sim.state
        self.refresh()

    def pulse(self):
        if self.live:
            self.safe(self.inspect)
        elif self.running:
            self.safe(self.tick)
        self.root.after(250, self.pulse)

    def inspect(self):
        frame = self.live.read()
        if frame:
            if not self.frame or self.frame["seed"] != frame["seed"] or frame["time"] < self.frame["time"]:
                self.live_baseline = list(frame["bond"])
                self.log_live = History()
            self.frame = frame
            self.log_live.update(frame["trace"])
            self.refresh()

    def toggle_live(self):
        self.running = False
        if self.live:
            self.live.close()
            self.live = None
            if not self.sim:
                self.reset()
                return
            self.frame = self.sim.state
            self.d.set_text("notice", "已返回暂停的模拟实验")
        else:
            self.live = Live()
            self.frame = None
            self.d.set_text("notice", "只读监视，情境设置仅限模拟实验")
            self.inspect()
        self.refresh()

    def issue(self, command):
        if self.sim is None:
            self.reset()
        self.frame = self.sim.perform(command)
        self.d.set_text("notice", elapsed(self.frame["time"])+"    已提交给 "+self.actor.get()+"    "+(
            self.event.get() if command.startswith("event") else self.need.get()+" "+self.pct.get()+"%"))
        self.refresh()

    def apply(self):
        pct = self.pct.get().strip()
        if not pct.isdigit() or not 0 <= int(pct) <= 100:
            raise ValueError("请输入 0 到 100 之间的整数")
        self.issue(f"set {self.actor.current()} {self.need.current()} {int(pct)/100:g}")

    def emit(self):
        name = list(EVENTS)[self.event.current()]
        self.issue(f"event {name} {self.actor.current()}")

    def save(self):
        if not self.sim or not self.sim.state:
            return
        self.running = False
        self.refresh()
        fn = filedialog.asksaveasfilename(parent=self.root, title="保存模拟轨迹",
              defaultextension=".json", initialfile=f"Prune-{self.sim.state['seed']}.json",
              filetypes=[("Prune 回放", "*.json")])
        if fn:
            self.sim.save(fn)
            self.d.set_text("notice", "已保存种子、实验命令、轨迹和终态")

    def load(self):
        self.running = False
        self.refresh()
        fn = filedialog.askopenfilename(parent=self.root, title="打开模拟轨迹", filetypes=[("Prune 回放", "*.json")])
        if not fn:
            return
        if not self.sim:
            self.reset()
        self.sim.load(fn)
        self.frame = self.sim.state
        self.seed.delete(0, "end")
        self.seed.insert(0, str(self.frame["seed"]))
        self.running = self.sim.replay is not None
        self.d.set_text("notice", "回放中可暂停、逐条单步或接管" if self.running else "已回到种子起点")
        self.refresh()

    def takeover(self):
        self.sim.stop_replay()
        self.running = False
        self.d.set_text("notice", "已接管，后续命令将从当前状态继续")
        self.refresh()

    def select(self, tab):
        self.tab = tab
        self.log_cache = ""
        for i, b in enumerate(self.tabs):
            b.configure(bg="#f1e8f3" if tab == i else WHITE, fg=PLUM if tab == i else SUB)
        if self.frame:
            self.logs()

    def logs(self):
        history = self.log_live if self.live else self.sim.history
        txt = output(self.frame, history, self.tab)
        count = len(history.rows) if self.tab == 0 else (
            len(self.frame["actors"][self.tab-1]["memory"]) if self.tab in (1, 2) else None)
        self.d.set_text("tabs", "完整读数" if count is None else f"{count} 条    ·    最新在前")
        if self.log_cache == txt:
            return
        pos = self.log.yview()[0] if self.log_cache else 0
        self.log.configure(state="normal")
        self.log.delete("1.0", "end")
        self.log.insert("end", txt)
        self.log.configure(state="disabled")
        self.log.yview_moveto(pos)
        self.log_cache = txt

    def refresh(self):
        live = self.live is not None
        replay = self.sim is not None and self.sim.replay is not None
        if self.control_state != (live, replay, self.running):
            self.control_state = live, replay, self.running
            self.mode.configure(text="返回模拟实验" if live else "连接验证窗口")
            self.d.set_text("seed_tag", "实机" if live else "种子")
            if live:
                self.seed.place_forget()
            else:
                self.place(self.seed, 61, 82, 85)
            self.run_button.configure(text="暂停" if self.running else "运行")
            self.step_button.configure(text="下一条" if replay else "单步 0.25 s")
            for widget in self.demo+self.edit+[self.take]:
                enable = not live and (replay if widget is self.take else not replay or widget in self.demo)
                widget.configure(state=("readonly" if isinstance(widget, ttk.Combobox) else "normal")
                                 if enable else "disabled")
        progress = "运行中" if self.running else "已暂停"
        if live:
            self.d.set_text("seed_tag", f"实机  {self.live.pid}")
            mode = "只读监视"
            if self.frame:
                mode += f"   ·   种子 {self.frame['seed']}"
        elif replay:
            mode = f"回放   ·   {progress}    {len(self.sim.commands)} / {len(self.sim.replay)}"
        else:
            mode = f"模拟实验   ·   {progress}"
        self.d.set_text("mode", mode)
        if self.frame:
            self.d.render(self.frame, self.live_baseline if live else self.sim.baseline)
            self.logs()

    def close(self):
        if self.live:
            self.live.close()
        if self.sim:
            self.sim.lab.close()
        self.root.destroy()


def main():
    parser = argparse.ArgumentParser(description="Prune 1.8 小小生命 · 内部行为观察")
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--live", action="store_true", help="附加到已启动的 --verify-life 窗口")
    args = parser.parse_args()
    user.SetProcessDpiAwarenessContext(C.c_void_p(-4))
    root = tk.Tk()
    Panel(root, args.seed, args.live)
    root.mainloop()


if __name__ == "__main__":
    main()

