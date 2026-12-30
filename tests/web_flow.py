"""Render an offline test document in a fresh headless Edge process.
No network resources, browser profile, user pages or global input.
Build tests/web_flow.cpp with the same core objects and libraries as Prune.
Run python tests/web_flow.py build/p6/web_flow.exe
"""
import io
import math
from pathlib import Path
import struct
import subprocess
import sys
import imageio_ffmpeg
from PIL import Image
from playwright.sync_api import sync_playwright

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/"verification/interior6"
OUT.mkdir(exist_ok=True,parents=True)
W,H=1705,970
HTML="""<!doctype html><style>
*{box-sizing:border-box} body{margin:0;background:#101010;color:#eee;font:22px Segoe UI,sans-serif;height:2000px}
header{position:fixed;top:0;left:0;right:0;height:85px;background:#212122;z-index:1;border-bottom:1px solid #434345;padding:24px 339px;letter-spacing:1px}
header span{float:right;color:#bab6bf;font-size:18px}
main{position:absolute;top:299px;left:142px;display:grid;gap:16px 32px;grid-template-columns:328px 688px 328px}
section{background:#1b1b1b;color:#fafafa;border-radius:23px;border:1px solid #292929;height:412px;padding:25px;position:relative;overflow:hidden}
b{font-size:23px;line-height:1.6}label{display:block;font-size:17px;color:#bbb;margin-bottom:14px}
i{display:block;width:100%;height:148px;margin:24px 0;border-radius:17px;background:linear-gradient(25deg,#2d403e,#627672)}
section:nth-child(2){background:#000;display:flex;justify-content:end;flex-direction:column}
section:nth-child(2) b{font-size:32px;letter-spacing:1px}
section:nth-child(2) label{color:#ccc}
canvas{position:absolute;top:0;left:222px}
aside{width:40px;height:40px;display:inline-block;border-radius:12px;background:#333;margin:4px}
footer{position:absolute;bottom:14px;text-align:center;width:100%;font-size:20px;color:#aaa}
</style>
<header>Prune　 /　 卡片上的小旅行 <span>Edge　 ·　 本地滚动测试</span></header>
<main>
<section><label>01　/　读一读</label><b>窗台上的一片叶子</b><i></i>晨间观察</section>
<section><canvas width=248 height=255></canvas><label>02　/　探索</label><b>小李子与豆豆章鱼</b><p>沿着卡片的边缘，找一找对方。</p><footer>●　○　○</footer></section>
<section><label>03　/　颜色</label><b>安静的海岸线</b><i style="background:linear-gradient(145deg,#875748,#462830)"></i>傍晚的颜色</section>
<section>04</section><section>05</section><section>06</section></main>
<script>
const g=document.querySelector('canvas').getContext('2d');
let seed=21;
for(let i=0;i<7000;i++){
 seed=(seed*16807)%2147483647;let x=seed%248;
 seed=(seed*16807)%2147483647;let y=seed%255;
 let b=100+Math.cos(x*.05+y*.03)*35+Math.sin(x*.06)*18;
 if ((x-119)**2+(y-105)**2>115**2 && y>15) continue;
 g.fillStyle='rgb('+b+','+(.7*b)+','+(b+33)+')';
 g.fillRect(x,y,6,6);
}
g.fillStyle='#ffe0b3';g.beginPath();g.arc(132,101,40,0,Math.PI*2);g.fill();
for(let i=0;i<3;i++){
 g.beginPath();g.moveTo(0,270);
 for(let x=0;x<248;x++)g.lineTo(x,146+21*i+Math.sin(x/48+2*i)*17+Math.cos(x/28+3*i)*6);
 g.lineTo(248,270);g.fillStyle=['#554466','#29273a','#100f17'][i];g.fill();
}
</script>"""

def run():
    with sync_playwright() as pw:
        browser=pw.chromium.launch(channel='msedge',headless=True,args=['--disable-background-networking','--no-first-run'])
        print("Isolated MS Edge", browser.version,flush=True)
        page=browser.new_page(viewport=dict(width=W,height=H),offline=True)
        page.set_content(HTML)
        proc=subprocess.Popen([sys.argv[1]],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
        video=imageio_ffmpeg.write_frames(str(OUT/'edge-flow.mp4'),(W,H),fps=30,
            pix_fmt_in='bgra',pix_fmt_out='yuv420p',macro_block_size=1,
            output_params=['-vf','crop=1104:820:294:0','-preset','veryfast','-crf','17'])
        video.send(None)
        last=None
        try:
            for n in range(207):
                # Both directions. Fixed toolbar position must stay unchanged.
                dy=round(69*(1-math.cos(2*math.pi*max(0,min(1,(n-18)/108)))))
                if dy!=last:
                    y=page.evaluate("y=>{window.scrollTo(0,y);return document.querySelector('section:nth-child(2)').getBoundingClientRect().top}",dy)
                    im=Image.open(io.BytesIO(page.screenshot())).convert("RGBA")
                    data=im.tobytes('raw','BGRA')
                proc.stdin.write(struct.pack("ii",int(y),dy!=last))
                if dy!=last:proc.stdin.write(data)
                proc.stdin.flush()
                last=dy
                pixels=proc.stdout.read(W*H*4)
                if len(pixels)!=W*H*4:
                    im.save(ROOT/'build/p6/fixture-error.png')
                    raise RuntimeError((n,proc.wait()))
                video.send(pixels)
                if n in (4,26,69,119,173):
                    Image.frombytes('RGBA',(W,H),pixels,'raw','BGRA').convert("RGB").crop((294,0,1398,820)).save(OUT/f'edge-{n}.png')
            proc.stdin.close()
            assert proc.wait(timeout=5)==0
        finally:
            video.close()
            if proc.poll() is None:proc.terminate()
            browser.close()
if __name__=='__main__':run()
