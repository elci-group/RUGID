"""Independent ordinary object-handling skeletal capture diagnostics, not force or medical simulation."""
import numpy as np,re,json,hashlib,csv,math,pathlib
from scipy.spatial.transform import Rotation as R
from scipy.ndimage import gaussian_filter1d
P=pathlib.Path(__file__).resolve().parent
def decode(path):
 h,m=path.read_text().split('MOTION');t=iter(re.findall(r'[^\s{}]+|[{}]',h));assert next(t)=='HIERARCHY'
 names=[];parents=[];offset=[];ch=[]
 def parse(parent):
  kind=next(t);name=next(t);assert next(t)=='{';assert next(t)=='OFFSET';o=np.array([float(next(t))for _ in range(3)]);i=len(names)
  if kind=='End':assert next(t)=='}';return
  assert next(t)=='CHANNELS';cs=[next(t)for _ in range(int(next(t)))];names.append(name);parents.append(parent);offset.append(o);ch.append(cs)
  while True:
   k=next(t)
   if k=='}':break
   # parser recursion receives pre-read token
   parse_kind(i,k)
 def parse_kind(parent,kind):
  name=next(t);assert next(t)=='{';assert next(t)=='OFFSET';o=np.array([float(next(t))for _ in range(3)]);i=len(names)
  if kind=='End':assert next(t)=='}';return
  assert next(t)=='CHANNELS';cs=[next(t)for _ in range(int(next(t)))];names.append(name);parents.append(parent);offset.append(o);ch.append(cs)
  while True:
   k=next(t)
   if k=='}':break
   parse_kind(i,k)
 parse(-1)
 lines=m.strip().splitlines();N=int(lines[0].split(':')[1]);dt=float(lines[1].split(':')[1]);a=np.array([[float(k)for k in x.split()]for x in lines[2:] if x.strip()]);assert len(a)==N and a.shape[1]==sum(map(len,ch))
 pos=np.zeros((N,len(names),3));rot=np.zeros((N,len(names),3,3));locrot=np.zeros_like(rot);idx=0
 for k,cs in enumerate(ch):
  vals=a[:,idx:idx+len(cs)];idx+=len(cs);ix=[i for i,v in enumerate(cs)if v.endswith('rotation')];loc=R.from_euler(''.join(cs[i][0]for i in ix),vals[:,ix],degrees=True).as_matrix();locrot[:,k]=loc
  if parents[k]<0:pos[:,k]=offset[k]+vals[:,:3];rot[:,k]=loc
  else:
   p=parents[k];pos[:,k]=pos[:,p]+np.einsum('fij,j->fi',rot[:,p],offset[k]);rot[:,k]=rot[:,p]@loc
 return {k:pos[:,i]for i,k in enumerate(names)},{k:rot[:,i]for i,k in enumerate(names)},{k:locrot[:,i]for i,k in enumerate(names)},dt
def q(a):
 a=np.asarray(a);return {k:float(v)for k,v in [('min',np.min(a)),('p10',np.quantile(a,.1)),('median',np.median(a)),('p90',np.quantile(a,.9)),('max',np.max(a))]}
def angle(a,b):
 return np.degrees(np.arccos(np.clip(np.einsum('fi,fi->f',a,b)/(np.linalg.norm(a,axis=1)*np.linalg.norm(b,axis=1)),-1,1)))
def worldlocal(v,m):return np.einsum('fji,fj->fi',m,v)

# Independent reference trials previously opened for this project. Do not copy or
# redistribute the raw recordings. Sample even frames after the first/T-pose.
import sys
src=pathlib.Path(sys.argv[1]) if len(sys.argv)>1 else pathlib.Path('/tmp/rugid-movement-v011-parent/reference')
rows=[]
for code in ['69_69','69_73','69_74']:
 f=src/(code+'.bvh');p,ro,local,dt=decode(f);points={k:v[1::2] for k,v in p.items()}
 for side in ['Left','Right']:
  a,b,c=[points[side+x] for x in ['Arm','ForeArm','Hand']]
  u=b-a;v=c-b;normal=np.cross(u,v);flex=angle(u,v)
  good=(flex[1:]>=25)&(flex[:-1]>=25)
  delta=angle(normal[1:],normal[:-1]);space={'trial':code,'side':side,'frame_count_at_60hz':len(a),'source_sha256':hashlib.sha256(f.read_bytes()).hexdigest(),'actual_step_s':dt*2,'elbow_flex_deg':q(flex),'elbow_plane_delta_deg_at_flex_25_up':q(delta[good]),'valid_plane_steps':int(sum(good))}
  rows.append(space)
print(json.dumps(rows,indent=2))
