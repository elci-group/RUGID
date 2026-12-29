from pathlib import Path
import zipfile,hashlib,json,subprocess,re
P=Path(__file__).resolve().parent;H=Path('/tmp/rugid-dlt-direction-1245/kit/headers')
deps=re.findall(r'\S+\.hpp',subprocess.check_output(['g++','-MM','-I'+str(H),'probe.cpp'],cwd=P,text=True))
assert all(str(H)+'/' in s for s in deps) and len(deps)>20
files={n:(P/n) for n in ['README.md','ElitePlus-18t-OL10N-Beta2.blend','build.py','export_test.py','probe.cpp','run.py','OL10N-rest.tri.gz','audit.json','native-proof.json','ElitePlus-18t-Review.jpg','build.log','audit.log','runner.log']}
files.update({p.name:p for p in P.glob('frame-*.jpg')});files.update({'logs/'+p.name:p for p in P.glob('native-*.log')})
files.update({'native/headers/'+str(Path(fn).relative_to(H)):Path(fn)for fn in deps});files['native/texmat-base.bin']=Path('/tmp/p0-recovery-kit/scene/assets/texmat.bin')
for n in ['axle-reference.py','axle-reference.json','axle-reference.log','README.md']:files['reference/'+n]=Path('/tmp/rcv18-source-2911')/n
hashit=lambda b:hashlib.sha256(b).hexdigest()
A=json.loads(files['audit.json'].read_bytes());N=json.loads(files['native-proof.json'].read_bytes());assert hashit(files['ElitePlus-18t-OL10N-Beta2.blend'].read_bytes())==A['blend_sha256']
import gzip
assert hashit(gzip.decompress(files['OL10N-rest.tri.gz'].read_bytes()))==A['native_streams']['1']['sha256']
p=P/'ElitePlus-18t-OL10N-StHelier-Candidate.zip'
with zipfile.ZipFile(p,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=9)as z:
 for name,src in sorted(files.items()):z.write(src,name)
 z.writestr('SHA256SUMS',''.join(hashit(src.read_bytes())+'  '+name+'\n' for name,src in sorted(files.items())))
with zipfile.ZipFile(p,'r')as z:
 assert z.testzip()is None
 for line in z.read('SHA256SUMS').decode().splitlines():
  h,n=line.split('  ',1);assert hashit(z.read(n))==h
assert 'NATIVE PASS' in (P/'runner.log').read_text() and len(N['poses'])==5
print('Objects',A['mesh_objects'],'groups',A['mesh_groups'])
for n in ['ElitePlus-18t-OL10N-Beta2.blend',p.name,'ElitePlus-18t-Review.jpg']:print(n,len((P/n).read_bytes()),hashit((P/n).read_bytes()))
for k,v in N['poses'].items():print(k, re.search(r'Luminar=1 .*',v['log'])[0])
