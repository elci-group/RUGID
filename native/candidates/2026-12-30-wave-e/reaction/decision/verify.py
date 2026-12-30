import csv,json,math,re
from pathlib import Path as P
from hashlib import sha256
def read(i):return list(csv.DictReader(open(f'v{i}/trace.csv')))
def H(i):return sha256(P(f'v{i}/trace.csv').read_bytes()).hexdigest()
R={i:read(i)for i in range(8)}
assert all(R[i][:119]==R[0][:119]for i in (1,2,4,7))
assert R[3][:155]==R[0][:155]
assert R[1][:260]==R[5][:260]
assert H(0)==H(6)
out={'same_prefix_ticks_0_to_1_2_4_7':119,'changed_cue_prefix_0_to_3':155,'late_gate_change_prefix_1_to_5':260,'reordered_exact':True,'variants':{}}
expected={0:(0,0,True),1:(1,1,True),2:(1,1,True),3:(0,1,True),4:(2,2,False),5:(1,1,False),6:(0,0,True),7:(1,1,True)}
for i,L in R.items():
 assert [int(x['tick'])for x in L]==list(range(len(L)))
 assert max(int(x['checked_count'])for x in L)<=2
 k=next(j for j,x in enumerate(L)if x['known_route']=='1')
 assert k==119 and L[k]['source2_sample']=='1'
 assert all(x['choice']=='-1' and x['known_route']=='0' for x in L[:k])
 first=next(j for j,x in enumerate(L)if int(x['choice'])>=0)
 assert first==k
 assert int(L[first]['choice'])==expected[i][0] and int(L[-1]['choice'])==expected[i][1] and (L[-1]['success']=='1')==expected[i][2]
 assert 'penetrations=0' in P(f'v{i}/qa.log').read_text() and 'walker_rejects=0' in P(f'v{i}/qa.log').read_text()
 for row in L:
  for c,risk,seconds,effort in [('control_cost','observed_control_risk',10.,.80),('retreat_cost','observed_route_risk',8.,.65)]:
   if float(row[c])>=0:assert abs(float(row[c])-(seconds+8*float(row[risk])+float(row['effort_weight'])*effort))<1e-5
 for t,row in enumerate(L):
  if row['token_state']=='3':
   assert row['grip']=='1' and max(abs(float(row['gapL'])),abs(float(row['gapR'])))<.004
   assert math.dist(tuple(float(row['token_'+a])for a in 'xyz'),tuple(float(L[t-1]['token_'+a])for a in 'xyz'))<.007
 start=next(j for j,x in enumerate(L)if x['token_state']=='1')
 a=[(float(L[j+1]['token_y'])-2*float(L[j]['token_y'])+float(L[j-1]['token_y']))*3600 for j in range(start+2,start+15)]
 assert max(abs(v+9.81)for v in a)<.006
 exit_=next((j for j,x in enumerate(L)if x['success']=='1'),None)
 if exit_ is not None:
  row=L[exit_];engage=int(row['choice'])==0
  gx,gz,gwidth=(-.93,3.35,.70)if engage else (1.03,5.65,.77)
  assert float(row['min_actor_z'])>gz+.07
  assert float(row['min_actor_x'])>gx-gwidth and float(row['max_actor_x'])<gx+gwidth
  assert float(row['control_gate' if engage else 'retreat_gate'])>=.99
  if engage:assert row['token_state']=='6'
  else:assert row['token_state']=='2'
 if i==3:
  j=155;assert L[j]['source2_sample']=='1' and L[j]['rewind']=='1'
  assert not any(x['token_state'] in ('3','6')for x in L)
 if i==4:assert all(x['step_count']=='0' and x['token_state']!='6' for x in L)
 if i==5:
  assert L[260]['source2_sample']=='1' and L[260]['retreat_eligible']=='0'
  assert max(float(x['root_z'])for x in L)<5.30 and L[-1]['retreat_gate']=='0'
 result={'source2_first_observation':k,'first_decision':first,'initial_choice':int(L[first]['choice']),'final_choice':int(L[-1]['choice']),'cost_engagement':float(L[first]['control_cost']),'cost_retreat':float(L[first]['retreat_cost']),'observed_risks':[float(L[first]['observed_control_risk']),float(L[first]['observed_route_risk'])],'effort_weight':float(L[first]['effort_weight']),'actual_cost':100-float(L[-1]['reserve']),'reserve':float(L[-1]['reserve']),'exit_tick':exit_,'contact_ticks':sum(x['token_state']=='3'for x in L),'physical_steps':int(L[-1]['step_count']),'sha256':H(i)}
 out['variants'][str(i)]=result
P('qualification.json').write_text(json.dumps(out,indent=2)+'\n')
print(json.dumps(out,indent=2))
