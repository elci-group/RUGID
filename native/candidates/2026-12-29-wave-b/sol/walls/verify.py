#!/usr/bin/env python3
import pathlib,sys,hashlib,json,subprocess,tempfile,os,shutil
P=pathlib.Path(__file__).resolve().parent
headers,scene,root=map(lambda s:pathlib.Path(s).resolve(),sys.argv[1:4])
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(headers/'render.hpp')=='fcf4d74a7674ad0be13a14507c3b007e5686d0279190f31dbb1b2fdec42e7edc'
assert sha(scene)=='00e12eefd653af97ea91e4f89cb56fecb1c0999ff5cfb24f3718cd9af7c05cc7'
assert sha(root/'assets/texmat.bin')=='bcbbcb60f45abe4800a6e46a9739dd336a174afd760b37b87f69112c8142a510'
with tempfile.TemporaryDirectory(prefix='sol-wall-verify-') as d:
 d=pathlib.Path(d);new=d/'candidate';old=d/'original';new.mkdir();old.mkdir()
 for x in [new,old]:
  shutil.copyfile(headers/'render.hpp',x/'render.hpp');shutil.copyfile(scene,x/'scene.hpp')
  shutil.copyfile(P/'probe.cpp',x/'probe.cpp')
 for patch in ('scene-wall.patch','render-wall.patch'):
  subprocess.run(['patch','--fuzz=0','-p1','-i',str(P/patch)],cwd=new,check=True)
 def extract(f):
  s=f.read_text();a=s.index('void Frame::buildings(){');b=s.index('void Frame::props(){',a);return s[a:b]
 (new/'buildings-exact.inc').write_text(extract(new/'scene.hpp'))
 (old/'buildings-original.inc').write_text(extract(old/'scene.hpp'))
 assert (new/'render.hpp').read_bytes()==(P/'render.hpp').read_bytes()
 for x,flags in [(old,[]),(new,['-DSOL_CANDIDATE','-DSOL_WALL_PROBE'])]:
  subprocess.run(['g++','-pipe','-O2','-std=c++17','-pthread','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',*flags,'-I'+str(headers),'probe.cpp','-lz','-o','probe'],cwd=x,check=True)
 def run(x,mode,env):
  return subprocess.check_output([str(x/'probe'),str(P/'facade-fixtures.bin'),mode],cwd=root,env=dict(os.environ,**env))
 a=run(old,'raw',{'TEEF_TEXMAT':'1'});b=run(new,'raw',{'TEEF_TEXMAT':'1'});assert a==b
 assert hashlib.sha256(b).hexdigest()==json.load(open(P/'raw-exact.json'))['raw_stdout_sha256']
 print('Independent original-vs-opt-out bytes exact',len(b))
 a=run(new,'check',{'TEEF_TEXMAT':'1'});print(a.decode())
 assert b'nearplane_clipped_T=2 geometry_exact=1' in a and b'outside=0' in a 
 a=run(new,'no-bank',{'TEEF_TEXMAT':'0'});assert b'changed=0 outside=0' in a
 bad=d/'bad.bin';bad.write_bytes(b'not a TexMat bank');a=run(new,'no-bank',{'TEEF_TEXMAT':'1','TEEF_TEXMAT_BANK':str(bad)});assert b'INVALID' in a and b'changed=0 outside=0' in a
 print('Missing and malformed bank proof PASS')
