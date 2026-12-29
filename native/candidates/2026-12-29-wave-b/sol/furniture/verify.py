#!/usr/bin/env python3
import os, subprocess, pathlib, struct, zlib, hashlib, re, json, io, numpy as np
from PIL import Image,ImageDraw,ImageFont
P=pathlib.Path(__file__).parent
arg=[os.environ.get(key,default) for key,default in [('FURNITURE_PARK','/tmp/teef-playthrough/run/assets/park.dat'),('FURNITURE_ART_EXTRA','/tmp/p0-recovery-kit/scene/assets/art.extra.raw'),('FURNITURE_ART','/tmp/p0-recovery-kit/scene/assets/art.raw')]]
bankpath=os.environ.get('FURNITURE_BANK','/tmp/teef-fullstack-1601/native-bank.bin')
bank=pathlib.Path(bankpath).read_bytes()
assert hashlib.sha256(bank).hexdigest()=='78db014ba58e863dbf8b9caaeb818d7262e341e5c8b268b58edf10ffe38c23c1'
header=struct.unpack('<8sIIIIQQ',bank[:40]);assert header[0]==b'TXMAT1\0\0' and header[1:3]==(64,78) and zlib.crc32(bank[40:])==header[3]
pages=(16,17,18,21,28,30,33,37)
def call(bin,mode=None,source=bankpath,fd=-1):
  env=dict(os.environ,TEEF_TEXMAT='1',TEEF_TEXMAT_BANK=str(source))
  r=subprocess.run([str(P/bin),*arg,*([mode] if mode else [])],env=env,pass_fds=() if fd<0 else (fd,),stdout=subprocess.PIPE,stderr=subprocess.PIPE,check=True)
  log=r.stderr.decode();rows=[dict(kv.split('=',1) for kv in l.split()) for l in log.splitlines() if l.startswith('class=')]
  assert len(rows)==12 and all(r['background']=='0' and r['unrelated']=='0' for r in rows)
  if mode in ('raw','raw-off'):
   mark=b'FURNITURE_RAW_V1\n';_,raw=r.stdout.split(mark,1);a=np.frombuffer(raw,'<u4').reshape((12,720,1280))
  else:a=r.stdout
  return log,rows,a
def original_source_pins():return {str(pathlib.Path(p).name):hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest() for p in arg}
def same_off(a,b):
  keys=['class','record','view','triangles','off','depth','light_off','fallback_off']
  for x,y in zip(a,b):assert all(x[k]==y[k] for k in keys),(x,y)
assert original_source_pins()=={'park.dat':'8aa4f50acb837b40922b1ed9628bab752249f082c6b4ab58aa5ece0fa6e1dd77','art.extra.raw':'8ba8bd71cfd5ab6b06bac7e9a1bf6a630a1a2ac063d13abcf4e8850aaca17326','art.raw':'683e98bcd0bfdde9ace5dbf5bc7a27b9d5385941a249e1272bc697ca70285c32'}
o,orows,orig=call('original','raw')
l,rows,on=call('candidate','raw')
old,offrows,off=call('candidate','raw-off')
same_off(orows,rows);same_off(rows,offrows)
assert 'role_union=3fffe' in l
assert all(int(r['role_tri'])>0 for r in rows)
assert np.array_equal(orig,off)
(P/'original.log').write_text(o);(P/'candidate.log').write_text(l)
report=dict(original_and_candidate_opt_out_raw_byte_exact=True,compared_frames=12,compared_bytes=int(orig.nbytes),actual_changed=[int(np.count_nonzero(a!=b)) for a,b in zip(on,off)],baseline_off_depth_identity=True,role_union='3fffe',source_pins=original_source_pins(),bank_sha256=hashlib.sha256(bank).hexdigest(),channels={})
assert sum(report['actual_changed'])==sum(int(x['changed']) for x in rows)
# Mutate EXACTLY one source-bank channel on relevant pages (the legacy mip cooker may
# legitimately propagate normal variation into roughness). Recompute header CRC.
for ch,label,value in [(0,'normal_x',128),(1,'normal_y',128),(2,'roughness',0),(3,'ambient_occlusion',255)]:
 b=bytearray(bank)
 for id in pages:
  a=40+id*64*64*4;b[a+ch:a+16384:4]=bytes([value])*4096
 struct.pack_into('<I',b,16,zlib.crc32(b[40:]))
 oldp=np.frombuffer(bank[40:],'u1').reshape(78,4096,4);newp=np.frombuffer(b[40:],'u1').reshape(78,4096,4)
 diff=oldp!=newp
 assert not np.any(diff[:,:,np.arange(4)!=ch]) and all(not np.any(diff[i]) for i in range(78) if i not in pages)
 fd=os.memfd_create('furniture-'+label,0)
 try:
  os.write(fd,b); os.lseek(fd,0,0);r,q,data=call('candidate','raw',f'/proc/self/fd/{fd}',fd)
  same_off(rows,q); per=[int(np.count_nonzero(a!=bb)) for a,bb in zip(on,data)];assert min(per)>0
  report['channels'][label]={'changed_bank_channel_bytes':int(diff.sum()),'affected_render_pixels_total':sum(per),'per_view':per,'original_off_depth_independent_control_exact':True}
 finally:os.close(fd)
fd=os.memfd_create('furniture-invalid',0)
try:
 os.write(fd,b'BAD');os.lseek(fd,0,0);r,q,data=call('candidate','raw',f'/proc/self/fd/{fd}',fd)
 assert np.array_equal(data,off) and 'bank=0 total_delta=0 total_samples=0' in r
 report['bad_bank_raw_equals_original']=True
finally:os.close(fd)
# Actual captured thumbnails from saved native frames. Crop blank margins and put labels.
log,q,preview=call('candidate','review');_,ppm=preview.split(b'P6\n',1)
im=Image.open(io.BytesIO(b'P6\n'+ppm)).convert('RGB')
out=Image.new('RGB',(660,1144),(20,29,38));d=ImageDraw.Draw(out);font=ImageFont.load_default()
d.text((20,12),'LEGACY ALBEDO',fill=(235,235,235),font=font);d.text((340,12),'SCOPED MULTI-CHANNEL TEXMAT',fill=(235,235,235),font=font)
names=['Lamp','Bench','Post','Rail','Ramp','Cone']
for i,n in enumerate(names):
 out.paste(im.crop((0,180*i,640,180*i+180)),(10,32+184*i));d.text((15,37+184*i),n,fill=(255,255,255),font=font)
out.save(P/'SOL-Furniture-Native-AB.jpg',quality=83,optimize=True)
(P/'proof.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
