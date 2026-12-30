"""Capture the four bedding scenes from the isolated live HWNDs at native speed."""
import os,time
os.environ["PRUNE_OFFSCREEN"]="1"
import record_bean as rb
from record_bean import win,wait,check,duo,Image,ImageDraw
import imageio_ffmpeg as ff
OUT=win.ROOT/'verification'/'matter'/'night'
SCENES=[(102,1,"Prune 和粉绒靠枕"), (103,2,"zy 的星星睡帽"),
        (91,3,"两个人的李子沙发"), (104,4,"躲进大睡帽")]
def frames(s,ticket,kind,name):
    p,z=s.pet,s.zy
    p.m(1)
    both=kind>2
    actor=z if kind==2 else p
    check(p.m(104,ticket),"schedule bedtime")
    wait(lambda:actor.m(107)==kind,name,9)
    origin=p.pos(),z.pos()
    props="BlueCap" if kind==2 else "Bed"
    use=(["Body"] if kind==1 else ["Zy"] if kind==2 else ["Body","Zy"])+[props]
    shots=[]
    first=time.perf_counter()
    seen=set()
    for n in range(30*9):
        target=first+n/30
        time.sleep(max(0,target-time.perf_counter()))
        if n==222:p.cmd(duo.WAKE)
        layers=[s.sources[c].grab() for c in use]
        if not n%8 and n<222:
            check(actor.m(107)==kind and actor.m(5)==7 and not z.m(38),"sleep or gait")
            if both:check(z.m(5)==7,"missing co-sleeper")
            check((p.pos(),z.pos())==origin,"sliding sleeper")
        if layers[-1]:seen.add(layers[-1].generation)
        shots.append(rb.Sample([l for l in layers if l],name,None))
    check(not s.sources[props].front() and actor.m(107)==0,"stale bedding after wake")
    check(len(seen)>55,"frozen prop")
    print("PASS",name,"still at",origin,"prop frames",len(seen),"awake, no stale bedding",flush=True)
    return shots
def main():
    check(win.set_dpi(-4),"DPI")
    s=rb.Session()
    writer=None
    try:
        s.setup(True,limit=178)
        p=s.pet
        check(p.m(106),"bed channels")
        s.sources["Bed"]=rb.Surface(p,"Bed",title="Prune.Bed")
        s.sources["BlueCap"]=rb.Surface(p,"BlueCap",title="Prune.BlueCap")
        OUT.mkdir(parents=True,exist_ok=True)
        path=OUT/'night.mp4'
        writer=ff.write_frames(str(path),rb.VIDEO,fps=30,codec='libx264',quality=None,
               macro_block_size=1,output_params=['-an','-crf','15','-threads','4','-movflags','+faststart'])
        writer.send(None)
        sheet=Image.new("RGB",(4*378,4*252),"#f8f6f5")
        for i,(ticket,kind,name) in enumerate(SCENES):
            shots=frames(s,ticket,kind,name)
            boxes=[rb.bounds(sh) for sh in shots]
            l,r=min(b[0] for b in boxes),max(b[2] for b in boxes)
            top=min(b[1] for b in boxes)
            mid=(l+r)*.5
            scale=min(344/s.unit,1060/(r-l),465/(s.floor-top))
            for n,shot in enumerate(shots):
                image=rb.compose(shot,mid,scale,s.floor)
                writer.send(image.tobytes())
                keys=[32,64,95,205]
                if n in keys:
                    x,y=378*keys.index(n),252*i
                    sheet.paste(image.crop((50,12,1230,573)).resize((376,179),Image.Resampling.LANCZOS),(x,y+18))
                    rb.focus.text(ImageDraw.Draw(sheet),(x+187,y+220),name+"    "+format(n/30,".1f")+" s",16,"#504356","cn","mm")
            sheet.save(OUT/"night.png")
            del shots
        writer.close()
        writer=None
        count,duration=ff.count_frames_and_secs(str(path))
        check(count==1080,"lost frames")
        print("PASS",count,duration)
    finally:
        if writer:writer.close()
        s.close()
if __name__=="__main__": main()
