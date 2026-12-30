"""Actual source day playback verification, synthetic analytic boundary cases."""
from collections import Counter
from pathlib import Path
import json,math
import controlled_playback as cp
C=Counter()
def prove(op,ji,diagnostic=False):
 t=cp.load_exact(op,ji,'2026-12-29',diagnostic);s=t.source
 assert t.at(t.arrival[0]-.1)['phase']=='inactive' and t.at(t.departure[-1]+.1)['phase']=='inactive'
 graham=0;maxv=0.;prev=-1
 for i,(a,d) in enumerate(zip(t.arrival,t.departure)):
  assert a+1e-8>=s.arr[i] and d+1e-8>=s.dep[i] and abs((d-a)-(s.dep[i]-s.arr[i]))<1e-7
  aa=t.at(a);dd=t.at(d)
  assert aa['phase']==dd['phase']=='stop_call' and aa['speed_m_s']==dd['speed_m_s']==0
  assert aa['trace_s_mm']==dd['trace_s_mm']==s.join['stop_s_mm'][i]
  C['source_stop_exact_arrival_departure']+=2
 for p in t.profiles:
  assert p.at(0)==(0.,0.,0.) and p.at(p.duration)==(p.distance,0.,0.)
  for b in (p.ta*p.scale,(p.ta+p.tc)*p.scale):
   a=p.at(max(0,b-1e-6));z=p.at(min(p.duration,b+1e-6))
   assert abs(a[0]-z[0])<2*cp.CAP*1e-6+1e-8 and abs(a[1]-z[1])<=2e-6+1e-8
   C['phase_continuity']+=1
 for k in range(math.ceil(t.arrival[0]*4),math.floor(t.departure[-1]*4)+1):
  tt=k/4;z=t.at(tt);assert z==t.at(tt)
  assert z['speed_m_s']<=cp.CAP+1e-8 and z['speed_m_s']>=0
  assert -cp.BRAKE-1e-8<=z['longitudinal_accel_m_s2']<=cp.ACC+1e-8
  assert z['trace_s_mm']>=prev and z['chosen_map_lane'] is None and z['native_dispatch'].startswith('HOLD')
  prev=z['trace_s_mm'];maxv=max(maxv,z['speed_m_s'])
  if 190398 in z['source_priority_corridors'] or 190831 in z['source_priority_corridors']:graham+=1
  C['repeat_quarter_seconds']+=1
 if s.pattern['line']=='38':
  assert graham>0;C['graham_source_corridor_samples']+=graham
 return {'operator':op,'journey':ji,'line':s.pattern['line'],'status':t.status,'stop_calls':len(t.arrival),'preview_max_speed_m_s':maxv,'source_start_seconds':s.arr[0],
         'source_finish_seconds':s.dep[-1],'preview_finish_seconds':round(t.departure[-1],6),'finish_delay_seconds':round(t.departure[-1]-s.dep[-1],6),
         'maximum_stop_delay_seconds':round(max(a-b for a,b in zip(t.arrival,s.arr)),6),'graham_source_corridor_quarter_second_samples':graham}
def main():
 for d in (.001,10.,100.,1000.):
  for T in (0.,.001,100.,1000.):
   p=cp.Profile.build(d,T);assert p.duration>=T-1e-10 and p.at(p.duration)==(d,0.,0.)
   C['analytic_short_long_profiles']+=1
 try:cp.load_exact('MN',796589,'2026-12-29')
 except ValueError:C['speed_evidence_gate_fail_closed']+=1
 else:raise AssertionError('held trip admitted')
 try:cp.load_exact('MN',761957,'2027-02-01')
 except ValueError:C['date_gate_fail_closed']+=1
 else:raise AssertionError('invalid date admitted')
 trips=[prove('IF',106683),prove('IF',108028),prove('LG',145696),prove('BE',26485),prove('MN',761957),prove('MN',796589,True)]
 out={'checks':dict(C),'trips':trips,'note':'Longitudinal arclength preview; no lateral dynamics, collisions, stops Y or native route/legal authorization.'}
 (cp.D/'controlled-proof.json').write_text(json.dumps(out,indent=2)+'\n');print(json.dumps(out,indent=2))
if __name__=='__main__':main()
