"""Regenerate fitted aggregate curves only; raw CMU BVHs not shipped."""
from pathlib import Path
import json,sys
base=Path(sys.argv[1]) if len(sys.argv)>1 else Path('reference-v04')
exec((base/'fit.py').read_text().split('truth={}')[0].replace("if __name__=='__main__':","if False:"))
train,n=cycles(Path('35_01.bvh'));test,_=cycles(Path('35_02.bvh'))
A=np.concatenate([X(x[0]) for x in train]);Q=np.concatenate([X(x[0]) for x in test])
T=np.concatenate([x[1] for x in test]);coef=np.linalg.lstsq(A,np.concatenate([x[1] for x in train]),rcond=None)[0].T
old=json.loads((base/'fit-results.json').read_text())
# Blend matching the mean measured forward travel / average leg length: 1.425 leg/s in 35_02.
alpha=(1.425-1.25)/.42;prior=(1-alpha)*np.array(old['slow']['coefficients'])+alpha*np.array(old['normal']['coefficients'])
ret={'fit':'35_01','holdout':'35_02','sha256':[hashlib.sha256(Path(s+'.bvh').read_bytes()).hexdigest() for s in ['35_01','35_02']],'fit_frames':len(A),'holdout_frames':len(Q),'errors_deg':{}}
for name in ('upperarm0','forearm0','upperarm1','forearm1','headForward','foot0','foot1'):
 i=n.index(name+'_x'); sl=slice(i,i+3)
 def score(c):
  v=Q@c[sl].T
  if name=='headForward': # separate mean gaze orientation from directional excursion
   u=T[:,sl]-T[:,sl].mean(0);v=v-v.mean(0);return float(np.sqrt(np.mean(np.sum((u-v)**2,axis=1))))
  return float(np.mean(np.rad2deg(np.arccos(np.clip(np.sum(unit(v)*unit(T[:,sl]),axis=1),-1,1)))))
 ret['errors_deg'][name]=[score(prior),score(coef)]
ret['headForward_units']='centred unit-vector RMS; all other listed errors are mean angle in degrees'
# Compare shoulder-relative wrist endpoints with each native actor's actual segment lengths.
import os
bank=Path(sys.argv[2] if len(sys.argv)>2 else os.environ['TEEF_HUMAN_BANK'])
errs=[[],[]]
for file in sorted(bank.glob('*.thm')):
 with open(file,'rb') as inp:
  assert inp.read(8)==b'THUMV003';inp.seek(20);seg=np.frombuffer(inp.read(43*24),'<f4').reshape(43,2,3)
 for j in [1,22]:
  side=int(seg[j,0,0]>0);u=np.linalg.norm(seg[j,0]-seg[j+1,0]);l=np.linalg.norm(seg[j+1,0]-seg[j+2,0]);i=15*side
  def wrist(v):return unit(v[:,i:i+3])*u+unit(v[:,i+3:i+6])*l
  target=wrist(T)
  for slot,c in enumerate([prior,coef]):errs[slot].extend(np.linalg.norm(wrist(Q@c.T)-target,axis=1))
assert len(errs[0])==2740
ret['held_out_retarget_wrist_rms_m']={'samples':len(errs[0]),'v04_subject07':float(np.sqrt(np.mean(np.asarray(errs[0])**2))),'v05_subject35':float(np.sqrt(np.mean(np.asarray(errs[1])**2)))}
Path('reference35.json').write_text(json.dumps(ret,indent=2)+'\n')
h=['#pragma once','namespace pe {','constexpr double style35[N*3][7]={']+['{'+','.join(f'{x:.10g}' for x in row)+'},' for row in coef]+['};','inline P sampleStyle(unsigned style,int i,double phase,double blend,bool centred=false){if(!style)return sample(i,phase,blend,centred);double a=phase*6.283185307179586,v[3]{};for(int j=0;j<3;j++)for(int k=centred?1:0;k<7;k++){double b=k==0?1:k%2?std::cos((k+1)/2*a):std::sin(k/2*a);v[j]+=b*style35[3*i+j][k];}return {v[0],v[1],v[2]};}','}']
Path('style35.hpp').write_text('\n'.join(h)+'\n')
print(json.dumps(ret))
