import csv,json,re
from pathlib import Path
p=Path('/tmp/rugid-survival-astra')
data=list(csv.DictReader(open(p/'survival-events.csv')))
out={}
for c in range(9):
 e=[a for a in data if int(a['case'])==c]
 end=next(x for x in e if x['event']=='END')
 contacts={int(x['body']):int(x['tick']) for x in e if x['event']=='CONTACT'}
 state={}
 for k in range(2):
  budget=(.45,.92)[k] if c==0 else (.92,.45)[k] if c==1 else 1.
  points=0
  if c<2:
   utility=[x for x in e if x['event']=='CONTEST_UTILITY' and int(x['body'])==k];results=[x for x in e if x['event']=='CONTEST_STATE' and int(x['body'])==k]
   assert len(utility)==len(results)
   for u,r in zip(utility,results):
    gv=lambda p,b:2*p+1.3*b-(10 if b<.17 else 0)
    commit=gv(points+1,budget-.22);recover=gv(points,min(1,budget+.24))
    assert abs(commit-float(u['value0']))<1e-7 and abs(recover-float(u['value1']))<1e-7
    choose=budget>=.22 and commit>recover
    assert choose==(u['detail']=='COMMIT_GAME_POINT')
    if choose:points+=1;budget-=.22
    else:budget=min(1,budget+.24)
    assert abs(points-float(r['value0']))<1e-8 and abs(budget-float(r['value1']))<1e-7
   state[str(k)]={'score':points,'reserve':budget}
  elif c>=6:
   social=0 if c==6 or (c==8 and k==1) else 1
   solo=100-2.1/.72-20*social;coop=100-4/.72-1.5+3*social
   u=next(x for x in e if x['event']=='UTILITY' and int(x['body'])==k)
   assert abs(solo-float(u['value0']))<1e-6 and abs(coop-float(u['value1']))<1e-6
   assert (solo>coop)==(u['detail']=='SOLO')
   state[str(k)]={'solo_utility':solo,'cooperative_utility':coop,'choice':u['detail']}
 if c in (4,7):
  unlock=next(x for x in e if x['event']=='COOP_RESOLVED')
  assert int(unlock['tick'])-max(contacts.values())==89
 if c==5:assert not any(x['event']=='COOP_RESOLVED' for x in e)
 out[str(c)]={'outcome':end['detail'],'winner':int(end['body']),'survival':[int(end['value0']),int(end['value1'])],'contacts':contacts,'decisions':state}
assert out['0']['winner']==1 and out['1']['winner']==0 and out['2']['winner']==0 and out['3']['winner']==1
assert out['4']['survival']==[1,1] and out['5']['outcome']=='HELD' and out['6']['survival']==[1,0] and out['7']['survival']==[1,1] and out['8']['survival']==[0,1]
json.dump(out,open('independent.json','w'),indent=2)
print('9/9 game-state and counterfactual outcomes independently verified. Abstract utility and contact timing only.')
