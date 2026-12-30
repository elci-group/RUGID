const fs=require('fs'),zlib=require('zlib'),vm=require('vm'),assert=require('assert'),crypto=require('crypto')
const bytes=n=>{const b=zlib.gunzipSync(fs.readFileSync(n));return b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength)};
global.window={};vm.runInThisContext(fs.readFileSync('h09pose.js','utf8'));const m=bytes('Human-09-LOD0.bin.gz'),r=bytes('Human-09-LOD0.rig.gz');
const a=window.TEEF_H09.bind(m,r),b=window.TEEF_H09.bind(m,r);let out=new Uint8Array(m.byteLength),other=new Uint8Array(m.byteLength),dist=0,time=0;
for(let i=0;i<210;i++){let dt=1/30;time+=dt;dist+=i>=15&&i<181?.032:0;let opts={distance:dist,time,speed:i>=15&&i<181?.96:0,carried:i>45,motor:i>60?i%3:-1};a.update(opts,out);b.update(opts,other);assert(Buffer.compare(Buffer.from(out),Buffer.from(other))===0)}
let diag=a.diagnostics;assert(diag.steps>0&&diag.maxClosure<1e-8);a.update({distance:0,time:0,speed:0,carried:false,motor:-1},out);const c=window.TEEF_H09.bind(m,r);c.update({distance:0,time:0,speed:0,carried:false,motor:-1},other);assert(Buffer.compare(Buffer.from(out),Buffer.from(other))===0)
console.log(JSON.stringify({sourceCorners:diag.sourceCorners,steps:diag.steps,distance:diag.acceptedDistance,exactReplayAndReset:true,poseCount:210,maxClosure:diag.maxClosure}));
