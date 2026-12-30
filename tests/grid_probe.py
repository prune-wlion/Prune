"""Opt-in, anonymous headless Edge integration check. No personal profiles,
screen reads, saved images, OCR, selectors tied to a site, or product hooks.
Use --public only to include a live network test of the public homepage.
"""
import argparse
import io
import json
from pathlib import Path
import statistics
import struct
import subprocess
from PIL import Image
from playwright.sync_api import sync_playwright

GEOMETRY = """() => {
 let rects=[];
 for(let e of document.querySelectorAll('img,canvas')){
   if(e.tagName=='IMG'&&(!e.complete||!e.naturalWidth))continue;
   let r=e.getBoundingClientRect();
   if(r.width<105||r.height<60||r.width/r.height<1.5||r.width/r.height>1.9||r.width>innerWidth*.65||r.left<1||r.right>=innerWidth||
      r.top<52||r.bottom>innerHeight-6)continue;
   // Exclude offscreen carousel slides and covered boxes.
   let cx=r.left+r.width/2, cy=r.top+r.height/2;
   let front=document.elementFromPoint(cx,cy);
   if(!front||!e.parentElement.parentElement.contains(front))continue;
   if(Array.from([r.left+10,r.right-10]).some(x=>{
      let p=document.elementFromPoint(x,r.top+8);
      return !p||!e.parentElement.parentElement.contains(p)
   }))continue;
   rects.push([r.left,r.top,r.right,r.bottom].map(x=>Math.round(x*devicePixelRatio)));
 }
 return rects;
}"""
def fixture(columns, gutter, radius, dark, stagger):
    return """<meta charset=utf-8>
    <style>body{margin:84px 32px;display:grid;grid-template-columns:repeat(%d,1fr);
    background:%s;gap:26px %dpx;color:%s;font:15px system-ui}canvas{width:100%%;
    display:block;aspect-ratio:16/9;border-radius:%dpx;margin-bottom:9px}</style>
    <script>
    onload=()=>{
     for(let k=0;k<%d;k++){
      let cell=document.createElement("div"),v=document.createElement("canvas");
      cell.style.transform='translateY('+(k%%3)*%d+'px)';
      v.width=384;v.height=216;let c=v.getContext("2d");
      let g=c.createLinearGradient(0,10,320,164);
      for(let j=0;j<3;j++)g.addColorStop(j*.5,'hsl('+((k*73+60*j)%%360)+',48%%,'+(24+j*28)+'%%)');
      c.fillStyle=g;c.fillRect(0,0,384,216);
      for(let j=1;j<17;j++){
       c.fillStyle='hsla('+((j*29+k*93)%%360)+',60%%,70%%,.6)';
       c.beginPath();c.arc((j*109+k*7)%%384,(j*31+k*213)%%216,4+j*2,0,7);c.fill()
      }
      c.fillStyle='rgba(0,0,0,.55)';c.fillRect(0,183,384,33);
      c.fillStyle='#fff';c.font='18px system-ui';c.fillText("01:25",310,205);
      cell.append(v,document.createTextNode("Prune · Little World "+(k+1)));
      document.body.appendChild(cell)
     }
    }
    </script>"""%(columns,'#151515' if dark else '#fff',gutter,'#dadada' if dark else '#191919',radius,columns*8,stagger)

def run(args):
    procs=[subprocess.Popen([str(exe)],stdin=subprocess.PIPE,stdout=subprocess.PIPE) for exe in args.exe]
    scores=[[] for _ in procs]
    def check(page,label,scale=1):
        boxes=page.evaluate(GEOMETRY)
        if not boxes:
            print(label,'no complete candidates',flush=True)
            return
        # This page belongs to the isolated test browser. A frame lives
        # in memory only while comparing all binaries on identical input.
        im=Image.open(io.BytesIO(page.screenshot())).convert('RGBA')
        raw=im.tobytes('raw','BGRA')
        for exe,p,results in zip(args.exe,procs,scores):
            mask=[0]*5
            if args.pet:
                l,t,r,b=boxes[len(boxes)//2]
                cx=(l+r)//2
                mask=[1,cx-70,t-111,cx+70,t+26]
            p.stdin.write(struct.pack('8i',*im.size,int(96*scale),*mask)+raw)
            p.stdin.flush()
            line=p.stdout.readline().split()
            if not line: raise RuntimeError(p.poll())
            cards=[list(map(int,t.split(b','))) for t in line[1:]]
            def fit(a,b):
                return max(abs(x-y) for x,y in zip(a[:3],b[:3]))<=3*scale and a[-1]==2
            misses=[b for b in boxes if not any(fit(a,b) for a in cards)]
            extra=[a for a in cards if not any(fit(a,b) for b in boxes)]
            bridges=sum(sum(a[0]<b[0]+5 and a[2]>b[2]-5 and abs(a[1]-b[1])<4 for b in boxes)>1 for a in cards)
            row=dict(label=label,available=len(boxes),both=len(boxes)-len(misses),bridges=bridges,
                     ms=float(line[0]),other=len(extra))
            results.append(row)
            print(exe.stem,label,f"{row['both']}/{len(boxes)}",f"bridges={bridges}",f"other={len(extra)}",line[0].decode(),flush=True)
            if args.verbose: print('miss',misses,'other',extra,flush=True)
        im.close()
    try:
        with sync_playwright() as pw:
            browser=pw.chromium.launch(channel="msedge",headless=True,args=['--mute-audio'])
            if args.public:
                page=browser.new_page(viewport=dict(width=1600,height=970))
                page.route("**/*",lambda r:r.abort() if r.request.resource_type=='media' else r.continue_())
                response=page.goto("https://www.bilibili.com/",wait_until='domcontentloaded',timeout=22000)
                if not response or response.status!=200: raise RuntimeError("public home unavailable")
                page.wait_for_timeout(2900)
                for width,height in [(1600,970),(1366,768),(1920,1080),(1705,970)]:
                    page.set_viewport_size(dict(width=width,height=height))
                    for pos in (0,385,740):
                        page.evaluate("y=>window.scrollTo(0,y)",pos)
                        page.wait_for_timeout(850)
                        check(page,f"home-{width}-{pos}")
                page.close()
            if not args.public or args.all:
                for cols,gap,radius,stagger,w,h,scale in [
                    (5,10,9,0,1511,940,1),(4,14,16,0,1330,836,1.25),
                    (6,7,6,6,1546,951,1.5),(7,6,10,0,1550,974,1),
                    (3,22,16,0,1080,895,2),(4,8,0,3,982,830,1),
                    (8,9,8,0,1660,1010,1),(6,12,8,0,1200,803,1.25)]:
                    page=browser.new_page(viewport=dict(width=w,height=h),device_scale_factor=scale,offline=True)
                    page.set_content(fixture(cols,gap,radius,cols%2,stagger))
                    check(page,f"fixture-{cols}-{gap}-{scale}",scale)
                    page.close()
            browser.close()
    finally:
        for exe,p,rows in zip(args.exe,procs,scores):
            p.stdin.close()
            p.wait()
            if not rows: continue
            print(exe.stem,'both',sum(x['both'] for x in rows),'/',sum(x['available'] for x in rows),
                  'bridges',sum(x['bridges'] for x in rows),'median ms',statistics.median(x['ms'] for x in rows))
        if args.out:args.out.write_text(json.dumps(scores,indent=2),encoding="utf8")
if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument('exe',type=Path,nargs='+')
    for flag in ('public','verbose','all','pet'):parser.add_argument('--'+flag,action='store_true')
    parser.add_argument('--out',type=Path)
    run(parser.parse_args())
