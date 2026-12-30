import csv, pathlib, re, json, hashlib, zipfile
p=pathlib.Path('/tmp/rugid-reaction')
T=[];proof=[]
for v in range(5):
 r=list(csv.DictReader((p/f'v{v}'/'trace.csv').open()));T.append(r);log=(p/f'v{v}'/'events.log').read_text();stats=(p/f'v{v}'/'run.log').read_text();commit=[int(x)for x in re.findall(r'COMMIT symbolic containment source \d+ tick (\d+)',log)]
 assert len(r)==int(re.search(r'poses=(\d+)',stats).group(1))
 assert all(int(q['tick'])==i and 0<=float(q['attention'])<=1 and 0<=float(q['shock'])<=1 and int(q['rejected'])==0 for i,q in enumerate(r))
 assert all(float(q['gate'])==0 for q in r[:1650])
 assert all(int(q['rescue'])==0 for q in r[:1650])
 assert sum(int(q['startle']) for q in r)==(2 if v in [2,4] else 3)
 for i in commit:
  assert int(r[i]['budget'])==int(r[i-1]['budget'])-1
  assert int(r[i]['active'])==int(r[i-1]['active'])-1
 assert len(commit)==(1 if v in [2,4] else 3)
 assert (float(r[-1]['gate'])>2.64)==(v<2)
 if v in [2,4]: assert int(r[-1]['active'])==1 and int(r[-1]['rescue'])==1
 if v==3: assert int(r[-1]['active'])==0 and int(r[-1]['rescue'])==0
 proof.append(dict(variant=v,poses=len(r),commits=commit,external_rescue_tick=next((int(q['tick'])for q in r if int(q['rescue'])),None),first_gate=next((int(q['tick'])for q in r if float(q['gate'])>0),None),max_x=max(float(q['x'])for q in r),min_x=min(float(q['x'])for q in r),vertices=int(re.search(r'vertices=(\d+)',stats).group(1))))
assert T[0][:112]==T[1][:112]
assert T[0][112]['goalx']=='0.4' and T[1][112]['goalx']=='-0.4'
assert (p/'v0/trace.csv').read_bytes()==(p/'capture/trace.csv').read_bytes()
assert (p/'v0/events.log').read_bytes()==(p/'capture/events.log').read_bytes()
z=zipfile.ZipFile(p/'RUGID-Reaction-Lab-Source-QA.zip');assert z.testzip() is None
print(json.dumps({'cases':proof,'poses':sum(q['poses']for q in proof),'vertices':sum(q['vertices']for q in proof),'exact_initial_prefix_ticks':112,'native_media_permuted_replay_exact':True,'archive_members':len(z.namelist())},indent=2))
