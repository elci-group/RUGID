import assert from 'node:assert/strict';import fs from 'node:fs';import zlib from 'node:zlib';import crypto from 'node:crypto';
import {prepareStopPreview} from './stop-preview.mjs';
let raw=zlib.gunzipSync(fs.readFileSync('/tmp/hackney-luminar-p0-stage/dist/assets/world.bin.gz')),buf=raw.buffer.slice(raw.byteOffset,raw.byteOffset+raw.byteLength);
let off=await prepareStopPreview(null,false);assert.equal(off.geometry,null);assert.equal(off.rows.length,0);
let verify=await prepareStopPreview(buf,true,crypto.webcrypto.subtle);
assert.equal(verify.rows.length,4);assert.equal(verify.geometry.byteLength,4*36*16);
const again=await prepareStopPreview(buf,true,crypto.webcrypto.subtle);assert.deepEqual(verify.rows,again.rows);assert.equal(Buffer.compare(Buffer.from(verify.geometry),Buffer.from(again.geometry)),0);
let v=new DataView(verify.geometry);for(let i=0;i<4;i++){const r=verify.rows[i];let min=1e9,max=-1e9;for(let j=0;j<36;j++){let o=(i*36+j)*16;assert.ok(Math.abs(v.getFloat32(o,true)-r.x)<.061);assert.ok(Math.abs(v.getFloat32(o+8,true)-r.z)<.061);const y=v.getFloat32(o+4,true);min=Math.min(y,min);max=Math.max(y,max)}
 assert.ok(Math.abs(min-r.y-.008)<2e-6);assert.ok(Math.abs(max-r.y-.608)<2e-6);assert.equal(r.operationalPlacement,null)}
let checks=0;for(let b of [buf.slice(0,-48),new ArrayBuffer(0)]){await assert.rejects(()=>prepareStopPreview(b,true,crypto.webcrypto.subtle));checks++}
const bytes=new Uint8Array(buf);bytes[0]^=1;await assert.rejects(()=>prepareStopPreview(buf,true,crypto.webcrypto.subtle));checks++;bytes[0]^=1;
await assert.rejects(()=>prepareStopPreview(buf,true,null));checks++;
const original=fs.readFileSync('/tmp/hackney-luminar-p0-stage/dist/game.js','utf8'),patched=fs.readFileSync('game-preview.mjs','utf8');
assert.ok(patched.includes('prepareStopPreview(wb,true)'));assert.ok(patched.includes('if(stopPreviewMesh&&!opt.skipUI)draw(stopPreviewMesh)'));assert.ok(patched.includes("if(!meta.terrain?.values)indexGround(wb)"));
let mock=patched.replace("import {prepareStopPreview} from './stop-preview.mjs';\nlet stopPreviewMesh=null;\n",'').replace("if(new URLSearchParams(location.search).get('stopAudit')==='1'){try{const q=await prepareStopPreview(wb,true);stopPreviewMesh=mesh(q.geometry);window.__stopPreview={status:q.status,rows:q.rows,triangleCount:stopPreviewMesh.n/3};}catch(e){window.__stopPreview={status:'held',reason:String(e)};console.warn(e)}}",'').replace("if(stopPreviewMesh&&!opt.skipUI)draw(stopPreviewMesh);",'');
assert.equal(mock,original);
console.log(JSON.stringify({rows:verify.rows,previewTriangles:verify.geometry.byteLength/48,guardRejects:checks,originalEntrypointRestoredExact:true,repeatExact:true},null,2))
