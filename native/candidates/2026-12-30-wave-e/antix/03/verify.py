import csv,re,json,pathlib,math
p=pathlib.Path(__file__).parent
def rows(f):return list(csv.DictReader(f.open()))
def summ(f):return dict(re.findall(r'(\w+)=([^ ]+)',f.read_text().splitlines()[-1]))
a=[];b=[];runs=[]
for i in range(7):
 t=rows(p/f'r{i}/live.csv');q=rows(p/f'r{i}/branches.csv');s=summ(p/f'r{i}/run.log');a.append(t);b.append(q)
 assert all(int(x['tick'])==j for j,x in enumerate(t))
 assert all(float(x['mesh_gap'])>0 for x in t)
 assert sum(int(x['worker_steps']) for x in t)==int(s['worker_ticks'])
 assert max(int(x['worker_steps']) for x in t)==int(s['max_worker'])<=24
 assert sum(int(x['held']) for x in t)==int(s['hold_ticks'])
 assert all(x['outcome']=='pending' for x in t[:158])
 assert t[158]['outcome']==s['outcome']
 assert float(t[157]['z'])>=1.65 and float(t[156]['z'])<1.65
 if i in (0,1,2,6):
  assert len(q)==4 and all(int(x['ready_tick'])<158 for x in q)
  assert all(x['trigger_state']==t[157]['pose_hash'] and x['trigger_tick']=='158' for x in q)
  assert sorted((int(x['id']),int(x['feasible'])) for x in q)==[(0,1),(1,1),(2,1),(3,0)]
 if i in (0,1):
  choice=int(s['branch']);ticket=next(x for x in q if int(x['id'])==choice)
  assert t[-1]['branch_hash']==ticket['forecast_hash'] and len(t)-158==int(ticket['forecast_ticks'])
  assert all(x['forecast_match']=='1' and x['forecast_state']==x['pose_hash'] for x in t[158:])
  assert t[158]['branch']==str(choice) and int(s['hold_ticks'])==0
  assert all(float(x['speed'])>.75 for x in t[158:168])
 if i in (2,3):assert int(s['branch'])==-1 and int(s['finish'])==-1 and int(s['hold_ticks'])==120
 if i in (4,5):assert int(s['branch_tick'])==170 and int(s['hold_ticks'])==12
 if i==6:
  assert s['invalidations']=='1' and t[300]['observed_revision']=='3' and t[300]['held']=='1'
  assert all(x['forecast_match']=='1' for x in t[158:300]) and all(x['held']=='1' for x in t[300:])
  assert int(s['finish'])==-1
 runs.append(dict(mode=i,**{k:int(s[k]) for k in ['trigger','branch_tick','branch','finish','ready','worker_ticks','max_worker','hold_ticks','forecast_ticks_checked','forecast_ticks_exact','invalidations','mesh_vertices']},min_transition_speed=float(s['min_transition_speed']),min_mesh_gap=float(s['min_mesh_gap']),frames=len(t),ready_latest=max([int(x['ready_tick']) for x in q],default=-1)))
for t in a[1:]:assert [x['pose_hash'] for x in t[:158]]==[x['pose_hash'] for x in a[0][:158]]
assert b[0]==b[1]==b[2]==b[6]
print(json.dumps(dict(runs=runs,executed_ticks=sum(x['frames'] for x in runs),speculative_work_slots=sum(x['worker_ticks'] for x in runs),mesh_vertices=sum(x['mesh_vertices'] for x in runs),success_ticks_saved=runs[5]['finish']-runs[0]['finish'],failure_ticks_saved=runs[4]['finish']-runs[1]['finish'],checks=['physical approach exact all seven','conditional branch tickets exact regardless outcome','both ready before outcome','exact native forecast-to-real branch traces','stale/unfinished forecasts do not authorize','reactive control 12 ticks waiting','observation revision 3 invalidates running branch','positive actual mesh separation']),indent=2))
