"""Produce a deterministic source/asset handoff without duplicating the title's unrelated dependencies."""
from pathlib import Path
import hashlib,zipfile
r=Path(__file__).resolve().parents[1]
files=['README.md','NOTICE.md','T2-source.zip','C0271-Transporter-T2-W08.blend']+[str(p.relative_to(r)) for p in (r/'source').glob('*')]+['scripts/'+x for x in ('build.py','parts.py','owners.py','source_check.py','native_cook.py','audit.py','occupancy.py','render.py','guard-test.py','legacy-test.cpp','legacy-test.sh','legacy-bytes.py','review.py','package.py')]+['native/'+x for x in ('TransporterT2.meshz','TransporterT2.paint','dependency-pins.sha256','host-pins.sha256','run.sh')]+[str(p.relative_to(r)) for p in (r/'native/adapter').glob('*')]+['QA/'+x for x in ('archive.json','candidate.json','fresh-reopen.json','native-meta.json','75kg-static.json','native-final.log','ubsan.log','previous-byte-regression.json')]+[str(p.relative_to(r)) for p in (r/'QA').glob('legacy-*.log') if p.stat().st_size]+['proof/'+x for x in ('exterior.jpg','rear.jpg','cabin.jpg','native-1280.png')]
assert 'PASS service brake' in (r/'QA/ubsan.log').read_text() and 'runtime error' not in (r/'QA/ubsan.log').read_text()
files=sorted(set(files));H=lambda b:hashlib.sha256(b).hexdigest()
(r/'SHA256SUMS').write_text(''.join(H((r/x).read_bytes())+'  '+x+'\n' for x in files))
fname='TEEF-C0271-Transporter-T2-Wave08-HOLD.zip'
with zipfile.ZipFile(r/fname,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:
 for k in files+['SHA256SUMS']:
  i=zipfile.ZipInfo(k,(2026,12,30,0,0,0));i.compress_type=zipfile.ZIP_DEFLATED;i.external_attr=(0o100755 if k.endswith('.sh') else 0o100644)<<16;z.writestr(i,(r/k).read_bytes(),compresslevel=9)
with zipfile.ZipFile(r/fname) as z:
 assert z.testzip() is None
 for line in z.read('SHA256SUMS').decode().splitlines():
  sha,n=line.split('  ',1);assert H(z.read(n))==sha
print(fname,(r/fname).stat().st_size,H((r/fname).read_bytes()),len(files)+1)
