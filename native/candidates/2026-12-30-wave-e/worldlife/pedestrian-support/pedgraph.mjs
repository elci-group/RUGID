// Opt-in proof carrier; no authority over ordinary NPCs or production navigation.
export const WORLD_SHA="20edaf7f48d652b25bfd07231291e5cab1d36f5ce0fead893ec5565948370dc2";
export const ROUTE_SHA="8c5a12ea6fa87db8eb807ee3279bb31e3146f599f36d4b18bd6e3e87e8a6e13e";
export const ACTOR_SHA="72a1b520683652196c0a3d24e9a4ec27a1bf149722113ef72db3fb84714b214d";
export const HZ=60,MAX_TICK=86400*60*365;
const finite=Number.isFinite,fail=(s)=>{throw Error('Owned pavement: '+s)},dist=(a,b)=>Math.hypot(...a.map((x,j)=>x-b[j]));
export async function digest(buf,crypto=globalThis.crypto){
  if(!crypto?.subtle)fail('SHA256 unavailable');return Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',buf)),x=>x.toString(16).padStart(2,'0')).join('');
}
export function validShape(j,world){
 const d=new DataView(world instanceof ArrayBuffer?world:world.buffer,world.byteOffset||0,world.byteLength);
 if(d.byteLength!==42320544||j.schema!=='ruGID.teef.owned-pavement-route-candidate.1'||j.world_sha256!==WORLD_SHA||j.role!==33||j.source_range?.[0]!==173506||j.source_range?.[1]!==242683||j.routes?.length!==5||j.source_actor!=="Human-06"||j.source_actor_raw_sha256!==ACTOR_SHA)fail('source or schema');
 const get=i=>{
  if(!Number.isInteger(i)||i<173506||i>=242683)fail('invalid owned triangle index');
  let a=[];for(let k=0;k<3;k++){let off=i*48+k*16;if(d.getUint8(off+15)!==33)fail('invalid pavement role');a.push([d.getFloat32(off,true),d.getFloat32(off+4,true),d.getFloat32(off+8,true)])}return a;
 };
 const cross=(a,b)=>a[0]*b[1]-a[1]*b[0],sub=(a,b)=>[a[0]-b[0],a[2]-b[2]];
 let names=new Set();
 return j.routes.map(r=>{
  if(typeof r.id!=='string'||names.has(r.id)||!Array.isArray(r.points)||r.points.length>2001||r.points.length<3||!Array.isArray(r.owner_triangles)||r.owner_triangles.length+1!==r.points.length||r.adjacent_face_ids?.length!==1+(r.points.length-1)/2||!r.points.every(p=>p.length===3&&p.every(finite)))fail('bad route schema');
  names.add(r.id);let cum=[0];
  r.owner_triangles.forEach((id,k)=>{
    if(id!==r.adjacent_face_ids[Math.floor((k+1)/2)])fail('face continuity');
    let a=get(id),u=sub(a[1],a[0]),v=sub(a[2],a[0]),D=cross(u,v);
    if(Math.abs(D)<1e-8)fail('degenerate pavement');
    let slopeX=((a[1][1]-a[0][1])*v[1]-(a[2][1]-a[0][1])*u[1])/D,slopeZ=(u[0]*(a[2][1]-a[0][1])-v[0]*(a[1][1]-a[0][1]))/D;
    if(Math.hypot(slopeX,slopeZ)>.20000001)fail('grade');
    for(let p of [r.points[k],r.points[k+1]]){
      let b=sub(p,a[0]),w=cross(b,v)/D,z=cross(u,b)/D,y=(1-w-z)*a[0][1]+w*a[1][1]+z*a[2][1];
      if(Math.min(w,z,1-w-z)<-1e-8||Math.abs(p[1]-y)>1e-8)fail('unsupported route endpoint');
    }
    let len=dist(r.points[k],r.points[k+1]);if(!(len>1e-8&&len<100))fail('leg length');cum.push(cum.at(-1)+len);
  });
  for(let k=0;k<r.adjacent_face_ids.length-1;k++){
    let a=get(r.adjacent_face_ids[k]),b=get(r.adjacent_face_ids[k+1]),same=a.filter(x=>b.some(y=>x.every((z,i)=>z===y[i])));
    if(same.length!==2)fail('no common 3D portal');
    let mid=same[0].map((v,j)=>(v+same[1][j])/2);
    if(!mid.every((v,j)=>v===r.points[2*k+1][j])||Math.hypot(same[0][0]-same[1][0],same[0][2]-same[1][2])<.65)fail('portal');
  }
  if(Math.abs(cum.at(-1)-r.length_m)>1e-7||r.length_m<55)fail('route length');
  return {id:r.id,points:r.points,owner_triangles:r.owner_triangles,length:cum.at(-1),cum};
 });
}
export async function admit(routeBytes,world,crypto=globalThis.crypto){
 if(await digest(world,crypto)!==WORLD_SHA||await digest(routeBytes,crypto)!==ROUTE_SHA)fail('digest mismatch');
 let j;try{j=JSON.parse(new TextDecoder().decode(routeBytes))}catch{fail('invalid JSON')}
 return validShape(j,world);
}
export class Pilot{
  constructor(routes){this.routes=routes;this.tick=0;this.carry=0;
   this.identities=routes.map((r,i)=>({id:'owned-ped-'+String(i+1).padStart(2,'0'),donor:'Human-06',route:r.id,speed:[1.05,1.15,1.0,.95,1.1][i],phaseOffsetSec:[0,20,40,11,30][i],health:100,appearance:'Human-06',historyKey:'route-fixture-'+r.id}));
  }
  advanceTicks(n){if(!Number.isSafeInteger(n)||n<0||this.tick+n>MAX_TICK)fail('tick bounds');this.tick+=n;}
  advanceSeconds(dt){if(!finite(dt)||dt<0||dt>.25)fail('frame dt');this.carry+=dt*HZ;const n=Math.floor(this.carry+1e-10);this.carry=Math.max(0,this.carry-n);this.advanceTicks(n);}
  pose(i){
   const a=this.identities[i],r=this.routes[i],t=this.tick/HZ+a.phaseOffsetSec,walk=r.length/a.speed,dwell=.8,period=2*walk+2*dwell,cycle=Math.floor(t/period),phase=t-cycle*period;
   let d,dir,moving=true;if(phase<walk){d=phase*a.speed;dir=1}else if(phase<walk+dwell){d=r.length;dir=1;moving=false}else if(phase<2*walk+dwell){d=r.length-(phase-walk-dwell)*a.speed;dir=-1}else{d=0;dir=-1;moving=false}
   d=Math.max(0,Math.min(r.length,d));let l=0,h=r.cum.length-1;while(h-l>1){let k=(l+h)>>1;if(r.cum[k]<=d)l=k;else h=k}
   const b=r.points[l],c=r.points[l+1],f=(d-r.cum[l])/(r.cum[l+1]-r.cum[l]);let pose=b.map((v,j)=>v+(c[j]-v)*f);
   pose.push(Math.atan2(c[0]-b[0],c[2]-b[2])+(dir<0?Math.PI:0));
   return {id:a.id,donor:a.donor,health:a.health,appearance:a.appearance,historyKey:a.historyKey,route:a.route,distance:d,direction:dir,moving,cycle,leg:l,owner_triangle:r.owner_triangles[l],pose};
  }
  query(camera,radius=105){
    if(camera.length!==3||!camera.every(finite)||!finite(radius)||radius<0)fail('observer query');
    const out=[];for(let i=0;i<this.identities.length;i++){let q=this.pose(i);if(Math.hypot(q.pose[0]-camera[0],q.pose[2]-camera[2])<=radius)out.push(q);}return out;
  }
  state(){return {schema:'teef-owned-pedgraph-clock-1',routeDigest:ROUTE_SHA,tick:this.tick,carry:this.carry,identities:this.identities.map(x=>({...x}))};}
  restore(s){
    if(s?.schema!=='teef-owned-pedgraph-clock-1'||s.routeDigest!==ROUTE_SHA||!Number.isSafeInteger(s.tick)||s.tick<0||s.tick>MAX_TICK||!finite(s.carry)||s.carry<0||s.carry>=1||JSON.stringify(s.identities)!==JSON.stringify(this.identities))fail('snapshot');
    this.tick=s.tick;this.carry=s.carry;
  }
}
