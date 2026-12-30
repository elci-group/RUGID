import json,struct,collections,math,pathlib
ROOT=pathlib.Path(__file__).resolve().parents[1]
def load():
 d=json.load(open(ROOT/'work/vehicle.mercedes.sprinter.gltf')); b=(ROOT/'work/vehicle.mercedes.sprinter.bin').read_bytes()
 def read(i):
  a=d['accessors'][i];v=d['bufferViews'][a['bufferView']];size={'VEC4':4,'VEC3':3,'VEC2':2,'SCALAR':1}[a['type']];fmt=struct.Struct('<'+str(size)+{5121:'B',5123:'H',5125:'I',5126:'f'}[a['componentType']]);base=a.get('byteOffset',0)+v.get('byteOffset',0);stride=v.get('byteStride',fmt.size);return [fmt.unpack_from(b,base+stride*j) for j in range(a['count'])]
 out=[]
 for M,mesh in enumerate(d['meshes']):
  for P,p in enumerate(mesh['primitives']):
   k=M*10+P
   attr={key:read(v) for key,v in p['attributes'].items()};pos=attr['POSITION'];idx=[i[0] for i in read(p['indices'])];fs=[tuple(idx[j:j+3]) for j in range(0,len(idx),3)];parents=list(range(len(fs)));owners={}
   def root(x):
    while parents[x]!=x: parents[x]=parents[parents[x]];x=parents[x]
    return x
   for t,f in enumerate(fs):
    for i in f:
     q=tuple(round(v,5) for v in pos[i])
     if q in owners: parents[root(t)]=root(owners[q])
     else: owners[q]=t
   groups=collections.defaultdict(list)
   for t,f in enumerate(fs):groups[root(t)].append(t)
   for g,tri in enumerate(sorted(groups.values(),key=lambda seq:seq[0])):
    vv=[pos[i] for t in tri for i in fs[t]]; lo=[min(v[j] for v in vv) for j in range(3)];hi=[max(v[j] for v in vv) for j in range(3)]
    out.append((k,g,tri,lo,hi,attr,fs,p['material']))
 return d,out
if __name__=='__main__':
 d,a=load()
 for k,g,t,lo,hi,*_ in a:
  print(f'{k:02}:{g:03} {len(t):04}', 'X %.3f..%.3f up %.3f..%.3f Z %.3f..%.3f'%(lo[0],hi[0],lo[1],hi[1],lo[2],hi[2]))
