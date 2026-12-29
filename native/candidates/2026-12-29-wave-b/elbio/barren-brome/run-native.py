import os,subprocess,hashlib,gzip,io,json,resource
from pathlib import Path
from PIL import Image
from cook import bank
P=Path('/tmp/elbio-wave22-brome');resource.setrlimit(resource.RLIMIT_CORE,(0,0))
fd=os.memfd_create('brome-native-stream');r=subprocess.run(['blender','-b','-t','2','-P',str(P/'audit.py')],cwd=P,env=dict(os.environ,ELBIO_STREAM_FD=str(fd)),pass_fds=(fd,),stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
(P/'audit.log').write_bytes(r.stdout);assert (P/'audit.json').is_file()and os.fstat(fd).st_size>0
os.lseek(fd,0,0)
print('AUDIT_READY',flush=True)
# Hold fresh .blend-derived bytes in RAM while the exact uploaded duplicate master is offloaded.
import time
if os.getenv('ELBIO_WAIT_UPLOAD')=='1':
 for _ in range(180):
  if (P/'native-ready').exists():break
  time.sleep(1)
 else:raise RuntimeError('Native proof timed out waiting for exact Library upload')
subprocess.run(['g++','-pipe','-std=c++17','-O2','-I/tmp/rugid-dlt-direction-1245/kit/headers','probe.cpp','-lz','-o','probe'],cwd=P,check=True)

def mem(name,b):f=os.memfd_create(name);os.write(f,b);os.lseek(f,0,0);return f
b=bank();bf=mem('dock-bank',b);env=dict(os.environ,TEEF_TEXMAT='1',TEEF_TEXMAT_BANK=f'/proc/self/fd/{bf}')
results={}
for mode in [0,1]:
 for rep in [0,1]:
  r=subprocess.run([str(P/'probe'),f'/proc/self/fd/{fd}',str(mode)],cwd=P,env=env,pass_fds=(fd,bf),stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
  (P/f'native-{mode}-{rep}.log').write_bytes(r.stdout);print(r.stdout.decode());assert r.returncode==0
  hs=[]
  for phase in ['on','off']:
   f=P/(phase+'.ppm.gz');raw=gzip.decompress(f.read_bytes());f.unlink();hs.append(hashlib.sha256(raw).hexdigest())
   if rep==0 and phase=='on':Image.open(io.BytesIO(raw)).convert('RGB').save(P/f'native-{"whole" if mode==0 else "macro"}.jpg',quality=88)
  if rep==0:results[str(mode)]=hs
  else:assert results[str(mode)]==hs
bad=bytearray(b);bad[-1]^=1;badfd=mem('bad-bank',bad)
rr=subprocess.run([str(P/'probe'),f'/proc/self/fd/{fd}','0'],cwd=P,env=dict(env,TEEF_TEXMAT_BANK=f'/proc/self/fd/{badfd}'),pass_fds=(fd,badfd),stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
(P/'bad.log').write_bytes(rr.stdout);assert rr.returncode!=0
(P/'native-raw-hashes.json').write_text(json.dumps(results,indent=2));print('EXACT REPEATS AND CORRUPT REJECTION')
