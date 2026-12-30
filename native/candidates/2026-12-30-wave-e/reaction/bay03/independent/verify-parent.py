import pathlib as P,csv,hashlib,re,json,math,zipfile
D=P.Path('/tmp/rugid-reaction-astra-v3')
r=[list(csv.DictReader((D/f'trace-{i}.csv').open())) for i in range(7)]
assert r[0][:119]==r[1][:119] and r[0][119]!=r[1][119]
assert (D/'trace-0.csv').read_bytes()==(D/'trace-5.csv').read_bytes()
checks=[]
for i,T in enumerate(r):
 assert all(int(x['tick'])==j for j,x in enumerate(T));firstgate=None;token_spent=None;clamped=0;max_step=0
 for j,x in enumerate(T):
  move=float(x['gate'])
  if move>0 and firstgate is None:firstgate=j
  if j and int(x['token'])<int(T[j-1]['token']):
   assert token_spent is None and int(T[j-1]['token'])==1 and x['token']=='0' and x['keydest'] in ['2','3'];token_spent=j
  for k in ['p0','p1','k']:
   if x[k+'s']=='3':
    assert x['contact']=='1' and max(abs(float(x['gapL'])),abs(float(x['gapR'])))<.004
    if j:
     dx=math.dist([float(x[k+c])for c in 'xyz'],[float(T[j-1][k+c])for c in 'xyz']);assert dx<.007;max_step=max(max_step,dx)
    clamped+=1
 assert bool(firstgate)==(i in [0,5])
 if firstgate is not None:
  y=T[firstgate];assert y['window']=='1' and y['keydest']=='2' and y['p0s']==y['p1s']=='6' and int(y['clear_streak'])>=45
 assert T[-1]['keydest']==str([2,3,-1,2,-1,2,3][i])
 q=(D/f'qa{i}.txt').read_text();assert 'sampled_prop_overlap_ticks=0' in q and 'sampled_source_body_overlap_ticks=0' in q
 checks.append(dict(case=i,ticks=len(T),choice=int(T[-1]['keydest']),token_spent=token_spent,clamped_ticks=clamped,max_clamped_step_m=max_step,gate_begin=firstgate,integrity=float(T[-1]['integrity']),final_fragment_states=[int(T[-1][k+'s'])for k in ('p0','p1')]))
event=(D/'events-0.txt').read_text();assert '119 PREEMPT_BEFORE_GRIP field relay' in event and '420 DEFER_UNTIL_RELEASE reserve relay' in event and '760 EXTERNAL lift window 0 missed' in event
alt=(D/'events-1.txt').read_text();assert '194 GRIP fragment 1' in alt and '771 TOKEN_TRANSFERRED reserve relay' in alt
for i in [0,1]:
 p=D/f'capture{i}'/f'trace-{i}.csv';assert p.read_bytes()==(D/f'trace-{i}.csv').read_bytes()
z=zipfile.ZipFile(D/'RUGID-Reaction-Bay-03-Source-QA.zip');assert z.testzip() is None
print(json.dumps(dict(cases=checks,total_native_trace_ticks=sum(len(x)for x in r),identical_counterfactual_prefix=119,reverse_packet_exact=True,capture_headless_exact=True,archive_crc=True),indent=2))
