import bpy,sys,struct,json,math,hashlib
from collections import Counter
from pathlib import Path
from mathutils import Vector
out=Path(sys.argv[sys.argv.index('--')+1])
dg=bpy.context.evaluated_depsgraph_get()
roles=sorted({m.get('texmat_role') for m in bpy.data.materials if m.get('texmat_role')})
assert roles==['EPDM','PMMA_optional','brushed_aluminium','display_cover_glass','emissive_diffuser','frosted_vinyl','opaque_aluminium','paper_or_dynamic_display','powder_coated_aluminium','powder_coated_steel','preview_only','printed_ink','red_polymer','retroreflective_vinyl_candidate','safety_glass','wood_effect_panel']
# Stable binary face ownership by collection and object ordinal.
manifest={'roles':roles,'variants':[]}; blobs=[]
for c in sorted(bpy.data.collections,key=lambda c:c.name):
 if not c.get('asset_species') or c.name[0] not in 'ABCDE':continue
 variant={'name':c.name,'offset_removed':c['preview_offset_m'],'objects':[],'excluded_preview':[],'triangles':0,'slots':[]};offset=c['preview_offset_m'];rec=[]
 for o in sorted(c.objects,key=lambda o:o.name):
  if o.name.startswith('Preview '):
   variant['excluded_preview'].append(o.name);continue
  if o.type not in ('MESH','FONT'):raise ValueError(o.type)
  ev=o.evaluated_get(dg);mesh=ev.to_mesh();mesh.calc_loop_triangles()
  role=o.get('texmat_role');mi=roles.index(role);mat=o.data.materials[0]
  assert mat['texmat_role']==role
  color=tuple(mat.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value[:3])
  color=tuple(round(max(0,min(1,x))**(1/2.2)*255) for x in color)
  verts=[ev.matrix_world@v.co-Vector((offset,0,0)) for v in mesh.vertices]
  vmin=[min(v[i] for v in verts) for i in range(3)];vmax=[max(v[i] for v in verts) for i in range(3)]
  slot=len(variant['slots']) if o.get('surface_binding') else -1
  if slot>=0:
   variant['slots'].append({'slot':slot,'object':o.name,'kind':o.get('data_type'),'role':role,'aspect':(vmax[0]-vmin[0])/(vmax[2]-vmin[2]),'bounds':[vmin,vmax]})
  obj={'id':len(variant['objects']),'name':o.name,'source_type':o.type,'role':role,'role_id':mi,'color_srgb':color,'source_transmission':float(mat['transmission']),'ior':float(mat['ior']),'roughness':float(mat['roughness']),'triangles':0,'degenerate_font_triangles':0,'bounds':[vmin,vmax],'slot':slot}
  for t in mesh.loop_triangles:
   vs=[verts[v] for v in t.vertices];n=(vs[1]-vs[0]).cross(vs[2]-vs[0]);area=n.length
   if area<=1e-10:
    assert o.type=='FONT',(o.name,area);obj['degenerate_font_triangles']+=1;continue
   n.normalize()
   # For paper use exact planar authored front; screen information is placed on rear boundary of glass cover.
   # Safety glass and front/edge faces of display cover remain transparent and non-depth-writing.
   dynamic=slot>=0 and ((role=='display_cover_glass' and n.y>.9999) or (role!='display_cover_glass' and n.y<-.9999))
   glass=not dynamic and role in ('safety_glass','display_cover_glass')
   flag=1 if dynamic else 2 if glass else 0
   xyz=[coord for v in vs for coord in (v.x,v.z,v.y)]
   if dynamic:
    uv=[coord for v in vs for coord in ((v.x-vmin[0])/max(1e-6,vmax[0]-vmin[0]),(vmax[2]-v.z)/max(1e-6,vmax[2]-vmin[2]))]
   else:
    # Source-local metric planar projection, 4 repeats/m; axis chosen from actual face normal.
    axis=max(range(3),key=lambda i:abs(n[i])); i,j=[k for k in range(3) if k!=axis]
    uv=[coord for v in vs for coord in (v[i]*4,v[j]*4)]
   rec.append(struct.pack('<HHbB3B3x9f6f',obj['id'],mi,slot,flag,*color,*xyz,*uv));obj['triangles']+=1
  ev.to_mesh_clear();variant['objects'].append(obj)
 variant['triangles']=len(rec);manifest['variants'].append(variant);blobs.append(b''.join(rec))
out.mkdir(exist_ok=True)
with open(out/'shelters.bin','wb') as f:
 f.write(b'SHEL04\0\0');f.write(struct.pack('<I',len(blobs)))
 for v,bb in zip(manifest['variants'],blobs):
  f.write(struct.pack('<II',v['triangles'],len(v['slots'])));f.write(bb)
(out/'geometry.json').write_text(json.dumps(manifest,indent=2))
print([(v['name'],v['triangles'],len(v['objects']),len(v['slots']),len(v['excluded_preview'])) for v in manifest['variants']])
