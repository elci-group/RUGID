# Coarse kinematic interference screen, not a physical hinge/seal qualification.
import bpy,math,pathlib,json,collections
from mathutils.bvhtree import BVHTree
R=pathlib.Path(__file__).resolve().parents[1];s=bpy.context.scene;source=[o for o in s.objects if 'source_primitive' in o];parents=[bpy.data.objects['Door.'+k] for k in ('FL','FR','RL','RR')];g=bpy.context.evaluated_depsgraph_get()
def tree(obs):
 verts=[];tri=[];owner=[]
 for o in sorted(obs,key=lambda o:o.name):
  x=o.evaluated_get(g);me=x.to_mesh();me.calc_loop_triangles();off=len(verts);verts.extend(x.matrix_world@v.co for v in me.vertices)
  for t in me.loop_triangles: tri.append(tuple(off+i for i in t.vertices));owner.append(o.name)
  x.to_mesh_clear()
 return BVHTree.FromPolygons(verts,tri,all_triangles=True,epsilon=0),owner
re={}
for p in parents:
 move=[o for o in source if o.parent==p];fixed=[o for o in source if o.parent!=p];ft,fo=tree(fixed);records=[];baseline=None
 for angle in range(0,43,7):
  p.rotation_euler.z=math.radians(angle*(1 if p['preview_open_deg']>0 else -1));bpy.context.view_layer.update();mt,mo=tree(move);pairs=set(mt.overlap(ft))
  if baseline is None: baseline=pairs
  n=pairs-baseline;c=collections.Counter((mo[i],fo[j]) for i,j in n)
  records.append(dict(degrees=angle,all_surface_pairs=len(pairs),new_vs_rest_pairs=len(n),most_common_new_pairs=[dict(moving=x,fixed=y,pairs=k) for (x,y),k in c.most_common(6)]))
 p.rotation_euler.z=0;bpy.context.view_layer.update();re[p.name]=records
(R/'QA/door-clearance.json').write_text(json.dumps(dict(method='Each body leaf, complete evaluated meshes including glass thickness, vs all other donor components with others closed; Blender BVHTree overlap at 0/7/14/21/28/35/42°. Source seam contact kept as rest baseline. Counts broad collision flags for intersecting triangle pairs, not penetration depths, admissible clearance, continuous collision or measured vehicle data.',doors=re),indent=2))
for p,r in re.items():print(p,[(a['degrees'],a['all_surface_pairs'],a['new_vs_rest_pairs']) for a in r],r[-1]['most_common_new_pairs'][:2])
