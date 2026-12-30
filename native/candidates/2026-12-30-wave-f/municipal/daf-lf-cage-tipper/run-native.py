import subprocess,json,os,hashlib,gzip,io,resource,re
from pathlib import Path
from PIL import Image
from cook import bank
D=Path(__file__).resolve().parent;b=bank();base=dict(os.environ);resource.setrlimit(resource.RLIMIT_CORE,(0,0))
def runbank(raw,name,mode):
 fd=os.memfd_create('LF-qualified-material-proxies');os.write(fd,raw);os.lseek(fd,0,0)
 r=subprocess.run([str(D/'probe'),str(D/f'{name}.mesh.gz'),str(mode)],cwd=D,env=dict(base,TEEF_TEXMAT='1',TEEF_TEXMAT_BANK='/proc/self/fd/'+str(fd)),pass_fds=(fd,),stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
 os.close(fd);return r
out={}
for name,mode in [('stowed',0),('stowed',1),('tip',2),('open',1)]:
 for rep in range(2):
  r=runbank(b,name,mode);assert r.returncode==0,r.stdout
  buf=r.stdout.decode();hh={}
  for ph in ['off','on']:
   p=D/f'{ph}.ppm.gz';a=gzip.decompress(p.read_bytes());hh[ph]=hashlib.sha256(a).hexdigest();p.unlink()
   if ph=='on'and rep==0:Image.open(io.BytesIO(a)).save(D/f'native-{name}-{mode}.jpg',quality=89)
  print(name,mode,rep,buf)
  key=f'{name}-{mode}';fields=re.search(r'Luminar=1 triangles=(\d+) submitted=(\d+) visible=(\d+) changed=(\d+) samples=(\d+)',buf).groups()
  if rep==0:out[key]=dict(hashes=hh,triangles=int(fields[0]),submitted=int(fields[1]),visible_pixels=int(fields[2]),matched_depth_changed_rgb=int(fields[3]),texmat_samples=int(fields[4]),width=1280,height=720)
  else:assert out[key]['hashes']==hh
bad=bytearray(b);bad[-5]^=1;err=runbank(bad,'stowed',0);assert err.returncode!=0;out['reject_corrupt_bank']=True
(D/'native-out.json').write_text(json.dumps(out,indent=2))
