import subprocess,os,zipfile,json,pathlib,hashlib,io
from PIL import Image
D=pathlib.Path(__file__).parent
Z='/tmp/sol-merge-1515/asset-input/TEEF-Pilot27-Exact-Neutral-Rest-Recovery-Kit.zip'
j=json.load(open(D/'kerb-audit.json'))
files=['surfaces.txt','kerbs.txt','lowered.txt','route-terrain.tld','railings.txt','texmat.bin','hackney-uv.bin']+[f'hackney-{i}.texmat' for i in range(26,40)]
tmp=D/'render-fds';tmp.mkdir(exist_ok=True);assets=tmp/'assets';assets.mkdir(exist_ok=True)
fds=[];lines=[]
with zipfile.ZipFile(Z) as z:
 pins={l.split()[1].split('/')[-1]:l.split()[0] for l in z.read('proof/scene-assets.sha256').decode().splitlines()}
 for n in files:
  b=z.read('scene/assets/'+n);assert hashlib.sha256(b).hexdigest()==pins[n]
  fd=os.memfd_create('Wave10-render-'+n);fds.append(fd);os.write(fd,b);os.lseek(fd,0,os.SEEK_SET)
  a=assets/n
  if a.is_symlink():a.unlink()
  a.symlink_to('/proc/self/fd/'+str(fd))
for r in j['rows']:
 if r['atco'] not in ['4900005944Q1','490003314R']:continue
 s=r['chain_samples'][2];lines.append(f'{s["source_segment"]} {s["parameter"]:.12f} {r["xz"][0]:.12f} {r["xz"][1]:.12f}')
env=os.environ.copy();env['TEEF_TEXMAT']='1'
try:
 p=subprocess.run([D/'render'],input=('\n'.join(lines)+'\n').encode(),stdout=subprocess.PIPE,stderr=subprocess.PIPE,pass_fds=tuple(fds),cwd=tmp,env=env)
 if p.returncode:print(p.stdout.decode(errors="replace")[:2000],p.stderr.decode());raise RuntimeError(p.returncode)
 out=p.stdout; f=io.BytesIO(out)
 print(f.readline().decode().strip());print(p.stderr.decode())
 result=[]
 for line in lines:
  i=list(map(int,f.readline().decode().split()[1:]));idx,w,h=i
  a,b=[Image.frombytes('RGB',(w,h),f.read(w*h*3)) for _ in range(2)]
  pair=Image.new('RGB',(w*2,h));pair.paste(a,(0,0));pair.paste(b,(w,0))
  pair.resize((1280,360)).save(D/f'curb-native-{idx}.jpg',quality=92)
  result.append({'segment':idx,'width':w,'height':h,'curbs_off_rgb_sha256':hashlib.sha256(a.tobytes()).hexdigest(),'curbs_on_rgb_sha256':hashlib.sha256(b.tobytes()).hexdigest()})
 assert f.read()==b''
 (D/'render-receipt.json').write_text(json.dumps({'source_assets':{k:pins[k] for k in files},'reports':p.stderr.decode().splitlines(),'images':result},indent=2)+'\n')
finally:
 for n in files:(assets/n).unlink()
 assets.rmdir();tmp.rmdir()
