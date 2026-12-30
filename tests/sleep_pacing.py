"""Sample the two submitted skin layers of an isolated Prune process."""
import sys, time, os, psutil
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
os.environ["PRUNE_OFFSCREEN"]="1"
from record_bean import Session, check, wait
s=Session()
try:
 s.setup(False,limit=72)
 p,z=s.pet,s.zy
 p.cmd(507)
 wait(lambda:p.m(107)==1,"solo cushion",5)
 cpu=psutil.Process(p.proc.pid)
 for name,sec in [("unfold",3.7),("sleep",4.2),("both",4.5),("wake",1.65)]:
  if name=="both":
   z.cmd(606)
   wait(lambda:z.m(107)==2,"cap",4)
   time.sleep(4.3)
  if name=="wake":p.cmd(117)
  old=[p.m(0),z.m(0)];t=time.perf_counter();ts=[[t],[t]];cpu.cpu_percent()
  while time.perf_counter()-t<sec:
   for j,a in enumerate((p,z)):
    n=a.m(0)
    if n!=old[j]:ts[j].append(time.perf_counter());old[j]=n
   time.sleep(.0025)
  for j,st in enumerate(ts):
   gaps=sorted(round(1000*(b-a),2) for a,b in zip(st,st[1:]))
   check(len(gaps)>=2,"frozen actor")
   print(name,j,"hz",round(len(gaps)/sec,2),"p95",gaps[int(.95*(len(gaps)-1))],"max",max(gaps),"ms")
  print("host CPU",round(cpu.cpu_percent()/psutil.cpu_count(),2),flush=True)
finally:s.close()
