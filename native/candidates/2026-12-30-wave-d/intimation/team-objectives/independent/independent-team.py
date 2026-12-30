import csv,collections,json,math,re
from pathlib import Path
P=Path('/tmp/rugid-team-credits')
out={}
for neg,file in [(False,P/'events.csv'),(True,P/'negative/events.csv')]:
 rows=list(csv.DictReader(open(file)))
 a=collections.defaultdict(list)
 for r in rows:a[(int(r['team']),int(r['rig']))].append(r)
 assert len(a)==20
 scores=[0,0];spends=refills=0;blocked=[]
 for (team,rig),events in a.items():
  s=0;c=2;ref=0;held=False;last=-1
  for r in events:
   t=int(r['tick']);e=int(r['event']);pad=float(r['pad_z']);assert t>last;last=t
   assert int(r['feet_planted'])==1
   dist=math.hypot(float(r['root_x']),float(r['root_z'])-pad)
   assert dist<= (.48 if abs(pad-12.2)<.02 else .19)+1e-5
   assert not held
   if e==1:
    assert c>0 and s<4 and abs(pad-[4.5,6.,10.8,12.2][s])<.02
    c-=1;s+=1;spends+=1
   elif e==2:
    assert c==0 and ref==0 and s==2 and abs(pad-6.95)<.02
    c=2;ref=1;refills+=1
   elif e==3:
    assert neg and (team,rig)==(0,0) and c==0 and s==2 and abs(pad-6.95)<.02
    held=True;blocked.append([team,rig])
   else:raise AssertionError(e)
   assert int(r['score'])==s and int(r['credit'])==c and c==2+2*ref-s
  assert (s==2 and held and neg and (team,rig)==(0,0)) or (s==4 and c==0 and ref==1)
  scores[team]+=s
 assert scores==([38,40] if neg else [40,40])
 assert spends==(78 if neg else 80) and refills==(19 if neg else 20)
 out['no_refill' if neg else 'normal']={'agents':len(a),'spends':spends,'refills':refills,'blocked':blocked,'scores':scores,'events':len(rows)}
json.dump(out,open('independent-team.json','w'),indent=2);print(json.dumps(out,indent=2))
