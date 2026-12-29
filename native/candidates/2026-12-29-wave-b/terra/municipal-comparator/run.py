import os,subprocess,gzip,io,hashlib,struct,zlib,math,json,resource
from pathlib import Path
from PIL import Image
import numpy as np
P=Path(__file__).resolve().parent;resource.setrlimit(resource.RLIMIT_CORE,(0,0))
def mem(n,b=b''):
 fd=os.memfd_create(n);os.write(fd,b);os.lseek(fd,0,0);return fd
def data(fd): return os.pread(fd,os.fstat(fd).st_size,0)
tri={i:mem('vehicle-stream-'+str(i))for i in [1,25,74]}
r=subprocess.run(['blender','-b','-t','2','-P',str(P/'export_test.py')],cwd=P,env=dict(os.environ,**{'TRI_'+str(i):str(fd)for i,fd in tri.items()}),pass_fds=tuple(tri.values()),capture_output=True)
(P/'audit.log').write_bytes(r.stdout+r.stderr);assert b'FRESH-OPEN ASSET TESTS PASSED' in r.stdout and all(data(fd)for fd in tri.values()) and(P/'audit.json').is_file(),(r.stdout+r.stderr)[-2000:]
if os.getenv('KEEP_REST'): (P/'OL10N-rest.tri.gz').write_bytes(data(tri[1]))
srcbank=Path(os.getenv('BASE_BANK',str(P/'native'/'texmat-base.bin')if(P/'native'/'texmat-base.bin').is_file()else'/tmp/p0-recovery-kit/scene/assets/texmat.bin'));base=srcbank.read_bytes();mag,sz,n,crc,nb,lo,hi=struct.unpack('<8sIIIIQQ',base[:40]);assert sz==64 and n==66 and zlib.crc32(base[40:])==crc
# Only append material-response pages to an in-memory bank; prior 66 pages exact.
roughness=[.34,.50,.67,.88,.13,.72,.32,.19,.38,.24,.19,.61];bump=[.023,.15,.17,.31,.008,.095,.045,.015,.030,.04,.025,.11];aos=[253,244,238,239,254,244,251,254,253,253,254,243]
y,x=np.mgrid[:64,:64];x=x/64;y=y/64
D=bytearray(base[40:]);qa={}
for i,rr in enumerate(roughness):
 t=np.empty((64,64,4),np.uint8);dx=np.sin(2*math.pi*(3*x+5*y))*.37+np.cos(2*math.pi*(13*x-7*y))*.63;dy=np.cos(2*math.pi*(7*x-3*y))*.44+np.sin(2*math.pi*(11*x+3*y))*.56
 for j,A in [(0,dx),(1,dy)]:t[:,:,j]=np.rint(128+127*bump[i]*A)
 t[:,:,2]=np.rint(255*rr);t[:,:,3]=np.rint(aos[i]-abs(dx*dy)*5);pg=t.tobytes();D.extend(pg);qa[str(66+i)]=hashlib.sha256(pg).hexdigest()
bank=struct.pack('<8sIIIIQQ',mag,sz,78,zlib.crc32(D),len(D),lo,16383)+D;assert bank[40:len(base)]==base[40:]
bf=mem('vehicle-material-bank',bank);off=mem('off-frame');on=mem('on-frame');bad=bytearray(bank);bad[-1]^=1;badfd=mem('bad-bank',bad)
env=dict(os.environ,TEEF_TEXMAT='1',TEEF_TEXMAT_BANK=f'/proc/self/fd/{bf}',ON_FRAME=f'/proc/self/fd/{on}',OFF_FRAME=f'/proc/self/fd/{off}');results={}
for f,mode in [(1,0),(1,1),(1,2),(25,1),(74,1)]:
 saved=None;rlog=[]
 for rep in range(2):
  r=subprocess.run([str(P/'probe'),f'/proc/self/fd/{tri[f]}',str(mode)],cwd=P,env=env,pass_fds=(tri[f],bf,on,off),capture_output=True)
  rlog.append((r.stdout+r.stderr).decode());assert r.returncode==0,rlog[-1]
  raw=[gzip.decompress(data(fd))for fd in [off,on]];H=[hashlib.sha256(b).hexdigest()for b in raw]
  if saved:assert saved==H
  else:
   saved=H;img=Image.open(io.BytesIO(raw[1])).convert('RGB');img.save(P/f'frame-{f}-{mode}.jpg',quality=93)
  results[f'{f}:{mode}']={'off_sha256':H[0],'on_sha256':H[1],'exact_repeat':True,'log':rlog[0]}
 (P/f'native-{f}-{mode}.log').write_text(''.join(rlog))
r=subprocess.run([str(P/'probe'),f'/proc/self/fd/{tri[1]}','0'],env=dict(env,TEEF_TEXMAT_BANK=f'/proc/self/fd/{badfd}'),pass_fds=(tri[1],badfd,on,off),capture_output=True);assert r.returncode!=0
json.dump(dict(source_bank=hashlib.sha256(base).hexdigest(),preserved_pages=66,appended_pages=qa,isolated_bank_sha256=hashlib.sha256(bank).hexdigest(),corrupt_bank_rejected=r.returncode,poses=results),open(P/'native-proof.json','w'),indent=2);print('NATIVE PASS 3 VIEWS, 3 POSES, 5 MATCHED A/B TESTS + EXACT REPEATS')
