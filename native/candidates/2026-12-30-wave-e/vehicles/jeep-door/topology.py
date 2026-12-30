"""Resolve existing source donor seams, preserving raw face identity including coincident source faces."""
import collections,itertools,json,struct,hashlib,zipfile,io,pathlib,os
R=pathlib.Path(__file__).resolve().parent
SRC=pathlib.Path(os.environ.get('WAVE05_DIR','../car1000-wave05-agent')).resolve()
ARCH='ef59bd03b083803d3d04fb4f1ed19fe19200c4dee6da0de1147690fabed4928b'
BASE='c6e6216f64ac91e48a92873f26d34ae9fce242784665d73466e3ec725a13efd7'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def load(zip_path,owner_path):
 assert digest(zip_path)==ARCH
 z=zipfile.ZipFile(zip_path);stem='vehicle.jeep.wrangler_rubicon'
 d=json.loads(z.read(stem+'.gltf'));b=z.read(stem+'.bin')
 def read(i):
  a=d['accessors'][i];v=d['bufferViews'][a['bufferView']];size={'VEC4':4,'VEC3':3,'VEC2':2,'SCALAR':1}[a['type']];fmt=struct.Struct('<'+str(size)+{5121:'B',5123:'H',5125:'I',5126:'f'}[a['componentType']]);base=a.get('byteOffset',0)+v.get('byteOffset',0);stride=v.get('byteStride',fmt.size);return [fmt.unpack_from(b,base+stride*j) for j in range(a['count'])]
 p=d['meshes'][0]['primitives'][12];attrs={k:read(v) for k,v in p['attributes'].items()};idx=[x[0] for x in read(p['indices'])];faces=[tuple(idx[i:i+3]) for i in range(0,len(idx),3)]
 own=json.loads(owner_path.read_text());q={o['name']:set(o['source_indices']) for o in own if o['source_primitive']==12}
 return d,attrs,faces,q
def key(j,a,faces):
 return tuple(sorted(tuple(round(v,5) for v in a['POSITION'][i]) for i in faces[j]))
def E(g):return tuple(tuple(sorted((g[i],g[(i+1)%3]))) for i in range(3))
def topology(geo):
 edges=collections.Counter(e for g in geo for e in E(g));verts=set(v for g in geo for v in g);return (len(verts),len(edges),len(geo),sum(n==1 for n in edges.values()),sum(n>2 for n in edges.values()),len(verts)-len(edges)+len(geo))
def solve(a,faces,original,previously_fixed):
 keys=collections.defaultdict(set)
 for j in original|previously_fixed:keys[key(j,a,faces)].add(j)
 prior=set(key(j,a,faces) for j in original);body=set(key(j,a,faces) for j in previously_fixed);assert not prior&body
 def advance(mob):
  edges=collections.Counter(e for g in mob for e in E(g));boundary={e for e,n in edges.items() if n==1}
  if not boundary:return [mob]
  amb=[];simple=set()
  for e in sorted(boundary):
   matches=[g for g in sorted(body-mob) if e in E(g)]
   assert 1<=len(matches)<=2
   if len(matches)==1:simple.add(matches[0])
   else:amb.append(matches)
  return [mob|simple|set(choice) for choice in itertools.product(*amb)]
 step1=advance(prior);assert len(step1)==1
 step2=advance(step1[0]);closed=[g for g in step2 if topology(g)[3:5]==(0,0)]
 assert len(step2)==2 and len(closed)==1
 geo=closed[0];moved=set(j for g in geo-prior for j in keys[g]);final=moved|original
 assert len(moved)==14 and topology(geo)==(48,138,92,0,0,2)
 report=dict(initial_topology=topology(prior),topology_after=topology(geo),round_one_transferred=sorted(j for g in step1[0]-prior for j in keys[g]),candidates_round_two=[dict(new_faces=sorted(j for g in candidate-step1[0] for j in keys[g]),topology=topology(candidate)) for candidate in step2],source_faces_transferred=sorted(moved),source_face_count=len(final),coincident_face_receipts=sorted(sorted(keys[g]) for g in geo if len(keys[g])>1),retained_fixed_branch=sorted(j for g in (set.union(*step2)-geo) for j in keys[g]))
 return final,geo,report
if __name__=='__main__':
 d,a,f,q=load(SRC/'source/ThreeMojo-Wrangler.zip',SRC/'QA/ownership.json')
 fixed=q['Body.CoatedShell__12.0fixed']
 for sd in 'LR':
  m,g,r=solve(a,f,q['Door.LowerSkin__12.0'+sd],fixed);print(sd,r)
