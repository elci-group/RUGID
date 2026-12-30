#!/usr/bin/env python3
from pathlib import Path
import hashlib,difflib
P=Path(__file__).parent
old=Path('/tmp/hackney-luminar-p0-stage/dist/game.js').read_text()
assert hashlib.sha256(old.encode()).hexdigest()=='c63b8498bd6859f5f2f33158c8ab7d906d4f83eed3ce483a8823029f3844614f'
new=old
def replace(a,b):
 global new
 assert new.count(a)==1,a
 new=new.replace(a,b,1)
new="import {admit as admitPedGraph,Pilot as PedPilot,digest as pedDigest,ACTOR_SHA as PED_ACTOR_SHA} from './pedgraph.mjs';\nlet pedFixture=null,pedDonor=null;const pedEnabled=new URLSearchParams(location.search).get('pedGraph')==='1';\n"+new
replace('function updateActorsLegacy(dt){let vis=0;', 'function updateActorsLegacy(dt){if(pedFixture){const a=collectActors(dt);uploadPrimary(a.records);return a.vis}let vis=0;')
replace('function collectActors(dt,advance=true){let records=[],vis=0;', 'function collectActors(dt,advance=true){let records=[],vis=0;if(pedFixture){if(advance)pedFixture.advanceSeconds(dt);for(const q of pedFixture.query(p,290)){const primary=Math.hypot(q.pose[0]-p[0],q.pose[2]-p[2])<=105;records.push({m:pedDonor,id:q.id,pose:toPose(q.pose),primary,moving:q.moving});if(primary)vis++}}')
replace('wb=null;await loadMaterials();','if(pedEnabled){const res=await fetch("route-proof.json");if(!res.ok)throw Error("Owned pavement proof unavailable");pedFixture=new PedPilot(await admitPedGraph(await res.arrayBuffer(),wb));}wb=null;await loadMaterials();')
replace('let m=mesh(mb,true);Object.assign(m,a);actorMeshes.push(m)','let m=mesh(mb,true);Object.assign(m,a);actorMeshes.push(m);if(pedFixture&&a.name==="Human-06"){if(await pedDigest(mb)!==PED_ACTOR_SHA)throw Error("Owned pavement actor source mismatch");pedDonor=m}')
replace('distribute();prepareMap();','distribute();if(pedFixture){if(!pedDonor)throw Error("Owned pavement actor unavailable");for(let m of actorMeshes)if(m.kind==="human")m.actors.length=0;window.__counts.human=pedFixture.identities.length;$("npc").textContent=String(window.__counts.human);window.__pedFixture={state:()=>pedFixture.state(),query:(cam,r)=>pedFixture.query(cam,r),scope:"five source-owned static-pose route pilots; not whole population, gait or collision qualified"};}prepareMap();')
(P/'game-preview.mjs').write_text(new)
(P/'browser-entrypoint.patch').write_text(''.join(difflib.unified_diff(old.splitlines(True),new.splitlines(True),fromfile='game.js',tofile='game.js')))
print('old',hashlib.sha256(old.encode()).hexdigest(),'candidate',hashlib.sha256(new.encode()).hexdigest())
