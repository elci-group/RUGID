import json,math,hashlib,collections,random,pathlib
from orientation import *
from joint_gate import DB
P=pathlib.Path
N=0
def ck(v):
 global N
 assert v;N+=1
def near(a,b,t=1e-9):return abs(a-b)<t
def reject(fn,*args):
 try:fn(*args)
 except ValueError:ck(True);return
 raise AssertionError('expected rejection')
ck(D['catalogue_sha256']==hashlib.sha256(P('joint-catalogue.json').read_bytes()).hexdigest())
ck(set(D['joint_records'])==set(DB['joints']))
rng=random.Random(20261229)
nround=0
for k,r in D['joint_records'].items():
 row=DB['joints'][k];ck(r['native_slot']==row['native_slot'])
 if r['mode']!='rotation':reject(compose,k,{});continue
 ck(set(r['basis'])==set(row['axes']))
 axes=row['axes']
 for n,u in r['basis'].items():
  ck(near(norm(u),1))
  for m,v in r['basis'].items():
   if m!=n:ck(near(dot(u,v),0))
 for _ in range(450):
  values={name:math.radians(rng.uniform(*opt['visual_envelope'])) for name,opt in axes.items()}
  try:q=compose(k,values)
  except ValueError:continue # valid scalar endpoints may exceed shoulder cone
  result=decompose(k,q);result2=decompose(k,scale(q,-1))
  ck(all(near(result[n],v) and near(result2[n],v) for n,v in values.items()))
  nround+=1
  if k.endswith('.L'):
   peer=k[:-1]+'R'
   expected=(q[0],q[1],-q[2],-q[3])
   ck(near(abs(dot(compose(peer,values),expected)),1))
 for name,a in axes.items():
  lo,hi=a['visual_envelope'];reject(compose,k,{name:math.radians(lo-.01)});reject(compose,k,{name:math.radians(hi+.01)})
 for name,u in r['basis'].items():
  lo,hi=axes[name]['visual_envelope']
  for x in (lo,hi):
   a=math.radians(x);ck(near(decompose(k,compose(k,{name:a}))[name],a))
for s in 'LR':
 reject(compose,'knee.'+s,{'flexion':-.1})
 reject(decompose,'knee.'+s,exp((0,.1,0)))
 reject(decompose,'ankle.'+s,exp((0,.1,0)))
 reject(compose,'ankle.'+s,{'yaw':.1})
 reject(decompose,'ankle.'+s,exp((0,0,.1)))
 reject(compose,'shoulder.'+s,{'flexion':2.6,'abduction':2.6})
 reject(decompose,'hip.'+s,(0,0,1,0))
for a in [(0,0,0),(1,2,3)]: # planted foot must remain fixed even across angular wrapping.
 ck(heading_check(.2,.2+math.tau,True,a,a)==(.2,a))
 reject(heading_check,.2,.21,True,a,a)
 reject(heading_check,.2,.2,True,a,(a[0]+.001,*a[1:]))
 ck(near(heading_check(math.pi-.01,-math.pi+.01,False,a,a)[0],math.pi+.01))
payload={'legacy':'exact'};ck(gate(payload,{'bad':{'x':-.5}},False) is payload)
for f,entry in D['actor_frames'].items():
 frames=entry['frames'];ck(len(frames)==42)
 for k,r in frames.items():
  ck(r['slot']==D['joint_records'][k]['native_slot'])
  x,y,z=r['frame_xyz'];cross=(x[1]*y[2]-x[2]*y[1],x[2]*y[0]-x[0]*y[2],x[0]*y[1]-x[1]*y[0])
  ck(all(near(norm(a),1) for a in (x,y,z)));ck(near(dot(x,y),0) and near(dot(y,z),0) and near(dot(x,z),0));ck(near(dot(cross,z),1))
  d=add(r['source_end_m'],scale(r['source_start_m'],-1));a=scale(d,1/norm(d));expected=z if k.startswith('ankle.') else scale(y,-1)
  ck(near(dot(a,expected),1))
print(json.dumps(dict(status='PASS',checks=N,roundtrips=nround,records=len(D['joint_records']),mode_counts=dict(collections.Counter(r['mode'] for r in D['joint_records'].values())),actor_frames=sum(len(a['frames']) for a in D['actor_frames'].values()),anatomical_calibration=0,refs=len(D['references'])),sort_keys=True))
