"""Capture only transparent surfaces of a newly launched Prune --verify.

From a Python script in tools/, with PRUNE_TEST_BUILD=1 for build/Prune.exe:

    from world_capture import WorldSession

    with WorldSession() as s:
        s.take(.7)
        s.take(1.5, lambda t: s.open() if t == 0 else None)
        s.snapshot("room")
        s.shot("room-wide")
        s.save("reveal")

take() appends clips to a streaming 30 Hz encoder. The callback receives
elapsed seconds on the current clip at t=0, 1/30, ... . Click and drag use
432 x 432 layout units in the open drawer. A drag scheduled in a callback
plays out over the following frames. Outside take(), open and drag wait for
their transitions. No system pointer movement, desktop capture or audio.
"""
import ctypes as C
from dataclasses import dataclass
import math
import os
from pathlib import Path
import queue
import struct
import sys
import tempfile
import threading
import time

import imageio_ffmpeg
from PIL import Image

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from record_bean import DOWN, MOVE, UP, Session, Surface, check, focus, wait, win

OUT = ROOT / "verification" / "world"
FPS, VIDEO = 30, (1600, 900)
LAYOUT = (432, 432)
FILE_MAP_READ = 4
DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = -4
thread_dpi = win.api("GetThreadDpiAwarenessContext", win.H)
monitor_from_window = win.api("MonitorFromWindow", win.H, win.H, win.D)


def _dpi():
    context = DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    if not win.set_dpi(context):
        check(win.dpi_equal(thread_dpi(), context), "Capture thread requires PerMonitorV2")


def _path(name, suffix):
    OUT.mkdir(parents=True, exist_ok=True)
    path = (OUT / Path(name).with_suffix(suffix)).resolve()
    check(path.is_relative_to(OUT.resolve()), "Use a name inside verification/world")
    path.parent.mkdir(parents=True, exist_ok=True)
    return path


def _find_nest(pet):
    found = []

    @win.wndproc
    def visit(hwnd, _):
        # Only query classes in our child, never names of other applications.
        if pet.owned(hwnd):
            cls = C.create_unicode_buffer(64)
            win.class_name(hwnd, cls, len(cls))
            if cls.value == "Prune.SideNest":
                found.append(hwnd)
        return True

    check(pet.owned(pet.hwnd), "Lost verification process")
    win.enum_thread(win.owner(pet.hwnd, None), visit, 0)
    return found[0] if len(found) == 1 else None


class NestSurface(focus.Recorder):
    """Read the drawer's six LONG header and single premultiplied BGRA plane."""
    header = struct.Struct("<6i")
    capacity = header.size + 4096 * 1536 * 4

    def __init__(self, pet, layer="Nest"):
        super().__init__(pet)
        self.view = None
        self.hwnd = (pet.menu_window() if layer == "Menu" else
                     wait(lambda: _find_nest(pet), "PID-matched Side Nest HWND", 8)
                     if layer == "Nest" else pet.m(232 if layer=="Bloom" else 235))
        check(self.hwnd and pet.owned(self.hwnd), f"missing {layer} window")
        channel = rf"Local\Prune.{layer}.Frame.{pet.proc.pid}"
        self.handle = wait(lambda: focus.open_map(FILE_MAP_READ, False, channel), channel, 8)
        self.addr = focus.view_map(self.handle, FILE_MAP_READ, 0, 0, self.capacity)
        if not self.addr:
            self.close()
            raise C.WinError(C.get_last_error())

    def read_header(self):
        return self.header.unpack(C.string_at(self.addr, self.header.size))

    def capture(self):
        check(self.pet.owned(self.hwnd), "Side Nest is no longer owned by the test process")
        if not win.visible(self.hwnd):
            return None
        for _ in range(24):
            generation, w, h, x, y, view = self.read_header()
            if generation > 0 and not generation & 1:
                valid = 0 < w <= 4096 and 0 < h <= 7000 and w*h<=4096*1536 and view in (0, 1, 2)
                if valid:
                    if self.last and self.last.generation == generation:
                        return self.last
                    data = C.string_at(self.addr + self.header.size, w * h * 4)
                if C.c_int32.from_address(self.addr).value == generation:
                    check(valid, f"Invalid Nest frame {w} x {h}, view {view}")
                    self.view = view
                    self.last = focus.Frame(generation, x, y, w, h, data)
                    return self.last
            time.sleep(.0005)
        if not win.visible(self.hwnd):
            return None
        raise RuntimeError("No stable even-generation Nest frame")


@dataclass(frozen=True)
class View:
    left: int
    top: int
    right: int
    bottom: int

    @classmethod
    def primary(cls):
        # Read only screen geometry. Include taskbar coordinates for ripple frames.
        info = win.MonitorInfo()
        info.size = C.sizeof(info)
        monitor = monitor_from_window(None, 1)  # MONITOR_DEFAULTTOPRIMARY
        check(monitor and win.monitor_info(monitor, C.byref(info)), "Primary monitor bounds")
        r = info.screen
        return cls(r.left, r.top, r.right, r.bottom)


class Composer:
    """Apply one common scale to native HWND placements. Anchor the right edge."""
    def __init__(self, view, size):
        self.view = view
        width, height = view.right - view.left, view.bottom - view.top
        check(width > 0 and height > 0, "Invalid viewport")
        self.scale = min(size[0] / width, size[1] / height)
        self.x0 = size[0] - self.scale * view.right
        self.y0 = .5 * (size[1] - self.scale * height) - self.scale * view.top
        self.size = size
        self.layers = {}

    def render(self, layers):
        frame = Image.new("RGB", self.size, "#f5f0ea")
        for name, shot in layers:
            key = shot.generation, shot.width, shot.height
            cached = self.layers.get(name)
            if not cached or cached[0] != key:
                w, h = shot.width, shot.height
                # Resize before converting to straight alpha to avoid bright fringes.
                image = Image.frombytes("RGBa", (w, h), shot.data, "raw", "BGRa", 0, 1)
                size = max(1, round(w * self.scale)), max(1, round(h * self.scale))
                if image.size != size:
                    image = image.resize(size, Image.Resampling.BILINEAR)
                image = image.convert("RGBA")
                self.layers[name] = key, image
            else:
                image = cached[1]
            position = round(self.x0 + shot.left * self.scale), round(self.y0 + shot.top * self.scale)
            frame.paste(image, position, image)
        return frame


class Stream:
    """Bounded queue of immutable frame packets. Only the caller touches HWNDs."""
    def __init__(self, view, size):
        OUT.mkdir(parents=True, exist_ok=True)
        self.compose = Composer(view, size)
        self.q = queue.Queue(maxsize=5)
        self.error = None
        self.count = 0
        fd, filename = tempfile.mkstemp(dir=OUT, prefix="capture-", suffix=".part.mp4")
        os.close(fd)
        self.path = Path(filename)
        self.worker = threading.Thread(target=self._encode, name="Prune World MP4", daemon=True)
        self.worker.start()

    def _encode(self):
        writer = None
        try:
            writer = imageio_ffmpeg.write_frames(
                str(self.path), self.compose.size, fps=FPS, codec="libx264",
                pix_fmt_in="rgb24", pix_fmt_out="yuv420p", macro_block_size=1, quality=None,
                output_params=["-an", "-crf", "16", "-preset", "veryfast", "-threads", "4",
                               "-movflags", "+faststart"])
            writer.send(None)
            cached, last = None, None
            while True:
                item = self.q.get()
                if item is None:
                    break
                if item is not last:
                    cached = self.compose.render(item).tobytes()
                    last = item
                writer.send(cached)
                self.count += 1
        except BaseException as exc:
            self.error = exc
        finally:
            if writer is not None:
                try:
                    writer.close()
                except BaseException as exc:
                    self.error = self.error or exc

    def push(self, packet):
        while self.worker.is_alive():
            try:
                self.q.put(packet, timeout=.2)
                return
            except queue.Full:
                pass
        raise RuntimeError("World capture encoder exited early") from self.error

    def finish(self, target=None):
        try:
            self.push(None)
            self.worker.join()
            if self.error:
                raise RuntimeError("World capture encoder failed") from self.error
            if target is not None:
                frames, duration = imageio_ffmpeg.count_frames_and_secs(str(self.path))
                check(frames == self.count and abs(duration - frames / FPS) < .12,
                      "MP4 frame count or duration mismatch")
                self.path.replace(target)
                print(f"{target.name}    {frames} frames    {duration:.2f}s    {FPS} fps", flush=True)
                return target
        finally:
            self.path.unlink(missing_ok=True)


class WorldSession(Session):
    """Launch one isolated test child. Use with ... or setup()/close()."""
    def __init__(self, size=VIDEO, viewport=None):
        _dpi()
        os.environ["PRUNE_OFFSCREEN"] = "1"
        os.environ.setdefault("PRUNE_TEST_BUILD", "1")
        self.viewport = viewport or View.primary()
        check(len(size) == 2 and all(n > 0 and n % 2 == 0 for n in size), "Use even video dimensions")
        self.size = size
        self.nest = self.hwnd = self._stream = self._drag = self._tick = None
        self._closed = False
        super().__init__()

    def __enter__(self):
        return self.setup()

    def __exit__(self, *exc):
        self.close()

    def setup(self):
        check(not self._closed, "Session already closed")
        if self.nest:
            return self
        try:
            super().setup(False, limit=96)
            check(self.pet.m(160) == 1, "Missing Side Nest capture. Rebuild Prune.")
            self.sources["Nest"] = self.nest = NestSurface(self.pet)
            self.sources["Bloom"] = NestSurface(self.pet, "Bloom")
            self.sources["Bail"] = NestSurface(self.pet, "Bail")
            self.hwnd = self.nest.hwnd
            wait(lambda: win.visible(self.hwnd) and self.nest.read_header()[0] >= 2,
                 "first Side Nest submission", 8)
            self.nest.capture()
            return self
        except BaseException:
            self.close()
            raise

    def close(self, reset=True):
        if self._closed:
            return
        self._closed = True
        try:
            if self._stream:
                self._stream.finish()
        finally:
            for source in self.sources.values():
                source.close()
            self.pet.close(reset=reset)

    def overlays(self, *names):
        """Opt in to additional published layers, e.g. s.overlays('Ripple', 'Effect')."""
        for name in names:
            if name in self.sources:
                continue
            code = {"Ripple": 85, "Bed": 106, "BlueCap": 106, "Effect": 75,
                    "Focus": 49, "Stopwatch": 114}[name]
            check(self.pet.m(code) == 1, f"Cannot enable {name} capture")
            for layer in (("Bed", "BlueCap") if code == 106 else (name,)):
                self.sources[layer] = Surface(self.pet, layer, title="Prune." + layer)

    @property
    def view(self):
        self.nest.capture()
        return self.nest.view

    def set(self, level):
        check(level in (0, 2), "Unknown drawer state")
        self.pet.m(161, level)
        if self._tick is not None:
            return
        # The moving drawer can already report view 2 while still clipped.
        last, since = None, 0

        def settled():
            nonlocal last, since
            shot = self.nest.capture()
            if not shot or self.nest.view != level or self.pet.m(245) != 1000*(self.pet.m(186) if level==2 else 12):
                last = None
                return False
            dims = shot.width, shot.height
            if last != dims:
                last, since = dims, time.monotonic()
            if level == 2 and abs(shot.width / LAYOUT[0] - shot.height / LAYOUT[1]) > .01:
                return False
            return time.monotonic() - since > .08

        wait(settled, "drawer settling", 6)

    def open(self):
        self.set(2)

    def collapse(self):
        self.set(0)

    def _bounds(self):
        r = win.R()
        check(self.pet.owned(self.hwnd) and win.rect(self.hwnd, C.byref(r)), "Lost Side Nest")
        return r

    def _send(self, message, x, y):
        check(self.pet.owned(self.hwnd), "Lost Side Nest before pointer event")
        check(win.send(self.hwnd, message, int(message != UP), win.packed(round(x), round(y)),
                       0x22, 2000, C.byref(C.c_size_t())), "Side Nest pointer event timed out")

    def _layout(self):
        r = self._bounds()
        # Height is invariant for all reveal amounts. The crop does not rescale input.
        sy = (r.bottom-r.top)/LAYOUT[1]
        return r, sy, sy

    def click(self, x, y):
        check(self._drag is None, "Wait until the current drag finishes")
        r, sx, sy = self._layout()
        self._send(DOWN, x * sx, y * sy)
        self._send(UP, x * sx, y * sy)
        if self._tick is None:
            time.sleep(.05)

    def _advance(self, t):
        if self._drag is None:
            return
        start, duration, x, y, dx, dy = self._drag
        u = min(1., max(0., (t - start) / duration))
        k = u * u * (3. - 2. * u)
        # The whole HWND moves while the user is pulling the handle.
        r = self._bounds()
        px, py = x + dx * k - r.left, y + dy * k - r.top
        self._send(MOVE, px, py)
        if u >= 1:
            self._drag = None
            self._send(UP, px, py)

    def drag(self, x1, y1, x2, y2, duration=.45):
        check(self._drag is None and duration > 0, "Drag overlaps or has zero duration")
        r, sx, sy = self._layout()
        self._send(DOWN, x1 * sx, y1 * sy)
        self._drag = (self._tick or 0, duration, r.left + x1 * sx, r.top + y1 * sy,
                      (x2 - x1) * sx, (y2 - y1) * sy)
        if self._tick is None:
            start = time.perf_counter()
            while self._drag:
                time.sleep(1 / 60)
                self._advance(time.perf_counter() - start)
            time.sleep(.05)

    def _packet(self):
        # Preserve real occlusion order, including the pets hiding indoors.
        check(self.pet.owned(self.pet.hwnd), "Test child exited")
        surfaces, ordered = {}, []
        for name, source in self.sources.items():
            shot = source.capture()
            if shot is not None:
                surfaces[source.hwnd] = (name, shot)

        @win.wndproc
        def visit(hwnd, _):
            if hwnd in surfaces and self.pet.owned(hwnd):
                ordered.append(surfaces[hwnd])
            return True

        win.enum_thread(win.owner(self.pet.hwnd, None), visit, 0)
        return tuple(reversed(ordered))

    def grab(self):
        shot = self.nest.capture()
        check(shot, "Drawer is hidden")
        return shot.image()

    def snapshot(self, name):
        path = _path(name, ".png")
        self.grab().save(path)
        return path

    def shot(self, name):
        path = _path(name, ".png")
        Composer(self.viewport, self.size).render(self._packet()).save(path)
        return path

    def take(self, seconds, step=None):
        check(self._tick is None and math.isfinite(seconds) and seconds > 0, "Invalid capture interval")
        if self._stream is None:
            self._stream = Stream(self.viewport, self.size)
        count = max(1, round(seconds * FPS))
        start = time.perf_counter()
        try:
            for i in range(count):
                self._tick = i / FPS
                remaining = start + self._tick - time.perf_counter()
                if remaining > 0:
                    time.sleep(remaining)
                self._advance(self._tick)
                if step:
                    step(self._tick)
                self._stream.push(self._packet())
            remaining = start + count / FPS - time.perf_counter()
            if remaining > 0:
                time.sleep(remaining)
        finally:
            self._tick = None
            self._advance(math.inf)

    def save(self, name):
        check(self._tick is None and self._stream is not None, "Record a clip before saving")
        path = _path(name, ".mp4")
        stream, self._stream = self._stream, None
        return stream.finish(path)

    def video(self, name, seconds, step=None):
        check(self._stream is None, "Save previous takes before starting a new video")
        self.take(seconds, step)
        return self.save(name)

