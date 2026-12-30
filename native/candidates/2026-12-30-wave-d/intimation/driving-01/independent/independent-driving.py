import csv,math,json
from pathlib import Path
import numpy as np
D=Path('/tmp/rugid-driving-astra')
rows=list(csv.DictReader(open(D/'corrected-headless/actuation-trace.csv')))
summary=list(csv.DictReader(open(D/'corrected-headless/drive-summary.csv')))
door=json.load(open('/tmp/car1000-wave05-agent/QA/door-clearance.json'))
left=door['doors']['Door.FL']; right=door['doors']['Door.FR']
assert all(r['new_vs_rest_pairs']>0 for r in left if r['degrees']>0)
assert all(r['new_vs_rest_pairs']>0 for r in right if r['degrees']>0)
out={'door_FL_new_pair_flags':[(r['degrees'],r['new_vs_rest_pairs']) for r in left],'door_FR_new_pair_flags':[(r['degrees'],r['new_vs_rest_pairs']) for r in right],'cases':{}}
wb=2.30786;rad=.409387;dt=1/60
for case in range(5):
 a=[{k:float(v) for k,v in r.items()} for r in rows if int(r['case'])==case]
 assert len(a)==int(summary[case]['mechanical_ticks'])
 x=0.;z=-1.01666;h=0.;speed=0.;dist=0.;spin=[0]*4;err=0.;loads=[]
 for r in a:
  admitted=bool(r['admitted'])
  if admitted:
   motor=r['steering_column_rad']/4.;drive=r['throttle'];brake=r['brake']
   assert 0<=drive<=([1,.25,1,1,1][case])+1e-7 and 0<=brake<=1+1e-7
   new=max(0.,speed+(1.3*drive-2.5*brake-.14*speed)*dt);v=.5*(speed+new);om=v*math.tan(motor)/wb;dy=om*dt
   x+=v*dt*math.sin(h+dy/2);z+=v*dt*math.cos(h+dy/2);h=math.remainder(h+dy,2*math.pi);dist+=v*dt;speed=new
   for j,key in enumerate(['FL','RL','FR','RR']):
    px=.794474 if j<2 else -.790586;u=v-om*px;w=om*wb if j%2==0 else 0
    steer=math.atan2(w,u) if j%2==0 and v>1e-9 else 0
    spin[j]+=math.hypot(u,w)*dt/rad;err=max(err,abs(spin[j]-r['spin_'+key]),abs(steer-r['road_'+key]))
  else:
   assert case in (2,3) and r['speed']==0 and r['dist']==0
  err=max(err,abs(r['x']-x),abs(r['z']-z),abs(r['heading']-h),abs(r['speed']-speed),abs(r['dist']-dist))
  loads+= [r['normal_'+k] for k in ['FL','FR','RL','RR']]
  assert max(r['source_wrist_error'],r['source_ankle_error'],r['source_segment_error'])<2.5e-4
 assert err<1e-5,err
 out['cases'][str(case)]={'ticks':len(a),'recompute_max_abs_residual':err,'distance_m':dist,'final_x':x,'final_z':z,'goal_error':math.hypot(x-2,z-7),'min_wheel_normal_N':min(loads),'max_wheel_normal_N':max(loads),'peak_speed':max(r['speed'] for r in a),'interlock':not bool(a[0]['admitted'])}
assert out['cases']['1']['ticks']>out['cases']['0']['ticks'] and out['cases']['1']['peak_speed']<out['cases']['0']['peak_speed']
assert out['cases']['2']['distance_m']==out['cases']['3']['distance_m']==0
json.dump(out,open('independent.json','w'),indent=2)
print(json.dumps(out,indent=2))
