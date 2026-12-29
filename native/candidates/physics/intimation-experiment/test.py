"""One-axis ledge grab during a jump. Run with Python 3.10+ in an empty folder."""
import random, csv, time, math, statistics, platform
N=36
dt=1/60
def cases():
 r=random.Random(451)
 for group in ('stationary','early','late','very late'):
  for i in range(2500):
   x=r.uniform(-.2,.2)
   start=r.randint(*{'stationary':(0,0),'early':(2,8),'late':(15,21),'very late':(25,29)}[group])
   shift=0 if not start else r.choice([-1,1])*r.uniform(0,.145)
   if abs(x+shift)>.3: shift=-shift
   yield group,x,start,shift
def handle(x,start,shift,i):
 return x+shift*min(1,max(0,(i-start)/5))
def simulate(case,model,trace=None):
 group,x,start,shift=case
 pos=vel=peak=effort=0.
 deadline=N
 for i in range(N+9):
  if i==N and model in ("extend", "extend61") and (abs(pos-handle(x,start,shift,i))>.02 or abs(vel)>.15): deadline=N+9
  if i==deadline: break
  seen=handle(x,start,shift,i)
  if model=='locked': goal=x
  elif isinstance(model,int): goal=round(seen*model/.6)*.6/model
  elif model=="extend61": goal=round(seen*100)/100
  else: goal=seen
  n=deadline-i
  # First command of minimum squared acceleration sequence ending at rest.
  # Exact discrete kinematics, acceleration held constant over each interval.
  a=-vel/dt if n==1 else 6*(goal-pos)/(n*(n+1)*dt*dt)-(4*n+1)*vel/(n*(n+1)*dt)
  a=max(-12.,min(12.,a))
  pos+=vel*dt+.5*a*dt*dt
  vel+=a*dt
  effort+=a*a*dt
  peak=max(peak,abs(vel))
  if trace is not None: trace.append((i+1,handle(x,start,shift,i+1),pos,vel,a))
 return abs(pos-(x+shift)),abs(vel),effort,peak
models={'Committed':'locked','7 anchors':6,'21 anchors':20,'61 anchors':60,'Continuous':'live','61 + retry':'extend61','Continuous + retry':'extend'}
if __name__=='__main__':
 trials=list(cases())
 print(platform.python_version(),platform.machine())
 with open('results.csv','w',newline='') as f:
  w=csv.writer(f);w.writerow(['controller','group','trials','success_10mm_pct','success_20mm_pct','success_30mm_pct','mean_error_mm','mean_squared_accel_integral','us_per_reach'])
  for name,m in models.items():
   times=[]
   for _ in range(1):
    then=time.perf_counter();res=[simulate(c,m) for c in trials];times.append((time.perf_counter()-then)*100)
   for j,g in enumerate(['stationary','early','late','very late','all']):
    z=res[j*2500:(j+1)*2500] if j<4 else res
    row=[name,g,len(z)]+[round(100*sum(e<=tol+1e-10 and v<=.15+1e-10 for e,v,_,_ in z)/len(z),2) for tol in (.01,.02,.03)]+[round(statistics.mean(i[k] for i in z)*scale,3) for k,scale in [(0,1000),(2,1)]]+[round(statistics.median(times),2)]
    w.writerow(row);print(row)
