import bpy,math
from mathutils import Vector,Matrix
from math import radians
O=bpy.data.objects
def setpose(tip=0,barn=0,link=0,blade=0):
 b=O['01 Tipper body X hinge'];b.rotation_euler.x=-radians(tip)
 for s,n in [(-1,'L'),(1,'R')]:O['02 Barn '+n+' Z hinge'].rotation_euler.z=-s*radians(barn)
 l=O['03 Tail lift linkage X hinge'];l.rotation_euler.x=-radians(link);O['04 Lift blade pitch'].rotation_euler.x=-radians(blade-link)
 bpy.context.view_layer.update()
 bp=Vector(b['origin'])
 for name in ['Underfloor ram barrel','Ram sliding chrome rod']:
  r=O[name];a=Vector(r['base']);c=Vector(r['neutral_target']);d=b.matrix_world@(c-bp)
  # Barrel preserves its physical length; rod changes total span within the illustrative staging range.
  e0=c-a;e1=d-a
  R=e0.rotation_difference(e1).to_matrix().to_4x4()
  if name.startswith('Ram sliding'):
   v=e0.normalized();e=Matrix.Identity(3)
   for i in range(3):
    for j in range(3):e[i][j]+=(e1.length/e0.length-1)*v[i]*v[j]
   T=R@e.to_4x4()
  else:T=R
  # mesh verts are neutral world coordinates; apply affine matrix to them directly;
  # do not ask Blender to decompose skewed world transform.
  if 'neutral_xyz' not in r:
   r['neutral_xyz']=[k for q in r.data.vertices for k in q.co]
  xyz=r['neutral_xyz']
  for i,vert in enumerate(r.data.vertices):
   p=Vector(xyz[3*i:3*i+3]);vert.co=a+T.to_3x3()@(p-a)
  r.data.update()
 bpy.context.view_layer.update()
 return (d-a).length
