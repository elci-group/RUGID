"""Pinned timetable/speed audit: published planned times preserved, dispatch gate separate."""
from pathlib import Path
from collections import defaultdict,Counter
import json,gzip,hashlib,os,sys,math
P=Path(__file__).resolve().parent
W1=Path(os.environ.get('TEEF_WAVE01_ROOT','/tmp/teef-london-bus-wave01-swarm/root')).resolve()
W2=Path(os.environ.get('TEEF_WAVE02_ROOT','/tmp/teef-london-bus-wave02')).resolve()
D=P/'data';D.mkdir(exist_ok=True)
def rows(p):
 with gzip.open(p,'rt') as z:
  for l in z:yield json.loads(l)
def gzwrite(name,items):
 with (D/name).open('wb') as f,gzip.GzipFile(fileobj=f,mode='wb',mtime=0,filename='') as z:
  for j in items:z.write((json.dumps(j,separators=(',',':'))+'\n').encode())
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def above(d_mm,seconds,mph):
 return d_mm*100>44704*mph*seconds
def duration(d_m,cap=8.9408,acc=0.8,dec=1.0):
 # minimum time for a rest-to-rest longitudinal trip following arclength.
 k=.5/acc+.5/dec
 v=min(cap,math.sqrt(d_m/k));return v/acc+v/dec+max(0.,d_m-k*v*v)/v
def main():
 a=W1/'data';b=W2/'data'
 base_shapes={j['pattern_id']:j for j in rows(a/'shape-joins.ndjson.gz')};new_shapes={j['pattern_id']:j for j in rows(b/'projection-shapes.ndjson.gz')}
 assert set(base_shapes).isdisjoint(new_shapes);shapes=base_shapes|new_shapes
 patt={j['id']:j for j in rows(a/'patterns.ndjson.gz') if j['id'] in shapes}
 st={j['id']:j for j in rows(a/'stops.ndjson.gz')}
 source=[]; c=Counter();by=defaultdict(Counter);out=[];peak=[];new_peak=[];audit=defaultdict(Counter);active_patterns=set();held_patterns=set();admissible_patterns=set()
 for f in sorted((W1/'service').glob('*.ndjson.gz'))+[b/'new-movement-service.ndjson.gz']:
  wave=2 if f.name=='new-movement-service.ndjson.gz' else 1
  source.append({'name':f.name,'source_wave':wave,'sha256':digest(f)})
  for j in rows(f):
   if not j[-1]:continue
   op,ji,pi,block,start,mask,drive,dwell,_=j
   q=shapes[pi];arcs=q['stop_s_mm'];assert len(drive)==len(arcs)-1 and len(dwell)==len(arcs) and all(x>0 for x in drive)
   ds=[v-u for u,v in zip(arcs,arcs[1:])];sp=[d/t for d,t in zip(ds,drive)]
   i=max(range(len(sp)),key=sp.__getitem__);v=sp[i];n=mask.bit_count();p=patt[pi];line=p['line']
   c['templates']+=1;c['dated_instances']+=n;c['legs']+=len(ds);active_patterns.add(pi);by[line]['templates']+=1
   audit[wave]['templates']+=1;audit[wave]['dated_instances']+=n
   for mph in (20,30,40,50,60,70):
    hit=sum(above(d,t,mph) for d,t in zip(ds,drive))
    if hit:
     c[f'templates_mean_over_{mph}mph']+=1;c[f'dated_instances_mean_over_{mph}mph']+=n;c[f'legs_mean_over_{mph}mph']+=hit
     audit[wave][f'templates_mean_over_{mph}mph']+=1
   ans='PREVIEW_CAP_REQUIRED'
   if above(ds[i],drive[i],70):ans='HOLD_ABSOLUTE_70MPH_CONTRADICTION'
   elif above(ds[i],drive[i],50):ans='HOLD_UNVERIFIED_HIGH_SPEED_GEOMETRY'
   # Universal UK maximum is not route legality. 50mph hold is conservative project policy,
   # requiring road class + length + valid signed limits; no inference of actual legal exceedance.
   c[ans]+=1;c[ans+'_dated']+=n;audit[wave][ans]+=1
   if ans.startswith('HOLD'):
    held_patterns.add(pi);by[line][ans]+=1
    u,w=p['calls'][i],p['calls'][i+1];s1,s2=st[u[2]],st[w[2]]
    record={'operator':op,'journey_id':ji,'pattern':pi,'line':line,'direction':p['direction'],'run':q['run'],'leg_index':i,
     'from_stop_point':u[2],'to_stop_point':w[2],'from_atco':s1['atco'],'to_atco':s2['atco'],'from_name':s1['name'],'to_name':s2['name'],
     'from_stop_s_mm':arcs[i],'to_stop_s_mm':arcs[i+1],'distance_mm':ds[i],'drive_seconds':drive[i],
     'mean_mph':round(v/447.04,6),'date_mask':mask,'wave':wave,'status':ans}
    out.append(record);peak.append(record)
    if wave==2:new_peak.append(record)
   else:admissible_patterns.add(pi)
   # Conservative 20mph preview pace model diagnostics. No assertion of legal cap across every road.
   # Preserve actual source dwell; if late, catch up only within cap and acceleration envelope.
   late=0.;m=0.
   for d,t in zip(ds,drive):
    late=max(0.,late+duration(d/1000.)-t);m=max(m,late)
   if late>1e-7:c['preview_finishes_late_templates']+=1;c['preview_finishes_late_instances']+=n
   if m>1e-7:c['preview_any_call_late_templates']+=1
   if ans=='PREVIEW_CAP_REQUIRED' and late>1e-7:c['preview_eligible_finish_late_templates']+=1
   if ans=='PREVIEW_CAP_REQUIRED' and m>1e-7:c['preview_eligible_any_call_late_templates']+=1
   if late>60:c['preview_finish_late_gt60s_templates']+=1
   c['preview_finish_delay_s_sum']+=round(late,6)
 assert c['templates']==166458 and c['dated_instances']==921812 and audit[2]['templates_mean_over_50mph']==75
 out.sort(key=lambda x:(x['operator'],x['journey_id']))
 gzwrite('dispatch-holds.ndjson.gz',out)
 rr={'version':'20261223','source_service_dates':['2026-12-22','2027-01-21'],
  'source_pin':[{'name':'wave01 shape-joins','sha256':digest(a/'shape-joins.ndjson.gz')},{'name':'wave02 projection-shapes','sha256':digest(b/'projection-shapes.ndjson.gz')},*source],
  'counts':dict(c),'by_wave':{str(k):dict(v) for k,v in audit.items()},'active_patterns':len(active_patterns),'patterns_with_at_least_one_hold':len(held_patterns),
  'patterns_with_at_least_one_preview_template':len(admissible_patterns),
  'preview_contracts':sum(v['templates']>v['HOLD_ABSOLUTE_70MPH_CONTRADICTION']+v['HOLD_UNVERIFIED_HIGH_SPEED_GEOMETRY'] for v in by.values()),
  'actual_native_road_speed_authorizations':0,
  'cap_profile':{'preview_mph':20,'accel_m_s2':.8,'brake_m_s2':1.,'note':'Illustrative conservative preview, not verified per-road law or manufacturer dynamics.'},
  'worst_source_schedule_inferences':sorted(peak,key=lambda j:-j['mean_mph'])[:10],
  'worst_wave02_source_schedule_inferences':sorted(new_peak,key=lambda j:-j['mean_mph'])[:10],
  'global_speed_source':'https://www.gov.uk/speed-limits',
  'note':'Absolute contradictions are between THIS source-shape inference and published plan, not actual bus violations. High-speed holds are an engineering safety gate, not legal adjudication.'}
 (D/'speed-audit-receipt.json').write_text(json.dumps(rr,indent=2)+'\n')
 print(json.dumps({k:rr[k] for k in ('counts','by_wave','active_patterns','patterns_with_at_least_one_hold','patterns_with_at_least_one_preview_template','preview_contracts')},indent=2))
if __name__=='__main__':main()
