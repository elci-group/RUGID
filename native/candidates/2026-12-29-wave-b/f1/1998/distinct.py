"""Actual geometry-only silhouettes of four exact saved masters on same 75mm physical grid."""
import bpy,hashlib,numpy as np,json,math
from pathlib import Path
D=Path(__file__).parent
registry=json.load(open('/tmp/teef-f1-1987/season-build-register.json'))
if isinstance(registry,dict):
 rows=next((v for v in registry.values() if isinstance(v,list) and len(v)==40),None)
else:rows=registry
assert rows is not None
files={1987:Path('/tmp/teef-f1-1987/TEEF-F1-1987-Signal-Orange.blend'),2022:Path('/tmp/teef-f1-2022/TEEF-F1-2022-Petrol-Horizon.blend'),2026:Path('/tmp/teef-f1-model/TEEF-F1-2026-LUMEN26.blend'),1998:D/'TEEF-F1-1998-Pistachio-Ink.blend'}
new=json.load(open(D/'geometry-receipt.json'))['blend_sha256']
masks={};sha={}
pitch=.075
for y,f in files.items():
 h=hashlib.sha256(f.read_bytes()).hexdigest();sha[y]=h
 if y!=1998:
  row=next(r for r in rows if int(r['year'])==y);assert row['master_sha256']==h
 else:assert h==new
 bpy.ops.wm.open_mainfile(filepath=str(f));bpy.context.scene.frame_set(1)
 pts=[]
 for o in bpy.data.objects:
  if o.type!='MESH' or o.hide_render or o.name.startswith('Stage') or o.get('decal_candidate'):continue
  v=np.array([tuple(o.matrix_world@q.co)for q in o.data.vertices]);o.data.calc_loop_triangles();pts.extend(v[np.array([tuple(t.vertices)for t in o.data.loop_triangles])].tolist())
 tri=np.array(pts);masks[y]={}
 for axis in (1,2):
  X=np.arange(-3.0,3.5,pitch);Y=np.arange(-1.2,1.6,pitch);mask=np.zeros((len(Y),len(X)),dtype=bool)
  for (a,b,c)in tri[:,:,[0,axis]]:
   den=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
   if abs(den)<1e-12:continue
   lo=max(0,np.searchsorted(X,min(a[0],b[0],c[0]),side='left'));hi=min(len(X),np.searchsorted(X,max(a[0],b[0],c[0]),side='right'));yl=max(0,np.searchsorted(Y,min(a[1],b[1],c[1]),side='left'));yh=min(len(Y),np.searchsorted(Y,max(a[1],b[1],c[1]),side='right'))
   if lo>=hi or yl>=yh:continue
   xx=X[None,lo:hi]-a[0];yy=Y[yl:yh,None]-a[1];u=(xx*(c[1]-a[1])-yy*(c[0]-a[0]))/den;w=((b[0]-a[0])*yy-(b[1]-a[1])*xx)/den;mask[yl:yh,lo:hi]|=(u>=0)&(w>=0)&(u+w<=1)
  masks[y][axis]=mask
out={}
for y in (1987,2022,2026):
 d={}
 for axis in (1,2):
  a=masks[1998][axis];b=masks[y][axis];d['top'if axis==1 else 'side']={'IoU':float(np.sum(a&b)/np.sum(a|b)), 'unique_1998_cells':int(np.sum(a&~b)), 'unique_prior_cells':int(np.sum(b&~a))}
 out[y]=d
(D/'distinctness.json').write_text(json.dumps({'source_shas':sha,'pitch_m':pitch,'comparison':out,'scope':'Actual neutral projected mesh triangle occupancy; shared primitive routines are allowed; not aerodynamic similarity or OEM test.'},indent=2));print(out,flush=True)
