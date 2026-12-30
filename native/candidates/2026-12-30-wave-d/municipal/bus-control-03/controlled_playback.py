"""Fail-closed scheduled longitudinal replay; pace limited, never changes published schedule."""
from dataclasses import dataclass
from bisect import bisect_right
from datetime import date
from pathlib import Path
import sys,os,math,json,argparse
import speed_audit as audit
sys.path.insert(0,str(audit.W1));import playback as pb
P=audit.P;D=audit.D
CAP=20*.44704;ACC=.8;BRAKE=1.0
@dataclass(frozen=True)
class Profile:
 distance:float
 peak:float
 ta:float
 tc:float
 td:float
 scale:float
 @property
 def duration(self):return (self.ta+self.tc+self.td)*self.scale
 @classmethod
 def build(cls,d,Tmin,cap=CAP,acc=ACC,brake=BRAKE):
  if not all(math.isfinite(k) and k>0 for k in (d,cap,acc,brake)) or not math.isfinite(Tmin):raise ValueError('invalid profile')
  k=.5/acc+.5/brake;v=min(cap,math.sqrt(d/k))
  ta=v/acc;td=v/brake;tc=max(0.,(d-k*v*v)/v)
  T=ta+tc+td;scale=max(1.,Tmin/T)
  return cls(d,v,ta,tc,td,scale)
 def at(self,t):
  if t<=0:return 0.,0.,0.
  if t>=self.duration:return self.distance,0.,0.
  u=t/self.scale;v=self.peak;ta=self.ta;tc=self.tc;td=self.td
  # exact continuous triangular/trapezoid path; time stretch lowers all derivative magnitudes.
  if u<ta:
   a=v/ta;return .5*a*u*u,a*u/self.scale,a/self.scale**2
  if u<ta+tc:return .5*v*ta+v*(u-ta),v/self.scale,0.
  z=u-ta-tc; b=v/td
  return min(self.distance,.5*v*ta+v*tc+v*z-.5*b*z*z),max(0.,v-b*z)/self.scale,-b/self.scale**2
@dataclass
class Controlled:
 source:pb.Trip
 arrival:list
 departure:list
 profiles:list
 status:str
 @classmethod
 def build(cls,t,status='PREVIEW_CAP_REQUIRED',diagnostic=False):
  # Prior geometric replay is never a native dispatch permission. Unknown map speed limits remain native HOLD.
  if status.startswith('HOLD') and not diagnostic:raise ValueError('movement template on speed-evidence HOLD')
  arr=[float(t.arr[0])];dep=[arr[0]+(t.dep[0]-t.arr[0])]
  ps=[];arcs=t.join['stop_s_mm']
  for i,(a,b) in enumerate(zip(arcs,arcs[1:])):
   p=Profile.build((b-a)/1000.,t.arr[i+1]-dep[i]);ps.append(p)
   actual=max(float(t.arr[i+1]),dep[i]+p.duration)
   arr.append(actual);dep.append(actual+(t.dep[i+1]-t.arr[i+1]))
  return cls(t,arr,dep,ps,'DIAGNOSTIC_ONLY_'+status if status.startswith('HOLD') else status)
 def at(self,t):
  s=self.source;arcs=s.join['stop_s_mm']
  if t<self.arrival[0] or t>self.departure[-1]:return {'phase':'inactive','native_dispatch':'HOLD_UNVERIFIED_ROAD_SPEEDS'}
  j=min(len(self.arrival)-1,bisect_right(self.arrival,t)-1);is_stop=t<=self.departure[j] or j==len(self.arrival)-1
  if is_stop:d,v,a=0.,0.,0.
  else:d,v,a=self.profiles[j].at(t-self.departure[j])
  pos=arcs[j]+round(d*1000)
  wall=pb.localtime(s.day,t)
  statuses={}
  for ln in s.lanes:
   i=ln['lane']
   if ln['s0_mm']<=pos<ln['s1_mm'] and i in s.laneby:statuses[i]=pb.lane_status(s.laneby[i],wall)
  return {'phase':'stop_call' if is_stop else 'driving','stop_call':s.pattern['calls'][j][2] if is_stop else None,
   'service_seconds':t,'wall_clock':wall.isoformat(),'trace_s_mm':pos,'x_y_bng':s.position(pos),
   'speed_m_s':round(v,8),'longitudinal_accel_m_s2':round(a,8),'current_stop_arrival_delay_s':round(self.arrival[j]-s.arr[j],6),
   'source_priority_corridors':statuses,'chosen_map_lane':None,'native_dispatch':'HOLD_UNVERIFIED_ROAD_SPEEDS','preview_status':self.status}
def load_exact(op,ji,service_day,diagnostic=False):
 w1,w2=audit.W1,audit.W2;d1=w1/'data';d2=w2/'data'
 delta=next((j for j in audit.rows(d2/'new-movement-service.ndjson.gz') if j[0]==op and j[1]==ji),None)
 f=w1/'service'/f'{op}.ndjson.gz'
 j=delta if delta else next((j for j in audit.rows(f) if j[1]==ji and j[0]==op),None)
 if not j or not j[-1]:raise ValueError('No source-admitted headless template')
 holds={(q['operator'],q['journey_id']):q['status'] for q in audit.rows(D/'dispatch-holds.ndjson.gz')}
 status=holds.get((op,ji),'PREVIEW_CAP_REQUIRED')
 if status.startswith('HOLD') and not diagnostic:raise ValueError('movement template on speed-evidence HOLD')
 p=next(q for q in pb.nd(d1/'patterns.ndjson.gz') if q['id']==j[2])
 loc=d2/'projection-shapes.ndjson.gz' if delta else d1/'shape-joins.ndjson.gz'
 q=next(x for x in pb.nd(loc) if x['pattern_id']==j[2]);k=(p['line'],p['direction'],q['run'])
 r=next(x for x in pb.nd(d1/'run-geometry.ndjson.gz') if (x['line'],x['direction'],x['run'])==k)
 lanes=pb.readgz(d1/'lane-joins.json.gz')+pb.readgz(d2/'new-lane-joins.json.gz')
 lby={q['id']:q for q in pb.readgz(d1/'lane-register.json.gz')['features']}
 t=pb.Trip.build({'journey':j,'shape_join':q,'pattern':p,'service_day':service_day},r,[x for x in lanes if (x['contract_line'],x['direction'],x['run'])==k],lby)
 return Controlled.build(t,status,diagnostic)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('operator');p.add_argument('journey',type=int);p.add_argument('--day',default='2026-12-29');p.add_argument('--at-service-second',type=float);p.add_argument('--diagnostic-held',action='store_true');a=p.parse_args()
 try:t=load_exact(a.operator,a.journey,a.day,a.diagnostic_held)
 except (OSError,ValueError) as e:raise SystemExit(str(e))
 if a.at_service_second is not None:print(json.dumps(t.at(a.at_service_second),separators=(',',':')))
 else:
  for k in sorted(set(range(math.ceil(t.arrival[0]),math.floor(t.departure[-1])+1,5))|set(t.arrival)|set(t.departure)):
   print(json.dumps(t.at(k),separators=(',',':')))
if __name__=='__main__':main()
