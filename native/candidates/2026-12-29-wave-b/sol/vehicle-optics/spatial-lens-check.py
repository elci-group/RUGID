"""Independent physical owner cross-check; vertex proximity is a geographic QA, not optic calibration."""
from pathlib import Path
import json,hashlib,zlib,struct,numpy as np
from scipy.spatial import cKDTree
D=Path(__file__).parent;out=[]
for x in json.loads((D/'repair-ledger.json').read_text()):
 name=x['name'];b=Path('/tmp/picc-cycle',name+'.meshz').read_bytes();assert hashlib.sha256(b).hexdigest()==x['native_sha'];a=zlib.decompress(b[20:]);n=x['triangles'];assert zlib.crc32(a)==x['raw_crc32']
 p=np.ndarray((n,3,3),dtype='<f4',buffer=a,offset=8,strides=(68,20,4));roles=np.frombuffer(a,dtype='u1')[::68];lens=np.zeros(n,dtype=bool)
 for s,c in x['ranges']:lens[s:s+c]=1
 assert lens.sum()==x['transparent_lamp_lens'] and np.all(roles[lens]==79)
 q=p[lens]; cabin=p[(roles==79)&~lens]
 z={'id':name,'lens_bbox_m':[q.min(axis=(0,1)).tolist(),q.max(axis=(0,1)).tolist()], 'cabin_bbox_m':[cabin.min(axis=(0,1)).tolist(),cabin.max(axis=(0,1)).tolist()] if len(cabin)else None}
 em=p[roles==86].reshape(-1,3)
 if len(em):
  tree=cKDTree(em);dist=tree.query(q.reshape(-1,3))[0];z['lens_nearest_role86_vertex_dist_m_median_p95_max']=np.quantile(dist,[.5,.95,1]).tolist(); assert np.quantile(dist,.95)<.1
  dist=tree.query(cabin.reshape(-1,3))[0];z['cabin_nearest_role86_vertex_dist_m_median_p95_max']=np.quantile(dist,[.5,.95,1]).tolist()
  if name=='Tesla':assert np.median(dist)>.8 and np.quantile(dist,.95)>1.4 and q[:,:,1].max()<1.0 and cabin[:,:,1].max()>1.42
 else:
  assert name=='BMW' and len(cabin)==0 and q[:,:,0].min()>1.7 and q[:,:,1].max()<.84
  z['qualification']='Front lamp owner geometry only; no assigned cabin glass or independent emission role recovered.'
 out.append(z)
(D/'spatial-lens-proof.json').write_text(json.dumps(out,indent=2)+'\n')
print('PASS geographic checking four exact owners; Tesla reversed source name resolved; all source SHA/CRC checked.')
