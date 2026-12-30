from pathlib import Path
import subprocess,os,json,gzip,hashlib,resource
from cook import bank
d=Path.cwd();resource.setrlimit(resource.RLIMIT_CORE,(0,0));fd=os.memfd_create('LF-ubsan');os.write(fd,bank());os.lseek(fd,0,0);expect=json.load(open('native-out.json'));out={}
for n,m in [('stowed',0),('stowed',1),('tip',2),('open',1)]:
 k=f'{n}-{m}';r=subprocess.run(['./probe-ubsan',f'{n}.mesh.gz',str(m)],env=dict(os.environ,TEEF_TEXMAT='1',TEEF_TEXMAT_BANK=f'/proc/self/fd/{fd}'),pass_fds=(fd,),stdout=subprocess.PIPE,stderr=subprocess.STDOUT);assert r.returncode==0,r.stdout
 hh={ph:hashlib.sha256(gzip.decompress(Path(ph+'.ppm.gz').read_bytes())).hexdigest()for ph in ['on','off']};assert hh==expect[k]['hashes'];out[k]=hh
for ph in ['on','off']:Path(ph+'.ppm.gz').unlink()
Path('ubsan-proof.json').write_text(json.dumps({'all_8_native_images_identical':True,'hashes':out},indent=2));print('UBSAN exact eight')
