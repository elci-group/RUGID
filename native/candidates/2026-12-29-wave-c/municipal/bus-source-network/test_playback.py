from __future__ import annotations
import csv,hashlib,math,json,copy,sys
from collections import Counter
from datetime import date
from pathlib import Path
import playback
P=Path(__file__).parent; D=P/'data';SV=P/'service'
def fail(fn):
 try:fn()
 except ValueError:return
 raise AssertionError('bad input did not fail closed')
def main():
 count=Counter();anchors=[]
 trips=playback.load_demo();assert trips
 for t in trips:
  count['demo_trips']+=1
  assert t.query(t.arr[0]-1)['phase']=='inactive' and t.query(t.dep[-1]+1)['phase']=='inactive'
  assert len(t.arr)==len(t.dep)==len(t.pattern['calls'])
  d1=[];eligible=[];closed=[]
  for j,(a,d) in enumerate(zip(t.arr,t.dep)):
   for tt in (a,d):
    x=t.query(tt)
    assert x['phase']=='stop_call' and x['stop_call']==t.pattern['calls'][j][2]
    assert x['trace_s_mm']==t.join['stop_s_mm'][j]
    count['exact_stop_calls_arrival_departure']+=1
   assert t.query(a)['x_y_bng']==t.query(d)['x_y_bng']
   count['dwell_stationary_checks']+=1
  last=-1; active=set();x=Counter()
  for sec in range(t.arr[0],t.dep[-1]+1):
   a=t.query(sec);b=t.query(sec);assert a==b and a['trace_s_mm']>=last
   if sec==t.arr[0]:assert a['trace_s_mm']==t.join['stop_s_mm'][0]
   if sec==t.dep[-1]:assert a['trace_s_mm']==t.join['stop_s_mm'][-1]
   assert a['chosen_map_lane'] is None
   c={int(k) for k,v in a['priority_corridors'].items() if v=='SOURCE_PRIORITY_WINDOW'}
   if len(c)==1 and a['phase']=='driving':
    k=next(iter(c));assert t.query(sec,open_map_lanes=c)['chosen_map_lane']==k
    assert t.query(sec,open_map_lanes=c,closed_lanes=c)['chosen_map_lane'] is None
    active.add(k);count['map_edge_contract_true_and_closure_tests']+=2
   for l,v in a['priority_corridors'].items():x[v]+=1
   last=a['trace_s_mm'];count['exact_repeat_monotone_seconds']+=1
   if a['source_clock'][:10]!=str(t.day):count['after_midnight_wall_day_seconds']+=1
  anchors.append({'op_journey':t.id,'service_day':str(t.day),'line':t.pattern['line'],'direction':t.pattern['direction'],
   'wall_start':t.query(t.arr[0])['source_clock'],'wall_end':t.query(t.dep[-1])['source_clock'],
   'stop_calls':len(t.arr),'clip_distance_m':(t.join['stop_s_mm'][-1]-t.join['stop_s_mm'][0])/1000,
   'actual_lane_candidates_seen':sorted(active),'seconds_in_each_priority_evidence':dict(x)})
 assert count['after_midnight_wall_day_seconds']>0
 # Date gating uses actual mask bits; outside range and inactive date both reject.
 fail(lambda:playback.checked_day(date(2027,1,22),1))
 fail(lambda:playback.checked_day(date(2026,12,23),1))
 fail(lambda:playback.checked_day(date(2026,12,22),1<<31))
 fail(lambda:playback.along([[-1,0],[-1,0]]))
 t=trips[0]
 e=json.loads((SV/'demo-journeys.json').read_text())[0]
 r=next(x for x in playback.nd(D/'run-geometry.ndjson.gz') if (x['line'],x['direction'],x['run'])==(t.pattern['line'],t.pattern['direction'],t.join['run']))
 for k in ('reversed_shape_stop_order','wrong_direction','missing_drive','bad_date','held_trip'):
  a=copy.deepcopy(e)
  if k=='reversed_shape_stop_order':a['shape_join']['stop_s_mm'].reverse()
  elif k=='wrong_direction':a['shape_join']['direction']=3
  elif k=='missing_drive':a['journey'][6].pop()
  elif k=='bad_date':a['service_day']='2026-12-21'
  elif k=='held_trip':a['journey'][-1]=False
  fail(lambda:playback.Trip.build(a,r,[],{}));count['source_mismatch_fails_closed']+=1
 # Source direction and time probes each use real retained lane records.
 lane=next(x for x in t.laneby.values() if x['source_status']=='Live' and x['bus_text_status']=='bus_named_in_source_vehicle_field' and
    x['hours_parsed_conservatively']['weekday']['intervals_min'] and 0<x['hours_parsed_conservatively']['weekday']['intervals_min'][0][0]<1440 and x['carriageway_text']=='Nearside')
 start,end=lane['hours_parsed_conservatively']['weekday']['intervals_min'][0]
 dt=lambda d,s:playback.localtime(d,s*60)
 day=date(2026,12,29)
 assert playback.lane_status(lane,dt(day,start))=='SOURCE_PRIORITY_WINDOW'
 assert playback.lane_status(lane,dt(day,start-1))=='OUTSIDE_WINDOW'
 assert playback.lane_status(lane,dt(date(2026,12,25),start))=='HOLD_BANK_HOLIDAY'
 no=copy.deepcopy(lane);no['bus_text_status']='unknown'
 assert playback.lane_status(no,dt(day,start))=='HOLD_INELIGIBLE'
 count['direct_source_lane_window_and_holiday_checks']+=4
 O={'tests':dict(count),'sample_actual_lane_time':{'id':lane['id'],'road':lane['road_name'],'weekday_min':[start,end]},'admitted_demo_trips':anchors,
    'map_lane_edges_admitted':0,'note':'Independent exact status and geometry integration with external map-edge availability mock for routing API, no native title or actual lane geometry admission.'}
 (SV/'playback-proof.json').write_text(json.dumps(O,indent=2));print(json.dumps(O,indent=2))
if __name__=='__main__':main()
