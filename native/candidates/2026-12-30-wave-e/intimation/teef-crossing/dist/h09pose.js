// TEEF native source rig browser adapter, not the full native BalanceWalker.
// Uses original THUMV003 joints/weights, native-style arc/attach and two-link IK.
// A procedural support-foot controller reacts to accepted displacement. No clips.
const add=(a,b)=>a.map((v,i)=>v+b[i]),sub=(a,b)=>a.map((v,i)=>v-b[i]),mul=(a,s)=>a.map(v=>v*s),dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),len=a=>Math.hypot(...a),unit=a=>mul(a,1/(len(a)||1)),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],clamp=(a,x,y)=>Math.max(x,Math.min(y,a));
const mix=(a,b,t)=>a.map((x,i)=>x+(b[i]-x)*t);
function rotation(a,b){
 a=unit(a);b=unit(b);let c=clamp(dot(a,b),-1,1),v=cross(a,b),w;
 if(c<-.9999){v=unit(cross(a,Math.abs(a[1])<.9?[0,1,0]:[1,0,0]));w=0;}else{w=Math.sqrt((1+c)/2);v=mul(v,1/(2*w||1));}
 let [x,y,z]=v;return [1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w),2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w),2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)];
}
function transform(R,p){return [R[0]*p[0]+R[1]*p[1]+R[2]*p[2],R[3]*p[0]+R[4]*p[1]+R[5]*p[2],R[6]*p[0]+R[7]*p[1]+R[8]*p[2]];}
const I=[1,0,0,0,1,0,0,0,1];
function attach(a,b,c,d){let R=rotation(sub(b,a),sub(d,c));return {R,t:sub(c,transform(R,a))}}
function solve(a,end,hint,u,l){
 let axis=sub(end,a),d=clamp(len(axis),Math.abs(u-l)+.002,u+l-.001);axis=unit(axis);end=add(a,mul(axis,d));
 let bend=sub(hint,a);bend=sub(bend,mul(axis,dot(bend,axis)));if(len(bend)<1e-4)bend=cross(axis,[1,0,0]);bend=unit(bend);
 let h=(u*u+d*d-l*l)/(2*d),mid=add(add(a,mul(axis,h)),mul(bend,Math.sqrt(Math.max(0,u*u-h*h))));
 return [mid,end];
}
function createTeefPoseBridge(meshBuffer,rigBuffer){
 let base=new DataView(meshBuffer),rv=new DataView(rigBuffer),count=base.byteLength/16;
 if(String.fromCharCode(...new Uint8Array(rigBuffer,0,8))!=='TEEFRIG1'||rv.getUint32(8,true)!==43||rv.getUint32(12,true)!==count||rigBuffer.byteLength!==16+43*24+count*8)throw Error('Invalid TEEF source rig');
 const seg=Array.from({length:43},(_,i)=>[0,1].map(j=>[0,1,2].map(k=>rv.getFloat32(16+i*24+j*12+k*4,true))));
 const W=new Uint8Array(rigBuffer,16+43*24), rest=new Float32Array(meshBuffer),out=meshBuffer.slice(0),posed=new Float32Array(out),links=Array.from({length:43},()=>({R:I,t:[0,0,0]}));
 let f=[{anchor:seg[6][0][2],swing:false},{anchor:seg[27][0][2],swing:false}],dist=0,swing=-1,next=0,age=0,started=false,gripBlend=0,motorBlend=[0,0,0],stepCount=0;
 const matrix=new Float32Array(43*12);
 let diag={steps:0,acceptedDistance:0,sourceCorners:count,maxClosure:0};
 function update(delta,dt,opts={}){
  if(!Number.isFinite(delta)||!Number.isFinite(dt))throw Error('Nonfinite pose intent');
  dt=clamp(dt,1/240,.1);delta=clamp(delta,0,dt*4);dist+=delta;
  let speed=delta/dt;
  gripBlend+=clamp((opts.grip?1:0)-gripBlend,-dt*3,dt*3);for(let k=0;k<3;k++)motorBlend[k]+=clamp((opts.grip&&opts.motor===k?1:0)-motorBlend[k],-dt*5,dt*5);
  let stepDur=clamp(.40-.08*speed,.19,.40);
  if(swing===-1&&speed>.05){
    let j=next,lag=dist-f[j].anchor+seg[6+j*21][0][2];
    if(lag>.12){swing=j;age=0;f[j].start=f[j].anchor;f[j].target=dist+clamp(.12+speed*stepDur*.56,.14,.36)+seg[6+j*21][0][2];f[j].swing=true;next=1-next;started=true;}
  }
  let heights=[0,0];
  if(swing>=0){age+=dt;let t=clamp(age/stepDur,0,1),smooth=t*t*(3-2*t);
   f[swing].anchor=f[swing].start+(f[swing].target-f[swing].start)*smooth;
   heights[swing]=Math.sin(Math.PI*t)*clamp(.04+.035*speed,.04,.12);
   if(t>=1){f[swing].swing=false;swing=-1;stepCount++;}
  }
  // Support endpoints and fixed-foot constraints are computed from actual accepted travel.
  let pelvis=-.033-(started?.018*Math.min(1,speed):0);
  links[0]={R:I,t:[0,pelvis,0]};
  let maxClosure=0;
  for(let i=0;i<2;i++){
    let j=1+i*21,b=j+3,hip=add(seg[b][0],[0,pelvis,0]),restAnkle=seg[b+2][0];
    let target=[restAnkle[0],restAnkle[1]+heights[i],clamp(f[i].anchor-dist,-.40,.42)];
    let U=len(sub(seg[b][1],seg[b][0])),L=len(sub(seg[b+1][1],seg[b+1][0]));
    let [mid,end]=solve(hip,target,add(hip,[0,-.2,1]),U,L);
    maxClosure=Math.max(maxClosure,Math.abs(len(sub(mid,hip))-U),Math.abs(len(sub(end,mid))-L));
    links[b]=attach(seg[b][0],seg[b][1],hip,mid);links[b+1]=attach(seg[b+1][0],seg[b+1][1],mid,end);links[b+2]={R:I,t:sub(end,restAnkle)};
    let shoulder=add(seg[j][0],[0,pelvis,0]),restWrist=seg[j+2][0],sign=i?1:-1,opp=i?0:1;
    let counter=clamp(f[opp].anchor-dist,-.30,.30)*Math.min(1,speed);
    let relaxed=[sign*.255,.95+pelvis,.055+counter*.48],held=[sign*(.175-.035*motorBlend[0]),1.21+pelvis+sign*.038*motorBlend[1],.32+(i?.045:0)*motorBlend[2]];
    // Generic interaction posture, not an authored tool-specific action.
    let wrist=mix(relaxed,held,i?gripBlend:gripBlend*.75);
    let armU=len(sub(seg[j][1],seg[j][0])),armL=len(sub(seg[j+1][1],seg[j+1][0]));
    [mid,end]=solve(shoulder,wrist,add(shoulder,[sign*.45,-.45,-.17]),armU,armL);
    maxClosure=Math.max(maxClosure,Math.abs(len(sub(mid,shoulder))-armU),Math.abs(len(sub(end,mid))-armL));
    links[j]=attach(seg[j][0],seg[j][1],shoulder,mid);links[j+1]=attach(seg[j+1][0],seg[j+1][1],mid,end);
    let q=attach(seg[j+2][0],seg[j+2][1],end,add(end,unit(sub(end,mid))));
    links[j+2]=q;
    for(let n=j+6;n<j+21;n++)links[n]=q; // fingers remain rigid to palm; no false individual articulation claim.
  }
  for(let j=0;j<43;j++){let {R,t}=links[j],b=j*12;matrix.set([R[0],R[1],R[2],t[0],R[3],R[4],R[5],t[1],R[6],R[7],R[8],t[2]],b)}
  for(let c=0;c<count;c++){let a=c*4,j=c*8,x=rest[a],y=rest[a+1],z=rest[a+2],px=0,py=0,pz=0;for(let k=0;k<4;k++){let wt=W[j+4+k]/255;if(!wt)continue;let o=W[j+k]*12;px+=wt*(matrix[o]*x+matrix[o+1]*y+matrix[o+2]*z+matrix[o+3]);py+=wt*(matrix[o+4]*x+matrix[o+5]*y+matrix[o+6]*z+matrix[o+7]);pz+=wt*(matrix[o+8]*x+matrix[o+9]*y+matrix[o+10]*z+matrix[o+11]);}posed[a]=px;posed[a+1]=py;posed[a+2]=pz;}
  // Source geometry floor envelope: small display-only correction, not a physics claim.
  let low=1e6;for(let c=0;c<count;c++)low=Math.min(low,posed[c*4+1]);
  if(low<0)for(let c=0;c<count;c++)posed[c*4+1]-=low;
  diag={steps:stepCount,acceptedDistance:dist,sourceCorners:count,maxClosure,soleAdjustment:Math.max(0,-low),swing};
  return out;
 }
 return {update,get diagnostics(){return diag},get corners(){return count}};
}

window.TEEF_H09={bind(mesh,rig){let controller=createTeefPoseBridge(mesh,rig),lastTime=0,lastDist=0,first=true,lastBuf=mesh;return {update(opts,out){if(!(out instanceof Uint8Array)||out.byteLength!==mesh.byteLength)throw Error('Invalid TEEF rig output');let time=Number(opts.time),distance=Number(opts.distance);if(!Number.isFinite(time)||!Number.isFinite(distance))throw Error('Invalid accepted pose');if(time<lastTime||distance<lastDist){controller=createTeefPoseBridge(mesh,rig);lastTime=0;lastDist=0;first=true;}if(first||time!==lastTime||distance!==lastDist){let dt=Math.max(1/240,time-lastTime),d=Math.max(0,distance-lastDist),count=Math.max(1,Math.ceil(dt/.1));for(let i=0;i<count;i++)lastBuf=controller.update(d/count,dt/count,{grip:opts.carried||opts.contact,motor:opts.motor});lastTime=time;lastDist=distance;first=false;}out.set(new Uint8Array(lastBuf));},get diagnostics(){return controller.diagnostics}};}};
