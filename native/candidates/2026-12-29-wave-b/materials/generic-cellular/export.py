"""Compress closed display strut meshes into a generic editable OBJ; intersections at graph joints are not Boolean-welded."""
import numpy as np, io,zipfile,hashlib
from pathlib import Path
with open('lattice.txt') as f:
 nn,ne=map(int,f.readline().split());p=np.array([list(map(float,f.readline().split())) for _ in range(nn)])
 e=[f.readline().split() for _ in range(ne)]
out=io.StringIO();out.write('# Synthetic cellular specimen; dimensionless coordinates.\nmtllib lattice.mtl\nusemtl BoneVisualProxy\n')
n=0;tri=0
for i,x in enumerate(e):
 a,b,kind=map(int,x[:3]);q,w=p[a],p[b];direction=w-q;direction/=np.linalg.norm(direction);axis=np.array([1.,0,0]) if abs(direction[1])>.9 else np.array([0,1.,0]);u=np.cross(direction,axis);u/=np.linalg.norm(u);v=np.cross(direction,u);r=.021 if kind==2 else .015 if kind==3 else .018
 out.write(f'o strut_{i:04d}\n')
 for c in (q,w):
  for j in range(10):
   t=2*np.pi*j/10;k=c+r*(u*np.cos(t)+v*np.sin(t));out.write('v %.7f %.7f %.7f\n'%tuple(k))
 for j in range(10):
  a=n+j+1;b=n+(j+1)%10+1;c=b+10;d=a+10
  out.write(f'f {a} {b} {c}\nf {a} {c} {d}\n');tri+=2
 for j in range(1,9):
  out.write(f'f {n+1} {n+j+2} {n+j+1}\nf {n+11} {n+j+11} {n+j+12}\n');tri+=2
 n+=20
assert n==ne*20 and tri==ne*36
mtl='newmtl BoneVisualProxy\nKd 0.85 0.80 0.65\n' # standalone OBJ semantic visual proxy; native renderer uses actual cooked page.
with zipfile.ZipFile('RUGID-Cellular-Lattice-Candidate.zip','w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
 for name in ['lattice.py','lattice.txt','render.cpp','review.py','export.py','audit.json','native.log','native-hashes.json','README.md']:
  z.write(name)
 z.writestr('lattice.obj',out.getvalue());z.writestr('lattice.mtl',mtl)
 print('editable display mesh',n,'vertices',tri,'triangles')
