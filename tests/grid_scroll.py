"""Optional production scanner -> observer -> graph -> two native riders.
No user browser, user screen, pointer or key automation. The only page that
moves is a new isolated headless fixture. Report coordinates and counts only.
"""
import argparse
import math
import subprocess
import struct
import statistics
import io
from pathlib import Path
from PIL import Image
from playwright.sync_api import sync_playwright
from grid_probe import GEOMETRY,fixture

def run(browser,args,site):
    w,h=1600,970
    scale=args.dpi/96
    page=browser.new_page(viewport=dict(width=w,height=h),device_scale_factor=scale,offline=not site)
    if site:
        page.route("**/*",lambda r:r.abort() if r.request.resource_type=='media' else r.continue_())
        response=page.goto('https://www.bilibili.com/',wait_until='domcontentloaded',timeout=24000)
        if not response or response.status!=200: raise RuntimeError("public home unavailable")
        page.wait_for_timeout(3000)
    else:
        page.set_content(fixture(7,6,10,True,0))
    boxes=page.evaluate(GEOMETRY)
    candidates=sorted(b for b in boxes if 380*scale<b[1]<550*scale and b[2]<(w-300)*scale)
    if len(candidates)<2:raise RuntimeError("No complete pair")
    a,b=candidates[:2]
    film=args.film if not site else None
    if film:a,b=candidates[1:3]
    print('public' if site else 'local',a,b,flush=True)
    trajectory=[0,0,2,5,10,18,29,43,61,82,111,142,175,205,231,248,258,262,263,263,
                259,248,227,199,156,104,66,38,22,13,6,2,0,0]
    if args.stress:
        # Several changes of direction while the overlay is near the
        # preceding edge, followed by two near-row-length displacements.
        trajectory += [6,19,40,65,92,113,122,121,110,90,75,34,4,0,53,154,225,
                       190,148,69,7,14,37,81,153,210,219,204,166,87,22,1,0,
                       121,22,142,181,17,61,47,42,42,42,42,42,94,152,84,0]
    if not site:trajectory += [99,184,77,0,100,200,300,400,500,600]
    else:trajectory += [113,200,315,420,500,600]
    cmd=[str(args.exe)]
    if args.race:cmd.append("--race")
    if film:
        # Only the synthetic local layout may be rendered/exported.
        import imageio_ffmpeg
        cmd.append('--film')
        trajectory=[round(130*(1-math.cos(2*math.pi*max(0,min(1,(n-13)/132)))))
                    for n in range(164)]
        video=imageio_ffmpeg.write_frames(str(film),(w,h),fps=40,pix_fmt_in='bgra',
            pix_fmt_out='yuv420p',macro_block_size=1,
            output_params=['-vf','crop=848:640:48:0','-threads','3','-preset','veryfast','-crf','16'])
        video.send(None)
    rows=[]
    with subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE) as proc:
        for pos in trajectory:
            page.evaluate("y=>window.scrollTo(0,y)",pos)
            page.wait_for_timeout(34)
            actual=round(page.evaluate("window.scrollY")*scale)
            im=Image.open(io.BytesIO(page.screenshot())).convert('RGBA')
            proc.stdin.write(struct.pack('8i',*im.size,args.dpi,(a[0]+a[2])//2,a[1]-actual,
                             (b[0]+b[2])//2,b[1]-actual,args.size)+im.tobytes('raw','BGRA'))
            proc.stdin.flush()
            line=proc.stdout.readline().decode().strip()
            if not line:raise RuntimeError((len(rows),proc.wait(timeout=4)))
            rows.append(line)
            if film:
                pixels=proc.stdout.read(w*h*4)
                if len(pixels)!=w*h*4:raise RuntimeError(proc.poll())
                video.send(pixels)
            im.close()
        proc.stdin.close()
        proc.wait()
    if film:video.close()
    page.close()
    if args.out and not film:args.out.with_suffix('.public.txt' if site else '.local.txt').write_text('\n'.join(rows)+'\n')
    for actor,slot in (('Prune',2),('zy',6)):
        values=[tuple(map(int,r.split()[slot:slot+4])) for r in rows]
        checks=[abs(y-target) if seen==owner and owner==values[0][2] and owner else 999
                for target,seen,owner,y in values if target>=150*scale]
        print(actor,'within 3px',sum(v<=3 for v in checks),'/',len(checks),'max error',max(checks),
              'released',('n/a' if film else values[-1][2]==0),'first issue',next((i for i,v in enumerate(checks) if v>3),'-'),flush=True)
    print('median ms',statistics.median(float(r.split()[-1]) for r in rows))
    for row in rows:
        for slot in (2,6):
            target,seen,owner,y=map(int,row.split()[slot:slot+4])
            original=int(rows[0].split()[slot+2])
            if target>=150*scale: assert seen==owner==original and owner and abs(y-target)<=3,row
            if target<=0: assert owner==0,row
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('exe',type=Path)
    parser.add_argument('--race',action='store_true',help='Stagger compositor passes and interleave structural refreshes')
    parser.add_argument('--stress',action='store_true',help='Include reversals, pauses and fast row changes')
    parser.add_argument('--public',action='store_true')
    parser.add_argument('--out',type=Path)
    parser.add_argument('--film',type=Path,help='Also render the local test grid only, on a separate run')
    parser.add_argument('--size',type=int,default=48,help='Pet height in device-independent pixels')
    parser.add_argument('--dpi',type=int,choices=[96,120,144,192],default=96)
    args=parser.parse_args()
    if args.stress and args.film:parser.error("Use --stress separately from --film")
    if args.film and args.dpi!=96:parser.error("The fixed film composition uses the 96 DPI test layout.")
    with sync_playwright() as pw:
        browser=pw.chromium.launch(channel="msedge",headless=True,args=['--mute-audio'])
        if args.public:run(browser,args,True)
        run(browser,args,False)
        browser.close()
