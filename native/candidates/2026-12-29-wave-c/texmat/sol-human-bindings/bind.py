#!/usr/bin/env python3
import gzip,hashlib,json,struct,sys,collections
import numpy as np
from pathlib import Path
src=Path(sys.argv[1]); dist=Path(sys.argv[2]); out=Path(sys.argv[3]); out.mkdir(parents=True,exist_ok=True)
def dg(x):return hashlib.sha256(x).hexdigest()
materials=json.loads(Path('native-stacks.json').read_bytes())
roles={r['name']:i+1 for i,r in enumerate(materials)}
def semantic(s):
  n=s.split('.',1)[1]
  a={'skin':'skin','hair':'hair','brows':'brow','lashes':'lash','eyes':'eye','teeth':'tooth','outfit':'outfit','outfit.001':'outfit','joggers':'lower','shoes':'shoes','trainers':'shoes','jersey underlayer':'underlayer','doubleknit contrast panels':'knit','ribbed binding':'knit','reflective seam':'trim','zip tape':'trim','brushed zip slider':'zip','stretch balaclava':'headcover','webbing':'webbing','woven crossbody':'bag'}
  return roles['knit' if n.startswith('ankle-knit') else a[n]]
meta=json.loads((dist/'assets/meta.json').read_bytes())
records=[]; payload=[]; total=0
for a in [x for x in meta['actors'] if x['kind']=='human']:
  name=a['name']; d=(src/(name.lower()+'.thm')).read_bytes()
  assert dg(d)==a['source'] and d[:8]==b'THUMV003'
  nj,nm,nlod=struct.unpack_from('<III',d,8);assert nj==43 and 0<nm<=128 and nlod==3
  o=20+43*24;mats=[]
  for i in range(nm):
    l=d[o];o+=1;nme=d[o:o+l].decode('utf-8');o+=l
    rgb=np.frombuffer(d[o:o+3],np.uint8);o+=3
    n,=struct.unpack_from('<H',d,o);o+=2
    tx=np.frombuffer(d,'<u4',count=n*n,offset=o).reshape(n,n) if n else None;o+=n*n*4
    mats.append((nme,rgb,tx,semantic(nme)))
  for i in range(nlod):
    nv,nf=struct.unpack_from('<II',d,o);o+=8
    v=np.frombuffer(d,np.dtype([('xyz','<i2',3),('normal','i1',3),('j','u1',4),('w','u1',4),('uv','<i2',2)]),count=nv,offset=o);o+=nv*21
    f=np.frombuffer(d,np.dtype([('idx','<u4',3),('mat','u1')]),count=nf,offset=o);o+=nf*13
  assert o==len(d) and f['idx'].max()<nv and f['mat'].max()<nm
  pos=v['xyz'][f['idx']].astype(np.float32)*.0001
  pos[:,:,1]-=pos[:,:,1].min()
  uv=v['uv'][f['idx']]
  centre_uv=uv.mean(axis=1)/2048.
  rgb=np.zeros((nf,3),np.uint8)
  role=np.empty(nf,np.int16)
  for m,(_,col,tex,rcode) in enumerate(mats):
    idxs=np.where(f['mat']==m)[0];role[idxs]=rcode
    if tex is None:rgb[idxs]=col
    else:
      n=len(tex);p=tex[(centre_uv[idxs,1]*n).astype(int)%n,(centre_uv[idxs,0]*n).astype(int)%n]
      rgb[idxs]=np.stack([(p>>k)&255 for k in [0,8,16]],axis=1)
  valid=np.isfinite(pos).all(axis=(1,2)) & (np.linalg.norm(np.cross(pos[:,1]-pos[:,0],pos[:,2]-pos[:,0]),axis=1)>1.e-8)
  pos=pos[valid];uv=uv[valid];rgb=rgb[valid];role=role[valid]
  dtype=np.dtype([('xyz','<f4',3),('rgba','u1',4)])
  b=np.empty(len(pos)*3,dtype);b['xyz']=pos.reshape(-1,3);b['rgba'][:,:3]=rgb.repeat(3,axis=0);b['rgba'][:,3]=96
  original=gzip.decompress((dist/'assets'/a['file']).read_bytes());assert original==b.tobytes(), name
  e1=uv[:,1].astype(np.int32)-uv[:,0];e2=uv[:,2].astype(np.int32)-uv[:,0]
  uvGood=np.abs(e1[:,0]*e2[:,1]-e1[:,1]*e2[:,0]) >= 1e-6*2048**2
  side=np.empty((len(pos),3,3),'<i2');side[:,:,:2]=uv;side[:,:,2]=np.where(uvGood,role,0)[:,None]
  chunk=side.tobytes();payload.append(chunk);counts={materials[x-1]['name']:n for x,n in sorted(collections.Counter(role.tolist()).items())}
  slot_usage={str(j)+':'+q[0]:int((f['mat'][valid]==j).sum()) for j,q in enumerate(mats) if (f['mat'][valid]==j).any()}
  records.append({'name':name,'file':a['file'],'source':a['source'],'source_lod_index':nlod-1,'source_faces':int(nf),'triangles':len(pos),'filtered_faces':int((~valid).sum()),'bindingEligibleFaces':int(uvGood.sum()),'bindingHeldUVDegenerateFaces':int((~uvGood).sum()),'meshBytes':len(original),'meshSHA256':dg(original),'sideOffset':total,'sideBytes':len(chunk),'sideSHA256':dg(chunk),'slotUsage':slot_usage,'roleCounts':counts})
  total+=len(chunk)
  print(name,len(pos),f'({nf-len(pos)} filtered)',counts)
assert len(records)==6 and sum(q['triangles'] for q in records)==9019 and total==9019*18 and sum(q['bindingEligibleFaces'] for q in records)==8997
raw=b''.join(payload)
bank=Path('human-bank.raw').read_bytes()
assert len(bank)==131064
files={'human-sol-v3-bindings.bin.gz':raw,'human-sol-v3-bank.bin.gz':bank}
for n,q in files.items(): (out/n).write_bytes(gzip.compress(q,compresslevel=9,mtime=0))
manifest={'build':'SOL-Human-TexMat-v3','bindBytes':len(raw),'bindSHA256':dg(raw),'bankBytes':len(bank),'bankSHA256':dg(bank),'sourceCooked':'Frame human_texmat exact six base swatches, exact native mips; 16px swatches nearest replicated into 64px array layers; all integer source channels preserved','stack':materials,'actors':records}
Path('bindings-receipt.json').write_text(json.dumps(manifest,indent=2)+'\n')
