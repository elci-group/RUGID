import json,csv
from pathlib import Path
P=Path(__file__).resolve().parent
p=json.load(open('/tmp/teef-terra-cars/passenger-baselines.json'));c=json.load(open('/tmp/teef-terra-commercial/profiles.json'));b=json.load(open('/tmp/teef-terra-binding/asset-bindings.json'));t=json.load(open(P/'two-wheel-profiles.json'))
slots={'MINI':'C0009','Leon':'C0044','Micra':'C0036','Prius':'C0079','BMW':'C0052','TT':'C0133','Mustang':'C0205','Etron':'C0229','Patrol':'C0810','Beetle':'C0170','Microlino':'SUPP-001','Tesla':'C0064','Polo':'C0006'}
mp={x['slot']:x for x in p['profiles']};mc={x['master']:x for x in c['rows']};mt={x['id']:x for x in t}
out=[]
for r in b['masters']:
 master=Path(r['master']).name;identity=r['identity'];h=r['fresh_inventory_sha256']
 if identity in slots:ref='passenger:'+slots[identity]
 elif master in mc:ref='commercial_transit:'+master
 elif master in mt:ref='two_wheel:'+master
 else:raise ValueError((master,identity))
 state='HOLD; comparator or unqualified geometry'
 if identity=='MINI':state='HOST_NATIVE_CANDIDATE only via pinned native mesh SHA; current Blender variants do not independently certify physical trim'
 out.append(dict(master=master,source_hash=h,identity=identity,profile_ref=ref,admission=state))
for r in c['rows']:
 if r['mode']!='road':out.append(dict(master=r['master'],source_hash=r['master_sha256'],identity=r['name'],profile_ref='commercial_transit:'+r['master'],admission=r['status']))
out.append(dict(master='Golf R32 (prior QA; not freshly reopened)',source_hash=mp['C0002']['blend_sha256'],identity='Golf R32',profile_ref='passenger:C0002',admission='HOLD historical asset QA'))
assert len(out)==38,(len(out),out)
obj={'schema':'terra.catalogue.v1','units':'SI; passenger coordinates forward/right/up rear axle; binding native X forward Y up Z right; Boing lateral positive left; no coordinate inference across types','profiles':{'passenger':p,'commercial_transit':c,'two_wheel':t},'master_associations':out,'native_override':dict(identity='MINI',native_mesh_sha256='0a9dd9b604ad51e4c40f16630a1222c6fcd2b3202612df3372df9eb728d1f60c',loaded_total_kg=1280,curb_kg=1205,driver_kg=75,static_load_N=[3272.331,3476.172,2815.913,2988.096],source_anchor='right source seat cushion bounding component; occupant COM height estimated',runtime_policy='explicit opt-in host test only; default preserves earlier exact trace',old_reference='nominal passenger comparator not runtime override')}
(P/'terra-catalogue.json').write_text(json.dumps(obj,indent=2))
with open(P/'master-profile-associations.csv','w')as f:
 w=csv.DictWriter(f,fieldnames=list(out[0]));w.writeheader();w.writerows(out)
print('PASS',len(p['profiles']),len(c['rows']),len(t),'=34 research profile rows; 38 master associations (31 current road + 6 transit + 1 earlier Golf)')
