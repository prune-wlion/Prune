"""Assemble the native D3D11 gait captures. Run from the repo root."""
from pathlib import Path
import struct
import subprocess
import sys

import imageio_ffmpeg
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "verification/interior7/gait"
W, H, FPS, N = 1456, 896, 30, 90
PAPER, INK, LIGHT, MUTED = "#f8f6f0", "#40293d", "#ded9d2", "#786776"
ACCENTS = ("#712965", "#ad495d")
FONTS = {size: ImageFont.truetype("msyhbd.ttc" if size > 18 else "msyh.ttc", size)
         for size in (16, 17, 20, 22, 25, 33, 36)}
# Moment of the probe, greeting, yawn etc. in a complete normalized cycle.
MOMENTS = [
    (.55, .28), (.62, .55), (.40, .32), (.70, .58),
    (.22, .40), (.52, .40), (.29, .72), (.53, .45),
    (.27, .26), (.74, .50), (.48, .27), (.33, .34),
    (.33, .26), (.40, .71), (.50, .27), (.25, .31),
    (.25, .24), (.47, .37), (.29, .29), (.72, .32),
]


def text(draw, x, y, label, size, color=INK, anchor="lm"):
    draw.text((x, y), label, fill=color, font=FONTS[size], anchor=anchor)


def sheet(actor):
    im = Image.new("RGB", (1330, 1100), PAPER)
    pen = ImageDraw.Draw(im)
    title = ("Prune   /   贴地滚动", "zy   /   软裙爬行")[actor]
    text(pen, 55, 61, title, 36, ACCENTS[actor])
    text(pen, 1270, 62, "20  种新步态     ·     原生模型动作采样", 20, MUTED, "rm")
    pen.line((55, 111, 1275, 111), LIGHT, 2)
    return im


def page(group, names):
    im = Image.new("RGB", (W, H), PAPER)
    pen = ImageDraw.Draw(im)
    text(pen, 51, 48, "Prune   /   贴地滚动", 33, ACCENTS[0])
    text(pen, 765, 48, "zy   /   软裙爬行", 33, ACCENTS[1])
    text(pen, W-52, 50, f"步态对照      {group // 4 + 1:02d}    /    05", 20, MUTED, "rm")
    pen.line((49, 91, W-49, 91), LIGHT, 2)
    pen.line((W//2, 118, W//2, H-55), LIGHT, 1)
    for row in range(4):
        for actor in range(2):
            ident = row + group
            x, y = 51 + actor * 714, 258 + row * 193
            text(pen, x, y-86, f"{ident + 1:02d}", 17, ACCENTS[actor])
            text(pen, x, y-48, names[ident][actor], 22)
            pen.line((x+129, y, x+653, y), LIGHT, 2)
    return im


def draw_pose(im, x, floor, actor, frame):
    rgba, cx, cy = frame
    span = 54 if actor else 40
    ImageDraw.Draw(im).ellipse((x-span, floor-3, x+span, floor+3), "#e4dbda")
    im.paste(rgba, (x-cx, floor-55-cy), rgba)


def gallery(program):
    OUT.mkdir(exist_ok=True, parents=True)
    pages = [sheet(0), sheet(1)]
    video = imageio_ffmpeg.write_frames(str(OUT/"gaits.mp4"), (W, H), fps=FPS,
              pix_fmt_in="rgb24", pix_fmt_out="yuv420p", macro_block_size=1,
              output_params=["-preset", "veryfast", "-crf", "15", "-movflags", "+faststart"])
    video.send(None)
    process = subprocess.Popen([program], stdout=subprocess.PIPE)
    errors = [[], []]
    try:
        stream = process.stdout
        names = [stream.readline().decode("utf-8").split() for _ in range(20)]
        for group in range(0, 20, 4):
            base = page(group, names)
            for n in range(N):
                im = base.copy()
                for row in range(4):
                    ident = group + row
                    for actor in range(2):
                        header = stream.read(24)
                        if len(header) != 24:
                            raise RuntimeError(f"Capture aborted with status {process.wait()}")
                        w, h, cx, cy, shift, gap = struct.unpack("6i", header)
                        errors[actor].append(gap)
                        pix = stream.read(w*h*4)
                        rgba = Image.frombytes("RGBa", (w,h), pix, "raw", "BGRa").convert("RGBA")
                        frame = (rgba, cx, cy)
                        draw_pose(im, 263+actor*714+shift, 258+row*193, actor, frame)
                        if n == round(MOMENTS[ident][actor]*(N-1)):
                            x, y = 165+(ident%5)*250, 293+(ident//5)*238
                            card = pages[actor]
                            pen = ImageDraw.Draw(card)
                            pen.line((x-92, y, x+92, y), LIGHT, 1)
                            draw_pose(card, x, y, actor, frame)
                            label = f"{ident+1:02d}    {names[ident][actor]}"
                            text(pen, x, y+38, label, 20, ACCENTS[actor], "mm")
                video.send(im.tobytes())
        assert process.wait(timeout=5) == 0
    finally:
        video.close()
        if process.poll() is None:
            process.terminate()
    for actor, name in enumerate(("prune", "zy")):
        pages[actor].save(OUT/(name+".png"), optimize=True)
        e = errors[actor]
        print(f"{name} | {len(e)} captures | lowest pixel vs floor [{min(e)}, {max(e)}] px | 110 px body")


if __name__ == "__main__":
    gallery(sys.argv[1] if len(sys.argv) > 1 else ROOT/"build/gait7/gallery.exe")
