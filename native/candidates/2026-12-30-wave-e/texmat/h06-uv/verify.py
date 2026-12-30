# Independent record-by-record validation against authored polygon corners.
from explore import *
import json,struct,hashlib
r=json.load(open('source-audit.json'));s=Path('H06-optical-uv-sidecar.bin').read_bytes()
assert s[:8]==b'H06UV007' and len(s)==12+50*28
assert struct.unpack_from('<I',s,8)==(50,)
m*=np.array([-1,1,1]);pos=np.rint(m+np.array(r['transform'])).astype(int)
v,f,*_=lods[0];seen=set()
for n,info in enumerate(r['source_faces']):
 ix,*coords=struct.unpack_from('<I6f',s,12+n*28)
 assert ix==info['face'] and ix not in seen and f[ix]['mat']==8
 seen.add(ix);k=info['source_polygon'];assert ns['groups'][k]=='body'
 vv=info['source_vertices'];uu=info['source_uv_ids'];source=set(zip(ns['faces'][k],ns['uvs'][k]))
 assert len(set(vv))==3 and all((i,j) in source for i,j in zip(vv,uu))
 coords=np.array(coords,dtype=np.float32).reshape(3,2)
 assert np.array_equal(coords,ns['uv'][uu].astype('f4'))
 assert np.array_equal(np.rint(coords*2048),v[f[ix]['idx']]['uv'])
 assert np.array_equal(pos[vv],v[f[ix]['idx']]['xyz'])
 x=coords[1:]-coords[:1];det=x[0,0]*x[1,1]-x[0,1]*x[1,0]
 assert abs(det)>=np.float32(1e-6)
print('50 unique source faces / 150 authored vertex+UV corner records checked, exact re-quantization and existing tangent gate')
print('source asset hash',hashlib.sha256(data).hexdigest())
print('sidecar hash',hashlib.sha256(s).hexdigest())
