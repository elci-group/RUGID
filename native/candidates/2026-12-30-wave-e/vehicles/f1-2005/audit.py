import os,gzip,bpy,numpy as np,struct,hashlib,json,math
from pathlib import Path
from collections import Counter
D=Path(__file__).resolve().parent;file=D/'TEEF-F1-2005-Golden-Circuit.blend';bpy.ops.wm.open_mainfile(filepath=str(file));bpy.context.scene.frame_set(1)
roles={'paint.lacquer_stack':71,'composite.carbon_epoxy':72,'rubber.tyre_grooved':73,'composite.skid_block':72,'rubber.fuel_bladd':73,'polymer.control_switch':74,'glass.mirror_reflector':76,'alloy.aluminium_brake_caliper':74,'alloy.magnesium':74,'steel.machined':74,'titanium.exhaust':74,'carbon_carbon.brake_disc':75,'ceramic.insulator':75,'copper.conductor':74,'hybrid.energy_storage_enclosure':74,'polymer.seat_foam':73,'glass.display_cover':76,'optical.led_lens':76,'rubber.sidewall_marking':77,'paint.logo':77}
records=[];counts=Counter();materials=Counter();allmaterials=Counter();skip=0;uvmin=1.
for o in sorted(bpy.context.scene.objects,key=lambda x:x.name):
 if o.type!='MESH' or o.name.startswith('Stage'):continue
 m=o.data;m.calc_loop_triangles()
 for t in m.loop_triangles:
  mat=m.materials[t.material_index];role=mat['texmat_role'];assert role==o['texmat_role'],(o.name,role,o['texmat_role']);assert role in roles,(o.name,role);allmaterials[role]+=1
  if o.hide_render:continue
  p=np.array([tuple(o.matrix_world@m.vertices[i].co)for i in t.vertices],np.float64)
  n=np.cross(p[1]-p[0],p[2]-p[0]);a=float(np.linalg.norm(n))
  if a<1e-13:skip+=1;continue
  n/=a;ax=int(np.argmax(np.abs(n)));ij=[i for i in [0,1,2]if i!=ax];UV=p[:,ij] # metre planar projection; explicit no source UV reconstruction.
  uu=UV[1]-UV[0];vv=UV[2]-UV[0];u=abs(float(uu[0]*vv[1]-uu[1]*vv[0]));assert u>0;uvmin=min(uvmin,u)
  color=mat.diffuse_color[:3];rgb=[255*(12.92*x if x<.0031308 else 1.055*x**(1/2.4)-.055) for x in color]
  n=n.astype(np.float32);w=np.empty((3,11),dtype='<f4');w[:,:3]=p[:,[0,2,1]];w[:,2]*=-1;w[:,3:5]=UV;w[:,5:8]=n[None,[0,2,1]];w[:,7]*=-1;w[:,8:]=rgb
  records.append(struct.pack('<I',roles[role])+w.tobytes());counts[roles[role]]+=1;materials[role]+=1
raw=b'FXTRI02\0'+struct.pack('<I',len(records))+b''.join(records);packed=gzip.compress(raw,compresslevel=6,mtime=0)
with os.fdopen(int(os.getenv('ELBIO_STREAM_FD')),'wb',closefd=False)as f:f.write(packed)
q={'source_sha':hashlib.sha256(file.read_bytes()).hexdigest(),'source_all_material_faces_triangles':dict(allmaterials),'visible_material_triangles':dict(materials),'native_roles':roles,'native_visible_cooked_triangles':len(records),'skipped_degenerate':skip,'per_page_counts':dict(counts),'min_projected_metric_uv_area':uvmin,'stream_sha256':hashlib.sha256(raw).hexdigest(),'stream_gzip_sha256':hashlib.sha256(packed).hexdigest(),'scope':'actual source triangles, all visible surfaces assigned existing isolated role IDs; synthetic optical material proxies not physical calibrated stacks. Hidden internal geometry tagged but not rendered.'}
(D/'audit.json').write_text(json.dumps(q,indent=2));print(q)
