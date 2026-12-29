"""Apply compact, editable uniform variants to exact prior wardrobe Blender source.
Run with blender -b ORIGINAL.blend -P wardrobe.py -- [--save output.blend] [--preview path.jpg].
Original source remains unchanged. Default: audit only; no master writes.
"""
import bpy, sys, json, math, hashlib, os
from pathlib import Path
from mathutils import Vector
from collections import Counter
ORIGINAL_SHA='eb334bbeba13847cd125ac6966347f55f239b7776bc10194fc650a051f1b21f9'
assert hashlib.sha256(Path(bpy.data.filepath).read_bytes()).hexdigest()==ORIGINAL_SHA,'different donor master'
# palette main textile, shoulder, lower/trouser, patch. Values are original fictional art priors in sRGB.
profiles=[
 ('MU01',1,'refuse','U04',(246,101,30),(242,163,29),(45,50,53),(75,85,80)),
 ('MU02',2,'recycling','U04',(191,218,47),(72,122,64),(37,65,49),(30,88,54)),
 ('MU03',3,'food waste','U04',(253,109,36),(83,154,77),(37,59,75),(33,96,52)),
 ('MU04',4,'street cleansing','U04',(210,231,57),(37,108,119),(37,65,73),(26,82,89)),
 ('MU05',5,'grounds','U01',(61,92,47),(70,111,61),(53,58,39),(50,104,62)),
 ('MU05-R',15,'grounds roadside','U04',(204,222,53),(61,92,47),(53,58,39),(50,104,62)),
 ('MU06',6,'highways','U04',(249,99,27),(51,62,94),(40,47,70),(78,78,86)),
 ('MU07',7,'maintenance','U01',(111,119,129),(63,70,82),(41,49,58),(61,77,89)),
 ('MU07-R',17,'maintenance roadside','U04',(197,221,54),(111,119,129),(41,49,58),(61,77,89)),
 ('MU08',8,'parking assistance','U01',(38,57,91),(47,74,113),(38,48,63),(48,82,106)),
 ('MU08-R',18,'parking assistance roadside','U04',(188,218,47),(38,57,91),(38,48,63),(48,82,106)),
 ('MU09',9,'bus operator (fictional company)','U01',(86,146,176),(46,86,115),(35,47,68),(45,87,127)),
 ('MU09-R',19,'bus operator roadside','U04',(224,230,66),(86,146,176),(35,47,68),(45,87,127)),
 ('MU10',10,'civic assistance','U01',(40,114,109),(47,121,94),(42,51,55),(40,91,89)),
 ('MU10-R',20,'civic assistance roadside','U04',(244,113,34),(40,114,109),(42,51,55),(40,91,89)),
]
base={c.name[:3]:c for c in bpy.data.collections if c.name.startswith(('U01 •','U04 •'))}
assert set(base)=={'U01','U04'}
def signature(m):
 return tuple(tuple(round(x,7) for x in n.color_ramp.elements[0].color) for n in m.node_tree.nodes if n.type=='VALTORGB') if m.use_nodes else ()
sourceMat={m.name:signature(m) for m in bpy.data.materials}
def lin(v):
 x=v/255;return x/12.92 if x<=.04045 else ((x+.055)/1.055)**2.4
def recolour(src,id,role,rgb):
 name=f'{id} | {role} | {src.name}'
 m=bpy.data.materials.get(name)
 if m:return m
 m=src.copy();m.name=name;m['municipal_palette_role']=role;m['municipal_srgb']=list(rgb)
 m['municipal_optical_admission']='TexMat role only; calibrated textile reflectivity pending'
 m.diffuse_color=(*[lin(v) for v in rgb],1)
 nt=m.node_tree
 for n in nt.nodes:
  if n.type=='VALTORGB':
   for e in n.color_ramp.elements:
    factor=.81+.38*e.position;e.color=(*[min(1,lin(v)*factor) for v in rgb],1)
 if nt:
  p=nt.nodes.get('Principled BSDF')
  if p and not p.inputs['Base Color'].is_linked:p.inputs['Base Color'].default_value=m.diffuse_color
 return m
def role_for(o,mat,kind):
 name=o.name.lower();m=mat.name.lower()
 if not m.startswith('tx /'):return None
 if 'patch' in m:return 'patch'
 if 'woven silvery reflective' in m:return None # unchanged inherited reflective-look material
 if 'shoulder' in name:return 'shoulder'
 if 'lower' in name or ('slate duty trousers' in m and 'upper' not in name):return 'lower'
 if 'outfit upper' in name or 'high-vis shell' in name or 'cap crown' in name:return 'main'
 return None
def geom_sig(obj):
 m=obj.data
 h=hashlib.sha256()
 for v in m.vertices:h.update(bytes(str(tuple(v.co)), 'utf8'))
 for f in m.polygons:h.update(bytes(str(tuple(f.vertices)), 'utf8'))
 return h.hexdigest()
srcsig={o.name:geom_sig(o) for c in base.values() for o in c.objects if o.type=='MESH'}
sc=bpy.data.scenes.new('MUNICIPAL • edit and audit');sc.frame_set(1)
audit={}
for id,code,job,kind,main,shoulder,lower,patch in profiles:
 src=base[kind];c=bpy.data.collections.new(id+' • '+job);c['municipal_uniform_code']=code;c['source_donor']='THUMV003 H10';c['prototype']='candidate; not official or safety-certified'
 sc.collection.children.link(c)
 origRig=next(o for o in src.objects if o.type=='ARMATURE')
 arm=origRig.copy();arm.name=id+' rig';arm.animation_data_clear();c.objects.link(arm)
 assert len(arm.data.bones)==43
 for bone in arm.pose.bones:
  bone.rotation_mode='QUATERNION';bone.matrix_basis.identity()
 pal=dict(main=main,shoulder=shoulder,lower=lower,patch=patch)
 stats=Counter();tri=0;verts=0;faces=0;geoms={};matset=set()
 for o in src.objects:
  if o.type!='MESH':continue
  q=o.copy();q.name=id+' / '+o.name;q.animation_data_clear();c.objects.link(q)
  assert q.data is o.data
  for mod in q.modifiers:
   if mod.type=='ARMATURE':mod.object=arm
  for slot,old in zip(q.material_slots,o.material_slots):
   m=old.material;role=role_for(o,m,kind)
   if role:
    slot.link='OBJECT';slot.material=recolour(m,id,role,pal[role]);stats[role]+=1
   else:assert slot.material==m
   matset.add(slot.material.name)
  assert geom_sig(q)==srcsig[o.name]
  assert all(mod.object==arm for mod in q.modifiers if mod.type=='ARMATURE')
  q['municipal_uniform_code']=code;q['municipal_source_object']=o.name
  verts+=len(q.data.vertices);faces+=len(q.data.polygons);tri+=sum(len(p.vertices)-2 for p in q.data.polygons)
  geoms[o.name]=srcsig[o.name]
 assert stats['main'] and stats['lower'] and stats['patch']
 if kind=='U04':assert stats['shoulder'] and any('woven silvery reflective' in m for m in matset)
 audit[id]={'code':code,'source':kind,'role':job,'mesh_count':len(geoms),'vertices':verts,'triangles':tri,'rig_bones':43,'recoloured_slots':dict(stats),'material_count':len(matset),'geometries_exact':len(geoms),'source_donor':'H10','skin_geometry_sha256':geoms[kind+' skin'],'palette':pal}
 c.hide_render=True
for a,b in [('MU05','MU05-R'),('MU07','MU07-R'),('MU08','MU08-R'),('MU09','MU09-R'),('MU10','MU10-R')]:
 assert audit[a]['skin_geometry_sha256']==audit[b]['skin_geometry_sha256'],'identity mismatch'
for n,sig in sourceMat.items():assert signature(bpy.data.materials[n])==sig,'source material modified'
assert len(audit)==15 and len({x['code'] for x in audit.values()})==15
bpy.context.window.scene=sc
# Asset library: unlink source-at-origin review collections from new scene; retain in data via their instances.
# 15 role assets arranged as collection instances; source geometry stays in local metres.
for i,(id,*_) in enumerate(profiles):
 c=bpy.data.collections.get(next(c.name for c in bpy.data.collections if c.name.startswith(id+' •')))
 sc.collection.children.unlink(c);c.hide_render=False
 ob=bpy.data.objects.new('Review '+id,None);ob.instance_type='COLLECTION';ob.instance_collection=c;ob.location=((i%5-2)*1.2,0,(1-i//5)*2.02);sc.collection.objects.link(ob)
 txt=bpy.data.curves.new(id,'FONT');txt.body=id;txt.size=.14;txt.align_x='CENTER'
 to=bpy.data.objects.new('Label '+id,txt);to.location=(ob.location.x,-.35,ob.location.z-.14);to.rotation_euler=(math.pi/2,0,0);sc.collection.objects.link(to)
cam=bpy.data.objects.new('Municipal review camera',bpy.data.cameras.new('Municipal review camera'));sc.collection.objects.link(cam);cam.location=(0,-16,.9);cam.rotation_euler=(Vector((0,0,.9))-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO';cam.data.ortho_scale=6.8;sc.camera=cam
sc.render.engine='BLENDER_WORKBENCH';sc.display.shading.light='STUDIO';sc.display.shading.color_type='MATERIAL';sc.display.shading.show_shadows=True;sc.display.shading.show_cavity=True;sc.display.shading.background_type='WORLD';sc.world=bpy.data.worlds.new('Neutral municipal background');sc.world.color=(.12,.12,.12)
sc.render.resolution_x=1200;sc.render.resolution_y=1140;sc.render.resolution_percentage=100;sc.render.image_settings.file_format='JPEG';sc.render.image_settings.quality=84
print('MUNICIPAL_AUDIT '+json.dumps({'master_sha256':ORIGINAL_SHA,'original_meshes_reused':sum(a['geometries_exact'] for a in audit.values()),'variants':audit,'field_identity_pairs':5,'source_materials_unchanged':len(sourceMat)},sort_keys=True))
argv=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
if '--preview' in argv:
 sc.render.filepath=argv[argv.index('--preview')+1];bpy.ops.render.render(write_still=True)
if '--save' in argv:
 dest=Path(argv[argv.index('--save')+1]).resolve()
 assert dest!=Path(bpy.data.filepath).resolve()
 bpy.ops.wm.save_as_mainfile(filepath=str(dest),compress=True)
