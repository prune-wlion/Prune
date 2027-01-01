"""Live independent sizing, sleep triggers, first manual wake and nap teardown."""
import sys,time,os
from windows_test import check,wait,ROOT,passed
sys.path.insert(0,str(ROOT/'tools'))
from record_bean import Session,Surface,position,duo,win,Sample,bounds,compose,Image
from PIL import ImageDraw
def test(s):
    p,z=s.pet,s.zy
    check(p.m(106),"bed channels")
    bed=s.sources['Bed']=Surface(p,"Bed",title="Prune.Bed")
    panel=Image.new('RGB',(1160,720),'#e9e6ee')
    center=win.monitors()[0].right//2
    for j,(a,b) in enumerate([(32,32),(32,144),(144,32)]):
        for i,slot in enumerate([91,104]):
            p.m(1)
            p.cmd(200+a)
            z.cmd(2000+b)
            h,k=p.m(7),z.m(7)
            d=int(h*.53+k*.76+.99)
            position(p,center+d//2,s.floor-1)
            position(z,center+d//2-d,s.floor-1)
            p.m(1)
            wait(lambda:p.m(21) and z.m(21),"land")
            p.m(104,slot)
            wait(lambda:p.m(107)==i+3,"sleep prop",8)
            xy=p.pos(),z.pos()
            wait(lambda:p.m(108)>=6350,"settle",9)
            check(p.m(5)==7==z.m(5) and not z.m(38) and xy==(p.pos(),z.pos()),"walking during nap")
            check(bed.front(),"new prop hidden")
            # The foreground mapping has a 512 px height cap. Large tests
            # verify placement in the live window independently of capture.
            if max(h,k)<221:
                shot=Sample([s.sources[name].grab() for name in ("Body","Zy","Bed")],"",None)
                check(all(shot.layers),"empty prop")
                l,t,r,bottom=bounds(shot)
                frame=compose(shot,(l+r)*.5,min(1070/(r-l),452/(s.floor-t)),s.floor)
                panel.paste(frame.crop((50,2,1230,570)).resize((498,238)),(i*580,j*240))
            z.click()
            wait(lambda:z.m(5)==8 and not bed.front(),"remove shared prop",2)
            time.sleep(.26)
            check(p.m(5)==7 and not p.m(107),"partner restarted the getting-ready animation")
            p.cmd(duo.WAKE)
            wait(lambda:not p.m(107) and not z.m(107),"all props removed",3)
            passed(f"Shared {i+3} at {a}/{b} DIP, zero drift, one click wakes zy alone")
    (ROOT/'verification/hidden').mkdir(exist_ok=True,parents=True)
    if max(h,k)<221:panel.save(ROOT/'verification/hidden/ratios.png')

if __name__=='__main__':
    check(win.set_dpi(-4),"DPI")
    s=Session()
    try:
        s.setup(True,limit=120)
        test(s)
    finally:s.close()
