import os,subprocess,hashlib,pathlib,json,zlib,struct,tempfile,re
P=pathlib.Path('/tmp/car1000-wave07-agent');D=pathlib.Path(__file__).resolve().parent;W=pathlib.Path('/tmp/sol-wave09-agent')
env=os.environ|{'TEEF_TEXMAT':'1','TEEF_TEXMAT_BANK':str(P/'dep/scene/scene/fullstack-bank.bin'),'TEEF_VEHICLE_PAINT_MASKS':str(D)}
H=lambda b:hashlib.sha256(b).hexdigest()
old=json.load(open(W/'raw-image-hashes.json'));capture={}
with tempfile.TemporaryDirectory(dir=D) as td:
 t=pathlib.Path(td);t.joinpath('Sprinter.meshz').symlink_to(P/'native/Sprinter.meshz')
 fds={n:os.memfd_create(n) for n in old}
 for n,fd in fds.items():t.joinpath(n).symlink_to(f'/proc/self/fd/{fd}')
 rr=subprocess.run([str(D/'candidate'),str(D/'Sprinter-tyre-sparse.bin'),'yes','images'],cwd=t,env=env,pass_fds=tuple(fds.values()),stdout=subprocess.PIPE,stderr=subprocess.PIPE,check=True)
 assert rr.stdout==(W/'native.log').read_bytes()
 for n,fd in fds.items():
  os.lseek(fd,0,0);b=os.read(fd,1280*720*3+100);assert len(b)==2764816 and H(b)==old[n],(n,len(b),H(b),old[n]);capture[n]=H(b);os.close(fd)
def run(path,expect='no',extra={},fds=(),cwd=D):
 r=subprocess.run([str(D/'candidate'),str(path),expect,'no'],cwd=cwd,env=env|extra,pass_fds=fds,stdout=subprocess.PIPE,stderr=subprocess.PIPE,check=True)
 assert not re.search(rb' changed=[1-9]| tagged=[1-9]| writes=[1-9]',r.stdout)
 return H(r.stdout)
orig=subprocess.check_output([str(W/'original'),'missing','no','raw'],cwd=D,env=env)
off=subprocess.check_output([str(D/'candidate'),'missing','no','raw'],cwd=D,env=env)
assert orig==off;_,raw=orig.split(b'\n',1);assert len(raw)==22118400 and H(raw)=='cb8751a6b6e3148007f30d213cce9c5e699e2c37b8e5a39191463225f21e69c4'
checks={'missing':run(D/'missing')}
def held(name,b):
 fd=os.memfd_create(name);os.write(fd,b);os.lseek(fd,0,0)
 try:checks[name]=run('/proc/self/fd/'+str(fd),fds=(fd,))
 finally:os.close(fd)
data=(D/'Sprinter-tyre-sparse.bin').read_bytes()
cor=bytearray(data);cor[-100]^=1;held('corrupt_tile',cor)
struct.pack_into('<I',cor,28,zlib.crc32(cor[36:]));held('rechecksummed_wrong_tile',cor)
cor=bytearray(data);cor[36:40]=struct.pack('<I',0xfffffffe);held('corrupt_index',cor)
struct.pack_into('<I',cor,28,zlib.crc32(cor[36:]));held('rechecksummed_wrong_index',cor)
bad=bytearray(data);bad[32]^=1;held('wrong_mesh_header',bad)
held('truncated',data[:-1]);held('trailing',data+b'\0')
fd=os.memfd_create('bad-bank');os.write(fd,b'bad');os.lseek(fd,0,0)
try:checks['invalid_legacy_bank']=run(D/'Sprinter-tyre-sparse.bin','yes',{'TEEF_TEXMAT_BANK':'/proc/self/fd/'+str(fd)},(fd,))
finally:os.close(fd)
mesh=(P/'native/Sprinter.meshz').read_bytes();dat=bytearray(zlib.decompress(mesh[20:]));dat[8]^=1;badmesh=mesh[:16]+struct.pack('<I',zlib.crc32(dat))+zlib.compress(dat,9)
fd=os.memfd_create('badmesh');os.write(fd,badmesh);os.lseek(fd,0,0)
try:
 with tempfile.TemporaryDirectory(dir=D) as td:
  pathlib.Path(td,'Sprinter.meshz').symlink_to('/proc/self/fd/'+str(fd))
  r=subprocess.run([str(D/'candidate'),str(D/'Sprinter-tyre-sparse.bin'),'yes','no'],cwd=td,env=env,pass_fds=(fd,),stdout=subprocess.PIPE,stderr=subprocess.PIPE)
  assert r.returncode!=0 and b'FleetMesh::load' in r.stderr
  checks['rechecksummed_wrong_native_mesh']='rejected'
finally:os.close(fd)
q=dict(wave09_all_six_native_ppm_sha256_exact=capture,original_vs_sparse_disabled_rgb_depth_bytes=len(raw),disabled_raw_sha256=H(raw),guard_checks=checks,prior_native_log_exact=True,ubsan_log_exact=True)
(D/'native-proof.json').write_text(json.dumps(q,indent=2));print(json.dumps(q))
