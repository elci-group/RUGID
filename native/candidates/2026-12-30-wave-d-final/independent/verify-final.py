import pathlib as P,hashlib,csv,zipfile,math,json
root=P.Path('/tmp');rx=root/'rugid-reaction-astra-v2';rt=root/'rugid-retina-literacy-astra'
def s(p):return hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
for p in list(rx.glob('*.zip'))+list(rt.glob('*.zip')):
 with zipfile.ZipFile(p)as z:assert z.testzip() is None
q=[]
for m in range(6):
 rows=list(csv.DictReader((rx/f'geometryQA/trace-{m}.csv').open()));base=list(csv.DictReader((rx/f'trace-{m}.csv').open()));assert rows==base
 assert all(int(r['tick'])==i for i,r in enumerate(rows));g=[i for i,r in enumerate(rows) if float(r['gate'])>0]
 assert bool(g)==(m in (0,1,4))
 if g:assert g[0]==1110 and int(rows[g[0]]['safe_streak'])>=45
 held=0;maxstep=0;contacts=[]
 for i in range(2):
  states=[int(r[f'stage{i}'])for r in rows]; assert states[-1]==(2 if m in [2,5] else 6)
  for j in range(1,len(rows)):
   if states[j]==3:
    held+=1;assert rows[j]['contact']=='1' and max(abs(float(rows[j]['gapL'])),abs(float(rows[j]['gapR'])))<.004
    maxstep=max(maxstep,math.dist(*[tuple(float(rows[k][f'{x}{i}'])for x in 'xyz')for k in [j-1,j]]))
  contacts.append(held)
 if m in [2,5]: assert held==0 and not g
 else:assert held>0 and maxstep<.007
 q.append({'mode':m,'ticks':len(rows),'actual_clamped_ticks':held,'max_clamp_step_m':maxstep,'gate_begin':g[0]if g else None})
assert s(rx/'trace-0.csv')==s(rx/'trace-4.csv')
pairs=[('blocked','hidden-mutation'),('partial','partial-hidden-mutation'),('coated-appearance','coated-hidden-substrate'),('material-blocked','material-blocked-swap')]
for a,b in pairs:assert s(rt/(a+'.rlt'))==s(rt/(b+'.rlt'))
print(json.dumps({'reaction':q,'retina_exact_pairs':pairs,'both_archive_crc':True},indent=2))
