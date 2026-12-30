from pathlib import Path
import tempfile,subprocess,os,sys,numpy as np,json,hashlib,re,zlib,struct
from PIL import Image
D=Path(__file__).parent
env=os.environ.copy();env.update(TEEF_TEXMAT='1',TEEF_TEXMAT_BANK=sys.argv[1])
S=D/'source.raw';R=D/'ClubRush.uvrole';B=D/'ClubRush.pages'
sha=lambda b:hashlib.sha256(b).hexdigest()
logs=[]
with tempfile.TemporaryDirectory(prefix='clubrush-test-',dir=D) as tmp:
 T=Path(tmp)
 def run(exe,view,mode,raw=S,role=R,bank=B,e=env):
  out=T/'render'
  args=[str(D/exe),str(raw),str(role),str(bank),str(view),str(mode),str(out)]
  p=subprocess.run(args,env=e,capture_output=True,text=True,check=True);logs.append(f'{exe} {view} {mode} {raw.name} {role.name} {bank.name} {e["TEEF_TEXMAT"]}\n{p.stdout}')
  if mode==4:return p.stdout
  vals=[]
  for suffix in ('.rgb','.dep','.mask'):
   f=out.with_suffix(suffix);vals.append(f.read_bytes() if f.exists() else None);f.unlink(missing_ok=True)
  return (*vals,p.stdout)
 q=[]
 for view in range(3):
  old=run('original/probe',view,0)
  off=run('candidate/probe',view,0)
  on=run('candidate/probe',view,1)
  rep=run('candidate/probe',view,1)
  ub=run('candidate/ubsan',view,1)
  dark=run('original/probe',view,3)
  dark_new=run('candidate/probe',view,3)
  assert 'tri_bytes=152' in old[3] and 'tri_bytes=152' in off[3] and 'tri_bytes=152' in on[3]
  assert old[:2]==off[:2] and on[:2]==rep[:2]==ub[:2] and on[2]==rep[2]==ub[2] and old[1]==on[1] and dark[:2]==dark_new[:2]
  x=np.frombuffer(old[0],np.uint8).reshape(720,1280,3);y=np.frombuffer(on[0],np.uint8).reshape(x.shape)
  mask=np.frombuffer(on[2],np.uint8).reshape(720,1280);changed=(x!=y).any(-1)
  assert not(changed&(mask==0)).any() and changed.sum()>100
  writes={int(a):int(b) for a,b in re.findall(r'role(\d+)=(\d+)',on[3])}
  stock=lambda line:int(re.search(r'stock_role71_writes=(\d+)',line)[1])
  assert stock(on[3])==stock(off[3])==stock(old[3])>0
  assert sum(writes.values())+stock(on[3])==int(re.search(r'samples=(\d+)',on[3])[1])
  q.append(dict(view=view,stock_same_id_writes=stock(on[3]),changed_pixels=int(changed.sum()),visible_role_pixels=int((mask>0).sum()),max_channel_delta=int(np.abs(x.astype(int)-y).max()),outside_role_changes=int((changed&(mask==0)).sum()),by_role={str(r):{'visible':int((mask==r).sum()),'changed':int((changed&(mask==r)).sum()),'writes':writes[r]} for r in range(71,78)},off_rgb_sha=sha(old[0]),on_rgb_sha=sha(on[0]),depth_sha=sha(old[1]),mask_sha=sha(on[2]),dark_rgb_sha=sha(dark[0]),legacy_off_exact=True,depth_exact=True,repeat_exact=True,ubsan_exact=True,luminar_off_exact=True))
  Image.fromarray(x).save(D/f'view{view}-off.jpg',quality=94)
  Image.fromarray(y).save(D/f'view{view}-on.jpg',quality=94)
  m=np.zeros((720,1280,3),np.uint8);m[mask>0]=[77,104,96];m[changed]=[255,181,73]
  Image.fromarray(m).save(D/f'view{view}-mask.png')
 # Stock runtime disabled, active requested: exact prior stock-off render.
 e=env.copy();e['TEEF_TEXMAT']='0'
 assert run('original/probe',0,0,e=e)[:2]==run('candidate/probe',0,1,e=e)[:2]
 # Guard failures; deliberately include valid-length re-signed metadata, which
 # fails fixed provenance pins. All guarded files are our own synthetic mutations.
 guards=[]
 def mutate(path,name,index,sign=False):
  b=bytearray(path.read_bytes());b[index]^=1
  if sign:
   if path==R:
    struct.pack_into('<I',b,28,zlib.crc32(b[40:]));p=b[40:];off=32
   else:
    struct.pack_into('<I',b,24,zlib.crc32(b[32:]));p=b[32:];off=16
   h=14695981039346656037
   for x in p:h=((h^x)*1099511628211)&0xffffffffffffffff
   struct.pack_into('<Q',b,off,h)
  o=T/name;o.write_bytes(b);return o
 def trunc(path,name):
  o=T/name;o.write_bytes(path.read_bytes()[:-1]);return o
 cases=[('raw_mutation',mutate(S,'raw-mut',0),R,B),('role_header',S,mutate(R,'role-header',0),B),('role_payload',S,mutate(R,'role-data',44),B),('role_resigned',S,mutate(R,'role-resigned',40,True),B),('role_short',S,trunc(R,'role-short'),B),('role_missing',S,T/'not-exist',B),('bank_magic',S,R,mutate(B,'bank-header',1)),('bank_payload',S,R,mutate(B,'bank-data',32)),('bank_resigned',S,R,mutate(B,'bank-resigned',32,True)),('bank_short',S,R,trunc(B,'bank-short')),('bank_missing',S,R,T/'not-exist')]
 for name,r,b,p in cases:
  out=run('candidate/probe',0,4,r,b,p);assert 'binding=1 bank=1' not in out
  guards.append({'name':name,'result':out.splitlines()[-1]})
  # Valid original geometry remains legacy-exact for all malformed sidecars.
  if r==S:
   old=run('original/probe',0,0)
   guarded=run('candidate/probe',0,1,r,b,p)
   assert old[:2]==guarded[:2] and guarded[2] is None
   guards[-1]['legacy_fallback_exact']=True
(D/'native-proof.json').write_text(json.dumps({'views':q,'guards':guards,'texmat_optout_exact':True,'tri_record_bytes_original_and_candidate':152,'total_changed':sum(x['changed_pixels'] for x in q),'total_writes':sum(sum(v['writes'] for v in x['by_role'].values()) for x in q)},indent=2))
(D/'native.log').write_text('\n'.join(logs))
