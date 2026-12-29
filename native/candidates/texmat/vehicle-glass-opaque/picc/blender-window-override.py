"""Non-destructive, explicitly selected vehicle-window optical coating.
Run: blender -b INPUT.blend -P blender-window-override.py -- OUTPUT.blend manifest.json
Manifest: {"window_materials":["exact name"],"lamp_materials":["exact name"]}
Never select building glass or optics. All target names must be verified at source.
"""
import bpy,sys,json
from pathlib import Path
args=sys.argv[sys.argv.index('--')+1:];assert len(args) in (2,3)
out,selection=args[:2];verify_only=len(args)==3 and args[2]=='--verify-only';assert len(args)==2 or verify_only
out=Path(out).resolve();src=Path(bpy.data.filepath).resolve()
assert src!=out and not out.exists(), 'Output must be new; master source is immutable.'
manifest=json.loads(Path(selection).read_text());windows=set(manifest['window_materials']);lamps=set(manifest['lamp_materials'])
assert windows and not windows&lamps and all(bpy.data.materials.get(n) for n in windows|lamps)
# The input must be a vehicle-only master. Limit this override to simple directly connected Principled nodes.
def physical_signature(m):
 # Snapshot native physical custom fields and source dielectric parameters.
 shader=next(x for x in m.node_tree.nodes if x.type=='BSDF_PRINCIPLED')
 return (m.name,dict(m.items()),float(shader.inputs['Roughness'].default_value),float(shader.inputs['IOR'].default_value))
def full_signature(m):
 shader=next(x for x in m.node_tree.nodes if x.type=='BSDF_PRINCIPLED')
 return (physical_signature(m),list(m.diffuse_color),[(x.name,str(x.default_value),len(x.links))for x in shader.inputs if hasattr(x,'default_value')])
before_windows={n:physical_signature(bpy.data.materials[n])for n in windows}
before_lamps={n:full_signature(bpy.data.materials[n])for n in lamps}
work=[]
for n in sorted(windows):
 m=bpy.data.materials[n];assert m.use_nodes
 outputs=[x for x in m.node_tree.nodes if x.type=='OUTPUT_MATERIAL' and x.is_active_output]
 assert len(outputs)==1
 surface=outputs[0].inputs['Surface'];assert len(surface.links)==1
 shader=surface.links[0].from_node
 assert shader.type=='BSDF_PRINCIPLED', f'{n}: non-Principled optical graph held'
 assert shader.inputs.get('Transmission Weight') is not None or shader.inputs.get('Transmission') is not None
 # Ensure complete selection does not touch light material or name.
 assert not any(x in n.lower() for x in ['glasslight','glass_light','lamp','headlight','taillight','lens','optic'])
 work.append(m)
for m in work:
 # Preserve material identity, UVs, all source physical custom properties and original roughness/IOR.
 # All edit operations are on a new project file only.
 nt=m.node_tree
 shader=next(x for x in nt.nodes if x.type=='OUTPUT_MATERIAL' and x.is_active_output).inputs['Surface'].links[0].from_node
 for slot in [shader.inputs.get('Transmission Weight') or shader.inputs.get('Transmission'),shader.inputs['Alpha']]:
  for link in list(slot.links):nt.links.remove(link)
  slot.default_value=1.0 if slot.name=='Alpha' else 0.0
 m.diffuse_color=(*m.diffuse_color[:3],1.0)
 if hasattr(m,'blend_method'):m.blend_method='OPAQUE'
 m['teef_optical_surface']='vehicle_window'
 m['teef_visual_opacity']=1.0
 m['teef_visual_transmission']=0.0
 m['teef_physical_texmat_unchanged']=True
 orig=before_windows[m.name];now=physical_signature(m)
 assert orig[0]==now[0] and orig[2:]==now[2:] and all(now[1][k]==orig[1][k] for k in orig[1])
 assert shader.inputs['Alpha'].default_value==1 and (shader.inputs.get('Transmission Weight') or shader.inputs.get('Transmission')).default_value==0
 print('COATED',m.name,flush=True)
assert all(full_signature(bpy.data.materials[n])==before_lamps[n] for n in lamps)
print("WINDOWS",len(windows),"UNCHANGED_LAMPS",len(lamps),"VERIFY_ONLY",verify_only)
if not verify_only:bpy.ops.wm.save_as_mainfile(filepath=str(out))
