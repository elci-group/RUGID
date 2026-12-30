import csv,json,pathlib,hashlib
P=pathlib.Path(__file__).resolve().parent
def rows(p):return list(csv.DictReader(open(p)))
def parse(p):return [dict(x.split('=') for x in line.split()) for line in p.read_text().splitlines()]
prev=[rows(pathlib.Path('/tmp/rugid-antix-contingency')/f'r{i}/live.csv') for i in (0,1)]
reports=[]
for m in range(3):
 d=P/f'r{m}';T=rows(d/'ticks.csv');S=parse(d/'result.txt');agg=S[0];a=S[1:]
 caps=(16,8) if m==1 else (108,36)
 for t,x in enumerate(T):
  assert int(x['tick'])==t
  grants=[int(x[f'agent{i}']) for i in range(1,5)]
  assert sum(grants)==int(x['total'])<=caps[0] and max(grants)<=caps[1]
 assert sum(int(x['total']) for x in T)==int(agg['total_work'])
 for i,ag in enumerate(a,1):
  assert sum(int(x[f'agent{i}']) for x in T)==int(ag['work'])
  assert int(ag['checked'])==int(ag['exact']) and float(ag['mesh_gap'])>0 and int(ag['max_gap'])<=1
  # Compare original single-agent recorded Kr fingerprints: independent of other agent work and order.
  want=prev[(i+1)%2];n=len(want) if int(ag['finish'])>=0 else int(ag['trigger'])
  assert all(T[t][f'h{i}']==want[t]['pose_hash'] for t in range(n))
  if int(ag['finish'])>=0:assert int(ag['finish'])==len(want)-1
 if m==0:
  assert all(int(v['finish'])>0 and int(v['hold'])==0 for v in a)
 if m==1:
  assert all(int(v['selected'])==-1 and int(v['hold'])==120 for v in a)
  assert int(a[0]['work'])==1017 and all(int(v['work'])==509 for v in a[1:])
 if m==2:
  assert a[1]['generation']=='2' and a[1]['cancelled']=='1' and a[1]['invalidated_work']=='1560' and int(a[1]['finish'])>0
  assert a[3]['selected']=='-1' and a[3]['rejected']=='1' and a[3]['hold']=='120'
 reports.append({'mode':m,'aggregate':agg,'agents':a,'prior_native_state_exact':sum(len(prev[(i+1)%2]) if int(v['finish'])>=0 else int(v['trigger']) for i,v in enumerate(a,1))})
 assert int(agg['max_work'])==max(int(x['total']) for x in T)
for f in ['ticks.csv','result.txt']:assert (P/'r0'/f).read_bytes()==(P/'replay'/f).read_bytes()
out={'scenarios':reports,'reverse_registration_exact':True,'native_executed_agent_ticks':sum(int(a['finish'])+1 if int(a['finish'])>=0 else int(a['trigger'])+120 for r in reports for a in r['agents']),'speculative_work_slots':sum(int(r['aggregate']['total_work']) for r in reports),'native_skinned_vertices':sum(int(a['verts']) for r in reports for a in r['agents']),'selected_conditional_ticks_exact':sum(int(a['exact']) for r in reports for a in r['agents']),'prior_native_ticks_exact':sum(r['prior_native_state_exact'] for r in reports),'worst_sampled_mesh_gap_m':min(float(a['mesh_gap']) for r in reports for a in r['agents'])}
print(json.dumps(out,indent=2))
