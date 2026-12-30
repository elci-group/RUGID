import bpy,sys,struct,gzip,hashlib,math,json
from fractions import Fraction
from pathlib import Path
from collections import Counter
D=Path(__file__).parent;blend=Path(sys.argv[-2]);source=Path(sys.argv[-1])
bpy.ops.wm.open_mainfile(filepath=str(blend))
raw=gzip.decompress(source.read_bytes());side=(D/'ClubRush.uvrole').read_bytes()[40:];ids=(D/'source-ids.bin').read_bytes();objs=json.loads((D/'objects.json').read_text())
root=bpy.data.collections['ELBIO-T027-V01 | fertile club-rush clump']
allobjs={o.name:o for o in root.all_objects if o.type=='MESH' and not('filaments'in o.name or 'glumes'in o.name)}
assert sorted(allobjs)==objs
# independent source min and source-order enumeration from individual triangle
# corners rather than exporter vectorisation.
def f32(v):return struct.unpack('<f',struct.pack('<f',v))[0]
def pt(o,i):
 x,y,z=o.matrix_world@o.data.vertices[i].co;return (f32(x),f32(z),f32(-y))
def rgb(m):
 return tuple(int(min(255,max(0,255*(12.92*x if x<.0031308 else 1.055*x**(1/2.4)-.055)))) for x in m.diffuse_color[:3])
min_y=math.inf;expected=[];excluded=0
for n in objs:
 o=allobjs[n];m=o.data;m.calc_loop_triangles()
 for t in m.loop_triangles:
  p=[pt(o,i) for i in t.vertices]
  a=[p[1][k]-p[0][k] for k in range(3)];b=[p[2][k]-p[0][k] for k in range(3)]
  area=math.sqrt(sum((a[(k+1)%3]*b[(k+2)%3]-a[(k+2)%3]*b[(k+1)%3])**2 for k in range(3)))
  if area<=1e-9:excluded+=1;continue
  expected.append((n,t.index));min_y=min(min_y,min(q[1] for q in p))
assert len(expected)==39952
role_counts=Counter();min_det=float('inf');max_uv=0.;n=0
for i,(name,tindex) in enumerate(expected):
 o=allobjs[name];m=o.data;t=m.loop_triangles[tindex]
 assert struct.unpack_from('<II',ids,i*8)==(objs.index(name),tindex)
 role=int(m.materials[t.material_index]['TexMat_role']);col=rgb(m.materials[t.material_index]);role_counts[role]+=1
 r=struct.unpack_from('<I6f',side,i*28);assert r[0]==role
 xy=[]
 for j,v in enumerate(t.vertices):
  x,y,z=pt(o,v);word=struct.pack('<3f4B',x,f32(y-min_y),z,*col,98)
  assert word==raw[(i*3+j)*16:(i*3+j+1)*16],(i,j,struct.unpack('<3f4B',word),struct.unpack_from('<3f4B',raw,(i*3+j)*16))
  uv=tuple(m.uv_layers['MetricUV'].data[t.loops[j]].uv)
  assert struct.pack('<2f',*uv)==side[i*28+4+j*8:i*28+12+j*8]
  xy.append(tuple(Fraction(float(u)) for u in uv));max_uv=max(max_uv,*map(abs,uv));n+=1
 det=abs((xy[1][0]-xy[0][0])*(xy[2][1]-xy[0][1])-(xy[1][1]-xy[0][1])*(xy[2][0]-xy[0][0]))
 assert det>=Fraction(1,1000000);min_det=min(min_det,float(det))
q={'source_objects':len(objs),'ordered_source_triangle_ids':len(expected),'exact_source_xyz_rgba_uv_corners':n,'independent_rational_determinants':len(expected),'min_exact_determinant':min_det,'max_abs_uv':max_uv,'excluded_area_triangles_in_subset':excluded,'minimum_source_y_m':min_y,'roles':dict(role_counts),'source_raw_sha256':hashlib.sha256(raw).hexdigest()}
(D/'independent-source.json').write_text(json.dumps(q,indent=2));print(q)
