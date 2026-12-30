import bpy,bmesh,math
from mathutils import Vector as V
from math import sin,cos,pi
Z=V((0,0,1))
class Mesh:
 def __init__(self):self.v=[];self.f=[];self.uv=[];self.roles=[]
 def vert(self,p):self.v.append(tuple(p));return len(self.v)-1
 def face(self,f,uv,role):self.f.append(f);self.uv.append(uv);self.roles.append(role)
 def finish(self,name,props):
  me=bpy.data.meshes.new(name);me.from_pydata(self.v,[],self.f);me.update();o=bpy.data.objects.new(name,me);C.objects.link(o)
  for m in M.values():me.materials.append(m)
  layer=me.uv_layers.new(name='MetricUV')
  for i,p in enumerate(me.polygons):
   p.material_index=self.roles[i]-71;p.use_smooth=True
   for j,k in enumerate(p.loop_indices):layer.data[k].uv=self.uv[i][j]
  bm=bmesh.new();bm.from_mesh(me);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(me);bm.free();me.update()
  for k,v in props.items():o[k]=v
  return o
def axes(d):
 d=d.normalized();a=d.cross(Z)
 if a.length<.001:a=d.cross(V((1,0,0)))
 a.normalize();return a,d.cross(a).normalized()
def tube(m,pts,rads,role,n=8):
 rings=[];dist=[0.]
 for i,p in enumerate(pts):
  if i:dist.append(dist[-1]+(p-pts[i-1]).length)
  tangent=(pts[min(i+1,len(pts)-1)]-pts[max(0,i-1)]).normalized()
  a,b=axes(tangent)
  if i:
   a=(last-a*0-tangent*tangent.dot(last))
   if a.length<.001:a,b=axes(tangent)
   else:a.normalize();b=tangent.cross(a).normalized()
  last=a.copy()
  rings.append([m.vert(p+rads[i]*(a*cos(2*pi*j/n)+b*sin(2*pi*j/n))) for j in range(n)])
 for i in range(len(pts)-1):
  for j in range(n):
   k=(j+1)%n;scale=pi*(rads[i]+rads[i+1]);u0=scale*j/n;u1=scale*(j+1)/n;m.face([rings[i][j],rings[i][k],rings[i+1][k],rings[i+1][j]],[(u0,dist[i]),(u1,dist[i]),(u1,dist[i+1]),(u0,dist[i+1])],role)
 for i in (0,len(pts)-1):
  center=m.vert(pts[i]);r=rads[i]
  for j in range(n):
   k=(j+1)%n;m.face([center,rings[i][j],rings[i][k]],[(0,0),(r*cos(2*pi*j/n),r*sin(2*pi*j/n)),(r*cos(2*pi*k/n),r*sin(2*pi*k/n))],role)
def shell(m,fn,normal,L,W,th,role,N=10,K=8):
 # Smooth thickened curved panel with closed perimeter and distinct side UV strips.
 r=K+1;count=(N+1)*r;idx=[]
 for side in (1,-1):
  for i in range(N+1):
   for j in range(K+1):idx.append(m.vert(fn(i/N,(2*j/K-1))+normal*side*th/2))
 for off in (0,count):
  for i in range(N):
   for j in range(K):
    a=i*r+j;f=[a,a+1,a+r+1,a+r];uv=[(L*i/N,W*j/K),(L*i/N,W*(j+1)/K),(L*(i+1)/N,W*(j+1)/K),(L*(i+1)/N,W*j/K)]
    m.face([idx[x+off] for x in f],uv,role[bool(off)] if isinstance(role,tuple) else role)
 def edge(a,b):
  w=(V(m.v[idx[a]])-V(m.v[idx[b]])).length;m.face([idx[a],idx[b],idx[b+count],idx[a+count]],[(0,0),(w,0),(w,th),(0,th)],role[0] if isinstance(role,tuple) else role)
 for i in range(N):
  for j in (0,K):edge(i*r+j,(i+1)*r+j)
 for i in (0,N):
  for j in range(K):edge(i*r+j,i*r+j+1)
def bez(a,b,c,d,N):
 return [a*(1-t)**3+b*3*(1-t)**2*t+c*3*(1-t)*t*t+d*t**3 for t in [j/N for j in range(N+1)]]
