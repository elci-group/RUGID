"""Coverage, sign, coupling and representation regression suite. Raises on first failing gate."""
from pathlib import Path
import collections,json,math,subprocess,sys,random
from joint_gate import validate_pose as v, lookup, DB
from catalogue import data
P=Path(__file__).parent
N=0
def ck(x):
 global N
 assert x;N+=1
def reject(p,**kw):
 try:v(p,**kw)
 except ValueError:ck(True);return
 raise AssertionError(p)
def scale(a):return math.pi/180 if a['unit']=='deg' else .001
ck(DB==data)
states=collections.Counter()
for name,r in DB['joints'].items():
 ck(name and r['family'] and all(i in DB['observations'] for i in r['evidence']));states[r['control']]+=1
 ck(not r['ownership'] or r['ownership'] in DB['joints'])
 ck(len(r['axes'])<=3)
 if r['control'] in ('hold','derived','locked_for_animation'):
  ck(not r['axes']);reject({name:{'flexion':.01}})
 else:
  ck(1<=len(r['axes'])<=3);ck(v({name:{}})=={name:{}})
  for a,s in r['axes'].items():
   lo,hi=[x*scale(s) for x in s['visual_envelope']]
   for q in [lo,0,hi,(lo+hi)/2]:
    z=v({name:{a:q}})[name][a];ck(abs(z-q)<1e-12)
    if s['unit']=='deg':
     z=v({name:{a:q%math.tau}},encoding='wrapped')[name][a];ck(abs(z-q)<1e-12)
   for q in (lo-.00001,hi+.00001,float('nan'),float('inf'),True,'3',10**700):
    reject({name:{a:q}})
for i in DB['observations'].values():ck(i['source'] in DB['sources'])
r=random.Random(20261229)
for side in 'LR':
 knee='knee.'+side
 for n in range(300):
  q=r.uniform(0,2.25);ck(v({knee:{'flexion':q}})[knee]['flexion']==q)
  reject({knee:{'flexion':-q}})
 reject({knee:{'flexion':math.tau+.2}})
 reject({knee:{'flexion':-.01}},encoding='wrapped')
 reject({knee:{'flexion':math.tau-.01}},encoding='wrapped')
 reject({'shoulder.'+side:{'flexion':math.radians(150),'abduction':math.radians(150)}})
 reject({'shoulder.'+side:{'flexion':math.radians(-35),'abduction':math.radians(-8)}})
 for x,y in [(30,30),(-5,-2),(100,90)]:
  ck(v({'shoulder.'+side:{'flexion':math.radians(x),'abduction':math.radians(y)}}))
 reject({'forearm.'+side:{'pronation':.3},'proximal_radioulnar.'+side:{'pronation':.3}})
 ck(v({'jaw':{'opening_gap':.026}})=={'jaw':{'opening_gap':.026}})
src={'hip.L':{'flexion':.43},'knee.R':{'flexion':-.2}}
before=json.dumps(src,sort_keys=True);reject(src);ck(json.dumps(src,sort_keys=True)==before);ck(v(src,enabled=False) is src)
reject({'not.a.joint':{}});reject({'hip.L':{'bogus':0}})
binding=json.loads((P/'skeleton-bindings.json').read_text())
ck(len(binding['atlas_name_by_id'])==206);ck(len(binding['native_actors'])==10)
ck(sorted(binding['native_slot_by_joint'].values())==list(range(1,43)))
for id,refs in binding['atlas_members'].items():ck(id in DB['joints'] and set(refs)<=set(binding['atlas_name_by_id']))
ck(set(binding['atlas_unmapped_records']) | set(binding['atlas_members'])==set(DB['joints']))
ck(not(set(binding['atlas_unmapped_records']) & set(binding['atlas_members'])))
ck(binding['unreferenced_atlas_names']==['Hyoid bone'])
s=sorted((P/'skeleton-bindings.json').read_text().splitlines())
for arg,code in [(['--joint','knee.L'],0),(['--validate','{"knee.R":{"flexion":-0.1}}'],2),(['--validate','{"knee.R":{"flexion":-0.1}}','--off'],0),(['--validate','{"wrist.R":{"flexion":5.9}}','--encoding','wrapped'],0)]:
 p=subprocess.run([sys.executable,str(P/'joint_gate.py'),*arg],capture_output=True);ck(p.returncode==code)
print(json.dumps(dict(assertions=N,status='PASS',records=len(DB['joints']),state_counts=dict(states),sources=len(DB['sources']),observations=len(DB['observations']),drivable_axes=sum(len(j['axes']) for j in DB['joints'].values()),atlas_records_with_semantic_ids=len(binding['atlas_members']),semantic_ids_used=len(set(sum(binding['atlas_members'].values(),[]))),actor_files=len(binding['native_actors']),independent_calibrated_anatomical_frames=0),sort_keys=True))
