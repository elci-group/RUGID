import bpy,json,math,pathlib,collections
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
R=pathlib.Path(__file__).resolve().parent
s=bpy.context.scene;src=sorted([o for o in s.objects if 'source_primitive' in o],key=lambda o:o.name);g=bpy.context.evaluated_depsgraph_get()
def extract(obs):
 vs=[];ts=[];names=[]
 for o in obs:
  x=o.evaluated_get(g);me=x.to_mesh();me.calc_loop_triangles();off=len(vs);vs.extend(x.matrix_world@v.co for v in me.vertices)
  for t in me.loop_triangles:ts.append(tuple(off+i for i in t.vertices));names.append(o.name)
  x.to_mesh_clear()
 return vs,ts,names
report={};axes={}
for sd in 'LR':
 p=s.objects['Door.F'+sd];sgn=1 if sd=='L' else -1;hw=s.objects['Hinge.Hardware.Fixed__03.'+('4' if sd=='L' else '3')];hcoords=[hw.matrix_world@v.co for v in hw.data.vertices]
 bounds=([min(v[q] for v in hcoords) for q in range(3)],[max(v[q] for v in hcoords) for q in range(3)])
 xlo,xhi=bounds[0][0],bounds[1][0];ylo,yhi=sorted((abs(bounds[0][1]),abs(bounds[1][1])))
 mv,mt,mo=extract([o for o in src if o.parent==p]);fv,ft,fo=extract([o for o in src if o.parent!=p]);f=BVHTree.FromPolygons(fv,ft,all_triangles=True,epsilon=0);base=set(BVHTree.FromPolygons(mv,mt,all_triangles=True,epsilon=0).overlap(f))
 def eval(x,y,step=1,detail=False):
  out=[];pv=Vector((x,sgn*y,0))
  for i in range(1,round(42/step)+1):
   a=i*step;rot=Matrix.Rotation(math.radians(-sgn*a),3,'Z');b=BVHTree.FromPolygons([pv+rot@(v-pv) for v in mv],mt,all_triangles=True,epsilon=0)
   pairs=set(b.overlap(f));delta=pairs-base;d={}
   if detail:d=dict(collections.Counter((mo[i],fo[j]) for i,j in delta))
   out.append([a,len(delta),len(pairs),sorted([[k[0],k[1],v] for k,v in d.items()])])
  return out
 def summarize(r):return dict(sum_new=sum(i[1] for i in r),peak_new=max(i[1] for i in r),at42=r[-1][1],all_pairs42=r[-1][2],nonzero_angles=sum(i[1]>0 for i in r),all_pairs_nonzero_angles=sum(i[2]>0 for i in r))
 prior=eval(p.location.x,abs(p.location.y),step=.5);old=summarize(prior);cands=[]
 xs=[.397,.408,.419,.427,.433,.438,.443,.445]
 ys=[ylo+.0008,ylo+.0025,(yhi+ylo)/2,yhi-.001,yhi]
 for x in xs:
  for yy in ys:
   rows=eval(x,yy,step=1);summ=summarize(rows);cands.append([summ['sum_new'],summ['peak_new'],summ['at42'],x,yy])
 cands.sort()
 # Material clearance gate: require sampled peak no worse than previous; prefer physical hinge-bbox
 # axis, early release and reduction of integrated intersections. No claim of measured axis.
 good=[]
 for c in cands:
  _sum,_peak,_,_,_=c
  if _peak<=old['peak_new']+5:good.append(c)
 if len(good)<3:good=cands
 finals=[]
 for *_,x,yy in good[:8]:
  rows=eval(x,yy,.5,True);s2=summarize(rows);finals.append(dict(x=x,y=yy,summary=s2,rows=rows))
 exact=[w for w in finals if w['summary']['peak_new']<=old['peak_new'] and w['summary']['sum_new']<old['sum_new'] and w['summary']['at42']<=old['at42']]
 if exact:
  winner=min(exact,key=lambda w:(w['summary']['sum_new'],w['summary']['peak_new'],w['summary']['at42']))
  axes[sd]=[winner['x'],sgn*winner['y'],p.location.z]
 else:winner=None
 report[sd]=dict(hardware_bbox_blender=bounds,grid_candidates=cands,prior_pose_summary=old,prior_pose_rows=prior,finalists=finals,chosen=winner)
 print(sd,old, 'winning', None if not winner else (axes[sd],winner['summary']),flush=True)
(R/'fit-pivot.json').write_text(json.dumps(report,separators=(',',':')))
(R/'selected-axes.json').write_text(json.dumps(axes,indent=2))
