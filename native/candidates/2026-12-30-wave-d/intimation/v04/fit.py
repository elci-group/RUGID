import numpy as np, re, json, hashlib
from pathlib import Path
from scipy.spatial.transform import Rotation
from scipy.signal import find_peaks
from scipy.ndimage import gaussian_filter1d
def read(f):
 text=f.read_text();h,m=text.split('MOTION'); toks=iter(re.findall(r'[^\s{}]+|[{}]',h));next(toks)
 names=[];parents=[];offset=[];channels=[]
 def node(parent,kind):
  name=next(toks) if kind!='End' else next(toks)
  assert next(toks)=='{'
  assert next(toks)=='OFFSET';o=[float(next(toks)) for _ in range(3)]
  if kind=='End':
   assert next(toks)=='}';return
  assert next(toks)=='CHANNELS';c=[next(toks) for _ in range(int(next(toks)))]
  i=len(names);names.append(name);parents.append(parent);offset.append(o);channels.append(c)
  while (t:=next(toks))!='}':node(i,t)
 node(-1,next(toks))
 a=np.array([[float(x) for x in l.split()] for l in m.strip().splitlines()[2:] if l.strip()])
 F=len(a);p=np.zeros((F,len(names),3));r=np.zeros((F,len(names),3,3));j=0
 for i,c in enumerate(channels):
  val=a[:,j:j+len(c)];j+=len(c);ang=[k for k,x in enumerate(c) if 'rotation' in x];rot=Rotation.from_euler(''.join(c[k][0] for k in ang),val[:,ang],degrees=True).as_matrix()
  if parents[i]<0:
   p[:,i]=val[:,:3]+offset[i];r[:,i]=rot
  else:
   pr=r[:,parents[i]];p[:,i]=p[:,parents[i]]+pr@np.asarray(offset[i]);r[:,i]=pr@rot
 return {name:p[:,i] for i,name in enumerate(names)}, {name:r[:,i] for i,name in enumerate(names)}
def unit(v):return v/np.linalg.norm(v,axis=-1,keepdims=True)
def features(f):
 p,r=read(f)
 fw=p['Hips'][-1]-p['Hips'][0];fw[1]=0;fw=unit(fw);side=np.array([fw[2],0,-fw[0]]);B=np.stack([side,[0,1,0],fw],axis=1)
 sgn=np.sign(np.median((p['LeftUpLeg']-p['RightUpLeg'])@side));p={k:v@B for k,v in p.items()};hip=(p['LeftUpLeg']+p['RightUpLeg'])/2
 # If performer left maps positive world X, assign k1; native rest rig has positive X side.
 limbs=['Right','Left'] if sgn>0 else ['Left','Right']
 leg=.5*sum(np.median(np.linalg.norm(p[x+'Leg']-p[x+'UpLeg'],axis=1)+np.linalg.norm(p[x+'Foot']-p[x+'Leg'],axis=1)) for x in limbs)
 shoulder=(p['LeftArm']+p['RightArm'])/2
 features=[];names=[]
 def add(n,v):
  names.extend([n+'_'+c for c in 'xyz']);features.append(v)
 for s,x in enumerate(limbs):
  for n,a,b in [('upperarm','Arm','ForeArm'),('forearm','ForeArm','Hand'),('thigh','UpLeg','Leg'),('shin','Leg','Foot'),('foot','Foot','ToeBase')]:add(f'{n}{s}',unit(p[x+b]-p[x+a]))
 add('torso',unit(shoulder-hip));add('shoulderAxis',unit(p[limbs[1]+'Arm']-p[limbs[0]+'Arm']))
 # absolute head direction from measured neck/head joint and rotation relative to travel
 add('head',unit(p['Head']-p['Neck']))
 hr=np.einsum('ij,fjk->fik',B.T,r['Head']);add('headForward',hr[:,:,2]);add('headUp',hr[:,:,1])
 add('hip', (hip-np.column_stack([np.linspace(hip[0,0],hip[-1,0],len(hip)),np.full(len(hip),np.median(hip[:,1])),np.linspace(hip[0,2],hip[-1,2],len(hip))]))/leg)
 v=np.column_stack(features)
 foot=np.stack([(p[x+'Foot']-hip)[:,2]/leg for x in limbs],axis=1)
 peaks=[find_peaks(gaussian_filter1d(foot[:,k],2),distance=65,prominence=.2)[0] for k in range(2)]
 print(f.name,'side',limbs,'frames',len(hip),'peak',peaks,'leg',leg,'mean speed/leg',np.linalg.norm((hip[-1]-hip[0])[[0,2]])/leg/(len(hip)/120))
 return v,foot,peaks,names
if __name__=='__main__':
 for f in sorted(Path('.').glob('*.bvh')):features(f)
def X(phi):
 phi=np.asarray(phi)*2*np.pi
 return np.column_stack([np.ones_like(phi)]+[func(k*phi) for k in range(1,4) for func in (np.cos,np.sin)])
def cycles(f):
 v,foot,peaks,n=features(f);o=[]
 for a,b in zip(peaks[0][:-1],peaks[0][1:]):
  ph=np.arange(b-a)/(b-a);o.append((ph,v[a:b],(b-a)/120))
 return o,n
truth={}
for desc,fit,test in [('normal','07_01.bvh','07_02.bvh'),('slow','07_03.bvh','07_04.bvh')]:
 train,n=cycles(Path(fit));hold,_=cycles(Path(test))
 A=np.concatenate([X(x[0]) for x in train]);Y=np.concatenate([x[1] for x in train])
 coef=np.linalg.lstsq(A,Y,rcond=None)[0].T
 # Centre-specific head direction/hip mean is not copied: keep source excursion only for upper-body pose and gaze.
 # Accuracy on directions as measured, before neutral gaze alignment.
 Q=np.concatenate([X(x[0]) for x in hold]);T=np.concatenate([x[1] for x in hold]);P=Q@coef.T
 result={}
 for i in range(0,len(n),3):
  name=n[i][:-2];u=T[:,i:i+3];p=P[:,i:i+3]
  if name=='hip':err=np.sqrt(np.mean((u-p)**2));bl=np.sqrt(np.mean((u-coef[i:i+3,0])**2))
  else:
   err=np.degrees(np.arccos(np.clip(np.sum(unit(u)*unit(p),axis=1),-1,1))).mean()
   bl=np.degrees(np.arccos(np.clip(np.sum(unit(u)*unit(np.broadcast_to(coef[i:i+3,0],u.shape)),axis=1),-1,1))).mean()
  result[name]={'fit_error':float(err),'constant_error':float(bl)}
 truth[desc]={'fit_trial':fit,'test_trial':test,'fit_sha256':hashlib.sha256(Path(fit).read_bytes()).hexdigest(),'test_sha256':hashlib.sha256(Path(test).read_bytes()).hexdigest(),'fit_cycles':len(train),'test_cycles':len(hold),'fit_frames':len(A),'test_frames':len(Q),'stride_seconds':train[0][2],'held_out_seconds':hold[0][2],'errors':result,'coefficients':coef.tolist()}
 # visual gait source reference field: preserve phase-varying coupled directions, not raw recordings
open('fit-results.json','w').write(json.dumps(truth,indent=2)+'\n')
h=['#pragma once','#include <array>','#include <cmath>','namespace pe {','struct P {double x,y,z;};','constexpr int N='+str(len(n)//3)+';','// 3-harmonic least-squares coefficients from separately recorded natural walking trials.']
for d in ['slow','normal']:
 h.append('constexpr double '+d+'[N*3][7] = {')
 h+=['{'+','.join(f'{x:.10g}' for x in row)+'},' for row in truth[d]['coefficients']];h.append('};')
h+=['inline P sample(int i,double phase,double blend,bool centred=false){double a=phase*6.283185307179586;double v[3]{};for(int j=0;j<3;j++){int n=i*3+j;for(int k=centred?1:0;k<7;k++){double basis=k==0?1:k%2?std::cos((k+1)/2*a):std::sin(k/2*a);v[j]+=basis*(slow[n][k]+(normal[n][k]-slow[n][k])*blend);}}return {v[0],v[1],v[2]};}','enum Joint { '+', '.join(n[i][:-2]+'='+str(i//3) for i in range(0,len(n),3))+' };','}']
Path('point-equivalence.hpp').write_text('\n'.join(h)+'\n')
for d in truth: print(d,truth[d]['fit_frames'],truth[d]['test_frames'],truth[d]['errors'])
def swing(f):
 p,r=read(f);_,_,peaks,_=features(f);a,b=peaks[0][:2]
 fw=unit((p['Hips'][-1]-p['Hips'][0])*[1,0,1]);leg=.5*sum(np.median(np.linalg.norm(p[x+'Leg']-p[x+'UpLeg'],axis=1)+np.linalg.norm(p[x+'Foot']-p[x+'Leg'],axis=1)) for x in ['Right','Left'])
 out=[]
 for k,s in enumerate(['Right','Left']):
  st=a+(b-a)*(.60 if k==0 else .10);en=a+(b-a)*(1 if k==0 else .5)
  idx=np.linspace(st,en,11);q=np.column_stack([np.interp(idx,np.arange(len(p['Hips'])),p[s+'Foot'][:,j]) for j in range(3)])
  out.append(np.stack([((q-q[0])@fw)/((q[-1]-q[0])@fw),(q[:,1]-np.linspace(q[0,1],q[-1,1],11))/leg]))
 return np.array(out)
sw=np.concatenate([swing(Path(f)) for f in ['07_01.bvh','07_03.bvh']]).mean(0);hold=np.concatenate([swing(Path(f)) for f in ['07_02.bvh','07_04.bvh']])
sw[1]=np.maximum(0,sw[1]);sw[:,0]=0;sw[0,-1]=1;sw[1,-1]=0
truth['swing']={'progress':sw[0].tolist(),'lift_leg_fraction':sw[1].tolist(),'held_out_mean_abs_progress':float(np.mean(abs(sw[0]-hold[:,0]))),'held_out_mean_abs_lift':float(np.mean(abs(sw[1]-np.maximum(0,hold[:,1]))))}
Path('fit-results.json').write_text(json.dumps(truth,indent=2)+'\n')
p=Path('point-equivalence.hpp');s=p.read_text();s=s[:-2]+'constexpr double swingProgress[11]={'+','.join(f'{x:.8g}' for x in sw[0])+'};\nconstexpr double swingLift[11]={'+','.join(f'{x:.8g}' for x in sw[1])+'};\ninline double curve(const double (&v)[11], double t){if(t<=0)return v[0];if(t>=1)return v[10];double q=t*10;int k=int(q);double u=q-k,a=v[k],b=v[k+1];double m=k==0?0:(v[k+1]-v[k-1])*.5,n=k==9?0:(v[k+2]-v[k])*.5;double z=(2*u*u*u-3*u*u+1)*a+(u*u*u-2*u*u+u)*m+(-2*u*u*u+3*u*u)*b+(u*u*u-u*u)*n;return z<fmin(a,b)?fmin(a,b):z>fmax(a,b)?fmax(a,b):z;}\n}\n';p.write_text(s)
