"""Hold one rendered pet near the other, measuring their submitted layers only.

Use PRUNE_TEST_BUILD=1 to exercise build/Prune.exe. The optional --video path
saves the two actual layers on a neutral background, including the approach.
"""
import argparse
import os
from pathlib import Path
import time

import numpy as np
from PIL import Image
from discovery_window_test import Session, DOWN, MOVE, UP, position, win, check, wait


def gap(a,b):
    # The orb is the only green mesh. Measure its outside against the nearest
    # opaque zy pixel in the matching scanline, independent of window order.
    rgb=np.asarray(a.image).astype('int16')
    green=(rgb[:,:,1]>rgb[:,:,0]+14)&(rgb[:,:,1]>rgb[:,:,2]+33)&(rgb[:,:,3]>175)
    solid=np.asarray(b.image)[:,:,3]>160
    ans=np.inf
    for row in np.nonzero(green.any(axis=1))[0]:
        y=row+a.y-b.y
        if 0<=y<len(solid) and solid[y].any():
            gx=np.flatnonzero(green[row])+a.x
            zx=np.flatnonzero(solid[y])+b.x
            ans=min(ans,max(gx[0]-zx[-1],zx[0]-gx[-1])-1)
    return ans


def exercise(s,output):
    s.setup(True,limit=160 if output else 86)
    p,z=s.pet,s.zy
    hp,hz=p.m(7),z.m(7)
    area=win.monitors()[0]
    center=(area.left+area.right)//2
    clip=None
    if output:
        import imageio_ffmpeg as ff
        clip=ff.write_frames(str(output),(672,384),fps=48,codec='libx264',quality=9,
                             macro_block_size=16,ffmpeg_log_level='error')
        clip.send(None)
    try:
        for bean,side in [(True,1),(False,-1),(True,-1),(False,1)]:
            visitor,host=(z,p) if bean else (p,z)
            sign=side if bean else -side
            x0=center-sign*round(.57*hp)
            position(visitor,x0+sign*round(2.35*hp),s.floor-1)
            position(host,x0,s.floor-1)
            wait(lambda:p.m(21) and z.m(21),'grounded before gesture')
            p.m(1)
            time.sleep(.38)
            x,y=host.pos()
            before=visitor.pos()
            target=(x+sign*round(.604*hp+.666*hz),y-round(.13*hp))
            best=np.inf
            advances=0
            previous=0
            visitor.mouse(DOWN,before)
            try:
                start=time.perf_counter()
                frame=0
                while True:
                    elapsed=time.perf_counter()-start
                    if elapsed>=2.6:break
                    u=min(1.,elapsed/.46)
                    t=u*u*(3-2*u)
                    if u<1 or visitor.pos()!=target:
                        visitor.mouse(MOVE,tuple(round(a+(b-a)*t) for a,b in zip(before,target)))
                    stage=p.m(407)
                    if u<.985:check(stage==0,'fast pass must not arm')
                    if stage>0 and not previous:advances+=1
                    previous=stage
                    if clip or 605<=stage<=697:
                        plum,zy=[s.sources[k].grab() for k in ('Body','Zy')]
                        if 605<=stage<=697:
                            best=min(best,abs(gap(plum,zy)))
                        if clip:
                            canvas=Image.new('RGB',(672,384),(245,238,232))
                            for part in [zy,plum]:
                                canvas.paste(part.image,(336+part.x-center,288+part.y-s.floor),part.image)
                            while frame<=elapsed*48:
                                clip.send(canvas.tobytes())
                                frame+=1
                    time.sleep(.005)
                print('visitor', 'zy' if bean else 'prune', 'side',side,'gap',best, 'px','approaches',advances, flush=True)
                check(advances==1 and not previous,'one exchange per drag')
                check(best<=max(2,hp*.04),'missed contact')
                check(visitor.pos()==target and host.pos()==(x,y),'no anchor drift')
            finally:
                visitor.mouse(UP,target)
            time.sleep(.56)
        print('PASS isolated palm contact with either visitor on both sides')
    finally:
        if clip:clip.close()


if __name__=='__main__':
    args=argparse.ArgumentParser(description=__doc__)
    args.add_argument('--video',type=Path)
    os.environ['PRUNE_OFFSCREEN']='1'
    check(win.set_dpi(-4),'DPI')
    session=Session()
    try:exercise(session,args.parse_args().video)
    finally:session.close()
