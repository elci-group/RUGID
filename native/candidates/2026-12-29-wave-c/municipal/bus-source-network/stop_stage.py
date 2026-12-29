"""Project physical placement candidates into the proven Hackney source coordinate frame.
No terrain/shelter selection or native actor integration."""
from pathlib import Path
import os
import json,csv,hashlib
import playback
P=Path(__file__).resolve().parent;D=P/'data'
S=Path(os.environ.get('TEEF_HACKNEY_SCENE_META','/tmp/hackney-site-verify/.sites-checkout/dist/assets/meta.json'))
E0,N0=536576,186112
raw=S.read_bytes(); meta=json.loads(raw)
# Exact scene metadata owns the boundary in the native local metre frame.
polygon=meta['boundary']
assert all(len(p)==2 for p in polygon)
# Road roles and identity are separate from actual bay/kerb evidence.
def inside(x,y):
 parity=False
 for a,b in zip(polygon,polygon[1:]+polygon[:1]):
  if (a[1]>y)!=(b[1]>y):
   xi=(b[0]-a[0])*(y-a[1])/(b[1]-a[1])+a[0]
   if x<xi:parity=not parity
 return parity
out=D/'hackney-stop-anchors.csv';rows=0;rows_hackney_source=0
ss={p['id']:p for p in playback.nd(D/'stops.ndjson.gz')}
with out.open('w',newline='') as f:
 w=csv.writer(f);w.writerow(['atco','name','easting_m','northing_m','native_x_m','native_z_m','native_y','heading_source','candidate_status'])
 for p in playback.nd(D/'placements.ndjson.gz'):
  E,N=p['point_xy'];x,z=E-E0,N0-N
  if not inside(x,z):continue
  rows+=1
  if any(ss[k]['borough']=='HAC' for k in p['ibs_matches']): rows_hackney_source+=1
  w.writerow([p['atco'],p['name'],E,N,x,z,'',p['bearing'],'POINT_ONLY__HEIGHT_KERB_AND_SHELTER_NOT_APPLIED'])
proof={'meta_sha256':hashlib.sha256(raw).hexdigest(),'scene_boundary_vertices':len(polygon),'origin_bng':[E0,N0],
 'project_x':'Easting-536576','project_z':'186112-Northing','candidate_points_inside_scene_boundary':rows,
 'candidate_points_inside_with_at_least_one_ibus_HAC_alias':rows_hackney_source,
 'full_title_airborne_unchecked':True,'vertically_positioned_or_shelter_installed':0}
(D/'hackney-stop-anchors-receipt.json').write_text(json.dumps(proof,indent=2));print(json.dumps(proof,indent=2))
