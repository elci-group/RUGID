from pathlib import Path
import hashlib,zipfile
r=Path(__file__).resolve().parents[1];out=r/'TEEF-C0389-Jeep-Wrangler-Wave05-HOLD.zip'
files=set()
for g in ['*.blend','*.jpg','README.md','NOTICE.md','source/*','scripts/*.py','native/*.py','native/*.cpp','native/*.sh','native/*.optz','native/*.meshz','native/*.paint','native/*.sha256','QA/*.json','QA/*.txt','QA/native-glass.log','QA/native-legacy-axis.log','QA/optic-native.log','QA/axis-source.log','QA/optic-gate.log','QA/source-gate.log','proof/*.png']:
 files.update(p for p in r.glob(g) if p.is_file() and p.name!='custom_prepare.py')
files=sorted(files);(r/'SHA256SUMS').write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest()+'  '+p.relative_to(r).as_posix()+'\n' for p in files))
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=7) as z:
 for p in files+[r/'SHA256SUMS']:z.write(p,p.relative_to(r))
with zipfile.ZipFile(out) as z:
 assert z.testzip() is None
 for row in z.read('SHA256SUMS').decode().splitlines():
  sha,path=row.split('  ',1);assert hashlib.sha256(z.read(path)).hexdigest()==sha
print('verified members',len(files)+1,'ZIP',out.stat().st_size,hashlib.sha256(out.read_bytes()).hexdigest())
