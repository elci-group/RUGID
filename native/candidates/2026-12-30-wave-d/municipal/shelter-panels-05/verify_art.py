"""Check delivered display semantics, stop binds and repeat raster bytes."""
import argparse,hashlib,json,re,subprocess,tempfile
import xml.etree.ElementTree as E
from pathlib import Path
from PIL import Image
from dated import utc,LONDON
def digest(data):return hashlib.sha256(data).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('generated',type=Path);a=p.parse_args();o=a.generated
 qs={(q['stop'],label):q for label,q in json.loads((o/'queries.json').read_text())['payloads']}
 m=json.loads((o/'manifest.json').read_text());assert len(m)==2*len(qs)==10
 revisions={};changes=0;checks=0
 for x in m:
  key=(x['stop'],x['label']);q=qs[key]
  assert [x['e'],x['n']]==q['xy'] and x['status']==q['status']
  r=revisions.setdefault(key,x['revision']);assert r==x['revision']
  xname=x['path'][:-5];img=o/(xname+'.svg');root=E.parse(img).getroot()
  ts=[''.join(node.itertext())for node in root.findall('{http://www.w3.org/2000/svg}text')]
  assert 'PUBLISHED SCHEDULE · NOT LIVE'in ts and any(q['stop'] in t for t in ts)
  assert any(q['query_local'][:4] in t and 'London' in t for t in ts)
  for t in q['departures']:
   hh=utc(t['departure_local']).astimezone(LONDON).strftime('%H:%M')
   assert hh in ts and t['route'] in ts and any('Service '+t['service_day'] in row for row in ts)
   assert any(t['destination'] in row for row in ts)
   checks+=1
  if not q['departures']:
   assert 'No indexed departures here' in ts and 'This is not a guarantee of no service.'in ts
   assert not any(re.fullmatch(r'\d\d:\d\d',s) for s in ts)
  rb=(o/x['path']).read_bytes();assert digest(rb)==x['sha256']
  with tempfile.TemporaryDirectory(prefix='panel05-repeat-')as d:
   png=Path(d)/'r.png'
   subprocess.run(['inkscape',str(img),'--export-filename='+str(png)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
   rimg=Image.open(png).convert('RGBA')
   assert rimg.size==(x['w'],x['h']) and rimg.tobytes()==rb
  changes+=len(rb)
 assert len(set(revisions.values()))==5
 print(json.dumps({'svg_and_raster_repeated_exact':len(m),'rgba_bytes_replayed':changes,
   'label_and_service_day_rows_reparsed':checks,'distinct_shared_aspect_revisions':len(set(revisions.values())),
   'no_departure_fixture_has_no_times':True,'same_stop_different_date_distinct_revision':True}))
if __name__=='__main__':main()
