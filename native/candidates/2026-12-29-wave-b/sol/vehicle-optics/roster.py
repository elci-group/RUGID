"""Build/read the reversible SOL candidate admission roster. Never deletes source or modifies existing runtime."""
import json,csv,hashlib,re,sys,os
from pathlib import Path
from collections import Counter
D=Path(__file__).resolve().parent
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def build():
 A=Path('/tmp/sol-vehicle-audit')
 base=list(csv.DictReader(open(A/'vehicles.csv'))); assert len(base)==36
 native=json.loads((A/'native-payload-census.json').read_text());v=native['VFLEET1'];tr=native['transit_TRI_exact_source_hashes'];r=[]
 strict_exclude={
 'Bus':'Source metadata proves source oversized: no single scale fits tested 22/25-seat Fuso dimensions; optical correction does not fix body geometry.',
 'Van':'Generic procedural VEH-081, 48 box-lens faces incorrectly body paint; 24 of 72 native cabin-role faces are mirror glass; no independently mapped lamps or accurate cabin shell. Retain only archived source.',
 'ElitePlus-18t-StHelier-OL10N-Beta2':'Comparator intentionally opaque cabin per source README; violates latest vehicle-glass requirement; does not prove Hackney fleet asset.'
 }
 hold={
 'BMW':'Repaired exact 45 front lens faces, but ZERO native cabin faces after correction and no role86 emission; source generic material slots around cabin/rear require explicit recovery.',
 'Micra':'Fresh exact source only six material slots; M_NIssanDetails generic includes both ends, native role86 absent. Need distinguish lamps and cabin glass; not proof model lacks geometry.',
 'Mustang':'Confirmed 74 cabin faces occupy actual cabin; 412 optic atlas and 508 lamp colour faces share role86. Need validate dielectric/emitter pairing before reassignment.',
 'Moto':'Historical native vs civic source identity unresolved.',
 'CityBike':'Historical native vs civic source identity unresolved.',
 'Sprinter':'Native payload/master lineage unresolved.',
 'Golf-IV-R32':'Historic receipt but exact native/master data not reopened.',
 'Firetruck':'Source native role authoring incomplete paired panes/lamp registration. Service-path adapter qualification pending.',
 'Ambulance':'Source native role authoring incomplete paired panes/lamp registration. Service-path adapter qualification pending.',
 'Polo':'Custom variant isolated paint proof; paired glazing native proof missing.',
 'F1-1987':'Distinct racing candidate only; keep research asset, not municipal/road pool.',
 'F1-2022':'Distinct racing candidate only; keep research asset, not municipal/road pool.',
 'F1-2026':'Distinct racing candidate only; keep research asset, not municipal/road pool.'
 }
 fixes={'Patrol','Tesla'};source_sidecar=sha(D/'sol-lens-owners.hpp')
 for x in base:
  a=x['asset_id']; key='Truck'if a=='RCV-chassis-split'else a;pins=[v[key]['sha256']]if key in v else []
  if a=='MINI':pins=[sha('/tmp/picc-cycle/mini.triz')]
  if a in tr:pins=[tr[a]['sha256']]
  if a=='Thames-gondola':pins=[tr[k]['sha256']for k in ('IFS-baseline','London2026')]
  if a in strict_exclude:disp='QUARANTINE';why=strict_exclude[a]
  elif a in hold:disp='HOLD_SOURCE';why=hold[a]
  elif a in fixes:disp='KEEP_REPAIRED_ISOLATED';why='Exact source lens role surgery verified native A/B; no calibrated full-title release.'
  else:disp='KEEP_QUALIFICATION';why='Source-backed qualification candidate only; '+x['remediation']
  assert (not disp.startswith('KEEP'))or pins
  r.append(dict(asset_id=a,asset_class=x['class'],candidate_disposition=disp,isolated_candidate_allowed=disp.startswith('KEEP'),production_allowed=False,required_payload_sha256=pins,required_sidecar_sha256=source_sidecar if a in fixes else None,reason=why,restoration='Reassess source-owned role/geometry/material and native full-title acceptance; update versioned roster only after verified proof. No original source deleted.'))
 roster=dict(schema=1,policy='Default deny unknown or absent hashes; separate isolated qualification from production; exclude only current candidate selection, not prior installed game assets.',generic_legacy=dict(pattern='TEEFCAR1-0001..1000',count=1000,disposition='QUARANTINE_METADATA_ONLY',reason='Historical legacy SOLID zero-UV renderer and payload unavailable. Cannot validate exact per-asset geometry or material. Retained metadata separate, no new spawn of unknown asset.'),explicit_aliases={'Truck':'RCV-chassis-split'},rows=r)
 (D/'roster.json').write_text(json.dumps(roster,indent=2)+'\n')
 with (D/'roster.csv').open('w') as f:
  w=csv.writer(f);w.writerow(['asset_id','candidate_disposition','isolated_candidate_allowed','production_allowed','required_payload_sha256','required_sidecar_sha256','reason','restoration'])
  for x in r:w.writerow([x['asset_id'],x['candidate_disposition'],x['isolated_candidate_allowed'],False,';'.join(x['required_payload_sha256']),x['required_sidecar_sha256']or'',x['reason'],x['restoration']])
 return roster
def classify(r,asset,pin=None,sidecar=None,lane='isolated',repair_enabled=True,glass_enabled=True):
 a=r['explicit_aliases'].get(asset,asset)
 q=next((x for x in r['rows'] if x['asset_id']==a),None)
 if not q:
  m=re.fullmatch(r'TEEFCAR1-(\d{4})',a)
  return False,'QUARANTINE_METADATA_ONLY'if m and 1<=int(m[1])<=1000 else 'UNKNOWN_DENY'
 if lane!='isolated':return False,'PRODUCTION_HOLD'
 if not glass_enabled:return False,'LEGACY_GLASS_OPTOUT_NOT_CANDIDATE'
 if not q['isolated_candidate_allowed']:return False,q['candidate_disposition']
 if pin not in q['required_payload_sha256']:return False,'WRONG_OR_MISSING_SOURCE_PIN'
 if q['required_sidecar_sha256'] and (not repair_enabled or sidecar!=q['required_sidecar_sha256']):return False,'UNREPAIRED_OR_WRONG_SIDECAR'
 return True,q['candidate_disposition']
def test(r):
 n=0
 for i in range(1,1001):assert classify(r,f'TEEFCAR1-{i:04d}')[1]=='QUARANTINE_METADATA_ONLY';n+=1
 for a in ['TEEFCAR1-0000','TEEFCAR1-1001','unknown','patrol','../Bus','']:assert classify(r,a)==(False,'UNKNOWN_DENY');n+=1
 for x in r['rows']:
  a=x['asset_id'];p=x['required_payload_sha256'];fp=p[0]if p else None;s=x['required_sidecar_sha256'];expected=x['isolated_candidate_allowed']
  assert classify(r,a,fp,s)[0]==expected;n+=1
  assert not classify(r,a,fp,s,'production')[0];n+=1
  assert not classify(r,a,'0'*64,s)[0];n+=1
  assert not classify(r,a,None,s)[0];n+=1
  assert not classify(r,a,fp,s,glass_enabled=False)[0];n+=1
  if s:
   assert not classify(r,a,fp,None)[0];n+=1
   assert not classify(r,a,fp,s,repair_enabled=False)[0];n+=1
 assert classify(r,'Truck',next(x['required_payload_sha256'][0]for x in r['rows']if x['asset_id']=='RCV-chassis-split'))[0];n+=1
 print('PASS',n,'fail closed checks, statuses',dict(Counter(x['candidate_disposition']for x in r['rows'])),'production admitted 0; generic denied 1000')
if __name__=='__main__':
 if len(sys.argv)==1 or sys.argv[1]=='build':
  r=build();test(r)
 elif sys.argv[1]=='test':test(json.loads((D/'roster.json').read_text()))
 elif sys.argv[1]=='admit':
  # Compute actual SHA of local payload and actual candidate role sidecar; do not accept caller's digest assertion.
  r=json.loads((D/'roster.json').read_text());a=sys.argv[2];p=sha(sys.argv[3]);s=sha(sys.argv[4])if len(sys.argv)>4 else None
  ok,why=classify(r,a,p,s,repair_enabled=os.getenv('TEEF_LAMP_LENS_REPAIR')!='0',glass_enabled=os.getenv('TEEF_VEHICLE_GLASS')!='0');print(ok,why);sys.exit(0 if ok else 2)
