#!/usr/bin/env python3
"""Check reproducible game state and native movement evidence, not real injury data."""
import csv, json, re, pathlib, math, sys, hashlib, statistics
D=pathlib.Path(sys.argv[1]) if len(sys.argv)>1 else pathlib.Path('.')
def rows(p):return list(csv.DictReader((D/p).open()))
prob=rows('probability.csv')
assert len(prob)==4
for a,b in zip(prob,prob[1:]):
 for k in ['delay_p','mobility_p','lost_p','any_p','raw_loss_sec']:assert float(b[k])>float(a[k])
for p in prob:
 for event in ['delay','mobility','lost']:assert abs(int(p[event+'_count'])/100000-float(p[event+'_p']))<.006
 assert sum(int(p[e+'_count']) for e in ['clean','delay','mobility','lost'])==100000
expected=[['0','0','0','0'],['1','1','0','0'],['1','1','1','1']]
expectedResult=[['0','0','0','0'],['1','0','0','0'],['1','0','2','3']]
data=[]
for i,name in enumerate(['cautious','balanced','bold']):
 stem=f'risk-{i}-8-396';t=rows(stem+'.csv');events=rows(stem+'-events.csv');choices=[x for x in events if x['type']=='DECISION'];gates=[x for x in events if x['type']=='GATE'];assert len(gates)==len(choices)==4
 assert [a['branch'] for a in choices]==expected[i] and [a['outcome'] for a in gates]==expectedResult[i]
 for a in choices:assert (float(a['risk_cost'])<float(a['safe_cost']))==(a['branch']=='1')
 assert [a['branch'] for a in gates]==expected[i]
 assert all(float(a['clearance'])>0 and float(a['sole_gap'])>=-1e-5 for a in t)
 p=(D/('media-'+name+'.log')).read_text() if (D/('media-'+name+'.log')).exists() else (D/(name+'.log')).read_text()
 m=dict(re.findall(r'(\w+)=([^\s]+)',p));assert int(m['accepted_ticks'])==len(t)
 assert m['rejected']=='0' and m['obstacle_AABB_overlap']=='0' and float(m['planted_slip'])==0
 assert m['finished']==('0' if i==2 else '1') and m['terminal_loss']==('1' if i==2 else '0')
 result={'policy':m['policy'],'risk_profile':i,'seed':396,'full_ticks':len(t),'completion_or_loss_seconds':int(m['end'])/60,'finished':bool(int(m['finished'])),'attempt_lost':bool(int(m['terminal_loss'])),'native_mesh_vertex_samples':int(m['near_vertices']),'physical_obstacle_AABB_clearance_m':float(m['physical_clearance_m']),'distance_m':float(m['distance_m']),'max_link_residue_m':float(m['max_source_length_residue_m']),'choices':choices,'gates':gates,'effects':[]}
 for j,event in enumerate(gates):
  start=int(event['tick']);k=int(event['outcome'])
  if k in [1,2]:
   expectedTicks=132 if k==1 else 180;span=t[start:start+expectedTicks]
   assert [int(x['remaining']) for x in span]==list(range(expectedTicks,0,-1))
   v=[float(x['v'])for x in span];tail=v[30:]
   result['effects'].append({'event':k,'stage':j+1,'requested_effect_ticks':expectedTicks,'actual_root_speed_mps_median':statistics.median(v),'actual_speed_tail_max_mps':max(tail),'actual_distance_during_effect_m':math.hypot(float(span[-1]['x'])-float(t[start-1]['x']),float(span[-1]['z'])-float(t[start-1]['z']))})
  elif k==3:
   assert i==2 and j==3 and all(x['outcome']=='3' and x['gate_crossings']=='4' for x in t[start:])
   result['effects'].append({'event':3,'stage':j+1,'post_loss_native_deceleration_distance_m':math.hypot(float(t[-1]['x'])-float(t[start-1]['x']),float(t[-1]['z'])-float(t[start-1]['z']))})
 data.append(result)
assert len({tuple(float(x['roll']) for x in a['gates']) for a in data})==1
assert data[0]['completion_or_loss_seconds']>data[1]['completion_or_loss_seconds']
print(json.dumps({'scope':'fictional configured gameplay probabilities, native stationary-world course traces; no medical injury prediction','probability_samples':400000,'probabilities':prob,'same_seed':396,'selected_seed_purpose':'explicit deterministic coverage witness for delay, mobility, and terminal loss; not statistically representative single race','total_native_ticks':sum(x['full_ticks'] for x in data),'native_mesh_vertex_samples':sum(x['native_mesh_vertex_samples'] for x in data),'policies':data},indent=2))
