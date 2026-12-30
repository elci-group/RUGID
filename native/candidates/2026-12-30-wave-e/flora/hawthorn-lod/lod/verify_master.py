import bpy,bmesh,numpy as np,pathlib,sys,hashlib,json,collections
args=sys.argv[sys.argv.index('--')+1:];out=pathlib.Path(args[0]);asset_id=args[1]
masters=[c for c in bpy.data.collections if c.get('asset_id')==asset_id or c.name.startswith(asset_id+' |')]
assert len(masters)==1,[(m.name,m.get('asset_id'))for m in masters]
root=masters[0];objs=sorted(root.all_objects,key=lambda o:o.name);assert objs and all(o.type=='MESH' for o in objs)
rows=[];role_counts=collections.Counter();all_bounds=[];total=0;closed=0;orientation_bad=0;empty_uv=0;geometry_hash=hashlib.sha256()
for o in objs:
 m=o.data;m.calc_loop_triangles();p=np.array([tuple(o.matrix_world@v.co) for v in m.vertices],np.float64);assert np.isfinite(p).all()
 idx=np.array([tuple(t.vertices)for t in m.loop_triangles],np.int32);xyz=p[idx];area2=np.linalg.norm(np.cross(xyz[:,1]-xyz[:,0],xyz[:,2]-xyz[:,0]),axis=1);assert np.isfinite(area2).all() and np.min(area2)>1e-14,(o.name,area2.min())
 uv_layer=m.uv_layers.get('MetricUV') or m.uv_layers.active;assert uv_layer
 uv=np.array([tuple(x.uv) for x in uv_layer.data],np.float64)[np.array([tuple(t.loops) for t in m.loop_triangles],np.int32)]
 a=uv[:,1]-uv[:,0];b=uv[:,2]-uv[:,0];ua=np.abs(a[:,0]*b[:,1]-a[:,1]*b[:,0]);assert np.isfinite(uv).all()and np.min(ua)>1e-15,(o.name,ua.min())
 bm=bmesh.new();bm.from_mesh(m);assert all(e.is_manifold and e.is_contiguous for e in bm.edges),o.name
 bm.verts.ensure_lookup_table();unvisited=set(bm.verts);label=np.empty(len(m.vertices),np.int32);cc=0
 while unvisited:
  todo=[unvisited.pop()]
  while todo:
   v=todo.pop();label[v.index]=cc
   for e in v.link_edges:
    n=e.other_vert(v)
    if n in unvisited:unvisited.remove(n);todo.append(n)
  cc+=1
 bm.free();assert np.all(label[idx[:,0]]==label[idx[:,1]]) and np.all(label[idx[:,0]]==label[idx[:,2]])
 # Compute signed volume about common component-specific point to reduce translation cancellation.
 ids=label[idx[:,0]];ori=np.zeros((cc,3),np.float64)
 for k in range(3):ori[:,k]=np.bincount(label,weights=p[:,k],minlength=cc)/np.bincount(label,minlength=cc)
 local=xyz-ori[ids,None];vol=np.einsum('ij,ij->i',local[:,0],np.cross(local[:,1],local[:,2]))/6;vv=np.bincount(ids,weights=vol,minlength=cc);assert np.isfinite(vv).all();orientation_bad+=int((vv<=0).sum())
 mats=np.array([int(mat['TexMat_role'])for mat in m.materials],np.int32);roles=mats[np.array([x.material_index for x in m.loop_triangles],np.int32)];role_counts.update(roles.tolist())
 total+=len(idx);closed+=cc;all_bounds.extend([p.min(axis=0),p.max(axis=0)])
 geometry_hash.update(o.name.encode());geometry_hash.update(xyz.astype('<f4').tobytes());geometry_hash.update(uv.astype('<f4').tobytes());geometry_hash.update(roles.astype('<i4').tobytes())
 rows.append(dict(name=o.name,vertices=len(p),triangles=len(idx),closed_components=cc,component_volume_min_m3=float(vv.min()),component_volume_max_m3=float(vv.max()),nonpositive_volume_components=int((vv<=0).sum()),min_double_area_m2=float(area2.min()),min_double_UV_area=float(ua.min()),uv_layer=uv_layer.name,bounds_min_m=p.min(axis=0).tolist(),bounds_max_m=p.max(axis=0).tolist(),bounds_extent_mm=((p.max(axis=0)-p.min(axis=0))*1000).tolist(),roles=dict(collections.Counter(roles.tolist()))))
summary=dict(asset_id=asset_id,collection=root.name,master_sha256=hashlib.sha256(pathlib.Path(bpy.data.filepath).read_bytes()).hexdigest(),source_geometry_uv_role_digest=geometry_hash.hexdigest(),mesh_objects=len(objs),triangles=total,closed_components=closed,nonpositive_volume_components=orientation_bad,role_counts=dict(role_counts),bounds_min_m=np.array(all_bounds).min(axis=0).tolist(),bounds_max_m=np.array(all_bounds).max(axis=0).tolist(),meshes=rows,scope='Independent fresh Blender reopen, exact finite world-space mesh/metric UV, manifold and per-component orientation; not optical/lifecycle/site/production qualification.')
out.write_text(json.dumps(summary,indent=2)+'\n');print(json.dumps(summary))
assert orientation_bad==0
