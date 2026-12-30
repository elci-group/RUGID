from pathlib import Path
import subprocess,os,hashlib,json
r=Path(__file__).resolve().parents[1];out={}
for name,p in [('Sprinter','/tmp/car1000-wave07-agent/native'),('CitroenC3','/tmp/car1000-wave03-stock/native')]:
 env=os.environ|{'T2_COMPARE_BYTES':'1','TEEF_TEXMAT':'1','TEEF_TEXMAT_BANK':str(r/'dep/scene/scene/fullstack-bank.bin'),'TEEF_VEHICLE_PAINT_MASKS':p}
 procs=[subprocess.Popen([str(r/'native'/('regression-'+side)),name],cwd=p,env=env,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL) for side in ('before','after')]
 h=hashlib.sha256();n=0
 while True:
  a,b=[pr.stdout.read(65536) for pr in procs];assert a==b,(name,n);h.update(a);n+=len(a)
  if not a:break
 assert [pr.wait() for pr in procs]==[0,0] and n>6*1280*720*8
 out[name]={'matched_bytes':n,'matches':True,'six_frames':True,'sha256':h.hexdigest(),'stream':'raw RGBA32, float32 opaque depth, submitted triangle camera-space positions, and original stdout header'}
(r/'QA/previous-byte-regression.json').write_text(json.dumps(out,indent=2));print(out)
