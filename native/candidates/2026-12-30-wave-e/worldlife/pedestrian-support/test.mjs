import {readFileSync} from 'node:fs';import {gunzipSync} from 'node:zlib';import {webcrypto,createHash} from 'node:crypto';import assert from 'node:assert/strict';import vm from 'node:vm';
import {admit,validShape,Pilot,HZ,WORLD_SHA,ACTOR_SHA,digest} from './pedgraph.mjs';
const base='/tmp/hackney-luminar-p0-stage/dist/';
const raw=gunzipSync(readFileSync(base+'assets/world.bin.gz')),rb=readFileSync(new URL('./route-proof.json',import.meta.url));
const donor=gunzipSync(readFileSync(base+'assets/Human-06.bin.gz'));assert.equal(await digest(donor,webcrypto),ACTOR_SHA);
const routes=await admit(rb,raw,webcrypto),A=new Pilot(routes),B=new Pilot(routes);const TR=100800;const trace=createHash('sha256');
let maxResidual=0,checks=0,exact=0,farEmpty=0,nearSeen=0,turns=0,prevDir=[];
const w=new DataView(raw.buffer,raw.byteOffset,raw.byteLength);
function check(q,pose=q.pose,tol=1e-8){const i=q.owner_triangle;const get=(j,k)=>w.getFloat32(i*48+j*16+k*4,true);const [ax,ay,az,bx,by,bz,cx,cy,cz]=Array.from({length:9},(_,j)=>get(Math.floor(j/3),j%3));
 const den=(bx-ax)*(cz-az)-(bz-az)*(cx-ax),s=((pose[0]-ax)*(cz-az)-(pose[2]-az)*(cx-ax))/den,t=((bx-ax)*(pose[2]-az)-(bz-az)*(pose[0]-ax))/den;
 const y=ay+(by-ay)*s+(cy-ay)*t,err=Math.abs(y-pose[1]);if(tol===1e-8){assert.ok(Math.min(s,t,1-s-t)>=-1e-8);assert.ok(err<tol);maxResidual=Math.max(maxResidual,err);}else assert.ok(err<tol);checks++;
}
// 28 minutes simulated, all routes complete round trips except 655m route speed/dwell ~1143s which also returns.
// Actual observer queries differ; state must not. Sample complete actual pose support every tick.
let reloads=0;
for(let k=0;k<TR;k++){
 A.advanceTicks(1);B.advanceTicks(1);
 const pa=A.identities.map((_,i)=>A.pose(i)),pb=B.identities.map((_,i)=>B.pose(i));
 for(let i=0;i<pa.length;i++){assert.deepEqual(pa[i],pb[i]);check(pa[i]);exact++;if(prevDir[i]!==undefined&&prevDir[i]!==pa[i].direction)turns++;prevDir[i]=pa[i].direction;}
 const cam=pa[k%pa.length].pose.slice(0,3);
 nearSeen+=A.query(cam,105).some(x=>x.id===pa[k%pa.length].id)?1:0;
 // B spends most ticks far away, observes intermittently and independently resumes from canonical state.
 if(k%100===0){assert.equal(B.query([100000,0,100000],1000).length,0);farEmpty++}
 if(k%5000===0){const p=new Pilot(routes);p.restore(JSON.parse(JSON.stringify(B.state())));assert.deepEqual(p.state(),A.state());assert.deepEqual(p.identities.map((_,i)=>p.pose(i)),pa);reloads++}
 if(k%60===0){trace.update(JSON.stringify(pa));}
}
assert.deepEqual(A.state(),B.state());
// actual browser function text from the optional entrypoint under test. Isolated original
// collectActors + uploadPrimary with a recording GL stub, not a rendered browser frame.
const src=readFileSync(new URL('./game-preview.mjs',import.meta.url),'utf8'),fn=(name,next)=>src.slice(src.indexOf('function '+name+'('),src.indexOf('\nfunction '+next+'('));
const collect=fn('collectActors','uploadPrimary'),upload=fn('uploadPrimary','sourceDepth');let uploads=[];
const m={name:'Human-06',kind:'human',actors:[],ibo:1,active:0};
const ctxt=vm.createContext({pedFixture:new Pilot(routes),pedDonor:m,actorMeshes:[m],p:[0,0,0],toPose:q=>q.map(Math.fround),first:true,gl:{ARRAY_BUFFER:1,DYNAMIC_DRAW:2,bindBuffer(){},bufferData(k,v){uploads.push(Array.from(v))}}});
vm.runInContext(collect+'\n'+upload,ctxt);
let actualRecords=0,uniforms=0,maxFloat32Error=0,sourceTransformChecks=0;const DV=new DataView(donor.buffer,donor.byteOffset,donor.byteLength);
for(let i=0;i<60;i++){
 const p=ctxt.pedFixture.pose(i%routes.length);ctxt.p=p.pose.slice(0,3);
 let rec=vm.runInContext('collectActors(1/60)',ctxt);assert.ok(rec.vis>=1);ctxt.rec=rec;vm.runInContext('uploadPrimary(rec.records)',ctxt);
 for(const q of rec.records){const own=ctxt.pedFixture.identities.findIndex(x=>x.id===q.id);const expected=ctxt.pedFixture.pose(own);assert.equal(q.m,m);assert.deepEqual(Array.from(q.pose),expected.pose.map(Math.fround));check(expected,q.pose,0.0001);actualRecords++;
  maxFloat32Error=Math.max(maxFloat32Error,Math.hypot(...q.pose.slice(0,3).map((v,j)=>v-expected.pose[j])));
  // Original browser actor vertex shader transform of actual H06 donor, not rendered pixels.
  const co=Math.cos(q.pose[3]),si=Math.sin(q.pose[3]);for(let k=0;k<donor.length;k+=16){const x=DV.getFloat32(k,true),y=DV.getFloat32(k+4,true),z=DV.getFloat32(k+8,true);
   const u=q.pose[0]+x*co+z*si,v=q.pose[1]+y,w=q.pose[2]-x*si+z*co;assert.ok([u,v,w].every(Number.isFinite));assert.ok(Math.hypot(u-q.pose[0],w-q.pose[2])<.57&&v-q.pose[1]<1.70);sourceTransformChecks++;}
 }
 assert.equal(m.active,rec.records.filter(x=>x.primary).length);uniforms+=uploads.at(-1).length;
}
const before=ctxt.pedFixture.tick;ctxt.p=[50000,0,50000];assert.equal(vm.runInContext('collectActors(0,false)',ctxt).records.length,0);assert.equal(ctxt.pedFixture.tick,before);vm.runInContext('collectActors(1/60)',ctxt);assert.equal(ctxt.pedFixture.tick,before+1);ctxt.p=ctxt.pedFixture.pose(0).pose.slice(0,3);assert.ok(vm.runInContext('collectActors(0,false)',ctxt).records.some(q=>q.id===ctxt.pedFixture.pose(0).id));
let guard=0;async function reject(fn){try{await fn();assert.fail('not rejected')}catch(e){if(e.message==='not rejected')throw e;guard++;}}
const mutated=Buffer.from(rb);mutated[100]^=1;await reject(()=>admit(mutated,raw,webcrypto));await reject(()=>admit(rb,raw.subarray(0,raw.length-48),webcrypto));
for(let mode=0;mode<5;mode++){let j=JSON.parse(rb);if(mode===0)j.routes[0].points[0][1]+=2;if(mode===1)j.routes[0].owner_triangles[0]=0;if(mode===2)j.routes[0].points[1][0]+=.03;if(mode===3)j.routes[0].id=j.routes[1].id;if(mode===4)j.routes[0].length_m+=10;await reject(()=>validShape(j,raw));}
const snapshot=A.state();await reject(()=>A.restore({...snapshot,tick:-1}));await reject(()=>A.restore({...snapshot,routeDigest:'stale'}));await reject(()=>A.restore({...snapshot,identities:[]}));await reject(()=>A.advanceTicks(-1));assert.deepEqual(A.state(),snapshot);
// Observer proximity checks exact at relative x offsets; no effect on persisted state.
let c=A.pose(0).pose,inside=A.query([c[0]+999.99,c[1],c[2]],1000).some(q=>q.id===A.pose(0).id),outside=A.query([c[0]+1000.01,c[1],c[2]],1000).some(q=>q.id===A.pose(0).id);assert.ok(inside&&!outside);assert.deepEqual(A.state(),snapshot);
console.log(JSON.stringify({actualWorldSource:WORLD_SHA,ticks:TR,actors:5,exactHeadlessPoseComparisons:exact,supportChecks:checks,maximumSurfaceResidualM:maxResidual,turnDirectionTransitions:turns,nearVisibleQueries:nearSeen,farEmptyQueries:farEmpty,snapshotRestores:reloads,traceSHA256:trace.digest('hex'),actualEntrypointCollectRecords:actualRecords,actualDonorVertexTransformChecks:sourceTransformChecks,actualFloat32PositionMaxErrorM:maxFloat32Error,recordedGLInstanceFloats:uniforms,guardRejections:guard,strictOneKm:true,render:'original collectActors/uploadPrimary invoked with a recording GL stub; actual mesh bytes and route source; no rendered GPU pixels'},null,2));
