"""Deterministic scheduled bus playback along official iBus data. No map or ETA claim."""
from __future__ import annotations
from dataclasses import dataclass
from datetime import date,datetime,timedelta,time
from zoneinfo import ZoneInfo
from bisect import bisect_right
from pathlib import Path
import gzip, json, csv, math, argparse
P=Path(__file__).resolve().parent;D=P/'data';SV=P/'service'
LONDON=ZoneInfo('Europe/London')
FIRST=date(2026,12,22);END=date(2027,1,22)
# Source https://www.gov.uk/bank-holidays England and Wales. Source bus-lane
# text has no blanket Bank Holiday policy, so hold priority on these dates.
HOLD_DAYS={date(2026,12,25),date(2026,12,28),date(2027,1,1)}
def nd(path):
 with gzip.open(path,'rt',encoding='utf8') as f:
  for l in f:yield json.loads(l)
def readgz(path):
 with gzip.open(path,'rt',encoding='utf8') as f:return json.load(f)
def checked_day(day,mask):
 if not isinstance(day,date) or isinstance(day,datetime) or not FIRST<=day<END: raise ValueError('service day outside pinned version')
 if not isinstance(mask,int) or not 0<mask<1<<31:raise ValueError('invalid date mask')
 if not mask&(1<<(day-FIRST).days):raise ValueError('journey has no exact service on chosen day')
def localtime(day,sec):
 return datetime.combine(day,time(),LONDON)+timedelta(seconds=sec)
def lane_status(lane,localdt):
 if localdt.date() in HOLD_DAYS:return 'HOLD_BANK_HOLIDAY'
 if lane.get('source_status')!='Live' or lane.get('bus_text_status')!='bus_named_in_source_vehicle_field' or lane.get('carriageway_text')!='Nearside':
  return 'HOLD_INELIGIBLE'
 k='sunday' if localdt.weekday()==6 else ('saturday' if localdt.weekday()==5 else 'weekday')
 day=lane['hours_parsed_conservatively'][k]
 if day.get('status')!='parsed':return 'HOLD_UNKNOWN_HOURS'
 m=localdt.hour*60+localdt.minute
 return 'SOURCE_PRIORITY_WINDOW' if any(a<=m<b for a,b in day['intervals_min']) else 'OUTSIDE_WINDOW'
def along(points):
 if not isinstance(points,list) or len(points)<2:raise ValueError('missing polyline')
 q=[];metres=0.0; cum=[]
 for p in points:
  xy=p[:2]
  if len(xy)!=2 or not all(isinstance(k,int) for k in xy):raise ValueError('noninteger source grid')
  if q and xy==q[-1]:continue
  if q:metres+=math.dist(q[-1],xy)
  q.append(xy);cum.append(round(metres*1000))
 if len(q)<2 or any(a>=b for a,b in zip(cum,cum[1:])):raise ValueError('zero distance shape')
 return q,cum
@dataclass(frozen=True)
class Trip:
 id:str; day:date; pattern:dict; join:dict; xy:list; s:list; arr:list; dep:list; lanes:list; laneby:dict
 @classmethod
 def build(cls,entry,route,lbs,laneby):
  j=entry['journey'];p=entry['pattern'];q=entry['shape_join'];day=date.fromisoformat(entry['service_day'])
  op,ji,pi,bi,start,mask,drive,dwell,admitted=j;checked_day(day,mask)
  key=(q['line'],q['run'],q['direction'])
  if not admitted or p['id']!=pi or p['type']!=1 or q['pattern_id']!=pi or p['line']!=q['line'] or p['direction']!=q['direction'] or key!=(route['line'],route['run'],route['direction']):
   raise ValueError('unadmitted or mismatched network identity')
  if len(set(a[1] for a in p['calls']))!=len(p['calls']):raise ValueError('duplicate pattern call identity')
  N=len(p['calls']);s=q['stop_s_mm']
  if N<2 or len(drive)!=N-1 or len(dwell)!=N or len(s)!=N or any(a>=b for a,b in zip(s,s[1:])) or any(t<=0 for t in drive) or any(d<0 for d in dwell):
   raise ValueError('nonmonotonic/timing mismatch')
  pts,d=along(route['points_bng_wgs84_u6'])
  if not 0<=s[0]<s[-1]<=d[-1] or abs(q['run_length_mm']-d[-1])>1:raise ValueError('route arclength mismatch')
  arr=[start];dep=[start+dwell[0]]
  for a,b in zip(drive,dwell[1:]):
   arr.append(dep[-1]+a);dep.append(arr[-1]+b)
  return cls(op+':'+str(ji),day,p,q,pts,d,arr,dep,lbs,laneby)
 def position(self,smm):
  i=max(0,min(len(self.s)-2,bisect_right(self.s,smm)-1));f=(smm-self.s[i])/(self.s[i+1]-self.s[i]);a,b=self.xy[i],self.xy[i+1]
  return [round(a[0]+(b[0]-a[0])*f,3),round(a[1]+(b[1]-a[1])*f,3)]
 def query(self,t,open_map_lanes=frozenset(),closed_lanes=frozenset()):
  if not isinstance(t,int):raise ValueError('integer seconds required')
  if t<self.arr[0] or t>self.dep[-1]:return {'phase':'inactive'}
  j=min(len(self.arr)-1,bisect_right(self.arr,t)-1);arc=self.join['stop_s_mm']
  dwell=t<=self.dep[j] or j==len(self.arr)-1
  if dwell:s=arc[j]
  else:s=arc[j]+(arc[j+1]-arc[j])*(t-self.dep[j])//(self.arr[j+1]-self.dep[j])
  wall=localtime(self.day,t); status={}
  for ln in self.lanes:
   i=ln['lane']
   if ln['s0_mm']<=s<ln['s1_mm'] and i in self.laneby:
    status[i]=lane_status(self.laneby[i],wall)
  fav=[i for i,st in status.items() if st=='SOURCE_PRIORITY_WINDOW']
  # The engine must actually supply a verified, available map lane edge mapped
  # to this official lane ID. No such edges are claimed or packaged.
  chosen=[i for i in fav if i in open_map_lanes and i not in closed_lanes]
  return {'phase':'stop_call' if dwell else 'driving','source_clock':wall.isoformat(),
   'service_seconds':t,'stop_call':self.pattern['calls'][j][2] if dwell else None,'trace_s_mm':s,'x_y_bng':self.position(s),
   'priority_corridors':status,'chosen_map_lane':chosen[0] if len(chosen)==1 and not dwell else None}
def load_demo():
 entries=json.loads((SV/'demo-journeys.json').read_text())
 want={(x['contract_line'],x['direction'],x['shape_join']['run']) for x in entries}
 route={(r['line'],r['direction'],r['run']):r for r in nd(D/'run-geometry.ndjson.gz') if (r['line'],r['direction'],r['run']) in want}
 lanes=readgz(D/'lane-joins.json.gz')
 rr={x['id']:x for x in readgz(D/'lane-register.json.gz')['features']}
 out=[]
 for e in entries:
  k=(e['contract_line'],e['direction'],e['shape_join']['run'])
  out.append(Trip.build(e,route[k],[r for r in lanes if (r['contract_line'],r['direction'],r['run'])==k],rr))
 return out
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--step',type=int,default=5);p.add_argument('--out',type=Path,default=SV/'trip-demo.csv');a=p.parse_args()
 assert 1<=a.step<=60
 with a.out.open('w',newline='') as f:
  w=csv.writer(f);w.writerow(['trip','line','direction','phase','service_clock','wall_clock','easting','northing','stop_id','priority_corridors'])
  for trip in load_demo():
   for t in sorted(set(range(trip.arr[0],trip.dep[-1]+1,a.step))|set(trip.arr)|set(trip.dep)):
    r=trip.query(t)
    w.writerow([trip.id,trip.pattern['line'],trip.pattern['direction'],r['phase'],t,r['source_clock'],*r['x_y_bng'],r['stop_call'],json.dumps(r['priority_corridors'],separators=(',',':'))])
