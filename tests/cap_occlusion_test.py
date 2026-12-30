"""Check live HWND stacking as Prune rolls past sleeping zy.

Run python -B tests/cap_occlusion_test.py with PRUNE_TEST_BUILD=1 for build/.
Only the isolated --verify process's own transparent foregrounds are read.
"""
import json
import os
import sys
import time

import numpy as np
from PIL import Image, ImageDraw

sys.dont_write_bytecode = True
os.environ["PRUNE_OFFSCREEN"] = "1"
from windows_test import ROOT, TOP, check, wait

sys.path.insert(0, str(ROOT / "tools"))
from record_bean import Session, Surface, Sample, bounds, focus, win

OUT = ROOT / "verification" / "pacing"
NAMES = ("Body", "BlueCap", "Zy")
GW_HWNDNEXT, GW_HWNDPREV, GW_OWNER = 2, 3, 4
get_window = win.api("GetWindow", win.H, win.H, win.W.UINT)


def stack(s):
    # Walk from the cap in each direction. Only our three known HWNDs are
    # identified. No text, pixels or other attributes of bystanders are read.
    handles = {s.sources[name].front(): name for name in NAMES}
    check(None not in handles and len(handles) == 3, "Missing native pet layer")
    cap = s.sources["BlueCap"].hwnd
    check(get_window(cap, GW_OWNER) == s.zy.hwnd, "Solo cap must belong to zy")
    order = ["BlueCap"]
    for direction in (GW_HWNDPREV, GW_HWNDNEXT):
        hwnd = cap
        for _ in range(1024):
            hwnd = get_window(hwnd, direction)
            if not hwnd or len(order) == 3:
                break
            if hwnd in handles:
                order.insert(0 if direction == GW_HWNDPREV else len(order), handles[hwnd])
    check(len(order) == 3, "Incomplete native Z order")
    return order


def capture(s, stage, center, body_anchor):
    order = stack(s)
    layers = {name: s.sources[name].grab() for name in NAMES}
    check(all(layers.values()), "Missing live pet or cap frame")
    # Composite the actual HWND order back to front in physical pixels.
    left, top, right, bottom = bounds(Sample(list(layers.values()), "", None))
    image = Image.new("RGBA", (right - left, bottom - top))
    masks = {}
    for name in reversed(order):
        layer = layers[name]
        offset = layer.x - left, layer.y - top
        image.alpha_composite(layer.image, offset)
        alpha = Image.new("L", image.size)
        alpha.paste(layer.image.getchannel("A"), offset)
        masks[name] = np.asarray(alpha)
    body = layers["Body"]
    x, y = body.x - left, body.y - top
    shown = np.asarray(image)[y:y + body.image.height, x:x + body.image.width]
    drawn = np.asarray(body.image)
    altered = np.any(shown != drawn, axis=2) & (drawn[:, :, 3] == 255)
    opaque = masks["Body"] == 255
    row = dict(stage=stage, generation=body.generation, frontToBack=order,
               offsetPx=s.sources["Body"].last.left + body_anchor - center,
               overlapCapPx=int((opaque & (masks["BlueCap"] > 200)).sum()),
               overlapZyPx=int((opaque & (masks["Zy"] > 200)).sum()),
               obscuredBodyPx=int(altered.sum()))
    check(tuple(order) == NAMES and not altered.any(), f"Prune occluded {row}")
    return row, image, left, top


def examples(frames, center, floor, h):
    # Each view is a complete sample from the live roll, at a common zoom.
    selected = [min(frames, key=lambda f: abs(f[0]["offsetPx"] - goal * h))
                for goal in (.54, 0, -.54)]
    check(len({f[0]["generation"] for f in selected}) == 3, "Distinct rolling poses")
    radius = max(max(center - x, x + im.width - center) for _, im, x, _ in selected)
    height = max(floor - y for _, _, _, y in selected)
    zoom = min(206 / radius, 254 / height)
    sheet = Image.new("RGB", (1380, 356), "#faf7f4")
    draw = ImageDraw.Draw(sheet)
    for i, ((_, frame, x, y), title) in enumerate(zip(selected, ("从右侧滚来", "经过 zy 面前", "向左滚开"))):
        mid = 230 + 460 * i
        draw.line((mid - 204, 286, mid + 204, 286), "#dfd6dc", 2)
        size = tuple(round(v * zoom) for v in frame.size)
        im = frame.resize(size, Image.Resampling.LANCZOS)
        sheet.paste(im, (mid + round((x - center) * zoom), 286 + round((y - floor) * zoom)), im)
        focus.text(draw, (mid, 319), title, 21, "#50354a", "bold", "mm")
    sheet.save(OUT / "cap.png")


def test(s):
    s.setup(False, limit=154)
    p, z = s.pet, s.zy
    check(p.m(106), "Bedding channels")
    cap = s.sources["BlueCap"] = Surface(p, "BlueCap", title="Prune.BlueCap")
    check(p.m(104, 103), "Schedule solo Stars")
    wait(lambda: z.m(107) == 2 and z.m(108) >= 3450 and cap.front(), "Settled solo cap", 12)
    center, height = z.m(8), p.m(7)
    anchor = p.m(8) - p.bounds().left
    rows = []
    for stage, ratio, toggle in (("left", -.4, False), ("center", 0, False),
                                 ("topmostOff", 0, True), ("topmostOn", 0, True),
                                 ("right", .4, False), ("start", 1.25, False)):
        offset = round(height * ratio)
        if toggle:
            p.cmd(TOP)
        else:
            check(p.m(154, offset), "Position Prune on the floor")
        initial = p.m(0)
        wait(lambda: p.m(0) > initial + 1, "Fresh body submissions")
        check(all(bool(win.style(s.sources[k].hwnd, -20) & 8) == (stage != "topmostOff")
                  for k in NAMES), "All three HWNDs in correct topmost band")
        row = capture(s, stage, center, anchor)[0]
        check(row["offsetPx"] == offset, f"Unexpected placement {row}")
        if stage != "start":
            check(min(row["overlapCapPx"], row["overlapZyPx"]) > 20, f"No overlap {row}")
        rows.append(row)

    for sign, direction in ((-1, "roll"), (1, "return")):
        end = sign * round(height * 1.25)
        wait(lambda: not (p.m(6) & 128), "Roll motor settled", 2)
        check(p.m(155, end), "Start real roll")
        wait(lambda: p.m(96), "Rolling motion")
        frames = []
        start = time.monotonic()
        while p.m(96):
            check(time.monotonic() - start < 5, "Rolling stalled")
            check(z.m(107) == 2 and z.m(5) == 7 and z.m(8) == center, "zy remains asleep")
            frame = capture(s, direction, center, anchor)
            if frame[0]["generation"] != rows[-1]["generation"]:
                rows.append(frame[0])
                frames.append(frame)
            time.sleep(.005)
        check(abs(p.m(8) - center - end) <= 1, "Completed roll across zy")
        overlap = [r for r, *_ in frames if r["overlapCapPx"] > 20 and r["overlapZyPx"] > 20]
        check(len(overlap) >= 3 and min(r["offsetPx"] for r in overlap) < 0
              < max(r["offsetPx"] for r in overlap), "Live cap overlap on both sides")
        print(f"PASS {direction}: {len(frames)} rolling frames, {len(overlap)} overlapping cap and zy, "
              "0 obscured opaque body pixels, topmost off and on")
        if sign == -1:
            preview = frames
    OUT.mkdir(parents=True, exist_ok=True)
    examples(preview, center, s.floor, height)
    (OUT / "cap.json").write_text(json.dumps(rows, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    check(win.set_dpi(-4), "Per-monitor DPI awareness")
    session = Session()
    try:
        test(session)
    finally:
        session.close()
