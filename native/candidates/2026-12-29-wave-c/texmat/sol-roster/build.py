#!/usr/bin/env python3
"""Produce two alternative, exact-base source patches; do not mutate the recovered inputs."""
from pathlib import Path
import json, gzip, hashlib, difflib, sys
D=Path(__file__).resolve().parent
V=Path(sys.argv[1] if len(sys.argv)>1 else 'source/deployed/dist')
P=Path(sys.argv[2] if len(sys.argv)>2 else 'source/p0/dist')
H=lambda x: hashlib.sha256(x).hexdigest()
audit=json.loads((D/'evidence/source-audit.json').read_bytes())
assert audit['site_commit']=='ade61e58337753ee64cee575e8be8511cc8e83da' and audit['geometry_rgb_roles_exact']
actors=[x for x in json.loads((V/'assets/meta.json').read_bytes())['actors'] if x['kind']=='vehicle']
classes={'BMW':'passenger-car','Prius':'passenger-car','Leon':'passenger-car','Etron':'passenger-car','Micra':'passenger-car','Tesla':'passenger-car','LimeGen4':'bicycle','LimeScooter':'scooter','CityBike':'bicycle'}
disposition={'BMW':'HOLD_SOURCE','Prius':'KEEP','Leon':'KEEP','Etron':'KEEP','Micra':'HOLD_SOURCE','Tesla':'HOLD_OPTICS_NOT_APPLIED','LimeGen4':'KEEP','LimeScooter':'KEEP','CityBike':'HOLD_SOURCE'}
auth={r['name']:r for r in audit['rows']}
assert len(actors)==len(auth)==len(classes)==9
pins=[]
for a in actors:
    name=a['name'];r=auth[name];raw=gzip.decompress((V/'assets'/a['file']).read_bytes())
    assert H(raw)==r['web_payload_sha'] and len(raw)==48*a['triangles']==48*r['web'] and a['source']==r['source']
    assert a['twoWheel']==(classes[name]!='passenger-car')
    assert r['roster_disposition']==({'KEEP':'KEEP_QUALIFICATION','HOLD_OPTICS_NOT_APPLIED':'KEEP_REPAIRED_ISOLATED','HOLD_SOURCE':'HOLD_SOURCE'}[disposition[name]])
    pins.append({**{k:a[k] for k in ('name','file','source','triangles','twoWheel','headingOffset','extent','sourceRoleRange')},'sourceClass':classes[name],'policy':disposition[name],'rawSha256':H(raw)})
module=(D/'policy-template.js').read_text().replace('__PINNED_VEHICLES__',json.dumps(pins,separators=(',',':')))
(D/'sol-vehicle-intake.js').write_text(module)
def sub(src,old,new):
    assert src.count(old)==1,(old,src.count(old))
    return src.replace(old,new,1)
def patch(src):
    src="import {makeSolVehicleIntake} from './sol-vehicle-intake.js';\nconst solVehicleGate=new URLSearchParams(window.location.search).getAll('vehiclePolicy').join(',')==='sol-v3'?makeSolVehicleIntake():null;\n"+src
    src=sub(src,"vehicle=actorMeshes.filter(a=>a.kind==='vehicle'&&!a.twoWheel),cycles=actorMeshes.filter(a=>a.kind==='vehicle'&&a.twoWheel)", "vehicle=solVehicleGate?solVehicleGate.slots(false):actorMeshes.filter(a=>a.kind==='vehicle'&&!a.twoWheel),cycles=solVehicleGate?solVehicleGate.slots(true):actorMeshes.filter(a=>a.kind==='vehicle'&&a.twoWheel)")
    src=sub(src,"if(k==='vehicle')a.dir=side<0?-1:1;m.actors.push(a);counts[k]++","if(k==='vehicle'){a.dir=side<0?-1:1;if(solVehicleGate){m=solVehicleGate.placement(m,idx);if(!m)continue}}m.actors.push(a);counts[k]++")
    src=sub(src,"for(let a of meta.actors||[]){if(a.kind==='flora_low'&&a.aquatic)continue;try{let mb=await unpack('assets/'+a.file);let m=mesh(mb,true);Object.assign(m,a);actorMeshes.push(m)}catch(e){console.warn('Excluded actor source',a.file,e)}}distribute();","const inputActors=meta.actors||[];if(solVehicleGate)solVehicleGate.prepare(inputActors);for(let a of inputActors){if(a.kind==='flora_low'&&a.aquatic)continue;const donor=solVehicleGate?solVehicleGate.candidate(a):a;if(!donor)continue;try{let mb=await unpack('assets/'+donor.file);if(solVehicleGate&&donor.kind==='vehicle')await solVehicleGate.verify(a,mb);let m=mesh(mb,true);Object.assign(m,donor);actorMeshes.push(m);solVehicleGate?.loaded(a,m)}catch(e){solVehicleGate?.failed(a,e);console.warn('Excluded actor source',donor.file,e)}}distribute();if(solVehicleGate)window.__solVehicleRoster=solVehicleGate.report();")
    src=sub(src,"list.append(actorSummary);","list.append(actorSummary);if(solVehicleGate){const vr=window.__solVehicleRoster,rs=vr.populations;let proof=document.createElement('p');proof.textContent='SOL candidate gate: '+vr.donors.filter(x=>x.status==='KEEP').length+' admitted donor types; '+rs.unchanged+' unchanged slots, '+rs.reassigned+' same-class donor substitutions, '+rs.omitted+' omitted slots. Browser optics and production qualification not claimed.';list.append(proof)}")
    return src
bases=[('deployed',V,'8634af251b9639e7855d2d0b6531152175728182dc3ce9b803e12fea14390837'),('p0-stage',P,'c63b8498bd6859f5f2f33158c8ab7d906d4f83eed3ce483a8823029f3844614f')]
results={}
def unified(s,t,file):
    return ''.join(difflib.unified_diff(s.splitlines(keepends=True),t.splitlines(keepends=True),fromfile='a/'+file,tofile='b/'+file,n=2))
for key,asset_root,h in bases:
    src=(asset_root/'game.js').read_text();assert H(src.encode())==h
    dst=patch(src)
    (D/f'game-{key}.js').write_text(dst)
    newmod=unified('',module,'dist/sol-vehicle-intake.js').replace('--- a/dist/sol-vehicle-intake.js','--- /dev/null',1)
    (D/'patches'/f'SOL-roster-{key}.patch').write_text(unified(src,dst,'dist/game.js')+newmod)
    results[key]={'inputGameSha256':h,'outputGameSha256':H(dst.encode()),'patchSha256':H((D/'patches'/f'SOL-roster-{key}.patch').read_bytes())}
results['moduleSha256']=H(module.encode())
results['auditSha256']=H((D/'evidence/source-audit.json').read_bytes())
results['candidateClassCounts']={c:sum(1 for r in pins if r['sourceClass']==c and r['policy']=='KEEP') for c in set(classes.values())}
(D/'evidence/patch-receipt.json').write_text(json.dumps(results,sort_keys=True,indent=2)+'\n')
(D/'evidence/pinned-vehicle-inputs.json').write_text(json.dumps(pins,indent=2)+'\n')
print(json.dumps(results,sort_keys=True,indent=2))
