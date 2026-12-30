import csv,struct,pathlib,re,json,hashlib
P=pathlib.Path(__file__).resolve().parent
def rows(p):return list(csv.DictReader(open(p)))
def packet(p):
 b=p.read_bytes();assert b[:4]==b'RLT3';n,=struct.unpack_from('<I',b,4);geo=b[8:8+n];assert geo[:4]==b'RET1';tick,=struct.unpack_from('<I',geo,4);i=8+n;field,k=struct.unpack_from('<IB',b,i);i+=5;glyph=[]
 for _ in range(k):
  s,x,*a=struct.unpack_from('<Ii10B',b,i);i+=18
  val,conf,cov,contrast,aw,ah,facing,ink,bg,count=a;assert s==800002 and count>0 and count<=35
  assert conf<=cov and (val==0 or (conf>=153 and cov>=209 and contrast>=64 and ink>=2 and bg>=2))
  glyph.append(dict(surface=s,x=x,char=chr(val) if val else '?',confidence=conf,coverage=cov,count=count,contrast=contrast))
 assert b[i:]==b'\0'
 return tick,field,glyph,b
def result(p):
 s=p.read_text().splitlines()[-1];return dict(x.split('=') for x in s.split())
data=[];perobs=[];tr=[];rs=[]
for m in range(7):
 r=P/f'qualified{m}';o=rows(r/'observations.csv');t=rows(r/'ticks.csv');a=result(r/'result.txt');assert (r/'ticks.csv').read_bytes()==(P/f'final{m}'/'ticks.csv').read_bytes(),m
 assert all(float(x['mesh_gap'])>0 and int(x['worker'])<=24 for x in t)
 assert len(t)==int(t[-1]['tick'])+1;assert int(a['attempts'])==len(o) and int(a['rejected_packets'])==len(o)*6
 assert int(a['checked'])==sum(int(x['forecast_hash'])!=0 for x in t) and int(a['exact'])==sum(int(x['match']) for x in t)
 for x in t:
  if int(x['forecast_hash']):assert x['forecast_hash']==x['pose_hash'] and x['match']=='1'
 for x in o:
  tick,field,glyph,b=packet(r/f"packet-{x['tick']}.rlt")
  assert tick==int(x['tick']) and field==int(x['complete']) and len(glyph)==int(x['regions'])
  assert ''.join(v['char'] for v in glyph)==x['word']
  w=x['word'];assert x['outcome']==('success' if field and w=='OPEN' else 'failure' if field and w=='SHUT' else 'pending')
  # Independently compute FNV-style 8-byte integer mixing used by native.
  h=14695981039346656037
  for v in b:
   for q in struct.pack('<Q',v):h=((h^q)*1099511628211)&((1<<64)-1)
  assert h==int(x['packet_hash'])
  perobs.append(dict(mode=m,tick=tick,field=field,glyphs=glyph,packet_sha256=hashlib.sha256(b).hexdigest()))
 assert int(a['hold'])==sum(int(x['held']) for x in t);assert int(a['worker'])==sum(int(x['worker']) for x in t)+int(a['fresh_work'])
 data.append(a);tr.append(t);rs.append(o)
# Entire early clear cases are exact old native conditional path, not a new scripted animation.
for m in [0,1]:
 old=rows(pathlib.Path('/tmp/rugid-antix-contingency')/f'r{m}'/'live.csv')
 assert len(old)==len(tr[m]);assert [a['pose_hash'] for a in old]==[a['pose_hash'] for a in tr[m]]
 assert data[m]['hold']=='0' and data[m]['commit']=='158'
# Same scene geometry, only hidden word swapped: all agent pixels, packets, physical trajectory equal.
assert (P/'qualified2/ticks.csv').read_bytes()==(P/'qualified3/ticks.csv').read_bytes()
for a,b in zip(rs[2],rs[3]):
 assert a['tick']==b['tick'] and a['agent_rgb']==b['agent_rgb'] and a['player_rgb']!=b['player_rgb']
 tick=a['tick'];assert (P/f'qualified2/packet-{tick}.rlt').read_bytes()==(P/f'qualified3/packet-{tick}.rlt').read_bytes()
 assert a['regions']==b['regions']=='0'
# Identical scene/actual rendered cameras with metadata denied; action diverges only after perception gate.
assert rs[0][0]['agent_rgb']==rs[6][0]['agent_rgb'] and rs[0][0]['player_rgb']==rs[6][0]['player_rgb']
assert rs[6][0]['regions']=='0' and data[6]['commit']=='-1'
assert all(x['word']=='?' and x['complete']=='0' for x in rs[5])
assert data[4]['commit']=='188' and data[4]['revision']=='2' and data[4]['fresh_work']=='784' and data[4]['hold']=='30'
assert [x['pose_hash'] for x in tr[4][:188]]==[x['pose_hash'] for x in tr[3][:188]]
assert all([x['pose_hash'] for x in t[:158]]==[x['pose_hash'] for x in tr[0][:158]] for t in tr)
metrics={'actual_ticks':sum(len(x) for x in tr),'pose_vertices':sum(int(x['vertices']) for x in data),'exact_forecast_states':sum(int(x['exact']) for x in data),'observations':len(perobs),'malformed_stale_foreign_rejections':sum(int(x['rejected_packets']) for x in data),'native_frames':sum(int(x['images']) for x in data),'texmat_samples':sum(int(x['texmat_samples']) for x in data),'retina_triangle_tests':sum(int(x['ray_triangle_tests']) for x in data),'prior_native_hashes_exact':len(tr[0])+len(tr[1]),'hidden_pair_packets_exact':len(rs[2]),'hidden_pair_ticks_exact':len(tr[2]),'min_sampled_body_obstacle_gap_m':min(float(x['mesh_gap']) for t in tr for x in t),'late_fallback_bounded_synchronous_steps':int(data[4]['fresh_work']),'cases':data,'observed_glyph_receipts':perobs}
(P/'qualification.json').write_text(json.dumps(metrics,indent=2)+'\n');print({k:v for k,v in metrics.items() if k not in ('cases','observed_glyph_receipts')})
