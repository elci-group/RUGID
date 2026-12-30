"""Reopen master; measure source-component-local outlines and pome surface dimensions from actual vertices."""
import bpy,bmesh,math,numpy as np,json
from pathlib import Path
D=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(D/'ELBIO-T009-V01.blend'))
manifest=json.load(open(D/'organ-manifest.json'))
def vset(name):
 o=bpy.data.objects[name]; coords=np.array([tuple(o.matrix_world@v.co)for v in o.data.vertices],np.float64)
 bm=bmesh.new();bm.from_mesh(o.data);bm.verts.ensure_lookup_table()
 unseen=set(bm.verts);labels=np.empty(len(coords),np.int32);cc=0
 while unseen:
  todo=[unseen.pop()]
  while todo:
   v=todo.pop();labels[v.index]=cc
   for e in v.link_edges:
    q=e.other_vert(v)
    if q in unseen:unseen.remove(q);todo.append(q)
  cc+=1
 bm.free();return coords,labels
leaf,labels=vset('03 Simple deeply lobed two-sided leaves');haw,hl=vset('06 Red pome fruit surfaces')
metrics={'source':'fresh world-space leaf and haw coordinates, per-component membership proven','range_sources':{'blade_length_mm':[25,70],'blade_width_mm':[25,70],'lobes':[3,7],'petiole_mm':[5,25],'haw_body_diameter_mm':[7,11],'thorn_length_mm':[0,20]}}
leafL=[];leafW=[];hawD=[];hawL=[];pet=[];lob=[];mismatch=0
for a in manifest['leaves']:
 start=a['blade_vertex_start'];n=a['blade_vertex_count'];b=leaf[start:start+n]-np.array(a['origin']);assert len(set(labels[start:start+n]))==1 and int(np.sum(labels==labels[start]))==n
 assert abs(np.linalg.norm(a['direction'])-1)<1e-6
 ll=np.ptp(b@np.array(a['direction']))*1000;ww=np.ptp(b@np.array(a['side']))*1000
 assert abs(ll-a['length_m']*1000)<.002 and abs(ww-a["width_m"]*1000)<.02
 leafL.append(ll);leafW.append(ww);pet.append(a['petiole_m']*1000);lob.append(a['lobes'])
for a in manifest['haws']:
 start=a['haws_vertex_start'];n=a['haws_vertex_count'];b=haw[start:start+n]-np.array(a['center']);assert len(set(hl[start:start+n]))==1 and int(np.sum(hl==hl[start]))==n
 ax=np.array(a['axis']);h=b@ax;rr=b-h[:,None]*ax
 hawD.append(2*np.linalg.norm(rr,axis=1).max()*1000);hawL.append(np.ptp(h)*1000)
for vs,lo,hi in [(leafL,25,70),(leafW,25,70),(hawD,7,11),(pet,5,25),(lob,3,7)]:
 assert all(lo<=v<=hi for v in vs),(lo,hi,min(vs),max(vs))
thorns,tl=vset('05 Axillary woody thorns')
thornL=[]
for a in manifest['spines']:
 d=np.array(a['tip'])-np.array(a['root']);l=np.linalg.norm(d);thornL.append(l*1000)
assert all(l<=20 for l in thornL)
# Screen candidate overlap by nominal bound spheres (not exact intersection).
overlap=[];haws=manifest['haws']
for i,a in enumerate(haws):
 for j,b in enumerate(haws[:i]):
  r=(max(a['length_m'],a['diameter_m'])+max(b['length_m'],b['diameter_m']))/2
  gap=np.linalg.norm(np.array(a['center'])-np.array(b['center']))-r
  if gap<0:overlap.append([a['id'],b['id'],gap*1000])
# Store exact pair concerns rather than hide them.
for key,arr in [('actual_leaf_length_mm',leafL),('actual_leaf_width_mm',leafW),('actual_haw_diameter_mm',hawD),('actual_haw_axial_span_mm',hawL),('authored_petiole_mm',pet),('authored_thorn_length_mm',thornL),('authored_lobe_count',lob)]:
 metrics[key]={'count':len(arr),'min':min(arr),'max':max(arr)}
metrics['geometry_dimension_checks']=2*len(leafL)+2*len(hawD)
metrics['nominal_bounding_sphere_overlap_pairs']=overlap;metrics['overlap_scope']='Broad-phase sphere flags only, no exact inter-organ collision test or whole-shrub fit.'
json.dump(metrics,open(D/'metrics.json','w'),indent=2);print(json.dumps(metrics))
