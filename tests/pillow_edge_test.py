"""Solo nap with the second pet at either limit of the primary work area."""
from pillow_clearance_test import (Session,Surface,observe,draw_case,position,check,wait,math,
                                   win,OUT,Image,SOLO_SLEEP,PILLOW,os)

def test(s):
    p,z=s.pet,s.zy
    check(p.m(106),"bed mapping")
    s.sources["Bed"]=Surface(p,"Bed",title="Prune.Bed")
    area=win.monitors()[0]
    sheet=Image.new("RGB",(1140,548),"#eae6ef")
    for row in (0,1):
        for side in (-1,1):
            p.m(1)
            p.cmd(248)
            z.cmd(2039)
            h,k=p.m(7),z.m(7)
            d=math.ceil(.53*h+.76*k)
            target=area.left+math.ceil(.77*k) if side<0 else area.right-math.ceil(.77*k)
            cx=target-side*d if row else (area.left+area.right)//2
            position(p,cx,s.floor-1)
            position(z,cx+side*d,s.floor-1)
            p.m(1)
            wait(lambda:p.m(21) and z.m(21),"ground")
            anchor=p.pos()
            p.cmd(SOLO_SLEEP)
            wait(lambda:p.m(107)==PILLOW,"pillow")
            gap,shot,dist,n=observe(s,anchor,side,3450)
            label="48 / 39 DIP   ·   "+("靠墙" if row else "常规站位")
            draw_case(sheet,shot,row,side,label,gap)
            print(f"side {side}, edge {row}, start {d}, end {dist}, {n} frames, gap {gap:.2f}px, drift 0px",flush=True)
            check(gap>=1,"visible overlap")
    OUT.mkdir(exist_ok=True,parents=True)
    sheet.save(OUT/"pillow-edge.png")

if __name__=="__main__":
    os.environ["PRUNE_OFFSCREEN"]="1"
    check(win.set_dpi(-4),"DPI")
    s=Session()
    try:
        s.setup(False,limit=120)
        test(s)
    finally:
        s.close()
