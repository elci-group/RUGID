// SOL Wave03. Audited source pins are generated from the recovered release, not the runtime manifest.
const PINNED = [{"name":"BMW","file":"BMW.bin.gz","source":"f26a0a6e23657d04378b26504957e93fd77e11480f8bf62797aec2df1c8403ac","triangles":9649,"twoWheel":false,"headingOffset":0,"extent":[2.12336802482605,1.5793242454528809,4.364100456237793],"sourceRoleRange":[78,90],"sourceClass":"passenger-car","policy":"HOLD_SOURCE","rawSha256":"ab20d5ae8c77b936ece89f7b8f3ae253769c13179031df500ca0c6d8e86a0c64"},{"name":"Prius","file":"Prius.bin.gz","source":"9cb817bd08a7f05a1dea74a1c79dd48bd2c27d4ef16c90cdbb644f6f7bee45db","triangles":13326,"twoWheel":false,"headingOffset":0,"extent":[1.9213697910308838,1.459008812904358,4.3227033615112305],"sourceRoleRange":[78,90],"sourceClass":"passenger-car","policy":"KEEP","rawSha256":"d4378919ec4ce506f8d2f1060717bfd9e53b9e70e3f3c1cffa5167d18b1ad004"},{"name":"Leon","file":"Leon.bin.gz","source":"afc291530158dd6aa534b98fa74db1601ad33d1e1308ec1c7f5d301d92e56755","triangles":25198,"twoWheel":false,"headingOffset":0,"extent":[1.8161858320236206,1.473831057548523,4.1928300857543945],"sourceRoleRange":[78,90],"sourceClass":"passenger-car","policy":"KEEP","rawSha256":"720a383a6faacbdcadd91db44132d80efd8af440862d8451ad7ac580de436a76"},{"name":"Etron","file":"Etron.bin.gz","source":"b187bb1a72b20359f73da2db50d742384072bb96365142aedd42c37edb5cc528","triangles":11039,"twoWheel":false,"headingOffset":0,"extent":[2.0495545864105225,1.6610331535339355,4.902490615844727],"sourceRoleRange":[78,90],"sourceClass":"passenger-car","policy":"KEEP","rawSha256":"2b37e56b6101d24126033a4070f75d0b7d98ef03928024c8596a05e4caeacb88"},{"name":"Micra","file":"Micra.bin.gz","source":"6d927748fef59cde7222b5d40ad553b0ac8ca61a1c8991ed7e327fb75a7fd520","triangles":15803,"twoWheel":false,"headingOffset":0,"extent":[1.8451138734817505,1.5012826919555664,3.633375883102417],"sourceRoleRange":[78,90],"sourceClass":"passenger-car","policy":"HOLD_SOURCE","rawSha256":"73c8e56a933478e01ae6f562d5a9a6f2b964f17d0ab9cd7b6b6e55f5b205ea65"},{"name":"Tesla","file":"Tesla.bin.gz","source":"51764fc8818aca1d078e24dfa724ebf6dc0c8726147606930dcdf457248fbd57","triangles":14820,"twoWheel":false,"headingOffset":0,"extent":[2.070101261138916,1.423470377922058,4.585023403167725],"sourceRoleRange":[78,90],"sourceClass":"passenger-car","policy":"HOLD_OPTICS_NOT_APPLIED","rawSha256":"916639158a8cab6bf76464e4e6e471ab670483f072a2f935d26bce5b389ba80c"},{"name":"LimeGen4","file":"LimeGen4.bin.gz","source":"fcb32429d1c041322f2a27f32c562a452e86741b9815d954b51b2e0054544bcd","triangles":29984,"twoWheel":true,"headingOffset":0,"extent":[0.6138899326324463,1.0967998504638672,1.789337396621704],"sourceRoleRange":[78,90],"sourceClass":"bicycle","policy":"KEEP","rawSha256":"a4d61631a1eda2a990ebd2be43f62f75a9286f44e225b05a8d0d8b1bf3d15a66"},{"name":"LimeScooter","file":"LimeScooter.bin.gz","source":"671693e149fe90821980b4b07906a051d45b699e700476ab1a56531cbd469e7d","triangles":21348,"twoWheel":true,"headingOffset":0,"extent":[0.5928732752799988,1.1537901163101196,1.3387000560760498],"sourceRoleRange":[78,90],"sourceClass":"scooter","policy":"KEEP","rawSha256":"975b54fc38292df4e981ffa539038366ffa4254fd0f79c830b610b16ab8ffb05"},{"name":"CityBike","file":"CityBike.bin.gz","source":"266c6faf4e659d0ebbdc50915580e994667c8782ab710dd2cc01562dfa1f0b41","triangles":15878,"twoWheel":true,"headingOffset":0,"extent":[0.3289288878440857,1.1256572008132935,1.8354403972625732],"sourceRoleRange":[78,90],"sourceClass":"bicycle","policy":"HOLD_SOURCE","rawSha256":"5248af07d250904222fbec808400398663192e34caae39f87b17efd4e5b4394e"}];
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
