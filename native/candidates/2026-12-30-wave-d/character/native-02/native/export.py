"""Read actual rebuilt blend at all three LODs into graphics proof stream."""
import bpy, numpy as np,struct,gzip,hashlib,json,sys
from pathlib import Path
D=Path(__file__).resolve().parent.parent
args=sys.argv[sys.argv.index('--')+1:]
for p in sorted((D/'masters').glob('*.blend')):
 id=p.name.split('-')[1]
 if args and id not in args:continue
 bpy.ops.wm.open_mainfile(filepath=str(p));obs=[o for o in bpy.data.objects if o.type=='MESH' and o.get('lod') is not None];buf=bytearray(b'CHRUV002'+struct.pack('<I',3))
 rep=[]
 for l in range(3):
  chunks=[];order=[]
  for o in [o for o in obs if o['lod']==l]:
   me=o.data;ix=np.array([q.vertices[:] for q in me.polygons],np.int32);p0=np.array([v.co[:] for v in me.vertices],np.float32)[ix][:,:,[0,2,1]]*np.array([-1,1,-1],np.float32)
   nn=np.array([q.vector[:] for q in me.corner_normals],np.float32).reshape(-1,3,3)[:,:,[0,2,1]]*np.array([-1,1,-1],np.float32)
   uv=np.array([q.uv[:] for q in me.uv_layers['SourceAlbedo'].data],np.float32).reshape(-1,3,2)
   tex=np.array([q.uv[:] for q in me.uv_layers['TexMatUV'].data],np.float32).reshape(-1,3,2)
   ids=np.array([q.value for q in me.attributes['source_face'].data],np.uint32);fixed=np.array([q.value for q in me.attributes['texmat_repaired'].data],np.uint32)
   r=np.empty(len(ix),dtype=[('slot','<u4'),('fixed','<u4'),('v','<f4',(3,10))]);r['slot']=o['source_slot'];r['fixed']=fixed;r['v'][:,:,:3]=p0;r['v'][:,:,3:6]=nn;r['v'][:,:,6:8]=uv;r['v'][:,:,8:10]=tex
   chunks.append(r);order.extend(ids.tolist())
  idx=np.argsort(order);r=np.concatenate(chunks)[idx];assert len(set(order))==len(order);buf+=struct.pack('<I',len(r))+r.tobytes();rep.append(dict(lod=l,triangles=len(r),fixed=int(r['fixed'].sum()),stream_sha256=hashlib.sha256(r.tobytes()).hexdigest()))
 raw=bytes(buf);out=D/'native'/f'{id}.chruv.gz';out.write_bytes(gzip.compress(raw,compresslevel=5,mtime=0));(D/'native'/f'{id}-export.json').write_text(json.dumps({'id':id,'master_sha256':hashlib.sha256(p.read_bytes()).hexdigest(),'raw_sha256':hashlib.sha256(raw).hexdigest(),'lods':rep},indent=2));print('EXPORTED',id,rep,flush=True)
