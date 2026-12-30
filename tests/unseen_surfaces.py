"""Offline, randomized layouts in an isolated Edge. Only BGRA, size and DPI enter
the native probe. The generator knows the answer, not the platform detector.
No coordinates from the browser or content from a user's desktop are needed.
"""
import argparse
import io
import random
import statistics
import struct
import subprocess
from collections import Counter
from pathlib import Path
from PIL import Image
from playwright.sync_api import sync_playwright


def samples(rng, width, height, filled=False):
    bg = rng.choice((27, 38, 224, 248))
    sign = 1 if bg < 128 else -1
    def ink(delta):
        v = bg+sign*delta
        return 'rgb(%d,%d,%d)' % (v, v, v)

    def surface(x, y, w, h, css):
        return f'<div style="position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h}px;box-sizing:border-box;{css}"></div>'

    def layout(css):
        return f'<body style="margin:0;overflow:hidden;background:{ink(0)}">{css}</body>'

    for name in ('paper', 'keyline', 'rim', 'muted', 'mixed'):
        answer, blocks = [], []
        # Independent heights, gaps, corner radii and material. No common
        # row boundaries, template ratio or fixed edge coordinates.
        for col in range(3):
            x = width*col//3 + rng.randrange(33, 76)
            y = rng.randrange(111, 155)
            for row in range(2):
                w = rng.randrange(150, min(344, width//3-100))
                h = rng.randrange(103, 189)
                radius = rng.randrange(2, 19)
                fill, stroke, thick = {
                    'paper': (28, 28, 1), 'keyline': (0, 29, 1),
                    'rim': (0, 10, 2), 'muted': (4, 4, 1),
                    'mixed': (rng.randrange(11, 47), 61, 1)}[name]
                css = f'background:{ink(fill)};border:{thick}px solid {ink(stroke)};border-radius:{radius}px'
                tile = surface(x, y, w, h, css)
                if filled:
                    # A miniature instrument rack / settings group, including
                    # controls and text. All strings belong to this fixture.
                    body = f"""<section style="padding:16px;font:14px system-ui;color:{ink(126)}">
                        <b>Channel {col*2+row+1}</b><p style="margin:6px 0">
                        {('Gain','Level','Pulse')[col]} &nbsp; {w//7}% </p>
                        <meter min=0 max=100 value="{w//7}" style="width:64%"></meter>
                        <i style="position:absolute;top:14px;right:12px;height:18px;width:18px;
                                  border:2px solid {ink(31)};border-radius:50%"></i>
                        </section>"""
                    tile = tile.replace('</div>',body+'</div>')
                blocks.append(tile)
                answer.append((x, y, w))
                y += h + rng.randrange(52, 100)
        yield name, layout(''.join(blocks)), answer

    # Narrow dock, popover and short split-pane rules in spacious windows.
    bars = [(rng.randrange(51, 150), 170, 167), (width//2, 340, 186), (width//3, 536, 215)]
    yield 'local rail', layout(''.join(surface(x, y, w, 1, 'background:'+ink(31)) for x,y,w in bars)), bars
    yield 'faint rail', layout(surface(99, 214, width-202, 1, 'background:'+ink(4))), [(99, 214, width-202)]
    # Controls. Neither a paragraph nor an unbounded tonal ramp is a ledge.
    yield 'gradient', layout(surface(0, 0, width, height,
          'background:linear-gradient(150deg,#333,#aaa)')), []
    marks = ''.join(surface(x, y, rng.randrange(1, 6), rng.randrange(4, 12), 'background:'+ink(70))
                    for y in range(71, height-50, 24) for x in range(31, width-31, 15))
    yield 'fragments', layout(marks), []


def run(browser, args):
    scores = {binary: Counter() for binary in args.probes}
    totals, costs = Counter(), {binary: [] for binary in args.probes}
    procs = {binary: subprocess.Popen([str(binary), '--rails'], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
             for binary in scores}
    rng = random.Random(args.seed)
    try:
        for dpi in [96, 120, 144, 192]:
            scale = dpi/96
            for _ in range(args.rounds):
                w, h = rng.randrange(1240, 1824), rng.randrange(780, 963)
                page = browser.new_page(viewport={'width':w,'height':h}, device_scale_factor=scale, offline=True)
                for name, html, expect in samples(rng, w, h, args.filled):
                    page.set_content(html)
                    im = Image.open(io.BytesIO(page.screenshot())).convert('RGBA')
                    buf = struct.pack("8i", *im.size, dpi, 0, 0, 0, 0, 0)+im.tobytes('raw','BGRA')
                    totals[name] += len(expect)
                    for binary, proc in procs.items():
                        proc.stdin.write(buf)
                        proc.stdin.flush()
                        result = proc.stdout.readline().decode().split()
                        if not result:
                            raise RuntimeError((binary, name, proc.wait(timeout=5)))
                        costs[binary].append(float(result[0]))
                        edges = [list(map(int, t.split(','))) for t in result[1:]]
                        before = scores[binary][name]
                        for x,y,length in expect:
                            # Both real Ride objects have to accept the same top.
                            if any(placed == 2 and abs(top-y*scale)<=3 and
                                   left<=(x+.24*length)*scale and right>=(x+.76*length)*scale
                                   for left,top,right,_,placed in edges):
                                scores[binary][name] += 1
                        if not expect:
                            scores[binary][name] += len(edges)
                        if args.verbose and (scores[binary][name]-before != len(expect) or len(edges)!=len(expect)):
                            print(dpi, w, h, name, binary.name, 'expected', expect, 'observed', edges)
                page.close()
    finally:
        for proc in procs.values():
            proc.stdin.close()
            proc.wait(timeout=5)
    print('seed',args.seed,'layouts',4*args.rounds*len(totals))
    print('Observed:', ' '.join(binary.name for binary in scores))
    for kind,count in totals.items():
        print(kind, ' '.join(str(s[kind]) for s in scores.values()), '/', count)
    for binary in scores:
        print(binary.name,'median per sweep pair (ms)',round(statistics.median(costs[binary]),3))
    if args.check:
        got = scores[args.probes[-1]]
        assert all(got[k] == 0 if not n else got[k]>=n*.88 for k,n in totals.items()),got


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument("probes", type=Path, nargs="+")
    p.add_argument("--seed", type=int, default=34703)
    p.add_argument("--rounds", type=int, default=1)
    p.add_argument("--filled", action="store_true",help="Add nested control groups and labels")
    p.add_argument("--check", action="store_true")
    p.add_argument("--verbose", action="store_true")
    args=p.parse_args()
    with sync_playwright() as pw:
        browser=pw.chromium.launch(channel='msedge',headless=True,args=['--mute-audio'])
        run(browser,args)
        browser.close()
