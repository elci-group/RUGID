import os,sys,subprocess,pathlib,hashlib,zlib,struct,json,re,tempfile
P=pathlib.Path(sys.argv[1]).resolve(); D=pathlib.Path(__file__).resolve().parent
env=os.environ|{'TEEF_TEXMAT':'1','TEEF_TEXMAT_BANK':str(P/'dep/scene/scene/fullstack-bank.bin'),'TEEF_VEHICLE_PAINT_MASKS':str(D)}
digest=lambda b:hashlib.sha256(b).hexdigest()
orig=subprocess.check_output([str(D/'original'),'missing','no','raw'],cwd=D,env=env)
off=subprocess.check_output([str(D/'candidate'),'missing','no','raw'],cwd=D,env=env)
assert orig==off
prologue,orig=orig.split(b"\n",1);assert prologue.startswith(b"TEEF TexMat v1: on") and len(orig)==3*1280*720*8
raw={'bytes':len(orig),'sha256':digest(orig),'views':[digest(orig[i*1280*720*8:(i+1)*1280*720*8]) for i in range(3)]}
def run(path,expect='no',en=env,fd=()):
 r=subprocess.run([str(D/'candidate'),str(path),expect,'no'],env=en,cwd=D,stdout=subprocess.PIPE,stderr=subprocess.PIPE,pass_fds=fd,check=True)
 return r.stdout.decode()
data=(D/'Sprinter-tyre-texmat.bin').read_bytes(); ref=run(D/'Sprinter-tyre-texmat.bin','yes')
assert ref==(D/'native.log').read_text()
checks={}
def held(name,data):
 fd=os.memfd_create(name);os.write(fd,data);os.lseek(fd,0,0)
 try:x=run('/proc/self/fd/'+str(fd),'no',fd=(fd,))
 finally:os.close(fd)
 assert not re.search(' changed=[1-9]| tagged=[1-9]| writes=[1-9]',x)
 checks[name]=digest(x.encode())
checks['missing']=digest(run(D/'does-not-exist').encode())
cor=bytearray(data);cor[-100]^=1;held('corrupt_payload',cor)
struct.pack_into('<I',cor,24,zlib.crc32(cor[32:]));held('rechecksummed_wrong_page',cor)
bad=bytearray(data);bad[28]^=1;held('wrong_mesh_header',bad)
held('truncated',data[:-1]);held('trailing',data+b'\0')
fd=os.memfd_create('bank');os.write(fd,b'bad');os.lseek(fd,0,0)
try:x=run(D/'Sprinter-tyre-texmat.bin','yes',en=env|{'TEEF_TEXMAT_BANK':'/proc/self/fd/'+str(fd)},fd=(fd,))
finally:os.close(fd)
assert not re.search(' changed=[1-9]| tagged=[1-9]| writes=[1-9]',x);checks['invalid_bank']=digest(x.encode())
# Existing native exact donor gate must reject even a correctly rechecksummed changed record.
mesh=(P/'native/Sprinter.meshz').read_bytes(); dat=bytearray(zlib.decompress(mesh[20:]));dat[8]^=1;badmesh=mesh[:16]+struct.pack('<I',zlib.crc32(dat))+zlib.compress(dat,9)
fd=os.memfd_create('wrongmesh');os.write(fd,badmesh);os.lseek(fd,0,0)
try:
 with tempfile.TemporaryDirectory(dir=D) as tmp:
  pathlib.Path(tmp,'Sprinter.meshz').symlink_to('/proc/self/fd/'+str(fd))
  q=subprocess.run([str(D/'candidate'),str(D/'Sprinter-tyre-texmat.bin'),'yes','no'],cwd=tmp,env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,pass_fds=(fd,))
  assert q.returncode!=0 and b'FleetMesh::load' in q.stderr
  checks['rechecksummed_wrong_donor']='rejected'
finally:os.close(fd)
out={'original_vs_candidate_disabled_raw_exact':raw,'sidecar_and_mesh_guard_checks':checks,'native_replay_exact_stdout':True}
(D/'verification.json').write_text(json.dumps(out,indent=2)+'\n');print(json.dumps(out))
