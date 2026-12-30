/* Fieldbox 1.0. No imports. The agent is constructed without a world or catalogue. */
const Fieldbox=(()=>{'use strict';
const dt=1/30, clamp=(x,a,b)=>Math.min(b,Math.max(a,x)), norm=(x,y)=>Math.hypot(x,y);
const fields=[
{name:'Skitter',tag:'01 / SWARMLET',desc:'Small and quick; darts along the crossing.',size:.27,pace:1.8,wave:[1,.16,.08],freq:.53},
{name:'Bulwark',tag:'02 / GIANT',desc:'Large and slow; presses into the choke point.',size:.68,pace:.47,wave:[.08,1,.2],freq:.81},
{name:'Blink wisp',tag:'03 / PHASER',desc:'An erratic, floating guardian with a flickering aura.',size:.41,pace:1.08,wave:[.22,.1,1],freq:1.17}];
const bodies=[
{name:'Foldshield',tag:'A / FOLDED',desc:'A concertina body with articulated ribs.',response:[[1.5,.23,.14],[.16,.77,.11],[.21,.11,.91]]},
{name:'Halo spindle',tag:'B / ROTARY',desc:'A suspended flywheel inside a compact frame.',response:[[.17,.15,.96],[.66,1.57,.17],[.91,.11,.28]]},
{name:'Chime ward',tag:'C / STACKED',desc:'A loose stack of ceramic discs.',response:[[.77,.09,.12],[.31,.11,.17],[.28,.04,1.45]]},
{name:'Inert replica',tag:'Ø / CONTROL',desc:'A lookalike body that has no field coupling.',response:[[0,0,0],[0,0,0],[0,0,0]]},
{name:'Empty chamber',tag:'− / BASELINE',desc:'No aide spawns. Measures the field alone.',response:[[0,0,0],[0,0,0],[0,0,0]]}];
const verbs=['compress','twist','tap'];function rng(seed){let s=seed>>>0;return()=>{s=(Math.imul(s,1664525)+1013904223)>>>0;return s/4294967296}}
function world(fi,bi,seed){let r=rng(seed), f=fields[fi], b=bodies[bi]; let off=r()*6.28, variance=.88+r()*.24;
 let x0=2.45+r()*1.15,y0=3.2+r()*.55; const p={x:.95+r()*.65,y:3.3+r()*.35,vx:0,vy:0};
 let w={p,body:{x:x0,y:y0},t:0,charge:.88,velocity:0,hold:0,held:0,record:0,work:0,travel:0,done:'',contact:false,carried:false,goal:{x:8.32,y:3.5},encounter:false,blocked:0,impacts:0,reserve:1,creature:{x:5.8,y:3.5},motor:-1,phase:off,fi,bi,trail:[],series:[.88]};
 w.source=()=>w.creature;
 w.observe=()=>{let o=w.body,d=norm(o.x-p.x,o.y-p.y);/* one anonymous rigid body inside observation radius; no name, profile, or hidden response */
 return {x:p.x,y:p.y,body:bi!==4&&d<4.8?{x:o.x,y:o.y}:null,t:w.t,gauge:w.charge,contact:w.contact,carried:w.carried,goal:{...w.goal},nearby:Math.hypot(p.x-w.creature.x,p.y-w.creature.y)<3?{x:w.creature.x,y:w.creature.y}:null,reserve:w.reserve};};
 w.step=a=>{if(w.done)return;w.t+=dt;const preX=p.x,preY=p.y, dx=a.x||0,dy=a.y||0,n=norm(dx,dy),speed=1.85;
 p.vx+=(clamp(dx/(n||1)*Math.min(n,1),-1,1)*speed-p.vx)*.16;p.vy+=(clamp(dy/(n||1)*Math.min(n,1),-1,1)*speed-p.vy)*.16;
 p.x=clamp(p.x+p.vx*dt,.32,8.68);p.y=clamp(p.y+p.vy*dt,3,4);
 if(w.allowStep&&!w.allowStep(p.x,p.y)){p.x=preX;p.y=preY;p.vx=0;p.vy=0} let cr=w.creature, cs=f.size, alerted=Math.abs(p.x-cr.x)<2.45, hop=fi===2?Math.sign(Math.sin(w.t*1.85+off)):Math.sin(w.t*f.pace+off);
 let targetX=alerted?clamp(p.x,4.85,6.3):5.72+.38*hop;
 let targetY=alerted?p.y:3.5+.4*Math.sin(w.t*f.pace*1.8+off);
 cr.x+=clamp(targetX-cr.x,-dt*f.pace,dt*f.pace);cr.y+=clamp(targetY-cr.y,-dt*f.pace,dt*f.pace);
 if(p.x>=4.02)w.encounter=true;
 let dist=norm(cr.x-p.x,cr.y-p.y), reach=.72+cs;
 if(w.encounter&&w.charge>.34&&dist<reach&&preX<cr.x){p.x=Math.min(p.x,cr.x-Math.sqrt(Math.max(0,reach*reach-(cr.y-p.y)**2)));p.x=Math.max(3.52,p.x);w.blocked+=dt;w.reserve=Math.max(0,w.reserve-dt*(.024+.005*cs));w.impacts++}
 if(w.carried){w.body.x=p.x+.13;w.body.y=p.y+.08}
 
 w.travel+=norm(p.x-preX,p.y-preY);w.contact=bi!==4&&norm(w.body.x-p.x,w.body.y-p.y)<.62;
 if(w.contact&&a.grip)w.carried=true;w.motor=w.contact&&Number.isInteger(a.motor)&&a.motor>=0&&a.motor<3?a.motor:-1;
 let v=w.motor<0?[0,0,0]:b.response[w.motor], c=v.reduce((s,k,i)=>s+k*f.wave[i],0)/1.6;
 let s=w.source(),spread=.91+.09*Math.exp(-.1*norm(s.x-w.body.x,s.y-w.body.y));
 let source=.91+.082*Math.sin(w.t*f.freq+off)+.036*Math.cos(w.t*.61+off);
 let raw=.40*(source-w.charge)-.65*c*variance*spread;
 w.velocity+=(raw-w.velocity)*.28; w.charge=clamp(w.charge+dt*w.velocity,.015,1.35);
 if(w.motor>=0)w.work+=dt;
 w.hold=w.charge<=.34?w.hold+dt:0;w.record=Math.max(w.record,w.hold);
 if(w.encounter&&norm(p.x-w.goal.x,p.y-w.goal.y)<.27)w.done='escaped';else if(w.reserve<=0)w.done='overwhelmed';else if(w.t>=35)w.done='timeout';
 if(Math.round(w.t/dt)%5===0){w.trail.push([p.x,p.y]);if(w.trail.length>65)w.trail.shift();w.series.push(w.charge);if(w.series.length>211)w.series.shift();}
 };return w}
function agent(seed){const r=rng(seed^0xa4121),phase=r()*6.28;const h={seen:null,n:[0,0,0],mean:[0,0,0],events:[],action:'Scanning',mode:'search',age:0,motor:-1,base:0,ref:0,p0:0,last:null,amples:0,best:-1,forecast:null};
 let order=[0,1,2].map(i=>({i,v:r()})).sort((a,b)=>a.v-b.v).map(x=>x.i);
 const report=(t,title,v,kind)=>{h.events.unshift({t,title,v,kind});if(h.events.length>30)h.events.pop()};
 const pick=()=>{let i=order.find(i=>!h.n[i]);if(i!==undefined)return i;
 let m=Math.max(...h.mean),best=h.mean.indexOf(m);if(m<.055){let sorted=order.slice().sort((a,b)=>h.n[a]-h.n[b]);return sorted[0]}
 return best};
 h.decide=o=>{let a={x:0,y:0,motor:-1,grip:false};
 if(o.body){if(!h.seen)report(o.t,'Object detected','Unlabelled body inside sensor range.','sense');h.seen={...o.body}}
 if(!o.contact){if(h.mode!=='search'&&h.mode!=='approach'){h.mode='search';h.age=0}let dest=h.seen||o.goal;
 let dx=dest.x-o.x,dy=dest.y-o.y,n=norm(dx,dy);h.mode=h.seen?'approach':'search';h.action=h.seen?'Approaching object':'Seeking exit';a.x=dx/(n||1);a.y=dy/(n||1);return a}
 a.grip=true; if(o.carried){let dx=o.goal.x-o.x,dy=o.goal.y-o.y,n=norm(dx,dy);a.x=dx/(n||1);a.y=dy/(n||1)} if(h.mode==='search'||h.mode==='approach'){h.mode='baseline';h.age=0;h.p0=o.gauge;h.m0=null;report(o.t,'Contact established','Sampling the undisturbed field.','sense')}
 h.age+=dt;
 if(h.mode==='baseline'){h.action='Measuring baseline';
 if(h.age>.12&&h.m0===null){h.m0=o.gauge;h.st=o.t}if(h.age>=.47){h.base=(o.gauge-h.m0)/(o.t-h.st);h.motor=pick();h.p0=o.gauge;h.st=o.t;h.age=0;h.mode='probe';h.forecast=h.n[h.motor]?h.mean[h.motor]:null;h.amples++}}
 if(h.mode==='probe'){h.action=(h.n[h.motor]?'Repeating ':'Testing ')+verbs[h.motor];a.motor=h.motor;
 if(h.age>=.79){let rate=(o.gauge-h.p0)/Math.max(dt,o.t-h.st), effect=h.base-rate,i=h.motor;
 h.mean[i]+=(effect-h.mean[i])/(++h.n[i]);h.best=h.mean.indexOf(Math.max(...h.mean));h.last={i,effect,before:h.p0,after:o.gauge,base:h.base,rate};
 report(o.t,verbs[i][0].toUpperCase()+verbs[i].slice(1)+' measured',(100*h.p0).toFixed(0)+' → '+(100*o.gauge).toFixed(0)+' · '+(effect>=0?'−':'+')+Math.abs(effect*100).toFixed(1)+'/s vs drift','probe');
 if(h.n.every(n=>n>0)&&Math.max(...h.mean)>.055){h.motor=h.best;h.mode='sustain';h.forecast=h.mean[h.best];h.age=0;h.p0=o.gauge;report(o.t,'Response selected',verbs[h.best]+' gave the strongest measured reduction.','select')}
 else{h.mode='baseline';h.age=0;h.m0=null;a.motor=-1}}}
 if(h.mode==='sustain'){a.motor=h.motor;h.action='Sustaining '+verbs[h.motor];if(h.age>=1.5){let worsening=o.gauge>h.p0+.012;h.p0=o.gauge;h.age=0;if(worsening){report(o.t,'Prediction missed','Gauge rose; reopening the experiment.','sense');h.mode='baseline';h.m0=null;a.motor=-1}}}return a};return h;}
function trial(fi,bi,seed){const w=world(fi,bi,seed),h=agent(seed);return {w,h,step(){w.step(h.decide(w.observe()))}};}
return {dt,fields,bodies,verbs,world,agent,trial,clamp}
})();
if(typeof module!=='undefined'&&module.exports)module.exports=Fieldbox;
