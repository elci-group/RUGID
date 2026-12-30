import numpy as np,json,gzip,struct,collections,hashlib
from fractions import Fraction as F
from pathlib import Path
d=json.load(open('owned-pavement-audit.json'));raw=gzip.decompress(Path('/tmp/hackney-luminar-p0-stage/dist/assets/world.bin.gz').read_bytes())
assert len(raw)==881678*48 and hashlib.sha256(raw).hexdigest()=='20edaf7f48d652b25bfd07231291e5cab1d36f5ce0fead893ec5565948370dc2'
a=np.frombuffer(raw,dtype=np.dtype([('xyz','<f4',3),('rgba','u1',4)])).reshape(-1,3)
roles=a['rgba'][:,0,3]; start,end=d['summary']['source_ranges']['routeSurface'];indices=np.arange(start,end)[roles[start:end]==33]
v=a['xyz'][indices];lo=v.min(axis=1);hi=v.max(axis=1)
def area(a,b,c):return (b[0]-a[0])*(c[2]-a[2])-(b[2]-a[2])*(c[0]-a[0])
err=0;num=0;probes=0;preview=0
for r in d['rows']:
 for s in r['support_probes']:
  x=F(r['x'])+F(s['dx']);z=F(r['z'])+F(s['dz'])
  hit=[]
  for j in np.flatnonzero((lo[:,0]<=float(x))&(hi[:,0]>=float(x))&(lo[:,2]<=float(z))&(hi[:,2]>=float(z))):
   i=indices[j];q=struct.unpack_from('<12f',raw,int(i)*48);t=[tuple(map(F,q[k:k+3])) for k in [0,4,8]];p=(x,0,z);den=area(*t)
   if abs(den)<=F(1,100000000):continue
   w=[area(p,t[1],t[2])/den,area(t[0],p,t[2])/den,area(t[0],t[1],p)/den]
   if min(w)<0:continue
   assert sum(w)==1;hit.append((int(i),sum(t[j][1]*w[j] for j in range(3))))
  assert [i for i,y in hit]==[i for i,y in s['witnesses']],(r['atco'],s,hit)
  for (_,y),(_,ay) in zip(hit,s['witnesses']):err=max(err,abs(float(y)-ay));num+=1
  probes+=1
 if r['marker_preview_candidate_y'] is not None:preview+=1;assert len(r['obstruction_triangles'])==0 and r['support_consistent']
 assert r['actual_placement_y'] is None
assert probes==3429 and preview==4 and err<1e-10
print(json.dumps({'rational_probes':probes,'source_pavement_witnesses':num,'max_residual_m':err,'preview_candidates':preview,'production_placements':0}))
