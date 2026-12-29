// SOL Wave03. Audited source pins are generated from the recovered release, not the runtime manifest.
const PINNED = __PINNED_VEHICLES__;
const BY_FILE = new Map(PINNED.map(row=>[row.file,row]));
const BY_NAME = new Map(PINNED.map(row=>[row.name,row]));
const BY_SOURCE = new Map(PINNED.map(row=>[row.source,row]));
const same = (a,b)=>Array.isArray(a)&&a.length===b.length&&b.every((v,i)=>a[i]===v);
const valid = (a,r)=>a.kind==='vehicle'&&a.name===r.name&&a.file===r.file&&
  a.source===r.source&&a.triangles===r.triangles&&a.twoWheel===r.twoWheel&&
  a.headingOffset===r.headingOffset&&same(a.extent,r.extent)&&same(a.sourceRoleRange,r.sourceRoleRange);
const trustedDescriptor = row=>({
  kind:'vehicle', name:row.name, file:row.file, source:row.source,
  triangles:row.triangles, twoWheel:row.twoWheel, headingOffset:row.headingOffset,
  extent:[...row.extent], sourceRoleRange:[...row.sourceRoleRange],
  quality:'SOL scoped source-verified visual candidate; not production or native optics qualification',
});
const reject = reason=>{throw Object.assign(new Error('SOL vehicle input rejected: '+reason),{solReason:reason})};

export function makeSolVehicleIntake() {
  const inputs=new Map(), slots=[], replacements=Object.create(null), omitted=Object.create(null);
  let unchanged=0, reassigned=0, removed=0;
  const bump=(o,k)=>{o[k]=(o[k]||0)+1};
  function prepare(actors) {
    const claimed=new Map();
    for(const a of actors){
      const hits=new Set([BY_FILE.get(a?.file),BY_NAME.get(a?.name),BY_SOURCE.get(a?.source)].filter(Boolean));
      for(const row of hits)claimed.set(row,(claimed.get(row)||0)+1);
    }
    for(const a of actors){
      const row=BY_FILE.get(a?.file);
      const knownAlias=row||BY_NAME.has(a?.name)||BY_SOURCE.has(a?.source);
      if(a?.kind!=='vehicle'&&!knownAlias)continue;
      let reason;
      if(!row)reason=knownAlias?'identity-mismatch':'unknown';
      else if(claimed.get(row)!==1)reason='duplicate-claim';
      else if(!valid(a,row))reason='metadata-mismatch';
      else reason=row.policy==='KEEP'?'pending':row.policy;
      const input={name:row?.name||a?.name||'(unnamed)',row,reason,twoWheel:a?.twoWheel===true,mesh:null};
      inputs.set(a,input);
      // Counts and RNG still traverse authored slots, even when a donor is ineligible.
      // Only actual admitted meshes are ever added to actorMeshes.
      if(a?.kind==='vehicle')slots.push(input);
    }
  }
  function candidate(a){
    const e=inputs.get(a);
    if(!e)return a;
    return e.reason==='pending'?trustedDescriptor(e.row):null;
  }
  async function verify(a,bytes){
    const e=inputs.get(a), row=e?.row;
    if(!row||e.reason!=='pending')reject('no-pinned-input');
    if(bytes.byteLength!==row.triangles*48)reject('bad-payload-length');
    if(!globalThis.crypto?.subtle)reject('digest-unavailable');
    let digest;
    try{digest=await globalThis.crypto.subtle.digest('SHA-256',bytes);}
    catch{reject('digest-unavailable')}
    const got=Array.from(new Uint8Array(digest),b=>b.toString(16).padStart(2,'0')).join('');
    if(got!==row.rawSha256)reject('bad-payload-digest');
  }
  function loaded(a,m){
    const e=inputs.get(a);
    if(e?.reason==='pending'){e.reason='KEEP';e.mesh=m;}
  }
  function failed(a,error){
    const e=inputs.get(a);
    if(e?.reason==='pending')e.reason=error?.solReason||'source-load-failure';
  }
  function placement(slot,ordinal){
    if(slot.reason==='KEEP'&&slot.mesh){unchanged++;return slot.mesh;}
    if(slot.reason==='HOLD_SOURCE'||slot.reason==='HOLD_OPTICS_NOT_APPLIED'||slot.reason==='QUARANTINE'){
      const peers=slots.filter(e=>e.reason==='KEEP'&&e.mesh&&e.row.sourceClass===slot.row.sourceClass);
      if(peers.length){
        const peer=peers[ordinal%peers.length];
        reassigned++;bump(replacements,slot.row.name+' → '+peer.row.name);
        return peer.mesh;
      }
    }
    removed++;bump(omitted,slot.reason);
    return null;
  }
  function report(){
    return {mode:'sol-v3-candidate',commit:'ade61e58337753ee64cee575e8be8511cc8e83da',
      donors:[...inputs.values()].map(e=>({name:e.name,status:e.reason,class:e.row?.sourceClass||'unknown'})),
      populations:{unchanged,reassigned,omitted:removed,replacements:{...replacements},omittedReasons:{...omitted}}};
  }
  return {prepare,candidate,verify,loaded,failed,slots:twoWheel=>slots.filter(e=>e.twoWheel===twoWheel),placement,report};
}
