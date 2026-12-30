from pathlib import Path
import numpy as np,json,gzip,struct,math,hashlib
D=Path(__file__).resolve().parent
def load(name):
 b=gzip.decompress((D/(name+'.mesh.gz')).read_bytes());n=struct.unpack_from('<I',b,8)[0]
 t=np.frombuffer(b,dtype=[('page','<u4'),('v','<f4',(3,11))],offset=12,count=n)
 assert len(b)==12+136*n
 v=t['v'][:,:,:3].astype('float64')[:,:,[0,2,1]];v[:,:,1]*=-1
 return v,t
def rotate(p,a,axis,pin):
 a=np.deg2rad(a);c=math.cos(a);s=math.sin(a)
 R=np.array([[1,0,0],[0,c,-s],[0,s,c]]) if axis=='X'else np.array([[c,-s,0],[s,c,0],[0,0,1]])
 return (p-pin)@R.T+pin
q=json.loads((D/'geometry-qa.json').read_text());rr=json.loads((D/'primitive-ranges.json').read_text());assert len(rr)==301
v,t=load('stowed');results={}
for (name,tip,barn,link,blade) in [('tip',29,0,0,0),('open',0,95,77,90)]:
 w,wdata=load(name);assert np.array_equal(t['page'],wdata['page']);errors={};counts={};unchanged=0;changed=0;invariant=0
 for obj,r in rr.items():
  p=r['parent'];sl=slice(r['first'],r['first']+r['count']);corners=v[sl].reshape(-1,3);observed=w[sl].reshape(-1,3)
  if obj in ['Underfloor ram barrel','Ram sliding chrome rod']:continue
  if p.startswith('01 Tipper'):oracle=rotate(corners,-tip,'X',[0,4.19,1.04])
  elif p.startswith('02 Barn'):
   s=-1 if ' L ' in p else 1
   oracle=rotate(corners,-s*barn,'Z',[s*1.061,4.275,1.57]);oracle=rotate(oracle,-tip,'X',[0,4.19,1.04])
  elif p.startswith('04 Lift'):
   oracle=rotate(corners,link-blade,'X',[0,4.381,.918]);oracle=rotate(oracle,-link,'X',[0,3.78,.64])
  elif p.startswith('03 Tail'):oracle=rotate(corners,-link,'X',[0,3.78,.64])
  else:oracle=corners
  err=float(np.abs(oracle-observed).max(initial=0));errors[p]=max(errors.get(p,0),err);counts[p]=counts.get(p,0)+len(corners);assert err<2.0e-6,(name,obj,err)
  # Projected metric coordinates for each rigid instance must not move across poses.
  assert np.array_equal(t['v'][sl,:,3:5],wdata['v'][sl,:,3:5])
  invariant+=r['count']
  if np.array_equal(corners,observed):unchanged+=1
  else:changed+=1
 results[name]=dict(independent_rigid_corner_comparisons=sum(counts.values()),max_abs_m=max(errors.values()),per_owner_max_coordinate_error=errors,per_owner_corners=counts,unchanged_meshes=unchanged,moved_meshes=changed,exact_uv_triangles=invariant)
n=json.loads((D/'native-out.json').read_text());assert n['reject_corrupt_bank']
for f in [k for k in n if k!='reject_corrupt_bank']:assert n[f]['triangles']==len(t)and n[f]['hashes']['on']!=n[f]['hashes']['off'] and n[f]['matched_depth_changed_rgb']>0
assert abs(q['wheelbase_m']-3.15)<1e-6 and .00<q['loaded_platform_bottom_m']<.10 and q['surface_intersections']==0 and q['negative_control'][1]
(D/'independent-motion.json').write_text(json.dumps(results,indent=2));print(results)
