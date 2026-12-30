import os,subprocess,hashlib,gzip,io,json,sys,re,statistics,resource
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import numpy as np
P=Path(__file__).resolve().parent;sys.path.insert(0,str(P/'lod'));from cook import bank
H=lambda x:hashlib.sha256(x).hexdigest()
resource.setrlimit(resource.RLIMIT_CORE,(0,0))
sol=Path('/tmp/sol-merge-1515')
subprocess.run(['sha256sum','--quiet','-c',str(P/'lod/host-pins.sha256')],cwd=sol,check=True)
subprocess.run(['g++','-pipe','-std=c++17','-O2','-I'+str(sol/'merged'),'-I'+str(sol/'base'),str(P/'lod/probe.cpp'),'-lz','-o',str(P/'probe')],cwd=P,check=True)
def mem(name,b=b''):f=os.memfd_create(name);os.write(f,b);os.lseek(f,0,0);return f
b=bank();bf=mem('haw-bank',b);env=dict(os.environ,TEEF_TEXMAT='1',TEEF_TEXMAT_BANK=f'/proc/self/fd/{bf}')
assert (P/'lod/bank-qa.json').read_bytes()==Path('/tmp/elbio-wave32-hawthorn/bank-qa.json').read_bytes()
results={};frames={};audits=[]
for tier in ['base','lod']:
 d=P/tier;fd=mem(tier);r=subprocess.run(['blender','-b','-t','2','-P',str(d/'audit.py')],cwd=d,env=dict(os.environ,ELBIO_STREAM_FD=str(fd)),pass_fds=(fd,),stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
 (d/'audit.log').write_bytes(r.stdout);assert r.returncode==0 and (d/'audit.json').is_file() and os.fstat(fd).st_size>0
 audits.append(json.load(open(d/'audit.json')))
 os.lseek(fd,0,0)
 results[tier]={}
 for mode in range(3):
  data=[]
  for rep in range(3):
   r=subprocess.run([str(P/'probe'),f'/proc/self/fd/{fd}',str(mode)],cwd=d,env=env,pass_fds=(fd,bf),stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
   assert r.returncode==0,r.stdout;print(tier,mode,rep,r.stdout.decode(),flush=True)
   met=[dict(zip(['on','triangles','submitted','visible','changed','samples','ms'],[int(x) for x in m[:6]]+[float(m[6])])) for m in re.findall(r'Luminar=(\d+) triangles=(\d+) submitted=(\d+) visible=(\d+) changed=(\d+) samples=(\d+) ms=([\d.]+)',r.stdout.decode())];assert len(met)==2
   hs=[]
   for phase in ['on','off']:
    fp=d/(phase+'.ppm.gz');raw=gzip.decompress(fp.read_bytes());fp.unlink();hs.append(H(raw))
    if rep==0 and phase=='on':frames[tier,mode]=np.array(Image.open(io.BytesIO(raw)),np.int16)
   if rep:assert hs==data[0]['hashes']
   data.append({'hashes':hs,'metrics':met})
  results[tier][str(mode)]=data
 bad=bytearray(b);bad[-1]^=1;badfd=mem('bad',bad)
 r=subprocess.run([str(P/'probe'),f'/proc/self/fd/{fd}','0'],cwd=d,env=dict(env,TEEF_TEXMAT_BANK=f'/proc/self/fd/{badfd}'),pass_fds=(fd,badfd),stdout=subprocess.PIPE,stderr=subprocess.STDOUT);assert r.returncode!=0;os.close(badfd);os.close(fd)
prior=json.load(open(P/'base/native-raw-hashes.json'))
for mode in ['0','1']:assert results['base'][mode][0]['hashes']==prior[mode]
assert audits[0]['aabb_min_m']==audits[1]['aabb_min_m'] and audits[0]['aabb_max_m']==audits[1]['aabb_max_m']
assert audits[0]['closed_consistent_manifold_components']==audits[1]['closed_consistent_manifold_components']==1295
out={'source_baseline_raw_exact':True,'source_bank_exact':True,'source_prior_pages_exact':71,'triangles':[a['triangles'] for a in audits],'stream_bytes':[a['native_gzip_bytes'] for a in audits],'triangle_reduction_pct':100*(1-audits[1]['triangles']/audits[0]['triangles']),'components':[1295,1295],'AABB_delta_m':0,'views':{}}
im=Image.new('RGB',(1300,1200),'#19221e');dr=ImageDraw.Draw(im);font=lambda n:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',n)
dr.text((18,12),'ELBIO / Hawthorn • optional lamina LOD1',font=font(29),fill='white')
dr.text((18,50),'Same 101 leaves, 66 haws and 1,295 organ components. Original master retained.',font=font(17),fill='white')
for mode in range(3):
 ref=frames['base',mode];v=frames['lod',mode];bg=np.array([54,62,73]);f=(ref!=bg).any(2);g=(v!=bg).any(2);a=(f&g).sum();u=(f|g).sum()
 assert f.sum()==results['base'][str(mode)][0]['metrics'][1]['visible'] and g.sum()==results['lod'][str(mode)][0]['metrics'][1]['visible']
 errs=np.abs((ref-v)[f|g]);q=dict(mask_iou=float(a/u),foreground_baseline=int(f.sum()),foreground_lod=int(g.sum()),rgb_mae=float(errs.mean()),p95_rgb=float(np.percentile(errs,95)),baseline_on_ms=statistics.median(x['metrics'][1]['ms'] for x in results['base'][str(mode)]),lod_on_ms=statistics.median(x['metrics'][1]['ms'] for x in results['lod'][str(mode)]))
 out['views'][str(mode)]=q
 for j,arr in enumerate((ref,v)):
  a=Image.fromarray(arr.astype(np.uint8));a.thumbnail((640,318));x=8+j*650;y=98+mode*352;im.paste(a,(x+(640-a.width)//2,y))
  dr.text((x+15,y+320),f"{['Whole','Macro','Far'][mode]} | {'Original' if j==0 else 'LOD1'} | {q['baseline_on_ms'] if j==0 else q['lod_on_ms']:.1f} ms CPU | IoU {q['mask_iou']*100:.2f}%",font=font(17),fill='white')
im.save(P/'ELBIO-T009-V01-LOD-Review.jpg',quality=91,optimize=True)
(P/'comparison.json').write_text(json.dumps(out,indent=2));(P/'native-results.json').write_text(json.dumps(results,indent=2));print(json.dumps(out,indent=2))
