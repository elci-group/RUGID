import fs from 'node:fs';import assert from 'node:assert/strict';
let s=fs.readFileSync(new URL('./dist/game-kerb.js',import.meta.url),'utf8');
const a=s.slice(s.indexOf('const sky=program('),s.indexOf('const U=(p,k)'));
const q=s.slice(s.indexOf('function depthEncodingProgram()'),s.indexOf('function pixels('));
const records=[];new Function('program',a+'\n'+q+'\ndepthEncodingProgram();')((v,f)=>{records.push({vertex:v,fragment:f});return {}});
assert.equal(records.length,5);const names=['sky-original','city-legacy-original','city-actor-sun','directional-depth-original','depth-float-bits-diagnostic'];
records.forEach((q,i)=>q.name=names[i]);console.log(JSON.stringify(records));
