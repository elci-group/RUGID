import csv,json,re
from pathlib import Path
events=list(csv.DictReader(open('survival-events.csv')))
log=Path('render.log').read_text() if Path('render.log').exists() and 'verified_all=1' in Path('render.log').read_text() else Path('run.log').read_text()
rows=[dict(re.findall(r'(\w+)=([^\s]+)',line)) for line in log.splitlines() if line.startswith('case=')]
assert len(rows)==9
D={int(a['case']):a for a in rows}
assert [int(D[i]['winner']) for i in range(9)]==[1,0,0,1,-2,-1,0,-2,1]
assert all(int(a['rejected'])==int(a['overlap'])==0 and float(a['min_separation'])>1 and float(a['planted_drift'])==0 and float(a['max_root_tick'])<.02 for a in rows)
assert D[4]['held']==D[7]['held']=='90' and D[5]['held']=='0'
assert D[5]['complete']=='0' and D[5]['terminal']=='0' and all(int(x)>=0 for x in D[5]['arrivals'].split('/'))
assert D[6]['terminal']==D[8]['terminal']=='1' and D[7]['complete']=='1'
for e in events:
 if e['event']=='UTILITY':
  k=int(e['body']);c=int(e['case']);social={6:[0,0],7:[1,1],8:[1,0]}[c][k]
  solo=100-2.10/.72-20*social;co=100-4/.72-1.5+3*social
  assert abs(solo-float(e['value0']))<1e-6 and abs(co-float(e['value1']))<1e-6
  assert e['detail']==('SOLO' if solo>co else 'COOP')
for case in (0,1):
 caseevents=[e for e in events if int(e['case'])==case];state={0:[0,.45 if case==0 else .92],1:[0,.92 if case==0 else .45]}
 for e in caseevents:
  k=int(e['body'])
  if e['event']=='CONTEST_UTILITY':
   pts,res=state[k]
   def util(p,r):return 2*p+1.3*r-(10 if r<.17 else 0)
   a=util(pts+1,res-.22);b=util(pts,min(1,res+.24))
   assert abs(a-float(e['value0']))<1e-7 and abs(b-float(e['value1']))<1e-7
   choose=res>=.22 and a>b
   assert e['detail']==('COMMIT_GAME_POINT' if choose else 'RECOVER_GAME_RESERVE')
   state[k]=[pts+1,res-.22] if choose else [pts,min(1,res+.24)]
  if e['event']=='CONTEST_STATE':
   assert abs(state[k][0]-float(e['value0']))<1e-7 and abs(state[k][1]-float(e['value1']))<1e-7
def first_event(case,kind):
 return min(int(e['tick']) for e in events if int(e['case'])==case and e['event']==kind)
for i in (4,7):
 contacts=[int(e['tick']) for e in events if int(e['case'])==i and e['event']=='CONTACT']
 assert len(contacts)==2 and first_event(i,'COOP_RESOLVED')-max(contacts)>=89
assert not any(int(e['case'])==5 and e['event']=='COOP_RESOLVED' for e in events)
summary={'cases':len(rows),'native_simulation_ticks':sum(int(a['ticks']) for a in rows),'native_body_poses':2*sum(int(a['ticks']) for a in rows),'near_source_vertices':sum(int(a['vertices']) for a in rows),'min_sampled_body_AABB_clearance_m':min(float(a['min_separation']) for a in rows),'max_root_tick_m':max(float(a['max_root_tick']) for a in rows),'max_arm_step_deg':max(float(a['arm_tick_max']) for a in rows),'rejected':0,'overlap':0,'planted_anchor_drift':0,'all_utility_decisions_recomputed':True,'cooperation_negative_verified':True,'outcomes':{i:{k:D[i][k] for k in ('winner','ticks','arrivals','rounds','held','survival')} for i in range(9)}}
Path('qualification.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))
