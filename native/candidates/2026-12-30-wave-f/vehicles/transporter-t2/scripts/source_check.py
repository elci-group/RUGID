"""Pin complete source, check archive entries, optional safe extraction."""
from pathlib import Path
import hashlib,zipfile,json,sys
r=Path(__file__).resolve().parents[1];file=r/'T2-source.zip'
H=lambda b:hashlib.sha256(b).hexdigest()
record=json.loads((r/'source/record.json').read_text());a=record['files'][0]
assert record['license']=='CC-BY-4.0' and record['id']=='carla.vehicle.volkswagen.t2' and H(file.read_bytes())==a['sha256']=='b4b7e05ab470f0b75bb04b00a3eb357a473b58c1636c4d4ac008c2b1b07e721b'
with zipfile.ZipFile(file) as z:
 assert z.testzip() is None and sorted(z.namelist())==sorted(e['member'] for e in a['extract'])
 out={}
 for e in z.infolist():
  p=Path(e.filename);assert '..' not in p.parts and not p.is_absolute() and not e.is_dir()
  b=z.read(e);out[e.filename]={'size':len(b),'sha256':H(b)}
  if '--extract' in sys.argv:
   dest=r/'work'/p;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(b)
(r/'QA/archive.json').write_text(json.dumps({'archive_sha256':a['sha256'],'members':out},indent=2))
print('PASS pinned archive and',len(out),'members.')
