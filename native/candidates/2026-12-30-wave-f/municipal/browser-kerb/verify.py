import numpy as np,gzip,json,hashlib
from pathlib import Path
from PIL import Image
D=Path(__file__).parent;O=Path('/tmp/hackney-luminar-p0-stage/dist/assets')
def read(f):return gzip.decompress(f.read_bytes())
vtype=np.dtype([('pos','<f4',3),('rgba','u1',4)])
world=np.frombuffer(read(O/'world.bin.gz'),vtype).reshape(-1,3)
k=np.frombuffer(read(D/'dist/assets/pilot27-kerb.bin.gz'),vtype).reshape(-1,6)
meta=json.loads((O/'meta.json').read_text());counts=meta['meshes']['world']['sourceTriangleCounts'];a=counts['ground'];b=a+counts['routeSurface'];assert b-a==69177
# Use exact quantised source endpoints as map keys. Multiple heights/roles retained.
from collections import defaultdict
tab=defaultdict(list)
for face in world[a:b]:
 role=int(face[0]['rgba'][3])
 for x,y,z in face['pos']:tab[(float(x),float(z),role)].append(float(y))
y={}
for role,indices in [(31,[0,1]),(33,[5,2])]:
 diff=[];miss=0
 for f in k:
  for x,yy,z in f['pos'][indices]:
   heights=tab.get((float(x),float(z),role),[])
   if not heights:miss+=1;continue
   diff.append(min((float(yy)-v for v in heights),key=abs))
 y[role]=dict(match=len(diff),unmatched=miss,max_abs_m=max(map(abs,diff)),median_m=float(np.median(diff)),over_25mm=sum(abs(d)>.025 for d in diff))
def keys(arr):
 p=arr['pos'];t=p.reshape(-1,3,3);return {tuple(sorted(map(tuple,face))) for face in t}
# All baseline near-vertical faces eligible for exact geometric equality; winding/order-independent.
def subset(w):
 p=w['pos'];a,b,c=p[:,0],p[:,1],p[:,2];return w[(a[:,0]-b[:,0])*(c[:,2]-b[:,2])==(a[:,2]-b[:,2])*(c[:,0]-b[:,0])]
kk=keys(k);dup=sum(len(keys(subset(w))&kk) for w in np.array_split(world,20))
on=np.asarray(Image.open(D/'on.png'));off=np.asarray(Image.open(D/'off.png'));re=np.asarray(Image.open(D/'repeat.png'));assert np.array_equal(on,re)
delta=np.any(on!=off,axis=2); yy,xx=np.where(delta)
print(json.dumps(dict(commonTriangles=dup,unique_new_tris=len(kk),seams=y,changedPixels=int(delta.sum()),bounds=[int(xx.min()),int(yy.min()),int(xx.max()),int(yy.max())])),flush=True)
