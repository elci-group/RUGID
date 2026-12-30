import bpy,math,collections,json,hashlib
from pathlib import Path
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree
P=Path(__file__).parent;src='/tmp/teef-character-rebuild-v02/masters/TEEF-H03-Leon-Rebuilt.blend'
bpy.ops.wm.open_mainfile(filepath=src);bpy.context.preferences.filepaths.save_version=0
def tree(o):return BVHTree.FromPolygons([v.co for v in o.data.vertices],[p.vertices[:] for p in o.data.polygons],all_triangles=True)
def gate(p):return abs(p.x)<.15 and 1.405<p.z<1.56
def counts(skin,o):
 pairs=tree(skin).overlap(tree(o));return len(pairs),sum(gate(skin.data.polygons[a].center) and gate(o.data.polygons[b].center) for a,b in pairs)
def smooth(t):t=max(0,min(1,t));return t*t*(3-2*t)
J={}
for l in range(3):
 obs=[o for o in bpy.data.objects if o.type=='MESH' and o.get('lod')==l]
 skin=[o for o in obs if o.get('semantic_role')=='skin'][0];B=tree(skin)
 # The ribbed binding spans visible trim, collar and deeply buried sections: avoid standalone large moves.
 for o in obs:
  if o.get('semantic_role') not in ['outfit','underlayer']:continue
  before=counts(skin,o);old=[v.co.copy() for v in o.data.vertices];d=[V((0,0,0)) for v in old];elig=[gate(p) for p in old]
  if not before[1]:continue
  if l==2:continue # original coarse LOD kept after independent pose check revealed regressions
  adj=[set() for v in old]
  for e in o.data.edges:
   i,j=e.vertices;adj[i].add(j);adj[j].add(i)
  for k,p in enumerate(old):
   if not elig[k]:continue
   n0,n,ix,dist=B.find_nearest(p)
   signed=(p-n0).dot(n)
   if abs(signed)>.025:continue
   # Target normal clearance. Limit distance; damp displacement towards ROI edge.
   taper=smooth((p.z-1.405)/.025)*smooth((1.56-p.z)/.018)*smooth((.15-abs(p.x))/.035)
   if signed<.006:d[k]=n*min(.018,max(0,.006-signed))*taper
  for _ in range(3):
   oldd=[x.copy() for x in d]
   for k,nn in enumerate(adj):
    if elig[k] and nn:
     avg=sum((oldd[j] for j in nn),V())/len(nn);d[k]=oldd[k]*.72+avg*.28
  for k,v in enumerate(o.data.vertices):v.co=old[k]+d[k]
  o.data.update()
  after=counts(skin,o)
  # Preserve unaffected exact source; do not admit any worse collar trial.
  if after[1]>=before[1] or after[0]>before[0]:
   for k,v in enumerate(o.data.vertices):v.co=old[k]
   o.data.update();after=before
  moves=[(i,tuple(old[i]),tuple(v.co)) for i,v in enumerate(o.data.vertices) if tuple(v.co)!=tuple(old[i])]
  J[o.name]={'before':before,'after':after,'moved':len(moves),'max_m':max(((V(a)-V(b)).length for i,a,b in moves),default=0),'changed_indices':[x[0] for x in moves]}
  print(o.name,before,after,len(moves),J[o.name]['max_m'])
  if moves:o['collar_fit_scope']='Original source-coordinate attributes retained; only listed collar mesh vertices changed.'
(P/'fit.json').write_text(json.dumps(J,indent=1))
bpy.ops.wm.save_as_mainfile(filepath=str(P/'TEEF-H03-Leon-Collar-Fit.blend'),compress=True)
