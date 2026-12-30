import csv,math,json
from pathlib import Path
summary=list(csv.DictReader(open('drive-summary.csv')))
R=list(csv.DictReader(open('actuation-trace.csv')))
assert len(summary)==5
assert [a['mechanical_result'] for a in summary]==['REACHED','REACHED','CONTROL_INTERLOCK','CONTROL_INTERLOCK','REACHED']
assert [a['door_result'] for a in summary]==['HOLD_SOURCE_CLEARANCE']*4+['HOLD_CHANNEL_UNAVAILABLE']
assert all(int(a['rejected'])==0 and float(a['min_sampled_exterior_clearance'])>.15 and float(a['planted_drift'])==0 for a in summary)
assert float(summary[1]['elapsed_s'])>float(summary[0]['elapsed_s']) and float(summary[1]['peak_speed'])<=.82501
wb=2.30786;dt=1/60;rad=.409387
def err(a,b):return abs(a-b)
def angle(a):return math.remainder(a,2*math.pi)
def vals(r,k):return float(r[k])
res=[]
for a in summary:
 i=int(a['case']);rows=[b for b in R if int(b['case'])==i];assert len(rows)==int(a['mechanical_ticks'])
 x,z,yaw,speed,dist=0.,-1.01666,0.,0.,0.;spins=[0.]*4
 maxerr=0.;maxwheel=0.;maxstroke=0.;minnormal=1e9
 for k,r in enumerate(rows):
  assert int(r['tick'])==k
  admit=int(r['admitted']);wheel,throttle,brake=[vals(r,f) for f in ['steering_column_rad','throttle','brake']]
  assert abs(wheel)<=4*.29+1e-7 and throttle<= (0.25 if i==1 else 1)+1e-7 and 0<=throttle and 0<=brake<=1
  if not admit:
   assert i in (2,3) and vals(r,'dist')==0 and vals(r,'speed')==0 and wheel==throttle==brake==0
  else:
   assert i not in(2,3)
   old=speed;speed=max(0,speed+(1.3*throttle-2.5*brake-.14*speed)*dt)
   v=(speed+old)/2;omega=v*math.tan(wheel/4)/wb;dy=omega*dt
   x+=v*dt*math.sin(yaw+dy/2);z+=v*dt*math.cos(yaw+dy/2);yaw=angle(yaw+dy);dist+=v*dt
   for j,(tag,p) in enumerate([('FL',.794474),('RL',.794474),('FR',-.790586),('RR',-.790586)]):
    u=v-omega*p;w=omega*wb if j%2==0 else 0
    want=math.atan2(w,u) if j%2==0 and v>1e-9 else 0.
    spins[j]+=math.hypot(u,w)*dt/rad
    maxerr=max(maxerr,err(want,vals(r,'road_'+tag)),err(spins[j],vals(r,'spin_'+tag)))
  maxerr=max(maxerr,err(x,vals(r,'x')),err(z,vals(r,'z')),err(yaw,vals(r,'heading')),err(speed,vals(r,'speed')),err(dist,vals(r,'dist')))
  minnormal=min(minnormal,*[vals(r,'normal_'+q) for q in ['FL','FR','RL','RR']]);maxwheel=max(maxwheel,abs(wheel));maxstroke=max(maxstroke,throttle)
  assert vals(r,'source_wrist_error')<.00025 and vals(r,'source_ankle_error')<.00025 and vals(r,'source_segment_error')<.00025
 assert maxerr<2e-6 and minnormal>0
 res.append({'case':i,'ticks':len(rows),'max_independent_mechanical_state_error':maxerr,'min_modeled_normal_N':minnormal,'max_column_rotation_rad':maxwheel,'max_drive_stroke':maxstroke,'distance':dist})
out={'cases':len(summary),'source_approach_poses':sum(int(s['approach_poses']) for s in summary),'source_fixture_poses':sum(int(s['fixture_poses']) for s in summary),'source_vertices':sum(int(s['source_vertices']) for s in summary),'max_wrist_error_m':max(float(s['max_wrist_error']) for s in summary),'max_ankle_error_m':max(float(s['max_ankle_error']) for s in summary),'max_segment_error_m':max(float(s['max_segment_error']) for s in summary),'min_sampled_exterior_clearance':min(float(s['min_sampled_exterior_clearance']) for s in summary),'independent_state_replay':res,'negative_interlock_cases':2,'donor_entry':'HOLD'}
Path('qualification.json').write_text(json.dumps(out,indent=2)+'\n');print(json.dumps(out,indent=2))
