import json,zipfile,pathlib,gzip,struct,math,zlib,collections,hashlib,io
from fractions import Fraction as F
import numpy as np
D=pathlib.Path(__file__).parent
J=json.load(open(D/'kerb-audit.json'));S=J['summary']
with zipfile.ZipFile('/tmp/sol-merge-1515/asset-input/TEEF-Pilot27-Exact-Neutral-Rest-Recovery-Kit.zip') as z:
 surf=z.read('scene/assets/surfaces.txt');kerb=z.read('scene/assets/kerbs.txt');lower=z.read('scene/assets/lowered.txt');ter=z.read('scene/assets/route-terrain.tld')
 for name,b in zip(['surfaces.txt','kerbs.txt','lowered.txt','route-terrain.tld'],[surf,kerb,lower,ter]):assert hashlib.sha256(b).hexdigest()==S['source_member_sha256'][name]
# Independent exact source decimal values; no reuse of primary point-in-triangle calculation.
sf=[l.split() for l in surf.decode().splitlines()];krows=[l.split() for l in kerb.decode().splitlines()]
sa=np.array([[float(t) for t in x[4:]] for x in sf]).reshape(-1,3,2);lo=sa.min(axis=1);hi=sa.max(axis=1)
ka=np.array([[float(t) for t in x] for x in krows]);a=ka[:,:2];b=ka[:,2:];dx=b-a;norm=(dx*dx).sum(axis=1)
def sqdist(p,a,b):return sum((p[i]-a[i])**2 for i in range(2)) if a==b else dist_fraction(p,a,b)
def dist_fraction(p,a,b):
 u=[b[i]-a[i] for i in range(2)];v=[p[i]-a[i] for i in range(2)]
 t=min(F(1),max(F(0),(sum(u[i]*v[i] for i in range(2)) / sum(x*x for x in u))))
 q=[a[i]+t*u[i] for i in range(2)];return sum((p[i]-q[i])**2 for i in range(2))
def source_ids(p):
 q=np.array(p,float);hits=[]
 for i in np.flatnonzero(np.all(lo<=q+1e-9,axis=1)&np.all(hi>=q-1e-9,axis=1)):
  a,b,c=[tuple(F(x) for x in sf[i][k:k+2]) for k in (4,6,8)]
  def side(a,b,c):return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
  v=tuple(map(F,p));tri=side(a,b,c);sgn=[side(a,b,v),side(b,c,v),side(c,a,v)]
  if tri and all(z*tri>=0 for z in sgn):hits.append(int(i))
 return hits
# Independently reconstruct source terrain sample from int16 delta rows.
x0,z0,step,w,h,bs,count=struct.unpack_from('<7I',ter,8);assert ter[:8]==b'TEEFLD2\0' and bs==64
cache={}
def lattice(a,b):
 if not(0<=a<w and 0<=b<h):return None
 i=(b//64)*((w+63)//64)+a//64
 if i not in cache:
  off,size=struct.unpack_from('<II',ter,36+8*i);d=zlib.decompress(ter[36+8*count+off:36+8*count+off+size]);arr=struct.unpack_from('<4096h',d);rows=[]
  for y in range(64):
   out=[];prev=-32768
   for raw in arr[y*64:(y+1)*64]:
    prev=raw+prev if raw!=-32768 and prev!=-32768 else raw;out.append(prev)
   rows.append(out)
  cache[i]=rows
 v=cache[i][b%64][a%64];return None if v==-32768 else v*.2
# The native sample uses float32 BNG arithmetic order (Easting + x, etc); independent double equivalent
# evaluated at these same quantized sample fractions, enough to distinguish crossing facet error.
def sample(x,z):
 fx=np.float32
 u=float(fx(fx(fx(fx(x)+fx(536576))-fx(x0))/fx(step))-fx(.5));v=float(fx(fx(fx(fx(z)+fx(z0))-fx(186112))/fx(step))-fx(.5))
 if not(0<=u<w-1 and 0<=v<h-1):return None
 a,b=math.floor(u),math.floor(v);u-=a;v-=b
 nw,se,side=lattice(a,b),lattice(a+1,b+1),lattice(a+1,b) if u>=v else lattice(a,b+1)
 if None in [nw,se,side]:return None
 return nw*(1-u)+se*v+side*(u-v) if u>=v else nw*(1-v)+se*u+side*(v-u)
low=np.loadtxt(io.BytesIO(lower))[:,1:].astype(np.float32);la,lb=low[:,:2],low[:,2:]
def offset(p):
 x,z=np.asarray(p,np.float32)
 dd=2.75
 for aa,bb in zip(la,lb):
  if abs(float(aa[0])-float(x))<5 and abs(float(aa[1])-float(z))<5:
   q=float(dist_fraction((F(float(x)),F(float(z))),tuple(map(F,map(float,aa))),tuple(map(F,map(float,bb)))))
   dd=min(dd,math.sqrt(q))
 a=max(0,min(1,dd/1.6));return .106*a*a*(3-2*a)
# Read corresponding browser face heights for the role probes.
raw=gzip.decompress(pathlib.Path('/tmp/hackney-luminar-p0-stage/dist/assets/world.bin.gz').read_bytes());assert hashlib.sha256(raw).hexdigest()==S['browser_world_raw_sha256']
world=np.frombuffer(raw,dtype=[('xyz','<f4',3),('rgba','u1',4)]).reshape(-1,3)
n={}
for line in (D/'native-result.txt').read_text().splitlines()[1:]:
 t=line.split();n[int(t[0]),int(t[1])]=t
assert len(n)==606
nerr=0;nearest_checks=0;rational_candidates=0;anchor_roles_checked=0;side_checked=0;kerb_checks=0;curb_residual=0;browser_deltas=[];qual=[];terrain_valid=0
for i,r in enumerate(J['rows']):
 p=np.array(r['xz']);v=p-a
 # Geometric alternate distance via endpoint classification and perpendicular cross.
 dot=np.sum(v*dx,axis=1);c=np.cross(dx,v);e=np.sum((p-b)**2,axis=1);d2=np.where(dot<0,np.sum(v*v,axis=1),np.where(dot>norm,e,c*c/norm))
 mn=float(d2.min());potential=np.flatnonzero(d2<=mn+1e-5);near=int(r['nearest_source_kerb_index'])
 keys=[(dist_fraction(tuple(map(F,r['xz'])),tuple(map(F,krows[j][:2])),tuple(map(F,krows[j][2:]))),int(j)) for j in potential]
 # If equal shared endpoint, same first-index tie break by distance/row. Numeric ties may differ by sub-µm.
 best=min(x[0] for x in keys);lookup={idx:dd for dd,idx in keys}
 assert near in lookup and abs(float(lookup[near]-best))<1e-8, (i,near,keys)
 assert abs(math.sqrt(float(lookup[near]))-r['nearest_source_kerb_distance_m'])<1e-9
 nearest_checks+=1;rational_candidates+=len(keys)
 t=n[i,0];actual=sample(*r['xz']);assert (actual is not None)==bool(int(t[7]))
 if actual is not None:nerr=max(nerr,abs(actual-float(t[8])));terrain_valid+=1
 assert r['production_placement_y'] is None and r['physical_stop_or_cage'] is None
 if 'anchor_source_triangles' in r:
  got=source_ids(tuple(map(str,r['xz']))); assert got==r['anchor_source_triangles'],(i,got,r['anchor_source_triangles']);anchor_roles_checked+=1
 if r['status']!='SOURCE_KERB_AND_ROLE_ADJACENCY_DIAGNOSTIC_ONLY':continue
 assert int(t[6])==33 and int(t[7])==1
 browser_local=[];nativeheights=[];heights=[]
 for qi,q in enumerate(r['chain_samples']):
  native=n[i,qi+1];idx=q['source_segment'];u=float(native[3]);assert int(native[2])==idx
  pts=np.array(krows[idx],float).astype(np.float32).reshape(2,2)
  h0,h1=[sample(*p) for p in pts];hh=[offset(p) for p in pts]
  a0=(1-u)*(h0+.032)+u*(h1+.032);a1=a0+(1-u)*hh[0]+u*hh[1]
  curb_residual=max(curb_residual,abs(a0-float(native[11])),abs(a1-float(native[12])))
  assert int(native[7]) and int(native[15]) and abs(float(native[12])-float(native[11])-.106)<.00001
  heights.append(float(native[12])-float(native[11]));kerb_checks+=1
  nativeheights.append([float(native[11]),float(native[12])])
  for si,pr in enumerate(q['side_samples']):
   actual=source_ids(tuple(map(str,pr['xz'])));assert actual==pr['source_faces'];rr=sorted({int(sf[j][0]) for j in actual});assert rr==pr['source_roles']==([33] if si<2 else [31])
   n1=n[i,100+4*qi+si];assert int(n1[6])==rr[0] and int(n1[7])==1
   pp=pr['xz'];g=sample(*pp);nerr=max(nerr,abs(g-float(n1[8])))
   # Browser-native level: interpolate actual rendered triangles over same XZ source probe.
   y=[]
   for bf in pr["browser_faces"]:
    assert int(world["rgba"][bf,0,3])==rr[0]
    vv=world["xyz"][bf].astype(float);v0=vv[0];u1=vv[1]-v0;u2=vv[2]-v0
    uv=np.linalg.solve(np.stack((u1[[0,2]],u2[[0,2]]),axis=1),np.array(pp)-v0[[0,2]])
    assert min(uv)>-1e-3 and sum(uv)<1.001
    y.append(float(v0[1]+uv[0]*u1[1]+uv[1]*u2[1]))
   ny=float(n1[9 if si<2 else 10]);d=sum(y)/len(y)-ny;browser_deltas.append(d);browser_local.append(d);side_checked+=1
 qual.append({'atco':r['atco'],'native_kerb_station_base_top_y_m':nativeheights,'kerb_height_range_m':[min(heights),max(heights)],'browser_minus_native_surface_range_m':[min(browser_local),max(browser_local)],'anchor_wave09_marker_preview':bool(next(x for x in json.load(open('/tmp/bus-stop-native-wave09/owned-pavement-audit.json'))['rows'] if x['atco']==r['atco'])['marker_preview_candidate_y'] is not None),'actual_placement_y':None})
out={'exact_nearest_anchor_checks':nearest_checks,'exact_rational_shortlist_comparisons':rational_candidates,'exact_source_anchor_role_checks':anchor_roles_checked,'source_side_probes_rational_and_native':side_checked,
     'native_kerb_station_checks':kerb_checks,'native_route_terrain_valid_anchors':terrain_valid,'native_terrain_max_independent_residual_m':nerr,'native_kerb_height_max_independent_residual_m':curb_residual,
     'browser_minus_native_same_role_probe_range_m':[min(browser_deltas),max(browser_deltas)],'median_browser_minus_native_m':float(np.median(browser_deltas)),'9_source_kerb_diagnostics':qual,'production_placements':0}
assert nearest_checks==381 and side_checked==180 and kerb_checks==45 and len(qual)==9 and nerr<.00002 and curb_residual<.00002
(D/'independent-proof.json').write_text(json.dumps(out,indent=2)+'\n');print({k:v for k,v in out.items() if k!='9_source_kerb_diagnostics'})
