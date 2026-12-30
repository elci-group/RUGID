import csv,json,pathlib,math
import numpy as np
P=pathlib.Path(__file__).parent
rows=list(csv.DictReader(open(P/'final128/trials.csv')));obs={}
for a in csv.DictReader(open(P/'final128/samples.csv')):
 key=(int(a['case']),a['mode'],int(a['attempt']));obs.setdefault(key,[]).append((int(a['tick']),np.array([float(a[f]) for f in ('x','y','z')])))
assert (P/'final128/trials.csv').read_bytes()==(P/'finalrepeat/trials.csv').read_bytes()
assert (P/'final128/samples.csv').read_bytes()==(P/'finalrepeat/samples.csv').read_bytes()
dt=1/240;R=.045;lip=.58;bz=3.12;inner=.152;K=.093
# Independent vector stepping, with no source call: test the actual observed launch vector.
def run(pos,vel,wind,stop=600,targets=None):
 p=np.array(pos,float);v=np.array(vel,float);a=[];cross=None
 for t in range(1,stop+1):
  prev=p.copy();windv=np.array([wind if .55<=p[2]<=2.72 else 0.,0.,0.]);vs=windv-v
  v+=(.093*np.linalg.norm(vs)*vs+np.array([0.,-9.81,0.]))*dt;p+=v*dt
  if targets and t in targets:a.append(p.copy())
  if cross is None and p[1]<=lip+R<prev[1] and v[1]<0:
   cross=prev+(p-prev)*((prev[1]-lip-R)/(prev[1]-p[1]))
   if not targets:break
 return cross,np.array(a)
max_cross=0;max_sensor=0;fiterr=[];known_count=0;learn={};guess=0
for r in rows:
 key=(int(r['case']),r['mode'],int(r['attempt']));p=[float(r['release_'+f])for f in 'xyz'];v=[float(r['v'+f])for f in 'xyz'];w=float(r['wind'])
 c,_=run(p,v,w);assert c is not None
 max_cross=max(max_cross,math.hypot(c[0]-float(r['cross_x']),c[2]-float(r['cross_z'])))
 assert max_cross<1e-8
 hit=math.hypot(c[0],c[2]-bz)<=inner-R;assert hit==(r['entered']=='1')==(r['hit']=='1')
 oo=obs.get(key,[]);assert len(oo)==int(r['samples'])
 if oo:
  ts=[t for t,_ in oo];y=np.array([p0 for _,p0 in oo]);_,actual=run(p,v,w,max(ts),ts)
  max_sensor=max(max_sensor,abs(actual-y).max())
  assert max_sensor<.007
  if r['known']=='1':
   _,model=run(p,v,float(r['estimate']),max(ts),ts)
   er=np.sqrt(((model-y)**2).sum()/len(y));assert abs(er-float(r['rmse']))<1e-8
   known_count+=1
 else:assert r['known']=='0'
 if r['mode']=='learn':learn.setdefault(key[0],[]).append(r)
 if r['mode']=='guess':guess+=int(r['hit'])
# Each second attempt uses exactly earlier inferred hypothesis, no truth label.
for i,group in learn.items():
 assert len(group)==2 and group[0]['hit']=='0' and group[1]['hit']=='1'
 assert float(group[0]['hypothesis'])==0 and abs(float(group[1]['hypothesis'])-float(group[0]['estimate']))<1e-10
 fiterr.append(abs(float(group[0]['estimate'])-float(group[0]['wind'])))
assert len(learn)==128 and guess==4
blind=[r for r in rows if r['mode']=='blind'];assert [r['hit'] for r in blind]==['0','0'] and [r['known']for r in blind]==['0','0']
assert all(blind[0][k]==blind[1][k]for k in ['vx','vy','vz','cross_x','cross_z','hypothesis'])
changed=[r for r in rows if r['mode']=='changed'];assert [r['hit']for r in changed]==['0','0','1']
assert float(changed[1]['hypothesis'])==float(changed[0]['estimate']) and float(changed[2]['hypothesis'])==float(changed[1]['estimate'])
# The rendered primary demo uses the same measured release motor and verifies the two outcomes.
demo=[r for r in csv.DictReader(open(P/'finaldemo/trials.csv'))if r['mode']=='demo'];assert [r['hit']for r in demo]==['0','1']
receipt={'initial_cases':128,'initial_successes':0,'second_successes':128,'third_required':0,'single_random_guess_successes':guess,'guess_success_fraction':guess/128,'mean_absolute_wind_estimation_error':sum(fiterr)/len(fiterr),'max_wind_error':max(fiterr),'observed_sample_count':sum(len(v)for v in obs.values()),'independent_plane_cross_error_m':max_cross,'max_quantized_reconstructed_position_component_error_m':float(max_sensor),'known_fit_checks':known_count,'replay_exact':True,'blind_repeats_miss':True,'changed_wind_attempts':[False,False,True],'demo':demo}
(P/'qualification.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt,indent=2))
