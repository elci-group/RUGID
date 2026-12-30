import json,gzip,struct,math,hashlib
from fractions import Fraction as F
from pathlib import Path
r=json.load(open('vertical-audit.json'))
src=Path('/tmp/hackney-luminar-p0-stage/dist/assets/world.bin.gz')
assert hashlib.sha256(src.read_bytes()).hexdigest()==r['source_sha256']['world.bin.gz']
b=gzip.decompress(src.read_bytes())
maxerr=0;n=0
for x in r['rows']:
 i=x['nearest_mesh_triangle']
 if i is None:continue
 q=struct.unpack_from('<12f',b,i*48)
 a,c,d=[list(map(F,q[k:k+3])) for k in [0,4,8]]
 # independent exact determinant area method
 def area(t,u,v):return (u[0]-t[0])*(v[2]-t[2])-(u[2]-t[2])*(v[0]-t[0])
 p=[F(x['x']),F(0),F(x['z'])]
 den=area(a,c,d); assert den
 weights=[area(p,c,d)/den,area(a,p,d)/den,area(a,c,p)/den]
 assert sum(weights)==1 and min(weights)>=-F(1,10_000_000)
 y=sum(t[1]*w for t,w in zip([a,c,d],weights))
 e=abs(float(y)-x['nearest_mesh_y']); assert e<1e-10
 maxerr=max(maxerr,e);n+=1
assert n==370
print(json.dumps({'exact_triangle_barycentric_witnesses':n,'maximum_difference_m':maxerr,'actual_placements':0}))
