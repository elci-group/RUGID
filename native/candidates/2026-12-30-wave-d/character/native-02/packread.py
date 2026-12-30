#!/usr/bin/env python3
"""Read-only THUMV003 character production audit, no original asset writes."""
import argparse, collections, gzip, hashlib, json, pathlib, struct
import numpy as np
V=np.dtype([('xyz','<i2',3),('normal','i1',3),('j','u1',4),('w','u1',4),('uv','<i2',2)])
F=np.dtype([('idx','<u4',3),('mat','u1')])
def sha(b):return hashlib.sha256(b).hexdigest()
class Error(ValueError):pass
def require(b,msg):
    if not b:raise Error(msg)
def read(data):
    o=0
    def take(n):
        nonlocal o
        require(n>=0 and o+n<=len(data),'truncated')
        p=o;o+=n;return memoryview(data)[p:o]
    def unpack(s):return struct.unpack(s,take(struct.calcsize(s)))
    require(bytes(take(8))==b'THUMV003','magic')
    nj,nm,nl=unpack('<III')
    require(nj==43 and 0<nm<=128 and nl==3,'header bounds')
    seg=np.frombuffer(take(nj*24),'<f4').reshape(-1,3)
    require(np.isfinite(seg).all() and (abs(seg[:,0])<=2.5).all() and ((seg[:,1]>=-.25)&(seg[:,1]<=2.6)).all() and (abs(seg[:,2])<=1.5).all(),'rig bounds')
    mats=[];names=set()
    for m in range(nm):
        n,=unpack('<B');require(n>0,'empty slot')
        try:name=bytes(take(n)).decode('utf8')
        except UnicodeDecodeError as e:raise Error('material encoding') from e
        require(name not in names,'duplicate material name');names.add(name)
        rgb=tuple(take(3));size,=unpack('<H');require(size in (0,256,1024),'texture dimension')
        tex=np.frombuffer(take(size*size*4),'<u4').reshape(size,size) if size else None
        mats.append(dict(name=name,rgb=rgb,size=size,tex=tex))
    lods=[]
    for l in range(nl):
        nv,nf=unpack('<II');require(0<nv<=150000 and 0<nf<=180000,'mesh count bounds')
        vo=o;v=np.frombuffer(take(nv*V.itemsize),V)
        fo=o;f=np.frombuffer(take(nf*F.itemsize),F)
        require((v['j']<nj).all(),'joint index')
        require((v['w'].sum(axis=1,dtype=np.uint16)==255).all(),'joint weights')
        require((f['idx']<nv).all(),'vertex index')
        require((f['mat']<nm).all(),'material index')
        lods.append((v,f,vo,fo))
    require(o==len(data),'trailing bytes')
    return mats,lods
def audit_lod(v,f,mats):
    q=v['xyz'][f['idx']].astype(np.int64)
    cross=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0])
    # exact known web cooker test in grid units: cross length > 1 quantized unit^2.
    valid=(cross.astype(np.float64)**2).sum(axis=1)>1
    u=v['uv'][f['idx']].astype(np.int64);d1=u[:,1]-u[:,0];d2=u[:,2]-u[:,0]
    det=d1[:,0]*d2[:,1]-d1[:,1]*d2[:,0]
    uv_good=np.abs(det)>=5 # ceil(1e-6*2048^2)
    norm=v['normal'].astype(np.float64)/127
    ln=np.linalg.norm(norm,axis=1)
    count=np.bincount(f['mat'],minlength=len(mats))
    # Report one-source-slot UV warnings separately for correction, not guessed substitution.
    uvbad=np.bincount(f['mat'][valid&~uv_good],minlength=len(mats))
    geo_bad=np.bincount(f['mat'][~valid],minlength=len(mats))
    used=f['idx'].reshape(-1)
    return dict(vertices=len(v),faces=len(f),valid_geometry=int(valid.sum()),geometry_quarantine=int((~valid).sum()),valid_geometry_uv_quarantine=int((valid&~uv_good).sum()),geometry_uv_eligible=int((valid&uv_good).sum()),zero_normals=int((ln==0).sum()),nonunit_normals_over_2percent=int((abs(ln-1)>.02).sum()),unused_vertices=int(len(v)-len(np.unique(used))),joint_weights_exact=int((v['w'].sum(axis=1)==255).sum()),materials=[dict(name=m['name'],size=m['size'],faces=int(count[i]),geo_quarantine=int(geo_bad[i]),uv_quarantine=int(uvbad[i])) for i,m in enumerate(mats)],bbox_m=(np.ptp(v['xyz'].astype(np.int64),axis=0)*.0001).round(5).tolist())
def web_verify(mats,lod,web):
    v,f,*_=lod
    pos=v['xyz'][f['idx']].astype(np.float32)*.0001;pos[:,:,1]-=pos[:,:,1].min()
    uv=v['uv'][f['idx']]
    rgb=np.zeros((len(f),3),np.uint8);center=uv.mean(axis=1)/2048.
    for i,m in enumerate(mats):
        ix=np.where(f['mat']==i)[0];n=m['size']
        if not n:rgb[ix]=m['rgb']
        else:
            t=m['tex'][(center[ix,1]*n).astype(int)%n,(center[ix,0]*n).astype(int)%n]
            rgb[ix]=np.stack([(t>>k)&255 for k in [0,8,16]],axis=1)
    valid=np.isfinite(pos).all(axis=(1,2))&(np.linalg.norm(np.cross(pos[:,1]-pos[:,0],pos[:,2]-pos[:,0]),axis=1)>1e-8)
    b=np.empty(int(valid.sum())*3,dtype=[('xyz','<f4',3),('rgba','u1',4)])
    b['xyz']=pos[valid].reshape(-1,3);b['rgba'][:,:3]=rgb[valid].repeat(3,axis=0);b['rgba'][:,3]=96
    print_bytes=gzip.decompress(web.read_bytes())
    require(print_bytes==b.tobytes(),'web source mismatch')
    u=uv[valid].astype(np.int64);d1=u[:,1]-u[:,0];d2=u[:,2]-u[:,0]
    uv_good=abs(d1[:,0]*d2[:,1]-d1[:,1]*d2[:,0])>=5
    return dict(sha256=sha(print_bytes),triangles=int(valid.sum()),semantic_eligible=int(uv_good.sum()),uv_held=int((~uv_good).sum()),static_role=96)
def run(bank,web,out):
    result={'schema':'TEEF-character-production-audit-0.1','actors':[],'qualification':'HOLD: visual, rig motion, editable master and runtime evidence separate'}
    for p in sorted(bank.glob('human-??.thm')):
        b=p.read_bytes();m,l=read(b)
        rows=[audit_lod(v,f,m) for v,f,*_ in l]
        require(rows[0]['faces']>=rows[1]['faces']>=rows[2]['faces'],'increasing LOD count')
        face_slots=[{r['name'] for r in q['materials'] if r['faces']} for q in rows]
        actor=dict(name=p.stem,source_sha256=sha(b),lods=rows,removed_slots=[sorted(face_slots[0]-s) for s in face_slots[1:]],web=None)
        w=web/('Human-'+p.stem[-2:]+'.bin.gz')
        if w.exists():actor['web']=web_verify(m,l[-1],w)
        result['actors'].append(actor)
    require(len(result['actors'])==10,'incomplete bank')
    sums=collections.Counter()
    for a in result['actors']:
        for l in a['lods']:
            for k in ('vertices','faces','valid_geometry','geometry_quarantine','valid_geometry_uv_quarantine','geometry_uv_eligible','zero_normals','nonunit_normals_over_2percent','unused_vertices','joint_weights_exact'):sums[k]+=l[k]
    result['totals']=dict(sums);result['web_totals']={k:sum(a['web'][k] for a in result['actors'] if a['web']) for k in ('triangles','semantic_eligible','uv_held')}
    result['web_totals']['verified_actors']=sum(bool(a['web']) for a in result['actors'])
    out.write_text(json.dumps(result,indent=2)+'\n')
    return result
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--bank',type=pathlib.Path,required=True);p.add_argument('--web-assets',type=pathlib.Path,required=True);p.add_argument('--out',type=pathlib.Path,required=True);a=p.parse_args()
    print(json.dumps(run(a.bank,a.web_assets,a.out)['totals'],indent=2))
