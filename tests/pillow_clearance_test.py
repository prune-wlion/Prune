"""Run python -B tests/pillow_clearance_test.py from Prune.

Check the solo Pillow next to an awake zy. Only the isolated --verify
process receives messages. All pixels come from its submitted foregrounds.
"""
import math
import os
import sys
import time

import numpy as np
from PIL import Image, ImageDraw

sys.dont_write_bytecode = True
from windows_test import ROOT, check, wait

sys.path.insert(0, str(ROOT / "tools"))
from record_bean import Session, Surface, Sample, bounds, focus, position, win

OUT = ROOT / "verification" / "playground"
SOLO_SLEEP, SLEEP, PILLOW = 507, 7, 1
ALPHA = 20  # Same coverage threshold as the pet window hit test.


def silhouette(layer):
    occupied = np.asarray(layer.image.getchannel("A")) > ALPHA
    rows = np.flatnonzero(occupied.any(axis=1))
    check(len(rows), f"Empty {layer.source} silhouette")
    ink = occupied[rows]
    left = layer.x + ink.argmax(axis=1)
    right = layer.x + ink.shape[1] - 1 - ink[:, ::-1].argmax(axis=1)
    return layer.y + rows, left, right


def clearance(left, right):
    """Minimum free space between facing pixel edges, in native pixels.

    Compare every occupied scanline on one side with every scanline on
    the other so diagonal near-contacts count. Abutting and overlapping
    silhouettes both have zero clearance.
    """
    y1, _, x1 = silhouette(left)
    y2, x2, _ = silhouette(right)
    dx = np.maximum(0, x2 - x1[:, None] - 1)
    dy = np.maximum(0, np.abs(y2 - y1[:, None]) - 1)
    return math.sqrt((dx * dx + dy * dy).min())


def observe(session, anchor, side, earliest):
    p, z = session.pet, session.zy

    def settled():
        check(p.pos() == anchor, f"Sleeping Prune moved from {anchor} to {p.pos()}")
        check(p.m(5) == SLEEP and p.m(107) == PILLOW, "Prune left its solo pillow")
        check(z.m(5) != SLEEP and not z.m(107), "zy should still be awake")
        return (p.m(108) >= earliest and p.m(21) and z.m(21)
                and not (z.m(6) & 128) and not z.m(38))

    wait(settled, "pillow and zy at rest", 9)
    xy = z.pos()
    check(side * (xy[0] - anchor[0]) > 0, "zy switched sides")
    frames = set()
    smallest, closest = math.inf, None
    start = time.monotonic()
    while time.monotonic() - start < .85 or len(frames) < 5:
        check(time.monotonic() - start < 4, "Missing fresh zy frames")
        check(settled() and z.pos() == xy, "Unstable resting position")
        layers = [session.sources[name].grab() for name in ("Body", "Zy", "Bed")]
        check(all(layers), "Missing foreground during solo sleep")
        _, zy, bed = layers
        frames.add(zy.generation)
        gap = clearance(zy, bed) if side < 0 else clearance(bed, zy)
        if gap < smallest:
            smallest, closest = gap, Sample(layers, "", None)
        time.sleep(.035)
    return smallest, closest, abs(xy[0] - anchor[0]), len(frames)


def draw_case(sheet, sample, row, side, label, gap):
    # Composite at native coordinates before scaling the complete scene.
    left, top, right, bottom = bounds(sample)
    crop = Image.new("RGBA", (right - left, bottom - top))
    for layer in sample.layers:
        crop.alpha_composite(layer.image, (layer.x - left, layer.y - top))
    scale = min(482 / crop.width, 168 / crop.height)
    frame = crop.resize((round(crop.width * scale), round(crop.height * scale)),
                        Image.Resampling.LANCZOS)
    x, y = (24 if side < 0 else 580), 74 + row * 240
    draw = ImageDraw.Draw(sheet)
    draw.rounded_rectangle((x, y, x + 536, y + 223), 16, fill="#faf8fc")
    focus.text(draw, (x + 20, y + 24), label, 17, "#56495d")
    focus.text(draw, (x + 516, y + 24), f"最小间距 {gap:.1f} px", 17,
               "#46685c" if gap >= 1 else "#b1374a", anchor="rm")
    sheet.paste(frame, (x + (536 - frame.width) // 2, y + 203 - frame.height), frame)


def test(session, report):
    p, z = session.pet, session.zy
    check(p.m(106), "Missing --verify bedding channels")
    session.sources["Bed"] = Surface(p, "Bed", title="Prune.Bed")
    area = win.monitors()[0]
    center = (area.left + area.right) // 2
    # The pillow layer is 2.30 heights tall and the test mapping holds 512 px.
    large = min(144, 216 * 96 // win.get_dpi(p.hwnd))
    cases = [(40, 33), (large, 32), (32, large)]
    sheet = Image.new("RGB", (1140, 1036), "#eae6ef")
    draw = ImageDraw.Draw(sheet)
    for x, title in ((292, "zy 在左侧"), (848, "zy 在右侧")):
        focus.text(draw, (x, 38), title, 23, "#432c4c", "bold", "mm")
    failures = []
    for row, (a, b) in enumerate(cases):
        for side in (-1, 1):
            p.m(1)
            p.cmd(200 + a)
            z.cmd(2000 + b)
            h, k = p.m(7), z.m(7)
            initial = math.ceil(.53 * h + .76 * k)
            position(p, center, session.floor - 1)
            position(z, center + side * initial, session.floor - 1)
            p.m(1)
            wait(lambda: p.m(21) and z.m(21), "both pets grounded")
            anchor = p.pos()
            check(z.m(8) - anchor[0] == side * initial, "Wrong initial center gap")
            p.cmd(SOLO_SLEEP)
            wait(lambda: p.m(107) == PILLOW, "solo pillow appeared", 5)
            for dragged in ([False, True] if row == 0 else [False]):
                start = initial
                earliest = 3450
                if dragged:
                    start = round(.42 * h + .68 * k)
                    position(z, center + side * start, session.floor - 1)
                    earliest = p.m(108) + 900
                gap, frame, distance, count = observe(session, anchor, side, earliest)
                label = f"Prune {a} / zy {b} DIP" + ("   ·   拖近后" if dragged else "")
                draw_case(sheet, frame, 3 if dragged else row, side, label, gap)
                line = (f"{a}/{b} DIP ({h}/{k} px), zy {'left' if side < 0 else 'right'}, "
                        f"{'drag' if dragged else 'sleep'}, center {start} -> {distance} px, "
                        f"min alpha gap {gap:.2f} px, Prune drift 0 px, {count} fresh frames")
                report(line)
                if gap < 1:
                    failures.append(line)
    sheet.save(OUT / "pillow.png")
    check(not failures, "Pillow clearance below one pixel\n" + "\n".join(failures))
    report("PASS solo pillow on both sides, independent sizes and drag recovery")


if __name__ == "__main__":
    os.environ["PRUNE_OFFSCREEN"] = "1"
    check(win.set_dpi(-4), "Per-monitor DPI awareness")
    OUT.mkdir(parents=True, exist_ok=True)
    with (OUT / "pillow.log").open("w", encoding="utf-8") as log:
        def report(line):
            print(line, flush=True)
            print(line, file=log, flush=True)

        session = Session()
        try:
            session.setup(False, limit=120)
            test(session, report)
        finally:
            session.close()
