"""Source-bound external limb lengths and shoe offset for ordinary game animation only."""
import os,numpy as np,pathlib,json,hashlib
from packread import read
D=pathlib.Path(__file__).resolve().parent;p=pathlib.Path(os.environ.get('TEEF_HUMAN_BANK','/tmp/sol-merge-1515/source-assets/humans'));out=[]
for q in sorted(p.glob('human-??.thm')):
 d=q.read_bytes();m,l=read(d);seg=np.frombuffer(d,'<f4',43*6,20).reshape(43,2,3);v,f,*_=l[0];verts=v['xyz'].astype(float)*.0001
 shoes=[j for j,x in enumerate(m) if x['name'].endswith(('.shoes','.trainers'))];idx=np.unique(f['idx'][np.isin(f['mat'],shoes)].ravel());legs=[]
 for si in range(2):
  b=1+si*21+3;hip=seg[b,0];knee=seg[b+1,0];ankle=seg[b+2,0];sign=1 if hip[0]>0 else -1;sole=verts[idx][verts[idx,0]*sign>0,1].min()
  legs.append({'side':sign,'hip_xyz':hip.tolist(),'knee_xyz':knee.tolist(),'ankle_xyz':ankle.tolist(),'upper_m':float(np.linalg.norm(knee-hip)),'lower_m':float(np.linalg.norm(ankle-knee)),'ankle_to_sole_m':float(ankle[1]-sole)})
 out.append({'id':q.stem,'sha256':hashlib.sha256(d).hexdigest(),'legs':sorted(legs,key=lambda x:x['side'])})
assert len(out)==10;(D/'profiles.json').write_text(json.dumps(out,indent=2))
with open(D/'profiles.hpp','w') as f:
 f.write('#pragma once\n#include "gait.hpp"\nnamespace ri {\ninline const std::array<Profile,10> profiles={{\n')
 for r in out:
  a=[]
  for x in r['legs']:
   h=x['hip_xyz'];y=x['ankle_xyz'];a.append('Leg{{'+','.join(map(repr,h))+'},{'+','.join(map(repr,y))+'},'+repr(x['upper_m'])+','+repr(x['lower_m'])+','+repr(x['ankle_to_sole_m'])+'}')
  f.write(' Profile{std::array<Leg,2>{'+','.join(a)+'}}, // '+r['id']+'\n')
 f.write('}};\n}\n')
