import csv,json,pathlib,re
P=pathlib.Path(__file__).parent
def read(p):return list(csv.DictReader(p.open()))
def summary(p):return dict(re.findall(r'(\w+)=([^ ]+)',p.read_text().splitlines()[-1]))
reports=[]
for n in range(5):
 a=read(P/f'r{n}/trace.csv');e=read(P/f'r{n}/reviews.csv');s=summary(P/f'r{n}/run.log')
 assert len(a)==int(s['ticks']) and all(float(x['mesh_gap'])>0 for x in a)
 score=0;acc=rej=spent=0;prevActive=0;moving=activeTicks=0;events=[]
 for t,x in enumerate(a):
  assert int(x['tick'])==t
  for i in range(4):assert int(x[f'source{i}'])==max(0,(t-15*i)//60+1)
  if t%15==0:score+=1
  newAcc=int(x['accepted']);newRej=int(x['rejected']);newSpent=int(x['spent'])
  assert newAcc-acc in (0,1) and newRej-rej in (0,1) and newSpent-spent in (0,1)
  if newAcc>acc:score=max(0,score-9);events.append((t,True,x))
  if newRej>rej:events.append((t,False,x))
  assert score==int(x['score'])
  assert 6-newSpent==int(x['credits'])
  wasActive=prevActive!=0 or newSpent>spent
  if wasActive:
   activeTicks+=1
   if float(x['speed'])>.2:moving+=1
  acc,rej,spent,prevActive=newAcc,newRej,newSpent,int(x['active'])
 assert activeTicks==int(s['action_ticks']) and moving==int(s['moving_action_ticks'])
 assert max(int(x['score']) for x in a)==int(s['peak'])
 choices=[x for x in e if x['choice']=='1']
 verified=0
 if n in [0,1,3]:
  assert len(choices)==len(events)
  for c,(tick,ok,q) in zip(choices,events):
   k='ok' if ok else 'fail'
   assert int(c['tick'])+int(c[k+'_ack_offset'])==tick,(n,tick,c)
   assert c[k+'_ack_score']==q['score'] and c[k+'_ack_hash']==q['pose_hash'],(n,tick,c,q)
   verified+=1
 assert int(s['win'])==(n in [0,3,4]) and int(s['lost'])==(n in [1,2])
 reports.append(dict(mode=n,ticks=len(a),won=int(s['win']),lost=int(s['lost']),peak=int(s['peak']),spend=int(s['spent']),accepted=int(s['accepted']),rejected=int(s['rejected']),moving_action_ticks=moving,action_ticks=activeTicks,prediction_steps=int(s['proposal_steps']),exact_ack_predictions=verified,mesh_vertices=int(s['mesh_vertices']),min_gap=float(s['mesh_gap']),sources=[int(a[-1][f'source{i}']) for i in range(4)]))
print(json.dumps(dict(runs=reports,actual_ticks=sum(r['ticks'] for r in reports),prediction_ticks=sum(r['prediction_steps'] for r in reports),exact_acknowledgements=sum(r['exact_ack_predictions'] for r in reports),mesh_vertices=sum(r['mesh_vertices'] for r in reports),checks=['independent score conservation, four source counters and limited credits','exact conditional result time, body state and pressure at acknowledged event','native obstacle clearance; no physical rejected poses','movement overlap and wait-only controls','one denied result; successful continuation']),indent=2))
