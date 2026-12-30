import struct,gzip,hashlib,json,math
from pathlib import Path
import numpy as np
P=Path('/tmp/sol-merge-1515/source-assets/humans')
def load(n):
 path=P/f'human-{n:02}.thm';raw=path.read_bytes();pos=0
 def take(fmt):
  nonlocal pos
  q=struct.unpack_from('<'+fmt,raw,pos);pos+=struct.calcsize('<'+fmt);return q
 assert take('8s')[0]==b'THUMV003';j,m,l=take('3I');assert (j,l)==(43,3)
 seg=np.array([take('6f')for _ in range(j)],np.float32)
 mats=[]
 for _ in range(m):
  k=take('B')[0];name=take(f'{k}s')[0].decode();r,g,b,w=take('3BH')
  t=np.frombuffer(raw,dtype=np.uint8,offset=pos,count=4*w*w).reshape(w,w,4) if w else None;pos+=4*w*w
  mats.append((name,(r,g,b),w,t))
 lods=[]
 for _ in range(l):
  nv,nf=take('2I')
  v=np.array([take('3h3b4B4B2h')for _ in range(nv)],np.int32)
  f=np.array([take('3IB')for _ in range(nf)],np.int32)
  lods.append((v,f))
 assert pos==len(raw)
 return path,seg,mats,lods
p,seg,mats,lods=load(6);v,f=lods[2];src=np.frombuffer(gzip.decompress(Path('/tmp/hackney-lighting-preview-browser-tested/dist/assets/Human-06.bin.gz').read_bytes()),dtype=np.dtype([('p','<f4',(3,)),('rgba','u1',(4,))]))
x=(v[f[:,:3],:3]*np.float32(.0001)).astype(np.float32).reshape(-1,3)
print('H06 faces',len(f),'position raw diff max',np.max(np.abs(src['p']-x)), 'first faces',f[:3],src[:3])
print('first p',x[:3], 'first material',mats[f[0,3]][:3])
uv=v[f[0,:3],14:16]/2048
name,tint,w,t=mats[f[0,3]]
def pixel(u,v,t):
 w=t.shape[0];xx=(u-math.floor(u))*w-.5;yy=(v-math.floor(v))*w-.5;x=math.floor(xx);y=math.floor(yy);a=xx-x;b=yy-y
 return np.round((1-a)*(1-b)*t[y%w,x%w,:3]+a*(1-b)*t[y%w,(x+1)%w,:3]+(1-a)*b*t[(y+1)%w,x%w,:3]+a*b*t[(y+1)%w,(x+1)%w,:3]).astype(int)
print(uv, 'mean bilinear',pixel(*uv.mean(0),t), 'mean nearest',t[tuple(((uv.mean(0)%1*w).astype(int))[::-1])][:3], 'varices', [pixel(*u,t) for u in uv])
print('shift range',np.min(src['p'][:,1]-x[:,1]),np.max(src['p'][:,1]-x[:,1]),'source min y',x[:,1].min())
def convert(n,lod,save=False):
 p,seg,mats,lods=load(n);v,f=lods[lod];idx=f[:,:3];x=(v[idx,:3]*np.float32(.0001)).astype(np.float32).reshape(-1,3)
 minY=np.min(x[:,1]);x[:,1]-=minY
 out=np.empty(len(x),dtype=[('p','<f4',(3,)),('rgba','u1',(4,))]);out['p']=x
 u=v[idx,14:16].astype(np.float64).mean(1)/2048
 col=np.zeros((len(f),3),np.uint8)
 for i,(name,tint,w,tex) in enumerate(mats):
  mask=f[:,3]==i
  if w:
   ix=np.floor((u[mask]%1)*w).astype(int)%w
   col[mask]=tex[ix[:,1],ix[:,0],:3]
  else:col[mask]=tint
 out['rgba'][:,:3]=np.repeat(col,3,axis=0);out['rgba'][:,3]=96
 print('convert',n,lod,len(f),'min y',minY,'extent',np.ptp(x,axis=0))
 if save:
  name=f'Human-{n:02}-LOD{lod}'
  data=out.tobytes();Path(name+'.bin.gz').write_bytes(gzip.compress(data,compresslevel=9,mtime=0))
  # Rest bone endpoints and exact four joint/weight bytes per source triangle corner.
  seg=seg.reshape(43,2,3).copy();seg[:,:,1]-=minY
  rig=bytearray(b'TEEFRIG1'+struct.pack('<II',43,len(x)));rig+=seg.astype('<f4').tobytes();rig+=v[idx,6:14].reshape(-1,8).astype(np.uint8).tobytes()
  Path(name+'.rig.gz').write_bytes(gzip.compress(rig,compresslevel=9,mtime=0))
  q={'name':name,'kind':'human','file':name+'.bin.gz','rig':name+'.rig.gz','triangles':len(f),'vertices_per_corner':len(x),'extent':np.ptp(x,axis=0).tolist(),'source':hashlib.sha256(p.read_bytes()).hexdigest(),'stream_sha256':hashlib.sha256(data).hexdigest(),'rig_raw_sha256':hashlib.sha256(rig).hexdigest(),'quality':'original THUMV003 LOD0 exact source rest geometry minus source min Y, face-centroid nearest colour per TEEF browser carrier, actual 43 source segments and packed four joint and weight bytes per corner; does not by itself prove native skeletal motion','headingOffset':0,'source_min_y':float(minY)}
  Path(name+'.json').write_text(json.dumps(q,indent=2));print(q)
 return out
test=convert(6,2)
print('H06 exact carrier XYZ',np.array_equal(test['p'],src['p']),'max XYZ error',np.max(np.abs(test['p']-src['p'])),'color exact faces',np.sum(np.all(test['rgba'][::3]==src['rgba'][::3],axis=1)),len(f))
convert(9,0,True)
convert(9,1,True)
