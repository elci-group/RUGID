import bpy,json,hashlib,re
from pathlib import Path
from mathutils import Vector
P=Path('/tmp/terra-tx-0900');bpy.ops.wm.open_mainfile(filepath=str(P/'07-TX.blend'))
out=[]
for o in bpy.data.objects:
 if o.type!='MESH':continue
 if not re.search('Radial tyre casing|Adjustable driver seat seat pan|RHD steering rim|engine|battery|motor|gearbox|differential|drivetrain|range.extender|mount|subframe',o.name,re.I):continue
 a=[o.matrix_world@Vector(p)for p in o.bound_box];bb=[[min(v[i]for v in a)for i in range(3)],[max(v[i]for v in a)for i in range(3)]]
 out.append({'name':o.name,'bb_source':bb,'polygons':len(o.data.polygons)})
doc={'master_sha256':hashlib.sha256((P/'07-TX.blend').read_bytes()).hexdigest(),'selected_components':out,'scope':'fresh re-open actual archived .blend, original source geometry unchanged'}
(P/'source-geometry.json').write_text(json.dumps(doc,indent=2));print(json.dumps(doc,indent=2))
