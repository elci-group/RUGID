from pathlib import Path
import json,gzip,zipfile,collections,hashlib,math,csv,sys
from decimal import Decimal
from xml.etree import ElementTree as ET
D=Path(sys.argv[1] if len(sys.argv)>1 else '../root').resolve();A=D/'data'
def rows(n):
 with gzip.open(A/n,'rt',encoding='utf8') as f:
  for ln in f:yield json.loads(ln)
H=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
# independently compare every original geometry tuple, not simply row count
mapped={(r['line'],r['run'],r['direction']):r for r in rows('run-geometry.ndjson.gz')}
assert len(mapped)==1641
total=0;found=set();lines=set()
with zipfile.ZipFile(D/'Route_Geometry_20261223.zip') as z:
 assert z.testzip() is None
 for name in z.namelist():
  root=ET.fromstring(z.read(name));assert root.findtext('Base_Version')=='20261223'
  groups=collections.defaultdict(list)
  for v in root.findall('Route_Geometry'):
   key=(v.attrib['aContract_Line_No'],int(v.attrib['aLBSL_Run_No']),int(v.findtext('Direction')));lines.add(key[0])
   p=[int(v.findtext('Location_Easting')),int(v.findtext('Location_Northing')),int(Decimal(v.findtext('Location_Longitude'))*10**6),int(Decimal(v.findtext('Location_Latitude'))*10**6)]
   groups[key].append((int(v.attrib['aSequence_No']),p))
  for key,g in groups.items():
   assert key not in found;found.add(key);g.sort();r=mapped[key]
   assert [x[0] for x in g]==r['source_seq'] and [x[1] for x in g]==r['points_bng_wgs84_u6'];total+=len(g)
assert found==set(mapped) and len(lines)==764 and total==412514
# Compare all raw stop point attributes required for source linkage
sr={r['id']:r for r in rows('stops.ndjson.gz')};assert len(sr)==27448
with zipfile.ZipFile(D/'Stop_Point_20261223.zip') as z:
 root=ET.fromstring(z.read(z.namelist()[0])); assert root.findtext('Base_Version')=='20261223'
 for s in root.findall('Stop_Point'):
  q=sr[int(s.attrib['aStop_Point_Idx'])]
  i=lambda k:int(s.findtext(k)) if s.findtext(k) else None
  assert q['atco']==(s.findtext('NaPTAN_Code') or None) and q['xy']==[i('Location_Easting'),i('Location_Northing')]
  assert q['name']==(s.findtext('Stop_Name') or None);assert q['heading']==i('Heading')
# Source patterns partition exactly into accepted and held; stop sequence and offsets bound.
pt={r['id']:r for r in rows('patterns.ndjson.gz')};passenger={k for k,r in pt.items() if r['type']==1}
accepted={};uniqueRuns=set();maxOff=0;calls=0
for j in rows('shape-joins.ndjson.gz'):
 k=j['pattern_id'];assert k not in accepted and k in passenger;accepted[k]=j
 p=pt[k];r=mapped[(j['line'],j['run'],j['direction'])];uniqueRuns.add((j['line'],j['run'],j['direction']))
 assert p['direction']==j['direction'] and p['line']==j['line'] and all(v[2] in sr for v in p['calls'])
 assert len(j['stop_s_mm'])==len(j['offset_mm'])==len(p['calls']) and all(a<=b for a,b in zip(j['stop_s_mm'],j['stop_s_mm'][1:]))
 assert all(0<=a<=j['run_length_mm'] for a in j['stop_s_mm']) and max(j['offset_mm'])<=23000
 maxOff=max(maxOff,max(j['offset_mm']));calls+=len(p['calls'])
held={r[0]:r for r in rows('shape-holds.ndjson.gz')};assert set(held).isdisjoint(accepted) and set(held)|set(accepted)==passenger
# Cross-check every staged placement alias from two independent published snapshots.
placements={};naptan={q['ATCOCode']:q for q in csv.DictReader(open('/tmp/municipal/bus-stops.csv',encoding='utf8')) if q['StopType']=='BCT' and q['Status']=='active' and q['BusStopType']=='MKD'}
distMax=0;alias=0
for p in rows('placements.ndjson.gz'):
 k=p['atco'];assert k not in placements and k in naptan;placements[k]=p
 ref=naptan[k];assert p['point_xy']==[int(ref['Easting']),int(ref['Northing'])]
 for key in p['ibs_matches']:
  q=sr[key];assert q['atco']==k and all(a is not None for a in q['xy'])
  d=math.hypot(q['xy'][0]-p['point_xy'][0],q['xy'][1]-p['point_xy'][1]);assert d<=12
  distMax=max(distMax,d);alias+=1
assert len(placements)==15631 and alias==17894
rec={'route_raw_exact_original_points':total,'route_raw_exact_series':len(found),'contract_lines':len(lines),'stop_raw_exact_atco_bng_name_heading':len(sr),'productive_patterns':len(passenger),'pattern_admitted':len(accepted),'pattern_held':len(held),'distinct_runs_with_admitted_pattern':len(uniqueRuns),'admitted_calls':calls,'max_admitted_offset_mm':maxOff,'cross_snapshot_placeable_points':len(placements),'cross_snapshot_placeable_aliases':alias,'max_cross_snapshot_offset_m':distMax,'source_geometry_sha256':H(D/'Route_Geometry_20261223.zip'),'source_stop_sha256':H(D/'Stop_Point_20261223.zip'),'naptan_input_sha256':H(Path('/tmp/municipal/bus-stops.csv')),'scope':'Independent parent data QA: decoded raw route tuples, stop IDs/British National Grid/name/heading, exact pattern partition, monotonic offsets, cross-snapshot active stop point match. Not a survey, service prediction or lane-edge verification.'}
Path('parent-network-qa.json').write_text(json.dumps(rec,indent=2))
print(json.dumps(rec,indent=2))
