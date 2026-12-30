/* Compatibility software raster of the actual TEEF triangle carrier.
 * Shared original H09 skin, unchanged source packed mesh data and cooked pages,
 * original route coordinate / height semantics and camera. A reduced CPU
 * source-material lighting adapter; NOT byte-equivalent GPU Luminar/shadows. */
(()=>{
'use strict';
if(window.teefChamber?.ready)return;
const canvas=document.getElementById('arena'),ctx=canvas.getContext('2d',{alpha:false});if(!ctx)return;
const state={ready:false,error:'',receipt:null,draws:0,mode:'track'};window.teefChamber=state;
const clamp=(v,a,b)=>Math.max(a,Math.min(b,v)),norm=v=>{let d=Math.hypot(...v)||1;return v.map(x=>x/d)},sub=(a,b)=>a.map((x,i)=>x-b[i]),dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
async function unpack(n){let r=await fetch('assets/'+n);if(!r.ok)throw Error(n+' '+r.status);let b=await r.arrayBuffer(),u=new Uint8Array(b);if(u[0]===31&&u[1]===139){if(!('DecompressionStream'in window))throw Error('Browser lacks gzip stream support');return await new Response(new Blob([b]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer()}return b}
let meshes={},textures=null,albedo=null,astral=null,rig=null,skin=null,lastPose='',frameStamp='',lastNow=0,walkFace=0,W=0,H=0,image=null,zb=null,pix=null,ground=[],memo=new Map(),texReads=0,rendered=0;
const names=['chamber','hackney-context','skitter','bulwark','wisp','foldshield','spindle','chime','replica','field-ring','defense-ring','Human-09-LOD0'];
function makeMesh(buf){if(buf.byteLength%48)throw Error('TEEF triangle payload misaligned');return {f:new Float32Array(buf),b:new Uint8Array(buf),tris:buf.byteLength/48}}
function groundIndex(m){let a=m.f;for(let i=0;i<a.length;i+=12){let v=[a[i],a[i+1],a[i+2]],q=[a[i+4],a[i+5],a[i+6]],r=[a[i+8],a[i+9],a[i+10]],n=cross(sub(q,v),sub(r,v));if(Math.abs(n[1])<.0001||Math.abs(n[1])<Math.hypot(n[0],n[2])*.9)continue;ground.push([...v,...q,...r]);}}
function height(x,z,preferred=.123){let k=x.toFixed(4)+','+z.toFixed(4);if(memo.has(k))return memo.get(k);let best=NaN,bd=Infinity;for(let a of ground){let den=(a[5]-a[8])*(a[0]-a[6])+(a[6]-a[3])*(a[2]-a[8]);if(Math.abs(den)<1e-8)continue;let u=((a[5]-a[8])*(x-a[6])+(a[6]-a[3])*(z-a[8]))/den,v=((a[8]-a[2])*(x-a[6])+(a[0]-a[6])*(z-a[8]))/den;if(u>=-.001&&v>=-.001&&u+v<=1.001){let yy=u*a[1]+v*a[4]+(1-u-v)*a[7],d=Math.abs(yy-preferred);if(d<bd){best=yy;bd=d;}}}if(memo.size>4096)memo.clear();memo.set(k,best);return best}
function pos2(x,y){let X=y-3.5,Z=x*1.13,Y=height(X,Z);return [X,Y,Z]}
function allowStep(x,y){let p=pos2(x,y);return p[0]>=-3&&p[0]<=3&&p[2]>=-2&&p[2]<=11.5&&Number.isFinite(p[1])&&Math.abs(p[1]-.12)<.20}
const records=(box,alias,mode)=>{let w=box.w,hero=pos2(w.p.x,w.p.y),cr=pos2(w.creature.x,w.creature.y),af=pos2(w.body.x,w.body.y),speed=Math.hypot(w.p.vx,w.p.vy);if(w.t===0)walkFace=0;else if(speed>.10)walkFace=Math.atan2(w.p.vy,w.p.vx);
 let ph=[box.visualSerial,w.t,w.motor,w.carried].join('/');if(ph!==lastPose){rig.update({distance:w.travel*1.13,speed:(box.actualSpeed??speed)*1.13,contact:w.contact,motor:w.motor,time:w.t,carried:w.carried},skin);lastPose=ph}
 let q=[];if(mode!=='eye')q.push(['Human-09-LOD0',[...hero,walkFace],true]);let cid=['skitter','bulwark','wisp'][w.fi],eid=['foldshield','spindle','chime','replica'][w.bi],face=Math.atan2(hero[0]-cr[0],hero[2]-cr[2])+Math.PI,hover=w.fi===2?.03+.1*Math.sin(w.t*3.3):w.fi===0?.016*(1+Math.sin(w.t*16)):.02*Math.sin(w.t*5);
 q.push([cid,[cr[0],cr[1]+hover,cr[2],face],false]);if(w.charge>.34)q.push(['field-ring',[cr[0],cr[1]+.012,cr[2],w.t*.25],false]);if(w.bi!==4){if(w.carried){af=[hero[0]+Math.cos(walkFace)*.22+Math.sin(walkFace)*.32,hero[1]+1.15,hero[2]+Math.cos(walkFace)*.32-Math.sin(walkFace)*.22]};q.push([alias?'replica':eid,[af[0],af[1]+(w.motor===2?.02*Math.sin(w.t*20):0),af[2],w.motor===1?w.t*7:walkFace],false]);if(w.motor>=0)q.push(['defense-ring',[hero[0],hero[1]+.22+.4*((w.t*1.8)%1),hero[2],w.t],false])}
 let eye,target,fov;if(mode==='wide'){target=[0,.86,4.9];eye=[-7.15,4.3,3.8];fov=63}else if(mode==='eye'){eye=[hero[0],hero[1]+1.58,hero[2]+.24];target=[hero[0]*.25,.92,Math.max(hero[2]+2.8,cr[2])];fov=72}else{let dz=clamp((cr[2]-hero[2])*.34,-.3,1.2);target=[.02,.92,hero[2]+dz];eye=[-3.05,2.10,hero[2]-2.8];fov=59}return {q,hero,eye,target,fov}}
let sun=[-.4,.8,-.3],sunRGB=[1,.92,.8];
function size(){let r=canvas.getBoundingClientRect(),w=Math.max(200,Math.min(768,Math.round(r.width))),h=Math.max(120,Math.round(w*r.height/Math.max(1,r.width)));if(w===W&&h===H)return;W=canvas.width=w;H=canvas.height=h;image=ctx.createImageData(W,H);pix=image.data;zb=new Float32Array(W*H)}
function sky(){for(let y=0;y<H;y++){let t=y/(H-1);let r=Math.round(53+29*t),g=Math.round(79+27*t),b=Math.round(97+27*t);for(let x=0;x<W;x++){let i=(y*W+x)*4;pix[i]=r;pix[i+1]=g;pix[i+2]=b;pix[i+3]=255;}}zb.fill(0);texReads=0;rendered=0}
function raster(m,pose,cam){
 const a=m.f,b=m.b,c=Math.cos(pose[3]),s=Math.sin(pose[3]),sx=cam.sx,sy=cam.sy;
 let F=cam.f,R=cam.r,U=cam.u,E=cam.eye,ex=E[0],ey=E[1],ez=E[2];let P=new Float64Array(18),C=new Float64Array(9),S=new Float64Array(9);
 for(let i=0;i<a.length;i+=12){
  // Clip in camera coordinates against the near plane. World positions retained for material sampling.
  let minz=Infinity,maxz=-Infinity;
  for(let j=0;j<3;j++){let k=i+j*4,h=j*3,x=a[k]*c+a[k+2]*s+pose[0],y=a[k+1]+pose[1],z=-a[k]*s+a[k+2]*c+pose[2];P[h]=x;P[h+1]=y;P[h+2]=z;let dx=x-ex,dy=y-ey,dz=z-ez;C[h]=dx*R[0]+dy*R[1]+dz*R[2];C[h+1]=dx*U[0]+dy*U[1]+dz*U[2];let zz=dx*F[0]+dy*F[1]+dz*F[2];C[h+2]=zz;minz=Math.min(minz,zz);maxz=Math.max(maxz,zz);}
  if(maxz<.12)continue;
  let nx=(P[4]-P[1])*(P[8]-P[2])-(P[5]-P[2])*(P[7]-P[1]),ny=(P[5]-P[2])*(P[6]-P[0])-(P[3]-P[0])*(P[8]-P[2]),nz=(P[3]-P[0])*(P[7]-P[1])-(P[4]-P[1])*(P[6]-P[0]),nl=Math.hypot(nx,ny,nz);if(nl<1e-9)continue;nx/=nl;ny/=nl;nz/=nl;if(nx*(ex-P[0])+ny*(ey-P[1])+nz*(ez-P[2])<0){nx=-nx;ny=-ny;nz=-nz}
  let role=b[i*4+15],layer=role>=102&&role<=117?role-52:role,mat=layer>=0&&layer<78&&![12,13,14].includes(layer);
  let r=b[i*4+12],g=b[i*4+13],bl=b[i*4+14],ao=1,rr=.73;
  let tangent=Math.abs(ny)>.8?norm([-ny,nx,0]):norm([nz,0,-nx]),bit=cross([nx,ny,nz],tangent);
  let tx=tangent[0]*.75,ty=tangent[1]*.75,tz=tangent[2]*.75,bx=bit[0]*.75,by=bit[1]*.75,bz=bit[2]*.75;
  let ss=(P[0]+P[3]+P[6])/3,tt=(P[1]+P[4]+P[7])/3,uu=(P[2]+P[5]+P[8])/3;
  if(mat){let u=ss*tx+tt*ty+uu*tz,v=ss*bx+tt*by+uu*bz,idx=(layer*4096+((Math.floor(v*64)&63)*64+(Math.floor(u*64)&63)))*4;ao=.74+.26*textures[idx+3]/255;rr=textures[idx+2]/255;
   let h1=(textures[idx]-128)/127,h2=(textures[idx+1]-128)/127,h3=Math.sqrt(Math.max(.03,1-h1*h1-h2*h2));let n2=norm([nx*.28+.72*(tangent[0]*h1+bit[0]*h2+nx*h3),ny*.28+.72*(tangent[1]*h1+bit[1]*h2+ny*h3),nz*.28+.72*(tangent[2]*h1+bit[2]*h2+nz*h3)]);nx=n2[0];ny=n2[1];nz=n2[2];}
  let diffuse=Math.max(0,nx*sun[0]+ny*sun[1]+nz*sun[2]),light=ao*(.46+.15*Math.max(ny,0)+.66*diffuse),shine=(1-rr)*Math.pow(Math.max(0,diffuse),12)*.08;
  let baseR=r,baseG=g,baseB=bl;const useAlbedo=mat&&((layer>=26&&layer<=39)||(layer>=50&&layer<=65));
  // Project and clip. In the normal case no temporary geometry allocations.
  let poly=null;
  if(minz<.12){let pts=[];for(let j=0;j<3;j++)pts.push([C[j*3],C[j*3+1],C[j*3+2],P[j*3],P[j*3+1],P[j*3+2]]);poly=[];for(let j=0;j<3;j++){let q=pts[j],v=pts[(j+1)%3],ok=q[2]>=.12,nok=v[2]>=.12;if(ok)poly.push(q);if(ok!==nok){let t=(.12-q[2])/(v[2]-q[2]);poly.push(q.map((d,k)=>d+(v[k]-d)*t))}}if(poly.length<3)continue}
  let triangles=poly?poly.length-2:1;
  for(let ti=0;ti<triangles;ti++){
   let UV=new Float64Array(6);for(let j=0;j<3;j++){let q=poly?poly[j===0?0:j+ti]:null,h=j*3,x=q?q[0]:C[h],y=q?q[1]:C[h+1],z=q?q[2]:C[h+2],iz=1/z;S[h]=W*.5+x*iz*sx;S[h+1]=H*.5-y*iz*sy;S[h+2]=iz;
    let wx=q?q[3]:P[h],wy=q?q[4]:P[h+1],wz=q?q[5]:P[h+2];UV[j*2]=(wx*tx+wy*ty+wz*tz)*iz;UV[j*2+1]=(wx*bx+wy*by+wz*bz)*iz;}
   let x0=S[0],y0=S[1],x1=S[3],y1=S[4],x2=S[6],y2=S[7],den=(y1-y2)*(x0-x2)+(x2-x1)*(y0-y2);if(Math.abs(den)<1e-6)continue;
   let l=Math.max(0,Math.floor(Math.min(x0,x1,x2))),r0=Math.min(W-1,Math.ceil(Math.max(x0,x1,x2))),t0=Math.max(0,Math.floor(Math.min(y0,y1,y2))),bot=Math.min(H-1,Math.ceil(Math.max(y0,y1,y2)));if(r0<l||bot<t0)continue;
   rendered++;let inv=1/den,k0=(y1-y2)*inv,k1=(y2-y0)*inv,k2=(x2-x1)*inv,k3=(x0-x2)*inv;
   for(let yy=t0;yy<=bot;yy++){let b0=k0*(l+.5-x2)+k2*(yy+.5-y2),b1=k1*(l+.5-x2)+k3*(yy+.5-y2);
    for(let xx=l;xx<=r0;xx++,b0+=k0,b1+=k1){let b2=1-b0-b1;if(b0<-.00001||b1<-.00001||b2<-.00001)continue;let iz=b0*S[2]+b1*S[5]+b2*S[8],idx=yy*W+xx;if(iz<=zb[idx])continue;zb[idx]=iz;let ar=baseR,ag=baseG,ab=baseB;
     if(useAlbedo){let uvx=(UV[0]*b0+UV[2]*b1+UV[4]*b2)/iz,uvy=(UV[1]*b0+UV[3]*b1+UV[5]*b2)/iz,ix=(layer*4096+((Math.floor(uvy*64)&63)*64+(Math.floor(uvx*64)&63)))*4;ar=.35*ar+.65*albedo[ix];ag=.35*ag+.65*albedo[ix+1];ab=.35*ab+.65*albedo[ix+2];texReads++;}
     let off=idx*4;pix[off]=Math.min(255,ar*light*sunRGB[0]+255*shine);pix[off+1]=Math.min(255,ag*light*sunRGB[1]+255*shine);pix[off+2]=Math.min(255,ab*light*sunRGB[2]+255*shine);pix[off+3]=255;
    }
   }
  }
 }
}
function draw(box,mode,alias){if(!state.ready)return;let stamp=[box.visualSerial,box.w.t,box.w.motor,mode,alias,canvas.clientWidth].join('/');if(stamp===frameStamp)return;let now=performance.now();if(now-lastNow<65&&box.w.t!==0)return;lastNow=now;frameStamp=stamp;size();let sc=records(box,alias,mode),F=norm(sub(sc.target,sc.eye)),R=norm(cross(F,[0,1,0])),U=cross(R,F);
 // TEEF look() defines screen-right as cross(up, backward), same basis R.
 let f=(H/2)/Math.tan(sc.fov*Math.PI/360),cam={eye:sc.eye,f:F,r:R,u:U,sx:f,sy:f};
 sky();raster(meshes.chamber,[0,0,0,0],cam);raster(meshes['hackney-context'],[0,0,0,0],cam);for(let [name,pose] of sc.q){if(pose.every(Number.isFinite))raster(meshes[name],pose,cam)}
 ctx.putImageData(image,0,0);
 state.receipt={engine:'TEEF source mesh · CPU compatibility',texmatLayers:78,sourceSkin:true,frame:++state.draws,sourceTriangles:meshes['Human-09-LOD0'].tris,renderedTriangles:rendered,materialSamples:texReads,routePoint:sc.hero,rig:rig.diagnostics,camera:mode,width:W,height:H,luminarSource:false,note:'CPU material raster; GPU actor shadow pass unavailable'};
}
window.TEEFBoxEngine={draw,allowStep,state};
async function boot(){let p=await Promise.all(names.map(n=>unpack(n+'.bin.gz')));for(let i=0;i<names.length;i++)meshes[names[i]]=makeMesh(p[i]);let [rb,mt,al,ast]=await Promise.all([unpack('Human-09-LOD0.rig.gz'),unpack('texmat.bin.gz'),unpack('albedo.bin.gz'),fetch('assets/astral.json').then(r=>r.json())]);textures=new Uint8Array(mt);albedo=new Uint8Array(al);if(textures.length!==78*64*64*4||albedo.length!==textures.length)throw Error('Invalid native TexMat pages');astral=ast;let v=astral.samples[53];sun=norm(v.sun);sunRGB=v.sunRGB.map(v=>clamp(v,.75,1.25));rig=window.TEEF_H09.bind(p.at(-1),rb);skin=new Uint8Array(p.at(-1).slice(0));meshes['Human-09-LOD0']=makeMesh(skin.buffer);groundIndex(meshes.chamber);state.ready=true;state.receipt={engine:'TEEF source mesh · CPU compatibility',texmatLayers:78,sourceSkin:true,sourceTriangles:meshes['Human-09-LOD0'].tris,frame:0,luminarSource:false};window.dispatchEvent(new Event('teef-ready'))}
boot().catch(e=>{state.error=e.message;window.dispatchEvent(new Event('teef-failed'))})
})();
