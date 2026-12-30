const fs=require('fs');
const base='/tmp/hackney-luminar-p0-stage/dist';
let meta=JSON.parse(fs.readFileSync(base+'/assets/meta.json'));
let ground=new Map();
let lerp=(a,b,t)=>a+(b-a)*t;
const src=fs.readFileSync(base+'/game.js','utf8').split('\n').find(s=>s.startsWith('function height('));
if(!src)throw Error('missing actual browser entry point');
const get=eval('('+src+')');
let max=0,n=0;
for (const [id,x,z,expected] of JSON.parse(fs.readFileSync('points.json'))){
 let actual=get(x,z);
 if(expected===null){if(!Number.isNaN(actual))throw Error(id+' expected NaN');}
 else {if(!Number.isFinite(actual)||Math.abs(actual-expected)>1e-10)throw Error(id+' mismatch');max=Math.max(Math.abs(actual-expected),max)}
 n++;
}
console.log(JSON.stringify({source:'exact browser function height, original startup with terrain grid and no mesh fallback',queries:n,maxAbsoluteDifferenceM:max}));
