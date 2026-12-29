import bpy, json, numpy as np, hashlib
from pathlib import Path
P=Path(__file__).resolve().parent
bpy.context.scene.frame_set(1)
src=Path(bpy.data.filepath)
# Projection onto the X,Y plane using evaluated render-visible mesh triangles.
objects=[o for o in bpy.context.scene.objects if o.type=='MESH' and not o.hide_render and o.name!='Stage ground']
alltris=[]
dg=bpy.context.evaluated_depsgraph_get()
for o in objects:
 eo=o.evaluated_get(dg); mesh=eo.to_mesh(); mesh.calc_loop_triangles()
 verts=[eo.matrix_world@v.co for v in mesh.vertices]
 for t in mesh.loop_triangles: alltris.append([(-verts[i].x,verts[i].y) for i in t.vertices])
 eo.to_mesh_clear()
tri=np.asarray(alltris)
bounds=[tri.min(axis=(0,1)).tolist(),tri.max(axis=(0,1)).tolist()]
result={'source_sha256':hashlib.sha256(src.read_bytes()).hexdigest(),'source_name':src.name,'frame':1,'render_visible_mesh_count':len(objects),'triangle_count':len(tri),'projection':'-Blender X, Blender Y; all visible vehicle meshes projected from above (not a planar section). No ground, stage or hidden internals. Stationary solid extrusion approximation.','bounds_m':bounds,'grids':[]}
for nx,ny in [(240,90),(360,135)]:
 dx=18/nx; x0=-7.; y0=-ny*dx/2
 mask=np.zeros((ny,nx),dtype=bool)
 X=x0+(np.arange(nx)+.5)*dx;Y=y0+(np.arange(ny)+.5)*dx
 for a,b,c in tri:
  den=np.cross(b-a,c-a)
  if abs(den)<1e-13:continue
  lo=max(0,int(np.searchsorted(X,min(a[0],b[0],c[0]),side='left')));hi=min(nx,int(np.searchsorted(X,max(a[0],b[0],c[0]),side='right')))
  ly=max(0,int(np.searchsorted(Y,min(a[1],b[1],c[1]),side='left')));hy=min(ny,int(np.searchsorted(Y,max(a[1],b[1],c[1]),side='right')))
  xx=X[lo:hi][None,:]-a[0]; yy=Y[ly:hy][:,None]-a[1]
  u=(xx*(c[1]-a[1])-yy*(c[0]-a[0]))/den;w=((b[0]-a[0])*yy-(b[1]-a[1])*xx)/den
  mask[ly:hy,lo:hi]|=(u>=0)&(w>=0)&(u+w<=1)
 name=f'car-{nx}.bin'; (P/name).write_bytes(mask.astype(np.uint8).tobytes())
 result['grids'].append({'nx':nx,'ny':ny,'dx_m_visual_only':dx,'x0_m':x0,'y0_m':y0,'solid_cells':int(mask.sum()),'projected_area_m2':float(mask.sum()*dx*dx),'mask_sha256':hashlib.sha256((P/name).read_bytes()).hexdigest()})
(P/'mesh-receipt.json').write_text(json.dumps(result,indent=2));print(result)
