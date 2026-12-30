import csv,json,pathlib,re,struct,statistics,math,os
P=pathlib.Path(__file__).parent
def read(p):return list(csv.DictReader(p.open()))
def summary(p):return dict(re.findall(r'(\w+)=([^ ]+)',p.read_text().splitlines()[-1]))
def mix(h,b):
 for c in b:h=((h^c)*1099511628211)&((1<<64)-1)
 return h
def prevhash(r):
 h=0
 for k in ['x','y','z','vx','vy','vz','yaw','pelvis','phase','dual','motion_weight','foot0x','foot0y','foot0z','foot1x','foot1y','foot1z']:h=mix(h,struct.pack('<d',float(r[k])))
 for k in ['steps','blocked_ticks','limited_ticks','swing','planted0','planted1','rejected']:h=mix(h,struct.pack('<Q',int(r[k])+(k=='swing')))
 return h
reports=[]; actuals=[]; reviews=[]
for n in range(8):
 a=read(P/f'r{n}/live.csv');r=read(P/f'r{n}/reviews.csv');s=summary(P/f'r{n}/run.log');actuals.append(a);reviews.append(r)
 assert len(a)==int(s['ticks'])
 assert len(r)==int(s['local'])+int(s['strategic'])
 assert sum(int(x['proposal_ticks']) for x in r)==int(s['proposal'])
 assert all(float(x['mesh_gap'])>0 for x in a)
 assert all(15<=int(x['period'])<=60 and int(x['horizon'])==90 for x in r)
 gaps=[int(b['tick'])-int(c['tick']) for c,b in zip(r,r[1:])]
 assert all(g>=15 for g in gaps)
 v=[x for x in a if x['prediction_valid']=='1'];same=[x for x in v if x['state_hash']==x['predicted_hash']]
 assert len(same)==int(s['exact']) and len(v)==int(s['compare'])
 for x in r:
  assert x['received']==x['accepted']
  if x['phase_advanced']=='1':assert x['late_step']=='1'
 if n!=4:assert len(same)==len(v)
 if n in [2,3]:
  cue=15 if n==2 else 70
  event=[x for x in r if x['review']=='strategic'][1];assert int(event['tick'])>=cue+12 and int(event['tick'])<=cue+15
  assert all(x['prediction_valid']=='0' and x['accepted']=='1' and x['received']=='2' for x in a[cue:int(event['tick'])])
 reports.append(dict(mode=n,ticks=len(a),complete=int(s['complete']),local=int(s['local']),strategic=int(s['strategic']),local_reviews_per_min=round(int(s['local'])*3600/len(a),2),review_gap_ms=[round(min(gaps)*1000/60,2),round(max(gaps)*1000/60,2)] if gaps else [],forecast_steps=int(s['proposal']),valid_prediction_ticks=len(v),exact_prediction_ticks=len(same),phase_advanced=sum(x['phase_advanced']=='1' for x in r),mesh_vertices=int(s['mesh_vertices']),min_mesh_gap_m=float(s['gap']),max_residual_m=float(s['residual']),held=bool(int(s['held'])),candidate=int(s['candidate'])))
# Native actual body state vs independently decoded previous 0.1 stable traces.
base=pathlib.Path(os.environ.get('ANTIX_V01','/tmp/rugid-antix'))
unchanged=0
for n,old in [(0,2),(1,0),(5,1),(6,5),(7,2)]:
 prev=read(base/f'r{old}/actual.csv');cur=actuals[n]
 assert len(prev)==len(cur)
 for p,q in zip(prev,cur):
  assert prevhash(p)==int(q['state_hash']),(n,q['tick']);unchanged+=1
assert reports[1]['local']>reports[0]['local'] and reports[7]['local']>reports[0]['local']
assert reports[2]['complete']==1 and reports[2]['candidate']==0
assert reports[3]['held'] and not reports[3]['complete']
assert reports[4]['exact_prediction_ticks']<reports[4]['valid_prediction_ticks'] and not reports[4]['complete']
assert [x['state_hash'] for x in actuals[0]]==[x['state_hash'] for x in actuals[7]]
print(json.dumps(dict(runs=reports,total_native_ticks=sum(x['ticks'] for x in reports),total_forecast_ticks=sum(x['forecast_steps'] for x in reports),total_unchanged_01_state_ticks=unchanged,total_mesh_vertices=sum(x['mesh_vertices'] for x in reports),checks='cadence, observed-version latency, unknown cue interval, phase advance, all mesh clearance, prediction match, hidden mismatch, independent 0.1 per-tick state hashes'),indent=2))
