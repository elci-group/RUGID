import bpy,sys,json,hashlib
from pathlib import Path
import numpy as np
D=Path(__file__).resolve().parent
M=Path('/tmp/teef-character-rebuild-v02/masters')
for p in sorted(M.glob('*.blend')):
 bpy.ops.wm.open_mainfile(filepath=str(p));id=p.name.split('-')[1];r=bpy.data.objects['HM08 original source reference • NOT weighted'];b=r.data.bones
 o=next(o for o in bpy.data.objects if o.type=='MESH' and o.get('semantic_role')=='skin' and o.get('lod')==0)
 coords=np.array([tuple(v.co) for v in o.data.vertices]);ix=np.array([q.vertices[:] for q in o.data.polygons],np.int32);q=coords[ix];centre=q.mean(axis=1);a=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]);area=np.linalg.norm(a,axis=1)/2
 chin=np.array(b['jaw'].tail_local);top=np.array(b['head'].tail_local);eye=(np.array(b['eye.L'].head_local)+np.array(b['eye.R'].head_local))/2;eye_sep=np.linalg.norm(np.array(b['eye.L'].head_local)-np.array(b['eye.R'].head_local))
 # Face patch from the actual exterior: from just below mouth/chin to forehead, anterior to cranial root.
 # Keep side cheeks, avoid skull back, neck and scalp. These are artistic regions, not anatomy or injury maps.
 zlo=chin[2]-.012;zhi=eye[2]+.58*(top[2]-eye[2]);ymax=float(b['head'].head_local.y)-.003
 # Clip inclusion using triangle centroid; boundaries are complete source triangles, no invented geometry.
 eligible=(centre[:,2]>=zlo)&(centre[:,2]<=zhi)&(centre[:,1]<=ymax)&(area>1e-12)
 # Include facial forehead a little above actual eye anchors, not hair/eyebrow/eye/teeth surfaces.
 face_ids=np.array([v.value for v in o.data.attributes['source_face'].data],np.int32)
 q=q[eligible];fi=face_ids[eligible];verts=ix[eligible];m=dict(id=id,master=p.name,master_sha256=hashlib.sha256(p.read_bytes()).hexdigest(),skin_object=o.name,selection='source LOD0 skin anterior facial patch; complete source triangles selected by centroid; eyes/hair/teeth and garment separate',zlo_m=float(zlo),zhi_m=float(zhi),ymax_m=float(ymax),eye=eye.tolist(),eye_sep=float(eye_sep),chin=chin.tolist(),top=top.tolist(),triangles=len(fi),area_m2=float(area[eligible].sum()),bounds_min=q.min(axis=(0,1)).tolist(),bounds_max=q.max(axis=(0,1)).tolist())
 # preserve source face IDs and current source LOD0 edit-vertex indices
 np.savez_compressed(D/f'{id}-source.npz',tri=q,source_face=fi,source_vertex=verts)
 (D/f'{id}-source.json').write_text(json.dumps(m,indent=2));print(id,len(fi),m['area_m2'],m['bounds_min'],m['bounds_max'],flush=True)
