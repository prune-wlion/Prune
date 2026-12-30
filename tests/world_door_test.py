"""Real resident navigation, invitation and independently sampled door gestures."""
from world_gui_test import WorldSession, inside, wait, check, right, os, time, settle
from world_orbit_test import move, win, rect

def verify():
    os.environ["PRUNE_WORLD_TEST_SLOT"]=str(time.time_ns()%4000000000)
    with WorldSession() as s:
        p,z=s.pet,s.zy
        if p.m(26):p.cmd(112)
        s.open()
        inside(s,p,160,356)
        inside(s,z,271,358)
        work=win.monitors()[0]
        move(s,work.left+3,work.top+67)
        settle(s,0)
        check(p.m(199)==-1,"left dock")
        grip=rect(s)
        p.cmd(112)
        check(p.m(26)==1,"autonomous")
        check(p.m(178),"quiet invitation fixture")
        wait(lambda:p.m(208)>0,"residents walk to doorway",19)
        check(p.m(208) in (*range(11,16),*range(36,46)), "both participants reached door before joint action")
        wait(lambda:p.m(209)>2300,"peek")
        print("invitation",p.m(208),p.m(164),z.m(164),flush=True)
        shot=s.grab()
        k=shot.height/432
        a=shot.crop((0,0,shot.width,int(255*k))).getchannel("A").getbbox()
        check(a and a[2]<=int(12*k)+1 and a[3]>240*k, "vine must stay, no extra frame")
        check(p.m(231)==int(p.m(208) in (12,15,36,38,40,42,44)), "first visitor owns the door")
        check(not p.m(162) and rect(s)[0]==grip[0],"the room remains stowed")
        s.snapshot("invited")
        wait(lambda:not p.m(208) and rect(s)==grip,"door closed independently",8)
        check(p.m(198)==3,"residents remained home")
        print("PASS left edge invitation walked to door, duet, unchanged room and closed grip")
if __name__=="__main__":
    verify()
