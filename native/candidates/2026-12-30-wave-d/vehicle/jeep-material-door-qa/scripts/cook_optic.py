import bpy,bmesh,json,hashlib,pathlib,struct,zlib,collections,math
from mathutils import Vector
R=pathlib.Path(__file__).resolve().parents[1]
ids={'reflector':0,'outer-bezel':1,'gasket':2,'shield':3,'prismatic-cover':4};raw=bytearray();report=[];cells=set()
for o in sorted((o for o in bpy.context.scene.objects if o.get('authored_lamp_role')), key=lambda o:o.name):
 me=o.data;me.calc_loop_triangles();bm=bmesh.new();bm.from_mesh(me);bmesh.ops.triangulate(bm,faces=bm.faces[:]);vol=bm.calc_volume(signed=True);one=sum(not e.is_manifold for e in bm.edges);bm.free()
 assert not one and vol>1e-12 and len(me.uv_layers)==1
 code=ids[o['authored_lamp_role']];sd=0 if '.L.' in o.name else 1;cells.add((code,sd))
 for t in me.loop_triangles:
  row=[]
  for j in (0,2,1):
   x,y,z=o.matrix_world@me.vertices[t.vertices[j]].co;u,v=me.uv_layers[0].data[t.loops[j]].uv;row.extend([x,z,y,u,v])
  assert all(math.isfinite(x) for x in row);raw.extend(struct.pack('<BBH15f',code,sd,0,*row))
 report.append(dict(object=o.name,triangles=len(me.loop_triangles),signed_volume_m3=vol,nonmanifold_edges=one))
assert len(cells)==10
crc=zlib.crc32(raw);n=len(raw)//64;(R/'native/JeepWrangler.optz').write_bytes(struct.pack('<8sIII',b'JEEPOPT1',n,len(raw),crc)+zlib.compress(raw,9));(R/'QA/optic-source.json').write_text(json.dumps(dict(triangles=n,source_crc=crc,part_stats=report),indent=2));print(n,crc)
