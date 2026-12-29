from pathlib import Path
s=Path('original-race.mjs').read_text()
s=s.replace("this.flagUntil=0;this.events=[];this.finishAt=null;this.chequered=false;this.winnerLaps=0;","this.flagUntil=0;this.events=[];this.finishAt=null;this.chequered=false;this.winnerLaps=0;this.ruleVersion=2;this.suspended=0;this.signalTime=null;this.stewards=[];this.nextCase=1;this.flagOrder=[];this.scRelease=false;this.mandatoryCompounds=['M','H'];")
s=s.replace("pitTimer:0,stops:0,finish:null,dnf:false,collTime:-100,","pitTimer:0,stops:0,finish:null,dnf:false,collTime:-100,lastCrossing:null,penaltyServed:0,serviceCases:[],pitBox:75+15*Math.floor(i/2),")
start=s.index(' penalize(');end=s.index(' step(dt',start)
s=s[:start]+''' // Deterministic game steward panel: evidence is simulation telemetry, not a human decision.
 penalize(c,sec,msg){if(![5,10].includes(sec))throw new Error('unsupported penalty');let d={id:this.nextCase++,car:c.id,issued:+this.t.toFixed(3),type:'TIME_STOP',seconds:sec,reason:msg,reference:'FIA B1.9.5/6 (tariff is a game rule)',status:'PENDING',evidence:{lap:c.laps,sector:c.sector,s:+c.s.toFixed(3),speedKmh:+(c.vel*3.6).toFixed(1),flag:this.flag,pit:c.pit}};this.stewards.push(d);c.penalty+=sec;this.record(c,'STEWARDS C'+d.id+' · '+msg+' • +'+sec+'s pending');return d.id}
 requestPit(c,tyre){if(!TYRES[tyre]||c.dnf||c.dsq||c.finish!==null||this.phase==='DONE')return;if(c.pit==='NONE'){if(c.pitRequest&&c.nextTyre===tyre)return;c.pitRequest=true;c.nextTyre=tyre;this.record(c,'Pit request · '+tyre)}}
 start(){if(this.phase==='GRID')this.phase='LIGHTS'}
 setFlag(flag,seconds){const priority={GREEN:0,YELLOW:1,VSC:2,SC:3,RED:4};if(!Number.isFinite(seconds)||seconds<=0||priority[flag]<priority[this.flag])return false;
  if(this.flag===flag){this.flagUntil=Math.max(this.flagUntil,this.t+seconds);return true}
  this.flag=flag;this.flagUntil=this.t+seconds;this.scRelease=false;
  this.flagOrder=this.cars.filter(c=>!c.dnf&&c.finish===null).sort((a,b)=>b.s-a.s||a.id-b.id).map(c=>c.id);
  this.record(null,'RACE CONTROL · '+flag+' · no overtaking');return true}
 yellow(seconds=12){return this.setFlag('YELLOW',seconds)}
 vsc(seconds=20){return this.setFlag('VSC',seconds)}
 red(seconds=15){return this.setFlag('RED',seconds)}
 safety(seconds=35){return this.setFlag('SC',seconds)}
 green(){this.flag='GREEN';this.flagOrder=[];this.scRelease=false;this.record(null,'RACE CONTROL · GREEN')}
 order(){let rank=(c)=>c.dsq?3:c.classified?0:2;if(this.phase==='DONE')return [...this.cars].sort((a,b)=>rank(a)-rank(b)||b.laps-a.laps||((a.finish??a.lastCrossing??Infinity)+a.penalty)-((b.finish??b.lastCrossing??Infinity)+b.penalty)||a.id-b.id);
  return [...this.cars].sort((a,b)=>{if(a.finish!==null&&b.finish!==null)return b.laps-a.laps||(a.finish+a.penalty)-(b.finish+b.penalty);if(a.finish!==null)return -1;if(b.finish!==null)return 1;if(a.dnf!==b.dnf)return a.dnf?1:-1;return b.s-a.s||a.id-b.id})}
 pending(c){return this.stewards.filter(x=>x.car===c.id&&x.status==='PENDING')}
 startBox(c){let occupied=this.cars.some(o=>o!==c&&o.pitBox===c.pitBox&&!o.dnf&&['SERVICE','PENALTY'].includes(o.pit));if(occupied){c.pit='QUEUE';c.s=Math.floor(c.s/this.track.length)*this.track.length+c.pitBox-6;c.vel=0;return}
  c.s=Math.floor(c.s/this.track.length)*this.track.length+c.pitBox;c.vel=0;
  let cases=this.pending(c);c.serviceCases=cases.map(x=>x.id);let wait=cases.reduce((a,x)=>a+x.seconds,0);c.serviceDuration=2.6+c.id%5*.14+Math.min(c.damage,1)*4;
  c.pit=wait>0?'PENALTY':'SERVICE';c.pitTimer=wait||c.serviceDuration;
  if(wait)this.record(c,'Pit box · stand still '+wait+'s before work');
 }
 serveBox(c){let served=0;for(let id of c.serviceCases){let x=this.stewards.find(d=>d.id===id);if(x?.status==='PENDING'){x.status='SERVED';x.servedAt=+this.t.toFixed(3);served+=x.seconds}}
  c.penalty=Math.max(0,c.penalty-served);c.penaltyServed+=served;c.serviceCases=[];c.pit='SERVICE';c.pitTimer=c.serviceDuration;this.record(c,'STEWARDS · '+served+'s served, tyre work permitted')}
 finalize(){
  // A compound breach is adjudicated after the flag, not allowed to terminate another car's race early.
  for(let c of this.cars){if(c.finish!==null&&(c.used.size<2||!this.mandatoryCompounds.some(t=>c.used.has(t)))){c.dsq=true;this.record(c,'STEWARDS · DSQ: mandatory dry tyre rule')}}
  let rank=[...this.cars].filter(c=>!c.dsq&&c.finish!==null).sort((a,b)=>b.laps-a.laps||a.finish+a.penalty-b.finish-b.penalty||a.id-b.id);let winner=rank[0];
  this.winnerLaps=winner?.laps??0;for(let c of this.cars){c.classified=!!winner&&!c.dsq&&c.laps>=Math.floor(this.winnerLaps*.9);for(let x of this.pending(c)){x.status='TIME_ADDED';x.finalAt=+this.t.toFixed(3)}}
  this.phase='DONE';this.record(null,winner?'Final classification · winner #'+winner.id:'Race closed · no classified winner');
 }
''' +s[end:]
s=s.replace("if(this.phase==='GRID'||this.phase==='DONE')return;","if(!Number.isFinite(dt)||dt<=0||dt>10)throw new Error('invalid fixed step');if(this.phase==='GRID'||this.phase==='DONE')return;")
s=s.replace("this.t+=dt;let tr=this.track;if(this.flag!=='GREEN'&&this.t>=this.flagUntil){this.flag='GREEN';this.record(null,'Green flag')}\n if(this.t>=7200&&this.finishAt===null)this.finishAt=(Math.floor(this.order()[0].s/tr.length)+2)*tr.length;\n let previous=this.order(),ranks=new Map(previous.map((c,i)=>[c.id,i]));",
'''this.t+=dt;let tr=this.track,preTime=this.t-dt;
 // Red suspension is an arcade stationary hold, not a real pit-lane convoy. No service or progress.
 if(this.flag==='RED'){this.suspended+=Math.min(dt,Math.max(0,this.flagUntil-preTime));for(let c of this.cars)if(!c.dnf&&c.finish===null)c.vel=0;if(this.t>=this.flagUntil){this.flag='GREEN';this.safety(12);this.record(null,'Rolling resumption behind safety control')}return}
 if(this.flag!=='GREEN'&&this.t>=this.flagUntil){if(this.flag==='SC'){if(!this.scRelease){this.scRelease=true;this.record(null,'SC IN THIS LAP · resume at control line')}}else this.green()}
 let active=this.cars.filter(c=>!c.dnf&&c.finish===null);
 if(!this.chequered&&active.length&&this.t>=Math.min(7200+this.suspended,10800)&&this.finishAt===null){
  let lead=active.reduce((a,b)=>a.s>=b.s?a:b);this.finishAt=Math.min(tr.laps,Math.floor(Math.max(0,lead.s)/tr.length)+2)*tr.length;this.record(null,'RACE CONTROL · time limit reached; final lap target '+Math.round(this.finishAt/tr.length))}
 // Snapshot all pre-step positions. Sorting in place or using mutated opponents produces array-order dependent incidents.
 let previous=active.map(c=>({id:c.id,s:c.s,lateral:c.lateral,vel:c.vel,pit:c.pit,dnf:c.dnf,finish:c.finish})).sort((a,b)=>b.s-a.s||a.id-b.id),ranks=new Map(previous.map((c,i)=>[c.id,i]));
 let pre=new Map(previous.map(c=>[c.id,c])),crossings=[],neutral=this.flag!=='GREEN';
 // Local physical traffic includes lapped cars by wrapped forward gap; rank order remains unwrapped.
 const nearest=(c)=>{let o=pre.get(c.id),best=null,gap=Infinity;for(let a of previous){if(a.id===c.id||a.pit!==o.pit)continue;let d=tr.wrap(a.s-o.s);if(d>1e-6&&d<gap){gap=d;best=a}}return {car:best,gap}};
''')
# Iterate canonical order so tie queue servicing deterministic irrespective input array
s=s.replace("for(let c of this.cars){if(c.dnf||c.finish!==null)continue;let manual=", "for(let id of previous.map(x=>x.id)){let c=this.cars.find(x=>x.id===id);if(c.dnf||c.finish!==null)continue;let manual=")
# Since canonical previous sorting means faster ahead updates before trailing, interactions use pre snapshots, except damage mutation when actual rear-end.
s=s.replace("if(c.pitRequest&&c.pit==='NONE'&&ss>8&&ss<40)","if(c.pitRequest&&c.pit==='NONE'&&ss>=8&&ss<40)")
start=s.index(" if(c.pit==='ENTRY'||");end=s.index(" }else{",start)
s=s[:start]+''' if(['ENTRY','LANE','QUEUE','PENALTY','SERVICE','EXIT'].includes(c.pit)){
  if(c.pit==='ENTRY'){c.lateral=clamp(c.lateral+dt*2,-4,6.5);if(ss>=40)c.pit='LANE'}
  if(c.pit!=='ENTRY')c.lateral=6.5;
  if(['LANE','EXIT'].includes(c.pit)&&c.vel>22.222+.5&&!c.pitSpeeding){c.pitSpeeding=true;this.penalize(c,5,'Pit lane speeding')}
  if(c.pit==='QUEUE'){this.startBox(c);continue}
  if(c.pit==='LANE'&&ss>=c.pitBox-.45){this.startBox(c);continue}
  if(c.pit==='PENALTY'){c.pitTimer-=dt;c.vel=0;if(c.pitTimer<=1e-7)this.serveBox(c);continue}
  if(c.pit==='SERVICE'){c.pitTimer-=dt;c.vel=0;if(c.pitTimer<=1e-7){c.tyre=c.nextTyre;c.wear=0;c.temp=70;c.damage=Math.max(0,c.damage-.4);c.stops++;c.pit='EXIT';this.record(c,'Pit service complete · '+c.tyre)}continue}
  if(c.pit==='EXIT'&&ss>=290){c.used.add(c.tyre);c.pit='NONE';c.pitRequest=false;c.lateral=2.4;this.record(c,'Pit exit · compound used')}
  if(c.pit!=='NONE'){let limit=c.pit==='LANE'?Math.min(22.222,Math.sqrt(2*8*Math.max(0,c.pitBox-ss))):22.222;th=clamp((limit-c.vel)/3,0,1);br=clamp((c.vel-limit)/3,0,1)}
''' +s[end:]
# Prevent neutralization overtakes local check and collision uses snapshots. Actual physical overlap in wrapped location.
s=s.replace("let a=previous[ranks.get(c.id)-1];if(a&&a.s-c.s<28&&a.s-c.s>0", "let {car:a,gap}=nearest(c);if(a&&gap<28&&gap>0")
s=s.replace("if(this.flag==='YELLOW'||this.flag==='SC'||this.flag==='RED'){let vmax=this.flag==='RED'?0:this.flag==='SC'?25:45;", "if(this.flag!=='GREEN'){let vmax=this.flag==='RED'?0:this.flag==='SC'?25:this.flag==='VSC'?34:45;")
s=s.replace("let ahead=previous[ranks.get(c.id)-1];if(ahead&&!ahead.dnf&&ahead.finish===null&&ahead.pit===c.pit){let gap=ahead.s-c.s;", "let {car:ahead,gap}=nearest(c);if(ahead&&ahead.pit===c.pit){")
s=s.replace("ahead.damage=clamp(ahead.damage+.07,0,1);", "let targetCar=this.cars.find(x=>x.id===ahead.id);targetCar.damage=clamp(targetCar.damage+.07,0,1);")
s=s.replace("if(c.vel<1)c.dnf=true","if(c.vel<1){c.dnf=true;this.record(c,'Retired: fuel exhausted')}")
# Remove old chequered and crossing logic, implement coherent post-step.
a=s.index(" if(this.flag!=='GREEN'&&ahead&&");s=s[:a]+''' // A stopped car cannot create a second pit service, nor pass the box by a full simulation tick.
 if(c.pit==='LANE'&&tr.wrap(c.s)>=c.pitBox-.45){this.startBox(c)}
 }
 // Enforce neutral order from actual pre-step rank after all proposals. Pit users are exempt
 // from track order while on distinct lanes; no authoritative SC vehicle/blue flag system yet.
 if(neutral||this.flag!=='GREEN'){let leader=null;for(let o of previous){let c=this.cars.find(x=>x.id===o.id);if(c.dnf||c.finish!==null||c.pit!=='NONE'||o.pit!=='NONE')continue;
  if(leader&&c.s>leader.s-.1&&o.s<=pre.get(leader.id).s){c.s=Math.max(o.s,leader.s-.1);c.vel=Math.min(c.vel,leader.vel);if(c.id===1&&!auto&&this.t-c.collTime>2){this.penalize(c,5,'Attempted pass under neutralisation');c.collTime=this.t}}
  leader=c}}
 for(let o of previous){let c=this.cars.find(x=>x.id===o.id);if(c.dnf||c.finish!==null)continue;let lap=Math.max(0,Math.floor(c.s/tr.length)),oldLap=Math.max(0,Math.floor(o.s/tr.length));
  for(let n=oldLap+1;n<=lap;n++){let crossing=preTime+dt*clamp((n*tr.length-o.s)/Math.max(c.s-o.s,1e-9),0,1);c.lastLap=crossing-c.lapStart;c.best=c.best===null?c.lastLap:Math.min(c.best,c.lastLap);c.lapStart=crossing;c.laps=n;c.lastCrossing=crossing;this.record(c,'Lap '+n+' complete');crossings.push({car:c,lap:n,time:crossing})}
  c.sector=tr.wrap(c.s)<tr.sectors[0]?1:tr.wrap(c.s)<tr.sectors[1]?2:3}
 crossings.sort((a,b)=>a.time-b.time||a.car.id-b.car.id);
 const threshold=this.finishAt??tr.length*tr.laps;
 for(let x of crossings){let c=x.car;
  if(!this.chequered&&x.lap*tr.length>=threshold-1e-7){this.chequered=true;this.signalTime=x.time;this.winnerLaps=x.lap;this.record(c,'RACE CONTROL · chequered flag')}
  if(this.chequered&&x.time>=this.signalTime-1e-9&&c.finish===null){c.finish=x.time;c.s=x.lap*tr.length;this.record(c,'Finished')}
 }
 if(this.scRelease&&this.flag==='SC'&&crossings.some(x=>x.car.id===previous[0]?.id))this.green();
 if(this.chequered){for(let c of this.cars){if(c.finish===null&&!c.dnf&&this.t-this.signalTime>Math.max(240,2*tr.length/30)){c.dnf=true;this.record(c,'Race closed · did not reach flag')}}}
 if(this.cars.every(c=>c.dnf||c.finish!==null))this.finalize();
 }
}
'''
Path('race.mjs').write_text(s)
