"""Record submitted Win32 layers of a private --verify process, never the desktop.
The cursor represents the very same client-coordinate message path used below.
"""
import time
import record_world as rw
import world_capture as wc
from record_bean import position
from menu_test import Menu, check, packed, wait
from world_gui_test import right, settings_xy


class PopupLayer(wc.NestSurface):
    def capture(self):
        if not self.pet.owned(self.hwnd):
            return None
        return super().capture()


def aim(s, target, move=None, duration=.32):
    start=s.cursor or target
    def step(t):
        x=min(1,(t+1/wc.FPS)/duration)
        a=x*x*(3-2*x)
        s.cursor=tuple(round(u+(v-u)*a) for u,v in zip(start,target))
        if move:
            move(*s.cursor)
    s.take(duration,step)
    s.cursor=target


def pet_popups(s):
    work=wc.win.monitors()[0]
    x=(work.left+work.right)//2
    p,z=s.pet,s.zy
    position(p,x-286,work.bottom-1)
    position(z,x+106,work.bottom-1)
    wait(lambda:p.m(21) and z.m(21),"both at rest",4)
    s.size=(1024,704)
    s.viewport=rw.View(x-512,work.bottom-660,x+512,work.bottom+44)
    s.cursor=(x-424,work.bottom-204)
    s.take(.42)
    for name,actor in (("Prune",p),("zy",z)):
        aim(s,actor.pos(),duration=.42)
        m=Menu(actor,wait_open=False)
        source=PopupLayer(actor,"Menu")
        s.sources[name]=source
        try:
            s.take(.68)
            def hit(dx,dy):
                r=m.bounds()
                k=m.size()[0]/228
                target=(round(r.left+dx*k),round(r.top+dy*k))
                aim(s,target,lambda x,y:m.send(0x200,0,packed(x-r.left,y-r.top)))
                s.take(.22)
                m.send(0x201,1,packed(target[0]-r.left,target[1]-r.top))
                s.take(.084)
                m.send(0x202,0,packed(target[0]-r.left,target[1]-r.top))
                s.take(.66)
            hit(116,229)
            hit(23,21)
            m.key(27)
            s.take(.55)
            m.dismissed()
        finally:
            s.sources.pop(name).close()
    s.save('pet-menus')


def room(s):
    rw.seated_pair(s)
    r=s._bounds()
    s.size=(864,864)
    s.viewport=rw.View(r.right-824,r.top-88,r.right+40,r.top+776)
    s.cursor=rw.point(s,140,320)
    def aim_at(x,y):
        aim(s,rw.point(s,x,y),lambda a,b:s.mouse(a,b,0x200))
    def touch(x,y):
        aim_at(x,y)
        s.take(.15)
        s.mouse(*s.cursor,0x201)
        s.take(.075)
        s.mouse(*s.cursor,0x202)
        s.take(.55)
    def change(x,y):
        touch(*settings_xy(s,x,y))
    s.take(.5)
    aim_at(68,237)
    right(s)
    s.take(.52)
    s.snapshot('context')
    touch(131,241)
    check(s.pet.m(175)==2,'room settings')
    s.snapshot('settings')
    change(286,86)
    change(136,86)
    change(282,133)
    change(148,180)
    change(282,227)
    change(293,30)
    check(s.pet.m(175)==0,'back to room')
    aim_at(100,209)
    right(s,100,209)
    s.take(.55)
    touch(153,251)
    s.take(.9)
    check(s.pet.m(162)==0,'folded room')
    s.save('decor')


if __name__=='__main__':
    wc.FPS=60
    for run in (pet_popups,room):
        with rw.prepare() as s:
            run(s)
