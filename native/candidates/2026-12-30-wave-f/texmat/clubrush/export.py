import bpy,numpy as np,gzip,hashlib,json,sys,struct,zlib
from pathlib import Path
from collections import Counter
D=Path(__file__).parent
blend=Path(sys.argv[-2]); deployed=Path(sys.argv[-1])
bpy.ops.wm.open_mainfile(filepath=str(blend))
root=bpy.data.collections['ELBIO-T027-V01 | fertile club-rush clump'];vs=[];cs=[];us=[];roles=[];identity=[];full=Counter();kept=Counter();names={};objinfo=[]
for o in sorted(root.all_objects,key=lambda x:x.name):
 if o.type!='MESH':continue
 m=o.data;m.calc_loop_triangles()
 for t in m.loop_triangles:
  role=int(m.materials[t.material_index]['TexMat_role']);full[role]+=1
  names[role]=m.materials[t.material_index].name
 if 'filaments' in o.name or 'glumes' in o.name:continue
 v=np.array([tuple(o.matrix_world@v.co) for v in m.vertices],np.float32)
 p=v[np.array([list(t.vertices) for t in m.loop_triangles])][:,:,[0,2,1]];p[:,:,2]*=-1
 co=np.array([tuple(m.materials[t.material_index].diffuse_color[:3]) for t in m.loop_triangles]);rgb=np.clip(255*np.where(co<.0031308,co*12.92,1.055*co**(1/2.4)-.055),0,255).astype(np.uint8)
 u=np.array([tuple(x.uv) for x in m.uv_layers['MetricUV'].data],np.float32)
 uv=u[np.array([list(t.loops) for t in m.loop_triangles])]
 r=np.array([int(m.materials[t.material_index]['TexMat_role']) for t in m.loop_triangles],np.uint32)
 vs.append(p);cs.append(rgb);us.append(uv);roles.append(r)
 identity.extend([(len(objinfo),t.index) for t in m.loop_triangles]);objinfo.append(o.name)
v=np.concatenate(vs);rgb=np.concatenate(cs);uv=np.concatenate(us);r=np.concatenate(roles);ids=np.array(identity,dtype='<u4')
good=np.linalg.norm(np.cross(v[:,1]-v[:,0],v[:,2]-v[:,0]),axis=1)>1e-9;v=v[good];rgb=rgb[good];uv=uv[good];r=r[good];ids=ids[good]
v[:,:,1]-=v[:,:,1].min();DT=np.dtype([('xyz','<f4',3),('rgba','u1',4)]);out=np.empty(len(v)*3,DT);out['xyz']=v.reshape(-1,3);out['rgba'][:,:3]=rgb.repeat(3,axis=0);out['rgba'][:,3]=98
raw=out.tobytes();original=gzip.decompress(deployed.read_bytes());assert raw==original,('SOURCE MISMATCH',len(raw),len(original))
du=uv[:,1]-uv[:,0];dv=uv[:,2]-uv[:,0];det=np.abs(du[:,0]*dv[:,1]-du[:,1]*dv[:,0]);eligible=np.isfinite(uv).all((1,2))&(det>=.000001)
assert np.isfinite(v).all() and np.isfinite(uv).all();assert ((r>=71)&(r<=77)).all()
side=np.empty(len(r),dtype=[('role','<u4'),('uv','<f4',(3,2))]);side['role']=np.where(eligible,r,0);side['uv']=uv
def fnv(s):
 h=14695981039346656037
 for b in s:h=((h^b)*1099511628211)&0xffffffffffffffff
 return h
body=side.tobytes()
header=struct.pack('<8sIIQIIQ',b'CRUV001\0',len(r),side.itemsize,fnv(raw),zlib.crc32(raw),zlib.crc32(body),fnv(body))
(D/'ClubRush.uvrole').write_bytes(header+body)
(D/'source.raw').write_bytes(raw)
(D/'source-ids.bin').write_bytes(ids.tobytes())
(D/'objects.json').write_text(json.dumps(objinfo,indent=1))
q={'source_blend_sha256':hashlib.sha256(blend.read_bytes()).hexdigest(),'deployed_gzip_sha256':hashlib.sha256(deployed.read_bytes()).hexdigest(),'deployed_raw_sha256':hashlib.sha256(raw).hexdigest(),'deployed_raw_crc32':zlib.crc32(raw),'deployed_raw_fnv64':fnv(raw),'sidecar_sha256':hashlib.sha256(header+body).hexdigest(),'sidecar_payload_crc32':zlib.crc32(body),'sidecar_payload_fnv64':fnv(body),'triangles':len(r),'exact_geometry_rgba_corners':len(out),'full_role_counts':dict(full),'eligible_role_counts':dict(Counter(map(int,r[eligible]))),'deployed_role_counts':dict(Counter(map(int,r))),'source_role_names':names,'held':int((~eligible).sum()),'min_determinant':float(det.min()),'objects_retained':len(objinfo),'source_identity_records_sha256':hashlib.sha256(ids.tobytes()).hexdigest(),'note':'Exact reproduction of original browser subset: same ordered xyz and RGBA bytes. No missing glumes/filaments restored in this wave.'}
(D/'export.json').write_text(json.dumps(q,indent=2));print(q)
