"""Run a local Edge sidebar through sparse GDI sampling and two live Ride objects.
The page and tab are test-owned. We neither open a website nor read a user window.
"""
import argparse
import io
import struct
import subprocess
from pathlib import Path

from PIL import Image
from playwright.sync_api import sync_playwright

HTML = """<!doctype html><style>
*{box-sizing:border-box} body{margin:0;background:#0d1117;color:#c9d1d9;
font:14px Arial;min-height:1460px} aside{position:absolute;width:296px;top:335px;right:9%}
section{border-top:1px solid #30363d;height:110px;padding:20px 0}
strong{display:block;margin-bottom:17px;font-size:16px}main{position:absolute;left:4%;top:150px;
width:58%;border:1px solid #30363d;border-radius:7px}div{padding:10px;border-bottom:1px solid #30363d}
</style><main></main><aside></aside>
<script>
for(let i=0;i<9;i++)document.querySelector('main').innerHTML+='<div>Project file '+i+'</div>';
for(const label of ['About','Releases','Packages','Contributors','Languages','Links'])
 document.querySelector('aside').innerHTML+='<section><strong>'+label+'</strong>Example</section>';
</script>"""

def check(browser, exe, dpi, width, size):
    zoom = dpi / 96
    page = browser.new_page(viewport={'width':width, 'height':942},
                            device_scale_factor=zoom, offline=True)
    page.set_content(HTML)
    # Only the assertion and initial placement use the DOM.
    positions = page.locator("section").evaluate_all(
        "(els)=>[els[2],els[4]].map((e,i)=>[e.offsetLeft + e.offsetParent.offsetLeft + (i?172:99),e.offsetTop+e.offsetParent.offsetTop])")
    fixed = [0]*12
    moving = [3,9,18,35,56,83,107,126,117,87,41,13,0]
    sequence = fixed+moving+[0]*5+[None]
    ground = {}
    last = None
    with subprocess.Popen([str(exe),'--seams','--race'],stdin=subprocess.PIPE,stdout=subprocess.PIPE) as run:
        try:
            for n,offset in enumerate(sequence):
                if offset is None:
                    page.locator('section').nth(2).evaluate("e=>e.style.borderTopColor='transparent'")
                if offset != last:
                    page.evaluate("y=>window.scrollTo(0,y||0)", offset)
                    with Image.open(io.BytesIO(page.screenshot())) as shot:
                        w,h = shot.size
                        pixels = shot.convert("RGBA").tobytes("raw","BGRA")
                    last = offset
                scroll = page.evaluate("()=>window.scrollY")
                points = [v for x,y in positions for v in (round(x*zoom),round((y-scroll)*zoom))]
                run.stdin.write(struct.pack('8i',w,h,dpi,*points,size)+pixels)
                run.stdin.flush()
                fields = run.stdout.readline().split()
                if len(fields)!=11:
                    raise RuntimeError((dpi,n,fields))
                for pet,col in [('Prune',2),('zy',6)]:
                    target,detected,riding,actual = map(int,fields[col:col+4])
                    if not n:
                        ground[pet] = riding
                    if offset is None and pet=='Prune':
                        assert not detected and not riding, (dpi,n,pet,fields)
                    else:
                        assert detected==riding==ground[pet] and riding and abs(actual-target)<=2, (dpi,n,pet,fields)
        finally:
            run.stdin.close()
            run.wait(timeout=10)
            page.close()
    assert run.returncode==0
    print('PASS', dpi, 'DPI, viewport',width,'size',size,'frames',len(sequence),
          'both settled, scrolled, reversed, original support removed',flush=True)

if __name__=='__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('exe', type=Path)
    parser.add_argument('--stress', action='store_true', help='Vary DPI, viewport, and both pet sizes')
    args = parser.parse_args()
    with sync_playwright() as pw:
        browser=pw.chromium.launch(channel="msedge",headless=True,args=["--mute-audio"])
        cases = [(144,1707,48),(96,1366,48),(120,1536,48),(192,1280,64),(96,1920,48)]
        if args.stress:
            cases.extend((dpi, width, size) for size in (32,48,64,80,96,128,144)
                         for dpi,width in ((96,1280),(120,1536),(144,1707),(192,1600)))
        try:
            for case in dict.fromkeys(cases):
                check(browser, args.exe, *case)
        finally:
            browser.close()
